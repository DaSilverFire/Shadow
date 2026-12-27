# Dogs, foxes and rabbits

[Open the 13 editable models](../../Blender/Animals) · [Meet the pets](../../Preview/NewPets.mp4) · [Watch the new wardrobe reactions](../../Preview/Memes37.mp4)

Each file opens as an independent scene in Blender 5.2.2 LTS. Use the Action Editor on **Shadow • puppet**. Search for **Bright Eyes** to select a performance. The first 59 takes correspond to the desktop movement slots. The remaining actions include greetings and the costume poses. The Text Editor contains a list of takes with their frame ranges. Keep automatic script execution off.

| Family | Starter scene | Actions per file | Try first |
| --- | --- | ---: | --- |
| Dogs | [Yuzu](../../Blender/Animals/Yuzu.blend) | 75 | Watch and wag, Play bow, Tea break |
| Foxes | [Ember](../../Blender/Animals/Ember.blend) | 73 | Light trot, Cheek nuzzle, Firefly leap |
| Rabbits | [Clover](../../Blender/Animals/Clover.blend) | 73 | Hop, Forehead nudge, Binky hop |

The rigs keep all 48 bone names, the original bind matrices and the paw contacts. On dogs and foxes, **Jaw** Y scale opens the mouth. Its **Articulation** property mixes pant, call and lick. Rabbits have nine fitted **Sniff and nibble** shapes and a short tail. The Mac renderer adds fine face shading. For editable props and cloth, open a standalone costume scene.

## Rebuild

Run these from the project root. Use a fresh destination for each command. The native tools require a Mac with Xcode and Metal. Use Python 3 with NumPy for the model step. The release used NumPy 2.3.5. Set `PYTHON` to the desired interpreter and `BLENDER` to the executable when needed.

```sh
# Sculpt three pets with matching menu portraits. Omit the names for all 13.
Art/Pipeline/Looks/export.sh models staging/designs Yuzu Ember Button

# Export a mix of original, creator and new Blender files. Omit names for all 46.
Art/Pipeline/Looks/export.sh scenes staging/review Shadow shiba Yuzu Ember Button

# Draw the prop and coat checks for all 260 compatible pairings.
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
