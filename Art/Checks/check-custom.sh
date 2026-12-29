#!/usr/bin/env bash
# Mesh, mask and paw-offer checks. No desktop session or device is needed.
set -euo pipefail
cd "$(dirname "$0")/../.."
area=$(mktemp -d)
trap 'rm -rf "$area"' EXIT
compiler="${CXX:-c++}"
flags=(-std=c++17 -Wall -Wextra -Werror -O2 -I "$PWD/Sources/ShadowCore/include" -I "$PWD/Sources/ShadowCore")
root="$PWD"
(cd "$area" && "$compiler" "${flags[@]}" -c "$root"/Sources/ShadowCore/*.cpp)
for test in PawOffer Proportions FurColors; do
    "$compiler" "${flags[@]}" "Art/Checks/$test.cpp" "$area"/*.o -o "$area/$test"
    "$area/$test" Assets/Cats/*.cat
done
