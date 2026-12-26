#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
target="${1:-$PWD/.build/probes}"
mkdir -p "$target"
swiftc -target "$(uname -m)-apple-macosx14.0" Tests/Desktop/Probe.swift -o "$target/Probe"
for role in Pointer Game; do
    base="$target/Shadow $role Test.app"
    mkdir -p "$base/Contents/MacOS"
    cp "$target/Probe" "$base/Contents/MacOS/"
    cp script/Info.plist "$base/Contents/Info.plist"
    p="$base/Contents/Info.plist"
    plutil -replace CFBundleIdentifier -string "local.shadowcat.test$role" "$p"
    plutil -replace CFBundleExecutable -string Probe "$p"
    plutil -replace CFBundleName -string "Shadow $role Test" "$p"
    plutil -replace CFBundleDisplayName -string "Shadow $role Test" "$p"
    plutil -remove CFBundleIconFile "$p"
    plutil -replace LSUIElement -bool NO "$p"
    if [[ "$role" == Game ]]; then
        plutil -insert LSApplicationCategoryType -string public.app-category.games "$p"
    fi
    # The app was just assembled here. Drop Finder adornments on these copies
    # only. These attributes invalidate a code signature on local builds.
    xattr -rd com.apple.FinderInfo "$base" 2>/dev/null || true
    xattr -rd com.apple.ResourceFork "$base" 2>/dev/null || true
    codesign --force --sign - "$base"
done
