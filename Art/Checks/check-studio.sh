#!/bin/bash
# Native, offline verification for the small 0.4.3 Mac distribution.
# Pass a folder produced by bundle.py and an unused review directory.
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ $# != 2 || ! -d "$1/Cats" || -e "$2" ]]; then
    echo "Usage: Art/Checks/check-studio.sh COLLECTION FRESH_OUTPUT" >&2
    exit 2
fi
root=$(cd "$1" && pwd)
mkdir -p "$2"
results=$(cd "$2" && pwd)
version=$(python3 -B -c 'import json,sys;print(json.load(open(sys.argv[1]))["version"])' "$root/Cats/PetCatalog.json")
[[ "$version" =~ ^[0-9]+(\.[0-9]+){1,3}$ ]]
pack="$root/Shadow-Pets-$version.shadowpack"
test -f "$pack"
area="$(mktemp -d "$(getconf DARWIN_USER_TEMP_DIR)ShadowStudio.XXXXXXXX")"
trap 'rm -rf "$area"' EXIT
build="${SHADOW_SCRATCH:-$area}/pages/build"
products="$build/out/Products/Debug"
xcrun swift build --build-tests --scratch-path "$build" -j "${SHADOW_JOBS:-4}"
mkdir "$area/ShadowCore"
printf 'module ShadowCore { header "%s" export * }\n' "$PWD/Sources/ShadowCore/include/ShadowCore.h" \
    > "$area/ShadowCore/module.modulemap"
python3 -B Art/Creator/MakeMotion.py "$area/Fixtures" --test

run_fixture() {
    local name="$1"
    shift
    local app="$area/$name.app"
    mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
    cat > "$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.shadowcat.studio.$name</string>
<key>CFBundleExecutable</key><string>check</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSBackgroundOnly</key><true/>
</dict></plist>
PLIST
    ln -s "$root/Cats" "$app/Contents/Resources/Cats"
    cp -X Assets/Tangerine.png "$app/Contents/Resources/"
    xcrun swiftc -enable-testing -parse-as-library -target "$(uname -m)-apple-macos14.0" \
        -I "$area/ShadowCore" -I "$products" -o "$app/Contents/MacOS/check" "Art/Checks/$name.swift" \
        "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
    "$app/Contents/MacOS/check" "$@"
}
run_fixture Library043 "$root/Cats" "$pack" "$area"
run_fixture FamilyBatch "$root/Cats" "$pack" "$area"
run_fixture FamilyInterface "$pack" "$results/Interface"
run_fixture Editor043 "$area/Fixtures" "$results"
run_fixture Cursors043 "$results/Cursors.png"
run_fixture VolumeChecks "$PWD/Assets"
