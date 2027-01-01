# Workshop details

The [0.7.1 Creator Kit](https://github.com/DaSilverFire/Shadow/releases/download/v0.7.1/Shadow-Creator-Kit-0.7.1.zip) also includes [12 New Year outfits and seven separate pieces](../Celebration/README.md). Try **Customize → Outfit → Presets → Gala** on one of the designs below.

Open a sample in Shadow 0.7.1 using **File → Import Pet** on Mac or **Ctrl+O** on Windows. Each design uses a starter body. In **Workshop**, go to **Face** and switch between **Custom face** and **Fur & ears**. Both sides follow the pet's perspective. Click **Try moves** for a walk, a turn or a nap. **Apply** returns you to the draft. Choose **Create** to keep your own copy.

| Sample | Features to try |
| --- | --- |
| [Nova](Nova.shadowpet) | Compare the star pupils, turn to see the different ear shapes, then move the three painted stars and dots on the cap. |
| [Bramley](Bramley.shadowpet) | Change the curious brow, crest or ruff. Turn to the back to see the satchel and its layered decals. |
| [Juliet](Juliet.shadowpet) | Try heart pupils, a sleepy eye, swept strands and fan lashes. |
| [Maple tea](Maple%20tea.shadowpet) | Try the curls and tousled mane with a vertical pupil and double lash. |

## Paint on a piece

Choose **Accessories**, select a slot and add a base or ornament. Switch to **Paint decals**, choose a shape, then press on the piece and drag to place it. Use **New** for a separate mark. To change the order, select the layer and move it up or down. The top layer paints last. A piece in an occupied slot is hidden until you remove the competing wardrobe item. The pet keeps its haircut when covered by a hat.

Return to **Pieces** to change the bounce during movement. Save a piece with its paint to the accessory drawer. The palette button beside a color picker lets you keep up to twelve named lists with twelve colors each. Palettes and the drawer stay local. Exporting a pet includes the colors used on that pet.

## Recipe reference

Use a regular stock template and UTF-8 JSON, up to 24 MiB. The [Workshop](../Workshop/README.md) and [Faces](../Faces/README.md) instructions also apply. Use file version 4 when adding a nonempty **finish.creator.detail**. Removing it returns to version 3 if expressions are present, version 2 if other creator work remains or version 1 otherwise. Imported GLB and OBJ bodies have their own fitting tools.

All keys below are optional. Omit inactive zero controls. Omit a tint for automatic color. A present tint of zero is black. Unknown detail fields, empty objects and explicit empty decal arrays are invalid.

| Key | Values |
| --- | --- |
| eyeL, eyeR | 0 inherit the underlying 3D eyes, 1 round, 2 oval, 3 almond, 4 cushion, 5 sleepy. Applies only with a 3D eye pair in expressions. |
| pupil | 0 round, 1 slit, 2 heart, 3 star, 4 wide. Applies only to 3D eyes. |
| brow, lash | Brow 0 none, 1 soft, 2 bold, 3 curious, 4 earnest. Lash 0 none, 1 flick, 2 fan, 3 double. |
| earL, earR | 0 natural, 1 pointed, 2 round, 3 fold, 4 sweep |
| lengthL, lengthR, tiltL, tiltR | Signed integers from −100 to 100 |
| fur, cheekTufts, earTufts, bounce | Percentages from 0 to 100 |
| mane | 0 none, 1 ruff, 2 full, 3 tousled |
| hair | 0 none, 1 sweep, 2 crest, 3 bob, 4 curls |
| browColor, furColor, hairColor | RGB integers from 0 through 16777215 |
| decals | Up to 32 marks, back to front |

Each decal needs integer fields **mount**, **shape**, **x**, **y**, **size**, **color**. Mounts 1 through 4 are hat, glasses, collar and backpack. Shapes 0 through 3 are dot, heart, star and stripe. Across and height both run from −100 to 100, with zero at the center and positive height upward. The back of a backpack faces the opposite direction. Size runs from 20 to 160 and color is a packed RGB integer. Keep all six decal keys, including zeros. Unused or covered slots retain their marks.

Run the application's `--check-pet FILE --out NEW_FOLDER` to inspect the exported file and the eight preview angles. Confirm that the face is visible, eyes close during sleep and each accessory stays attached during a run.
