// Copyright (c) 2026 Skitzelles - part of Cemu for Game Vault (github.com/skitzellez/xbox-game-vault).
// Licensed like the rest of Cemu (MPL-2.0).
//
// Cemu for Game Vault: a Wii U disc image (.wud / .wux) played straight from a PC's shared folder or a NAS (Game
// Vault's network games), with no copy on the console first. Apps on the Xbox cannot open \\PC\share paths, so this
// speaks SMB2/3 itself through libsmb2 (smb2.dll, LGPL-2.1, the same build Game Vault uses, loaded only when a
// network game starts), as Xenia for Game Vault does for Xbox 360 games.
//
// Reads go through a cache of 1 MB pieces, so the game's many small reads do not cost a network round trip each;
// a dropped connection (a PC that slept, Wi-Fi that blinked) is opened again once by itself.

#include <winsock2.h>
#include <windows.h>

#include <fcntl.h>
#include <stdio.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <memory>
#include <mutex>
#include <map>
#include <thread>
#include <condition_variable>
#include <chrono>
#include <sstream>
#include <type_traits>
#include <vector>

#include "UwpNetGame.h"
#include "Common/FileStream.h"
#include "Cemu/Logging/CemuLogging.h"
#include "Cafe/Filesystem/FST/KeyCache.h"
#include "util/helpers/helpers.h"

void ZArchive_SetOpener(std::streambuf* (*opener)(const std::filesystem::path& path)); // dependencies/ZArchive

namespace CemuUwp::NetGame
{
namespace
{
	std::string s_lastError;

	// libsmb2 (include/smb2/libsmb2.h), the few calls used; the library is loaded at run time
	struct smb2_context;
	struct smb2fh;
	struct Smb2
	{
		smb2_context* (*init_context)();
		void (*destroy_context)(smb2_context*);
		void (*set_timeout)(smb2_context*, int);
		void (*set_security_mode)(smb2_context*, uint16_t);
		void (*set_domain)(smb2_context*, const char*);
		void (*set_password)(smb2_context*, const char*);
		int (*connect_share)(smb2_context*, const char*, const char*, const char*);
		int (*disconnect_share)(smb2_context*);
		smb2fh* (*open)(smb2_context*, const char*, int);
		int (*close)(smb2_context*, smb2fh*);
		int (*pread)(smb2_context*, smb2fh*, uint8_t*, uint32_t, uint64_t);
		int64_t (*lseek)(smb2_context*, smb2fh*, int64_t, int, uint64_t*);
		uint32_t (*get_max_read_size)(smb2_context*);
		const char* (*get_error)(smb2_context*);
	};
	constexpr uint16_t kSigningEnabled = 0x0001; // SMB2_NEGOTIATE_SIGNING_ENABLED

	const Smb2* LoadSmb2()
	{
		static Smb2 api;
		static bool tried = false, ok = false;
		if (tried)
			return ok ? &api : nullptr;
		tried = true;
		HMODULE m = LoadPackagedLibrary(L"smb2.dll", 0);
		if (!m)
		{
			s_lastError = fmt::format("smb2.dll could not be loaded ({})", GetLastError());
			cemuLog_log(LogType::Force, "network: {}", s_lastError);
			return nullptr;
		}
		auto get = [&](auto& fn, const char* name) {
			fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(GetProcAddress(m, name));
			return fn != nullptr;
		};
		ok = get(api.init_context, "smb2_init_context") && get(api.destroy_context, "smb2_destroy_context") &&
			 get(api.set_timeout, "smb2_set_timeout") && get(api.set_security_mode, "smb2_set_security_mode") &&
			 get(api.set_domain, "smb2_set_domain") && get(api.set_password, "smb2_set_password") &&
			 get(api.connect_share, "smb2_connect_share") && get(api.disconnect_share, "smb2_disconnect_share") &&
			 get(api.open, "smb2_open") && get(api.close, "smb2_close") && get(api.pread, "smb2_pread") &&
			 get(api.lseek, "smb2_lseek") && get(api.get_max_read_size, "smb2_get_max_read_size") &&
			 get(api.get_error, "smb2_get_error");
		if (!ok)
			cemuLog_log(LogType::Force, "network: smb2.dll is missing a function");
		else
		{
			WSADATA wsa;
			WSAStartup(MAKEWORD(2, 2), &wsa);
		}
		return ok ? &api : nullptr;
	}

	struct Cred
	{
		std::string server, share, user, password;
	};

	void Wipe(std::string& s)
	{
		std::fill(s.begin(), s.end(), ' ');
		s.clear();
	}

	// the sign-in for server\share from Game Vault's file; the file is gone from the disk at once (written over, deleted)
	Cred ReadCred(const std::wstring& file, const std::string& server, const std::string& share)
	{
		Cred found{server, share, "Guest", ""};
		if (file.empty())
			return found;
		std::string text;
		{
			std::ifstream in(std::filesystem::path(file), std::ios::binary);
			std::stringstream ss;
			ss << in.rdbuf();
			text = ss.str();
		}
		if (!text.empty())
		{
			std::ofstream out(std::filesystem::path(file), std::ios::binary | std::ios::trunc);
			out << std::string(text.size(), ' ');
		}
		DeleteFileW(file.c_str());
		std::istringstream lines(text);
		std::string line;
		while (std::getline(lines, line))
		{
			while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
				line.pop_back();
			std::vector<std::string> f;
			size_t at = 0;
			for (int i = 0; i < 3; i++)
			{
				size_t tab = line.find('\t', at);
				if (tab == std::string::npos)
					break;
				f.push_back(line.substr(at, tab - at));
				at = tab + 1;
			}
			f.push_back(line.substr(at));
			if (f.size() == 4 && !_stricmp(f[0].c_str(), server.c_str()) && !_stricmp(f[1].c_str(), share.c_str()))
			{
				found.user = f[2].empty() ? "Guest" : f[2];
				found.password = f[3];
			}
			for (auto& s : f)
				Wipe(s);
			Wipe(line);
		}
		Wipe(text);
		return found;
	}

	class SmbFile : public FileStreamNetSource
	{
	  public:
		static constexpr uint64_t kChunk = 1 << 20; // cache piece
		static constexpr size_t kSlots = 96;		// 96 MB of them (32 before 12-15: a looping scene read again every loop)
		static constexpr uint64_t kAhead = 4;		// pieces read ahead in the background after a miss

		SmbFile(const Smb2* api, Cred cred, std::string path) : m_api(api), m_cred(std::move(cred)), m_path(std::move(path)) {}
		~SmbFile() override
		{
			{
				std::lock_guard l(m_aheadLock);
				m_aheadStop = true;
			}
			m_aheadCv.notify_all();
			if (m_aheadThread.joinable())
				m_aheadThread.join();
			Drop();
			Wipe(m_cred.password);
		}

		bool Connect()
		{
			Drop();
			std::string user = m_cred.user, domain;
			size_t slash = user.find('\\');
			if (slash != std::string::npos) // DOMAIN\user
			{
				domain = user.substr(0, slash);
				user = user.substr(slash + 1);
			}
			m_ctx = m_api->init_context();
			if (!m_ctx)
				return false;
			m_api->set_timeout(m_ctx, 15);
			m_api->set_security_mode(m_ctx, kSigningEnabled);
			if (!domain.empty())
				m_api->set_domain(m_ctx, domain.c_str());
			m_api->set_password(m_ctx, m_cred.password.c_str());
			if (m_api->connect_share(m_ctx, m_cred.server.c_str(), m_cred.share.c_str(), user.c_str()) < 0)
			{
				s_lastError = fmt::format("{}\\{} as {}: {}", m_cred.server, m_cred.share, user, m_api->get_error(m_ctx));
				cemuLog_log(LogType::Force, "network: {}", s_lastError);
				m_api->destroy_context(m_ctx);
				m_ctx = nullptr;
				return false;
			}
			m_fh = m_api->open(m_ctx, m_path.c_str(), O_RDONLY);
			if (!m_fh)
			{
				s_lastError = fmt::format("{} could not be opened: {}", m_path, m_api->get_error(m_ctx));
				Drop();
				return false;
			}
			uint64_t end = 0;
			if (m_api->lseek(m_ctx, m_fh, 0, SEEK_END, &end) < 0)
			{
				Drop();
				return false;
			}
			m_size = end;
			m_maxRead = std::max<uint32_t>(64 * 1024, std::min<uint32_t>(m_api->get_max_read_size(m_ctx), kChunk));
			return true;
		}

		uint64 Size() override { return m_size; }

		bool Read(uint64 offset, void* buffer, size_t length) override
		{
			if (offset > m_size || length > m_size - offset)
				return false;
			std::lock_guard<std::mutex> lock(m_lock);
			auto* out = static_cast<uint8_t*>(buffer);
			while (length)
			{
				uint64_t chunk = offset / kChunk;
				Slot* slot = Fetch(chunk);
				if (!slot)
					return false;
				size_t in = size_t(offset - chunk * kChunk);
				size_t n = std::min<size_t>(length, slot->data.size() - in);
				if (!n)
					return false;
				std::memcpy(out, slot->data.data() + in, n);
				out += n;
				offset += n;
				length -= n;
			}
			return true;
		}

	  private:
		struct Slot
		{
			int64_t chunk = -1;
			uint64_t used = 0;
			std::vector<uint8_t> data;
		};

		void Drop()
		{
			if (m_ctx)
			{
				if (m_fh)
					m_api->close(m_ctx, m_fh);
				m_api->disconnect_share(m_ctx);
				m_api->destroy_context(m_ctx);
			}
			m_ctx = nullptr;
			m_fh = nullptr;
		}

		bool ReadNet(uint64_t at, uint8_t* buf, size_t len)
		{
			size_t done = 0;
			while (done < len)
			{
				uint32_t n = uint32_t(std::min<size_t>(len - done, m_maxRead));
				int got = m_ctx && m_fh ? m_api->pread(m_ctx, m_fh, buf + done, n, at + done) : -1;
				if (got <= 0)
					return false;
				done += size_t(got);
			}
			return true;
		}

		Slot* Fetch(uint64_t chunk)
		{
			Slot* pick = nullptr;
			for (auto& s : m_slots)
			{
				if (s.chunk == int64_t(chunk))
				{
					s.used = ++m_clock;
					return &s;
				}
				if (!pick || s.used < pick->used)
					pick = &s; // the empty one, or the one read longest ago
			}
			uint64_t at = chunk * kChunk;
			size_t len = size_t(std::min<uint64_t>(kChunk, m_size - at));
			pick->chunk = -1;
			QueueAhead(chunk);
			// read ahead already (or while waiting for the network, which the reader ahead may be using)
			if (TakeReady(chunk, pick->data))
			{
				pick->chunk = int64_t(chunk);
				pick->used = ++m_clock;
				m_aheadHits++;
				return pick;
			}
			const auto tWait = std::chrono::steady_clock::now();
			std::unique_lock net(m_netLock);
			const auto t0 = std::chrono::steady_clock::now();
			const auto waitMs = std::chrono::duration_cast<std::chrono::milliseconds>(t0 - tWait).count();
			if (TakeReady(chunk, pick->data))
			{
				if (waitMs >= 100)
					cemuLog_log(LogType::Force, "network: waited {} ms for the read ahead at {:x}", waitMs, at);
				pick->chunk = int64_t(chunk);
				pick->used = ++m_clock;
				m_aheadHits++;
				return pick;
			}
			pick->data.resize(len);
			bool readOk = ReadNet(at, pick->data.data(), len);
			const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
			if (ms + waitMs >= 100)
				cemuLog_log(LogType::Force, "network: slow read at {:x}: {} ms + {} ms waiting (read ahead used {} times)", at, ms, waitMs, m_aheadHits);
			if (!readOk)
			{
				// once more on a fresh connection: the PC slept, the Wi-Fi blinked
				cemuLog_log(LogType::Force, "network: read at {:x} failed ({}), connecting again", at,
							m_ctx ? m_api->get_error(m_ctx) : "no connection");
				if (!Connect() || !ReadNet(at, pick->data.data(), len))
				{
					cemuLog_log(LogType::Force, "network: the game could not be read at {:x}", at);
					return nullptr;
				}
			}
			pick->chunk = int64_t(chunk);
			pick->used = ++m_clock;
			// how the reading goes: the first reads, then every 64 MB (a start that stalls shows whether the
			// network is still being read)
			m_fetched += len;
			if (++m_fetches <= 4 || m_fetched >= m_nextReport)
			{
				m_nextReport = m_fetched + (64ull << 20);
				cemuLog_log(LogType::Force, "network: read {:x} ({} pieces, {} MB so far)", at, m_fetches, m_fetched >> 20);
			}
			return pick;
		}

		bool TakeReady(uint64_t chunk, std::vector<uint8_t>& out)
		{
			std::lock_guard l(m_aheadLock);
			auto it = m_ready.find(chunk);
			if (it == m_ready.end())
				return false;
			out = std::move(it->second);
			m_ready.erase(it);
			return true;
		}

		bool Cached(uint64_t chunk)
		{
			for (auto& s : m_slots)
				if (s.chunk == int64_t(chunk))
					return true;
			return false;
		}

		// after a miss at chunk (m_lock held): the next pieces that aren't here yet, read by a background thread
		void QueueAhead(uint64_t chunk)
		{
			const uint64_t last = (m_size + kChunk - 1) / kChunk;
			std::vector<uint64_t> want;
			for (uint64_t c = chunk + 1; c <= chunk + kAhead && c < last; c++)
				if (!Cached(c))
					want.push_back(c);
			{
				std::lock_guard l(m_aheadLock);
				for (uint64_t c : want)
					if (!m_ready.count(c) && std::find(m_queue.begin(), m_queue.end(), c) == m_queue.end())
						m_queue.push_back(c);
				while (m_queue.size() > 16)
					m_queue.erase(m_queue.begin()); // the game jumped elsewhere: the oldest wishes go
				if (!m_aheadThread.joinable())
					m_aheadThread = std::thread([this] { AheadLoop(); });
			}
			m_aheadCv.notify_one();
		}

		void AheadLoop()
		{
			SetThreadName("NetReadAhead");
			while (true)
			{
				uint64_t chunk;
				{
					std::unique_lock l(m_aheadLock);
					m_aheadCv.wait(l, [this] { return m_aheadStop || !m_queue.empty(); });
					if (m_aheadStop)
						return;
					chunk = m_queue.front();
					m_queue.erase(m_queue.begin());
					if (m_ready.count(chunk))
						continue;
				}
				const uint64_t at = chunk * kChunk;
				std::vector<uint8_t> data(size_t(std::min<uint64_t>(kChunk, m_size - at)));
				{
					std::lock_guard net(m_netLock);
					if (!ReadNet(at, data.data(), data.size()))
						continue; // the game's own read tries again (and connects again)
				}
				std::lock_guard l(m_aheadLock);
				m_ready[chunk] = std::move(data);
				while (m_ready.size() > 24)
					m_ready.erase(m_ready.begin()); // never used: the lowest go
			}
		}

		const Smb2* m_api;
		Cred m_cred;
		std::string m_path;
		smb2_context* m_ctx = nullptr;
		smb2fh* m_fh = nullptr;
		uint64_t m_size = 0;
		uint32_t m_maxRead = 64 * 1024;
		std::mutex m_lock;
		Slot m_slots[kSlots];
		uint64_t m_clock = 0;
		uint64_t m_fetched = 0, m_fetches = 0, m_nextReport = 0, m_aheadHits = 0;
		// read ahead: m_netLock keeps the one connection to one reader; m_aheadLock guards the queue and what was read
		std::mutex m_netLock, m_aheadLock;
		std::condition_variable m_aheadCv;
		std::vector<uint64_t> m_queue;
		std::map<uint64_t, std::vector<uint8_t>> m_ready;
		std::thread m_aheadThread;
		bool m_aheadStop = false;
	};

	// a small file read whole (a disc key next to the image)
	class MemoryFile : public FileStreamNetSource
	{
	  public:
		explicit MemoryFile(std::vector<uint8_t> data) : m_data(std::move(data)) {}
		uint64 Size() override { return m_data.size(); }
		bool Read(uint64 offset, void* buffer, size_t length) override
		{
			if (offset > m_data.size() || length > m_data.size() - offset)
				return false;
			std::memcpy(buffer, m_data.data() + offset, length);
			return true;
		}

	  private:
		std::vector<uint8_t> m_data;
	};

	std::wstring Wide(const std::string& utf8)
	{
		int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), nullptr, 0);
		std::wstring w(size_t(std::max(n, 0)), L'\0');
		if (n > 0)
			MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), w.data(), n);
		return w;
	}
}

namespace
{
	// reads a game on the network for ZArchive, which only knows standard streams
	class SmbStreamBuf : public std::streambuf
	{
	  public:
		explicit SmbStreamBuf(std::shared_ptr<SmbFile> file) : m_file(std::move(file)) {}

	  protected:
		std::streamsize xsgetn(char* out, std::streamsize count) override
		{
			const uint64_t size = m_file->Size();
			const uint64_t n = m_pos >= size ? 0 : std::min<uint64_t>((uint64_t)count, size - m_pos);
			if (n == 0 || !m_file->Read(m_pos, out, (size_t)n))
				return 0;
			m_pos += n;
			return (std::streamsize)n;
		}
		pos_type seekoff(off_type off, std::ios_base::seekdir dir, std::ios_base::openmode) override
		{
			const uint64_t base = dir == std::ios_base::beg ? 0 : dir == std::ios_base::cur ? m_pos : m_file->Size();
			m_pos = base + off;
			return pos_type((off_type)m_pos);
		}
		pos_type seekpos(pos_type pos, std::ios_base::openmode) override
		{
			m_pos = (uint64_t)(off_type)pos;
			return pos;
		}

	  private:
		std::shared_ptr<SmbFile> m_file;
		uint64_t m_pos = 0;
	};

	std::shared_ptr<SmbFile> s_archive;
	std::filesystem::path s_archivePath;
}

std::string LastError()
{
	return s_lastError;
}

std::filesystem::path Open(const std::string& url, const std::wstring& credFile)
{
	s_lastError.clear();
	// "smb://server/share/a/b.wux" -> server, share, "a\b.wux" (libsmb2 sends the path as it is: Windows separators)
	if (url.rfind("smb://", 0) != 0)
		return {};
	size_t a = url.find('/', 6);
	size_t b = a == std::string::npos ? a : url.find('/', a + 1);
	if (a == std::string::npos || a == 6 || b == std::string::npos || b == a + 1 || b + 1 >= url.size())
	{
		cemuLog_log(LogType::Force, "network: not a network game: {}", url);
		return {};
	}
	std::string server = url.substr(6, a - 6), share = url.substr(a + 1, b - a - 1), path = url.substr(b + 1);
	std::replace(path.begin(), path.end(), '/', '\\');
	const Smb2* api = LoadSmb2();
	Cred cred = ReadCred(credFile, server, share);
	if (cred.user == "Guest" && !credFile.empty())
		cemuLog_log(LogType::Force, "network: no sign-in for {}\\{} in Game Vault's file", server, share);
	if (!api)
	{
		Wipe(cred.password);
		return {};
	}
	Cred keyCred = cred;
	auto game = std::make_shared<SmbFile>(api, std::move(cred), path);
	DWORD start = GetTickCount();
	if (!game->Connect())
	{
		cemuLog_log(LogType::Force, "network: {}\\{}\\{} could not be opened", server, share, path);
		Wipe(keyCred.password);
		return {};
	}
	cemuLog_log(LogType::Force, "network: {}\\{}\\{} opened in {} ms, {} bytes", server, share, path, GetTickCount() - start, game->Size());
	// a stand-in path that names no real file: FileStream finds the reader by it (the name keeps the extension,
	// which tells Cemu the format)
	std::string name = path.substr(path.find_last_of('\\') + 1);
	std::filesystem::path standIn = std::filesystem::path(L"N:\\Game Vault network") / Wide(name);
	FileStream::RegisterNetFile(standIn, game);
	// .wua archives are opened by ZArchive, not by FileStream
	s_archive = game;
	s_archivePath = standIn;
	ZArchive_SetOpener([](const std::filesystem::path& path) -> std::streambuf* {
		if (path.filename() != s_archivePath.filename() || !FileStream::IsNetFile(path))
			return nullptr;
		return new SmbStreamBuf(s_archive);
	});
	// a keys.txt kept with the games: in the game's folder or a folder above it on the share, read in as a stand-in
	// file with its own name (one per folder, so another game's folder is read too)
	Cred listCred = keyCred;
	for (size_t end = path.find_last_of('\\'); ; end = path.find_last_of('\\', end - 1))
	{
		std::string dir = end == std::string::npos ? "" : path.substr(0, end + 1);
		auto list = std::make_shared<SmbFile>(api, listCred, dir + "keys.txt");
		if (list->Connect() && list->Size() > 0 && list->Size() <= 64 * 1024)
		{
			std::vector<uint8_t> bytes((size_t)list->Size());
			if (list->Read(0, bytes.data(), bytes.size()))
			{
				std::filesystem::path listPath = std::filesystem::path(L"N:\\Game Vault network") /
					Wide("keys " + server + " " + share + " " + std::to_string(std::hash<std::string>{}(dir)) + ".txt");
				FileStream::RegisterNetFile(listPath, std::make_shared<MemoryFile>(std::move(bytes)));
				cemuLog_log(LogType::Force, "network: keys.txt found in {}\\{}\\{}", server, share, dir);
				KeyCache_AddKeysFile(listPath);
				break;
			}
		}
		if (end == std::string::npos || end == 0)
			break;
	}
	Wipe(listCred.password);
	// a disc key next to the image ("<game>.key"), which Cemu looks for when keys.txt has none for the disc
	size_t dot = path.find_last_of('.');
	if (dot != std::string::npos && dot > path.find_last_of('\\'))
	{
		auto key = std::make_shared<SmbFile>(api, std::move(keyCred), path.substr(0, dot) + ".key");
		std::vector<uint8_t> bytes(16);
		if (key->Connect() && key->Size() == 16 && key->Read(0, bytes.data(), 16))
		{
			std::filesystem::path keyPath = standIn;
			keyPath.replace_extension("key");
			FileStream::RegisterNetFile(keyPath, std::make_shared<MemoryFile>(std::move(bytes)));
			cemuLog_log(LogType::Force, "network: disc key file found next to the game");
		}
	}
	else
		Wipe(keyCred.password);
	return standIn;
}

}
