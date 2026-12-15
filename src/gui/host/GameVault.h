// Copyright (c) 2026 Skitzelles - part of Cemu for Game Vault (github.com/skitzellez/xbox-game-vault).
// Licensed like the rest of Cemu (MPL-2.0).
#pragma once

// Cemu for Game Vault: what Game Vault's start link asked for, and the way back to Game Vault.
// Game Vault starts a game with
//   gamevault-cemu:?cmd=cemu.exe -g "<game>"&launchOnExit=gamevault:...[&netcred=<file>][&wiiupad=0..2][&fsr=1][&fsrs=N]
// (cemu: works the same). A game on a PC share or a NAS comes as smb://server/share/path and is read over the network
// (uwp/UwpNetGame.cpp).

#include <string>

namespace GameVault
{
	// true once a link from Game Vault started this run (it has launchOnExit=gamevault:...)
	bool Started();

	// the launch path from a start link's raw URI (empty when none). A network game becomes its stand-in path.
	// errorOut is set when the link was for us but the game can't be opened
	fs::path ParseLink(const std::wstring& rawUri, std::string& errorOut);

	// Game Vault's Options for this run: Wii U Controller (-1 none, 0 auto, 1 Pro, 2 GamePad), FSR on, FSR strength %
	int LinkWiiUPad();
	bool LinkFsr();
	int LinkFsrPercent();

	// the reason Game Vault gets back with ("" = a normal exit, "failed", "nokey")
	void SetReturnReason(const std::string& reason);

	// Game Vault's report log: a copy of log.txt as games\logs\Wii U (Cemu).log in the shared folder (Game Vault sends
	// it with its reports, only with the player's yes) plus one line a minute: "Game Vault: frame rate <fps>, CPU <%>,
	// memory <MB> MB". Call once the log file is open
	void StartReportLog();
	// a game starts: the minute counter starts over
	void OnGameStart();

	// test hook (LocalState\press_now, read once a second): controller 1 presses for automated console tests. One line
	// per step: "<buttons> <ms>", buttons joined by + from A B X Y LB RB LT RT MENU VIEW UP DOWN LEFT RIGHT LS RS, sticks as
	// LX=<-1..1> LY= RX= RY=, "wait <ms>" for nothing. The file is deleted once read
	// XInputGetState for controller index, with the test presses added (also when no controller is connected)
	unsigned long TestXInputGetState(unsigned long index, void* xinputState);
	// XInputGetCapabilities, connected for controller 1 while test presses are queued
	unsigned long TestXInputGetCapabilities(unsigned long index, unsigned long flags, void* caps);

	// opens Game Vault again (launchOnExit, with ?from=cemu-<reason> after a failed start). Once per run
	void ReturnToGameVault();
}
