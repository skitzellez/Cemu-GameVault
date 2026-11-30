#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

#include <winrt/Windows.UI.Core.h>

namespace CemuHost
{
	class GraphicsFailure final : public std::runtime_error
	{
	public:
		using std::runtime_error::runtime_error;
	};

	bool Initialize(const winrt::Windows::UI::Core::CoreWindow& window);
	bool LaunchPath(const fs::path& launchPath);
	// Game Vault: why the last LaunchPath failed, as a short word for the way back ("nokey": an encrypted disc
	// image without its disc key; "failed": anything else), empty when it started
	std::string LastLaunchFailure();
	void EnsureAudioInitialized();
	void EnsureGraphicPacksLoaded();
	bool RestartTitle();
	void SetTitlePaused(bool paused);
	void SetWindowVisible(bool visible);
	void SetWindowActive(bool active);
	bool IsGraphicsDeviceLost();
	bool HandleGraphicsFailure(std::string_view message);
	void Trace(std::string_view message);
	// player 1 in the running game: 0 automatic, 1 Pro Controller, 2 GamePad
	sint32 PlayerOneControllerMode();
	void ShutdownTitle();
	void Shutdown();
	// returns true when a frontend frame was presented
	bool TickFrontend();
};
