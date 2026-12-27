# Make a companion

On Mac, open **Pets** and press **+** at the end of a family. Start with a face you like, give your pet a name, and use **Moves like** to choose a different walk, run, voice, greeting, treat and dream rotation. Drag the pet to see the other side. **Create** saves your copy. **Cancel** leaves the desktop as it was.

## Try two examples

| File | What to try |
| --- | --- |
| [Fig.shadowpet](Fig.shadowpet) | Drop this tiny text recipe onto the window. Fig looks like a cinnamon rabbit, has green eyes and moves like a fox. |
| [Acorn.shadowpet](Acorn.shadowpet) | Import this self-contained chipmunk with a red panda’s rocking walk and branch hug. |
| [Acorn.glb](Acorn.glb) | Open the weighted model exported from Blender and switch between the six families. Choose **Shadow rig** to preserve the authored joints. |
| [Acorn.blend](Acorn.blend) | Edit the chipmunk, paint the coat and rehearse six sample actions on the full Shadow armature. Export a GLB for the app. |

Press **Import** beside Customize, choose **File → Import Pet**, use **⌘O**, or drop a single file into the window. A new draft opens first. **Motion** controls pace, sensitivity and the time before sitting and sleeping. A natural hop can look quite different on a long-tailed animal, so try a walk, a run, a reaction and a nap before saving.

**Export** in the editor or **Export Pet** in the menu-bar shortcut menu writes a `.shadowpet`. Send just that file to someone with a compatible copy of Shadow. A recipe made from a built-in template references the template by name. An imported model travels with the file. Shadow omits local paths, profile identifiers, timestamps and your desktop settings. Share only art you have permission to redistribute.

## Bring a model

- Use a four-legged animal in a standing pose. In a GLB or OBJ, face +Z with +Y up. OBJ also has a **Z up** option. Rotate the model in 90° steps on the Model page. Rotating the preview with a drag just changes your view.
- **Auto fit** keeps the proportions, places the feet on the ground and transfers joint weights from the guide pet. Start the import in the family most similar to your model. Automatic fitting is approximate. Painted features cannot blink independently, and some poses need hand weights. Use **Solid** for a single rigid toy.
- **Shadow rig** appears when the model provides complete named joints inside Shadow’s bind volume. It preserves joint assignments, authored proportions and the position of each paw. Name OBJ objects or GLB nodes after a joint, for instance `Head:freckles` and `Ear.L`. For continuous deformations prefer GLB with up to four weights per point.
- The GLB reader accepts ordinary glTF 2.0 triangle primitives, node transforms, indices, normals, vertex colors and embedded PNG/JPEG base colors. It reads the default scene in its rest pose. Source timelines, custom shaders, lights and cameras do not run. Bake other materials into the mesh colors or an atlas. Use standard embedded buffer views without external files, sparse accessors, compression extensions or required extensions. Transparency uses a cutout. The [Khronos glTF specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html) describes the underlying file format.
- For OBJ, use triangles or convex polygons, `vn` normals and optional `v x y z red green blue` colors. Components may be 0–1 or 0–255. A six-digit material name like `Paint_C98452` supplies a flat fallback. External MTL files and linked textures are ignored.
- Keep the file under 24 MB, with up to 160,000 vertices after splits, 240,000 triangles, 128 GLB primitives and 16 embedded images. Each source image can be up to 2,048 pixels per side. Shadow downscales to 1,024 pixels per side and allows a combined 1,572,864 stored pixels. For a desktop pet, a single small atlas and a few thousand triangles often work well.

External shapes use their own art. Outfits and costume attachments fit the built-in bodies. Family-specific costumes are active when the motion family matches the visible template. A saved model lives in `~/Library/Application Support/Shadow/Models` on the Mac. Removing a custom pet removes its local copy, leaving the source files and other pets in place.

## Edit Acorn in Blender

Open a copy of [Acorn.blend](Acorn.blend) in Blender 5.2.2 LTS. It contains a single painted mesh, 48 bones and an orthographic studio. Select **Shadow • puppet** and open the Action Editor. The six **Bright Eyes** actions let you check the standing pose, waddle, run, sleep, hug and stretch at 60 fps. The text named **00 | Acorn** lists them. Automatic script execution can stay off.

Edit the mesh in its rest pose. Paint the **Coat** color attribute and keep the named vertex groups. Leave the paw pivots and bone names intact. To export this starter manually, choose **glTF 2.0**, binary GLB, +Y up, the armature rest position, skinning and four influences. Export the named vertex color **Coat**. Turn off material export, animation, cameras, lights and compression. The app uses the **Moves like** selection for playback.

You can also use [BlenderPet.py](BlenderPet.py) from this kit. The script works on a copy in a background process and leaves the input file alone. From this folder, with a fresh output directory, run

```sh
blender="/Applications/Blender.app/Contents/MacOS/Blender"
"$blender" --background --factory-startup --disable-autoexec --python-exit-code 1 \
  --python BlenderPet.py -- export Acorn.blend MyExport
```

Import `MyExport/Acorn.glb`. For a different pet name you can rename the file or type the name in Shadow. A fresh `verify` run instead of `export` checks the unedited sample against its source and renders nine views. The `build` command takes the project's `Art/Blender/Animals/Jun.blend` as its first file argument and builds a new chipmunk scene on that rig.

## Make or validate a pet with an agent

The question mark in the editor opens a short guide with **Copy instructions for AI**. For a more detailed brief, give the agent [AGENTS.md](AGENTS.md). The installed app also has a local checker.

```sh
shadow="/Applications/Shadow.app/Contents/MacOS/Shadow"
"$shadow" --pet-guide
"$shadow" --check-pet Fig.shadowpet
"$shadow" --check-pet Acorn.glb --movement "red panda" --out AcornReview
```

Use a new folder for each export. The last command writes `Preview.png` and `Pet.shadowpet`. It checks the mesh, takes four samples of every clip and prints a JSON summary. It exits with status 0 on success, 1 for an invalid file and 2 for a command or destination error. It does not open the overlay or install the pet.

[MakeExample.py](MakeExample.py) creates the original Acorn mesh from scratch using Python’s standard library. Run `python3 MakeExample.py Sample --obj` for a minimal GLB with the weighted joints and a readable OBJ using named groups. The supplied `Acorn.glb` comes from the full Blender armature. Review changes from multiple angles before sharing.

This workflow is available in the Mac app beginning with 3.8. The Windows adapter is maintained separately.
