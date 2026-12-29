#!/usr/bin/env bash
# Offline checks for both adapters' common PCM reader and choreography.
set -euo pipefail
cd "$(dirname "$0")/../.."
area=$(mktemp -d)
trap 'rm -rf "$area"' EXIT
compiler="${CXX:-c++}"
flags=(-std=c++17 -Wall -Wextra -Werror -I Sources/ShadowCore/include -I Sources/ShadowCore)
if [[ "${1:-}" == --sanitize ]]; then
    mode=(-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all)
else
    mode=(-O2)
fi
python3 -B Art/Pipeline/Audio/stage.py "$area/Sounds"
"$compiler" "${flags[@]}" "${mode[@]}" Sources/ShadowCore/Sound.cpp Art/Checks/SoundBank.cpp -o "$area/bank"
"$area/bank" "$area/Sounds/Companion.sfx"
"$compiler" "${flags[@]}" -O2 Sources/ShadowCore/*.cpp Art/Checks/TrickAudio.cpp -o "$area/tricks"
"$area/tricks" Assets/Cats/*.cat
