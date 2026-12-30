# Face studio · Windows build 116

Try [Solstice](Solstice.shadowpet), [Truffle](Truffle.shadowpet) or [Sorbet](Sorbet.shadowpet) with **Ctrl+O**. All three open offline on starter pets. Go to **Shape → Face studio → 3D & drawn**.

## Try a blink

1. Select **Eyes → Draw**. Start with the sketch, or use **Clear** and draw your own. Put one eye over a guide cross. **Mirror** draws its partner at the same time.
2. Open the **Rest** menu, choose **Blink** and click **Preview Blink**. With no blink frames, Shadow automatically closes and reopens the drawn eyes.
3. To make a special blink, choose **Start blank** and draw a short arc at eye level. Choose **Preview Blink** again. **Restore automatic animation** removes the custom sequence for that feature and action.
4. Turn the pet and check your work at desktop size. Choose **Apply** to return to Customize. Choose **Create** or **Done** to save, or **Save a copy** for a separate pet. **Ctrl+S** exports a local file.

## Make a talking mouth

Open Solstice, choose **Mouth → Draw**, then select **Voice** in the action menu. There are six frames. Loop them with the play button or watch them on the pet with **Preview Voice**. **Duration** is relative to the other frames in the action. A frame set to 10 lasts twice as long as one set to 5.

Use **+** for a blank frame or the copy button to duplicate the selected drawing. **Earlier** and **Later** change the order. **Trace** shows the previous frame as a faint guide. **Expand** gives you more room. Switching paper color only changes the drawing pad. **Ctrl+Z** and **Ctrl+Y** undo and redo whole strokes.

A blank frame deliberately hides that feature. Delete the last override or use **Restore automatic animation** to return to the Rest drawing. Keep at least one Rest frame. Action-specific drawings have priority over expressions such as Happy or Voice.

## Combine features

Try Truffle's 3D grin with a drawn nose. Choose **Original**, **3D** or **Draw** for each feature. You can return to Draw without losing your frames. **Reset selected** clears the chosen feature after confirmation. **Use pet color** removes a tint, and a second iris can have its own color.

| Feature | 3D choices | Drawing size |
| --- | --- | --- |
| Eyes | Round, Oval, Almond | 512 × 192 |
| Nose | Button, Triangle, Heart | 256 × 192 |
| Mouth | Smile, W, Grin | 256 × 160 |

## Share a design

Use the Windows preview build 116 or matching Mac 0.6.0 preview to exchange these files. Keep the original when trying an older preview. **Version 4** includes [extra details](../Details/README.md). Without those, **version 3** stores a nonempty `finish.creator.expressions` object on a built-in template or its copy. Designs with other [Workshop edits](../Workshop/README.md) use version 2. Ordinary pets and imported meshes use version 1.

- The optional selectors `eyes`, `nose` and `mouth` use 0 for the original, −1 for a drawing, or 1 through 3 for the 3D choices above. Optional `iris`, `otherIris`, `noseTint` and `mouthTint` are integers from 0 through 16777215. Omit a tint to inherit the original color.
- `eyeFrames`, `noseFrames` and `mouthFrames` hold at most 48 frames each, across all actions. Include at least one Rest frame in each supplied list. A drawn feature needs its list. Preserve hidden lists when switching styles.
- Each frame has `track`, `ticks` (1–100) and `strokes`. The tracks are −1 Rest, −2 Blink, −3 Happy, −4 Voice, −5 Sleep and 0–58 for individual actions.
- A stroke has an RGB integer `color`, `width` (0.005–0.5 of the shorter side), `opacity` (0–1), boolean `erase` and one or more `points`. Each point has `x` and `y` from 0 to 1, with the origin at top left. The two eye centers are (0.25, 0.5) and (0.75, 0.5).
- Allow up to 256 strokes and 8,192 points per frame, and up to 240,000 points per pet. Keep the whole file within 24 MiB.
