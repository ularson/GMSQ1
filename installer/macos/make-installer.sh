#!/usr/bin/env bash
#
# Builds the macOS installer:   dist/GMSQ1-<version>-macOS.pkg
# (VST3 -> /Library/Audio/Plug-Ins/VST3, Audio Unit -> /Library/Audio/Plug-Ins/Components,
#  standalone app -> /Applications; the user can untick any of them in the installer)
#
# Run ./build.sh first. Run this script on a Mac.
#
# Signing and notarizing are optional but needed if other people should be able to install
# without macOS warnings (see INSTALLER.md). Set these environment variables:
#   APP_SIGN_ID        "Developer ID Application: Your Name (TEAMID)"
#   INSTALLER_SIGN_ID  "Developer ID Installer: Your Name (TEAMID)"
#   NOTARY_PROFILE     name of a notarytool keychain profile (xcrun notarytool store-credentials ...)
#
# Example:
#   APP_SIGN_ID="Developer ID Application: Jane Doe (ABCDE12345)" \
#   INSTALLER_SIGN_ID="Developer ID Installer: Jane Doe (ABCDE12345)" \
#   NOTARY_PROFILE="gmsq1-notary" \
#   ./installer/macos/make-installer.sh
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"

NAME="GMSQ1"
ID="com.greymatters.gmsq1"
VERSION="$(sed -n 's/^project(GMSQ1 VERSION \([0-9.]*\)).*/\1/p' CMakeLists.txt)"
ARTEFACTS="$ROOT/build/${NAME}_artefacts/Release"
DIST="$ROOT/dist"
WORK="$DIST/work"
PKG="$DIST/${NAME}-${VERSION}-macOS.pkg"

APP_SIGN_ID="${APP_SIGN_ID:-}"
INSTALLER_SIGN_ID="${INSTALLER_SIGN_ID:-}"
NOTARY_PROFILE="${NOTARY_PROFILE:-}"

if [[ "$(uname)" != "Darwin" ]]; then
    echo "This script has to run on macOS." >&2
    exit 1
fi

for item in "VST3/$NAME.vst3" "AU/$NAME.component" "Standalone/$NAME.app"; do
    if [[ ! -d "$ARTEFACTS/$item" ]]; then
        echo "Missing $ARTEFACTS/$item - run ./build.sh first." >&2
        exit 1
    fi
done

rm -rf "$DIST"
mkdir -p "$WORK"

# ---- 1. copy each bundle into its own staging root (and sign it) ----------------------------
stage() {   # key, bundle to copy, folder inside the root it is installed to
    local key="$1" src="$2" dest="$3"
    local target="$WORK/root-$key/$dest/$(basename "$src")"
    mkdir -p "$WORK/root-$key/$dest"
    ditto "$src" "$target"

    if [[ -n "$APP_SIGN_ID" ]]; then
        # hardened runtime + secure timestamp: both are required for notarization
        codesign --force --timestamp --options runtime --sign "$APP_SIGN_ID" "$target"
        codesign --verify --strict --verbose=2 "$target"
    fi
}

stage vst3 "$ARTEFACTS/VST3/$NAME.vst3"          "Library/Audio/Plug-Ins/VST3"
stage au   "$ARTEFACTS/AU/$NAME.component"       "Library/Audio/Plug-Ins/Components"
stage app  "$ARTEFACTS/Standalone/$NAME.app"     "Applications"

# ---- 2. one component package per bundle ---------------------------------------------------------
build_component() {   # key, where the bundle gets installed (relative to /)
    local key="$1"
    local rel="$2"
    local plist="$WORK/$key.plist"
    local scripts="$WORK/scripts-$key"
    local plist_args=()

    pkgbuild --analyze --root "$WORK/root-$key" "$plist" > /dev/null

    # Never let the installer "relocate" the bundle to some other copy it finds on the user's disk, and
    # never skip it because "the same version is already installed". Depending on the macOS version the
    # analysis plist may or may not already contain these keys, so set them where they exist and add
    # them where they don't.
    local i=0
    while /usr/libexec/PlistBuddy -c "Print :$i" "$plist" > /dev/null 2>&1; do
        /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$plist" > /dev/null 2>&1 \
            || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$plist"
        /usr/libexec/PlistBuddy -c "Set :$i:BundleIsVersionChecked false" "$plist" > /dev/null 2>&1 \
            || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsVersionChecked bool false" "$plist"
        i=$((i + 1))
    done
    if [[ $i -gt 0 ]]; then
        plist_args=(--component-plist "$plist")
    fi

    # Scripts that run on the user's Mac when the installer is used.
    # preinstall: delete the previous version first, so an update always replaces it completely (the
    # installer would otherwise leave an existing bundle alone). A copy in the user's own folders,
    # e.g. one copied there by hand, is removed as well: hosts prefer it over the system-wide copy,
    # so it would keep loading the old version.
    mkdir -p "$scripts"
    cat > "$scripts/preinstall" <<SH
#!/bin/sh
rm -rf "\${3%/}/$rel"

CONSOLE_USER=\$(stat -f%Su /dev/console 2>/dev/null)
if [ -n "\$CONSOLE_USER" ] && [ "\$CONSOLE_USER" != "root" ]; then
    USER_HOME=\$(dscl . -read "/Users/\$CONSOLE_USER" NFSHomeDirectory 2>/dev/null | awk '{print \$2}')
    if [ -n "\$USER_HOME" ] && [ -d "\$USER_HOME" ]; then
        rm -rf "\$USER_HOME/$rel"
    fi
fi
exit 0
SH
    chmod +x "$scripts/preinstall"

    # postinstall (Audio Unit only): make macOS and the hosts notice the new version
    if [[ "$key" == "au" ]]; then
        cat > "$scripts/postinstall" <<SH
#!/bin/sh
touch "\${3%/}/$rel"
killall -9 AudioComponentRegistrar > /dev/null 2>&1
exit 0
SH
        chmod +x "$scripts/postinstall"
    fi

    pkgbuild --root "$WORK/root-$key" \
             ${plist_args[@]+"${plist_args[@]}"} \
             --scripts "$scripts" \
             --identifier "$ID.$key" \
             --version "$VERSION" \
             --install-location "/" \
             "$WORK/$NAME-$key.pkg"
}

build_component vst3 "Library/Audio/Plug-Ins/VST3/$NAME.vst3"
build_component au   "Library/Audio/Plug-Ins/Components/$NAME.component"
build_component app  "Applications/$NAME.app"

# ---- 3. the installer: three choices, all ticked by default -----------------------------------------
cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>$NAME</title>
    <options customize="allow" hostArchitectures="arm64,x86_64"/>
    <domains enable_anywhere="false" enable_localSystem="true"/>
    <choices-outline>
        <line choice="vst3"/>
        <line choice="au"/>
        <line choice="app"/>
    </choices-outline>
    <choice id="vst3" title="VST3 plug-in" description="Installs $NAME.vst3 to /Library/Audio/Plug-Ins/VST3">
        <pkg-ref id="$ID.vst3"/>
    </choice>
    <choice id="au" title="Audio Unit plug-in" description="Installs $NAME.component to /Library/Audio/Plug-Ins/Components (Logic, GarageBand, ...)">
        <pkg-ref id="$ID.au"/>
    </choice>
    <choice id="app" title="Standalone application" description="Installs $NAME.app to /Applications">
        <pkg-ref id="$ID.app"/>
    </choice>
    <pkg-ref id="$ID.vst3" version="$VERSION" onConclusion="none">$NAME-vst3.pkg</pkg-ref>
    <pkg-ref id="$ID.au"   version="$VERSION" onConclusion="none">$NAME-au.pkg</pkg-ref>
    <pkg-ref id="$ID.app"  version="$VERSION" onConclusion="none">$NAME-app.pkg</pkg-ref>
</installer-gui-script>
XML

PB_ARGS=(--distribution "$WORK/distribution.xml" --package-path "$WORK")
if [[ -n "$INSTALLER_SIGN_ID" ]]; then
    PB_ARGS+=(--sign "$INSTALLER_SIGN_ID" --timestamp)
fi
productbuild "${PB_ARGS[@]}" "$PKG"

# ---- 4. notarize + staple (so it opens without warnings, even offline) ------------------------------
if [[ -n "$NOTARY_PROFILE" && -n "$INSTALLER_SIGN_ID" ]]; then
    echo "Submitting to Apple's notary service (this can take a few minutes)..."
    xcrun notarytool submit "$PKG" --keychain-profile "$NOTARY_PROFILE" --wait
    xcrun stapler staple "$PKG"
    xcrun stapler validate "$PKG"
    spctl --assess --type install -vv "$PKG" || true
else
    echo
    echo "NOTE: this installer is not signed / notarized. It works, but on other Macs Gatekeeper will"
    echo "warn about it. See INSTALLER.md for how to sign and notarize."
fi

rm -rf "$WORK"
echo
echo "Created $PKG"
