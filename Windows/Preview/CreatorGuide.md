# Make an editable Windows pet

Create an original, family-friendly desktop animal. Keep the source intact and work on a local copy. Use the [Windows guide](README.md) and [Workshop format](Workshop/README.md) with the matching 0.7.0 preview.

## Choose a starting point

- [Nova](Details/Nova.shadowpet), [Bramley](Details/Bramley.shadowpet), [Juliet](Details/Juliet.shadowpet) and [Maple tea](Details/Maple%20tea.shadowpet) demonstrate the [new details](Details/README.md).

- [Solstice](Faces/Solstice.shadowpet), [Truffle](Faces/Truffle.shadowpet) and [Sorbet](Faces/Sorbet.shadowpet) demonstrate hand-drawn frames, 3D features and mixed designs. See the [Faces guide](Faces/README.md).

- [Eclipse](Workshop/Eclipse.shadowpet) has a crescent, mirrored freckles, one white paw and a star collar on Shadow.
- [Valentine](Workshop/Valentine.shadowpet) uses Biscuit's moving muzzle and a heart backpack.
- [Stardust](Workshop/Stardust.shadowpet) uses Clover's long ears. Get Clover through Pet library from the included offline pack.
- Use an ordinary version 1 file for existing custom colors, movement, animations or an embedded model.

## Work on the design

1. Keep the file under 24 MiB. Use UTF-8 JSON and the `shadow.pet` format. All paths, settings and model-library IDs stay outside the file.
2. Use version 4 for a nonempty `finish.creator.detail`. Otherwise use version 3 for a nonempty `finish.creator.expressions` object. Other Workshop edits use version 2. Preserve dormant drawings, the other finish fields, motion, animation clips, template, name and movement unless asked to change them.
3. To create paint, open the file with Ctrl+O and choose **Colors → Paint markings**. Use the on-pet picker to place brush strokes and stamps. Reuse the exported triangle coordinates and topology only with that same mesh. A mismatched body needs the original template before editing.
4. Keep all nine values together for an adjusted face. Keep the ordered parts of a custom accessory in a single list, with at most one base per mount. See the Workshop guide for the exact limits.
5. Export to a fresh file. Check it in a fresh output folder from PowerShell in the extracted preview directory.

```powershell
& ".\Shadow Playroom Preview.exe" --pet-guide | Out-Host
& ".\Shadow Playroom Preview.exe" --check-pet ".\MyPet.shadowpet" --out ".\Review" | Out-Host
```

Check the exit code and the JSON report. Compare every editable field in the re-export, inspect all eight views in Preview.png and any corresponding Motion.png, and reopen the file in the matching preview. Correct broken geometry, detached features or marks that land on the wrong surface before sharing a design.
