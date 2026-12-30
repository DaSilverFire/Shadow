# Shadow licensing and third-party notices

## Original code

DaSilverFire licenses Shadow’s original source code under the [MIT License](LICENSE.md). This covers the app and engine code, tests, build scripts and development tools, including the original code in the art pipelines. Keep the copyright and license notice with copies or substantial portions of that code.

## Characters and creative assets

All rights to Shadow’s original creative assets are reserved. The MIT grant excludes the characters, names and logos, illustrations, icons, models, meshes, rigs, textures, authored poses and animation data, pet designs, music, sound effects, recordings, screenshots and videos. This also applies to creative assets embedded in a source file or included in a downloadable app, pack, example or archive. The code that renders a model or plays an animation is covered by MIT. The model and the authored animation are separate assets.

For example, you may reuse the original motion engine with your own character under MIT. Obtain separate permission before redistributing Shadow’s creative assets unless another applicable grant or the law permits your use. No trademark rights are granted. This notice does not change ownership of work you create or import.

This is the current source licensing notice. Earlier releases and archives keep their accompanying notices. See [Credits](CREDITS.md) for the origin of the art, sounds and development tools.

## Third-party components

Third-party code, data, libraries, fonts and platform resources retain their respective terms. This includes bundled copies, generated data and components used by the build toolchain.

### Windows build

The Windows package includes the notices and license texts supplied with the MinGW-w64 and GCC runtime components used by the build.

- [MinGW-w64 notices](Windows/Licenses/MinGW-w64.txt)
- [Winpthreads notice](Windows/Licenses/winpthreads.txt)
- [GCC Runtime Library Exception](Windows/Licenses/GCC-runtime.txt)
- [GNU General Public License, version 3](Windows/Licenses/GPL-3.0.txt)
- [Contributors](Windows/Licenses/AUTHORS)
- [Nunito, SIL Open Font License](Windows/Licenses/Nunito.txt)
- [JSON for Modern C++, MIT license](Windows/Licenses/JSON.txt)
- [Monocypher, BSD two-clause or CC0](Windows/Licenses/Monocypher.txt)
- [Unicode character data for pet names, Unicode License v3](Windows/Readme.txt#L402-L444), including the generated data in [LetterData.inc](Windows/App/LetterData.inc)

### macOS build

The Mac distribution uses system frameworks, controls and system symbols. Its in-app updater uses [Sparkle 2.11.1](https://github.com/sparkle-project/Sparkle/releases/tag/2.11.1). See the [bundled notices](Art/Pipeline/Updates/Sparkle-LICENSE.txt). Signing credentials and notarization records are not part of this repository.
