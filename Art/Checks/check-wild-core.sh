#!/usr/bin/env bash
# Run without graphics, live input or an installed copy of Shadow.
set -euo pipefail
cd "$(dirname "$0")/../.."
scratch="$(mktemp -d)"
trap 'rm -rf "$scratch"' EXIT
root="$PWD"
src="$root/Sources/ShadowCore"
compile=("${CXX:-clang++}" -std=c++17 -O2 -Wall -Wextra -Werror -I "$src/include" -I "$src")
(cd "$scratch" && "${compile[@]}" -c "$src"/*.cpp)
for name in Fluff FoxJaw Motion051 Species WildMotion GameRhythm; do
    "${compile[@]}" "Art/Checks/$name.cpp" "$scratch"/*.o -o "$scratch/$name"
    if [[ "$name" == GameRhythm ]]; then
        "$scratch/$name"
    elif [[ "$name" == WildMotion ]]; then
        "$scratch/$name" Assets/Cats/Shadow.cat \
            Assets/Cats/{Noodle,Pearl,Churro,Taffy,Smudge,Mint,Hazel,Pecan,Soot,Briar}.cat \
            Assets/Cats/{Nibbles,Sesame,Boba,Chips,Crumble,Fudge,Wisp,Toffee}.cat
    else
        "$scratch/$name" Assets/Cats/*.cat
    fi
done
