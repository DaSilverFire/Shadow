# Voluntary tricks · 0.5.0

[Eight poses in the live renderer](../Preview/Tricks050.png)

Tricks use the selected pet’s idle track, proportions, movement family, muzzle and ear shape. The solver shifts the shoulders and haunches over the supporting feet. Each limb has its own contact mask. The tail follows link by link, and the visible hands guide the stars and heart.

They share the same 48-bone rig as the other performances. No extra clip, species pack, costume, saved identifier or timer is required. Existing idle variations, Free Roam choices and set reactions keep their original triggers.

| ID | Title | Seconds at 1× | Photo phase | Action |
| --- | --- | ---: | ---: | --- |
| 1 | Peekaboo | 2.62 | .525 | Hide both eyes, lift the chin to peek past one paw, open both arms. |
| 2 | High five | 1.87 | .461 | Shift weight, turn the pad out, wink and absorb the rebound. |
| 3 | Tiptoe | 2.81 | .583 | Lift one diagonal pair at a time and freeze on the third step. |
| 4 | Curtsy | 2.45 | .477 | Tuck one wrist, sweep it out, lower the shoulders and glance up. |
| 5 | Star jump | 1.72 | .483 | Compress, push off, open all four paws in the air and land softly. |
| 6 | Wiggle | 2.32 | .455 | A wave travels through tail, hips, shoulders and head. |
| 7 | Balance | 2.94 | .474 | Stand on two diagonal paws with the tail as a counterweight. |
| 8 | Heart paws | 2.59 | .573 | Cup both paws at the chest and extend them together. |

## Adapter contract

Enumerate from 1 through `sc_trick_count()` inclusive. Read `sc_trick_name(id)`, `sc_trick_seconds(id)` and `sc_trick_peak(id)`. IDs belong to their own family. They stay separate from clip numbers, sound IDs and costume IDs. Pass a negative side to mirror the lead.

**Live companion.** Configure the movement model before requesting a trick. For a standing portrait call `sc_show` with the moving eye target and keep `SCInput.pointer` fixed at the paw anchor. Call `sc_trick(engine, id, side)` once before the next quiet `sc_step`. A stationary pet can finish getting up first. An active click, drag, scroll, gesture, loading state or locomotion takes priority. A movement of the pointer beyond 3.5 scaled points interrupts the performance. In a portrait, gaze changes alone do not interrupt it. Poll `sc_trick_active(engine)` to identify a live performance. It returns zero while a request is waiting to begin or after it ends. The adapter owns reduced-motion preferences. Only request playback when appropriate.

**Photo or scrubber.** Use the same movement actor as the renderer and the same idle phase during a scrub. Pass a phase from 0 to 1 or choose `sc_trick_peak(id)` for a still. The sample is deterministic. At both ends it returns the same posed bones as the corresponding idle, with no added marks. A null actor, invalid ID or non-finite input produces an empty portrait.

```cpp
SCPortrait sample{};
sc_model_trick(actor, SCTrickHeartPaws, sc_trick_peak(SCTrickHeartPaws),
               -1, .085, yaw, size, &sample);
```

## Checks

Run from the project root with a fresh scratch directory. The shared checks require no desktop session.

```sh
scratch="$(mktemp -d)"
clang++ -std=c++17 -O2 -Wall -Wextra -Werror \
  -I Sources/ShadowCore/include -I Sources/ShadowCore \
  Sources/ShadowCore/*.cpp Art/Checks/Tricks.cpp -o "$scratch/Tricks"
"$scratch/Tricks" Assets/Cats/*.cat
```

Every pet runs both leads, all eight tricks and the still-camera checks. One representative of each family also runs live at 30, 60 and 120 Hz. The assertions cover the stable hotspot, exact idle joins, non-sliding support paws, limb lengths, constrained speeds, tail lengths, face ranges, three-quarter turns, rear occlusion, invalid inputs, pose mode, waking, clicks, motion and interruptions.

On Mac with Xcode, use the testable module produced by `swift build --build-tests`. Reuse the same scratch directory as other interface tests if available. This runs the app’s renderer without opening the desktop overlay or changing the current pet.

```sh
xcrun swift build --build-tests --scratch-path "$scratch/build" -j 2
products="$scratch/build/out/Products/Debug"
mkdir -p "$scratch/module"
printf 'module ShadowCore { header "%s" export * }\n' \
  "$PWD/Sources/ShadowCore/include/ShadowCore.h" > "$scratch/module/module.modulemap"
xcrun swiftc -enable-testing -parse-as-library -target "$(uname -m)-apple-macos14.0" \
  -I "$scratch/module" -I "$products" -o "$scratch/TrickProof" Art/Checks/TrickProof.swift \
  "$products"/ExecutableModules/ShadowMac-*-testable.o "$products/ShadowCore.o" -lc++
"$scratch/TrickProof" "$scratch/angles" Assets/Cats/Shadow.cat Assets/Cats/Biscuit.cat
"$scratch/TrickProof" --gallery Assets/Cats "$scratch/Tricks050.png"
```

The first render shows six camera angles and ten beats of each action. The gallery measures each subject against a transparent proof, then reposes it and renders at full resolution. Review it before replacing the preview.
