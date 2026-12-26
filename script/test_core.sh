#!/usr/bin/env bash
# Builds the motion engine tests and runs every group, side by side.
set -euo pipefail
cd "$(dirname "$0")/.."
out="${SHADOW_CHECK_DIR:-.build/check}"
mkdir -p "$out"
"${CXX:-clang++}" -std=c++17 -O2 -Wall -Wextra -Werror -I Sources/ShadowCore/include -I Sources/ShadowCore \
  Sources/ShadowCore/*.cpp Tests/Core/Behavior.cpp -o "$out/behavior"
# Both ways he comes in the apps. Only a Mac can make the one for the Mac.
for how in mac windows; do
  mkdir -p "$out/alone" "$out/packed"
  cp -p Assets/Cats/Shadow.cat Assets/Cats/Biscuit.cat "$out/alone/"
  python3 -B script/pack.py "$how" "$out/alone" "$out/packed/$how"
done
export SHADOW_PACKED="$PWD/$out/packed"; [[ "$out" == /* ]] && SHADOW_PACKED="$out/packed"
if [[ $# -gt 0 ]]; then exec "$out/behavior" "$@"; fi
logs="$(mktemp -d "${TMPDIR:-/tmp}/shadow-tests.XXXXXX")"
trap 'rm -rf "$logs"' EXIT
groups=(); while read -r g; do groups+=("$g"); done < <("$out/behavior" --list)
printf '%s\n' "${groups[@]}" | xargs -P 6 -I{} sh -c '"$1" "$2" > "$3/$2.log" 2>&1; echo $? > "$3/$2.code"' _ "$out/behavior" {} "$logs"
total=0; bad=0
for g in "${groups[@]}"; do
  cat "$logs/$g.log" | sed '$d'
  n="$(tail -1 "$logs/$g.log" | sed -E 's/^([0-9]+) assertions.*/\1/')"
  [[ "$n" =~ ^[0-9]+$ ]] && total=$((total + n))
  if [[ "$(cat "$logs/$g.code")" != 0 ]]; then bad=$((bad + 1)); echo "  FAILED: $g"; fi
done
echo "$total assertions in ${#groups[@]} groups, $bad groups failed"
exit $((bad > 0))
