// Copyright (c) 2026 Skitzelles - part of Cemu for Game Vault (github.com/skitzellez/xbox-game-vault).
// Licensed like the rest of Cemu (MPL-2.0).
//
// Game Vault's start link and the way back (see GameVault.h). Built without the shared PCH (C++/WinRT).

#include "Common/precompiled.h"
#include "gui/host/GameVault.h"
#include "gui/host/uwp/UwpNetGame.h"
#include "Cemu/Logging/CemuLogging.h"
#include "gui/host/HostControllers.h"
#include "config/ActiveSettings.h"

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.System.h>

#include <Xinput.h>
#include <fstream>
#include <sstream>
#include <vector>
#include <algorithm>
#include <atomic>
#include <mutex>

using namespace winrt;

std::string GvTopVersion(); // GvTop.cpp: the version Game Vault's base started, "" without it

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
	if (!StartsWithI(rawUri, L"cemu:") && !StartsWithI(rawUri, L"gamevault-cemu:") && !StartsWithI(rawUri, L"gamevault-cemu-one:"))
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
		const std::string top = GvTopVersion();
		cemuLog_log(LogType::Force, "Game Vault: Cemu for Game Vault {}.{}.{}.{}{}", v.Major, v.Minor, v.Build, v.Revision, top.empty() ? std::string() : ", running " + top);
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
	{
		std::scoped_lock lock(s_reportLock);
		s_fpsSum = 0;
		s_fpsCount = s_minutes = 0;
	}
	// Game Vault's Options > Wii U Controller (wiiupad=): 1 Pro Controller, 2 GamePad, 0 automatic. This build keeps
	// player 1 on the GamePad by default (a Pro Controller breaks BOTW's Magnesis), so only "Pro Controller" changes
	// it, and a switch made here is undone when the option is GamePad/Automatic again. A marker file remembers it
	const int choice = s_wiiuPad;
	if (choice < 0)
		return;
	std::error_code ec;
	const fs::path marker = ActiveSettings::GetConfigPath("controllerProfiles/.gvPlayer1Pro");
	const HostControllers::PlayerInfo p1 = HostControllers::GetPlayer(0);
	if (choice == 1 && p1.kind == HostControllers::Kind::GamePad)
	{
		HostControllers::SetPlayer(0, HostControllers::Kind::Pro, p1.pad);
		std::ofstream(marker) << "player 1 was switched to a Pro Controller by Game Vault's option\n";
		cemuLog_log(LogType::Force, "Game Vault: player 1 is a Pro Controller (Game Vault option)");
	}
	else if (choice != 1 && p1.kind == HostControllers::Kind::Pro && fs::exists(marker, ec))
	{
		HostControllers::SetPlayer(0, HostControllers::Kind::GamePad, p1.pad);
		fs::remove(marker, ec);
		cemuLog_log(LogType::Force, "Game Vault: player 1 is the GamePad again (Game Vault option {})", choice);
	}
}

namespace
{
	struct PressStep { WORD buttons = 0; BYTE lt = 0, rt = 0; SHORT lx = 0, ly = 0, rx = 0, ry = 0; int ms = 0; };
	std::mutex s_pressLock;
	std::vector<PressStep> s_pressSteps;
	size_t s_pressIndex = 0;
	std::chrono::steady_clock::time_point s_pressStepEnd{}, s_pressNextCheck{};

	void LoadPresses()
	{
		const auto now = std::chrono::steady_clock::now();
		if (now < s_pressNextCheck)
			return;
		s_pressNextCheck = now + std::chrono::seconds(1);
		std::wstring path;
		try { path = std::wstring(Windows::Storage::ApplicationData::Current().LocalFolder().Path()) + L"\\press_now"; }
		catch (...) { return; }
		std::ifstream f{ fs::path(path) };
		if (!f)
			return;
		std::vector<PressStep> steps;
		for (std::string line; std::getline(f, line);)
		{
			std::istringstream words(line);
			std::vector<std::string> w;
			for (std::string x; words >> x;)
				w.push_back(x);
			if (w.size() < 2)
				continue;
			PressStep step;
			step.ms = std::atoi(w.back().c_str());
			for (size_t k = 0; k + 1 < w.size(); k++)
			{
				std::string tok = w[k];
				size_t p = 0;
				while (p <= tok.size())
				{
					size_t e = tok.find('+', p);
					std::string b = tok.substr(p, e == std::string::npos ? std::string::npos : e - p);
					std::transform(b.begin(), b.end(), b.begin(), ::toupper);
					auto stick = [&](const char* n) { return b.rfind(n, 0) == 0 ? (SHORT)std::clamp(std::atof(b.c_str() + strlen(n)) * 32767.0, -32767.0, 32767.0) : (SHORT)0; };
					if (b == "A") step.buttons |= XINPUT_GAMEPAD_A;
					else if (b == "B") step.buttons |= XINPUT_GAMEPAD_B;
					else if (b == "X") step.buttons |= XINPUT_GAMEPAD_X;
					else if (b == "Y") step.buttons |= XINPUT_GAMEPAD_Y;
					else if (b == "LB") step.buttons |= XINPUT_GAMEPAD_LEFT_SHOULDER;
					else if (b == "RB") step.buttons |= XINPUT_GAMEPAD_RIGHT_SHOULDER;
					else if (b == "MENU") step.buttons |= XINPUT_GAMEPAD_START;
					else if (b == "VIEW") step.buttons |= XINPUT_GAMEPAD_BACK;
					else if (b == "UP") step.buttons |= XINPUT_GAMEPAD_DPAD_UP;
					else if (b == "DOWN") step.buttons |= XINPUT_GAMEPAD_DPAD_DOWN;
					else if (b == "LEFT") step.buttons |= XINPUT_GAMEPAD_DPAD_LEFT;
					else if (b == "RIGHT") step.buttons |= XINPUT_GAMEPAD_DPAD_RIGHT;
					else if (b == "LS") step.buttons |= XINPUT_GAMEPAD_LEFT_THUMB;
					else if (b == "RS") step.buttons |= XINPUT_GAMEPAD_RIGHT_THUMB;
					else if (b == "LT") step.lt = 255;
					else if (b == "RT") step.rt = 255;
					else if (b.rfind("LX=", 0) == 0) step.lx = stick("LX=");
					else if (b.rfind("LY=", 0) == 0) step.ly = stick("LY=");
					else if (b.rfind("RX=", 0) == 0) step.rx = stick("RX=");
					else if (b.rfind("RY=", 0) == 0) step.ry = stick("RY=");
					if (e == std::string::npos)
						break;
					p = e + 1;
				}
			}
			steps.push_back(step);
		}
		f.close();
		std::error_code ec;
		fs::remove(fs::path(path), ec);
		s_pressSteps = std::move(steps);
		s_pressIndex = 0;
		s_pressStepEnd = now + std::chrono::milliseconds(s_pressSteps.empty() ? 0 : s_pressSteps[0].ms);
		cemuLog_log(LogType::Force, "Game Vault test: {} press steps", s_pressSteps.size());
	}
}

unsigned long TestXInputGetState(unsigned long index, void* xinputState)
{
	XINPUT_STATE* state = static_cast<XINPUT_STATE*>(xinputState);
	DWORD r = XInputGetState(index, state);
	if (index != 0)
		return r;
	std::scoped_lock lock(s_pressLock);
	LoadPresses();
	if (s_pressIndex >= s_pressSteps.size())
		return r;
	const auto now = std::chrono::steady_clock::now();
	while (s_pressIndex < s_pressSteps.size() && now >= s_pressStepEnd)
	{
		if (++s_pressIndex < s_pressSteps.size())
			s_pressStepEnd = now + std::chrono::milliseconds(s_pressSteps[s_pressIndex].ms);
	}
	if (s_pressIndex >= s_pressSteps.size())
		return r;
	if (r != ERROR_SUCCESS)
	{
		*state = {};
		r = ERROR_SUCCESS;
	}
	const PressStep& st = s_pressSteps[s_pressIndex];
	state->dwPacketNumber += 1 + (DWORD)s_pressIndex;
	state->Gamepad.wButtons |= st.buttons;
	state->Gamepad.bLeftTrigger = std::max(state->Gamepad.bLeftTrigger, st.lt);
	state->Gamepad.bRightTrigger = std::max(state->Gamepad.bRightTrigger, st.rt);
	if (st.lx || st.ly) { state->Gamepad.sThumbLX = st.lx; state->Gamepad.sThumbLY = st.ly; }
	if (st.rx || st.ry) { state->Gamepad.sThumbRX = st.rx; state->Gamepad.sThumbRY = st.ry; }
	return r;
}

unsigned long TestXInputGetCapabilities(unsigned long index, unsigned long flags, void* caps)
{
	XINPUT_CAPABILITIES* c = static_cast<XINPUT_CAPABILITIES*>(caps);
	DWORD r = XInputGetCapabilities(index, flags, c);
	if (r == ERROR_SUCCESS || index != 0)
		return r;
	std::scoped_lock lock(s_pressLock);
	LoadPresses();
	if (s_pressIndex >= s_pressSteps.size())
		return r;
	*c = {};
	c->Type = XINPUT_DEVTYPE_GAMEPAD;
	c->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
	return ERROR_SUCCESS;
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
