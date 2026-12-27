#!/bin/bash
# Build a universal Shadow with a pinned native updater. No upload.
set -euo pipefail
cd "$(dirname "$0")/../../.."
root="$PWD"
here="$root/Art/Pipeline/Updates"
if [[ $# -ne 3 || ! "$1" =~ ^[0-9]+(\.[0-9]+){1,3}$ || ! "$2" =~ ^[1-9][0-9]*$ || -e "$3" ]]; then
    echo "Usage: Art/Pipeline/Updates/build.sh 3.7 30 fresh-folder" >&2
    exit 2
fi
version="$1"
build="$2"
mkdir -p "$3"
out=$(cd "$3" && pwd)
area="${SHADOW_BUILD_AREA:-$(getconf DARWIN_USER_TEMP_DIR)}"
work=$(mktemp -d "$area/NativeShadow.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
dependencies="$work/dependencies"
mkdir -p "$dependencies" "$work/project/script" "$work/project/Tests"
"$here/fetch.sh" "$dependencies"
src="$work/project"
cp -X Package.swift "$src/"
ditto --noextattr --norsrc Sources "$src/Sources"
for suite in ShadowMacTests ShadowCoreTests; do
    ditto --noextattr --norsrc "Tests/$suite" "$src/Tests/$suite"
done
cp -X script/{build_and_run.sh,Info.plist,pack.py} "$src/script/"
ln -s "$root/Assets" "$src/Assets"
# Only the distribution target links the updater. Ordinary local source
# builds can still run offline without downloading a framework.
cat >>"$src/Package.swift" <<'MANIFEST'

import Foundation
let dependencies = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
    .deletingLastPathComponent().appendingPathComponent("dependencies").path
let mac = package.targets.first { $0.name == "ShadowMac" }!
mac.swiftSettings = [.define("SHADOW_BUNDLE_UPDATES"), .unsafeFlags(["-F", dependencies])]
mac.linkerSettings = [.linkedFramework("Sparkle"), .unsafeFlags(["-F", dependencies,
    "-Xlinker", "-rpath", "-Xlinker", "@executable_path/../Frameworks"])]
MANIFEST
plist="$src/script/Info.plist"
plutil -replace CFBundleShortVersionString -string "$version" "$plist"
plutil -replace CFBundleVersion -string "$build" "$plist"
# Claim only Shadow's own recipe. Other 3D formats open through the chooser
# or drag and drop, leaving the user's modeling software in charge of them.
plutil -insert UTExportedTypeDeclarations -json '[{"UTTypeIdentifier":"local.shadowcat.companion.pet","UTTypeDescription":"Shadow Pet","UTTypeConformsTo":["public.json"],"UTTypeTagSpecification":{"public.filename-extension":["shadowpet"]}}]' "$plist"
plutil -insert CFBundleDocumentTypes -json '[{"CFBundleTypeName":"Shadow Pet","CFBundleTypeRole":"Editor","LSHandlerRank":"Owner","LSItemContentTypes":["local.shadowcat.companion.pet"]}]' "$plist"
"$here/configure.sh" "$plist" "$(cat "$here/Shadow.pub")"

export SHADOW_UNIVERSAL=1
export SHADOW_BUILD_AREA="$work"
export SHADOW_SCRATCH="$work/build"
"$src/script/build_and_run.sh" --package
app="$src/dist/Shadow.app"
exe="$app/Contents/MacOS/Shadow"
xcrun otool -L "$exe" > "$work/dependencies.txt"
grep -Fq '@rpath/Sparkle.framework/' "$work/dependencies.txt"
xcrun otool -l "$exe" > "$work/commands"
grep -Fq '@executable_path/../Frameworks' "$work/commands"
"$here/embed.sh" "$dependencies" "$app"
ditto --noextattr --norsrc "$app" "$out/Shadow.app"
codesign --verify --deep --strict "$out/Shadow.app"
python3 -B script/pack.py check Assets/Cats "$out/Shadow.app/Contents/Resources/Cats"
echo "Built Shadow $version ($build) with signed-update support."
