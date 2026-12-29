# Custom Studio · 0.5.0

[![Four example pets turning and showing a paw](../../Preview/CustomExamples050.png)](../../Preview/Custom050.mp4)

[Watch the pets beside their originals](../../Preview/Custom050.mp4) · [Compare body shapes](../../Preview/CustomBody050.png) · [Watch the paw lift in stages](../../Preview/CustomPaws050.png)

## Try a new design

Open **Pets** and choose **+** or customize a pet. In **Shape**, try **Slim**, **Original** or **Chunky** and adjust individual sliders. Changing Build leaves the other sliders alone. Scroll past the body controls for the face, ear styles, tail shapes and extra markings. Drag the pet to turn it. Each slider has a reset arrow and each group has its own reset.

**Colors** has separate controls for light and dark patches, head, muzzle, nose, outer and inner ears, chest, belly, back, front and back legs, front and back paws, and tail. The base color, eyes, glint, extra markings, toe beans, tail tip and room accent have their own controls. Choose a swatch or open its color well. On a pet with a solid coat, Light fur adds a bib and socks, while Dark fur colors the ear and tail tips. A more specific color takes priority where two choices overlap.

In **Colors → Legs & paws**, choose a toe-bean color or **Show paw pads**. The pet shifts its weight and raises one front paw. Its pads stay visible while you compare colors. **Show whole pet** lowers the paw. Pause and Reduce Motion show the pose immediately.

## Four starting points

Use **File → Import Pet** on Mac and select one of these files. The four templates come with a fresh installation. Choose **Create** to keep your version. The original pets stay in your library.

| File | Starts with | Try changing |
| --- | --- | --- |
| [Tea Cake](Tea%20Cake.shadowpet) | Shadow | Narrow the round belly and compare the cream socks against the cinnamon coat. |
| [Sea Glass](Sea%20Glass.shadowpet) | Biscuit | Change the inner ears, paws and pale patches independently. |
| [Night Sky](Night%20Sky.shadowpet) | Atlas | Tint the dark stripes, tip the tail and change the two eye colors. |
| [Honey Bun](Honey%20Bun.shadowpet) | Frankie | Adjust chest width and ears while retaining the long dachshund body. |

## Recipes for artists and agents

Start from an exported template recipe, keep format `shadow.pet` and version 1, and preserve any existing motion and wardrobe data. These two optional objects belong inside `finish`. The fields are independent. Omit a pigment to restore the fitted coat. Omit a proportion or set it to zero to restore its base shape.

| Object | Allowed fields | Values |
| --- | --- | --- |
| `regions` | `light`, `dark`, `head`, `muzzle`, `nose`, `ears`, `innerEars`, `chest`, `belly`, `back`, `frontLegs`, `backLegs`, `frontPaws`, `backPaws`, `tail` | Integer sRGB from 0 to 16777215. Zero is black. |
| `proportions` | `build`, `chest`, `belly`, `hips`, `legs`, `paws`, `head`, `ears`, `tail` | Integers from −100 through 100. |

The full editor accepts template bodies and their fitted alternate looks. Imported 3D meshes keep the materials and shape supplied by the artist. A different movement family changes animation without repainting the body. A saved Studio look includes the current body and colors. Applying an outfit preset preserves them.

Use Shadow 0.5.0 or later to reopen these examples. Use 0.5.2 or later if you add Workshop edits. Earlier readers may discard new fields. The full desktop CLI's `--check-pet` option is described in the [creator guide](../AGENTS.md). The isolated visual preview opens samples from its File menu. All four examples were validated and re-exported using the Mac desktop CLI with the same JSON values.
