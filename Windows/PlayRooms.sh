#!/usr/bin/env bash
# Rebuild legacy illustrated backdrops and the toy sheet for comparison.
# The 3D edition embeds Art/Rooms directly. It does not use these backdrops.
# The original art driver embeds the play painter in a standalone Swift file.
# Include the arched window and shared landscapes without opening a window.
set -euo pipefail
cd "$(dirname "$0")/.."
sourceDir="${SHADOW_PLAY_SOURCE:-Sources/ShadowMac}"
out="${1:-Windows/Art}"
scratch="$(mktemp -d "${TMPDIR:-/tmp}/shadow-rooms.XXXXXXXX")"
trap 'rm -rf "$scratch"' EXIT
cp "$sourceDir/Toys.swift" "$sourceDir/ToyShelf.swift" "$scratch/"
{
    sed 's/^struct RoomPainter {/private struct PlayPainter {/' "$sourceDir/PlayScenery.swift"
    sed '/^import /d; s/RoomPainter/PlayPainter/g' "$sourceDir/HearthScenery.swift"
} > "$scratch/PlayScenery.swift"
SHADOW_PLAY_SOURCE="$scratch" bash script/windows_play_art.sh "$out"
# Use the same exporter for both new landscapes and the four bay views.
xcrun swiftc -j 1 "$sourceDir/PlayScenery.swift" "$sourceDir/HearthScenery.swift" \
    Art/Checks/RoomArt050.swift -o "$scratch/room-art"
"$scratch/room-art" "$out"
