#!/bin/bash
# Hidden, app-owned views only. Use a new scratch folder containing Collection/
# prepared as described in Art/Pipeline/Living/README.md.
set -euo pipefail
cd "$(dirname "$0")/../.."
root="$PWD"
area="${1:?Pass a scratch folder with Collection/}"
work=$(cd "$area" && pwd)
report=$(mktemp -d "$work/DeskTests.XXXXXXXX")
printf 'Test results in %s\n' "$report"
python3 -B Art/Checks/living_preview.py "$work" --check-inputs
build="$work/pages/build"
xcrun swift build --build-tests --scratch-path "$build" -j "${SHADOW_JOBS:-2}"
product="$build/out/Products/Debug"
if [[ ! -d "$product" ]]; then product="$build/debug"; fi
module="$report/include"
mkdir "$module"
cp Sources/ShadowCore/include/*.h "$module/"
echo 'module ShadowCore { header "ShadowCore.h" export * }' > "$module/module.modulemap"
core="$product/ShadowCore.o"
mac=("$product"/ExecutableModules/ShadowMac-*-testable.o)
[[ -f "$core" && -f "${mac[0]}" && ${#mac[@]} -eq 1 ]] || { echo "Use the Swift Build testable product with Xcode 26 or newer."; exit 2; }

for fixture in LivingLifecycle LivingOverlay LivingRoom DeskPractice StudioDetail; do
    folder="$report/$fixture.app/Contents"
    mkdir -p "$folder/MacOS" "$folder/Resources"
    mode=LSUIElement
    if [[ "$fixture" == LivingOverlay ]]; then mode=LSBackgroundOnly; fi
    cat > "$folder/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>CFBundleIdentifier</key><string>local.shadowcat.test.$fixture</string>
<key>CFBundleExecutable</key><string>check</string><key>CFBundleName</key><string>$fixture</string>
<key>CFBundlePackageType</key><string>APPL</string><key>$mode</key><true/></dict></plist>
PLIST
    exe="$folder/MacOS/check"
    xcrun swiftc -enable-testing -parse-as-library -target "$(uname -m)-apple-macos14.0" \
        -module-name "${fixture}Host" -I "$module" -I "$product" \
        -o "$exe" "Art/Checks/$fixture.swift" "${mac[0]}" "$core" -lc++
    if [[ "$fixture" == LivingLifecycle ]]; then
        "$exe" "$work/Collection" | tee "$report/$fixture.log"
        continue
    fi
    resources="$folder/Resources"
    cp -Rc "$work/Collection/Cats" "$resources/"
    cp -X Assets/Tangerine.png "$resources/"
    for stage in Rooms Living; do
        python3 -B "Art/Pipeline/$stage/stage.py" "$resources/$stage"
    done
    python3 -B Art/Pipeline/Audio/stage.py "$resources/Sounds"
    cp -X Assets/Sounds/{meow,purr}.wav "$resources/Sounds/"
    if [[ "$fixture" == StudioDetail ]]; then
        "$exe" "$root/Assets/Cats" "$root/Art/Creator/Details" "$report/$fixture" | tee "$report/$fixture.log"
    else
        "$exe" "$report/$fixture" | tee "$report/$fixture.log"
    fi
done
