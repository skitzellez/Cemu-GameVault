// Copyright (c) 2026 Skitzelles - part of Cemu for Game Vault (github.com/skitzellez/xbox-game-vault).
// Licensed like the rest of Cemu (MPL-2.0).
//
// Game Vault's start link and the way back (see GameVault.h). Built without the shared PCH (C++/WinRT).

#include "Common/precompiled.h"
#include "gui/host/GameVault.h"
#include "gui/host/uwp/UwpNetGame.h"
#include "Cemu/Logging/CemuLogging.h"

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.System.h>

#include <algorithm>
#include <atomic>
#include <mutex>

using namespace winrt;

namespace GameVault
{
namespace
{
	std::mutex s_lock;
	std::wstring s_launchOnExit;   // Game Vault's way back, from the link
	std::string s_reason;          // "" normal exit, "failed" / "nokey" after a failed start
	std::atomic_bool s_started{ false };
	std::atomic_bool s_returned{ false };
	std::atomic_int s_wiiuPad{ -1 };
	std::atomic_bool s_fsr{ false };
	std::atomic_int s_fsrPct{ 0 };

	std::wstring Trim(std::wstring s)
	{
		while (!s.empty() && (s.front() == L' ' || s.front() == L'"'))
			s.erase(s.begin());
		while (!s.empty() && (s.back() == L' ' || s.back() == L'"'))
			s.pop_back();
		return s;
	}

	bool StartsWithI(const std::wstring& s, const wchar_t* prefix)
	{
		const size_t n = wcslen(prefix);
		return s.size() >= n && _wcsnicmp(s.c_str(), prefix, n) == 0;
	}
}

bool Started()
{
	return s_started;
}

int LinkWiiUPad() { return s_wiiuPad; }
bool LinkFsr() { return s_fsr; }
int LinkFsrPercent() { return s_fsrPct; }

void SetReturnReason(const std::string& reason)
{
	std::scoped_lock lock(s_lock);
	s_reason = reason;
}

fs::path ParseLink(const std::wstring& rawUri, std::string& errorOut)
{
	errorOut.clear();
	if (!StartsWithI(rawUri, L"cemu:") && !StartsWithI(rawUri, L"gamevault-cemu:"))
		return {};
	std::wstring game, launchOnExit, netcred;
	try
	{
		Windows::Foundation::Uri uri{ hstring(rawUri) };
		auto query = uri.QueryParsed();
		for (uint32_t i = 0; i < query.Size(); i++)
		{
			auto entry = query.GetAt(i);
			const std::wstring name(entry.Name());
			std::wstring value(entry.Value());
			if (name == L"cmd" || name == L"path")
			{
				// "cemu.exe -g <game>", "-g <game>" or the bare game
				if (const auto pos = value.find(L"-g "); pos != std::wstring::npos)
					value = value.substr(pos + 3);
				else if (const auto pos2 = value.find(L"--game "); pos2 != std::wstring::npos)
					value = value.substr(pos2 + 7);
				else if (StartsWithI(value, L"cemu.exe "))
					value = value.substr(9);
				game = Trim(value);
			}
			else if (name == L"launchOnExit")
				launchOnExit = Trim(value);
			else if (name == L"netcred")
				netcred = value;
			else if (name == L"wiiupad")
				s_wiiuPad = std::clamp(_wtoi(value.c_str()), 0, 2);
			else if (name == L"fsr")
				s_fsr = value == L"1";
			else if (name == L"fsrs")
				s_fsrPct = _wtoi(value.c_str());
		}
	}
	catch (const hresult_error& ex)
	{
		cemuLog_log(LogType::Force, "Game Vault: start link not readable ({:08x})", (uint32)ex.code());
		return {};
	}
	if (StartsWithI(launchOnExit, L"gamevault:"))
	{
		std::scoped_lock lock(s_lock);
		s_launchOnExit = launchOnExit;
		s_started = true;
	}
	cemuLog_log(LogType::Force, "Game Vault: start link for {} (from Game Vault: {}, controller {}, FSR {} {}%)",
		boost::nowide::narrow(game), s_started.load(), s_wiiuPad.load(), s_fsr.load(), s_fsrPct.load());
	if (game.empty())
		return {};
	// a Wii U game on a PC's shared folder or a NAS, read over the network
	const std::string gameUtf8 = boost::nowide::narrow(game);
	if (gameUtf8.rfind("smb://", 0) == 0)
	{
		fs::path standIn = CemuUwp::NetGame::Open(gameUtf8, netcred);
		if (standIn.empty())
		{
			errorOut = "The game could not be opened on the network. Check that the PC or NAS is on and shared.\n" + CemuUwp::NetGame::LastError();
			SetReturnReason("failed");
			return {};
		}
		return standIn;
	}
	return fs::path(game);
}

namespace
{
	std::mutex s_reportLock;
	double s_fpsSum = 0;
	int s_fpsCount = 0, s_minutes = 0;
	uint64 s_lastCpu = 0, s_lastWall = 0;

	uint64 FileTimeTicks(const FILETIME& t) { return (uint64(t.dwHighDateTime) << 32) | t.dwLowDateTime; }

	int CpuPercent()
	{
		FILETIME create, exit, kernel, user, now;
		if (!GetProcessTimes(GetCurrentProcess(), &create, &exit, &kernel, &user))
			return -1;
		GetSystemTimeAsFileTime(&now);
		const uint64 cpu = FileTimeTicks(kernel) + FileTimeTicks(user), wall = FileTimeTicks(now);
		SYSTEM_INFO info{};
		GetNativeSystemInfo(&info);
		int pct = -1;
		if (s_lastWall && wall > s_lastWall)
			pct = int(100.0 * double(cpu - s_lastCpu) / double(wall - s_lastWall) / std::max<DWORD>(1, info.dwNumberOfProcessors));
		s_lastCpu = cpu;
		s_lastWall = wall;
		return pct;
	}

	void OnFrameRate(double fps)
	{
		std::scoped_lock lock(s_reportLock);
		s_fpsSum += fps;
		if (++s_fpsCount < 60)
			return;
		uint64 usage = 0, limit = 0;
		try
		{
			usage = Windows::System::MemoryManager::AppMemoryUsage();
			limit = Windows::System::MemoryManager::AppMemoryUsageLimit();
		}
		catch (...)
		{
		}
		cemuLog_writeLineToLog(fmt::format("Game Vault: frame rate {:.1f}, CPU {}%, memory {} MB, memory limit {} MB",
			s_fpsSum / s_fpsCount, CpuPercent(), usage >> 20, limit >> 20));
		cemuLog_writeLineToLog(fmt::format("-------- Game Vault: Cemu running {} min --------", ++s_minutes), false);
		s_fpsSum = 0;
		s_fpsCount = 0;
	}
}

void StartReportLog()
{
	try
	{
		const auto games = Windows::Storage::ApplicationData::Current().GetPublisherCacheFolder(L"games");
		cemuLog_setMirrorFile(fs::path(std::wstring(games.Path())) / L"logs" / L"Wii U (Cemu).log");
		const auto v = Windows::ApplicationModel::Package::Current().Id().Version();
		cemuLog_log(LogType::Force, "Game Vault: Cemu for Game Vault {}.{}.{}.{}", v.Major, v.Minor, v.Build, v.Revision);
	}
	catch (...)
	{
		return; // no shared folder (another publisher's install): log.txt only
	}
	CpuPercent();
	g_gvFrameRateHook = OnFrameRate;
}

void OnGameStart()
{
	std::scoped_lock lock(s_reportLock);
	s_fpsSum = 0;
	s_fpsCount = s_minutes = 0;
}

void ReturnToGameVault()
{
	std::wstring uri;
	{
		std::scoped_lock lock(s_lock);
		if (!s_started || s_returned.exchange(true))
			return;
		uri = s_reason.empty() ? s_launchOnExit : L"gamevault:?from=cemu-" + boost::nowide::widen(s_reason);
	}
	cemuLog_log(LogType::Force, "Game Vault: back to Game Vault ({})", boost::nowide::narrow(uri));
	try
	{
		auto op = Windows::System::Launcher::LaunchUriAsync(Windows::Foundation::Uri(hstring(uri)));
		// wait a little: the app exits right after this
		for (int i = 0; i < 100 && op.Status() == Windows::Foundation::AsyncStatus::Started; i++)
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
	}
	catch (const hresult_error& ex)
	{
		cemuLog_log(LogType::Force, "Game Vault: way back failed ({:08x})", (uint32)ex.code());
	}
}
}
