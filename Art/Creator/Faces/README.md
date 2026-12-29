# Faces in Shadow 0.5.2

Open an example from **File → Import Pet** on Mac, then choose **Workshop → Face → Custom face**. All three examples work with the starter pets. On Windows, press **Ctrl+O**, select the file and open **Shape → Face studio → 3D & drawn**. Use Shadow 0.5.2 or later.

| Try | What to look for |
| --- | --- |
| [Solstice](Solstice.shadowpet) | Select Mouth → Draw → Voice and play the six-frame call. Watch the gold eyes blink automatically, then switch to the hand-drawn happy and sleeping eyes. |
| [Truffle](Truffle.shadowpet) | Turn the dog to see raised oval eyes, two iris colors and a button nose. The 3D grin follows the jaw and closes at rest. |
| [Sorbet](Sorbet.shadowpet) | Mix almond eyes with a drawn nose and mouth. Try the wider happy smile. |

## On the Mac

1. Choose Eyes, Nose or Mouth. Each can use Original, 3D or Draw. Switch back to Draw later to find your saved frames. Shape still changes where the features fit.
2. In Draw, start on Rest. The starter marks are editable. Use the frame options beside the copy button to clear the drawing if you want a blank canvas. Each stroke, including its mirrored partner, undoes in one step.
3. The vertical guide down the middle separates the two eyes. Draw on the left half with Mirror enabled to make a matched pair. Turn Mirror off for highlights or a wink. Change the pad background for dark or pale ink. Use the diagonal arrows to enlarge the pad.
4. Open the menu labeled Rest. A dot marks a track with drawings. Choose Blink, Happy, Voice, Sleep or one specific move. When a track is automatic you can copy the rest drawing or start blank. A blank frame deliberately hides that feature.
5. Use + for a new blank frame or the overlapping squares to duplicate. Select a frame by number. Trace the preceding frame with the layers button. In frame options you can reorder, clear, delete or restore automatic motion. **Duration** gives a frame its share of that action. A frame set to 20 lasts twice as long as one set to 10.
6. Play the frames in the editor to check the order. Use **Try moves** to see the performance at its real speed. Select another action from Preview or turn the pet to check the sides. Choose Edit to return. **Apply** returns to the pet editor. Save or export the design there.

The editor holds the selected drawing still while you work. In motion, the rest drawing follows gaze, blinks, mood and jaw opening. Adding a track overrides just that feature for that occasion. A specific move has priority over a shared expression. Remove its last frame to fall back again. The last rest frame is protected. The Workshop reset menu clears the custom features while leaving the underlying shape, accessories and coat intact. You can undo this.

## Authoring portable recipes

Use inert UTF-8 JSON. Start from an example or an export, preserve unrelated settings and keep the original. The 24 MiB limit applies to the complete file. Use a regular Shadow template, including coat variants. External GLB and OBJ models have their own geometry and cannot use the Workshop bindings.

| Field in `finish.creator.expressions` | Values |
| --- | --- |
| `eyes` | 0 original, −1 drawn, 1 round, 2 oval, 3 almond |
| `nose` | 0 original, −1 drawn, 1 button, 2 triangle, 3 heart |
| `mouth` | 0 original, −1 drawn, 1 smile, 2 double curve, 3 grin |
| `iris`, `otherIris`, `noseTint`, `mouthTint` | Optional packed RGB integers from 0 to 16777215. Omit to inherit. |
| `eyeFrames`, `noseFrames`, `mouthFrames` | Optional arrays of 1–48 frames per feature. Required for a drawn selection. Keep the array when switching to a mesh. |

Omitted selectors use the original. A nonempty expressions object requires file version 3. Other Workshop designs use version 2. Plain pet recipes keep version 1. Include all required keys in each frame, stroke and point. The following is one frame, suitable for a simple nose.

```json
{
  "track": -1,
  "ticks": 10,
  "strokes": [
    { "color": 15431302, "width": 0.35, "opacity": 1, "erase": false,
      "points": [{"x": 0.41, "y": 0.44}, {"x": 0.59, "y": 0.44}, {"x": 0.5, "y": 0.6}] }
  ]
}
```

- Every array needs at least one rest frame. Track IDs are −1 rest, −2 blink, −3 happy, −4 voice, −5 sleep and 0–58 for the shared clip IDs. Hold times are integer ticks from 1 to 100. Frames on the same track play in file order. Blinks follow eyelid closure and reverse on reopening.
- Use 0–256 strokes and at most 8,192 total points per frame. Keep the whole pet at or below 240,000 points. Each stroke needs at least one point. Coordinates are normalized from 0 to 1 with the origin at top left. Width is a fraction of the short edge from 0.005 to 0.5. Opacity is 0 to 1. Erasing affects earlier strokes in this frame only.
- The paired eyes use 512 × 192 pixels with centers at (0.25, 0.5) and (0.75, 0.5). Nose uses 256 × 192 and mouth uses 256 × 160. Keep a little room at the edges. Check profiles, closed eyes, opening jaws and the small pointer preview.
- Validate against the Shadow executable with `--check-pet FILE --out NEW_FOLDER`. Reopen the exported file and compare parsed fields. Inspect all views in Preview.png and then try the actual animation. A still image alone cannot verify timing.
