# AI Launcher

A cross-platform Minecraft launcher foundation built with C++17 and Qt 6 Widgets.

[Download Windows installer](https://github.com/Diament5304v2/AI-Launcher/releases/latest/download/AI-Launcher-Setup.exe) · [GitHub Releases](https://github.com/Diament5304v2/AI-Launcher/releases)

## Current scope

The launcher includes a dark desktop interface, live English and Polish localization, persistent settings, local instance creation and editing, and a session activity log.

Minecraft release versions and Fabric, Forge and NeoForge loader versions can be selected from dropdowns populated from their metadata services. Manual entry remains available when the services are offline.

The Mods page imports local JAR files into the selected instance, enables or disables them, and checks Modrinth for compatible release updates. Updates can be applied individually or together. The check sends file identifiers to Modrinth. Mods not recognized by Modrinth cannot be updated automatically. Required dependencies are not installed automatically.

Offline usernames can be saved and selected locally. Microsoft premium sign-in is unavailable. Game installation and launching, loader installation, and Java detection are also not implemented yet. Removing an instance removes its entry from the list and keeps its data folder.

## Architecture

```text
src/                  Application entry point, UI, local storage, translations
translations/         English and Polish JSON dictionaries
resources/            Embedded SVG logo, PNG, ICO, ICNS and Qt resources
packaging/            Windows version resources and Linux desktop entry
scripts/              Windows icon regeneration script
.github/workflows/    Tagged and manual release builds
```

Qt Widgets provides the UI, Qt JSON handles local data, and Qt Network is linked for the upcoming integration work. Qt SVG renders the logo and navigation icons. CMake manages the build.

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
sudo apt-get install cmake g++ qt6-base-dev qt6-svg-dev dpkg-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/"AI Launcher"
```

## Releases

Download the Windows installer (`AI-Launcher-Setup.exe`), portable ZIP, macOS DMG, or Ubuntu DEB from [GitHub Releases](https://github.com/Diament5304v2/AI-Launcher/releases). Extract the Windows ZIP before running the executable.

The Windows installer uses a Polish or English wizard with a default installation location. It installs for the current user, offers to launch the app on completion, and provides an uninstaller. It leaves the Documents data folder intact. To build it locally, deploy the application and Qt runtime to `dist/windows`, then run `scripts/make-installer.ps1 -Compiler "C:/Program Files (x86)/NSIS/makensis.exe"` with NSIS installed.

The release workflow builds on tags matching `v*.*.*`. It can also be started manually with an existing version tag. The Windows archive includes the Qt runtime, macOS uses a deployed app bundle, and Ubuntu packages the application as a DEB.

## Implementation phases

1. **Foundation** — application shell, local profiles, localization and branding.
2. **Game installation** — game downloads, Java selection and loader installation for Vanilla, Fabric, Forge and NeoForge.
3. **Modrinth** — expand installed-mod management with search and dependency handling.
4. **Accounts and launching** — Microsoft account integration and game process management.
5. **Distribution** — exercise release packages on each platform and expand automated tests.

Microsoft Client ID support belongs to the account integration phase. The current base does not read a Client ID or perform sign-in.
