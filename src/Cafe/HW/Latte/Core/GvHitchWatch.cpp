/* Copyright (c) 2026 Skitzelles - part of Game Vault, https://github.com/skitzellez/xbox-game-vault
 * MPL-2.0, like Cemu.
 *
 * Hitch watch: when no frame came for 300 ms - 1 s, one log line per hitch (at most 30 a session) with where the GPU
 * thread is and which game threads run, so a log names the cause of short hitches (Freeze watch only looks after 1 s).
 * Built without the shared precompiled header (its debug info broke the link of LattePerformanceMonitor.cpp).
 */
#include "Common/precompiled.h"
#include "Cafe/HW/Latte/Core/LattePerformanceMonitor.h"
#include "Cafe/OS/libs/coreinit/coreinit_Thread.h"
#include "Cafe/CafeSystem.h"
#include "Cemu/Logging/CemuLogging.h"
#include <atomic>
#include <chrono>
#include <thread>
#include <mutex>

namespace
{
	std::atomic<sint64> s_lastFrame{0};

	sint64 NowMs()
	{
		return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	void WatchThread()
	{
		uint32 logs = 0;
		sint64 loggedFor = -1;
		while (logs < 30)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
			const sint64 last = s_lastFrame.load();
			const sint64 stalled = NowMs() - last;
			if (last <= 0 || stalled < 300 || stalled >= 1000 || last == loggedFor || !CafeSystem::IsTitleRunning())
				continue;
			loggedFor = last;
			logs++;
			std::string running;
			std::span<OSThread_t*> threadList;
			const bool listLocked = coreinit::OSTryLockActiveThreadList(threadList);
			for (OSThread_t* thread : threadList)
			{
				if (thread->state != OSThread_t::THREAD_STATE::STATE_RUNNING)
					continue;
				const char* name = thread->threadName ? thread->threadName.GetPtr() : "";
				running += " ";
				running += name;
				running += fmt::format(":{:08x}/{:08x}", thread->context.srr0, _swapEndianU32(thread->context.lr));
			}
			if (listLocked)
				coreinit::OSUnlockActiveThreadList();
			if (running.empty())
				running = listLocked ? " none" : " (thread list busy)";
			cemuLog_log(LogType::Force, "Hitch watch: no frame for {} ms, GPU thread in '{}', running game threads:{}", stalled, g_gpuThreadPhase.load(), running);
		}
	}
}

void GvHitchWatch_Frame()
{
	s_lastFrame = NowMs();
	static std::once_flag s_started;
	std::call_once(s_started, [] { std::thread(WatchThread).detach(); });
}
