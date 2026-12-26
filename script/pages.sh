#!/usr/bin/env bash
# Draws the app's real pages off screen, with every cat, by day and by night:
#   script/pages.sh <folder for the pictures> <what> ...
# <what> is place:page:cat:light|dark[:WxH][:flag...], such as window:play:Mochi:dark:762x500 or
# panel:settings:Shadow:light:apps. The flags are listed in Tests/Pages/main.swift. Or it is one of the
# trials in live.swift: hits, keys, live, letter, quiet, focus.
# SHADOW_SCRATCH is a folder for build products, outside of any synced folder.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
[[ $# -gt 1 ]] || { sed -n '2,8p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
work="${SHADOW_SCRATCH:-${TMPDIR:-/tmp}/shadow-pages}/pages"
products="$work/build/out/Products/Debug"
bundle="$work/Look.app"
mkdir -p "$work/ShadowCore" "$bundle/Contents/MacOS" "$bundle/Contents/Resources" "$1"
out="$(cd "$1" && pwd)"; shift
(cd "$root" && xcrun swift build --build-tests --scratch-path "$work/build" -j "${SHADOW_JOBS:-4}" >"$work/build.log" 2>&1) \
  || { grep -E "error" "$work/build.log" | sort -u | head -40 >&2; exit 1; }
cat >"$bundle/Contents/Info.plist" <<'P'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>CFBundleIdentifier</key><string>local.shadowcat.look</string><key>CFBundleExecutable</key><string>look</string><key>CFBundlePackageType</key><string>APPL</string><key>LSBackgroundOnly</key><true/></dict></plist>
P
ln -sfn "$root/Assets/Cats" "$bundle/Contents/Resources/Cats"
cp "$root/Assets/Tangerine.png" "$bundle/Contents/Resources/"
printf 'module ShadowCore { header "%s" export * }\n' "$root/Sources/ShadowCore/include/ShadowCore.h" >"$work/ShadowCore/module.modulemap"
xcrun swiftc -Onone -enable-testing -suppress-warnings -target "$(uname -m)-apple-macos14.0" -I "$work/ShadowCore" -I "$products" \
  -o "$bundle/Contents/MacOS/look" "$root"/Tests/Pages/*.swift \
  "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
printf '%s\n' "$@" | xargs -n 4 -P 3 "$bundle/Contents/MacOS/look" "$out"
# The settings each run made up for itself. macOS writes them some seconds later, and nobody has to
# wait for that.
(sleep 15; rm -f ~/Library/Preferences/local.shadowcat.look.tmp[0-9]*.plist) >/dev/null 2>&1 &
