#!/usr/bin/env bash
# Runs inside a clean Ubuntu container: test-linux-package.sh appimage|deb /path/to/dist
set -euo pipefail
kind="$1"
dist="$2"
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends xvfb xauth >/dev/null

if [ "$kind" = deb ]; then
    # Only the declared dependencies may be installed, which proves they are complete.
    apt-get install -y -qq --no-install-recommends "$dist"/*.deb >/dev/null
    program=(ai-launcher)
    expected_java="25"
else
    # Libraries an AppImage expects from the host; all are part of Ubuntu Desktop.
    apt-get install -y -qq --no-install-recommends ca-certificates libgl1 libegl1 libfontconfig1 \
        libfreetype6 libharfbuzz0b libfribidi0 libx11-6 libx11-xcb1 libxcb1 libsm6 libice6 libdbus-1-3 libglib2.0-0 >/dev/null
    chmod +x "$dist"/*.AppImage
    export APPIMAGE_EXTRACT_AND_RUN=1
    program=("$dist"/AI-Launcher-x86_64.AppImage)
    expected_java="8 17 21 25"
fi

# The X11 run exercises the same platform plugin users get on a desktop.
xvfb-run -a "${program[@]}" --smoke-test
found="$(xvfb-run -a "${program[@]}" --list-java)"
echo "$found"
for version in $expected_java; do
    grep -q "^$version " <<<"$found" || { echo "Java $version was not found"; exit 1; }
    path="$(grep -m1 "^$version " <<<"$found" | cut -d' ' -f2-)"
    # A bundled runtime only exists while the AppImage is mounted, so check it for packages only.
    if [ "$kind" = deb ]; then "$path" -version; fi
done

if [ "$kind" = appimage ]; then
    # Start every bundled runtime once to prove it works on this system.
    cd "$(mktemp -d)"
    "${program[0]}" --appimage-extract >/dev/null
    for version in $expected_java; do
        "squashfs-root/usr/lib/ai-launcher/jre/$version/bin/java" -version
    done
fi
