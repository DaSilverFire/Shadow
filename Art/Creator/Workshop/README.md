# Workshop · 0.5.2

Try [Eclipse](Eclipse.shadowpet) on Shadow or [Valentine](Valentine.shadowpet) on Biscuit. Both use starter bodies. For [Stardust](Stardust.shadowpet), get Clover from Pet library. The optional [offline collection](https://github.com/DaSilverFire/Shadow/releases/download/v0.5.2/Shadow-Pets-0.5.2.shadowpack) contains Clover.

Choose **File → Import Pet** on Mac or **Ctrl+O** on Windows, then open Workshop. Keep a separate copy of each exported design. The 0.5.1 apps cannot edit these three designs.

## Make Eclipse

1. Start from Shadow. In **Colors → Paint markings**, select the moon stamp, use cream and place it above an eye. Drag it to adjust. Change its angle and size, then apply it.
2. Use a small brush with **Mirror** for two or three freckles. Turn mirroring off and paint a single white sock. Use separate layers to erase just the sock or move it above the freckles.
3. In **Face**, drag a cheek outward. Adjust eye spacing and ear spread. Turn the model to check the profile.
4. In **Accessories**, choose **Collar** and add a navy base. Add a gold star above it. Nudge the depth if the star appears hidden. Save the combination in the drawer to use it on another pet.
5. Try the motion preview. Apply to return to the main creator, then create a copy or export the pet. The original saved design changes only when you save it.

## Editable file format for artists and agents

Start with a real exported design. A 3D paint address belongs to its template mesh. Keep the original template, topology key and triangle addresses when changing other fields. Use the interactive editor or the shared surface picker for new addresses. Never invent triangle numbers or copy them between bodies.

- The file stays inert local JSON with a 24 MiB ceiling. Original designs without Workshop fields use version 1. Use version 2 for a nonempty `finish.creator` on a stock template without custom expressions. [Drawings and interchangeable 3D face features](../Faces/README.md) use version 3. A version 2 design can still carry the usual motion, greeting, colors, shape, wear and animation controls. External body meshes use their existing editor.
- `face` uses nine signed integers from −100 through 100. Supply cheeks, muzzleWidth, muzzleLength, nose, eyeSpacing, eyeSize, eyeHeight, earSpread and earTilt together. Zero is the default. Omit a neutral face.
- `parts` is ordered back to front with up to 24 entries. Each has integer mount, shape, color, x, y, depth, size and tilt. Mounts 1 to 4 are hat, glasses, collar and backpack. Shapes 0 to 7 are base, star, heart, bow, disc, bead, panel and band. Use at most one base per mount. Color is an RGB integer. Position and depth range from −100 through 100, size from 50 through 160 percent and tilt from −180 through 180 degrees. Standard wardrobe items and Set pieces take precedence over conflicting custom pieces. Custom designs never earn a Set reaction.
- `dabs` may contain up to 4,096 marks. Include `topology` as the 16 lowercase hexadecimal digits from `sc_paint_topology` only when the design has paint. Each mark uses the zero-based triangle number and barycentric weights u and v for its second and third corners. Radius is 0.008–0.45 in model units, softness and opacity 0–1, angle ±π in clockwise radians and color an RGB integer. Shape 0–3 means round, heart, star or crescent. Mirror and erase are booleans. Layer 0 is the bottom and 3 is the top. Preserve order within a layer.
- Check the resulting file using `--check-pet FILE --out NEW_FOLDER`. Reopen the exported Pet.shadowpet, compare the editable fields and inspect Preview.png at all eight views. Try blinking, moving, turning and sleeping. Keep inputs and outputs in separate directories.
