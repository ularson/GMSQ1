# GMSQ1: installers and becoming a trusted developer

## 1. Build the installers

Build first (this deletes the old `build` folder), then make the installer for your system.

**macOS** (creates a universal installer for Apple Silicon and Intel Macs):

```bash
bash build.sh
bash installer/macos/make-installer.sh
```

Result: `dist/GMSQ1-<version>-macOS.pkg`. It installs, each one optional in the installer:

| Part | Installed to |
|---|---|
| VST3 plug-in | `/Library/Audio/Plug-Ins/VST3/GMSQ1.vst3` |
| Audio Unit | `/Library/Audio/Plug-Ins/Components/GMSQ1.component` |
| Standalone app | `/Applications/GMSQ1.app` |

**Windows** (needs [Inno Setup 6.3 or newer](https://jrsoftware.org/isdl.php)):

```bat
build.bat
installer\windows\make-installer.bat
```

Result: `dist\GMSQ1-<version>-Windows-Setup.exe`. It installs the VST3 to `C:\Program Files\Common Files\VST3` and the
standalone app to `C:\Program Files\GreyMatters\GMSQ1` (with a Start menu entry and an uninstaller).

The version number comes from `project(GMSQ1 VERSION ...)` in `CMakeLists.txt` (macOS) and the top of
`installer/windows/GMSQ1.iss` (Windows). Change both for a new release.

**Updating:** installing a new version replaces the old one completely (the installer deletes the previous
copy first, so you never have to remove anything by hand). Two tips:

* Raise the number in `project(GMSQ1 VERSION ...)` in `CMakeLists.txt` for every release you hand out, so hosts and
  the Audio Unit cache see a new version.
* Hosts prefer a copy in your own `~/Library/Audio/Plug-Ins` folder over the system-wide one, so a copy put there by
  hand keeps loading even after you install a newer version. The installer therefore deletes those copies of GMSQ1
  (VST3, Audio Unit, app) before installing.

If your DAW still shows the old version after installing:

1. Check what is installed and which version the installer recorded:

   ```bash
   ls -d /Library/Audio/Plug-Ins/Components/GMSQ1.component ~/Library/Audio/Plug-Ins/Components/GMSQ1.component
   /usr/libexec/PlistBuddy -c "Print :CFBundleVersion" /Library/Audio/Plug-Ins/Components/GMSQ1.component/Contents/Info.plist
   pkgutil --pkg-info com.greymatters.gmsq1.au
   ```

   There should be one copy only, and both versions should be the new one. If the installer reports the old version,
   `dist/` still holds an old `.pkg`: run `bash build.sh` and then the installer script again.
2. Logic Pro: Logic Pro > Settings > Plug-in Manager, select GMSQ1 and click **Reset & Rescan Selection**.

To check a change in the look (fonts, colours, layout) you don't need the installer: after `bash build.sh`, open
`build/GMSQ1_artefacts/Release/Standalone/GMSQ1.app` directly.

A Mac installer has to be built on a Mac and a Windows one on Windows. Linux users can use the build output as it is.

## 2. Do you need to be a "trusted developer"?

* **Only for yourself:** no. A plug-in you built on your own Mac isn't blocked.
* **For other people:** yes, if you want it to install without warnings.
  * **macOS:** an installer you send around (download, e-mail, chat) is quarantined. If it isn't signed with a
    Developer ID certificate and notarized by Apple, Gatekeeper blocks it. Users can still get through with
    System Settings > Privacy & Security > "Open Anyway", but many won't.
  * **Windows:** it isn't required. Without a code-signing certificate SmartScreen shows "unknown publisher"
    (users click "More info" > "Run anyway").

## 3. macOS: signing and notarizing, step by step

### a) Join the Apple Developer Program

1. Go to <https://developer.apple.com/programs/enroll/> and sign in with your Apple ID (two-factor authentication must be on).
2. Enroll as an individual or as an organization. The fee is 99 USD per year (the price in your currency is shown
   during enrollment). Notarization and Developer ID certificates are included, with no extra fee.
3. Wait for Apple to confirm the membership.

### b) Create the two certificates

You need **Developer ID Application** (signs the plug-ins and the app) and **Developer ID Installer** (signs the `.pkg`).
The account holder creates them.

* In Xcode: Settings > Accounts > select your team > **Manage Certificates** > **+** > *Developer ID Application*,
  then again for *Developer ID Installer*.
* Or at <https://developer.apple.com/account/resources/certificates/list> > **+** > *Developer ID Application* /
  *Developer ID Installer* (you upload a certificate signing request made with Keychain Access). **If you are asked for the
  intermediary certificate, choose "G2 Sub-CA".** Apple is replacing the older authority: installers signed with
  certificates from it stop installing from 1 February 2027.

The certificates and their private keys land in your login keychain. Back them up (Keychain Access > right-click the
certificate > Export as .p12), because the private key exists only on your Mac.

Check that they are there:

```bash
security find-identity -v
```

You should see lines like `"Developer ID Application: Your Name (ABCDE12345)"` and `"Developer ID Installer: Your Name (ABCDE12345)"`.
The 10 characters in brackets are your **Team ID**.

### c) Let the notary tool log in

1. Create an app-specific password at <https://account.apple.com> (Sign-In and Security > App-Specific Passwords).
2. Store it once in your keychain:

```bash
xcrun notarytool store-credentials "gmsq1-notary" \
    --apple-id "you@example.com" \
    --team-id "ABCDE12345" \
    --password "xxxx-xxxx-xxxx-xxxx"
```

### d) Build the signed and notarized installer

```bash
bash build.sh

APP_SIGN_ID="Developer ID Application: Your Name (ABCDE12345)" \
INSTALLER_SIGN_ID="Developer ID Installer: Your Name (ABCDE12345)" \
NOTARY_PROFILE="gmsq1-notary" \
bash installer/macos/make-installer.sh
```

The script signs each plug-in and the app with the hardened runtime and a secure timestamp (both are required for
notarization), builds and signs the `.pkg`, sends it to Apple, waits for the result and staples the ticket to it, so
it also opens offline.

### e) Test it like a customer

* Upload the `.pkg` somewhere, download it with a browser on another Mac (or another user account) and open it.
  There should be no security warning.
* `pkgutil --check-signature dist/GMSQ1-*.pkg` should say the package is signed with a Developer ID Installer certificate.
* `spctl --assess --type install -vv dist/GMSQ1-*.pkg` should say "accepted ... Notarized Developer ID".
* Check the Audio Unit: `auval -v aumu Gsq1 Grmt`. Then open your DAW (some hosts need a plug-in rescan).

If notarization is rejected, show the details with `xcrun notarytool log <submission-id> --keychain-profile gmsq1-notary`.

### Without a membership

You can still hand out the unsigned `.pkg`. Tell users to open it once, then go to System Settings > Privacy &
Security and click **Open Anyway**. Or, in Terminal, `xattr -dr com.apple.quarantine GMSQ1-1.0.0-macOS.pkg`.

## 4. Windows: signing (optional)

To remove the SmartScreen warning, buy a code-signing certificate (from a certificate authority; an EV certificate
builds trust fastest) and sign the installer with `signtool` after building it:

```bat
signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 /a dist\GMSQ1-1.0.0-Windows-Setup.exe
```

You can also sign the plug-in itself (`build\GMSQ1_artefacts\Release\VST3\GMSQ1.vst3\Contents\x86_64-win\GMSQ1.vst3`)
before running `make-installer.bat`.

The plug-in is built with the C++ runtime linked in, so users don't need to install anything extra. If a very old
Windows complains about a missing `VCRUNTIME`, install the "Microsoft Visual C++ Redistributable (x64)".
