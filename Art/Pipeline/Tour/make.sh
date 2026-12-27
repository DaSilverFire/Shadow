#!/usr/bin/env bash
# Build from the live Shadow engine. The app is never installed or activated.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
cd "$here/../../.."
dir="${1:?Supply a new working directory for the tour}"
step="${2:-all}"
if [[ "$step" == all && -e "$dir" ]]; then
    echo "Use a fresh directory for a full render." >&2
    exit 2
fi
mkdir -p "$dir"
dir="$(cd "$dir" && pwd)"
app="$dir/Tour.app"
run="$app/Contents/MacOS/tour"
pages="$dir/pages"
parts="$dir/parts"
mkdir -p "$pages" "$parts" "$dir/sounds" "$dir/Proof"
build_tour() {
    local build="${SHADOW_SCRATCH:-$dir/xc}/pages/build"
    local products="$build/out/Products/Debug"
    mkdir -p "$dir/ShadowCore" "$app/Contents/MacOS" "$app/Contents/Resources"
    xcrun swift build --build-tests --scratch-path "$build" -j "${SHADOW_JOBS:-4}"
    cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.shadowcat.tour</string>
<key>CFBundleExecutable</key><string>tour</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSBackgroundOnly</key><true/>
</dict></plist>
PLIST
    ln -sfn "$PWD/Assets/Cats" "$app/Contents/Resources/Cats"
    cp -X Assets/Tangerine.png "$app/Contents/Resources/"
    printf 'module ShadowCore { header "%s" export * }\n' "$PWD/Sources/ShadowCore/include/ShadowCore.h" \
      > "$dir/ShadowCore/module.modulemap"
    xcrun swiftc -O -whole-module-optimization -enable-testing -parse-as-library \
      -target "$(uname -m)-apple-macos14.0" -I "$dir/ShadowCore" -I "$products" -o "$run" \
      "$here"/*.swift "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
}
record_pages() {
    for scene in pets editor import settings panel room;do
        "$run" pages "$pages" "$scene"
    done
}
inspect_frames() {
    "$run" proof "$pages" all "$dir/Proof"
    "$run" wheel-proof "$dir/Proof"
    "$run" slime-proof "$dir/Proof"
}
encode_frames() {
    ffmpeg -v error -nostdin -y -f rawvideo -pix_fmt rgba -s:v "${3:-1920x1080}" -framerate 60 -i pipe:0 \
      -vf 'scale=out_color_matrix=bt709:out_range=tv,format=yuv420p' -an -c:v libx264 \
      -threads "${SHADOW_JOBS:-4}" -preset fast -crf 15 -g 120 -profile:v high \
      -color_primaries bt709 -color_trc bt709 -colorspace bt709 -movflags +faststart "$1"
    local count
    count="$(ffprobe -v error -select_streams v -show_entries stream=nb_frames -of csv=p=0 "$1")"
    test "$count" = "$(($2 * 60))"
}
render_tour() {
    "$run" list > "$dir/timing.txt"
    : > "$dir/parts.txt"
    while read -r scene seconds; do
        if [[ -z "${SHADOW_SCENES:-}" || " $SHADOW_SCENES " == *" $scene "* ]]; then
            echo "Rendering $scene" >&2
            "$run" movie "$pages" "$scene" | encode_frames "$parts/$scene.mp4" "$seconds"
        else
            test -s "$parts/$scene.mp4"
        fi
        printf "file 'parts/%s.mp4'\n" "$scene" >> "$dir/parts.txt"
    done < "$dir/timing.txt"
}
render_chase() {
    "$run" wheel "$pages" | encode_frames "$dir/Loading.mp4" 8
    "$run" slime "$pages" | encode_frames "$dir/Slime.mp4" 12
}
score_tour() {
    "$run" sounds "$dir/sounds"
    "${PYTHON:-python3}" "$here/Score.py" "$dir"
}
join_tour() {
    ffmpeg -v error -nostdin -y -f concat -safe 1 -i "$dir/parts.txt" -i "$dir/Music.wav" \
      -f ffmetadata -i "$dir/chapters.txt" -map 0:v:0 -map 1:a:0 -map_chapters 2 -map_metadata 2 \
      -c:v copy -c:a aac -b:a 192k -ar 48000 -movflags +faststart "$dir/Shadow.mp4"
    ffmpeg -v error -nostdin -i "$dir/Shadow.mp4" -map 0:v -map 0:a -f null -
    ffprobe -v error -show_entries stream=codec_name,channels,width,height,r_frame_rate,nb_frames,duration \
      -of compact "$dir/Shadow.mp4"
}
render_room() {
    local detail="$dir/playroom"
    mkdir -p "$detail"
    "$run" playroom-proof "$detail/Proof"
    "$run" playroom "$detail" | encode_frames "$detail/video.mp4" 12 1280x720
    "$run" sounds "$detail/sounds"
    "${PYTHON:-python3}" "$here/Score.py" "$detail" --playroom
    ffmpeg -v error -nostdin -y -i "$detail/video.mp4" -i "$detail/Music.wav" \
      -map 0:v:0 -map 1:a:0 -c:v copy -c:a aac -b:a 192k -ar 48000 \
      -metadata title="Shadow · The wind-up mouse" -metadata artist=Shadow -movflags +faststart "$dir/Playroom.mp4"
    ffmpeg -v error -nostdin -i "$dir/Playroom.mp4" -map 0:v -map 0:a -f null -
}
case "$step" in
    all) build_tour; record_pages; inspect_frames; render_chase; render_tour; score_tour; join_tour; render_room ;;
    build) build_tour ;;
    pages) record_pages ;;
    proof) inspect_frames ;;
    wheel) render_chase ;;
    playroom) render_room ;;
    scenes) render_tour ;;
    score) score_tour ;;
    join) join_tour ;;
    *) echo 'Choose all, build, pages, proof, wheel, playroom, scenes, score or join.' >&2; exit 2 ;;
esac
