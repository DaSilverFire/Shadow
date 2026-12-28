# Creating a pet for Shadow on Mac

Produce an original, family-friendly desktop mascot. Make an inert local file. Do not modify the app, replace a built-in pet, read user preferences, add scripts to a model, download remote assets, or upload the result. Preserve the owner's source. Work in a fresh directory.

## Fast path

1. Run the local Shadow executable with `--pet-guide` to list available templates. Use a name from its output with exact capitalization.
2. Write a UTF-8 JSON file with extension `.shadowpet`. [Fig](Fig.shadowpet) is a working example. Use format `shadow.pet` and integer version `1`. Leave out properties that are not needed.
3. Use up to 18 visible characters and 512 UTF-8 bytes for `name`. Shadow 0.4.2 accepts `cat`, `dog`, `fox`, `rabbit`, `red panda`, `raccoon`, `otter` or `ferret` for `movement`. Check the destination app’s `--pet-guide` for supported families. Movement controls the gait and reactions independently of the visible template. The dachshund wait belongs to Frankie, Pretzel and Schnitzel, including renamed copies of them. Optional `coat`, `eyes` and `beans` use six hexadecimal RGB digits. Optional `accent` is an integer in 0…16777215. For detailed clothes, start with an app-exported recipe and keep the existing `finish` object. The six [Riverside samples](Riverside) pair each full set with a compatible template and movement.
4. The optional `motion` object requires `speed` from 0.5 to 2, `sensitivity` from 0.45 to 2.25, `delay` from 1 to 60, and `napAfter` from 10 to 300, at least five seconds after the first interval rounded up to a multiple of five. Both times start at the last pointer movement. The optional `greeting` may be `Wave`, `Hop`, `Nuzzle`, `Play`, `Sneeze`, `Catch`, `Kiss`, `Show`, `Run` or `Surprise`.
5. Check with `"/Applications/Shadow.app/Contents/MacOS/Shadow" --check-pet Fig.shadowpet --out Review`. Use the actual install location if different. Check the exit code and read the JSON. Review all views in `Review/Preview.png`. Fix defects and repeat into a new directory. Deliver `Review/Pet.shadowpet` and the preview with the editable source. Never report a validation pass without running it.

## Mix set pieces in 0.4.2

Start from [Pep](Mixes/Pep.shadowpet) or another [mixed design](Mixes). Match entries in [SetCatalog.json](SetCatalog.json) by `species` and `set`. The catalog's `template` is one example of a compatible body. Use only a built-in body or one of its coat variants. Match the template's family. Choosing a different movement family suspends the outfit.

In `finish.setPieces` give each occupied slot its source set key. The available slots are `head`, `detail`, `back`, `clothes` and `neck`. Omit unoccupied slots and omit the field entirely when empty. Every key must appear in that set's `slots`. Keep the original regular wardrobe underneath. A v1 file with `finish.memeKey` already describes a whole set. Expand the listed pieces and remove that field before editing individual slots.

Pep uses `{"head":"cheer","clothes":"bongo"}`. Swap `bongo` for `cheer` to enable Happy Claps. Colors are optional. Never write a reaction ID, effect, or prop into the file. The engine checks for every matching piece. When two fox sets fit at once the one with the headpiece takes priority. Ordinary Free Roam acts work separately.

Run `--check-pet` on the result and then on the exported file. Compare the decoded slot maps and check all eight poses. Confirm that taking off a required item restores the regular greeting.

## New geometry

Read [the format limits and Blender export steps](README.md). Use [Acorn.blend](Acorn.blend) as an editable sample with the 48 original joint names or create your own. Export a self-contained GLB or a vertex-colored OBJ. Use `--movement "red panda"` or another family with `--check-pet`. The app packages the geometry. Do not generate a .cat file or hand-encode the internal mesh bytes.

[MakeExample.py](MakeExample.py) demonstrates geometry, colors, bind positions, inverse bind matrices, independent eyes, lids, ears, paws, toe pads and a weighted brush. For a named rig, use Shadow coordinates in that script, transforming `(x,y,z)` to `(x,z,-y)` in the GLB. Feet are near x ±0.31, y −0.50 in front or +0.53 behind, and z 0.17. The head pivot is at (0,−0.664,1.484). Keep the model inside a radius of 2.34 and height of 2.98 in Shadow units.

| Area | Valid joint names |
| --- | --- |
| Body | Root, Pelvis, Spine, Chest, Neck, Head, Jaw |
| Face, on each side | Ear.L, Eye.L, Gaze.L, Swirl.L, Lid.L, plus the matching .R names |
| Front legs | Arm.L, Forearm.L, Hand.L and the matching .R names |
| Back legs | Thigh.L, Shin.L, Hock.L, Foot.L and the matching .R names |
| Tail | Tail.01 through Tail.12 |

Use the same bind pose and up to four normalized weights per point. Do not assign body vertices to prop slots 43–47. Use an explicit small eyelid and a separate movable gaze when those features should animate. An unrigged model can use automatic fitting. For an object that should keep its shape, use Solid in the editor.

Inspect front, side, rear, walk, run, affection and sleep. Check for loose parts, distorted faces, hard seams, clipped ears, floating paws and a stretched tail. Keep all content suitable for all ages. Remove broken attempts you created. Leave the user's originals alone.
