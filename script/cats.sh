#!/usr/bin/env bash
# Packs every cat in Art/Blender into Assets/Cats, with a picture of his face. Do this
# after changing a cat, or a performance, which all of them share. Needs Blender 5.2.2.
# Name some cats to pack only those.
set -euo pipefail
cd "$(dirname "$0")/.."
blender="${BLENDER:-$(command -v blender || echo /Applications/Blender.app/Contents/MacOS/Blender)}"
area="$(mktemp -d "${TMPDIR:-/tmp}/shadow-cats.XXXXXX")"
trap 'rm -rf "$area"' EXIT
names=("$@")
if [[ ${#names[@]} == 0 ]]; then
  for f in Art/Blender/*.blend; do names+=("$(basename "$f" .blend)"); done
fi
mkdir -p "$area/ShadowCore"
printf 'module ShadowCore { header "%s" export * }\n' "$PWD/Sources/ShadowCore/include/ShadowCore.h" \
  > "$area/ShadowCore/module.modulemap"
for f in Companion Model Atlas; do
  "${CXX:-clang++}" -std=c++17 -O2 -I Sources/ShadowCore/include -c "Sources/ShadowCore/$f.cpp" -o "$area/$f.o" &
done
wait
xcrun swiftc -O -suppress-warnings -I "$area/ShadowCore" -o "$area/face" Art/Pipeline/Face/main.swift \
  Sources/ShadowMac/CatRenderer.swift Sources/ShadowMac/Catalog.swift "$area"/*.o -lc++
export PYTHONDONTWRITEBYTECODE=1 area blender
pack() {
  "$blender" --background --factory-startup --python-exit-code 1 --python Art/Pipeline/live.py -- \
    "Art/Blender/$1.blend" "$area/$1.cat" --name "$1" > "$area/$1.log" 2>&1 || { cat "$area/$1.log" >&2; return 1; }
  # Only a cat that the app can open and draw takes the place of the one before.
  "$area/face" "$area/$1.cat" "$area/$1.png" || return 1
  mv "$area/$1.cat" "$area/$1.png" Assets/Cats/
  echo "$1  $(du -h "Assets/Cats/$1.cat" | cut -f1)"
}
export -f pack
# Four at a time. Each keeps one processor core busy.
printf '%s\n' "${names[@]}" | xargs -P 4 -I '{}' bash -c 'pack "$1"' _ '{}'
