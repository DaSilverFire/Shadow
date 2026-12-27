#!/usr/bin/env bash
# Builds the Windows app on this computer, with MinGW-w64, and puts together the folder to hand out:
#   script/windows.sh [folder]      dist/Shadow for Windows, or wherever it should go
# With Wine it also runs every engine test as a Windows program. Tests/Windows says how the rest
# is tried. SHADOW_WINDOWS_AREA is where the object files go.
set -euo pipefail
cd "$(dirname "$0")/.."
out="${1:-dist/Shadow for Windows}"
area="${SHADOW_WINDOWS_AREA:-$PWD/.build/windows}"
mkdir -p "$area"
# Hats, clothes and all the rest are drawn once, for the Mac.
"${PYTHON:-python3}" -B script/wardrobe.py
make -C Windows -j "${SHADOW_JOBS:-6}" OUT="$area" app "$area/Behavior.exe"
# A call to something that isn't there gets linked without a word, and only fails when it is made.
if "${OBJDUMP:-x86_64-w64-mingw32-objdump}" -d "$area/Shadow.exe" | grep -E '(call|jmp|lea|mov).*0x100000000$'; then
  echo "Shadow.exe calls something that isn't there. See Meter in Windows/App/World.cpp." >&2
  exit 1
fi
# Pictures made by Blender say where on this computer that was. It is nobody's business.
if LC_ALL=C grep -qaE '/(Users|home)/[A-Za-z0-9._-]+/' "$area/Shadow.exe"; then
  echo "A path of this computer is in Shadow.exe." >&2
  exit 1
fi
if wine="$(command -v "${WINE:-wine}")"; then
  mkdir -p "$area/packed/windows"
  cp -p "$area/pets/Shadow.cat" "$area/pets/Biscuit.cat" "$area/packed/windows/"
  export WINEDEBUG=-all SHADOW_CAT="Z:$PWD/Assets/Cats/Shadow.cat" SHADOW_PACKED="Z:$area/packed"
  logs="$(mktemp -d "${TMPDIR:-/tmp}/shadow-windows.XXXXXX")"
  trap 'rm -rf "$logs"' EXIT
  "$wine" "$area/Behavior.exe" --list 2>/dev/null | tr -d '\r' > "$logs/groups"
  tr '\n' '\0' < "$logs/groups" | xargs -0 -P 6 -I{} sh -c '"$1" "$2" "$3" > "$4/$3.log" 2>/dev/null || echo "$3" >> "$4/failed"' _ "$wine" "$area/Behavior.exe" {} "$logs"
  if [[ -s "$logs/failed" ]]; then
    while read -r g; do tail -5 "$logs/$g.log"; done < "$logs/failed"
    exit 1
  fi
  echo "$(wc -l < "$logs/groups" | tr -d ' ') groups of engine tests passed as a Windows program"
else
  echo "No Wine here, so nothing was tried."
fi
mkdir -p "$out/Licenses" "$out/Creator"
cp Art/Creator/Acorn.glb Art/Creator/Acorn.shadowpet Art/Creator/Fig.shadowpet "$out/Creator/"
cp Windows/Creator.md "$out/Creator/README.md"
cp "$area/Shadow.exe" "Windows/Restore Cursor.cmd" "Windows/Start with a log.cmd" "$out/"
cp Windows/Licenses/* "$out/Licenses/"
sed $'s/$/\r/' Windows/Readme.txt > "$out/Readme.txt"
ls -l "$out"
