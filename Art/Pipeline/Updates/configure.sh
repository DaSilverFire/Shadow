#!/bin/bash
# Configure one new bundle. Use only a public verification key here.
set -euo pipefail
plist="$1"
[[ "$2" =~ ^[A-Za-z0-9+/]{43}=$ ]] || exit 2
plutil -insert SUPublicEDKey -string "$2" "$plist"
plutil -insert SUFeedURL -string 'https://github.com/DaSilverFire/Shadow/releases/latest/download/Shadow-macOS.xml' "$plist"
for key in SUVerifyUpdateBeforeExtraction SURequireSignedFeed SURequireFeedBundleIdentifier; do
    plutil -insert "$key" -bool YES "$plist"
done
plutil -insert SUSignedFeedFailureExpirationInterval -integer 0 "$plist"
# Shadow owns the daily lookup and its opt-out. Sparkle performs the installation.
for key in SUEnableAutomaticChecks SUAutomaticallyUpdate SUAllowsAutomaticUpdates SUEnableSystemProfiling SUEnableJavaScript; do
    plutil -insert "$key" -bool NO "$plist"
done
plutil -lint "$plist"
