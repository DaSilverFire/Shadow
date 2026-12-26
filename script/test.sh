#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
./script/test_core.sh
"${PYTHON:-python3}" Tests/Art/validate.py --bank Assets/Shadow.spr --report .build/check/sprites.json
if [[ "$(uname -s)" == Darwin ]]; then
    if [[ -z "${DEVELOPER_DIR:-}" ]]; then
        for app in /Applications/Xcode.app /Applications/Xcode-beta.app; do
            if [[ -d "$app/Contents/Developer" ]];then
                export DEVELOPER_DIR="$app/Contents/Developer"
                break
            fi
        done
    fi
    staging="${SHADOW_BUILD_AREA:-$(getconf DARWIN_USER_TEMP_DIR)}"
    scratch="$(mktemp -d "$staging/ShadowTests.XXXXXXXX")"
    trap 'rm -rf "$scratch"' EXIT
    xcrun swift test --scratch-path "$scratch" -j 2
fi
