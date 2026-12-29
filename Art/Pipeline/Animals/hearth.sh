#!/usr/bin/env bash
# Recreate the editable 0.5 collection from the same surfaces as the renderer.
# Usage from the repo root: bash Art/Pipeline/Animals/hearth.sh FRESH_OUTPUT
set -euo pipefail
cd "$(dirname "$0")/../../.."
[[ $# == 1 && ! -e "$1" ]] || { echo 'Choose a fresh output folder.' >&2; exit 2; }
mkdir -p "$1"
out="$(cd "$1" && pwd)"
python="${PYTHON:-python3}"
blender="${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}"
work="$PWD/Art/Pipeline/Animals"
names=()
while IFS= read -r name;do names+=("$name");done < <(
    "$python" -B -c 'import sys;sys.path.insert(0,"Art/Pipeline/Animals");from coats import HEARTH;print(*HEARTH,sep="\n")'
)
[[ ${#names[@]} == 16 ]]
export VECLIB_MAXIMUM_THREADS=1 OPENBLAS_NUM_THREADS=1
"${CXX:-clang++}" -std=c++17 -O2 -Wall -Wextra -Werror \
    -I Sources/ShadowCore -I Sources/ShadowCore/include Sources/ShadowCore/*.cpp \
    Art/Pipeline/Looks/Export.cpp -o "$out/export"
"$out/export" "$PWD/Assets/Cats" "$out/tracks" --families "${names[@]}"
render_scene() {
    "$blender" --background --factory-startup --disable-autoexec -t "${SHADOW_JOBS:-2}" --python-exit-code 1 \
        --python "$work/scenes.py" -- "$PWD/Art/Blender" "$PWD/Assets/Cats" "$out/tracks" "$@"
}
render_scene "$out/review/Blender" "${names[@]}"
"$python" -B "$work/portable.py" "$out/portable" "$out/review"
render_scene "$out/portable/Animals" --verify "${names[@]}"
echo "Verified all 16 editable models in $out/portable/Animals"
