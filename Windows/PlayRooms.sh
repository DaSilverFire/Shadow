#!/usr/bin/env bash
# Rebuild the packaged Windows room backdrops from the shared Mac drawings.
# The original art driver embeds the play painter in a standalone Swift file.
# Give it the new bay-window functions without SwiftUI or a running app.
set -euo pipefail
cd "$(dirname "$0")/.."
sourceDir="${SHADOW_PLAY_SOURCE:-Sources/ShadowMac}"
out="${1:-Windows/Art}"
scratch="$(mktemp -d "${TMPDIR:-/tmp}/shadow-rooms.XXXXXXXX")"
trap 'rm -rf "$scratch"' EXIT
cp "$sourceDir/Toys.swift" "$sourceDir/ToyShelf.swift" "$scratch/"
{
    sed 's/^struct RoomPainter {/private struct PlayPainter {/' "$sourceDir/PlayScenery.swift"
    echo 'private extension PlayPainter {'
    sed -n '/^    private func gradient(/,/^    }$/p
            /^    func glow(/,/^    }$/p
            /^    func bay(/,/^}$/p' "$sourceDir/PetRoom.swift"
} > "$scratch/PlayScenery.swift"
SHADOW_PLAY_SOURCE="$scratch" bash script/windows_play_art.sh "$out"
