#!/usr/bin/env bash
# No event posting or screen recording. Use --controls on an already trusted Mac
# to include a local, invisible drawing palette. No permission requests.
set -euo pipefail
cd "$(dirname "$0")/../.."
area=$(mktemp -d)
trap 'rm -rf "$area"' EXIT
compiler="${CXX:-c++}"
flags=(-std=c++17 -Wall -Wextra -Werror -O2 -I "$PWD/Sources/ShadowCore/include" -I "$PWD/Sources/ShadowCore")
if [[ "$(uname -s)" == Darwin ]]; then
    xcrun swiftc -warnings-as-errors -parse-as-library Sources/ShadowMac/ArtToolWatch.swift \
        Art/Checks/ArtWatchChecks.swift -o "$area/modes"
    "$area/modes"
    if [[ "${1:-}" == --controls ]]; then
        cat Sources/ShadowMac/ArtToolWatch.swift Art/Checks/ArtPalette.swift > "$area/Probe.swift"
        xcrun swiftc -warnings-as-errors -parse-as-library "$area/Probe.swift" -o "$area/probe"
        "$area/probe"
    fi
fi
root="$PWD"
(cd "$area" && "$compiler" "${flags[@]}" -c "$root"/Sources/ShadowCore/*.cpp)
for test in ArtStrokes ArtTools; do
    "$compiler" "${flags[@]}" "Art/Checks/$test.cpp" "$area"/*.o -o "$area/$test"
    "$area/$test" Assets/Cats/*.cat
done
