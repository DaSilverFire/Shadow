#!/bin/bash
# Stage a verified 12-pet distribution for the project's Apple submission
# workflow. The optional pack is checked here and stays outside the app.
set -euo pipefail
cd "$(dirname "$0")/../../.."
base="$PWD"
if [[ $# != 2 || ! -d "$1/Shadow.app" || -e "$2" ]]; then
    echo "Usage: Art/Pipeline/Updates/notarize.sh DISTRIBUTION FRESH_OUTPUT" >&2
    exit 2
fi
dist=$(cd "$1" && pwd)
application="$dist/Shadow.app"
cats="$application/Contents/Resources/Cats"
version=$(plutil -extract CFBundleShortVersionString raw -o - "$application/Contents/Info.plist")
[[ "$version" =~ ^[0-9]+(\.[0-9]+){1,3}$ ]]
collection_version="$version"
case "$version" in
    0.4.3.1|0.4.4) collection_version=0.4.3 ;;
esac
codesign --verify --deep --strict "$application"
codesign -dvv "$application" 2>&1 | grep -F 'Authority=Developer ID Application:' >/dev/null
temp=$(mktemp -d "${SHADOW_BUILD_AREA:-$(getconf DARWIN_USER_TEMP_DIR)}/ShadowDistribution.XXXXXXXX")
trap 'rm -rf "$temp"' EXIT
mkdir -p "$temp/Art/Pipeline" "$temp/script" "$temp/collection"
ditto --noextattr --norsrc "$cats" "$temp/collection/Cats"
ln -s "$dist/Shadow-Pets-$collection_version.shadowpack" "$temp/collection/Shadow-Pets-$collection_version.shadowpack"
python3 -B Art/Pipeline/Library/bundle.py check Assets/Cats "$temp/collection" "$collection_version"
export SHADOW_VERIFIED_CATS="$temp/collection/Cats"

# The original installer script checks the complete model bank. This copy
# verifies the exact bytes of the already validated starter resources.
cp -X script/{notarize.sh,dmg.sh,DiskImage.py} "$temp/script/"
cp -X Art/Pipeline/InstallCard.swift "$temp/Art/Pipeline/"
mkdir -p "$temp/Art/Pipeline/Living"
cp -X Art/Pipeline/Living/macos_setup.sh "$temp/Art/Pipeline/Living/"
ln -s "$base/Assets" "$temp/Assets"
python3 -B - "$temp/script/dmg.sh" <<'CHECK'
from pathlib import Path
import sys
script = Path(sys.argv[1])
source = script.read_text()
old = 'python3 -B script/pack.py check Assets/Cats "$application/Contents/Resources/Cats"'
if source.count(old) != 1:
    raise SystemExit('Check the installer resource layout before submission')
script.write_text(source.replace(old, 'diff -qr "$SHADOW_VERIFIED_CATS" "$application/Contents/Resources/Cats"'))
CHECK
command -v "${DMGBUILD:-dmgbuild}" >/dev/null
mkdir -p "$2"
out=$(cd "$2" && pwd)
"$temp/script/notarize.sh" "$application" "$out"
diff -qr "$SHADOW_VERIFIED_CATS" "$out/Shadow.app/Contents/Resources/Cats"
codesign --verify --deep --strict "$out/Shadow.app"
xcrun stapler validate "$out/Shadow.app"
hdiutil verify "$out/Shadow.dmg"
