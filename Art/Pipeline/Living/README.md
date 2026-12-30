# Living Desktop furniture

[Editable scene](../../Blender/Living/Living.blend) · [Generator](Furniture.py) · [Approved layers](../../Living) · [SHA-256 inventory](files.json) · [Mac preview builder](../../Checks/living_preview.py)

Shadow draws the pet live between two transparent images of a Blender model. The bed is a good example. The pillow and rear bolster go behind the pet. The front bolster covers the paws when the bed is occupied. When the pet passes an empty bed, both layers stay behind it. The app loads the PNGs and needs no Blender installation.

| ID | Furniture | Front layer | Faces in the complete model |
| --- | --- | --- | ---: |
| 1 | Cushion bed | Bolster, piping, label and star | 6,680 |
| 2 | Scratching post | Medal and star near the foot | 42,106 |
| 3 | Food bowl | Near half of the rim and paw print | 14,136 |
| 4 | Play tunnel | Quilted ribs, hems and badge | 16,074 |
| 5 | Toy box | Front panel, binding, star and plugs | 9,576 |
| 6 | Cardboard box | Front panel, flap, tape and markings | 12,128 |

Keep the IDs in sync with [Living.h](../../../Sources/ShadowCore/include/Living.h) and [LivingBook.swift](../../../Sources/ShadowMac/LivingBook.swift). The scene uses names such as `01.B.Cloud pillow` and `01.F.Label`. The middle letter identifies the back or front layer. ID 0 means empty.

## Rebuild the scene

The reference run used native **Blender 5.2.2 LTS**, build `d13f752e3b9c`, on macOS. Run these shell blocks from the repository root in the same terminal. Set `BLENDER` to the executable if it lives elsewhere. The generator **removes every object from its starting scene**. Always use a separate background process with factory startup and automatic scripts disabled. Each output directory must be new.

```sh
work="$(mktemp -d)"
blender="${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}"
render_furniture() {
    "$blender" --background --factory-startup --disable-autoexec \
        --python-exit-code 1 --python "$PWD/Art/Pipeline/Living/Furniture.py" \
        -- "$work/$1" "$2" "$3"
}
render_furniture clay clay 230
render_furniture angles review 288
render_furniture raw export 512
```

- **Clay** gives six single-angle silhouette checks.
- **Review** gives 18 complete views. The final digit in `1-0.png`, `1-1.png` and `1-2.png` selects an azimuth of 0.135, −0.83 or 1.65 radians. Inspect all three views of every model. Earlier design passes used 278 and 306 pixels. The final review used 288.
- **Export** first saves `Living.blend` with all six models arranged together. It then centers one model at a time, renders `1-back.png` through `6-front.png` and reopens the saved scene with UI loading and scripts disabled. It checks the object count after reopening. The optional last argument defaults to 512. Use 512 for the app.

The generator is the reproducible source. It does not read edits back from the saved scene. Port edits made in Blender to the corresponding branch of `model(i)` before regenerating. The food pieces use seed 8603.

## Geometry, materials and camera

The API references below use the Blender 5.2 documentation. The original build plan linked the generator to 69 source reads. A separate runtime check confirmed the Principled input names. The initial probe could not resolve two Cycles settings. This build uses EEVEE throughout.

| Operation | Implementation and Blender references |
| --- | --- |
| Geometry | `loft` joins equal-length rings and caps or closes them. `issue` rejects duplicate coordinates and requires every directed edge to have exactly one reverse edge. [Mesh.from_pydata](https://docs.blender.org/api/5.2/bpy.types.Mesh.html#bpy.types.Mesh.from_pydata) infers edges from the indexed faces. A correction reported by [Mesh.validate](https://docs.blender.org/api/5.2/bpy.types.Mesh.html#bpy.types.Mesh.validate) fails the build. [CollectionObjects.link](https://docs.blender.org/api/5.2/bpy.types.CollectionObjects.html#bpy.types.CollectionObjects.link) adds each object to the scene. |
| Materials | Each RGB channel is normalized and raised to 2.2. The generator assigns [Material](https://docs.blender.org/api/5.2/bpy.types.Material.html) settings and writes the matching Base Color, Roughness and Metallic defaults on the [Principled BSDF](https://docs.blender.org/api/5.2/bpy.types.ShaderNodeBsdfPrincipled.html) [inputs](https://docs.blender.org/api/5.2/bpy.types.Node.html#bpy.types.Node.inputs). Most finishes use roughness 0.68. Teal and honey use 0.28. Gold uses metallic 0.21. |
| Optics and lighting | The [orthographic camera](https://docs.blender.org/api/5.2/bpy.types.Camera.html#bpy.types.Camera.ortho_scale) looks down 20° at a distance of 8 units. The overview uses scale 3.3 and center `(0, 0, 0.575)`. Every exported layer uses scale 1, center `(0, 0, 0.266)` and azimuth 0.135. Three soft [point lights](https://docs.blender.org/api/5.2/bpy.types.PointLight.html) provide key, fill and rim lighting. |
| Transparent stills | [Object.hide_render](https://docs.blender.org/api/5.2/bpy.types.Object.html#bpy.types.Object.hide_render) isolates a layer. [RenderSettings](https://docs.blender.org/api/5.2/bpy.types.RenderSettings.html#bpy.types.RenderSettings.film_transparent) uses transparent film, three threads, full resolution and no stamp. [ImageFormatSettings](https://docs.blender.org/api/5.2/bpy.types.ImageFormatSettings.html#bpy.types.ImageFormatSettings.color_mode) selects PNG RGBA. [render](https://docs.blender.org/api/5.2/bpy.ops.render.html#bpy.ops.render.render) writes each still. |
| Editable project | [save_as_mainfile](https://docs.blender.org/api/5.2/bpy.ops.wm.html#bpy.ops.wm.save_as_mainfile) preserves the overview before the per-layer changes. [open_mainfile](https://docs.blender.org/api/5.2/bpy.ops.wm.html#bpy.ops.wm.open_mainfile) reloads it. The final scene contains 124 closed mesh objects with 100,700 polygon faces, one camera and three lights. |

## Prepare and review a candidate

Python 3 and `zstd` are needed for this step. Reuse the [PNG comment remover](../Rooms/metadata.py) and [portable scene writer](../Animals/portable.py) in a fresh folder. The original export contained seven text chunks per PNG despite the stamp being disabled. Removing them left all other chunks, including the compressed pixels, byte-identical.

```sh
python3 -B - "$work" <<'PY'
from pathlib import Path
import hashlib
import json
import sys

sys.path.insert(0, "Art/Pipeline/Rooms")
from metadata import without_comments
sys.path.insert(0, "Art/Pipeline/Animals")
from portable import copy

work = Path(sys.argv[1])
raw = work / "raw"
candidate = work / "candidate"
layers = candidate / "Living"
layers.mkdir(parents=True, exist_ok=False)
copy(raw / "Living.blend", candidate / "Living.blend")
hashes = {}
for number in range(1, 7):
    for side in ("back", "front"):
        name = f"{number}-{side}.png"
        data = without_comments((raw / name).read_bytes())
        (layers / name).write_bytes(data)
        hashes[name] = hashlib.sha256(data).hexdigest()
(candidate / "files.json").write_text(json.dumps(hashes, sort_keys=True, indent=2) + "\n")
PY
"$blender" --background --factory-startup --disable-autoexec \
    "$work/candidate/Living.blend" --python-exit-code 1 \
    --python-expr 'import bpy; scene = bpy.context.scene; assert len(scene.objects) == 128 and scene.camera'
diff -u Art/Pipeline/Living/files.json "$work/candidate/files.json"
```

The independent reopen of the portable project found 128 objects and an active camera. Geometry checks cannot detect every overlap or shading defect. Check the front and back layers together on light and dark backgrounds at actual pet size. Inspect the tunnel opening, box flaps, front rim and bolster for gaps. Try a sleeping pet and a moving pet, then check that both layers rotate together during a fall.

[LivingLayers.swift](../../../Sources/ShadowMac/LivingLayers.swift) draws both layers in a square of side `1.2 × prop.size`. The shared pivot is halfway across and three quarters down from the top, equivalent to AppKit’s lower-origin `(0.5, 0.25)`. Leave the transparent margins intact. Independent cropping moves the two layers out of registration.

A different Blender build or graphics device can change render hashes. Review any difference before replacing [the editable project](../../Blender/Living/Living.blend), [the twelve PNGs](../../Living) and [their inventory](files.json) together. Keep raw files, local paths and build logs outside the repository. Neither the generator nor the staging helper updates the approved inventory.

## Stage approved layers

```sh
python3 -B Art/Pipeline/Living/stage.py "$work/check/Resources/Living"
```

[stage.py](stage.py) reads the approved files from `Art/Living`. It checks the complete name and SHA-256 mapping, rejects missing files and symlinks, checks the 512 × 512 8-bit RGBA PNG header and screens for common workstation paths. It copies only the twelve known files into a **fresh** destination and verifies them again. [The normal Mac build](../../../script/build_and_run.sh) and the separate preview builder call this helper.

## Build Mac preview 117

Use a macOS Swift toolchain with SwiftPM, the macOS 14 SDK or newer, and Python 3. Match the toolchain used for the test objects. The original test run used Apple Swift 6.4. Set `DEVELOPER_DIR` if `xcrun` selects a different installation.

The preview reuses the verified **0.5.2** model collection. If `$work/Collection` already contains it, skip the first two commands. Otherwise start with the 109 source bodies and their portraits in `Assets/Cats`.

```sh
python3 -B Art/Pipeline/Library/bundle.py make Assets/Cats "$work/Collection" 0.5.2
python3 -B Art/Pipeline/Library/bundle.py check Assets/Cats "$work/Collection" 0.5.2
python3 -B Art/Checks/living_preview.py "$work" --check-inputs
python3 -B Art/Checks/living_preview.py "$work"
```

`--check-inputs` verifies the catalog, starter bodies, portraits, movement rigs, offline pack and example recipes. The full build compiles the release-mode `Shadow` product for the current Mac in `$work/SetupBuild117`. It resolves SwiftPM’s reported product path, its `release` link or Swift Build’s `out/Products/Release` folder. Multiple distinct products or a mismatched collection stop the build.

The fresh output directory defaults to `$work/SetupPreview117`. Pass an unused directory as the second positional argument for a repeat build. Keep its three entries together.

- **Shadow 0.6 Preview.app** is version 0.6.0, build 117, with ID `local.shadowcat.setup109.preview060`. It includes the twelve starter pets, the room and furniture layers, the sound bank and fallback WAV files.
- **Shadow-Pets-0.5.2.shadowpack** supplies the other 97 pets offline. Its filename must match the bundled catalog.
- **Examples** contains 17 editable pet recipes, including the four new Details examples.

The builder signs a fresh copy ad hoc, verifies its signature, and leaves it closed. The preview uses a separate local profile and omits Sparkle. The command does not install, notarize, create a disk image, update the regular app or publish anything. A verified local signature alone does not establish distribution readiness.

Use the [per-user setup builder](macos_setup.md) on the finished app to produce the Mac Installer package. The offline pack and examples remain separate.
