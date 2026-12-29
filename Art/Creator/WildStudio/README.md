# Wild Studio · 0.5.1

![Sprout, Campfire and Orbit seen from six angles and poses](Recipes.png)

Choose **File → Import Pet** on Mac or press **Ctrl+O** on Windows. Open a sample from the WildStudio folder. Each uses a starter pet. Edit it in **Shape**, turn the preview by dragging, then choose **Create** to save a separate design.

| Design | Template | Try this |
| --- | --- | --- |
| [Sprout](Sprout.shadowpet) | Shadow | Compare a fan tail with a taper. Move Fluff from Smooth to Fluffy to see the longer strands in profile. |
| [Campfire](Campfire.shadowpet) | Biscuit | Recolor the saddle pattern, then turn Biscuit around to see the pom tail. |
| [Orbit](Orbit.shadowpet) | Atlas | Try a different pattern and change its pigment in Colors. |

**Moves like** controls the underlying animal's gait, voice and reactions. For a new big cat, open **Pet library → New** and choose Sola the tiger, Lumi the snow leopard or Leo the lion.

## Editing a template file

Keep the version 1 [template format](../AGENTS.md) and start from an exported file. All the fields below are optional integers. Omit the neutral entries. Use a built-in template or its coat variant. External meshes keep the shapes and textures from their own files.

| Field | Values |
| --- | --- |
| `finish.groom.head` | 0 Original, 1 Apple, 2 Wedge, 3 Square, 4 Heart |
| `finish.groom.tail` | 0 Original, 1 Fan, 2 Taper, 3 Paddle, 4 Pom |
| `finish.groom.pattern` | 0 Original, 1 Tiger, 2 Rosettes, 3 Saddle, 4 Dapple, 5 Tuxedo, 6 Marble |
| `finish.groom.pigment` | 0 through 16777215 in RGB order. Omit for automatic contrast. |
| `finish.groom.fluff` | 0 through 100. The coat grows around the cheeks, chest and tail. |

The older Round, Narrow, Slim, Plume and Brush choices keep their original fields. Select a single head style and a single tail style in the app before exporting. Proportions and regional colors are independent. The [previous four examples](../CustomStudio/README.md) show how these combine. Keep a copy of your original before opening a design in an older editor, which may discard newer fields.
