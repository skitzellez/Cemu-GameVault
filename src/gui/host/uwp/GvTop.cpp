/* Copyright (c) 2026 Skitzelles - part of Game Vault, https://github.com/skitzellez/xbox-game-vault
 * MPL-2.0, like Cemu.
 *
 * Cemu updates itself through Game Vault: the package starts Game Vault's base (CemuUwp.exe), which loads Cemu
 * (CemuTop.dll, the bundled one or a newer signed one Game Vault downloaded) and calls CemuTopMain with this table.
 * Run as a plain .exe, none of this is used.
 */
#include <windows.h>
#include <winrt/Windows.Storage.h>
#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>

struct CemuBaseApi
{
	uint32_t size, version;
	void (*log)(const wchar_t* line);
	const char* (*av_version_info)();
	const wchar_t* local_folder;
	uint8_t* top_base;
	uint64_t top_size;
	const wchar_t* top_version;
	const wchar_t* top_from;
	void (*mark_good)();
	void (*set_crash_filter)(long (*filter)(void* exception_pointers));
};

int wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int); // main.cpp (the app headers do not declare it)

namespace
{
	const CemuBaseApi* g_gvBase = nullptr;
	LONG(WINAPI* g_gvCrashFilter)(EXCEPTION_POINTERS*) = nullptr;
}

// how the last run ended (LocalState\run_state.txt): running, closed, suspended or crashed
void GvRunState(const char* state)
{
	try
	{
		const std::wstring path = std::wstring(winrt::Windows::Storage::ApplicationData::Current().LocalFolder().Path()) + L"\\run_state.txt";
		const HANDLE f = CreateFile2(path.c_str(), GENERIC_WRITE, 0, CREATE_ALWAYS, nullptr);
		if (f != INVALID_HANDLE_VALUE)
		{
			DWORD written = 0;
			WriteFile(f, state, static_cast<DWORD>(strlen(state)), &written, nullptr);
			FlushFileBuffers(f);
			CloseHandle(f);
		}
	}
	catch (...)
	{
	}
}

// Cemu's crash filter (ExceptionHandler_uwp.cpp): Windows skips a filter in memory-loaded code, so the base's own
// filter calls it
void GvUseCrashFilter(LONG(WINAPI* filter)(EXCEPTION_POINTERS*))
{
	g_gvCrashFilter = filter;
	if (g_gvBase && g_gvBase->version >= 2 && g_gvBase->set_crash_filter)
		g_gvBase->set_crash_filter([](void* p) -> long {
			GvRunState("crashed");
			return g_gvCrashFilter ? g_gvCrashFilter(static_cast<EXCEPTION_POINTERS*>(p)) : EXCEPTION_CONTINUE_SEARCH;
		});
}

// the version the base started ("" when Cemu runs as the .exe) and where it came from (bundled / downloaded)
std::string GvTopVersion()
{
	if (!g_gvBase || !g_gvBase->top_version)
		return {};
	std::string v;
	for (const wchar_t* c = g_gvBase->top_version; *c; c++)
		v += static_cast<char>(*c);
	if (g_gvBase->top_from && g_gvBase->top_from[0])
	{
		v += " (";
		for (const wchar_t* c = g_gvBase->top_from; *c; c++)
			v += static_cast<char>(*c);
		v += ")";
	}
	return v;
}

extern "C" __declspec(dllexport) int CemuTopMain(const CemuBaseApi* api)
{
	g_gvBase = api;
	GvRunState("running");
	if (g_gvBase && g_gvBase->version >= 2 && g_gvBase->mark_good)
		std::thread([] {
			// up 45 s: this version is good, the base keeps it (a crash before that rolls back)
			std::this_thread::sleep_for(std::chrono::seconds(45));
			g_gvBase->mark_good();
		}).detach();
	wchar_t noArgs[1] = {};
	const int r = wWinMain(nullptr, nullptr, noArgs, 0);
	GvRunState("closed");
	return r;
}
