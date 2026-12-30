#!/bin/bash
# Regenerate the three live pond bodies and their native picker portraits.
set -euo pipefail
cd "$(dirname "$0")/../../.."
if [[ $# != 1 || -e "$1" || -L "$1" ]]; then
    echo 'Usage: pond.sh FRESH_OUTPUT' >&2
    exit 2
fi
root="$PWD"
here="$root/Art/Pipeline/Animals"
python="${PYTHON:-python3}"
pets=(Lotus Kiwi Shelly)
mkdir -p "$1/Cats" "$1/Proof"
out="$(cd "$1" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
export VECLIB_MAXIMUM_THREADS=1 OPENBLAS_NUM_THREADS=1
"$python" -B "$here/sculpt.py" Assets/Cats "$out/Cats" "${pets[@]}"
xcrun swift build --build-tests --scratch-path "$work/build" -j "${SHADOW_JOBS:-2}"
products="$work/build/out/Products/Debug"
app="$work/Pond.app"
mkdir -p "$work/ShadowCore" "$app/Contents/MacOS" "$app/Contents/Resources"
printf 'module ShadowCore {header "%s" export *}\n' "$root/Sources/ShadowCore/include/ShadowCore.h" > "$work/ShadowCore/module.modulemap"
cat >"$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.shadowcat.validation.pond</string>
<key>CFBundleExecutable</key><string>review</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSBackgroundOnly</key><true/>
</dict></plist>
PLIST
ln -s "$root/Assets/Cats" "$app/Contents/Resources/Cats"
xcrun swiftc -parse-as-library -target "$(uname -m)-apple-macos14.0" -enable-testing \
    -I "$work/ShadowCore" -I "$products" -o "$app/Contents/MacOS/review" \
    "$here/Review.swift" "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
mkdir "$work/home"
HOME="$work/home" CFFIXED_USER_HOME="$work/home" "$app/Contents/MacOS/review" "$out/Cats" "$out/Proof" "${pets[@]}"
for name in "${pets[@]}"; do mv "$out/Proof/$name.png" "$out/Cats/"; done
"$python" -B Art/Checks/Pond070.py "$out/Cats"
echo "Check the native turnarounds in $out/Proof and the 144-pixel thumbnails in $out/Cats."
