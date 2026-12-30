# Shadow on GitHub

The [current cover](Hearth/README.md) brings Shadow and Biscuit into a moonlit room. The desktop and phone layouts each have a four-second animation and a still frame for reduced motion.

The two shorter previews come from the [Living Desktop](https://github.com/DaSilverFire/Shadow/releases/download/v0.6.0/Shadow-Living-Desktop.mp4) and [wallpaper](https://github.com/DaSilverFire/Shadow/releases/download/v0.6.0/Shadow-Wallpaper.mp4) films. Save both films to a folder and keep their names. With FFmpeg, Node.js and the sharp package available, render the one-play WebPs and their static counterparts from the repository root.

```sh
node Art/Pipeline/Showcase/highlights.cjs /path/to/downloads /path/to/output
```

## Original skyline and download artwork

[![Shadow reaching for the pointer](../../Preview/Showcase/MoonStill.webp)](../../Preview/Showcase/Moon.webp)

The two original header layouts use Shadow’s original model. His idle, paw and listening movements come from the app’s Metal renderer. The skyline echoes the painting in Play. Both animations run once for 3½ seconds at 24 frames per second. The page supplies stills for reduced motion and a separate composition for smaller screens.

[Jun, Ember, Shadow, Biscuit, Clover and Bandit](../../Preview/Showcase/Meadow.webp) stand in a single row on wide screens. The [phone layout](../../Preview/Showcase/Grove.webp) gives them two rows. The illustrations use the shared [tour renderer](../Tour/README.md).

### Render the eight page assets

On a Mac with Metal, Xcode, Node.js and npm, run these commands from the repository root. The setup installs the encoder in a temporary folder. Nothing changes in the running app.

```bash
page_work="$(mktemp -d)"
npm install --prefix "$page_work/encoder" --ignore-scripts --no-audit --no-fund --save-exact sharp@0.34.5
NODE_PATH="$page_work/encoder/node_modules" bash Art/Pipeline/Showcase/make.sh "$page_work/render"
```

Inspect the 84 poses in each layout, including the paw contact and the final ear turn. Check that every animal’s paws meet the ground in both group shots. The encoder verifies the frame counts, duration and single playback. The finished files are in `$page_work/render/Showcase`. Compare them with [the published assets](../../Preview/Showcase) before replacing any file.

For a page update, keep the plain download links in the installation notes as well as the image links. Verify the two downloads, update numbers, film and Creator kit against the same release. Use the release page for stable links to the current installers.
