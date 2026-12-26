#!/usr/bin/env bash
# Build a local disk image without touching a system Applications directory.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
application="${SHADOW_APP:-$root/dist/Shadow.app}"
destination="${1:-$root/dist/Shadow.dmg}"
dmgbuild="${DMGBUILD:-dmgbuild}"
if [[ -e "$destination" ]]; then echo "Choose a new disk image path. $destination already exists." >&2;exit 2;fi
if [[ ! -d "$application" ]];then ./script/build_and_run.sh --package;fi
if ! python3 -B script/pack.py check Assets/Cats "$application/Contents/Resources/Cats" >/dev/null 2>&1;then
  echo "Use script/build_and_run.sh --package with the current cats before making a disk image." >&2
  exit 3
fi
area="${SHADOW_BUILD_AREA:-$(getconf DARWIN_USER_TEMP_DIR)}"
stage="$(mktemp -d "$area/ShadowImage.XXXXXXXX")"
trap 'rm -rf "$stage"' EXIT
ditto --noextattr --norsrc "$application" "$stage/Shadow.app"
codesign --verify --deep --strict --verbose=2 "$stage/Shadow.app"
swift Art/Pipeline/InstallCard.swift Assets/Portrait.png "$stage"
"$dmgbuild" -s script/DiskImage.py -D "application=$stage/Shadow.app" \
    -D "image=$stage/Shadow.png" -D "icon=$root/Assets/Shadow.icns" \
    "Shadow" "$destination"
hdiutil verify "$destination"
echo "Created $destination"
