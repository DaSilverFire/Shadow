# Shadow 0.5.0 · Studio

[![Shadow and the eight trick buttons](../Preview/Studio050.png)](../Preview/Studio050.mp4)

[Watch 30 seconds of new tricks](../Preview/Studio050.mp4) · [Browse the pets](../Preview/Hearth050.png) · [Try a look](../Creator/Lookbook) · [Photo controls](PhotoStudio.md)

## A first visit

Open **Pets → Pet library → New**. Pick one pet or choose **Select → Select shown** to take home all sixteen. The library downloads selected models or uses a local 0.5.0 pack. Choosing which pet to use stays separate from getting a pet.

Try **Studio → Tricks → Heart paws**. Tap again to switch sides, or choose **Surprise me**. The thumbnails show the current pet in each pose. To send a postcard, open **Photo studio**, select **Heart paws** as the pose and drag the picture to turn the pet. Try [Portrait](../Preview/Portraits050.png) for a close-up or **Full body** to show the whole outfit. Choose a backdrop and caption or switch to **Sticker** for a transparent cutout. [See the camera](../Preview/Photo050.png).

On Mac, ⌘1 opens Pets, ⌘2 Play, ⌘3 Settings and ⌘4 Studio. In Studio, ⇧⌘P opens Photo studio. Click the little house in the menu bar for the compact preview.

## Meet the neighbors

| Family | New pets and coats |
| --- | --- |
| Cat | Dahlia · Smoke calico, Toast · Flame point |
| Dog | Scout · Border collie, Dottie · Lemon beagle |
| Fox | Flint · Smoky pearl |
| Rabbit | Cocoa · Chocolate Dutch |
| Red panda | Chili · Cinnamon |
| Raccoon | Bramble · Silver |
| Otter | Puddle · Golden river |
| Ferret | Mint · Silver mitt |
| Squirrel | Briar · Mahogany |
| Skunk | Plum · Lavender |
| Hamster | Chips · Cinnamon banded |
| Guinea pig | Toffee · Chocolate tricolor |
| Wolf | Luna · Blue gray |
| Bear | Orson · Spectacled |

The library has 106 models across 14 movement families. Six cats and six dogs ship inside the app. The other 94 pets live in the accompanying pack. The previous 90 bodies keep their original identities. Browse the [editable scenes](../Blender/Animals) or the [coat recipes](../Pipeline/Animals/hearth.py).

## Play

[![The six games on the Play shelf](../Preview/Play050.png)](../Preview/Play050.png)

Click the room name to visit **Alpine** and **Pond**, then switch the light. The view through the window follows the room choice. Pick a game by name or number. Completed rounds update local personal bests. Return replays a finished round and Escape leaves it.

| Game | How to play | Personal best |
| --- | --- | --- |
| Bubble Pop | Pop twelve bubbles with your pet. | Fastest time |
| Target Toss | Roll the ball through three targets. | Fastest time |
| Peekaboo | Watch the toy mouse and pick its box. | Fewest guesses |
| Moon Bells | Echo four tunes by clicking the bells or pressing 1–3. Press R to hear a tune again. | Fewest replays |
| Star Catch | Move the basket with the pointer or 1–3. Catch eight stars and dodge the raindrops. | Fewest misses |
| Paw Post | Click a neighboring stone, drag or use the arrow keys. Pick up an envelope, then deliver it. Finish three deliveries. | Fewest steps |

## Studio

- **Tricks** offers Peekaboo, High five, Tiptoe, Curtsy, Star jump, Wiggle, Balance and Heart paws. Pick a favorite to celebrate a finished timer. [Animation notes and checks](Tricks050.md)
- **Looks** saves up to 18 combinations of color and clothing per pet. Give a look a name before saving it. You can undo an outfit change or restore the last deleted look. The [twelve outfit recipes](../Creator/Lookbook/Lookbook.png) combine existing pieces. Import a sample using **File → Import Pet** and save it as a new pet. An imported 3D model keeps its own materials and can still pose for photos.
- **Focus** runs a 1–120 minute timer with five quick choices, pause, resume and an optional five-minute break. On Mac the menu bar shows remaining minutes and a checkmark at the end. Closing the preview ends the session.
- **Desk** has six cursor styles with Undo. Heart at least two installed pets to rotate them every 5, 15, 30 or 60 minutes, or choose **Next favorite**. Rotation starts off. The Mac preview can switch visitors when the window is in the background. It waits for an open photo draft, an edit or an active timer to finish.

The isolated preview leaves the system cursor and installed pet alone. The full Mac adapter adds **Perform a Trick** to the menu-bar pet's right-click menu. Optional favorite tricks and automatic visits wait for quiet moments and respect typing, games, protected displays and Reduce Motion. Test the live adapter separately before release.

## 3D Rooms revision

The [3D Rooms preview](../Pipeline/Rooms/README.md) introduced five miniature sets. Its main views use Blender-rendered sets. The original illustrated preview is preserved separately. [Compare day and night](../Preview/Rooms050.png) or [watch the current film](../Preview/Rooms050.mp4).

## Sound revision

The sound preview includes the 3D sets and the [new sounds](../Audio/README.md). Choose **Settings → Reactions → Sounds** and use the speaker for volume. Studio performances, Play, petting and the creator use the same library. The build has its own settings and pet folder, separate from the older room previews.

## Drawing revision

The current [Art Studio](Drawing050.md) includes both the 3D scenery and sound bank. Try the local practice pad under **Settings → Reactions → Drawing tools**. External tool following belongs to the desktop adapter. The isolated preview leaves the installed pet and actual cursor alone.

## Custom Studio revision

The latest local preview includes the revised drawing camera, expanded [shape, color and paw controls](../Creator/CustomStudio/README.md), and four examples beside the offline pack. The [native demo](../Preview/Custom050.mp4) compares each example with its starter body.

## Reproduce a local Mac preview

Use the repository root, Xcode with the macOS SDK, Python 3 and a working starter app for sounds and icons. Choose a fresh temporary directory. These commands do not replace the installed app.

```sh
scratch="$(mktemp -d)"
export SHADOW_SCRATCH="$scratch" SHADOW_JOBS=3
export SHADOW_COLLECTION="$scratch/Collection"
python3 -B Art/Pipeline/Library/bundle.py make Assets/Cats "$SHADOW_COLLECTION" 0.5.0
python3 -B Art/Pipeline/Library/bundle.py check Assets/Cats "$SHADOW_COLLECTION" 0.5.0
SHADOW_CHECK_DIR="$scratch/core" bash script/test_core.sh
bash Art/Checks/check-sound.sh --sanitize
bash Art/Checks/check-drawing.sh
bash Art/Checks/check-custom.sh
bash Art/Checks/check-mac.sh
bash Art/Checks/check-studio.sh "$SHADOW_COLLECTION" "$scratch/Review"
python3 -B Art/Checks/room_preview.py "$HOME/Applications/Shadow.app" "$scratch/Shadow Custom Studio Preview.dmg"
```

The Mac preview uses a separate bundle identifier, settings and pet library. The disk image includes the offline pack. Open the app directly on the disk. This ad hoc build is intended for local use. The preview entry point skips the desktop overlay, installation and updater. Use the [distribution build](../Pipeline/Updates/README.md) for a normal Mac installation.

To regenerate the postcards, outfit files and silent H.264 film, install FFmpeg with libx264 and run the following command in the same shell. Review the output before replacing any checked-in artwork.

```sh
bash Art/Checks/check-studio.sh "$SHADOW_COLLECTION" "$scratch/Showcase" --showcase
```
