#!/usr/bin/env bash
# Draws the small pictures of the Windows app anew, on a Mac: his icon, his head for the
# notification area for all six families, the little signs about him and the toys. Needs Pillow. Run it after a change
# to Assets/Shadow.icns, to the signs in CatRenderer.swift or to Toys.swift. The letters are made
# by Art/Pipeline/letters.py.
set -euo pipefail
cd "$(dirname "$0")/.."
area="$(mktemp -d "${TMPDIR:-/tmp}/shadow-art.XXXXXX")"
trap 'rm -rf "$area"' EXIT
mkdir -p "$area/ShadowCore" "$area/signs"
printf 'module ShadowCore { header "%s" export * }\n' "$PWD/Sources/ShadowCore/include/ShadowCore.h" \
  > "$area/ShadowCore/module.modulemap"
# Draw with the same symbols, compiled resources and model types as the Mac tests.
build="${SHADOW_ART_BUILD:-$area/build}"
products="$build/out/Products/Debug"
xcrun swift build --build-tests --scratch-path "$build" -j "${SHADOW_JOBS:-4}"
xcrun swiftc -enable-testing -parse-as-library -target "$(uname -m)-apple-macos14.0" \
  -I "$area/ShadowCore" -I "$products" -o "$area/draw" Art/Pipeline/Signs.swift \
  "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
"$area/draw" "$area/signs"
iconutil -c iconset -o "$area/Shadow.iconset" Assets/Shadow.icns
"${PYTHON:-python3}" Art/Pipeline/icons.py "$area/Shadow.iconset" "$area/signs" Assets/Shadow.ico Windows/Art
cp "$area/signs/Signs.png" "$area/signs/Toys.png" "$area/signs/Garden.png" Windows/Art/
ls -l Assets/Shadow.ico Windows/Art
