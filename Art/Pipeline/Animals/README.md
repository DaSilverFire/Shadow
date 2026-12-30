# Shadow’s animal workshop

[Open the 92 editable models](../../Blender/Animals) · [New portraits](../../Preview/NewPets041.png) · [Riverside film](../../Preview/Riverside.mp4) · [Woodland portraits](../../Preview/Woodland.png) · [Mac tour](../../Preview/Shadow.mp4)

Each file opens as an independent scene in Blender 5.2.2 LTS. Use the Action Editor on **Shadow • puppet**. Search for **Bright Eyes** to select a performance. The first 59 takes correspond to the desktop movement slots. The remaining actions include greetings and the costume poses. The Text Editor contains a list of takes with their frame ranges. Keep automatic script execution off.

| Family | Starter scene | Actions per file | Try first |
| --- | --- | ---: | --- |
| Dogs | [Yuzu](../../Blender/Animals/Yuzu.blend) | 75 | Watch and wag, Play bow, Tea break |
| Foxes | [Ember](../../Blender/Animals/Ember.blend) | 73 | Light trot, Cheek nuzzle, Firefly leap |
| Rabbits | [Clover](../../Blender/Animals/Clover.blend) | 73 | Hop, Forehead nudge, Binky hop |
| Red pandas | [Jun](../../Blender/Animals/Jun.blend) | 73 | Waddle, Branch hug, Brush blanket |
| Raccoons | [Bandit](../../Blender/Animals/Bandit.blend) | 73 | Soft steps, Paw wash, Scurry |
| Otters | [Brook](../../Blender/Animals/Brook.blend) | 73 | Paddle steps, Paw cuddle, Pebble Toss |
| Ferrets | [Noodle](../../Blender/Animals/Noodle.blend) | 73 | Slinky bound, Forehead rub, War Dance |
| New dogs | [Skye](../../Blender/Animals/Skye.blend) | 82 | Power Howl, Turbo Shake |
| Long and wire coats | [Schnitzel](../../Blender/Animals/Schnitzel.blend) | 83 | Loading, Stretch and spin |

The rigs keep all 48 bone names, the original bind matrices and the paw contacts. Dogs, foxes, red pandas and raccoons have a hinged lower jaw. **Jaw** Y scale opens the mouth. Its **Articulation** property mixes pant, call and lick. Rabbits have nine fitted **Sniff and nibble** shapes and a short tail. The Mac renderer adds fine face shading. For editable props and cloth, open a standalone costume scene.

## Pond companions

Lotus the axolotl, Kiwi the gecko and Shelly the turtle use the otter, ferret and guinea pig movement families. Each has a new body, fitted face, low stance and individually weighted digits. The axolotl has three flexible gill fans on each side of the head and a raised fin. The gecko has broad toe tips and a banded tail. Shelly carries a fitted shell with a sculpted rim and recessed seams between its plates.

Use a Mac with Xcode and Metal plus Python 3 with NumPy. Run from the project root and choose a new output folder. The original Koda and Sunny models supply the rig and tail motion.

```sh
out="$(mktemp -d)/pond"
bash Art/Pipeline/Animals/pond.sh "$out"
python3 -B Art/Checks/Pond070.py "$out/Cats"
```

Set `PYTHON` to your NumPy interpreter if needed. Review all three eight-view sheets under `Proof` and the 144-pixel portraits under `Cats`. Only the three approved model and portrait pairs belong in `Assets/Cats`. The optional catalog and offline pack must be regenerated together. For the private 0.7.0 preview, append `--habitats` to both collection commands. That includes all three new bodies alongside the twelve starters. Regular distribution keeps the original twelve.

For editable Blender scenes, supply the original Koda.blend as the rig donor and include both Koda.cat and Sunny.cat beside the three new bodies in the sculpt input folder. Generate tracks with the current engine and `--families Lotus Kiwi Shelly`. Use the scene exporter, make the packed files portable and reopen them with script execution disabled. A change to the movement code requires a new bake.

## The 0.5.1 big cats

The [three new designs](wildcats.py) use cat movement with the original paw contacts, 48 bind bones and 59 standard slots. Each Blender file contains 86 editable actions.

| Pet | Distinctive features |
| --- | --- |
| [Sola](../../Blender/Animals/Sola.blend) · Tiger | Tapered forehead stripes, winding dark bars and white spots on the backs of the ears |
| [Lumi](../../Blender/Animals/Lumi.blend) · Snow leopard | Broken rosettes seeded on the mesh, longer cheek tufts and a thick ringed tail |
| [Leo](../../Blender/Animals/Leo.blend) · Lion | Layered copper mane, cupped ears and a tufted tail |

The [big cat builder](wildcats.sh) generates the live bodies, picker portraits, [native comparison](../../Checks/WildcatGallery.swift) and eight-view sheets. It then bakes the Blender scenes and reopens the portable copies with automatic script execution disabled. Review the turnarounds in `Proof` before replacing any files. Use a Mac with Xcode, Metal, Blender 5.2.2 LTS, zstd and NumPy as described below.

```sh
scratch="$(mktemp -d)"
bash Art/Pipeline/Animals/wildcats.sh "$scratch/cats"
python3 -B Art/Checks/Wildcats051.py --portraits Assets/Cats
```

### Small companions

[These contour recipes](pocket.py) revise all 18 ferrets, squirrels, hamsters and guinea pigs. They preserve each packed rig, action timeline, paw location and toe-bean insert. The [squirrel brush](../../../Sources/ShadowCore/GroveMotion.hpp) curls over the back and relaxes in a sprint. Ferrets have lower, longer torsos, close-set rounded ears and pale brows with curved masks. The [ferret motion](../../../Sources/ShadowCore/RiverMotion.hpp) raises the haunch while sitting to keep the new coat clear of the ground. Hamsters have rounder cheek pouches, short ears and a tail nub. Guinea pigs have a broad, low jaw, folded ears, a long torso and no visible tail.

Rebuild this group separately. The optional `--previous` argument of [Pocket051.py](../../Checks/Pocket051.py) takes a folder of the original unpacked 0.5.0 assets for direct comparisons of motion and rig data.

```sh
scratch="$(mktemp -d)"
bash Art/Pipeline/Animals/wildcats.sh "$scratch/small" --small-pets
python3 -B Art/Checks/Pocket051.py
```

## The 0.5.0 cast

[Sixteen portraits](../../Preview/Hearth050.png) · [Studio guide](../../Handoff/Hearth050.md) · [Coat recipes](hearth.py) · [Rebuild and check](hearth.sh)

Open [Dahlia](../../Blender/Animals/Dahlia.blend) to study the smoke calico markings, [Dottie](../../Blender/Animals/Dottie.blend) for the lemon beagle’s ears, or [Orson](../../Blender/Animals/Orson.blend) for the eye patches. The 16 files include 1,262 actions in total. The [eight new tricks](../../Handoff/Tricks050.md) run on top of the loaded rig at runtime.

From the repository root, use Python with NumPy, Blender 5.2.2 LTS, a C++17 compiler and zstd. The first command recreates live meshes in a fresh folder. Compare them with the reviewed assets before using changed recipes. The second rebuilds the Blender scenes from the reviewed live files, rewrites texture hints to relative paths, then reopens each portable file to check its rig.

```sh
scratch="$(mktemp -d)"
python3 -B Art/Pipeline/Animals/sculpt.py Assets/Cats "$scratch/live" \
    Dahlia Toast Scout Dottie Flint Cocoa Chili Bramble Puddle Mint Briar Plum Chips Toffee Luna Orson
bash Art/Pipeline/Animals/hearth.sh "$scratch/scenes"
```

## The 0.4.3 cast

The [Grove recipes](grove.py) add 34 bodies. The first 16 are new coats and shapes for the original eight families. The other 18 use six new movement families. [Moss](../../Blender/Animals/Moss.blend) and [Copper](../../Blender/Animals/Copper.blend) include the latest cat and dog gestures. Look for `Free Roam` in the Action Editor. [RoamMotion.hpp](../../../Sources/ShadowCore/RoamMotion.hpp) handles the parts that depend on the real path, including contact with moving ledges and the distance covered by a step.

| Family | New bodies |
| --- | --- |
| Cat | Moss, Pesto |
| Dog | Copper, Brie |
| Fox | Comet, Auburn |
| Rabbit | Velvet, Olive |
| Red panda | Russet, Sorrel |
| Raccoon | Marsh, Dusk |
| Otter | Reed, Ripple |
| Ferret | Taffy, Smudge |
| Squirrel | [Hazel](../../Blender/Animals/Hazel.blend), Pecan, Soot |
| Skunk | [Stripe](../../Blender/Animals/Stripe.blend), Petal, Mallow |
| Hamster | [Nibbles](../../Blender/Animals/Nibbles.blend), Sesame, Boba |
| Guinea pig | [Crumble](../../Blender/Animals/Crumble.blend), Fudge, Wisp |
| Wolf | [Timber](../../Blender/Animals/Timber.blend), Tundra, Nova |
| Bear | [Honey](../../Blender/Animals/Honey.blend), Bjorn, Berry |

Use `python3 -B Art/Pipeline/Animals/portable.py staging/portable staging/review` on the packed scenes produced below. It creates copies with relative image hints. Verify the copies with the same tracks before distributing them. The original packed materials, mesh, weights and Actions stay editable.

## Riverside cast

[riverside.py](riverside.py) sculpts the otters’ broad cheeks, short ears and tapered tails, the ferrets’ flexible backs, masks and low tails, and the six new dogs. [RiverMotion.hpp](../../../Sources/ShadowCore/RiverMotion.hpp) controls their distinct movement and rest poses. The family of a visible template and the chosen movement can differ. Keep the loading choice tied to the visible dachshund body.

| Pet | Design |
| --- | --- |
| Brook, Kelp, Skipper | River, small-clawed and sea otters |
| Noodle, Pearl, Churro | Sable, dark-eyed white and cinnamon ferrets |
| Pretzel, Schnitzel | Long-haired and wire-haired dachshunds |
| Flynn, Onyx, Skye, Kodiak | Whippet, Doberman, Australian shepherd and Newfoundland |

The [Blender guide](../Looks/README.md) covers the camera, props, reaction tracks, loading spin and new film. [Fittings.swift](Fittings.swift) checks all 34 looks across the original and creator bodies.

## Woodland cast

The sculpt and paint generators make every surface locally. [forest.py](forest.py) places the brush rings, masks, ear tips and coat patterns in mesh space. [ForestMotion.hpp](../../../Sources/ShadowCore/ForestMotion.hpp) gives Jun a rocking stride and Bandit a low, searching reach. Pick [Bamboo Buffet](../../Blender/Costumes/Bamboo%20Buffet.blend) to retime a stem or [Wash Day](../../Blender/Costumes/Wash%20Day.blend) for independent bubble controls.

The visual references for Rowan and Radar were the [National Park Service red fox profile](https://www.nps.gov/articles/species-spotlight-red-fox.htm) and the [San Diego Zoo bat-eared fox profile](https://animals.sandiegozoo.org/animals/bat-eared-fox). Freckles draws on the [English Spot breed guide](https://arba.net/english-spot/). The mask and brush studies used [Smithsonian’s red panda profile](https://nationalzoo.si.edu/animals/red-panda) and [Pennsylvania Game Commission’s raccoon profile](https://www.pa.gov/agencies/pgc/wildlife/discover-pa-wildlife/raccoon). Coat names such as golden and charcoal describe the character palettes.

## Rebuild

Run these from the project root. Use a fresh destination for each command. The native tools require a Mac with Xcode and Metal. Use Python 3 with NumPy for the model step. The release used NumPy 2.3.5. Set `PYTHON` to the desired interpreter and `BLENDER` to the executable when needed.

```sh
# Sculpt three pets with matching menu portraits. Omit the names for all 73.
Art/Pipeline/Looks/export.sh models staging/designs Jun Bandit Thistle

# Export a mix of original, creator and new Blender files. Omit names for the full collection.
Art/Pipeline/Looks/export.sh scenes staging/review Shadow shiba Yuzu Ember Button Jun Bandit

# Draw the prop and coat checks for all 728 compatible pairings.
Art/Pipeline/Looks/export.sh fittings staging/fittings

# Make the pictures. With FFmpeg on PATH this also makes the short movies.
Art/Pipeline/Looks/export.sh gallery staging/films
```

1. Change [coats.py](coats.py) for a design's palette, ears, silhouette and markings. [surface.py](surface.py) builds the implicit surfaces. [sculpt.py](sculpt.py) transfers weights and paints the meshes, leaving each model's sole inlays and bind pose intact. The models command puts the resulting `.cat` and `.png` pairs under `Cats` and [eight native views](Review.swift) under `Proof`.
2. Check the mouth and lids at a turn, the silhouette in profile, all four paws on the ground and the ears during a run and a nap. Move only the approved pairs into [Assets/Cats](../../../Assets/Cats). Keep the 17 original files as inputs. The creator key `shiba` uses the Koda rig. `Yuzu` is a separate sculpt.
3. The scenes command uses [Export.cpp](../Looks/Export.cpp) with `--families` to sample the current motion. [scenes.py](scenes.py) rebuilds the new meshes in Blender and checks them against the runtime files. The [earlier models](../Looks/README.md) use their own rig and muzzle steps. Every scene is reopened with scripts disabled. The exporter checks the joints and mouth shapes, renders multiple views and checks prop motion on every frame.
4. Look in `Blender` for the actor, `Costumes` for the standalone shots, and `Proof` and `CostumeProof` for turnarounds. [encore.py](../Looks/encore.py) assigns one cast member to each new costume. A subset only exports shots whose assigned actor is included. Check saved paths before sharing a new Blender file.
5. Run `script/test_core.sh`, `Art/Checks/check.sh` and `Art/Checks/check-mac.sh`. Keep changes to the source recipes as well as the editable scenes. Saving a pose in a Blender copy leaves the installed app untouched.

## Motion and props

[WildMotion](../../../Sources/ShadowCore/WildMotion.hpp) handles the fox's weight shifts and tail, the rabbit's hops, ears, rest and affection. [WildGreetings](../../../Sources/ShadowCore/WildGreetings.hpp) adds the family gestures. Existing movement slot numbers remain stable. A cat kneads, a dog bows, a fox rubs a cheek and a rabbit nudges with its forehead.

[MemeActs](../../../Sources/ShadowCore/MemeActs.hpp) supplies the timing. [MemeKit](../../../Sources/ShadowCore/MemeKit.cpp) fits the meshes and attaches the animated props. Each template checks the model's species. [Fittings.swift](Fittings.swift) draws key poses from the same renderer as the app.

| New shots | Cast | Animated details |
| --- | --- | --- |
| Bongo Beat, Huh? | Domino, Latte | Two drumheads and a pair of punctuation marks |
| This Is Fine, Bonk | Yuzu, Bean | A cup with steam and a squeaker with a button |
| Fox Says, Snow Dive | Ember, Cinder | Microphone and notes, a snowbank and four snowballs |
| Phone Thief, Leaf Mode | Frost, Dune | A moving phone and flash, five falling leaves |
| Pancake Bun, Carrot Tax | Cloud, Button | A pancake with butter, a snack and three crumbs |
| Hat Trick, Moon Bunny | Clover, Maple | Four stars from a hat, a bowl of bouncing mochi |

## Playroom coats

[playroom.py](playroom.py) builds the capybaras, chinchillas and hedgehogs. Run the following from the repository root with a new output directory and the same Python environment as the pond models.

    mkdir -p staging/Cats staging/Proof
    python3 -B Art/Pipeline/Animals/sculpt.py Assets/Cats staging/Cats Oat Clove Nimbus Lilac Burr Posy

Use [Review.swift](Review.swift) as in [pond.sh](pond.sh) with those six names to produce the 144 px picker portraits and eight-view sheets. Place each portrait beside its model and run **python3 -B Art/Checks/Playroom070.py staging/Cats** to check the closed surfaces and quill attachments. Review the turnarounds and contact poses before adding models to the library. The **Playroom** preview uses **--playroom** on both commands in [bundle.py](../Library/bundle.py).
