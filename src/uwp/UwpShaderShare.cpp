// Game Vault shader sharing for Wii U games (see Cafe/HW/Latte/Core/GvShaderShare.h).
//
// Server: cdn.gamevault.fyi. A pack is "GVWU" (u32), record count (u32), then per record u64 name1, u64 name2,
// u32 size and the bytes, all little endian; the same layout goes up (zlib packed) and comes down.
//   GET  /wiiu/shaders/<format>/<TITLE>.pack               entries at least two consoles sent
//   POST /api/wiiu/v1/upload?tid=<TITLE>&fmt=<format>      this console's own entries
// Formats: "s1" = the shader list (Wii U shader code, the same for every build), "r-<version>-<generator>" = the
// D3D12 draw setups of this build. Downloaded entries are listed in <title>_gvshare_got.bin: they are never sent
// back (so one console can't vote for another's entries) and never added twice (so setups Cemu throws away after
// ten unused sessions stay away).

#include "Cafe/HW/Latte/Core/GvShaderShare.h"
#include "Cafe/HW/Latte/Renderer/D3D12/D3D12PipelineStableCache.h"
#include "Cafe/HW/Latte/LegacyShaderDecompiler/LatteDecompilerEmitHLSL.hpp"
#include "Cemu/FileCache/FileCache.h"
#include "Cemu/Logging/CemuLogging.h"
#include "config/ActiveSettings.h"
#include "zlib.h"

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Web.Http.h>
#include <winrt/Windows.Web.Http.Filters.h>
#include <winrt/Windows.Web.Http.Headers.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <mutex>
#include <thread>
#include <unordered_set>
#include <vector>

#if __has_include("gv_share_key.h")
#include "gv_share_key.h"
#endif
#ifndef GV_SHARE_KEY
#define GV_SHARE_KEY ""
#endif

namespace
{
using namespace winrt::Windows::Web::Http;
using winrt::Windows::Foundation::AsyncStatus;

constexpr const char* kHost = "https://cdn.gamevault.fyi";
constexpr uint32 kMagic = 0x55575647; // "GVWU"
constexpr uint32 kMaxRecord = 1024 * 1024;
constexpr size_t kMaxPack = 48ull * 1024 * 1024;
constexpr sint32 kMaxRecipes = 16000; // Cemu keeps at most 16384
constexpr auto kFetchEvery = std::chrono::hours(12);
constexpr auto kFirstSend = std::chrono::seconds(45);
constexpr auto kSendEvery = std::chrono::minutes(5);

struct NamePair
{
	uint64 a, b;
	bool operator==(const NamePair& o) const { return a == o.a && b == o.b; }
};
struct NamePairHash
{
	size_t operator()(const NamePair& n) const { return n.a ^ (n.b * 0x9E3779B97F4A7C15ull); }
};
using NameSet = std::unordered_set<NamePair, NamePairHash>;

struct Record
{
	uint64 a, b;
	std::vector<uint8> data;
};

struct
{
	std::mutex lock;
	std::condition_variable cv;
	std::thread thread;
	bool stop = false;
} s_sender;

bool Enabled()
{
	std::error_code ec;
	return GV_SHARE_KEY[0] != '\0' && !fs::exists(ActiveSettings::GetUserDataPath("shader-share-off.txt"), ec);
}

std::string TitleHex(uint64 titleId)
{
	return fmt::format("{:016X}", titleId);
}

std::string RecipeFormat(uint64 titleId)
{
	return fmt::format("r-{:08x}-{}", D3D12PipelineStableCache::GvRecipeExtraVersion(titleId), LATTE_DECOMPILER_HLSL_EMITTER_VERSION);
}

fs::path GotPath(uint64 titleId)
{
	return ActiveSettings::GetCachePath("shaderCache/transferable/{:016x}_gvshare_got.bin", titleId);
}

NameSet LoadGot(uint64 titleId)
{
	NameSet got;
	std::ifstream f(GotPath(titleId), std::ios::binary);
	NamePair n{};
	while (f.read(reinterpret_cast<char*>(&n), sizeof(n)))
		got.insert(n);
	return got;
}

void AppendGot(uint64 titleId, const std::vector<NamePair>& names)
{
	if (names.empty())
		return;
	std::ofstream f(GotPath(titleId), std::ios::binary | std::ios::app);
	f.write(reinterpret_cast<const char*>(names.data()), names.size() * sizeof(NamePair));
}

bool ParsePack(const std::vector<uint8>& buf, std::vector<Record>& out)
{
	if (buf.size() < 8)
		return false;
	uint32 magic, count;
	memcpy(&magic, buf.data(), 4);
	memcpy(&count, buf.data() + 4, 4);
	if (magic != kMagic)
		return false;
	size_t pos = 8;
	for (uint32 i = 0; i < count; i++)
	{
		if (buf.size() - pos < 20)
			return false;
		Record r;
		uint32 size;
		memcpy(&r.a, buf.data() + pos, 8);
		memcpy(&r.b, buf.data() + pos + 8, 8);
		memcpy(&size, buf.data() + pos + 16, 4);
		pos += 20;
		if (size == 0 || size > kMaxRecord || buf.size() - pos < size)
			return false;
		r.data.assign(buf.begin() + pos, buf.begin() + pos + size);
		pos += size;
		out.push_back(std::move(r));
	}
	return true;
}

void PackAppend(std::vector<uint8>& pack, uint64 a, uint64 b, const std::vector<uint8>& data)
{
	const size_t pos = pack.size();
	const uint32 size = (uint32)data.size();
	pack.resize(pos + 20 + data.size());
	memcpy(pack.data() + pos, &a, 8);
	memcpy(pack.data() + pos + 8, &b, 8);
	memcpy(pack.data() + pos + 16, &size, 4);
	memcpy(pack.data() + pos + 20, data.data(), data.size());
}

HttpClient MakeClient()
{
	Filters::HttpBaseProtocolFilter filter;
	// the server's copy changes as players send theirs, so never answer from the local web cache
	filter.CacheControl().ReadBehavior(Filters::HttpCacheReadBehavior::MostRecent);
	filter.CacheControl().WriteBehavior(Filters::HttpCacheWriteBehavior::NoCache);
	HttpClient client(filter);
	client.DefaultRequestHeaders().UserAgent().TryParseAdd(L"GameVault-Cemu"); // Cloudflare refuses requests without one
	return client;
}

winrt::Windows::Foundation::Uri MakeUri(const std::string& url)
{
	return winrt::Windows::Foundation::Uri(winrt::to_hstring(url));
}

template<typename TOp>
bool WaitOp(TOp& op, std::chrono::milliseconds timeout, bool stoppable)
{
	// polls Status(): wait_for may be used only once per operation (a second call throws E_ILLEGAL_DELEGATE_ASSIGNMENT)
	const auto end = std::chrono::steady_clock::now() + timeout;
	while (std::chrono::steady_clock::now() < end)
	{
		const AsyncStatus status = op.Status();
		if (status != AsyncStatus::Started)
			return status == AsyncStatus::Completed;
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
		if (stoppable)
		{
			std::lock_guard l(s_sender.lock);
			if (s_sender.stop)
				break;
		}
	}
	op.Cancel();
	return false;
}

// status 0 = no answer
std::vector<uint8> HttpGet(const std::string& url, int& status, std::chrono::milliseconds timeout)
{
	std::vector<uint8> out;
	status = 0;
	try
	{
		auto client = MakeClient();
		auto op = client.GetAsync(MakeUri(url));
		if (!WaitOp(op, timeout, false))
			return out;
		auto response = op.GetResults();
		status = (int)response.StatusCode();
		if (!response.IsSuccessStatusCode())
			return out;
		auto read = response.Content().ReadAsBufferAsync();
		if (!WaitOp(read, timeout, false))
		{
			status = 0;
			return out;
		}
		auto buffer = read.GetResults();
		out.resize(buffer.Length());
		if (!out.empty())
			winrt::Windows::Storage::Streams::DataReader::FromBuffer(buffer).ReadBytes(winrt::array_view<uint8_t>(out));
	}
	catch (const winrt::hresult_error& e)
	{
		cemuLog_log(LogType::Force, "Game Vault shader sharing: download failed (0x{:08x})", (uint32)e.code().value);
		status = 0;
		out.clear();
	}
	return out;
}

int HttpPost(const std::string& url, const std::vector<uint8>& body, std::string& answer)
{
	try
	{
		auto client = MakeClient();
		winrt::Windows::Storage::Streams::DataWriter writer;
		writer.WriteBytes(winrt::array_view<const uint8_t>(body.data(), body.data() + body.size()));
		HttpBufferContent content(writer.DetachBuffer());
		content.Headers().ContentType(Headers::HttpMediaTypeHeaderValue(L"application/octet-stream"));
		HttpRequestMessage request(HttpMethod::Post(), MakeUri(url));
		request.Content(content);
		request.Headers().TryAppendWithoutValidation(L"X-GV-Key", winrt::to_hstring(GV_SHARE_KEY));
		request.Headers().TryAppendWithoutValidation(L"X-GV-Zlib", L"1");
		auto op = client.SendRequestAsync(request);
		if (!WaitOp(op, std::chrono::seconds(30), true))
			return 0;
		auto response = op.GetResults();
		auto text = response.Content().ReadAsStringAsync();
		if (WaitOp(text, std::chrono::seconds(5), true))
			answer = winrt::to_string(text.GetResults()).substr(0, 200);
		return (int)response.StatusCode();
	}
	catch (const winrt::hresult_error& e)
	{
		cemuLog_log(LogType::Force, "Game Vault shader sharing: send failed (0x{:08x})", (uint32)e.code().value);
		return 0;
	}
}

// adds the records the cache lacks; returns how many were added
uint32 Merge(FileCache* cache, const std::vector<Record>& records, NameSet& got, std::vector<NamePair>& newGot, sint32 limit)
{
	uint32 added = 0;
	for (const Record& r : records)
	{
		const NamePair n{ r.a, r.b };
		if (got.contains(n))
			continue;
		got.insert(n);
		if (cache->HasFile({ r.a, r.b }))
			continue; // this console made it too, so it stays its own
		if (cache->GetFileCount() >= limit)
			break;
		cache->AddFile({ r.a, r.b }, r.data.data(), (sint32)r.data.size());
		newGot.push_back(n);
		added++;
	}
	return added;
}

bool SendPack(uint64 titleId, const std::string& format, const std::vector<uint8>& pack, uint32 count)
{
	uLongf packedSize = compressBound((uLong)pack.size());
	std::vector<uint8> packed(packedSize);
	if (compress2(packed.data(), &packedSize, pack.data(), (uLong)pack.size(), 6) != Z_OK)
		return false;
	packed.resize(packedSize);
	std::string answer;
	const int status = HttpPost(fmt::format("{}/api/wiiu/v1/upload?tid={}&fmt={}", kHost, TitleHex(titleId), format), packed, answer);
	cemuLog_log(LogType::Force, "Game Vault shader sharing: sent {} {} ({} KB): {} {}", count,
		format == "s1" ? "shaders" : "draw setups", packed.size() / 1024, status, answer);
	return status == 200;
}

void SenderLoop(uint64 titleId)
{
	NameSet got = LoadGot(titleId);
	const std::string recipeFormat = RecipeFormat(titleId);
	const uint64 recipeTag = D3D12PipelineStableCache::GvRecipeTag();
	uint32 sentShaders = 0, sentRecipes = 0;
	auto wait = [](auto duration) {
		std::unique_lock l(s_sender.lock);
		return !s_sender.cv.wait_for(l, duration, [] { return s_sender.stop; });
	};
	if (!wait(kFirstSend))
		return;
	while (true)
	{
		std::vector<uint8> pack(8);
		uint32 count = 0;
		LatteShaderCache_GvForEachShader([&](uint64 a, uint64 b, const std::vector<uint8>& data) {
			if (pack.size() < kMaxPack && !got.contains({ a, b }))
			{
				PackAppend(pack, a, b, data);
				count++;
			}
		});
		if (count > sentShaders)
		{
			memcpy(pack.data(), &kMagic, 4);
			memcpy(pack.data() + 4, &count, 4);
			if (SendPack(titleId, "s1", pack, count))
				sentShaders = count;
		}

		pack.assign(8, 0);
		count = 0;
		D3D12PipelineStableCache::GetInstance().GvForEachRecipe([&](uint64 key, const std::vector<uint8>& data) {
			if (pack.size() < kMaxPack && !got.contains({ recipeTag, key }))
			{
				PackAppend(pack, recipeTag, key, data);
				count++;
			}
		});
		if (count > sentRecipes)
		{
			memcpy(pack.data(), &kMagic, 4);
			memcpy(pack.data() + 4, &count, 4);
			if (SendPack(titleId, recipeFormat, pack, count))
				sentRecipes = count;
		}

		if (!wait(kSendEvery))
			return;
	}
}
}

// a real Wii U title (0005xxxx...): homebrew gets a made-up ID (FFFFFFFF7F94C0E0) the server refuses ("args"),
// so its shaders were sent for nothing at every session (report 12-04)
static bool SharedTitle(uint64 titleId)
{
	return (titleId >> 48) == 0x0005;
}

void GvShaderShare_Fetch(uint64 titleId)
{
	if (!Enabled() || !SharedTitle(titleId))
		return;
	std::error_code ec;
	const fs::path stamp = ActiveSettings::GetCachePath("shaderCache/transferable/{:016x}_gvshare.stamp", titleId);
	const auto stampTime = fs::last_write_time(stamp, ec);
	if (!ec && fs::file_time_type::clock::now() - stampTime < kFetchEvery)
	{
		cemuLog_log(LogType::Force, "Game Vault shader sharing: checked less than 12 hours ago");
		return;
	}
	const auto start = std::chrono::steady_clock::now();
	NameSet got = LoadGot(titleId);
	std::vector<NamePair> newGot;
	uint32 shaders = 0, recipes = 0;
	int statusShaders = 0, statusRecipes = 0;

	std::vector<Record> records;
	auto buf = HttpGet(fmt::format("{}/wiiu/shaders/s1/{}.pack", kHost, TitleHex(titleId)), statusShaders, std::chrono::seconds(4));
	if (statusShaders == 200 && ParsePack(buf, records) && !records.empty())
	{
		if (FileCache* cache = LatteShaderCache_GvOpenGeneric(titleId))
		{
			shaders = Merge(cache, records, got, newGot, 1 << 20);
			delete cache;
		}
	}

	records.clear();
	buf = HttpGet(fmt::format("{}/wiiu/shaders/{}/{}.pack", kHost, RecipeFormat(titleId), TitleHex(titleId)), statusRecipes, std::chrono::seconds(4));
	const uint64 recipeTag = D3D12PipelineStableCache::GvRecipeTag();
	if (statusRecipes == 200 && ParsePack(buf, records) && !records.empty())
	{
		std::erase_if(records, [&](const Record& r) { return r.a != recipeTag; });
		const fs::path path = ActiveSettings::GetCachePath("shaderCache/transferable/{:016x}_d3d12recipes.bin", titleId);
		FileCache* cache = nullptr;
		try
		{
			cache = FileCache::Open(path, true, D3D12PipelineStableCache::GvRecipeExtraVersion(titleId));
		}
		catch (const std::exception&)
		{
		}
		if (cache)
		{
			cache->UseCompression(false);
			recipes = Merge(cache, records, got, newGot, kMaxRecipes);
			delete cache;
		}
	}

	AppendGot(titleId, newGot);
	if (statusShaders != 0 || statusRecipes != 0)
		std::ofstream(stamp, std::ios::out | std::ios::trunc);
	const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
	cemuLog_log(LogType::Force, "Game Vault shader sharing: took {} shaders and {} draw setups from other players ({} ms; answers {} {})",
		shaders, recipes, ms, statusShaders, statusRecipes);
}

void GvShaderShare_StartSender(uint64 titleId)
{
	GvShaderShare_Stop();
	if (!Enabled() || !SharedTitle(titleId))
		return;
	{
		std::lock_guard l(s_sender.lock);
		s_sender.stop = false;
	}
	s_sender.thread = std::thread(SenderLoop, titleId);
}

void GvShaderShare_Stop()
{
	{
		std::lock_guard l(s_sender.lock);
		s_sender.stop = true;
	}
	s_sender.cv.notify_all();
	if (s_sender.thread.joinable())
		s_sender.thread.join();
}
