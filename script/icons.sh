#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .build/Shadow.iconset
if [[ ! -f Assets/Portrait.png ]]; then
  "${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}" --background --factory-startup --python-exit-code 1 \
      -P Art/Pipeline/portrait.py -- Art/Blender/Shadow.blend Assets/Portrait.png
fi
swift Art/Pipeline/Icon.swift Assets/Portrait.png .build/Shadow.iconset
iconutil --convert icns .build/Shadow.iconset --output Assets/Shadow.icns
./script/windows_art.sh
