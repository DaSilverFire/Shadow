#!/bin/bash
# Sign inside out. The downloader retains its sandbox. Shadow obtains no
# extra rights. An ad-hoc identity is only useful for local verification.
set -euo pipefail
source="$1"
bundle="$2"
fw="$bundle/Contents/Frameworks/Sparkle.framework"
[[ -d "$bundle/Contents/MacOS" && ! -e "$fw" ]] || exit 2
mkdir -p "$bundle/Contents/Frameworks" "$bundle/Contents/Resources"
ditto --noextattr --norsrc "$source/Sparkle.framework" "$fw"
cp -X "$source/LICENSE" "$bundle/Contents/Resources/Sparkle-LICENSE.txt"
identity="${SHADOW_SIGN:--}"
flags=(--force --sign "$identity")
if [[ "$identity" == - ]]; then
    # Local development has no team identifier for nested frameworks.
    flags+=(--timestamp=none)
else
    flags+=(--options runtime --timestamp)
fi
ver="$fw/Versions/B"
codesign "${flags[@]}" "$ver/XPCServices/Installer.xpc"
codesign "${flags[@]}" --preserve-metadata=entitlements "$ver/XPCServices/Downloader.xpc"
codesign "${flags[@]}" "$ver/Autoupdate"
codesign "${flags[@]}" "$ver/Updater.app"
codesign "${flags[@]}" "$fw"
codesign "${flags[@]}" "$bundle"
codesign --verify --deep --strict "$bundle"
