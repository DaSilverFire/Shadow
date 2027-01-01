#!/bin/bash
# Native, offline verification for the small 0.7.1 Mac distribution.
# Pass a folder produced by bundle.py and an unused review directory.
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ $# -lt 2 || $# -gt 3 || ! -d "${1:-}/Cats" || -e "${2:-}" || ( $# == 3 && "${3:-}" != --showcase && "${3:-}" != --library && "${3:-}" != --wild ) ]]; then
    echo "Usage: Art/Checks/check-studio.sh COLLECTION FRESH_OUTPUT [--library|--showcase|--wild]" >&2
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

run_fixture() {
    local name="$1"
    shift
    local app="$area/$name.app"
    if [[ -x "$app/Contents/MacOS/check" ]]; then
        "$app/Contents/MacOS/check" "$@"
        return
    fi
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
    ln -s "$PWD/Art/Rooms" "$app/Contents/Resources/Rooms"
    python3 -B Art/Pipeline/Audio/stage.py "$app/Contents/Resources/Sounds"
    cp -X Assets/Sounds/meow.wav "$app/Contents/Resources/Sounds/"
    cp -X Assets/Tangerine.png "$app/Contents/Resources/"
    local opt="-Onone"
    if [[ "$name" == ArtPaperBounds ]]; then opt="-O"; fi
    xcrun swiftc "$opt" -enable-testing -parse-as-library -target "$(uname -m)-apple-macos14.0" \
        -I "$area/ShadowCore" -I "$products" -o "$app/Contents/MacOS/check" "Art/Checks/$name.swift" \
        "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
    "$app/Contents/MacOS/check" "$@"
}
# Run the offscreen, local-only Wild Studio tests. Use the previous
# Collection as a separate optional fixture for installed model upgrades.
if [[ "${3:-}" == --wild ]]; then
    [[ "$version" == 0.5.1 || "$version" == 0.5.2 ]]
    run_fixture WildChecks "$PWD/Assets/Cats" "$PWD/Art/Creator/WildStudio"
    run_fixture Overlay051 "$PWD/Assets/Cats"
    run_fixture FoxFaces "$PWD/Assets/Cats" "$results/Foxes.png"
    run_fixture GroomViews "$PWD/Assets/Cats" "$results/Recipes" --recipes
    run_fixture GroomViews "$PWD/Assets/Cats" "$results/Tails" --tails
    run_fixture GroomViews "$PWD/Assets/Cats" "$results/Brush" --brush
    if [[ -n "${SHADOW_PREVIOUS_COLLECTION:-}" ]]; then
        run_fixture Refresh051 "$SHADOW_PREVIOUS_COLLECTION/Cats/PetCatalog.json" \
            "$SHADOW_PREVIOUS_COLLECTION/Shadow-Pets-0.5.0.shadowpack" "$root/Cats" "$pack" "$area"
    fi
    exit 0
fi

# Regenerate the Studio examples without running the full interaction suite.
if [[ "${3:-}" == --showcase ]]; then
    command -v ffmpeg >/dev/null
    run_fixture HearthOutfits "$results/Lookbook"
    run_fixture HearthGallery "$PWD/Assets/Cats" "$results/Hearth050.png"
    run_fixture HearthReel "$PWD/Assets/Cats" | ffmpeg -v error -xerror -filter_threads 2 \
        -f rawvideo -pixel_format bgra -video_size 1280x720 -framerate 30 -i - \
        -c:v libx264 -threads 3 -crf 16 -pix_fmt yuv420p -movflags +faststart "$results/Studio050.mp4"
    ffmpeg -v error -xerror -threads 2 -i "$results/Studio050.mp4" -f null -
    run_fixture HearthReel "$PWD/Assets/Cats" --drawing | ffmpeg -v error -xerror -filter_threads 2 \
        -f rawvideo -pixel_format bgra -video_size 1280x720 -framerate 30 -i - \
        -c:v libx264 -threads 3 -crf 16 -pix_fmt yuv420p -movflags +faststart "$results/Drawing050.mp4"
    ffmpeg -v error -xerror -threads 2 -i "$results/Drawing050.mp4" -f null -
    run_fixture HearthReel "$PWD/Assets/Cats" --custom | ffmpeg -v error -xerror -filter_threads 2 \
        -f rawvideo -pixel_format bgra -video_size 1280x720 -framerate 30 -i - \
        -c:v libx264 -threads 3 -crf 16 -pix_fmt yuv420p -movflags +faststart "$results/Custom050.mp4"
    ffmpeg -v error -xerror -threads 2 -i "$results/Custom050.mp4" -f null -
    run_fixture CustomViews "$PWD/Assets/Cats" "$results/Body" "$PWD/Art/Creator/CustomStudio"
    exit 0
fi

run_fixture Library043 "$root/Cats" "$pack" "$area"
run_fixture FamilyBatch "$root/Cats" "$pack" "$area"
if [[ "${3:-}" == --library ]]; then exit 0; fi
python3 -B Art/Creator/MakeMotion.py "$area/Fixtures" --test
run_fixture FamilyInterface "$pack" "$results/Interface"
run_fixture Editor043 "$area/Fixtures" "$results"
run_fixture Cursors043 "$results/Cursors.png"
run_fixture CustomChecks "$PWD/Assets/Cats" "$area/CustomExports"
run_fixture MakerChecks "$results/Creator"
run_fixture ArtPaperBounds "$PWD/Assets/Cats"
run_fixture ArtStudioChecks "$results/ArtStudio" "$PWD/Assets/Cats"
run_fixture SoundChecks "$PWD/Assets/Cats"
run_fixture VolumeChecks "$PWD/Assets"

run_fixture Rooms3D "$results/Rooms" "$PWD/Assets/Cats"
run_fixture PhotoChecks "$results/Photo" "$PWD/Assets/Cats"
run_fixture HearthChecks "$results/Studio"
