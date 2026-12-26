<p align="center">
  <a href="https://github.com/skitzellez/xbox-game-vault"><img src="https://raw.githubusercontent.com/skitzellez/xbox-game-vault/main/GameVault/art/logo-banner.png" alt="Game Vault" width="640"></a>
</p>

<h1 align="center">Game Vault · Wii U (Cemu)</h1>

<p align="center">
  <b>Wii U games on Xbox Series X|S in Dev Mode.</b><br>
  Cemu, built to work hand in hand with <a href="https://github.com/skitzellez/xbox-game-vault">Game Vault</a>: pick a Wii U game, it plays, and you are back in Game Vault when you quit.
</p>

<!-- gv-buttons:start -->
<p align="center">
  <a href="https://github.com/skitzellez/Cemu-GameVault/releases/latest"><img alt="DOWNLOAD Wii U (Cemu)" src="https://img.shields.io/badge/DOWNLOAD-Wii%20U%20(Cemu)-107C10?style=for-the-badge&logo=xbox&logoColor=white"></a>
  &nbsp;
  <a href="https://github.com/skitzellez/xbox-game-vault"><img alt="Get Game Vault" src="https://img.shields.io/badge/GET-Game%20Vault-107C10?style=for-the-badge&logo=xbox&logoColor=white"></a>
  &nbsp;
  <a href="https://discord.gg/RmhhWgguvw"><img alt="Join the Game Vault Discord" src="https://img.shields.io/badge/JOIN-Discord-5865F2?style=for-the-badge&logo=discord&logoColor=white"></a>
  &nbsp;
  <a href="https://www.patreon.com/Skitzelles"><img alt="Support on Patreon" src="https://img.shields.io/badge/SUPPORT-Patreon-F96854?style=for-the-badge&logo=patreon&logoColor=white"></a>
</p>
<!-- gv-buttons:end -->

Cemu, the Wii U emulator, in the Xbox build by [PrismFox67](https://github.com/PrismFox67/Cemu-UWP), made for [Game Vault](https://github.com/skitzellez/xbox-game-vault): pick a Wii U game in
Game Vault and it starts here, then comes back to Game Vault when you quit. On the console it is listed as
**Game Vault · Wii U (Cemu)** (Xbox Series X|S only).

## How to use it

1. Install it with the Game Vault setup on your PC (it does everything), or in Device Portal: **My games & apps → Add**,
   choose `CemuForGameVault_<version>_x64.appx`, tick the box for dependencies and add
   [`Microsoft.VCLibs.x64.14.00.appx`](https://github.com/skitzellez/xbox-game-vault/releases/download/runtime-vclibs/Microsoft.VCLibs.x64.14.00.appx), then **Start**.
2. Put your Wii U games on the games drive (or a network share Game Vault knows): `.wua`, `.wud`, `.wux`, or an
   unpacked game folder (`code\*.rpx`).
3. Pick a Wii U game in Game Vault and press **A**.

## ⚠️ Keys: you need your own

Encrypted `.wud` / `.wux` disc images need the **disc key from your own Wii U dump**: put it next to the game with the
same name (`Game.wux` → `Game.key`, 16 bytes), or put your own `keys.txt` in the game's folder or a folder above it
(for example your Wii U games folder on the USB drive or the PC share). This app can't see the `keys.txt` of another
Cemu on the console, so copy it over once.
**Without the key the game cannot start and Cemu opens on its own menu instead.** That is not a crash: add the key and
start the game again from Game Vault.

**No games, keys or Nintendo files come with this app, and we never share, sell or link to keys. Please don't ask.**

<!-- gv-family:start -->
## 🎮 The Game Vault family

Game Vault is one launcher plus emulators built to work with it. **Install [Game Vault](https://github.com/skitzellez/xbox-game-vault) and its setup adds the emulators for you**; for anything it leaves out, press **RT** in Game Vault.

**Apps**

| Project | What it is | Runs on |
|---|---|---|
| [Game Vault](https://github.com/skitzellez/xbox-game-vault) | The launcher: plug in a USB drive, pick a game, play. | Xbox Series X&#124;S |
| [Game Vault for Android](https://github.com/skitzellez/game-vault-android) | The same game library for phones, tablets and Android TV (beta). | Android |
| Game Vault for iPhone | The Game Vault look on iPhone (early test, not out yet). | iPhone |

**Emulators built for Game Vault**

| Project | What it is | Runs on |
|---|---|---|
| [Game Vault · Xbox (xbased)](https://github.com/skitzellez/xbased-GameVault) | Original Xbox and Sega Chihiro arcade | Xbox Series X&#124;S |
| [xemu for Xbox Dev Mode](https://github.com/skitzellez/xemu-uwp) | Original Xbox (the backup for games that need it) | Xbox Series X&#124;S |
| [Xenia for Game Vault](https://github.com/skitzellez/Xenia-GameVault) | Xbox 360 | Xbox Series X&#124;S |
| [DuckStation for Game Vault](https://github.com/skitzellez/PS1-GameVault) | PlayStation | Xbox Series X&#124;S |
| [XBSX2 for Game Vault](https://github.com/skitzellez/XBSX2-GameVault) | PlayStation 2 | Xbox Series X&#124;S |
| [RPCS3 for Game Vault](https://github.com/skitzellez/RPCS3-GameVault) | PlayStation 3 (early) | Xbox Series X&#124;S |
| [PPSSPP for Game Vault](https://github.com/skitzellez/PPSSPP-GameVault) | PSP | Xbox Series X&#124;S |
| [Game Vault · PS Vita](https://github.com/skitzellez/Vita-GameVault) | PlayStation Vita (early) | Xbox Series X&#124;S |
| [Dolphin for Game Vault](https://github.com/skitzellez/Dolphin-GameVault) | GameCube, Wii and Triforce arcade | Xbox Series X&#124;S |
| [**Game Vault · Wii U (Cemu)**](https://github.com/skitzellez/Cemu-GameVault) 📍 *you are here* | Wii U | Xbox Series X&#124;S |
| [Game Vault · Azahar](https://github.com/skitzellez/Azahar-GameVault) | Nintendo 3DS | Xbox Series X&#124;S |
| [Game Vault · Ymir](https://github.com/skitzellez/Ymir-GameVault) | Sega Saturn | Xbox Series X&#124;S |
| [Flycast for Game Vault](https://github.com/skitzellez/Flycast-GameVault) | Dreamcast, and NAOMI, NAOMI 2 and Atomiswave arcade | Xbox Series X&#124;S |
| [RetroArch for Game Vault](https://github.com/skitzellez/RetroArch-GameVault) | Classic consoles, handhelds, computers and arcade (180+ systems) | Xbox Series X&#124;S, Android |
| [Supermodel for Game Vault](https://github.com/skitzellez/Supermodel-GameVault) | Sega Model 3 arcade (inside RetroArch) | Xbox Series X&#124;S |
| [Gambatte for Game Vault](https://github.com/skitzellez/Gambatte-GameVault) | Game Boy link cable in online rooms (inside RetroArch) | Xbox Series X&#124;S, Android |
| [Game Vault · Ikemen GO](https://github.com/skitzellez/IkemenGO-GameVault) | MUGEN fighting games | Xbox Series X&#124;S |
| [Game Vault · OpenBOR](https://github.com/skitzellez/OpenBOR-GameVault) | OpenBOR beat 'em up games | Xbox Series X&#124;S |
| [Game Vault · Visual Pinball](https://github.com/skitzellez/VPinball-GameVault) | Pinball tables | Xbox Series X&#124;S |
| [Game Vault · Flash](https://github.com/skitzellez/Flash-GameVault) | Flash games | Xbox Series X&#124;S |
| [Game Vault · Arcade](https://github.com/skitzellez/Arcade-GameVault) | Windows arcade games (early) | Xbox Series X&#124;S |
| [X1 BOX for Game Vault](https://github.com/skitzellez/x1box-gamevault) | Original Xbox | Android |

**Extras**

| Project | What it is | Runs on |
|---|---|---|
| [gamevault.fyi](https://gamevault.fyi) | The Game Vault website, with a page for every system | Any browser |
| [Install guide](https://gamevault.fyi/guide/) | From a new Xbox to your first game, step by step | Any browser |
| [Compatibility list](https://skitzellez.github.io/game-vault-compatibility/) | How games run, from real player reports | Any browser |
| [Free games](https://github.com/skitzellez/game-vault-free-games) | Freeware and shareware for the FREE GAMES tab | Game Vault |
| [Game Vault · Web](https://github.com/skitzellez/Web-GameVault) | Websites from the WEB menu, with the controller | Xbox Series X&#124;S |
| [Game Vault · Java](https://github.com/skitzellez/Java-GameVault) | Java phone games, and Old School RuneScape through RuneLite (beta) | Xbox Series X&#124;S |
| [Visual Pinball for Xbox](https://github.com/skitzellez/VisualPinball-Xbox) | Visual Pinball X as its own app, without Game Vault | Xbox Series X&#124;S |
| [Fallout 1in2 for Xbox](https://github.com/skitzellez/Fallout1in2-Xbox) | The original Fallout, made for the controller | Xbox Series X&#124;S |
| [Game Vault updates](https://github.com/skitzellez/game-vault-updates) | Data Game Vault reads when it starts | Game Vault |

**💬 Help, news and bug reports:** [gamevault.fyi](https://gamevault.fyi), the [Game Vault Discord](https://discord.gg/RmhhWgguvw) (or this repo's Issues).
Please don't take problems with these builds to the original emulator teams: they don't make or support them.
<!-- gv-family:end -->

## ❤️ Support the project

Game Vault and all of its emulator builds are free, and they always will be. No ads, no locked features,
nothing behind a paywall.

I build all of this with the help of an AI coding assistant (Claude), and that's what lets bug fixes and new features
come out so fast. If you'd like to help keep it going, you can support the project on
**[Patreon](https://www.patreon.com/Skitzelles)**. Every bit helps, and there's never any pressure.

**You help just as much by:**
- saying yes to **"Help make Game Vault better?"** in Game Vault. It sends crash reports, and that's how most fixes happen
- reporting problems on the **[Discord](https://discord.gg/RmhhWgguvw)**
- telling your friends and sharing your clips

Thank you for playing. 💙

## Credits

- **Cemu**, the Wii U emulator: the [Cemu team](https://github.com/cemu-project/Cemu) and its contributors.
- **The Xbox (UWP) app and its Direct3D 12 renderer**: **PrismFox67**
  ([PrismFox67/Cemu-UWP](https://github.com/PrismFox67/Cemu-UWP)). This build is based on their work; please give
  their project a star.
- **This build** adds what Game Vault needs: its own app name (so another Cemu on the console stays as it is), the
  `gamevault-cemu:` link, games read straight from a network share, shader sharing between consoles, messages back
  to Game Vault when a game cannot start (for example a missing key), and updates that arrive through Game Vault. It
  also includes the newest fixes from official Cemu.

Licence: Mozilla Public License 2.0, like Cemu (files in `dependencies` keep their own licences). The source of
every release is this branch (`main`); each release has its own `gv-<version>` tag.

Please report problems with Game Vault · Wii U on the [Game Vault Discord](https://discord.gg/RmhhWgguvw), not to
PrismFox67 or the Cemu team.

---

<details>
<summary><b>Cemu UWP</b> (PrismFox67's README)</summary>

# Cemu UWP: Cemu with Direct3D 12, for Xbox Series X|S and Windows

**This is an unofficial fork of [Cemu](https://github.com/cemu-project/Cemu).** It adds a native **Direct3D 12 renderer**
and an **Xbox app (UWP) frontend made for Dev Mode**, so Wii U games run on an Xbox Series X|S. It isn't affiliated with
the Cemu team; please report problems with this build [here](https://github.com/PrismFox67/Cemu-UWP/issues), not to them.

On a Series X it runs **Mario Kart 8 at 1440p or 4K, locked at 60 FPS**, with 4 local players. Other games:
**[compatibility list](https://github.com/PrismFox67/Cemu-UWP/blob/d3d12-backend/docs/COMPATIBILITY.md)**.

### Download
![Xbox app downloads](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fgithub.com%2FPrismFox67%2FCemu-UWP%2Freleases%2Fdownload%2Fdownload-stats%2Ftotals.json&query=%24.xbox&label=Xbox%20app%20downloads&color=107c10&cacheSeconds=3600)
(all builds since 10/19/2026; the number is kept across builds, GitHub's own counter resets on every new build)

Everything is on the **[ci-latest pre-release](https://github.com/PrismFox67/Cemu-UWP/releases/tag/ci-latest)**, rebuilt
on every change:

| File | What it is |
|---|---|
| `cemu-uwp-x64.zip` | **The Xbox app.** Install it through the Xbox Device Portal. Setup and recommended settings: **[Xbox tester guide](https://github.com/PrismFox67/Cemu-UWP/blob/d3d12-backend/docs/XBOX_TESTERS.md)** |
| `cemu-d3d12-windows-x64.zip` | Regular Cemu for Windows with the Direct3D 12 renderer added |
| `cemu-host-win32-x64.zip` | The Xbox frontend as a Windows program, for testing it on a PC |
| `MK8_FirstPerson.zip` | The Mario Kart 8 first person pack on its own, for other Cemu builds (the downloads above already include it) |

#### Older versions
Every earlier Xbox build is on the **[older versions page](https://github.com/PrismFox67/Cemu-UWP/releases/tag/older-versions)**,
no GitHub account needed. Useful when something used to work and you want to find the build where it changed. An older
build may refuse to install over a newer one: back up your saves first (Settings → Logs and backups), then uninstall Cemu
and install the older build.

### Game compatibility
Games players have tested on Xbox Series X|S; the **[compatibility list](https://github.com/PrismFox67/Cemu-UWP/blob/d3d12-backend/docs/COMPATIBILITY.md)**
has the resolution, FPS and notes for each one.
- **Perfect:** Mario Tennis: Ultra Smash, New Super Mario Bros. U
- **Playable:** Mario Kart 8, Pokkén Tournament, Super Smash Bros. for Wii U, The Legend of Zelda: Breath of the Wild
  (Magnesis and Stasis work; dark terrain patches), The Legend of Zelda: Wind Waker HD, Splatoon
- **Issues:** Donkey Kong Country: Tropical Freeze and Zelda: Twilight Princess HD (shadows), Sonic Lost World (crashes
  in some stages), Super Mario 3D World (graphical bugs)
- **Broken:** Need for Speed: Most Wanted U (closes after the intro video), Mario Kart DS (Wii U Virtual Console)

Tried a game that isn't listed? Tell us how it went with the bug report form in the
[issues](https://github.com/PrismFox67/Cemu-UWP/issues) (it works for "it runs fine" reports too), and say which build
you used.

### What's new
**[CHANGELOG.md](CHANGELOG.md)** lists every change by date, written for players. The
[ci-latest release notes](https://github.com/PrismFox67/Cemu-UWP/releases/tag/ci-latest) show the newest entries plus
every commit since the previous build, so you can see what changed since you last looked. Each build's Xbox package has a
higher version (`0.1.<build>.0`), installs as an update over the previous one, and the launcher says when a newer build is
available.

### Features
#### The Xbox app
- **A launcher made for a controller.** A row of real Wii U box art (downloaded automatically from GameTDB, icon cards
  when offline) on a Wii U-menu-style background with the Cemu logo. **LB / RB** switch between Games, Graphic packs,
  Controllers, Settings and About; **A** starts the game, **X** refreshes the list, **Y** opens Settings. One line under
  the covers shows the selected game's title, region, title ID, version and whether an update or DLC was found. Dark
  panel by default (light in Settings → Look), your own background image, and your own menu music
  (`LocalState/theme/menu_music.ogg`, `.mp3`, `.wav` or `.flac`; nothing is bundled).
- **Games from a USB drive or the internal drive.** The usual game folders are scanned automatically, `keys.txt` is
  imported from the game folders, and updates, DLC and games can be installed into the emulated Wii U storage from a
  folder (Settings → Install updates and DLC).
- **Graphic packs.** The community packs download from the app and are enabled per game with their presets (resolution,
  anisotropic filtering, FPS, enhancements). Mods and translations that replace game files work as graphic packs too
  ([how](https://github.com/PrismFox67/Cemu-UWP/blob/d3d12-backend/docs/XBOX_TESTERS.md#mods-and-translations)).
- **Players 1-4.** Controller pairing per player (player 1 is the GamePad, 2-4 are Pro Controllers), a Nintendo button
  layout preset (A↔B, X↔Y) with 3 profiles per player, single-button remapping, per-stick deadzone up to 90 % with a live
  drift readout, a mappable "blow into the mic", and controllers that reconnect after a disconnect. On a PC the keyboard
  plays as player 1.
- **Motion controls.** Tilt the GamePad with the right stick (in-game menu → Motion), or use a phone's real gyro over a
  DSU / cemuhook app on the same Wi-Fi.
- **In-game menu** (click both sticks, or hold View + Menu; a hint shows when a game starts): switch between the TV and
  GamePad screens, a **GamePad overlay** (the GamePad screen small in a corner of the TV image, e.g. MK8's minimap;
  a corner, the center (where split-screen lines cross) or side by side (TV image shrunk to the left, GamePad screen
  next to it); size and opacity, remembered per game, defaults for other games in Settings), a touch cursor for GamePad-touch games, FPS counter, VSync, volume and player 1's stick deadzone
  (applied right away), motion on/off, **amiibo** (dumps in `LocalState/amiibo`), a **Skylanders portal** (figures in
  `LocalState/skylanders`), and exit to the game list.
- **Wii U dialogs with a controller.** The on-screen keyboard and error dialogs can be used with the controller.
- **Settings.** Language and region (the console language games use for text and voices, console region, and the
  launcher's own language: English, Português (Brasil), Español, extendable with your own translation files), audio with
  5.1 surround, the shader and pipeline options below, VSync and an FPS counter.
- **Logs and backups.** Copies of the logs and your saves to the USB drive; after a crash the next start shows a notice
  and the crash is in `log_previous.txt`; a note when a newer build is available.
- **Saves on the USB drive.** Settings → Folders → Save folder puts Cemu's mlc01 (saves, installed updates and DLC)
  on the USB drive, so saves survive a Dev Mode reset and are shared by all Xbox profiles; current saves are copied there.

#### The Direct3D 12 renderer
- A complete D3D12 backend next to Cemu's Vulkan and OpenGL ones (Xbox apps can only use D3D12). Shaders are translated
  with SPIRV-Cross and compiled with DXC (default) or FXC.
- **Stutter control.** Shaders are compiled asynchronously and, in "Smooth" mode, never on the render thread: a new
  effect pops in a frame late instead of freezing the game. Pipelines are created in the background; each level's
  pipelines are remembered and created on its loading screen the next time it loads; "Quick start" creates only the
  startup pipelines on the loading screen. Pipelines a game hasn't used for 20 sessions, and pipelines that crashed the
  driver before, are skipped.
- **Memory management for the Xbox's 5 GB app budget.** Unused textures are released under memory pressure, large
  uploads are split and submitted early, a texture allocation that runs out of memory is retried after freeing cold
  textures, fewer pipelines are compiled at once near the limit, and the process heap is compacted under pressure.
- **Stability.** A GPU watchdog logs stalls, a command list that fails is dropped instead of closing the app, and after
  a GPU reset the app asks for a restart instead of failing silently. Device-removed diagnostics (DRED) and the D3D12
  debug layer's messages go to the log.
- **Frame interpolation** (60 to 120 FPS) for PCs with a 120 Hz display. It pauses itself under 100 Hz, so it has no
  effect on the Xbox, which shows UWP apps at 60 Hz.
- Diagnostics for bug reports: texture memory breakdown, format support, array texture views, optional texture dumps.

#### Windows builds
- `cemu-d3d12-windows-x64.zip`: regular Cemu (the wxWidgets interface) with the Direct3D 12 renderer selectable in the
  graphics settings.
- `cemu-host-win32-x64.zip`: the Xbox frontend as a Windows program, for trying the launcher and the controller features
  on a PC.

#### Mario Kart 8 first person camera (included)
This build **comes with** a first person camera pack for Mario Kart 8 (update v4.2): enable *Mario Kart 8 → Mods → First
Person Camera* in the graphic pack list. In a race, click the **right stick** to switch between a cockpit view with Mario's
hands on the wheel, first person without the kart, and the normal camera. The pack's options choose whether the camera
stays steady or spins with the kart during tricks, and how much of the arms to show. It also works in other Cemu builds:
unzip `MK8_FirstPerson.zip` into their `graphicPacks` folder.

### Status
Mainly tested with Mario Kart 8 (including 4 player split screen and the DLC). Other games may work; reports are welcome
in the [issues](https://github.com/PrismFox67/Cemu-UWP/issues) (there's a bug report form that asks for the logs). Known
limits on the Xbox:
- The first launch of a game compiles every shader once and takes a few minutes; later launches spend about a minute
  rebuilding pipelines, because the Dev Mode driver can't save them between launches (Quick start shortens it).
- The biggest modded tracks can run out of memory at 4K; use 1440p.
- Online play isn't supported.

Technical details: [D3D12 backend README](https://github.com/PrismFox67/Cemu-UWP/blob/d3d12-backend/src/Cafe/HW/Latte/Renderer/D3D12/README.md) ·
[UWP testing notes](https://github.com/PrismFox67/Cemu-UWP/blob/d3d12-backend/UWP_TESTING.md) ·
[tester guide](https://github.com/PrismFox67/Cemu-UWP/blob/d3d12-backend/docs/XBOX_TESTERS.md) ·
[compatibility list](https://github.com/PrismFox67/Cemu-UWP/blob/d3d12-backend/docs/COMPATIBILITY.md)

---

# **Cemu - Wii U emulator**

*The original Cemu README follows.*

[![Build Process](https://github.com/cemu-project/Cemu/actions/workflows/build.yml/badge.svg)](https://github.com/cemu-project/Cemu/actions/workflows/build.yml)
[![Discord](https://img.shields.io/discord/286429969104764928?label=Cemu&logo=discord&logoColor=FFFFFF)](https://discord.gg/5psYsup)

This is the code repository of Cemu, a Wii U emulator that is able to run most Wii U games and homebrew in a playable state.
It's written in C/C++ and is being actively developed with new features and fixes.

Cemu is currently only available for 64-bit Windows, Linux & macOS devices.

### Links:
 - [Open Source Announcement](https://www.reddit.com/r/cemu/comments/wwa22c/cemu_20_announcement_linux_builds_opensource_and/)
 - [Official Website](https://cemu.info)
 - [Compatibility List/Wiki](https://wiki.cemu.info/wiki/Main_Page)
 - [Official Subreddit](https://reddit.com/r/Cemu)
 - [Official Discord](https://discord.gg/5psYsup)
 - [Setup Guide](https://cemu.cfw.guide)

#### Other relevant repositories:
 - [Cemu-Language](https://github.com/cemu-project/Cemu-Language)
 - [Cemu's Community Graphic Packs](https://github.com/cemu-project/cemu_graphic_packs)

## Download

You can download the latest Cemu releases for Windows, Linux and Mac from the [GitHub Releases](https://github.com/cemu-project/Cemu/releases/). For Linux you can also find Cemu on [Flathub](https://flathub.org/apps/info.cemu.Cemu).

On Windows, Cemu is available both as an installer and in a portable format, where no installation is required besides extracting it in a safe place.

The native macOS build is currently purely experimental and should not be considered stable or ready for issue-free gameplay. There are also known issues with degraded performance due to the use of MoltenVK and Rosetta for ARM Macs. We appreciate your patience while we improve Cemu for macOS.

Pre-2.0 releases can be found on Cemu's [changelog page](https://cemu.info/changelog.html).

## Privacy
The app collects no personal data. It only checks GitHub for updates and downloads box art and graphic packs, and the phone remote stays on your
local network. Cemu sends anonymous play stats (a random ID, the game's title ID, the Cemu version and the console type): on by default, opt out in Settings → Privacy, which also deletes them. Details: [docs/PRIVACY.md](docs/PRIVACY.md).

## Legal
Cemu-UWP is not affiliated with or endorsed by Nintendo, Microsoft or the Cemu team. Wii U is a trademark of Nintendo.
No games, keys, firmware or other copyrighted Nintendo files are included or provided; use only games you have dumped
from your own console. Dev Mode apps are installed at your own risk; the software is provided "as is", without
warranty (see the license).

## Build Instructions

To compile Cemu yourself on Windows, Linux or macOS, view [BUILD.md](/BUILD.md).

## Issues

Issues with the emulator should be filed using [GitHub Issues](https://github.com/cemu-project/Cemu/issues).  
The old bug tracker can be found at [bugs.cemu.info](https://bugs.cemu.info) and still contains relevant issues and feature suggestions.

## Contributing

If you want to contribute you can take a look at our [contribution guidelines](/CONTRIBUTING.md).

## License
Cemu is licensed under [Mozilla Public License 2.0](/LICENSE.txt). Exempt from this are all files in the dependencies directory for which the licenses of the original code apply as well as some individual files in the src folder, as specified in those file headers respectively.

## Credits (UWP / Xbox port)
- **Cemu UWP** by [PrismFox67](https://github.com/PrismFox67/Cemu-UWP)
- **Cemu** and the Cemu logo by the [Cemu team](https://cemu.info)
- The title installer (`src/gui/host/HostTitleInstaller.*`), the texture allocation recovery in the D3D12 renderer and the flip pacing experiment are adapted from [danprice142/Cemu-UWP](https://github.com/danprice142/Cemu-UWP) (MPL-2.0); the adapted code is marked in the files
- Box art from [GameTDB](https://www.gametdb.com), downloaded for the games in your game folders
- Menu sounds: [Kenney](https://kenney.nl/assets/interface-sounds) Interface Sounds (CC0)
- Launcher design inspired by SternXD's Dolphin UWP
- Menu music decoders: stb_vorbis (Sean Barrett) and dr_mp3 / dr_wav / dr_flac (David Reid), public domain

</details>
