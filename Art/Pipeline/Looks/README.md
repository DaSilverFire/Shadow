# Shadow Studio 0.4.3

## Room to roam

[Play the 36-second film](../../Preview/FreeRoam043.mp4) or rebuild it on a Mac with Metal, Xcode and FFmpeg. [Grove.swift](Grove.swift) advances the live route through the window jump, toy interactions and family performances. The props use the solved paws. The last demonstration loads [Mittens](../../Creator/Mittens.shadowpet) from disk. The short sounds use the same effects as the desktop app. The camera sees only the staged artwork.

```sh
Art/Pipeline/Looks/export.sh grove staging/poses --proof
Art/Pipeline/Looks/export.sh grove staging/movie
```

The proof command draws selected frames. The movie uses all 2,133 frames at 60 Hz. To repeat the toy and movement checks independently, run `Art/Checks/check.sh` in the repository root.

## Record the set reactions

The [wardrobe](../../Creator/SetCatalog.json) has 54 full sets and 130 pieces. To record a reaction, the exporter builds the set from its individual pieces, checks which gesture the pet earned, then uses the editor’s camera, pose solver and sound cues. Each recording starts with a quarter second at rest and ends with the return to idle. The desktop app draws these pets live. The H.264 recordings are for the offline gallery.

With Xcode and FFmpeg installed, run either command in the project root. Use a fresh destination each time.

```sh
Art/Pipeline/Looks/export.sh sets staging/replays043
Art/Pipeline/Looks/export.sh sets staging/favorites043 scholar forage rose snug
```

The optional keys match [SetCatalog.json](../../Creator/SetCatalog.json). Each movie is 1280 × 640 at 60 frames per second with mono sound. The [eight mixes](../../Creator/Mixes) stay on their ordinary greeting until the missing pieces are worn.

## Create the wardrobe files

Run `Art/Pipeline/Looks/export.sh wardrobe staging/wardrobe043` in a Mac graphical session to render the 54 complete sets and every individual piece. [Wardrobe.swift](Wardrobe.swift) builds each recipe from the catalog, reopens it, checks the available reaction and renders the assembled outfit or the isolated piece from multiple angles. Use the matching filenames in `Full` and `Pieces` for a gallery. The `sets` mode above supplies the corresponding replays. Preview movies have no role in desktop playback.

## Happy Claps and the long dogs

[Play the film](../../Preview/Riverside.mp4) · [Meet the new cast](../../Preview/NewPets041.png) · [Try a costume](../../Creator/Riverside)

Open [Shadow’s new actions](../../Blender/Performances041/Shadow.blend) or [Frankie’s spin](../../Blender/Performances041/Frankie.blend). The old masters remain in their original locations. **Free Roam | Happy Claps** is the unadorned performance. [Clap Club](../../Blender/Costumes/Clap%20Club.blend) includes the star bow and jacket. The jacket’s coverage mask keeps the painted fabric separate from the original black fur. **Loading | Stretch and spin** is also in [Pretzel](../../Blender/Animals/Pretzel.blend) and [Schnitzel](../../Blender/Animals/Schnitzel.blend).

The six wearable reactions share the same body motion and accent timing as the corresponding Free Roam acts. The [performance tests](../../Checks/RoamEncore.cpp) measure the paw separation around each clap, the lift and landing, the two pebble flights and the continuity of every act. The [loading tests](../../Checks/LongDog.cpp) exercise starts, stops and interrupted turns at five refresh rates.

Use the following commands with fresh output folders. The first captures the live Mac renderer and Foley cues with FFmpeg. The second builds the 14 updated actors and six standalone outfit scenes.

```sh
Art/Pipeline/Looks/export.sh riverside staging/film041
Art/Pipeline/Looks/export.sh scenes staging/actors041 Shadow Frankie Pretzel Schnitzel Flynn Onyx Skye Kodiak Brook Kelp Skipper Noodle Pearl Churro
```

## Creator coats and Free Roam

The [16 new coat designs](../../Preview/Coats40.png) have [editable Blender scenes](../../Blender/Coats). Each contains 84 Actions on the original 48-bone rig. Search for **Free Roam** in the Action Editor to find the four new takes for that movement family. The body keys are sampled at 60 fps. The desktop draws the little signs separately. The [preview film](../../Preview/RoamMemes.mp4) shows those cues with the animated models.

For a fresh export, run the following from the project root with unused destinations. The selected names are stable recipe keys. Exporting just a few skips all other models.

```sh
Art/Pipeline/Looks/export.sh scenes staging/coats shell smoke mau flame rblue pointpatch aby magpie berner cavalier kelpie dapple toller sheltie boston setter
Art/Pipeline/Looks/export.sh tracks staging/roam Ember Clover Jun Bandit
```

The [shared pose sampler](../../../Sources/ShadowCore/RoamActs.hpp) supplies the family performances. Tracks 201–228 contain the 28 Free Roam acts, with track 301 reserved for the dachshund spin. [Gallery.swift](Gallery.swift) builds the 4 × 8 coat atlas, the outfit fittings, the twelve wind-up mouse poses and the earlier films. [Riverside.swift](Riverside.swift) captures the new acts. All six [outfits](../../Preview/Outfits40.png) use editable parts from the same wardrobe as the app.

[Fourteen new woodland pets](../../Preview/Woodland.png) · [Family models and markings](../Animals/README.md) · [Mac tour](../../Preview/Shadow.mp4) · [Import a model](../../Creator/README.md)

[Five more dogs, four foxes and four rabbits](../Animals/README.md) · [Twelve new costume shots](../../Preview/Memes37.mp4) · [The new pets in motion](../../Preview/NewPets.mp4)

[Watch the costume performances](../../Preview/Memes.mp4) · [Check the ears](../../Preview/Ears.mp4) · [Watch the purr](../../Preview/Purr.mp4) · [Inspect a muzzle turn](../../Preview/Mouths.mp4)

## Edit a performance

Open a pet from [Blender](../../Blender) or build a scene with the commands below. The exporter can rebuild all 56 pets, the [16 classic looks](../../Preview/CreatorLooks.png) and 16 more coats as independent scenes on the same 48-bone rig. The 59 original Actions remain available. In the Action Editor, search for **Bright Eyes** to find the extra takes sampled from the current live engine. The selection depends on the family. Set the timeline to the range of your chosen take. Both endpoints are included at 60 fps.

| Cats | Dogs | Cat frames | Dog frames |
| --- | --- | ---: | ---: |
| Wind-up sneeze | Double sneeze | 1–113 | 1–113 |
| Flycatcher | Air catch | 1–128 | 1–128 |
| Blow a kiss | Puppy kisses | 1–123 | 1–123 |
| Spooky arch | Howl | 1–140 | 1–140 |
| Purr and knead | Play bow | 1–157 | 1–157 |
| At rest | At rest | 1–241 | 1–241 |
| Listen | Listen | 1–96 | 1–96 |
| Ears in flight | Ears in flight | 1–27 | 1–27 |
| Dream flick | Dream flick | 1–217 | 1–217 |
| Alien chirp | Space paddle | 1–132 | 1–137 |
| Piano solo | Much wow | 1–138 | 1–135 |
| Big tears | Keep away | 1–149 | 1–141 |
| Toaster pop | Let me do it | 1–110 | 1–146 |

The original cast opens on **Reach**. Pick a take in the Action Editor. In Pose Mode, select **Jaw**. Its Y scale opens the mouth. Set its **Articulation** property to 0 for panting, +1 for a bark or −1 for a lick. The **Live muzzle and crown** mesh holds eight sculpts per expression. The previous insert and crown are hidden in each dog file. The new shapes use arithmetic drivers that work with automatic script execution off.

## Edit the costumes

The last four rows above are the body takes. For a complete shot, open **Costumes**. Each file has a marked timeline and one performance. Select a named prop in the Outliner to retime it separately from the body. For example, **Butter** is attached to the head and pops off **Toast**. In the Long Nose scene the **Follow the scent** shape key moves the muzzle and nose together.

| File | Cast | What moves |
| --- | --- | --- |
| Gnarp Gnarp | Pebble | The antennae lean apart in time with the chirps |
| Keyboard Cat | Mango | Two groups of keys respond to the paws |
| Banana Cat | Mochi | Two peel flaps swing and the tears fall in sequence |
| Bread Cat | Dumpling | Butter bounces twice on the toast frame |
| Geeble | Sunny | Ringed antennae bob above a flying saucer |
| Doge | Shiba Inu | A hand-lettered WOW badge springs up |
| No Take Only Throw | Biscuit | The ball comes forward, then pulls away |
| Long Nose | Koda | The nose stretches, sniffs and returns with a chip |
| Bamboo Buffet | Jun | A bamboo shoot bends and the cut tip comes away |
| Very Fierce | Saffron | A sunflower and a bee with separate wings |
| On a Roll | Cedar | A plate tips and a piece of sushi flips |
| Lantern Walk | Jun | A glowing lantern rocks among three fireflies |
| Trash Panda | Bandit | A lid pops up from a tin |
| Snack Bandit | Nutmeg | A cookie bursts into crumbs |
| Wash Day | Ash | Four bubbles rise from the basin |
| Night Shift | Bandit | A lens follows paw prints to a jewel |

These are editable studies with a chosen cast. In the app, the gear fits every eligible original and custom pet. The costume scenes paint the fabrics onto the rest mesh. The desktop draws fine stitches, expression marks, highlights, a second layer of ear motion that responds to pointer input and the optional sound cues. The [balloon shot](../../Preview/Pop.blend) has its own [recipe](../../README.md#balloon-pop).

## Rebuild

Use a Mac with a C++17 compiler, Blender 5.2.2 and NumPy in Blender. For the gallery use full Xcode, Metal and optionally FFmpeg. Run from the project root. Choose fresh destinations and allow about 6 GB of working space for the full export.

```sh
Art/Pipeline/Looks/export.sh scenes staging/featured Shadow Pebble shiba
Art/Pipeline/Looks/export.sh scenes staging/all
Art/Pipeline/Looks/export.sh gallery staging/illustrations
```

Set `BLENDER` to the executable if Blender lives outside Applications. The first command makes three pet files plus the Clap Club, Gnarp Gnarp and Doge shots. The full export writes 88 puppets to **Blender** and 34 shots to **Costumes**. It reopens the results. Inspect the views under **Proof** and the four angles of each shot under **CostumeProof**. Review embedded paths in any new files before sharing them.

The gallery uses the actual Mac renderer for the creator atlas, thumbnails and film frames. With FFmpeg it also writes the reels at 60 fps, including audio on the purr and meme reels. Review the atlas before replacing `Looks.png` in [Assets/Cats](../../../Assets/Cats).

For only the intermediate data, run `Art/Pipeline/Looks/export.sh tracks staging/tracks`. [Export.cpp](Export.cpp) writes one directory per recipe. Each take includes a little-endian array of 48 row-major 3×4 float32 skinning matrices per sample. The export also stores fur positions and colours for creator looks, muzzle surfaces and articulation for dogs, fitted prop triangles and vertices for each family's costume takes, and the dog’s nose extension.

## Change a design

1. [Looks.cpp](../../../Sources/ShadowCore/Looks.cpp) defines the persistent design keys, source rig and coat recipes. [MemeKit.cpp](../../../Sources/ShadowCore/MemeKit.cpp) fits the accessories and gives the moving pieces their own transforms.
2. [Flourishes.hpp](../../../Sources/ShadowCore/Flourishes.hpp), [MemeActs.hpp](../../../Sources/ShadowCore/MemeActs.hpp), [Purr.hpp](../../../Sources/ShadowCore/Purr.hpp) and [Ears.hpp](../../../Sources/ShadowCore/Ears.hpp) define the performances. [Companion.cpp](../../../Sources/ShadowCore/Companion.cpp) manages interruption and blending.
3. [bake.py](bake.py) checks vertex order, maps the exported matrices into continuous local quaternion keys and compares 43 anatomical joints at nine times per new Action. [canine.py](canine.py) fits the mouth, checks all 24 keys and verifies their response after reloading. [proof.py](proof.py) renders three headings for each cat and six views for each dog.
4. [costumes.py](costumes.py) builds detachable meshes, resolves their motion relative to the parent bone, then checks their world transforms on every saved frame. [textiles.py](textiles.py) paints the clothes using the unposed coordinates. Keep the palette in sync with [PetMeme.swift](../../../Sources/ShadowMac/PetMeme.swift).
5. Changes made directly in a Blender copy stay in that file. To ship a change, update the corresponding source recipe and rerun the [checks](../../README.md#checks-and-handoff). The app loads only its local runtime assets.
