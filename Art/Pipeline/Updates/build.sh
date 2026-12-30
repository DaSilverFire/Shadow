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
# A UI-only maintenance release uses the exact published pet catalog,
# including its existing range URLs, hashes and offline pack name.
collection_version="$version"
case "$version" in
    0.4.3.1|0.4.4) collection_version=0.4.3 ;;
esac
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
# The app stages the same two-layer furniture assets in local and distribution builds.
ln -s "$root/Art" "$src/Art"
# Keep development and full-collection builds independent of the distribution
# layout. Only replace the asset copy step in this disposable source copy.
if [[ "${SHADOW_ALL_PETS:-0}" != 1 ]]; then
    library="$root/Art/Pipeline/Library/bundle.py"
    if [[ -z "${SHADOW_COLLECTION:-}" ]]; then
        SHADOW_COLLECTION="$work/collection"
        python3 -B "$library" make Assets/Cats "$SHADOW_COLLECTION" "$collection_version"
    fi
    export SHADOW_COLLECTION="$(cd "$SHADOW_COLLECTION" && pwd)"
    python3 -B "$library" check Assets/Cats "$SHADOW_COLLECTION" "$collection_version"
    python3 -B - "$src/script/build_and_run.sh" <<'BUILD_COPY'
from pathlib import Path
import sys
path = Path(sys.argv[1])
text = path.read_text()
original = 'python3 -B script/pack.py mac "$cats" "$app/Contents/Resources/Cats"'
if text.count(original) != 1:
    raise SystemExit("Cannot locate the Mac asset staging step")
path.write_text(text.replace(original, 'ditto --noextattr --norsrc "$SHADOW_COLLECTION/Cats" "$app/Contents/Resources/Cats"'))
BUILD_COPY
fi
# Only the distribution target links the updater. Ordinary local source
# builds can still run offline without downloading a framework.
cat >>"$src/Package.swift" <<'MANIFEST'

import Foundation
let dependencies = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
    .deletingLastPathComponent().appendingPathComponent("dependencies").path
let mac = package.targets.first { $0.name == "ShadowMac" }!
mac.swiftSettings = [.define("SHADOW_BUNDLE_UPDATES"), .unsafeFlags(["-F", dependencies, "-Osize"])]
mac.linkerSettings = [.linkedFramework("Sparkle"), .unsafeFlags(["-F", dependencies,
    "-Xlinker", "-rpath", "-Xlinker", "@executable_path/../Frameworks"])]
MANIFEST
plist="$src/script/Info.plist"
plutil -replace CFBundleShortVersionString -string "$version" "$plist"
plutil -replace CFBundleVersion -string "$build" "$plist"
# Claim only Shadow’s own recipe and optional collection. Other 3D formats open through the chooser
# or drag and drop, leaving the user's modeling software in charge of them.
plutil -insert UTExportedTypeDeclarations -json '[{"UTTypeIdentifier":"local.shadowcat.companion.pet","UTTypeDescription":"Shadow Pet","UTTypeConformsTo":["public.json"],"UTTypeTagSpecification":{"public.filename-extension":["shadowpet"]}},{"UTTypeIdentifier":"local.shadowcat.companion.pack","UTTypeDescription":"Shadow Pet Collection","UTTypeConformsTo":["public.data"],"UTTypeTagSpecification":{"public.filename-extension":["shadowpack"]}}]' "$plist"
plutil -insert CFBundleDocumentTypes -json '[{"CFBundleTypeName":"Shadow Pet","CFBundleTypeRole":"Editor","LSHandlerRank":"Owner","LSItemContentTypes":["local.shadowcat.companion.pet"]},{"CFBundleTypeName":"Shadow Pet Collection","CFBundleTypeRole":"Viewer","LSHandlerRank":"Owner","LSItemContentTypes":["local.shadowcat.companion.pack"]}]' "$plist"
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
# Ship the still cameras alongside the starter models, before signing the final bundle.
python3 -B Art/Pipeline/Rooms/stage.py "$app/Contents/Resources/Rooms"
python3 -B Art/Pipeline/Audio/stage.py "$app/Contents/Resources/Sounds"
"$here/embed.sh" "$dependencies" "$app"
ditto --noextattr --norsrc "$app" "$out/Shadow.app"
codesign --verify --deep --strict "$out/Shadow.app"
if [[ "${SHADOW_ALL_PETS:-0}" == 1 ]]; then
    python3 -B script/pack.py check Assets/Cats "$out/Shadow.app/Contents/Resources/Cats"
else
    diff -qr "$SHADOW_COLLECTION/Cats" "$out/Shadow.app/Contents/Resources/Cats"
    python3 -B - "$out/Shadow.app" <<'CHECK_SIZE'
from pathlib import Path
import sys
app = Path(sys.argv[1])
size = sum(p.stat().st_size for p in app.rglob('*') if p.is_file() and not p.is_symlink())
print("Installed app", size, "bytes")
if size > 100_000_000:
    raise SystemExit("The starter app must be at most 100 MB")
CHECK_SIZE
    pack="Shadow-Pets-$collection_version.shadowpack"
    cp -X "$SHADOW_COLLECTION/$pack" "$out/$pack"
    cmp "$SHADOW_COLLECTION/$pack" "$out/$pack"
fi
echo "Built Shadow $version ($build) with signed-update support."
