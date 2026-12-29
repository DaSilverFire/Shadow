#!/usr/bin/env bash
# Build a fresh set of live meshes, native previews and editable studio files.
set -euo pipefail
cd "$(dirname "$0")/../../.."
if [[ $# -lt 1 || $# -gt 2 || -e "$1" || ( $# == 2 && "$2" != --small-pets ) ]]; then
    echo 'Usage: wildcats.sh FRESH_OUTPUT [--small-pets]' >&2
    exit 2
fi
root="$PWD"
here="$root/Art/Pipeline/Animals"
python="${PYTHON:-python3}"
blender="${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}"
names=(Sola Lumi Leo)
donors=(Pebble Mochi)
if [[ "${2:-}" == --small-pets ]]; then
    names=()
    while IFS= read -r name; do names+=("$name"); done < <(
        "$python" -B -c 'import sys;sys.path.insert(0,"Art/Pipeline/Animals");from coats import SMALL;print(*SMALL,sep="\n")'
    )
    [[ ${#names[@]} == 18 ]]
    donors=(Koda Sunny)
fi
export VECLIB_MAXIMUM_THREADS=1 OPENBLAS_NUM_THREADS=1
mkdir -p "$1"/{Cats,Proof}
out="$(cd "$1" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

# Build the renderer and exporter from the same snapshot of the shared code.
"$python" -B "$here/sculpt.py" Assets/Cats "$out/Cats" "${names[@]}"
xcrun swift build --build-tests --scratch-path "$work/build" -j "${SHADOW_JOBS:-2}"
products="$work/build/out/Products/Debug"
app="$work/BigCats.app"
mkdir -p "$work/ShadowCore" "$app/Contents/MacOS" "$app/Contents/Resources"
printf 'module ShadowCore {header "%s" export *}\n' "$root/Sources/ShadowCore/include/ShadowCore.h" > "$work/ShadowCore/module.modulemap"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.shadowcat.validation.BigCats</string>
<key>CFBundleExecutable</key><string>review</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSBackgroundOnly</key><true/>
</dict></plist>
PLIST
ln -s "$root/Assets/Cats" "$app/Contents/Resources/Cats"
wildcat_review() {
    xcrun swiftc -parse-as-library -target "$(uname -m)-apple-macos14.0" -enable-testing \
        -I "$work/ShadowCore" -I "$products" -o "$app/Contents/MacOS/$1" "$2" \
        "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
}
wildcat_review review "$here/Review.swift"
wildcat_review gallery Art/Checks/WildcatGallery.swift
"$app/Contents/MacOS/review" "$out/Cats" "$out/Proof" "${names[@]}"
for name in "${names[@]}"; do mv "$out/Proof/$name.png" "$out/Cats/"; done
if [[ "${2:-}" == --small-pets ]]; then
    "$app/Contents/MacOS/gallery" "$out/Cats" "$out/Proof/Small Pets.png" --small-pets
    "$python" -B Art/Checks/Pocket051.py "$out/Cats"
else
    "$app/Contents/MacOS/gallery" "$out/Cats" "$out/Proof/Big Cats.png"
    "$app/Contents/MacOS/gallery" "$out/Cats" "$out/Proof/Expressions.png" --expressions
    "$python" -B Art/Checks/Wildcats051.py "$out/Cats" --portraits "$out/Cats"
fi

# The sculpt pass inside Blender also needs the original bind and light map.
mkdir "$work/source"
for reference in "${donors[@]}"; do
    ln -s "$root/Assets/Cats/$reference.cat" "$work/source/$reference.cat"
done
for name in "${names[@]}"; do
    ln -s "$out/Cats/$name.cat" "$work/source/$name.cat"
done
xcrun clang++ -std=c++17 -Wall -Wextra -Werror -O2 \
    -I Sources/ShadowCore -I Sources/ShadowCore/include Art/Pipeline/Looks/Export.cpp \
    "$products/ShadowCore.o" -framework Cocoa -framework CoreGraphics -o "$work/export"
"$work/export" "$out/Cats" "$work/tracks" --families "${names[@]}"
wildcats_scene() {
    "$blender" --background --factory-startup --disable-autoexec -t "${SHADOW_JOBS:-2}" --python-exit-code 1 \
        --python "$here/scenes.py" -- "$root/Art/Blender" "$work/source" "$work/tracks" "$@"
}
wildcats_scene "$work/Blender" "${names[@]}"
"$python" -B "$here/portable.py" "$out/Blender" "$work"
wildcats_scene "$out/Blender/Animals" --verify "${names[@]}"
echo 'Review the turnarounds in Proof and the matching 144-pixel portraits in Cats.'
