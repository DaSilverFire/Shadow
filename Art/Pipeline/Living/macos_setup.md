# Shadow for this Mac account

`macos_setup.sh` creates a native Apple Installer product archive for **one signed Shadow app**. The destination is the current user’s `~/Applications` folder. The finished package contains two short Installer pages and a single app component. Keep the optional `.shadowpack`, sample designs and other downloads beside it.

## Build a private preview

Use a Mac with current Xcode command line tools, including Apple’s Python 3, `pkgbuild`, `productbuild`, `pkgutil`, `codesign`, `lipo` and `ditto`. No additional Python packages are needed. Use an already signed private build in a local folder. An ad hoc app signature works for local checks. The package itself is unsigned, so macOS can restrict opening it on another computer.

Set `T` to the absolute path of your local work directory. Run the following from the source root for build 117. The output filename must be new.

```bash
set -e
script=Art/Pipeline/Living/macos_setup.sh
app="$T/Build117/Shadow 0.6 Preview.app"
pkg="$T/Setup117/Shadow-0.6.0-Mac-Setup-117.pkg"
mkdir -p "$T/Setup117"
export TMPDIR="$T/Setup117"
bash "$script" "$app" "$pkg" > "$T/Setup117/Build117.json"
bash "$script" --verify-only "$app" "$pkg" > "$T/Setup117/Readback117.json"
cmp "$T/Setup117/Build117.json" "$T/Setup117/Readback117.json"
/usr/sbin/installer -dominfo -pkg "$pkg"
```

The final query should print only `CurrentUserHomeDirectory`. It has no installation target. The two JSON reports must match. Compare their app name, bundle identifier, version, build, CPU architectures and component file count with the expected build before sharing it.

Use an unsynced temporary location for both operations. A synced Documents folder added Finder metadata to a copied app during testing, which caused strict signature validation to fail. A clean temporary copy from the original local build passed. Allow roughly seven times the app size in free scratch space for the component, expanded checks and installer.

## What the package does

- The distribution enables only the current user’s home domain. Within that domain, the component path `/Applications` means `~/Applications`. The component and distribution request no administrator authentication. Installer retains the existing parent folder’s permissions.
- The bundle identifier provides separate product and component identifiers. The build number determines the package version. Keep shipping build numbers increasing. Keep the app filename and bundle identifier stable when a new build should replace a previous copy.
- Installer checks the exact bundle identifier and rejects replacing a newer app with an older one. The fixed path disables relocation. A successful upgrade replaces the whole bundle, which avoids retaining obsolete files. A differently named or moved copy remains in place.
- The builder sets the authentication policy on the unsigned component before wrapping it. App signatures stay intact. No preinstall or postinstall scripts, app launches, account changes, login registrations or Spotlight commands run.
- The final page suggests Command-Space and the exact app name. Finder’s **Go to Folder** with `~/Applications` works while Spotlight indexes it. Builds from 109 onward also explain **Settings → Apps → Open at login**. The user chooses this inside Shadow.

## What verification covers

Each pass expands the complete nested archive with `pkgutil --expand-full`. It checks the static Installer pages, one-component policy, permitted domain, architecture, minimum system, bundle version, upgrade and strict identifier rules, and fixed destination. It compares every regular file by SHA-256, checks permissions and in-bundle symlink targets, and validates the original and expanded apps with strict, deep, all-architecture code-signature verification. The JSON includes the app’s signing identifier, team and host-architecture CDHash plus the package size and SHA-256. Use this check with your own build artifacts.

The private trial used macOS 27.4 and the signed arm64 **Shadow Sound Library Preview 0.6.0 (107)** targeting macOS 14. The original and expanded apps matched across 169 regular files and 178 total entries. The build and independent readback agreed on 78,229,152 bytes and SHA-256 `0b5088d3a90f15bc64adbfdbba09b469680bcc6479ba9fc09f69c1d6689c9a6d`. The builder also refused to overwrite an existing file and rejected an earlier package with a different folder-permissions policy. This checksum identifies the trial only. A rebuild can change archive metadata and the package digest.

The trial queried the allowed domain and inspected both Installer documents. A no-target `installer -showChoicesXML` query on the first prototype returned a disabled default volume. No target was supplied to work around it. No installation was run. The actual Installer screens, application upgrades, downgrade handling, login behavior, Spotlight indexing and Gatekeeper acceptance on another Mac still require separate testing.

## Optional signing for a future public release

Start with the release `Shadow.app` signed with Developer ID Application, hardened runtime and the intended entitlements, including any nested frameworks and helpers. Verify it and produce a fresh unsigned package with the script above. Set `app` and `pkg` to those release paths. Set `signed` to a new, unused output filename. Use a Developer ID Installer identity for the outer package.

These are separate distribution steps. They use the signing keychain and Apple services. Neither signing nor submission was run in the private trial.

```bash
set -e
test ! -e "$signed" && test ! -L "$signed" || exit 1
productsign --sign "$INSTALLER_IDENTITY" --timestamp "$pkg" "$signed"
pkgutil --check-signature "$signed"
bash "$script" --verify-only "$app" "$signed"
```

After approval for submission, send the signed release package to Apple. Check for **Accepted** before proceeding.

```bash
xcrun notarytool submit "$signed" --keychain-profile "$NOTARY_PROFILE" --wait
```

After acceptance, staple the ticket, verify the signed package and capture the final checksum. Use that final file for distribution.

```bash
xcrun stapler staple "$signed"
xcrun stapler validate "$signed"
pkgutil --check-signature "$signed"
spctl --assess --type install --verbose=4 "$signed"
bash "$script" --verify-only "$app" "$signed"
shasum -a 256 "$signed"
```
