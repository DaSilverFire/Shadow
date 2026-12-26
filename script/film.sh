#!/usr/bin/env bash
# Films Shadow with the app's own engine and renderer, for Docs. Needs ffmpeg.
# Give a folder to have the films put there instead.
set -euo pipefail
cd "$(dirname "$0")/.."
out="${1:-Docs}"
area="$(mktemp -d "${TMPDIR:-/tmp}/shadow-film.XXXXXX")"
trap 'rm -rf "$area"' EXIT
mkdir -p "$area/ShadowCore" "$out"
printf 'module ShadowCore { header "%s" export * }\n' "$PWD/Sources/ShadowCore/include/ShadowCore.h" \
  > "$area/ShadowCore/module.modulemap"
for f in Companion Model Atlas Fingers; do
  "${CXX:-clang++}" -std=c++17 -O2 -I Sources/ShadowCore/include -c "Sources/ShadowCore/$f.cpp" -o "$area/$f.o" &
done
wait
xcrun swiftc -O -I "$area/ShadowCore" -o "$area/film" Tests/Art/Film/main.swift Sources/ShadowMac/CatRenderer.swift \
  Sources/ShadowMac/PointerMark.swift Sources/ShadowMac/Catalog.swift "$area"/*.o -lc++
cat="${SHADOW_CAT:-Assets/Cats/Shadow.cat}"
for pair in turns:Turns falls:Falls gestures:Gestures sleep:Sleep; do
  "$area/film" "$cat" "${pair%%:*}" | ffmpeg -loglevel error -y -f rawvideo -pixel_format bgra -video_size 1344x856 \
    -framerate 60 -i - -an -c:v libx264 -preset slow -crf 20 -pix_fmt yuv420p -movflags +faststart "$out/${pair##*:}.mp4" &
done
wait
ls -l "$out"/{Turns,Falls,Gestures,Sleep}.mp4
