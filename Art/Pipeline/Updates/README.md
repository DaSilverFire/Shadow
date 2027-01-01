# Mac updates

In the window, choose **Settings → Updates**. The compact menu panel also has **Updates** at the bottom of **Settings**. The application menu and the status item's secondary menu also offer **Check for Updates…**.

In 0.7.1, **Check for updates daily** is on by default while Shadow is running. Shadow remembers an explicit off choice across upgrades. Downloads and installation still require a manual action. Scheduled checks wait during games, exclusions, display sleep and pet editing. An update found in the background adds an indication to the Updates control. The user reviews the download and chooses whether to install and restart. Shadow never silently installs an update.

The update check requests the public releases list for [DaSilverFire/Shadow](https://github.com/DaSilverFire/Shadow/releases) over HTTPS. This is the new exception to older offline-only descriptions. No personal access token, cookies, click history, profile or telemetry is sent. Release assets use their own platform filenames. Windows releases can be newer or older. The updater only follows a Mac feed within the original GitHub repository. The catalog supplies a hint. Sparkle verifies the appcast, bundle identifier and update archive before installing.

## Distribution build

Use a Mac with Xcode and a valid Developer ID Application identity. From the repository root, choose empty paths outside the repository.

```sh
export SHADOW_SIGN="$(security find-identity -v -p codesigning | sed -n 's/.*"\(Developer ID Application: [^"]*\)".*/\1/p' | head -1)"
test -n "$SHADOW_SIGN" || exit 1
python3 -B Art/Pipeline/Library/bundle.py make Assets/Cats /path/to/collection 0.7.1
export SHADOW_COLLECTION=/path/to/collection
Art/Pipeline/Updates/build.sh 0.7.1 151 /path/to/fresh-build
Art/Pipeline/Updates/notarize.sh /path/to/fresh-build /path/to/fresh-release
```

Use the intended public version and a new, increasing CFBundleVersion for each release. The example builds the universal 0.7.1 installer. The starter collection contains twelve full bodies, all movement families, the catalog and the optional pet previews. The distribution target optimizes Swift for size. The builder measures uncompressed application files and rejects a starter app over 100 MB.

The same collection supplies both desktop builds. For 0.7.1, use the shared 118-pet catalog. The twelve starters are included, and the other 106 models are available on demand. `bundle.py check` validates the catalog, the embedded movement tracks and each indexed byte range. `notarize.sh` submits the signed Mac code and checks the installer. Keep the optional `Shadow-Pets-0.7.1.shadowpack` as a separate download next to the feeds. The app uses the versioned filename in the trusted local catalog. Verify byte ranges and hashes against the published asset.

[build.sh](build.sh) makes a temporary Swift package to keep development builds independent. It downloads the [Sparkle 2.11.1 distribution](https://github.com/sparkle-project/Sparkle/releases/tag/2.11.1), checks the archive digest and assembles the two architectures. Set `SHADOW_SPARKLE_ARCHIVE` to a cached copy for an offline dependency build. [embed.sh](embed.sh) signs the nested services and copies the bundled license. A build without SHADOW_SIGN is for local testing. Regular builds of the base Swift package include manual release discovery. Use this distribution recipe for in-app installation.

## Publish a Mac update

1. Check the final notarized app, mount and verify the DMG, and confirm the version and build inside the image. Keep the original image bytes. Copy the image to `Shadow-0.7.1-macOS-universal.dmg` in a fresh release folder.
2. The per-project public verification key is [Shadow.pub](Shadow.pub). The signing key stays in the owner's login Keychain under the dedicated Sparkle account `local.shadowcat.companion.Sparkle`. The owner may need to approve Keychain access on the signing Mac. Losing this key can require a new manual install. Never put a private key in the workspace, the app, a release or git.
3. Create the signed release feed using the exact image and short plain-text notes. The command verifies both signatures and performs no upload.

```sh
mkdir /path/to/fresh-tools
Art/Pipeline/Updates/fetch.sh /path/to/fresh-tools
python3 -B Art/Pipeline/Updates/feed.py /path/to/fresh-tools/bin \
  /path/to/release/Shadow-0.7.1-macOS-universal.dmg 151 /path/to/notes.txt
```

4. For an authorized release, attach the DMG and the generated `Shadow-macOS.xml` together to the public `v0.7.1` GitHub release. The tag must match the Mac marketing version in the image name. A different Windows version can accompany it. Preserve the feed bytes after signing. Verify both public downloads. Keep the private development history separate.

A version without a signed feed can be seen in the compatibility check, but cannot be installed automatically. Versions from before the updater need one manual install.

## Test

`Art/Checks/check-mac.sh` exercises parsing, edition selection, the daily default, saved choices, cancellation and network failures offline. To exercise real installation, run `python3 -B Art/Checks/Updates/rehearsal.py` with Xcode selected. The rehearsal creates disposable local test apps, a separate signing key under a private temporary directory and a loopback-only server. It checks the current version, modified feed, wrong identifier, modified archive, installation and relaunch. It never updates the user's copy.

See Sparkle's [update security settings](https://sparkle-project.org/documentation/customization/), [publishing guide](https://sparkle-project.org/documentation/publishing/) and [signing instructions](https://sparkle-project.org/documentation/sandboxing/).
