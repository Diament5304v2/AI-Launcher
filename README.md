# AI Launcher

A cross-platform Minecraft launcher foundation built with C++17 and Qt 6 Widgets.

[Download Windows installer](https://github.com/Diament5304v2/AI-Launcher/releases/latest/download/AI-Launcher-Setup.exe) · [GitHub Releases](https://github.com/Diament5304v2/AI-Launcher/releases)

## Current scope

The launcher includes a dark desktop interface, live English and Polish localization, persistent settings, local instance creation and editing, and a session activity log.

Minecraft release versions and Fabric, Forge, NeoForge and OptiFine versions can be selected from dropdowns populated from their metadata services. Manual entry remains available when the services are offline.

The Mods page includes a Modrinth browser with search, sorting and pagination. Select a modded instance to install a compatible mod and its required dependencies. Modpacks are installed as new instances using the Modrinth pack index and client overrides. Downloads are checked against the hashes supplied by Modrinth. The browser skips standalone audio files in packs. Existing local JAR files can also be imported, enabled or disabled, and checked for compatible Modrinth updates. Updates can be applied individually or together.

Choose **Resource packs** in the Modrinth browser to find and install a ZIP for the selected instance’s Minecraft version. Installed packs appear alongside installed mods. Enable a pack in Minecraft’s Resource Packs menu. Modrinth PNG, JPEG and WebP project icons are supported by the browser.

To install OptiFine, create or edit an instance, select **OptiFine** as the loader and choose an edition. Saving downloads the official installer and installs it automatically into the instance. No separate OptiFine file is needed. The matching vanilla Minecraft version must already exist in the Minecraft folder selected in Settings, and a compatible Java executable must be available. OptiFine runs as a standalone loader and does not provide Fabric or Forge mod support. The installer is obtained directly from [OptiFine](https://optifine.net/downloads) and is not redistributed with AI Launcher. The separate OptiFine action remains available for opening a local installer.

Accounts supports a local PNG skin and head preview for each offline username. For a 64×64 skin, choose **Install skin resource pack**, select an instance, and enable AI-Launcher-Skin in Minecraft’s Resource Packs menu. This requires a local modern Minecraft client with resource format 65 or newer. The pack replaces default skin textures locally, including those of other players using defaults. It does not change a Microsoft profile.

Offline usernames can be saved and selected locally. Microsoft premium sign-in is unavailable. Removing an instance removes its entry from the list and keeps its data folder.

## Playing

Install the desired Minecraft version in an existing Minecraft installation. In Settings, select its folder containing `versions`, `libraries`, and `assets`. Create an offline account, choose an instance matching the installed version, then click **Play**. Fabric, Forge and NeoForge must already be installed in the source folder. OptiFine is installed from the instance form. A Modrinth pack creates an instance with the version and loader from its manifest. The instance keeps its own mods and saves. Java is located from the instance setting, the local Minecraft runtime, the Java bundled in the AppImage, `JAVA_HOME`, the system Java folders, or PATH. Set the Java executable in the instance if needed.

Play uses existing local game files. The launcher does not download Minecraft. Offline accounts do not provide access to servers requiring Microsoft authentication.

## Launcher updates

The launcher checks the latest GitHub release on startup. When a newer version is available, open Settings and choose **Download and open installer**. The Windows launcher exits after opening the installer.

On Linux the AppImage updates itself and DEB users are shown the install command. Public releases can be checked without GitHub CLI. An optional signed-in GitHub CLI can be configured in Settings for private repositories.

## Architecture

```text
src/                  Application entry point, UI, local storage, translations
translations/         English and Polish JSON dictionaries
docs/release-notes/   Text published with each release
resources/            Embedded logo, Inter font, icons and Qt resources
packaging/            Windows version resources and Linux desktop entry
scripts/              Icon, installer and Linux packaging scripts
.github/workflows/    Tagged and manual release builds
```

Qt Widgets provides the UI, Qt JSON handles local data, and Qt Network handles metadata and downloads. Qt SVG renders the logo and navigation icons. The bundled miniz library reads modpack archives, and libwebp decodes WebP previews. The libwebp source archive is bundled for offline builds. CMake manages the build.

Data is stored under the platform's Documents directory in `AI Launcher`. The app creates `instances/` and `cache/` on first launch. Settings and profiles are saved as `config.json` and `instances.json`.

## Build locally

Install CMake 3.21 or newer, a C++17 compiler, and Qt 6.4 or newer with Widgets, Network, SVG, and Concurrent.

### Windows

Install Visual Studio Build Tools with the C++ desktop workload and a matching Qt MSVC 64-bit kit. From a developer terminal, substitute your Qt installation path.

```powershell
cmake -S . -B build -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build --config Release
& "./build/Release/AI Launcher.exe"
```

To run outside the development environment, deploy the matching Qt libraries and plugins with `windeployqt`.

The base smoke test can be run with `ctest --test-dir build -C Release --output-on-failure`. Make sure the Qt kit's `bin` directory is on `PATH` when running tests on Windows.

### macOS

Install Xcode command line tools, CMake, and a matching Qt desktop kit.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/path/to/Qt
cmake --build build --parallel
open "build/AI Launcher.app"
```

### Ubuntu

```bash
sudo apt-get update
sudo apt-get install cmake g++ qt6-base-dev qt6-svg-dev qt6-qpa-plugins qt6-svg-plugins dpkg-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/ai-launcher
```

To build the self-contained AppImage, put a Qt kit's `qmake` on `PATH` and run `scripts/build-appimage.sh`. It downloads the packaging tools and Java runtimes, so it needs network access. Set `JAVA_VERSIONS="21 25"` for a smaller file.

## Releases

Download the Windows installer (`AI-Launcher-Setup.exe`), portable ZIP, macOS DMG, Linux AppImage, or Ubuntu DEB from [GitHub Releases](https://github.com/Diament5304v2/AI-Launcher/releases). Extract the Windows ZIP before running the executable.

The Windows installer uses a Polish or English wizard with a default installation location. It installs for the current user, offers to launch the app on completion, and provides an uninstaller. It leaves the Documents data folder intact. To build it locally, deploy the application and Qt runtime to `dist/windows`, then run `scripts/make-installer.ps1 -Compiler "C:/Program Files (x86)/NSIS/makensis.exe"` with NSIS installed.

The release workflow builds on tags matching `v*.*.*`. It can also be started manually with an existing version tag. Branch pushes and pull requests build and test without publishing. The Windows archive includes the Qt runtime, macOS uses a deployed app bundle, and Linux ships an AppImage (Ubuntu 22.04+, Qt and Java included) and a DEB (Ubuntu 24.04+, dependencies installed by apt). Both Linux packages are tested in clean Ubuntu containers.

## Implementation phases

1. **Foundation** — application shell, local profiles, localization and branding.
2. **Modrinth** — search, mod and pack installation, dependency handling and updates.
3. **Launching** — run existing local game installations with offline accounts.
4. **Future work** — managed game and loader installation, Microsoft sign-in and in-game skin support.
5. **Distribution** — exercise release packages on each platform and expand automated tests.

Microsoft Client ID support belongs to the account integration phase. The current base does not read a Client ID or perform sign-in.
