#!/usr/bin/env bash
# Offscreen only. Build and render from a fresh scratch directory.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
src="$(cd "$here/../../../.." && pwd)"
out="${1:?Pass a new destination directory}"
if [[ -e "$out" ]]; then
    echo 'Choose an unused output folder.' >&2
    exit 2
fi
node -e 'require("sharp")'
mkdir -p "$out"
out="$(cd "$out" && pwd)"
cd "$src"
mkdir -p "$out"/{home,tmp,frames,modules,cache}
export TMPDIR="$out/tmp" CFFIXED_USER_HOME="$out/home"
build="$out/build"
products="${SHADOW_PRODUCTS:-$build/out/Products/Debug}"
if [[ -z "${SHADOW_PRODUCTS:-}" ]]; then
    xcrun swift build --build-tests --scratch-path "$build" -j 2
fi
core="${SHADOW_CORE:-$products/ShadowCore.o}"
printf 'module ShadowCore { header "%s" export * }\n' "$src/Sources/ShadowCore/include/ShadowCore.h" > "$out/modules/module.modulemap"
xcrun swiftc -parse-as-library -enable-testing -target "$(uname -m)-apple-macos14.0" \
    -module-cache-path "$out/cache" -I "$out/modules" -I "$products" \
    "$here/../../Tour/Paint.swift" "$here/Hero.swift" \
    "$products"/ExecutableModules/ShadowMac-*-testable.o "$core" -lc++ -o "$out/hero"
"$out/hero" "$src" "$out/frames"
node "$here/encode.cjs" "$out/frames" "$out/Media"
