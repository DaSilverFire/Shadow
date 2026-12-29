# Shadow 0.5.0 · Drawing tools

[![Shadow holding the brush beside the practice pad](../Preview/Drawing050.png)](../Preview/Drawing050.mp4)

[Watch the tools turn with the pets](../Preview/Drawing050.mp4) · [Studio guide](Hearth050.md) · [Hear the sounds](../Audio/Shadow050.mp3)

## Try it

Open **Settings → Reactions → Drawing tools** in the main window or compact panel. Leave **Auto** selected and draw on the practice pad. Choose **Pencil** under the pad, then **Brush**. The pet switches with the tool. Turn the pet to see how it holds the handle. Undo takes away one stroke. Clear starts over. The pad forgets the sketch when you leave.

The isolated development previews demonstrate this inside Shadow. They leave desktop input and the installed companion alone. The full desktop adapter applies these rules to other applications.

| Mode | What the pet carries |
| --- | --- |
| Auto | The selected brush or pencil when the app exposes it. A recognized eraser, selection or navigation tool puts the prop away. |
| Brush | A red-handled paintbrush with a turquoise tip. |
| Pencil | A yellow hexagonal pencil with a pink eraser. |
| Off | No drawing prop. The usual app rules apply. |

The mode above the pad decides what the pet carries. The tools below the pad choose what you draw with. In Auto they work together.

## On a Mac

Pixelmator Pro, Pixelorama, Krita, Photoshop and other dedicated art programs have [built-in app rules](../../Sources/ShadowMac/ArtToolWatch.swift). Pixelmator starts with the brush, Pixelorama with the pencil. A tool change requires the app to expose recognizable control metadata and Shadow to already have Accessibility access. When the selection is unavailable, Auto uses the last known tool for the active app or starts with the app default. Choosing a fixed tool works without Accessibility.

**Drawing apps → Add drawing app** includes an extra app. Its bundle identifier and display name are saved locally. Extra apps default to a brush in Auto. They receive no toolbar queries. Select the name again under **Remove an added app** to forget it. Adding a browser applies the choice across that browser.

The Mac adapter keeps the native precision cursor by default. An explicit **Follow apps** cursor rule still wins. App exclusions, pause, videos and games take priority. The drawing route keeps pointer tracking, sleep and waking. Hatching, pressing, dragging and zooming leave the paws, tumble and toy reactions quiet. The prop is put away during sleep, meals, speech, special tricks, keyboard use and other incompatible actions. Arbitrary imported meshes lack a known mouth location, so the prop stays off on those bodies.

## Implementation and checks

- [Drawing.cpp](../../Sources/ShadowCore/Drawing.cpp) builds the mesh at the fitted lip line. The handle, crimp, bristles and wet tip or sharpened wood and graphite share a single skinned mesh. The head joint drives it. No bones, paw contacts or pet files change.
- [CatRenderer.swift](../../Sources/ShadowMac/CatRenderer.swift) caches each tool only when needed and adjusts the mouth on a rendering copy. A second preview of the same pet stays independent.
- [ArtToolWatch.swift](../../Sources/ShadowMac/ArtToolWatch.swift) uses bounded background queries and rejects stale results on app changes. It never requests Accessibility, reads a canvas, scans document text, records keys or sends data. The exact label list is English. An app can change its control identifiers or hide its palette.
- [Desktop.swift](../../Sources/ShadowMac/Desktop.swift) uses `sc_art_step` for drawing routes. The preview builder uses its own application ID, preferences and offline library. See [the practice pad](../../Sources/ShadowMac/DrawingStudio.swift) and [its tests](../Checks/ArtStudioChecks.swift).

Run the following from the repository root. The optional control test queries a separate invisible AppKit fixture owned by the test. Without preexisting permission it skips that check.

```sh
bash script/test_core.sh
bash Art/Checks/check-drawing.sh --controls
```

In Mac 73 the full sheet gives the tool additional room beyond the square used to frame the body. [Projection tests](../Checks/ArtPaperBounds.swift) cover every turn on every supported body. The [Studio check script](../Checks/check-studio.sh) runs the main, small and menu bar layouts. Its `--showcase` option also renders the drawing film. [ArtViews.swift](../Checks/ArtViews.swift) produces fit sheets for both tools and all 106 pets. The 32 creator looks run through the geometry checker too. Before release, check real tool palettes on both operating systems, especially when switching shortcuts, entering secure fields or working at high DPI.
