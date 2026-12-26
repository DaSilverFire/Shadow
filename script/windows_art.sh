#!/usr/bin/env bash
# Draws the small pictures of the Windows app anew, on a Mac: his icon, his head for the
# notification area and a dog's, the little signs about him and the toys. Needs Pillow. Run it after a change
# to Assets/Shadow.icns, to the signs in CatRenderer.swift or to Toys.swift. The letters are made
# by Art/Pipeline/letters.py.
set -euo pipefail
cd "$(dirname "$0")/.."
area="$(mktemp -d "${TMPDIR:-/tmp}/shadow-art.XXXXXX")"
trap 'rm -rf "$area"' EXIT
mkdir -p "$area/ShadowCore" "$area/signs"
printf 'module ShadowCore { header "%s" export * }\n' "$PWD/Sources/ShadowCore/include/ShadowCore.h" \
  > "$area/ShadowCore/module.modulemap"
for f in Companion Model Atlas Fingers; do
  "${CXX:-clang++}" -std=c++17 -O2 -I Sources/ShadowCore/include -c "Sources/ShadowCore/$f.cpp" -o "$area/$f.o" &
done
wait
xcrun swiftc -O -parse-as-library -I "$area/ShadowCore" -o "$area/draw" Art/Pipeline/Signs.swift \
  Sources/ShadowMac/CatRenderer.swift Sources/ShadowMac/Catalog.swift Sources/ShadowMac/Toys.swift \
  Sources/ShadowMac/PlayProps.swift Sources/ShadowMac/Yarn.swift Sources/ShadowMac/PointerMark.swift "$area"/*.o -lc++
"$area/draw" "$area/signs"
iconutil -c iconset -o "$area/Shadow.iconset" Assets/Shadow.icns
"${PYTHON:-python3}" Art/Pipeline/icons.py "$area/Shadow.iconset" "$area/signs" Assets/Shadow.ico Windows/Art
cp "$area/signs/Signs.png" "$area/signs/Toys.png" Windows/Art/
ls -l Assets/Shadow.ico Windows/Art
