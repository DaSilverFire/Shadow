#!/usr/bin/env bash
# Render only the public page assets. The user's running app and preferences stay untouched.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
cd "$here/../../.."
out="${1:?Supply a fresh output directory}"
if [[ -e "$out" ]]; then
    echo "Choose an unused folder to keep the previous renders safe." >&2
    exit 2
fi
node -e 'require("sharp")'
mkdir -p "$out"
out="$(cd "$out" && pwd)"
build="${SHADOW_SCRATCH:-$out/xc}/pages/build"
products="$build/out/Products/Debug"
app="$out/Showcase.app"
mkdir -p "$out"/{frames,ShadowCore} "$app/Contents/MacOS" "$app/Contents/Resources"
xcrun swift build --build-tests --scratch-path "$build" -j "${SHADOW_JOBS:-3}"
printf 'module ShadowCore { header "%s" export * }\n' "$PWD/Sources/ShadowCore/include/ShadowCore.h" > "$out/ShadowCore/module.modulemap"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.shadowcat.showcase</string>
<key>CFBundleExecutable</key><string>showcase</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSBackgroundOnly</key><true/>
</dict></plist>
PLIST
ln -s "$PWD/Assets/Cats" "$app/Contents/Resources/Cats"
cp -X Assets/Tangerine.png "$app/Contents/Resources/"
run="$app/Contents/MacOS/showcase"
xcrun swiftc -Onone -parse-as-library -enable-testing -target "$(uname -m)-apple-macos14.0" \
    -I "$out/ShadowCore" -I "$products" -o "$run" \
    "$here/../Tour"/{Paint,Players,Pages,Layers}.swift "$here"/*.swift \
    "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
"$run" "$out/frames"
node "$here/encode.cjs" "$out/frames" "$out/Showcase"
printf 'Finished the project page artwork in %s/Showcase\n' "$out"
