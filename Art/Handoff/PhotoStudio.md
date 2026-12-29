# Photo studio

Open Photo studio from Studio. It uses the selected pet, including its fitted outfit, custom model and motion. The preview never reads from the desktop. No camera, screen recording or new account is involved.

- Choose **Moonrise**, **Meadow**, **Sundown** or **Cabin** for a postcard. Edit the caption or clear it to give the scene a taller frame.
- **Full body** starts with the whole pose. Switch to **Portrait** for a closer view centered on the head. The card stays the same shape. Try **Angle** to turn the face, then **Size** to give ears and headwear more room.
- Choose **Sticker** to get a cutout on transparent pixels. Stickers always include the whole pet, even when you started from Portrait. The checkerboard shows where other apps can draw through the image. The white edge prints. The caption is preserved when you switch back to a postcard.
- Click the pose name for everyday actions and tricks. Use the arrows to move one pose at a time. Drag **Moment** to catch an expression. Drag the picture left or right to turn the pet, or use **Angle** with the keyboard.
- **Copy** puts the full PNG on the pasteboard. **Save PNG** opens the system file picker. The print is 2048 × 1536 pixels. The sticker is 1536 × 1536 pixels. Both use the sRGB color space.
- **Reset** returns to the original composition. Closing the studio discards only the current photo edits. Photos do not change the pet on the desktop.

## Implementation

[PhotoStudio](../../Sources/ShadowMac/PhotoStudio.swift) keeps a local draft for the current window or panel. The window has a single control column. The panel keeps the same preview visible with tabs beneath it. Palette, keyboard focus, sliders and buttons use the rest of Shadow’s controls.

[PhotoLens](../../Sources/ShadowMac/PhotoLens.swift) samples the actor in place. A small alpha pass measures the fully posed, dressed silhouette for framing, then the actual mesh is projected again into a larger target. Backdrops, size and captions reuse the most recent preview cutout. The editor renders only on changes. [PhotoArt](../../Sources/ShadowMac/PhotoArt.swift) composites the same normalized scene for preview, print and clipboard.

## Offline checks

The [test fixture](../Checks/PhotoChecks.swift) uses the same test bundle as [check-studio.sh](../Checks/check-studio.sh). With the fixture function defined, compile and run it from the project root with the following arguments.

```sh
run_fixture PhotoChecks "$results/Photo" "$PWD/Assets/Cats"
```

Open **Portraits.png** to check the three rows of pets. Each row shows Full body facing forward, then Portrait turned left, facing forward and turned right. Look for intact ears on Clover, a visible wizard hat on Biscuit and a clear face on Shadow. **Portrait.png** is the full-resolution print for comparison with **Sundown.png**. The fixture compares the decoded pixels at both sizes and checks the sticker stays square and transparent with either framing choice.

The fixture requests native PNG renders, checks the transparent and opaque corners, validates an imported 3D model, transfers the PNG on a private pasteboard, and draws the project’s controls in an invisible nonactivating panel. Mouse events go to that panel alone. The general pasteboard and the desktop remain untouched.
