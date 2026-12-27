#!/usr/bin/env bash
# Export independent Blender scenes or the Metal-rendered creator artwork.
set -euo pipefail
cd "$(dirname "$0")/../../.."
base="$PWD"
here="$base/Art/Pipeline/Looks"
if [[ $# -lt 2 || ( "$1" != scenes && "$1" != gallery && "$1" != tracks && "$1" != models && "$1" != fittings ) ]]; then
    echo "Usage: Art/Pipeline/Looks/export.sh scenes|gallery|tracks|models|fittings new-folder [recipe keys...]" >&2
    exit 2
fi
mode="$1"
out="$2"
shift 2
[[ ! -e "$out" ]] || { echo "Choose an unused output directory." >&2; exit 2; }
mkdir -p "$out"
out="$(cd "$out" && pwd)"
stage="$(mktemp -d "$(getconf DARWIN_USER_TEMP_DIR)ShadowCreator.XXXXXXXX")"
trap 'rm -rf "$stage"' EXIT

if [[ "$mode" = gallery || "$mode" = models || "$mode" = fittings ]]; then
    renderer="$here/Gallery.swift"
    if [[ "$mode" = models ]]; then
        renderer="$here/../Animals/Review.swift"
        mkdir "$out/Cats" "$out/Proof"
        "${PYTHON:-python3}" -B "$here/../Animals/sculpt.py" "$base/Assets/Cats" "$out/Cats" "$@"
    elif [[ "$mode" = fittings ]]; then
        renderer="$here/../Animals/Fittings.swift"
    fi
    app="$stage/Gallery.app"
    products="$stage/build/out/Products/Debug"
    mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" "$stage/ShadowCore"
    xcrun swift build --build-tests --scratch-path "$stage/build" -j 4
    cat >"$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.shadowcat.gallery</string>
<key>CFBundleExecutable</key><string>gallery</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSBackgroundOnly</key><true/>
</dict></plist>
PLIST
    ln -s "$base/Assets/Cats" "$app/Contents/Resources/Cats"
    printf 'module ShadowCore { header "%s" export * }\n' "$base/Sources/ShadowCore/include/ShadowCore.h" > "$stage/ShadowCore/module.modulemap"
    xcrun swiftc -parse-as-library -target "$(uname -m)-apple-macos14.0" -enable-testing \
        -I "$stage/ShadowCore" -I "$products" -o "$app/Contents/MacOS/gallery" "$renderer" \
        "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
    if [[ "$mode" = models ]]; then
        keys=()
        for model in "$out/Cats"/*.cat; do keys+=("$(basename "$model" .cat)"); done
        "$app/Contents/MacOS/gallery" "$out/Cats" "$out/Proof" "${keys[@]}"
        for key in "${keys[@]}"; do mv "$out/Proof/$key.png" "$out/Cats/"; done
        exit
    elif [[ "$mode" = fittings ]]; then
        if [[ $# = 0 ]]; then set -- all; fi
        "$app/Contents/MacOS/gallery" "$out" "$@"
        exit
    fi
    "$app/Contents/MacOS/gallery" "$out"
    "$app/Contents/MacOS/gallery" "$out" --look-turns
    "$app/Contents/MacOS/gallery" "$out" --roam-board
    "$app/Contents/MacOS/gallery" "$out" --clockwork
    "$app/Contents/MacOS/gallery" "$out" --sets
    "$app/Contents/MacOS/gallery" "$out" --families
    "$app/Contents/MacOS/gallery" "$out" --arrivals
    if command -v ffmpeg >/dev/null; then
        movie() {
            "$app/Contents/MacOS/gallery" "$out" "$1" | ffmpeg -v error -f rawvideo -s 1280x720 \
                -pix_fmt rgba -r 60 -i pipe:0 -an -c:v libx264 -crf 15 -pix_fmt yuv420p \
                -threads 3 -preset veryfast -movflags +faststart "$out/$2.mp4"
        }
        movie --roam RoamMemes
        movie --film Reactions35
        movie --faces Mouths
        movie --cats CatFaces
        movie --pop Pop
        movie --purr PurrPictures
        ffmpeg -v error -i "$out/PurrPictures.mp4" -i "$base/Art/Audio/Purr.wav" \
            -af "volume=12dB,adelay=300:all=1,apad" -shortest -c:v copy -c:a aac -b:a 128k \
            -movflags +faststart "$out/Purr.mp4"
        rm "$out/PurrPictures.mp4"
        movie --ears Ears
        movie --woodland NewPets
        movie --memes MemePictures
        ffmpeg -v error -i "$out/MemePictures.mp4" -i "$out/MemeAudio.wav" \
            -c:v copy -c:a aac -b:a 128k -movflags +faststart "$out/Memes.mp4"
        rm "$out/MemePictures.mp4" "$out/MemeAudio.wav"
        movie --encore EncorePictures
        ffmpeg -v error -i "$out/EncorePictures.mp4" -i "$out/EncoreAudio.wav" \
            -c:v copy -c:a aac -b:a 128k -movflags +faststart "$out/Memes37.mp4"
        rm "$out/EncorePictures.mp4" "$out/EncoreAudio.wav"
    fi
    exit
fi

"${CXX:-clang++}" -std=c++17 -O2 -Wall -Wextra -Werror \
    -I Sources/ShadowCore -I Sources/ShadowCore/include Sources/ShadowCore/*.cpp \
    "$here/Export.cpp" -o "$stage/export"
tracks="$stage/tracks"
[[ "$mode" != tracks ]] || tracks="$out"
"$stage/export" "$base/Assets/Cats" "$tracks" --families "$@"
if [[ "$mode" = tracks ]]; then exit; fi
if [[ $# = 0 ]]; then
    for dir in "$tracks"/*; do set -- "$@" "$(basename "$dir")"; done
fi
classic=()
families=()
for key in "$@"; do
    [[ "$key" != */* && -f "$tracks/$key/model.txt" ]] || { echo "Unknown recipe: $key" >&2; exit 2; }
    # The new meshes have all 59 slots sampled from the native actor.
    # Older meshes keep the original Actions and add the extra takes.
    if grep -q '^158 ' "$tracks/$key/model.txt"; then
        families+=("$key")
    else
        classic+=("$key")
    fi
done
blender="${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}"
run_scene() {
    local task="$1"; shift
    "$blender" --background --factory-startup --disable-autoexec --python-exit-code 1 \
        --python "$here/$task" -- "$@"
}
mkdir "$out/Blender" "$out/Proof"
if (( ${#classic[@]} )); then
    run_scene bake.py "$base/Art/Blender" "$tracks" "$out/Blender" "${classic[@]}"
    run_scene bake.py "$base/Art/Blender" "$tracks" "$out/Blender" --verify "${classic[@]}"
    mkdir "$stage/fitted"
    run_scene canine.py "$out/Blender" "$tracks" "$stage/fitted" "${classic[@]}"
    run_scene canine.py "$out/Blender" "$tracks" "$stage/fitted" --verify "${classic[@]}"
    for dog in "$stage/fitted"/*.blend; do
        [[ ! -f "$dog" ]] || mv "$dog" "$out/Blender/"
    done
fi
if (( ${#families[@]} )); then
    run_scene ../Animals/scenes.py "$base/Art/Blender" "$base/Assets/Cats" "$tracks" "$out/Blender" "${families[@]}"
    run_scene ../Animals/scenes.py "$base/Art/Blender" "$base/Assets/Cats" "$tracks" "$out/Blender" --verify "${families[@]}"
fi
run_scene proof.py "$tracks" "$out/Blender" "$out/Proof" "$@"
mkdir "$out/Costumes" "$out/CostumeProof"
run_scene costumes.py "$out/Blender" "$tracks" "$out/Costumes" --families "$@"
run_scene costumes.py "$out/Blender" "$tracks" "$out/Costumes" --verify "$out/CostumeProof" --families "$@"
