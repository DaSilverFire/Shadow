# Creating a pet for Shadow on Mac

## Faces · 0.5.2

Use the [Faces guide and three editable examples](Faces/README.md) for drawn animation or independently chosen 3D eyes, nose and mouth. Use version 3 only with a nonempty finish.creator.expressions object. Keep inactive drawings. Preserve color integers, double coordinates, frame order, ticks and empty frames. Verify the exported file in Shadow 0.5.2 or later and inspect both a turn and an action. Review the smaller pointer view as well. A custom mouth should remain readable on the chosen coat. Supply the requested features only.

## Workshop · 0.5.2

Use [the Workshop guide and three example files](Workshop/README.md) for editable paint, face controls and mounted parts on template pets. Use version 2 for these designs without custom expressions. Older versions should receive a separate version 1 design without Workshop edits.

Produce an original, family-friendly desktop pet. Make an inert local file. Do not modify the app, replace a built-in pet, read user preferences, add scripts to a model, download remote assets, or upload the result. Preserve the owner's source. Work in a fresh directory.

## Wild Studio templates

For Shadow 0.5.1, start with [Sprout, Campfire or Orbit](WildStudio/README.md) to try the optional `finish.groom` fields. Select at most one head shape, one tail shape and one coat pattern. Keep each pet's movement family explicit. Sola, Lumi and Leo use `cat`. Inspect the front, both sides and back as well as the idle, walk, run and rest poses. Check the exported file in a compatible version. On Mac, use File → Import Pet to open a sample. Use the desktop executable for the CLI commands below.

## Custom Studio bodies

Shadow 0.5.0 Custom Studio accepts optional `finish.regions` and `finish.proportions` on template-based pets. See the [exact keys, ranges and examples](CustomStudio/README.md). Keep format version 1. Review the output on a build that supports those fields and compare the exported JSON. Older builds may omit them. Preserve toe contacts and check the new raised paw as well as walking, running and sleeping.

## Fast path

1. Run the local Shadow executable with `--pet-guide` to list available templates. Use a name from its output with exact capitalization.
2. Write a UTF-8 JSON file with extension `.shadowpet`. [Mittens](Mittens.shadowpet) works with a fresh install. [Fig](Fig.shadowpet) uses the optional Clover body. Omit the “(download)” label from the template. A missing body requires the user to get it in Pets. All movement choices work offline. Use format `shadow.pet` and integer version `1`. Leave out properties that are not needed.
3. Use up to 18 visible characters and 512 UTF-8 bytes for `name`. Shadow 0.4.3 accepts `cat`, `dog`, `fox`, `rabbit`, `red panda`, `raccoon`, `otter`, `ferret`, `squirrel`, `skunk`, `hamster`, `guinea pig`, `wolf` or `bear` for `movement`. Check the destination app’s `--pet-guide` for supported families. Movement controls the gait and reactions independently of the visible template. The dachshund wait belongs to Frankie, Pretzel and Schnitzel, including renamed copies of them. Optional `coat`, `eyes` and `beans` use six hexadecimal RGB digits. Optional `accent` is an integer in 0…16777215. For detailed clothes, start with an app-exported recipe and keep the existing `finish` object. The six [Riverside samples](Riverside) pair each full set with a compatible template and movement.
4. The optional `motion` object requires `speed` from 0.5 to 2, `sensitivity` from 0.45 to 2.25, `delay` from 1 to 60, and `napAfter` from 10 to 300, at least five seconds after the first interval rounded up to a multiple of five. Both times start at the last pointer movement. The optional `greeting` may be `Wave`, `Hop`, `Nuzzle`, `Play`, `Sneeze`, `Catch`, `Kiss`, `Show`, `Run` or `Surprise`.
5. Check with `"/Applications/Shadow.app/Contents/MacOS/Shadow" --check-pet Mittens.shadowpet --out Review`. Use the actual install location if different. Check the exit code and read the JSON. Review all views in `Review/Preview.png`. Fix defects and repeat into a new directory. Deliver `Review/Pet.shadowpet` and the preview with the editable source. Never report a validation pass without running it.

## Optional actions in 0.4.3

Add an `animations` array to the version 1 file. Keep all untouched slots empty so the family supplies the rest. Each take has a `name`, optional `slot` and an ordered `frames` array. Leave `slot` out for an unassigned take. Use one take per occupied slot. `strength` is optional and ranges from 0 to 1. Each pose has normalized `at` time and a `values` object with additive controls from −1 to 1. Begin at 0, end at 1 and match endpoint poses for loops. Use strictly increasing times. Interpolation can be `smooth`, `linear` or `hold` through the pose’s `curve`. Limit each take to 2–181 poses and the file to 64 takes and 4,096 poses total.

```json
{
  "format": "shadow.pet",
  "version": 1,
  "name": "Tilt",
  "template": "Shadow",
  "animations": [
    {
      "name": "Listening",
      "slot": "idle",
      "frames": [
        {"at": 0, "values": {}},
        {"at": 0.42, "values": {"tilt": 0.42, "earL": 0.6, "look": 0.2}},
        {"at": 1, "values": {}}
      ]
    }
  ]
}
```

The editor accepts all 59 slots listed by `--pet-guide`. The available controls are `nod`, `tilt`, `look`, `earL`, `earR`, `blink`, `jaw`, `gazeX`, `gazeY`, `tail`, `curl`, `raise`, `pawL`, `pawR`, `reachL`, `reachR`, `footL`, `footR`, `bow`, `sway`, `rise`, `hop`, `twist`, `roll`, `pitch` and `squash`.

For a motion-only GLB, use local transforms of named joints. Rotation, translation and supported scale tracks use `LINEAR`, `STEP` or `CUBICSPLINE` samplers. Keep actions short and test the retargeted movement. The editor maps them to the timing of the destination slot. [Hello.glb](Hello.glb) demonstrates this. Validate it with `--check-clips Hello.glb --out HelloReview`. Run `--check-pet` on the exported recipe. Check its assigned slots, inspect `Motion.png` and `Preview.png`, and test all takes in the editor before delivery.

## Mix set pieces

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
