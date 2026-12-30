#!/usr/bin/env bash
# Builds dist/AI-Launcher-x86_64.AppImage with Qt and Java runtimes inside.
# Needs cmake, g++, curl, python3 and a Qt 6 kit whose qmake is on PATH (or set QMAKE).
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
work="$root/build/appimage"
appdir="$work/AppDir"
dist="$root/dist"
java_versions="${JAVA_VERSIONS:-8 17 21 25}"
export QMAKE="${QMAKE:-$(command -v qmake6 || command -v qmake)}"
export APPIMAGE_EXTRACT_AND_RUN=1

rm -rf "$appdir"
mkdir -p "$work/tools" "$dist"

cmake -S "$root" -B "$work/cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=OFF
cmake --build "$work/cmake" --parallel
DESTDIR="$appdir" cmake --install "$work/cmake"

fetch() { curl --fail --location --retry 3 --silent --show-error -o "$2" "$1"; }
base=https://github.com
fetch "$base/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage" "$work/tools/linuxdeploy"
fetch "$base/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage" "$work/tools/linuxdeploy-plugin-qt"
fetch "$base/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage" "$work/tools/appimagetool"
chmod +x "$work/tools/"*

# offscreen is bundled so the packaged application can be tested without a display.
(cd "$work" && PATH="$work/tools:$PATH" EXTRA_PLATFORM_PLUGINS=libqoffscreen.so \
    "$work/tools/linuxdeploy" --appdir "$appdir" --plugin qt \
    --desktop-file "$appdir/usr/share/applications/ai-launcher.desktop" \
    --icon-file "$appdir/usr/share/icons/hicolor/256x256/apps/ai-launcher.png")

# Java is added after linuxdeploy so the runtimes are copied exactly as published.
for version in $java_versions; do
    api="https://api.adoptium.net/v3/assets/latest/$version/hotspot?architecture=x64&image_type=jre&os=linux&vendor=eclipse"
    fetch "$api" "$work/jre-$version.json"
    read -r link checksum < <(python3 -I -c '
import json, sys
package = json.load(open(sys.argv[1]))[0]["binary"]["package"]
print(package["link"], package["checksum"])' "$work/jre-$version.json")
    fetch "$link" "$work/jre-$version.tar.gz"
    echo "$checksum  $work/jre-$version.tar.gz" | sha256sum --check --quiet
    target="$appdir/usr/lib/ai-launcher/jre/$version"
    mkdir -p "$target"
    tar -xzf "$work/jre-$version.tar.gz" -C "$target" --strip-components=1
done

ARCH=x86_64 "$work/tools/appimagetool" "$appdir" "$dist/AI-Launcher-x86_64.AppImage"
