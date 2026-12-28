#!/usr/bin/env bash
# Rehearse each pet from pointer input through to the posed skeleton.
# Pass .cat paths to check a subset.
set -euo pipefail
cd "$(dirname "$0")/../.."
scratch="$(mktemp -d "${TMPDIR:-/tmp}/cat-art.XXXXXX")"
trap 'rm -rf "$scratch"' EXIT
build() {
    "${CXX:-clang++}" -std=c++17 -Wall -Wextra -Werror -O2 \
        -I Sources/ShadowCore -I Sources/ShadowCore/include "$@"
}
for src in Sources/ShadowCore/*.cpp; do
    build -c "$src" -o "$scratch/$(basename "$src" .cpp).o"
done
if [[ $# == 0 ]]; then set -- Assets/Cats/*.cat; fi
build "$scratch"/*.o Art/Checks/WildMotion.cpp -o "$scratch/wild"
"$scratch/wild" Assets/Cats/Shadow.cat "$@"
for trial in Pop Typing Rest Species Motion Flourishes WildGreetings Sprint Looks Muzzle Purr Ears MemeActs MemeKit RoamActs RoamStage RoamMovement FreeRoamActing RoamEncore Roam043 IdleVariations Volume MotionKeys LongDog; do
    build "$scratch"/*.o "Art/Checks/$trial.cpp" -o "$scratch/take"
    "$scratch/take" "$@"
done
if [[ -n "${SHADOW_POSE_CHECKS:-}" ]]; then
    build "$scratch"/*.o Art/Checks/Solver.cpp -o "$scratch/solver"
    "$scratch/solver" "$SHADOW_POSE_CHECKS" "$@"
fi
