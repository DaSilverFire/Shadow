#!/usr/bin/env bash
# Verify the regular pets with no global input, user profile or installed app.
set -euo pipefail
cd "$(dirname "$0")/../.."
root="$PWD"
tmp=$(mktemp -d "${TMPDIR:-/tmp}/WorkshopQA.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
core="$root/Sources/ShadowCore"
opts=(-std=c++17 -O2 -Wall -Wextra -Werror -I "$core/include" -I "$core")
if [[ "${1:-}" != "--mac-only" ]];then
    (cd "$tmp" && "${CXX:-clang++}" "${opts[@]}" -c "$core/"*.cpp)
    for name in CreatorFace CreatorWear Paint052 FaceParts ExpressionTimeline FaceInk;do
        "${CXX:-clang++}" "${opts[@]}" "Art/Checks/$name.cpp" "$tmp/"*.o -o "$tmp/$name"
        "$tmp/$name" Assets/Cats/*.cat
    done
fi
if [[ "$(uname)" != Darwin || "${1:-}" == --core-only ]]; then exit 0;fi
build="${SHADOW_SCRATCH:-$tmp}/pages/build"
xcrun swift build --build-tests --scratch-path "$build" -j "${SHADOW_JOBS:-3}"
prod="$build/out/Products/Debug"
app="$tmp/WorkshopCheck.app/Contents"
mkdir -p "$app/MacOS" "$app/Resources" "$tmp/module" "$tmp/screens"
ln -s "$root/Assets/Cats" "$app/Resources/Cats"
ln -s "$root/Art/Rooms" "$app/Resources/Rooms"
cp -X Assets/Tangerine.png "$app/Resources/"
printf 'module ShadowCore { header "%s" export * }\n' "$core/include/ShadowCore.h" > "$tmp/module/module.modulemap"
echo '<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>CFBundleIdentifier</key><string>local.shadowcat.creator.fixture</string><key>CFBundleExecutable</key><string>check</string></dict></plist>' > "$app/Info.plist"
check_workshop() {
    local name="$1"
    shift
    xcrun swiftc -enable-testing -parse-as-library -target "$(uname -m)-apple-macos14.0" \
        -I "$tmp/module" -I "$prod" -o "$app/MacOS/check" "Art/Checks/$name.swift" \
        "$prod"/ExecutableModules/ShadowMac-*-testable.o "$prod/ShadowCore.o" -lc++
    "$app/MacOS/check" "$@"
}
check_workshop CreatorFiles Assets/Cats Art/Creator/Workshop
check_workshop FaceFiles Assets/Cats Art/Creator/Faces
check_workshop FaceRender Assets/Cats Art/Creator/Faces "$tmp/screens"
check_workshop Workshop Art/Creator/Workshop "$tmp/screens"
if [[ -n "${SHADOW_WINDOW_PROOF:-}" ]];then
    mkdir -p "$SHADOW_WINDOW_PROOF"
    cp -n "$tmp/screens/"*.png "$SHADOW_WINDOW_PROOF/"
fi
