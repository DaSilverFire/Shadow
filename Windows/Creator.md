# Make a pet on Windows

Open **Pets → Import** or press **Ctrl+O**. Dropping one file on the window works too. You can try a pet, turn it around and play different actions before saving. **Create** adds it to the family of its visible template. **Cancel** leaves your desktop alone.

| Example | Try this |
| --- | --- |
| [Fig.shadowpet](Fig.shadowpet) | A rabbit with a fox’s walk. Choose **Moves like** to try a raccoon’s voice and paw wash. |
| [Acorn.shadowpet](Acorn.shadowpet) | A chipmunk with a red panda’s rocking walk and branch hug. |
| [Acorn.glb](Acorn.glb) | The original weighted 3D model. Select **Shadow rig** to retain the joints, then try the walk, run, affection and sleep previews. |

The starter includes six cats and six dogs. For Fig, choose **Get Clover** when prompted. Acorn’s saved recipe needs Jun. Shadow holds the draft while you get its body. You can also open **Pets → Pet library → Choose pack** and pick `Shadow-Pets-0.5.0.shadowpack` to work offline.

To create a pet, choose **+** or **Make a copy**. In **Looks**, search one grid of breeds and coats by name. The caption names the underlying pet. **Shiba Inu** uses Yuzu’s body and **Shiba coat** uses Koda’s. A download arrow lets you check the size before getting a missing body. Trying another look keeps your draft’s name and movement. Choose **Create** or **Done** to save.

Click the name above the portrait to rename your draft. **Enter** keeps the new name in the draft and **Escape** restores the previous name. Use the section list or its arrow keys to move between tools.

**Shape** lets you try three builds and adjust nine sliders. Use the curved arrow beside a slider to reset just that adjustment. Choose **Features** to see the face, ear, tail and marking choices. Use the wheel or **Page Up** and **Page Down** to move through the controls.

**Colors** has a row for each area. Try a swatch or mix a shade in the well at the right. **Paw pads** raises a front paw and scrolls to the leg and paw colors. Choose **Whole pet** to bring the paw down. A group’s **Reset** leaves other groups alone.

Use **Studio → Looks** to save a combination of colors, shape and clothing for one pet. The twelve outfit presets leave your custom build and fur colors in place. **Export** writes the adjustments to the pet file. For the new settings, use matching Custom Studio previews on both computers. Older apps can discard the extra fields when saving.

**Moves like** below the portrait changes the walk, voice, reactions, treats and dreams. Your pet keeps its body. All fourteen movements are available offline. Sets fit when body and movement match. Imported models bring their own art. Frankie, Pretzel and Schnitzel keep their stretch-and-spin wait when renamed or given another walk.

Choose a name of up to 18 characters. Joined emoji, flags and combining accents count as one character each. The file limit for a name is 512 UTF-8 bytes.

To set your own pace, add a motion object to your recipe. The two times count seconds since the last pointer movement.

```json
{"motion":{"speed":1.05,"sensitivity":1.2,"delay":15,"napAfter":60}}
```

## Animate your pet

1. Choose **Make a copy** to start a new design from the selected pet, or **Customize** to edit it. Inside Customize, the two overlapping squares copy the current draft. Choose **Animate** in the top bar.
2. Choose an action above the preview and select **Try a move → Little wave**. Drag the pet to turn it. Use **Compare** to see the original family movement.
3. Choose a diamond on the timeline or use the previous and next buttons. Adjust the sliders for the head, face, paws, tail, body or turn. **Add pose** inserts a key. **Pose time** moves an interior key between its neighbors. **Smooth**, **Linear** and **Hold** control how a pose leads into the next.
4. **Speed** changes playback in the editor. **Strength** changes the saved movement. **Undo** and **Redo** also work with Ctrl+Z and Ctrl+Y. The take menu lets you rename a take, switch back to the family action or use a saved take.
5. **Import clips** reads animations from a GLB or another pet without replacing your model. Unused takes stay with the design. Choose **Apply** to return to the draft, then **Done** or **Create** to save. **Cancel** in the pose editor discards only that editing session.

Try saving this file as `Wave.shadowpet`. It uses a starter body.

```json
{
  "format": "shadow.pet",
  "version": 1,
  "name": "Wave",
  "template": "Shadow",
  "animations": [{
    "name": "Hello",
    "slot": "idle",
    "strength": 0.85,
    "frames": [
      {"at": 0, "values": {}},
      {"at": 0.35, "values": {"pawL": 0.85, "tilt": 0.32}, "curve": "smooth"},
      {"at": 0.6, "values": {"pawL": 0.66, "reachL": 0.45}},
      {"at": 1, "values": {}}
    ]
  }]
}
```

Use each canonical action key at most once. Omit `slot` for a spare take. Each take needs a name and 2–181 increasing keys with endpoints at 0 and 1. Use channel values from −1 to 1, strength from 0 to 1 and an optional curve of `smooth`, `linear` or `hold`. A file can hold 64 takes and 4,096 keys in total. Run `--pet-guide` for channel and slot names.

## Mix set pieces

Choose a card in **Customize → Sets** to wear a complete outfit. Open **Outfit → Pieces** to mix items. Search by name, slot or set and use **Worn** to see the pieces your pet has on. Choose a piece once to wear it and again to take it off. With a keyboard, use **Tab** to reach the controls, the arrow keys to move between choices and **Space** to toggle a piece.

For example, save this text as `Pep.shadowpet` and open it in Shadow 0.4.2 or later.

```json
{"format":"shadow.pet","version":1,"template":"Shadow","movement":"cat","name":"Pep","finish":{"wear":0,"pattern":0,"charm":0,"fabric":15222864,"setPieces":{"head":"cheer","clothes":"bongo"}}}
```

Pep wears the Clap Club bow with Bongo Beat’s teal jacket. Search for **Red varsity** in **Outfit → Pieces** to finish Clap Club and unlock **Happy Claps**. Changing the jacket keeps the bow. **Remove set** clears one set from a mix. **Clear all** restores your ordinary wardrobe. To remove a complete outfit, choose **Sets → Take off**. **Outfit → Presets** includes the Everyday and Christmas collections.

The five optional slots in `setPieces` are `head`, `detail`, `back`, `clothes` and `neck`. Each value is the source set’s key. Export a design to see the keys for its pieces. Use at least one slot and keep the pieces in the pet’s family. Existing full outfits still open. Your saved choices wait while a different movement family is active. Free Roam acts work regardless of clothing.

### Switching versions

For all 106 bodies, sets and animations, use Shadow 0.5.0 or later on both computers. Older versions only show the choices they recognize. Export a copy before editing in an older version. You can bring the file back as a separate pet using **Import → Create**.

## Model controls

- **Auto fit** uses your pet’s standing pose. Start with the family closest to its proportions. Try the up axis, quarter turns and size presets to match the model. Dragging the preview changes only your view.
- **Shadow rig** is available for a fully weighted model in Shadow’s bind space. It preserves the named joints. A painted eye needs a separate joint to blink.
- **Solid** keeps a toy in one piece.
- Use a self-contained GLB 2.0 with triangles, vertex colors or embedded PNG or JPEG base colors. Export the model standing upright and facing +Z with +Y up. Shadow can read animation tracks on recognized joints. Dropping a motion-only GLB on the Pets page opens a new draft based on the current pet. To keep only a model’s shape, use **Pet library → Import → Import geometry only**. External files are ignored.
- For an OBJ, use triangles or convex faces, optional normals and colors on vertex lines. A material name like Paint_C98452 supplies a fallback color. External material files are ignored.
- The limit is 24 MB per file, 160,000 vertices and 240,000 triangles. Use at most 128 GLB primitives and 16 embedded images, up to 2,048 pixels per side.

## Share or check a design

Choose **Export** or press **Ctrl+S**. One portable file contains the template name, any embedded model, the appearance, assigned actions and spare takes. It leaves your Windows settings and local paths out.

The question mark in the editor offers instructions for an AI assistant. To check a file yourself, open PowerShell in the folder containing Shadow.exe and run these commands. Use a new output directory each time.

```powershell
.\Shadow.exe --pet-guide | Out-Host
.\Shadow.exe --check-pet .\Wave.shadowpet --out .\WaveReview | Out-Host
.\Shadow.exe --check-clips .\Wave.shadowpet --movement wolf --out .\WolfReview | Out-Host
.\Shadow.exe --check-pet .\Creator\Acorn.glb --movement "red panda" --out .\AcornReview | Out-Host
```

The checker samples all 59 clips and reports the result as JSON. Review all eight poses in **Preview.png** and the first assigned action in **Motion.png** when present. The **Pet.shadowpet** file in the same directory is ready to import. These commands work while your regular pet is running. They never install a body automatically.
