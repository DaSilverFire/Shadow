#!/usr/bin/env bash
# Signs a finished app so that it opens on any Mac, has Apple check it, and puts it into a disk image:
#   script/notarize.sh <Shadow.app> <folder for the results>
#   script/notarize.sh --sign-only <Shadow.app> <folder>      nothing is sent to Apple
# It needs a "Developer ID Application" certificate in the keychain. SHADOW_SIGN names another one.
# Apple is asked by way of the account that is signed in to Xcode. With a login saved by
#   xcrun notarytool store-credentials Shadow
# (or under the name in SHADOW_NOTARY) the disk image is sent instead, which then carries Apple's answer as well.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
only=0; [[ "${1:-}" == --sign-only ]] && { only=1; shift; }
[[ $# == 2 && -d "$1" ]] || { sed -n '2,9p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
from="$(cd "$1" && pwd)"; mkdir -p "$2"; out="$(cd "$2" && pwd)"
if [[ -e "$out/Shadow.app" || -e "$out/Shadow.dmg" || -e "$out/Shadow-Setup.pkg" || -e "$out/Shadow-Setup.unsigned.pkg" ]]; then echo "There is one in $out already." >&2; exit 2; fi
sign="${SHADOW_SIGN:-$(security find-identity -v -p codesigning | sed -n 's/.*"\(Developer ID Application: [^"]*\)".*/\1/p' | head -1)}"
[[ -n "$sign" ]] || { echo "No Developer ID Application certificate in the keychain." >&2; exit 1; }
team="$(sed -E 's/.*\(([A-Z0-9]+)\)$/\1/' <<<"$sign")"
area="$(mktemp -d "${SHADOW_BUILD_AREA:-$(getconf DARWIN_USER_TEMP_DIR)}/ShadowSigned.XXXXXXXX")"
# What has been sent to Apple is kept if anything goes wrong after that, as sending takes a while.
sent=0; trap '[[ $sent == 1 ]] && echo "Not finished. Everything is still in $area" >&2 || rm -rf "$area"' EXIT
app="$area/Shadow.app"
ditto --norsrc --noextattr "$from" "$app"
codesign --force --options runtime --timestamp --sign "$sign" "$app"
codesign --verify --deep --strict "$app"
# Only a Developer ID with Apple's own time stamp and the hardened runtime gets through.
about="$(codesign -dvv "$app" 2>&1)"
if ! grep -q "^Authority=Developer ID Certification Authority" <<<"$about" || ! grep -q "^Timestamp=" <<<"$about" || ! grep -Eq "flags=0x[0-9a-f]+\([a-z,]*runtime" <<<"$about"; then
  echo "That signature isn't good enough for other Macs." >&2; exit 1
fi
if [[ $only == 1 ]]; then ditto --norsrc "$app" "$out/Shadow.app"; echo "Signed $out/Shadow.app"; exit 0; fi

profile="${SHADOW_NOTARY:-Shadow}"
if xcrun notarytool history --keychain-profile "$profile" >/dev/null 2>&1; then
  image="$area/Shadow.dmg"
  SHADOW_APP="$app" "$root/script/dmg.sh" "$image"
  codesign --force --timestamp --sign "$sign" "$image"
  sent=1
  answer="$(xcrun notarytool submit "$image" --keychain-profile "$profile" --wait --timeout 30m --output-format json)"
  status="$(plutil -extract status raw -o - - <<<"$answer")"
  echo "Apple says: $status"
  if [[ "$status" != Accepted ]]; then
    xcrun notarytool log "$(plutil -extract id raw -o - - <<<"$answer")" --keychain-profile "$profile" >&2; exit 1
  fi
  xcrun stapler staple "$image"
  xcrun stapler staple "$app" # the answer is good for what is in the image as well
else
  # Xcode only hands in what looks like an archive of its own.
  archive="$area/Shadow.xcarchive"
  mkdir -p "$archive/Products/Applications"
  ditto --norsrc "$app" "$archive/Products/Applications/Shadow.app"
  value() { plutil -extract "$1" raw -o - "$app/Contents/Info.plist"; }
  plutil -create xml1 "$archive/Info.plist"
  put() { plutil -insert "$1" "-$2" "$3" "$archive/Info.plist"; }
  put ArchiveVersion integer 2; put CreationDate date "$(date -u +%Y-%m-%dT%H:%M:%SZ)"; put Name string Shadow; put SchemeName string Shadow
  plutil -insert ApplicationProperties -dictionary "$archive/Info.plist"
  put ApplicationProperties.ApplicationPath string Applications/Shadow.app
  plutil -insert ApplicationProperties.Architectures -json "[\"$(lipo -archs "$app/Contents/MacOS/Shadow" | sed 's/ /","/g')\"]" "$archive/Info.plist"
  put ApplicationProperties.CFBundleIdentifier string "$(value CFBundleIdentifier)"
  put ApplicationProperties.CFBundleShortVersionString string "$(value CFBundleShortVersionString)"
  put ApplicationProperties.CFBundleVersion string "$(value CFBundleVersion)"
  put ApplicationProperties.SigningIdentity string "$sign"; put ApplicationProperties.Team string "$team"
  options="$area/Upload.plist"
  plutil -create xml1 "$options"
  for pair in method=developer-id destination=upload signingStyle=manual "signingCertificate=Developer ID Application" teamID="$team"; do
    plutil -insert "${pair%%=*}" -string "${pair#*=}" "$options"
  done
  if ! xcodebuild -version >/dev/null 2>&1; then # only the command line tools are chosen on this Mac
    for x in /Applications/Xcode*.app; do export DEVELOPER_DIR="$x/Contents/Developer"; done
  fi
  sent=1
  xcodebuild -exportArchive -archivePath "$archive" -exportOptionsPlist "$options" -exportPath "$area/sent"
  for try in $(seq 1 60); do
    if xcodebuild -exportNotarizedApp -archivePath "$archive" -exportPath "$area/back" >"$area/back.log" 2>&1; then break; fi
    if grep -qiE "invalid|rejected|not accepted" "$area/back.log" || [[ $try == 60 ]]; then cat "$area/back.log" >&2; exit 1; fi
    sleep 30 # it is still being looked at
  done
  rm -rf "$app"; ditto --norsrc "$area/back/Shadow.app" "$app"
  xcrun stapler validate "$app" >/dev/null 2>&1 || xcrun stapler staple "$app"
  # The image itself isn't signed. One that is signed but not checked would only make trouble.
  image="$area/Shadow.dmg"
  SHADOW_APP="$app" "$root/script/dmg.sh" "$image"
fi
xcrun stapler validate "$app"
spctl --assess --type execute --verbose "$app"
# Build from exactly the app that passed Gatekeeper. A distribution
# package uses a separate installer certificate and its own Apple ticket.
builder="$root/Art/Pipeline/Living/macos_setup.sh"
pkg="$area/Shadow-Setup.unsigned.pkg"
bash "$builder" "$app" "$pkg"
if [[ -n "${SHADOW_INSTALLER_SIGN:-}" ]]; then
  signed="$area/Shadow-Setup.pkg"
  productsign --sign "$SHADOW_INSTALLER_SIGN" --timestamp "$pkg" "$signed"
  pkgutil --check-signature "$signed"
  bash "$builder" --verify-only "$app" "$signed"
  answer="$(xcrun notarytool submit "$signed" --keychain-profile "$profile" --wait --timeout 30m --output-format json)"
  if [[ "$(plutil -extract status raw -o - - <<<"$answer")" != Accepted ]]; then
    echo "The setup package was not accepted. Check the submission in $area." >&2
    echo "$answer" > "$area/SetupResult.json"
    exit 1
  fi
  xcrun stapler staple "$signed"
  xcrun stapler validate "$signed"
  spctl --assess --type install --verbose "$signed"
  pkg="$signed"
else
  echo "Installer is for local verification only. Provide SHADOW_INSTALLER_SIGN and a notarytool profile for public setup." >&2
fi
bash "$builder" --verify-only "$app" "$pkg"
cp "$pkg" "$out/$(basename "$pkg")"
cmp "$pkg" "$out/$(basename "$pkg")"
ditto --norsrc "$app" "$out/Shadow.app"
cp "$image" "$out/Shadow.dmg"
sent=0
echo "Finished $out/Shadow.app, $out/Shadow.dmg and $out/$(basename "$pkg")"
