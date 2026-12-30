#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
mode="${1:---run}"
conf=debug
bundle="$root/dist/Shadow.app"
cats="$root/Assets/Cats"
# Build products stay out of synced folders when this points elsewhere.
scratch="${SHADOW_SCRATCH:-$root/.build}"
flags=(-j "${SHADOW_JOBS:-4}")
args=()
case "$mode" in
  --release|--package) conf=release;;
  --audit) bundle="$root/dist/Audit/Shadow.app"
     flags+=(-Xswiftc -DSHADOW_AUDIT)
     args+=(--audit-file "$root/.build/desktop-audit.json");;
  --review) bundle="$root/dist/Review/Shadow.app"
     flags+=(-Xswiftc -DSHADOW_AUDIT)
     args+=(--review-dir "$root/.build/review");;
  --run|--verify|--debug|--logs) ;;
  *) echo "usage: $0 [--run|--release|--package|--audit|--review|--verify|--debug|--logs]" >&2;exit 2;;
esac
# Only stop a previous instance of this exact project build.
exe="$bundle/Contents/MacOS/Shadow"
if [[ -f "$exe" ]]; then
  while read -r pid; do
    if [[ "$(ps -p "$pid" -o comm=)" == "$exe" ]]; then kill -TERM "$pid"; fi
  done < <(pgrep -x Shadow || true)
fi
if ! compgen -G "$cats/*.cat" >/dev/null; then
  echo "No cats in $cats. script/cats.sh packs them from the Blender files." >&2
  exit 1
fi
if [[ "${SHADOW_UNIVERSAL:-0}" == 1 && "$conf" == release ]];then
  # A folder each. Newer toolchains would put both in the same place, one over the other.
  jobs=()
  for arch in arm64 x86_64; do
    swift build --arch "$arch" -c "$conf" --product Shadow "${flags[@]}" --scratch-path "$scratch/$arch" &
    jobs+=($!)
  done
  for job in "${jobs[@]}"; do wait "$job"; done
  parts=()
  for arch in arm64 x86_64; do
    parts+=("$(swift build --arch "$arch" -c "$conf" --scratch-path "$scratch/$arch" --show-bin-path)/Shadow")
  done
  bin="$scratch/Shadow-universal"
  xcrun lipo -create "${parts[@]}" -output "$bin"
  for arch in arm64 x86_64; do xcrun lipo -archs "$bin" | grep -qw "$arch"; done
else
  swift build -c "$conf" --product Shadow "${flags[@]}" --scratch-path "$scratch"
  bin="$(swift build -c "$conf" --scratch-path "$scratch" --show-bin-path)/Shadow"
fi
# File providers can set FinderInfo on .app folders while signing. Stage on
# the local compiler scratch volume before copying the signed result back.
area="${SHADOW_BUILD_AREA:-$(getconf DARWIN_USER_TEMP_DIR)}"
staging="$(mktemp -d "$area/Shadow.XXXXXXXX")"
trap 'rm -rf "$staging"' EXIT
app="$staging/Shadow.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp script/Info.plist "$app/Contents/Info.plist"
if [[ "$mode" == --audit ]]; then
  /usr/bin/plutil -replace CFBundleIdentifier -string local.shadowcat.audit "$app/Contents/Info.plist"
elif [[ "$mode" == --review ]]; then
  /usr/bin/plutil -replace CFBundleIdentifier -string local.shadowcat.review "$app/Contents/Info.plist"
fi
cp "$bin" "$app/Contents/MacOS/Shadow"
# Names of what is only used inside are half of the program. Those of a crash can be looked up in $bin.
if [[ "$conf" == release ]]; then xcrun strip -S -x "$app/Contents/MacOS/Shadow"; fi
mkdir -p "$app/Contents/Resources/Cats"
python3 -B script/pack.py mac "$cats" "$app/Contents/Resources/Cats"
cp -X Assets/Tangerine.png "$app/Contents/Resources/"
cp -RX Assets/Sounds "$app/Contents/Resources/Sounds"
python3 -B Art/Pipeline/Living/stage.py "$app/Contents/Resources/Living"
if [[ -f Assets/Shadow.icns ]]; then cp -X Assets/Shadow.icns "$app/Contents/Resources/"; fi
/usr/bin/plutil -lint "$app/Contents/Info.plist"
# Pictures made by Blender say where on this computer that was. It is nobody's business.
if [[ "$conf" == release ]] && LC_ALL=C grep -rlaE '/(Users|home)/[A-Za-z0-9._-]+/' "$app"; then
  echo "A path of this computer is in there." >&2
  exit 1
fi
# The app was just assembled here. Drop Finder adornments on these copies
# only. These attributes invalidate a code signature on local builds.
xattr -rd com.apple.FinderInfo "$app" 2>/dev/null || true
xattr -rd com.apple.ResourceFork "$app" 2>/dev/null || true
# For this computer only. script/notarize.sh signs the finished app for everybody else's.
/usr/bin/codesign --force --sign - --timestamp=none "$app"
/usr/bin/codesign --verify --deep --strict --verbose=2 "$app"
mkdir -p "$(dirname "$bundle")"
if [[ -d "$bundle" ]]; then mv "$bundle" "$staging/previous.app"; fi
ditto --norsrc --noextattr "$app" "$bundle"
/usr/bin/codesign --verify --deep --verbose=2 "$bundle"
echo "Built $bundle"
if [[ "$mode" == --package || "${SHADOW_NO_LAUNCH:-0}" == 1 ]]; then exit 0; fi
if [[ "$mode" == --debug ]]; then exec lldb -- "$exe"; fi
if [[ "$mode" == --audit || "$mode" == --review ]]; then
  /usr/bin/open -n "$bundle" --args "${args[@]}"
else
  /usr/bin/open -n "$bundle"
fi
if [[ "$mode" == --verify ]]; then
  sleep 1
  pgrep -x Shadow >/dev/null && echo "Shadow is running"
elif [[ "$mode" == --logs ]]; then
  /usr/bin/log stream --info --predicate 'process == "Shadow"'
fi
