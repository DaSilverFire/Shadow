# Make a pet on Windows

Open **Pets → Import** or press **Ctrl+O**. Dropping one file on the window works too. You can try a pet, turn it around and play different actions before saving. **Create** adds it to the family of its visible template. **Cancel** leaves your desktop alone.

| Example | Try this |
| --- | --- |
| [Fig.shadowpet](Fig.shadowpet) | A rabbit with a fox’s walk. Choose **Moves like** to try a raccoon’s voice and paw wash. |
| [Acorn.shadowpet](Acorn.shadowpet) | A chipmunk with a red panda’s rocking walk and branch hug. |
| [Acorn.glb](Acorn.glb) | The original weighted 3D model. Select **Shadow rig** to retain the joints, then try the walk, run, affection and sleep previews. |

**Moves like** changes the walk, voice, reactions, treats and dreams. Your pet keeps its body. Costumes fit the original six families when body and movement match. Imported models bring their own art.

## Model controls

- **Auto fit** uses your pet’s standing pose. Start with the family closest to its proportions. Try the up axis, quarter turns and size presets to match the model. Dragging the preview changes only your view.
- **Shadow rig** is available for a fully weighted model in Shadow’s bind space. It preserves the named joints. A painted eye needs a separate joint to blink.
- **Solid** keeps a toy in one piece.
- Use a self-contained GLB 2.0 with triangles, vertex colors or embedded PNG or JPEG base colors. Export the model standing upright and facing +Z with +Y up. Source timelines and external files are ignored.
- For an OBJ, use triangles or convex faces, optional normals and colors on vertex lines. A material name like Paint_C98452 supplies a fallback color. External material files are ignored.
- The limit is 24 MB per file, 160,000 vertices and 240,000 triangles. Use at most 128 GLB primitives and 16 embedded images, up to 2,048 pixels per side.

## Share or check a design

Choose **Export** or press **Ctrl+S**. One portable file contains the template or embedded model and the choices that describe this pet. It leaves your Windows settings and local file paths out. Use Shadow 0.4.0 or later on both computers for the new coats and outfits. Designs from 3.8 still open.

The question mark in the editor offers instructions for an AI assistant. To check a file yourself, open PowerShell in the folder containing Shadow.exe and run these commands. Use a new output directory each time.

```powershell
.\Shadow.exe --pet-guide | Out-Host
.\Shadow.exe --check-pet .\Creator\Fig.shadowpet | Out-Host
.\Shadow.exe --check-pet .\Creator\Acorn.glb --movement "red panda" --out .\AcornReview | Out-Host
```

The checker samples all 59 clips and reports the result as JSON. Review all eight poses in **Preview.png**. The **Pet.shadowpet** file in the same directory is ready to import. This check works while your regular pet is running.
