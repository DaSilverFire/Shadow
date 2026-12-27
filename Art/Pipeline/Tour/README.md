# Shadow on Mac

[Watch the tour](../../Preview/Shadow.mp4) · [Compare both loading tricks](../../Preview/Loading.mp4) · [Watch the slime in slow motion](../../Preview/Slime.mp4)

The main film runs for 78 seconds at 1920 × 1080 and 60 fps. The eleven chapters are embedded in the MP4. The eight-second comparison and twelve-second close-up are silent. The close-up samples the split and reunion at 240 Hz for the second pass.

[Watch the twelve-second Play close-up](../../Preview/Playroom.mp4) for a better view of the painting, mouse and Peekaboo layers. [Playroom.swift](Playroom.swift) follows the mouse on the rug and finds two clues from the positions of the visible toy. Use the `build` stage followed by `playroom` to remake it without rendering the whole tour. The result is 1280 × 720 at 60 fps. The second box is chosen by the game.

For 0.4.0 the two chapters at 0:36 and 0:42 use the new coat and outfit controls, the [wind-up mouse and layered parcel](../../Preview/MouseBox40.png), and the painting above the [sunroom rug](../../Preview/Play.png). To find the acts that play on spare monitors, watch [the separate Free Roam film](../../Preview/RoamMemes.mp4).

| Time | Scene |
| --- | --- |
| 0:00 | Meet Shadow |
| 0:04 | Run, click, roll, drag a window and make room to type |
| 0:16 | Split into five, run a circle, merge and wait with the spinner |
| 0:22 | Switch between the six families |
| 0:30 | Costume reactions from the new families |
| 0:36 | Choose Black smoke, try In bloom and Stargazer, then turn and save the cat |
| 0:42 | Play fetch with Biscuit, then wind up the mouse beside the parcel |
| 0:48 | Import Acorn, try red panda movement and find Export |
| 0:58 | Size and color the cursor, choose a game to follow and try the crosshair |
| 1:06 | The menu-bar pet and a vertical sprint |
| 1:12 | Shadow dreams of a fish |

## Build the films

Use a Mac with a logged-in graphical session, full Xcode and Metal, Python 3 with NumPy, and FFmpeg with libx264 and AAC. From the project root, supply a fresh working directory outside the source tree. The artist can select Python with `PYTHON` and reuse the Mac checks' Swift build with `SHADOW_SCRATCH`.

```sh
Art/Pipeline/Tour/make.sh staging/tour
```

To work on a shot, use an existing tour directory and give one stage as a second argument. Run **build**, **pages**, **proof**, **wheel**, **scenes**, **score** and **join** in that order for a full revision. **pages** uses private preferences. It sends AppKit mouse events only to a hidden test window. Review the images after capture, especially the wardrobe and the movement picker. A machine with a slow GPU can take longer to draw thumbnails. **scenes** streams complete frames straight to FFmpeg. **join** checks that the movie can be decoded. Inspect the results before copying `Shadow.mp4` and `Loading.mp4` into [Preview](../../Preview).

For a partial re-render, set `SHADOW_SCENES="waiting importPet"` before running the `scenes` stage. The other chapters must already be present. The `wheel` stage also writes `Slime.mp4`.

## What the camera sees

- [Pages](Pages.swift) records the app's SwiftUI views with a temporary pet library. [Settings](Settings.swift) and [Scenes](Scenes.swift) use the actual control positions, animate the pointer and draw the pets separately in Metal. The imported chipmunk uses the same [GLB](../../Creator/Acorn.glb) and [portable pet](../../Creator/Acorn.shadowpet) as the examples.
- [Desktop](Desktop.swift) draws a fictional notes window and postcards against an illustrated landscape. Only scripted pointer samples and typing counts reach the shared engine. No screen recording, user applications, documents, keyboard inputs or personal preferences are captured.
- [Players](Players.swift) feeds the app's Play physics a timed throw and checks for the catch and return. [Layers](Layers.swift) reads only surfaces created by the fixture for the split, orbit and merge. [Night](Night.swift) uses the sleeping rig, lip and head positions, and the app's real fish, thought bubble and droplet.
- [Score](Score.py) synthesizes the original instrumental **Little Footsteps**. [Extras](Extras.swift) uses Shadow's effects and voice generators. The mixer reads the costume timings from the app. No external music or sample pack is required.

The film is a staged demonstration. Its shot lengths, zoom, transitions and music belong to the movie. For example, the ending cuts to a sleeping pet without waiting a minute.
