#!/usr/bin/env bash
# Run the real Mac renderer and Play view in a temporary fixture, without installing the app.
set -euo pipefail
cd "$(dirname "$0")/../.."
area="$(mktemp -d "$(getconf DARWIN_USER_TEMP_DIR)ShadowChecks.XXXXXXXX")"
trap 'rm -rf "$area"' EXIT
build="${SHADOW_SCRATCH:-$area}/pages/build"
app="$area/Check.app"
products="$build/out/Products/Debug"
mkdir -p "$area/ShadowCore" "$app/Contents/MacOS" "$app/Contents/Resources"
xcrun swift build --build-tests --scratch-path "$build" -j "${SHADOW_JOBS:-4}"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.shadowcat.petchecks</string>
<key>CFBundleExecutable</key><string>check</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSBackgroundOnly</key><true/>
</dict></plist>
PLIST
ln -s "$PWD/Assets/Cats" "$app/Contents/Resources/Cats"
ln -s "$PWD/Art/Rooms" "$app/Contents/Resources/Rooms"
python3 -B Art/Pipeline/Audio/stage.py "$app/Contents/Resources/Sounds"
cp -X Assets/Tangerine.png "$app/Contents/Resources/"
printf 'module ShadowCore { header "%s" export * }\n' "$PWD/Sources/ShadowCore/include/ShadowCore.h" \
  > "$area/ShadowCore/module.modulemap"
optimization=-Onone
if [[ "${1:-}" == --set-frames || "${SHADOW_OPTIMIZE_CHECKS:-0}" == 1 ]]; then optimization=-O; fi
xcrun swiftc "$optimization" -enable-testing -parse-as-library -target "$(uname -m)-apple-macos14.0" \
  -I "$area/ShadowCore" -I "$products" -o "$app/Contents/MacOS/check" \
  Art/Checks/PetMac.swift Art/Checks/EdgeChecks.swift Art/Checks/ZoomChecks.swift Art/Checks/DreamChecks.swift \
  Art/Checks/LookChecks.swift Art/Checks/MouthChecks.swift Art/Checks/UpdateChecks.swift Art/Checks/FamilyChecks.swift Art/Checks/SetChecks.swift \
  Art/Checks/GameModeChecks.swift Art/Checks/ExchangeChecks.swift Art/Checks/LoadingChecks.swift \
  Art/Checks/ArrowChecks.swift Art/Checks/PaperChecks.swift Art/Checks/ShakeChecks.swift \
  Art/Checks/ClickChecks.swift Art/Checks/SpaceChecks.swift Art/Checks/PlayChecks.swift Art/Checks/FreeRoamChecks.swift Art/Checks/VideoChecks.swift \
  "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
"$app/Contents/MacOS/check" "$@"
