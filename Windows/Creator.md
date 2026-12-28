# Make a pet on Windows

Open **Pets → Import** or press **Ctrl+O**. Dropping one file on the window works too. You can try a pet, turn it around and play different actions before saving. **Create** adds it to the family of its visible template. **Cancel** leaves your desktop alone.

| Example | Try this |
| --- | --- |
| [Fig.shadowpet](Fig.shadowpet) | A rabbit with a fox’s walk. Choose **Moves like** to try a raccoon’s voice and paw wash. |
| [Acorn.shadowpet](Acorn.shadowpet) | A chipmunk with a red panda’s rocking walk and branch hug. |
| [Acorn.glb](Acorn.glb) | The original weighted 3D model. Select **Shadow rig** to retain the joints, then try the walk, run, affection and sleep previews. |

**Moves like** changes the walk, voice, reactions, treats and dreams. Your pet keeps its body. Costumes fit all eight families when body and movement match. Imported models bring their own art. Frankie, Pretzel and Schnitzel keep their stretch-and-spin wait when renamed or given another walk.

Choose a name of up to 18 characters. Joined emoji, flags and combining accents count as one character each. The file limit for a name is 512 UTF-8 bytes.

To set your own pace, add a motion object to your recipe. The two times count seconds since the last pointer movement.

```json
{"motion":{"speed":1.05,"sensitivity":1.2,"delay":15,"napAfter":60}}
```

## Mix set pieces

In **Customize → Sets**, choose **Full sets** for a complete look or **Pieces** to mix items. The arrows and the set name let you browse without changing your pet. Choose a piece once to wear it and again to take it off. With a keyboard, use **Tab** to reach the controls, the arrow keys to move between choices and **Space** to toggle a piece.

For example, save this text as `Pep.shadowpet` and open it in Shadow 0.4.2 or later.

```json
{"format":"shadow.pet","version":1,"template":"Shadow","movement":"cat","name":"Pep","finish":{"wear":0,"pattern":0,"charm":0,"fabric":15222864,"setPieces":{"head":"cheer","clothes":"bongo"}}}
```

Pep wears the Clap Club bow with Bongo Beat’s teal jacket. Choose **Clap Club → Red varsity** in Pieces to finish the set and unlock **Happy Claps**. Changing the jacket in **Outfit** keeps the bow. **Remove set** clears just the pieces from the set you're browsing. **Clear all** restores your ordinary wardrobe. With only one set on, choose **Take off**. **Outfit → Presets** includes the Everyday and Christmas collections.

The five optional slots in `setPieces` are `head`, `detail`, `back`, `clothes` and `neck`. Each value is the source set’s key. Export a design to see the keys for its pieces. Use at least one slot and keep the pieces in the pet’s family. Existing full outfits still open. Your saved choices wait while a different movement family is active. Free Roam acts work regardless of clothing.

### Switching versions

Open 0.4.2 build 56 once to protect an existing mix before using an older version. When you come back, a name, greeting or pace change can keep the mixed outfit. Changing the underlying clothes, choosing a whole outfit or deleting the pet takes priority. Export a copy before editing a mixed outfit in an older app, especially if changing the name and clothes together. You can bring the file back as a separate pet using **Import → Create**.

## Model controls

- **Auto fit** uses your pet’s standing pose. Start with the family closest to its proportions. Try the up axis, quarter turns and size presets to match the model. Dragging the preview changes only your view.
- **Shadow rig** is available for a fully weighted model in Shadow’s bind space. It preserves the named joints. A painted eye needs a separate joint to blink.
- **Solid** keeps a toy in one piece.
- Use a self-contained GLB 2.0 with triangles, vertex colors or embedded PNG or JPEG base colors. Export the model standing upright and facing +Z with +Y up. Source timelines and external files are ignored.
- For an OBJ, use triangles or convex faces, optional normals and colors on vertex lines. A material name like Paint_C98452 supplies a fallback color. External material files are ignored.
- The limit is 24 MB per file, 160,000 vertices and 240,000 triangles. Use at most 128 GLB primitives and 16 embedded images, up to 2,048 pixels per side.

## Share or check a design

Choose **Export** or press **Ctrl+S**. One portable file contains the template or embedded model and the choices that describe this pet. It leaves your Windows settings and local file paths out. Use Shadow 0.4.1 or later on both computers for the otters, ferrets, six new dogs and six new costume reactions. Designs from 3.8 still open.

The question mark in the editor offers instructions for an AI assistant. To check a file yourself, open PowerShell in the folder containing Shadow.exe and run these commands. Use a new output directory each time.

```powershell
.\Shadow.exe --pet-guide | Out-Host
.\Shadow.exe --check-pet .\Creator\Fig.shadowpet | Out-Host
.\Shadow.exe --check-pet .\Creator\Acorn.glb --movement "red panda" --out .\AcornReview | Out-Host
```

The checker samples all 59 clips and reports the result as JSON. Review all eight poses in **Preview.png**. The **Pet.shadowpet** file in the same directory is ready to import. This check works while your regular pet is running.
