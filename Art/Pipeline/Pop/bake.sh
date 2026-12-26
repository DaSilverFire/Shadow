#!/usr/bin/env bash
# Make an editable copy of the balloon shot without changing the packed puppets.
set -euo pipefail
cd "$(dirname "$0")/../../.."
name="${1:-Shadow}"
output="${2:-staging/$name-pop.blend}"
here="Art/Pipeline/Pop"
scratch="$(mktemp -d "${TMPDIR:-/tmp}/cat-pop.XXXXXX")"
trap 'rm -rf "$scratch"' EXIT
"${CXX:-clang++}" -std=c++17 -O2 -I Sources/ShadowCore/include \
    Sources/ShadowCore/*.cpp "$here/frames.cpp" -o "$scratch/frames"
"$scratch/frames" "Assets/Cats/$name.cat" > "$scratch/take.txt"
run() {
    PYTHONDONTWRITEBYTECODE=1 "${BLENDER:-blender}" --background --factory-startup --disable-autoexec --python-exit-code 1 \
        --python "$here/bake.py" -- "Art/Blender/$name.blend" "$scratch/take.txt" "$output" "$@"
}
run
run "${output%.blend}-Proof"
