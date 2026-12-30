# Windows updates

Choose **Settings → Updates** in either window, or right-click the notification icon and choose **Check for updates**. A check compares the Windows ZIP version with the one embedded in the app. A newer Mac tag alone never prompts a Windows install.

**Check daily** defaults to on when there is no saved choice. An explicit off remains off. The first check waits at least 45 seconds and requires an unmetered connection. A game, screen lock, exclusion, or unfinished pet edit postpones it. A successful background check can add an update badge. The user still chooses **Download** and then **Restart and install**. Nothing runs at login or after quitting Shadow.

**Update from file** accepts a matching pair of `Shadow-Windows.json` and `Shadow-VERSION-Windows-x64.zip` in one folder. Choose either file. The app verifies the same release record and package offline. A plain portable ZIP without a release record still works by manual extraction. Copies through 3.8 build 33 need that one manual upgrade.

## Make a release

Build the portable folder with `script/windows.sh`. Set the version and build in [Version.h](../Version.h). The app, updater, test client and executable resources use it. Update the matching values in `Windows/Shadow.manifest` and the heading of `Windows/Readme.txt`. Increase both the Windows version and the build number for a public update. A private replacement build of the same version uses a separate folder and requires manual extraction. The release tag may be different from the Windows version when the Mac and Windows builds ship together.

**Release order.** Keep the final 3.8.x update available to older clients. The preview series starts at 0.4.0 and the four-field stable series starts at 1.0.0.0. Build 60 understands a positive fourth component on previews as well. Each series uses numeric comparison, so 0.4.3 precedes 0.4.3.1 and 0.4.3.10 follows 0.4.3.2. Define `SHADOW_FOURTH` in Version.h to include this component. ProductVersion text carries the full label. The fourth field of the fixed file version remains the independent Windows build counter. Every signed update must increase both the release order and the build.

**Moving from 59 to 60.** Windows 0.4.3 build 59 and earlier skip the 0.4.3.1 tag and filename. Those readers also reject a signed file for that label or a higher build bearing the same version. Distribute the portable ZIP for separate extraction. Keep the previous folder, quit Shadow from the tray and start the new copy. The current profile carries over. Keep the 0.4.3 release available for its pinned pet archive.

Windows 0.4.4 uses the unchanged 0.4.3 catalog. The ZIP version and the pet archive version are independent in `Version.h`. Keep that older archive available. Both 59 and 60 recognize 0.4.4. The separate room preview uses a different entry point, keeps its own profile and has no scheduled check or install action.

**Desktop 0.7.0 build 142.** Keep Setup and the ZIP on the same 16-file payload. Publish the 0.7.0 pack and Creator Kit as separate assets. The 118 models include 12 starter pets and 106 optional downloads. Keep 0.6.1’s separate pack available to earlier releases.

**Desktop 0.6.1 build 130.** The updater uses the signed record and the same 16-file package for portable and installed copies. Setup is a separate per-user installer. Keep the versioned pet pack and Creator Kit alongside both downloads. The 109 models match 0.5.2 and the new catalog points at v0.6.1.

**Desktop 0.5.2 build 92.** The desktop package still contains 16 files. Attach `Shadow-Pets-0.5.2.shadowpack` and `Shadow-Creator-Kit-0.5.2.zip` separately to v0.5.2. The 109 pet models are unchanged. Keep the old versioned download for existing clients. The Workshop and Faces editors use the regular desktop profile. Export any designs created in the isolated previews and import them with Ctrl+O.

**Desktop 0.5.1 build 84.** The 0.5.0 desktop reader supports the v0.5.1 release. Keep the 16-file layout. Publish `Shadow-Pets-0.5.1.shadowpack` separately on the same tag. Keep earlier archives available. Users can continue using verified older pet models until they choose Update in the library.

**Desktop 0.5.0 build 76.** Windows 0.4.4 build 63 can read this three-part version and update the regular desktop folder. Use the existing 16-file layout. Publish `Shadow-Pets-0.5.0.shadowpack` as a separate asset on the same tag. Keep the older pack available to earlier clients. The regular app keeps the existing profile and reuses installed pets whose payloads still match.

The separate Custom Studio Preview 74 R2 is an isolated application with a private profile and no automatic updater. Keep that ZIP out of the desktop feed. Export any designs you want to transfer from the preview and import them in the desktop app.

To create just the ZIP for a private handoff, choose a fresh output directory.

```sh
python3 -B Windows/Updates/feed.py "dist/Shadow for Windows" /tmp/portable-070-build142 0.7.0 142 --package-only
```

For a distribution release, use the release Mac and the [Sparkle tools](../../Art/Pipeline/Updates/README.md) for this project. Verify the tested folder first. This example assumes that the release owner has authorized signing the update record, and that the short, plain-text notes are ready.

```sh
python3 -B Windows/Updates/feed.py "dist/Shadow for Windows" /tmp/verified-070-build142 0.7.0 142 \
  --tag v0.7.0 --notes /path/to/notes.txt --tools /path/to/sparkle/bin
```

The signing tool uses the existing project account in Keychain. The public key must match [Shadow.pub](../../Art/Pipeline/Updates/Shadow.pub) and the Windows verifier. The tool signs a Windows-specific message, verifies its signature and writes the release record. It never reads a private key into Python or uploads anything.

For an authorized publication, attach the generated ZIP and `Shadow-Windows.json` unchanged to that tag in the [Shadow releases](https://github.com/DaSilverFire/Shadow/releases). Keep only one Windows ZIP per release. Do not rename or re-compress it. The same pair works locally. The Mac feed is independent.

## Optional pet archive

The Windows and Mac builds use the same `Shadow-Pets-0.7.0.shadowpack`. Keep it separate from the 16-file desktop updater ZIP. The build writes it in the Windows build directory. The app pins the catalog inside the executable. For a specific pet it accepts only its assigned range, size and SHA-256. `Transfers.exe` tests the Windows HTTP path entirely in memory.

## What gets checked

1. The fixed [GitHub catalog](https://docs.github.com/en/rest/releases/releases#list-releases) supplies the 20 most recent entries. Shadow checks numeric tags and the uploaded Windows asset names, skipping drafts and prereleases. The HTTP client disables cookies and automatic authentication. It permits HTTPS release asset redirects only to the specified GitHub asset hosts.
2. The verifier checks the Ed25519 signature with [Monocypher 4.0.3](https://monocypher.org/manual/ed25519) and the pinned project key. It checks the product, target platform, tag, marketing version, build, lengths and file names before using the package.
3. The publisher uses a standard uncompressed ZIP. Each entry has an authenticated byte range, size and SHA-256 digest. The app streams the signed ranges into its own list of 16 known files, checks the whole archive hash and each file, and reads the Windows x64 executable’s version resources. No archive entry supplies an arbitrary destination. Keep `paths()` and `FILES` in sync. A different package layout requires a compatibility plan for existing clients.
4. After the user chooses to restart, Shadow copies the old release to a unique backup folder. That exact verified program waits for the parent to finish normally and for its pointer guard to release the executable. It rechecks the update and commits the executable last. A failed swap or an immediate startup error restores the prior files. A slow, still-running app keeps its backup without being terminated. Personal models, preferences and unrelated files stay outside this transaction.

## Rehearse the updater

Build the tools, including the two minimal Windows clients, then generate the disposable release with Python and OpenSSL 3. Use a fresh fixture path.

```sh
make -C Windows OUT=/tmp/shadow-windows tools
python3 -B Tests/Windows/update_fixture.py /tmp/shadow-windows/Future.exe /tmp/shadow-fixture
```

Run `Updates.exe <fixture-folder> <new-result-folder>` in an isolated test folder. The suite uses generated fixture data and a temporary test key. It never invokes the pet app or uses the public release account. It exercises a mixed Mac and Windows catalog, altered files, cancellation, a successful restart, rollback after a startup failure, and a locked file. Use `Creator.exe --updates` to exercise both UI layouts offscreen and `Features.exe --settings` for the isolated preference checks. Only the explicit `Updates.exe --public` test requests the live catalog.
