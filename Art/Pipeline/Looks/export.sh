#!/usr/bin/env bash
# Export independent Blender scenes or the Metal-rendered creator artwork.
set -euo pipefail
cd "$(dirname "$0")/../../.."
base="$PWD"
here="$base/Art/Pipeline/Looks"
if [[ $# -lt 2 || ( "$1" != scenes && "$1" != gallery && "$1" != tracks && "$1" != models && "$1" != fittings && "$1" != riverside && "$1" != sets && "$1" != wardrobe && "$1" != grove ) ]]; then
    echo "Usage: Art/Pipeline/Looks/export.sh scenes|gallery|tracks|models|fittings|riverside|sets|wardrobe|grove new-folder [recipe keys...]" >&2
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

if [[ "$mode" = gallery || "$mode" = models || "$mode" = fittings || "$mode" = riverside || "$mode" = sets || "$mode" = wardrobe || "$mode" = grove ]]; then
    renderer="$here/Gallery.swift"
    if [[ "$mode" = models ]]; then
        renderer="$here/../Animals/Review.swift"
        mkdir "$out/Cats" "$out/Proof"
        "${PYTHON:-python3}" -B "$here/../Animals/sculpt.py" "$base/Assets/Cats" "$out/Cats" "$@"
    elif [[ "$mode" = grove ]]; then
        command -v ffmpeg >/dev/null || { echo "The film requires FFmpeg." >&2; exit 2; }
        renderer="$here/Grove.swift"
    elif [[ "$mode" = wardrobe ]]; then
        renderer="$here/Wardrobe.swift"
    elif [[ "$mode" = fittings ]]; then
        renderer="$here/../Animals/Fittings.swift"
    elif [[ "$mode" = riverside || "$mode" = sets ]]; then
        command -v ffmpeg >/dev/null || { echo "Riverside requires FFmpeg." >&2; exit 2; }
        renderer="$here/Riverside.swift"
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
    elif [[ "$mode" = grove ]]; then
        "$app/Contents/MacOS/gallery" "$out" --album
        if [[ "${1:-}" == --proof ]]; then
            "$app/Contents/MacOS/gallery" "$out" --proof
            exit
        fi
        "$app/Contents/MacOS/gallery" "$stage" |
            ffmpeg -nostdin -v error -f rawvideo -s 1280x720 -pix_fmt rgba -r 60 -i pipe:0 -an \
                -filter_threads 1 -c:v libx264 -threads 2 -preset veryfast -crf 15 -pix_fmt yuv420p "$stage/silent.mp4"
        ffmpeg -nostdin -v error -i "$stage/silent.mp4" -i "$stage/Grove.wav" -c:v copy -af volume=10dB \
            -c:a aac -b:a 128k -metadata title="Shadow 0.4.3 · Room to roam" -metadata artist=Shadow \
            -movflags +faststart "$out/FreeRoam043.mp4"
        ffmpeg -nostdin -v error -xerror -i "$out/FreeRoam043.mp4" -map 0:v -map 0:a -f null -
        exit
    elif [[ "$mode" = wardrobe ]]; then
        "$app/Contents/MacOS/gallery" "$out" "$base/Art/Creator/SetCatalog.json" --all
        exit
    elif [[ "$mode" = fittings ]]; then
        if [[ $# = 0 ]]; then set -- all; fi
        "$app/Contents/MacOS/gallery" "$out" "$@"
        exit
    elif [[ "$mode" = sets ]]; then
        "$app/Contents/MacOS/gallery" "$stage" --sets > "$stage/keys"
        if [[ $# = 0 ]]; then
            while IFS= read -r key; do set -- "$@" "$key"; done < "$stage/keys"
        fi
        for key in "$@"; do
            grep -Fxq -- "$key" "$stage/keys" || { echo "Unknown set $key" >&2; exit 2; }
            "$app/Contents/MacOS/gallery" "$stage" --set "$key" |
                ffmpeg -nostdin -v error -f rawvideo -s 1280x640 -pix_fmt rgba -r 60 -i pipe:0 -an \
                    -c:v libx264 -crf 15 -pix_fmt yuv420p -threads 2 -preset veryfast "$stage/$key.mp4"
            ffmpeg -nostdin -v error -i "$stage/$key.mp4" -i "$stage/$key.wav" -c:v copy -c:a aac \
                -b:a 96k -movflags +faststart "$out/$key.mp4"
        done
        exit
    elif [[ "$mode" = riverside ]]; then
        "$app/Contents/MacOS/gallery" "$out" --cast
        "$app/Contents/MacOS/gallery" "$stage" | ffmpeg -v error -f rawvideo -s 1280x720 \
            -pix_fmt rgba -r 60 -i pipe:0 -an -c:v libx264 -crf 15 -pix_fmt yuv420p \
            -threads 3 -preset veryfast "$stage/Pictures.mp4"
        ffmpeg -v error -i "$stage/Pictures.mp4" -i "$stage/Riverside.wav" \
            -c:v copy -c:a aac -b:a 128k -movflags +faststart "$out/Riverside.mp4"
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
