#!/bin/bash
# Make a review folder. Never replace approved project files or app assets here.
set -euo pipefail
cd "$(dirname "$0")/../../.."
if [[ $# != 1 || -e "$1" ]]; then
    echo "Choose a fresh output folder for the 3D sets." >&2
    exit 2
fi
mkdir -p "$1"
out="$(cd "$1" && pwd)"
here="$PWD/Art/Pipeline/Rooms"
blender="${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}"
run_blender() {
    "$blender" --background --factory-startup --disable-autoexec -t "${SHADOW_JOBS:-4}" \
        --python-exit-code 1 --python "$here/$1.py" -- "${@:2}"
}
if [[ "${REVIEW_ONLY:-0}" == 1 ]]; then
    run_blender render "$out/Proof" {sunroom,coast,orchard,pond,alpine,alcove,accents}-{day,night} \
        --height 360 --samples 5 --review
    exit 0
fi
run_blender render "$out/Raw" {coast,orchard}-{day,night} --samples 18 --source "$out/Local"
run_blender render "$out/Raw" {alpine,alcove}-{day,night} --samples 13 --source "$out/Local"
run_blender render "$out/Raw" {pond,sunroom,accents}-{day,night} --samples 14 --source "$out/Local"
python3 -B "$here/metadata.py" "$out/Raw" "$out/Rooms"
python3 -B "$here/portable.py" "$out/Blender" "$out/Local"
run_blender verify "$out/Blender"
echo "Review renders in $out/Rooms and portable scenes in $out/Blender"
