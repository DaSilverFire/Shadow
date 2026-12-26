#!/usr/bin/env bash
# Checks how the arrow is hidden and given back, on this Mac, against stand-ins for
# the Dock and a game. The arrow comes and goes for about 12 seconds. With --overview
# it opens and closes Mission Control as well, to see that he stays the pointer there.
set -euo pipefail
cd "$(dirname "$0")/.."
if pgrep -x Shadow >/dev/null; then
  echo "Quit Shadow first. Two of them would compete for the pointer." >&2
  exit 2
fi
area="${SHADOW_CHECK_DIR:-$(mktemp -d)}"
mkdir -p "$area"
xcrun swiftc -O -target "$(uname -m)-apple-macosx14.0" -o "$area/pointer" \
  Tests/Pointer/main.swift Sources/ShadowMac/{CursorLease,Overview}.swift
"$area/pointer" "$@"
