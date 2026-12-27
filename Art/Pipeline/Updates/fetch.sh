#!/bin/bash
# Use a local archive when available. Check its pinned hash before extraction.
set -euo pipefail
version=2.11.1
expected=d1ab0b72bb04127d1bc3c530a65521a69399149c772d18937e4b5a18a73ade98
folder="$1"
test -d "$folder" && test ! -e "$folder/Sparkle.framework"
archive="${SHADOW_SPARKLE_ARCHIVE:-$folder/Sparkle-$version.tar.xz}"
if [[ -z "${SHADOW_SPARKLE_ARCHIVE:-}" ]]; then
   curl --proto '=https' --proto-redir '=https' --fail --silent --show-error \
        --location --max-time 180 --retry 2 \
        "https://github.com/sparkle-project/Sparkle/releases/download/$version/Sparkle-$version.tar.xz" -o "$archive"
fi
actual="$(shasum -a 256 "$archive" | cut -d ' ' -f1)"
[[ "$actual" == "$expected" ]] || { echo "Unexpected Sparkle archive" >&2;exit 1; }
tar -xf "$archive" -C "$folder" Sparkle.framework LICENSE bin/sign_update bin/generate_keys
codesign --verify --deep --strict "$folder/Sparkle.framework"
