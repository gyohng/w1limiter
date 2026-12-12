#!/bin/sh

# Creates the macOS installer from the files left in build/output by
# build_all_macos.sh, signs it with the Developer ID Installer certificate for
# the team in .appleaccount and asks Apple to notarise it. If .appleaccount is
# absent, the package remains unsigned.

set -e

PRODUCT_NAME="George Yohng's W1 Limiter"

MYDIR="$(dirname "$0")"
MYDIR="$( cd "$MYDIR" ; pwd -P )"

cd "$MYDIR/../build"

VERSION="$(cat macos11/version.txt)"
PKG="w1limiter-$VERSION-mac.pkg"

rm -rf pkg
mkdir -p pkg

LINES=""
CHOICES=""

# component <id> <bundle> <install location> <selected> <title> [description]
component() {
    [ -d "output/$2" ] || return 0

    mkdir -p "pkg/$1/root" "pkg/$1/scripts"
    ditto "output/$2" "pkg/$1/root/$2"

    # remove the old bundle before installation instead of merging with it
    printf '#!/bin/sh\nrm -rf "%s/%s"\n' "$3" "$2" > "pkg/$1/scripts/preinstall"
    chmod +x "pkg/$1/scripts/preinstall"

    # stop macOS installing over a matching bundle found elsewhere on the disk
    pkgbuild --analyze --root "pkg/$1/root" "pkg/$1/component.plist"
    plutil -replace 0.BundleIsRelocatable -bool NO "pkg/$1/component.plist"

    pkgbuild --root "pkg/$1/root" --component-plist "pkg/$1/component.plist" \
        --scripts "pkg/$1/scripts" --install-location "$3" \
        --identifier "com.yohng.pkg.w1limiter.$1" --version "$VERSION" "pkg/$1.pkg"

    LINES="$LINES
        <line choice=\"$1\"/>"
    CHOICES="$CHOICES
    <choice id=\"$1\" title=\"$5\" description=\"$6\" start_selected=\"$4\">
        <pkg-ref id=\"com.yohng.pkg.w1limiter.$1\"/>
    </choice>
    <pkg-ref id=\"com.yohng.pkg.w1limiter.$1\">$1.pkg</pkg-ref>"
}

component auv2 "$PRODUCT_NAME.component" "/Library/Audio/Plug-Ins/Components" true "AudioUnit Plug-in"
component vst3 "$PRODUCT_NAME.vst3" "/Library/Audio/Plug-Ins/VST3" true "VST3 Plug-in"
component aax "$PRODUCT_NAME.aaxplugin" "/Library/Application Support/Avid/Audio/Plug-Ins" true "AAX Plug-in"
component vst2 "$PRODUCT_NAME.vst" "/Library/Audio/Plug-Ins/VST" false "VST2 Plug-in"
component auv3 "$PRODUCT_NAME.app" "/Applications" false "AUv3 Plug-in" \
    "ONLY INSTALL IF YOU ABSOLUTELY NEED IT AND KNOW WHAT IT IS! Installing AUv3 will supplant AUv2 and break W1 Limiter AudioUnit support for Digital Performer and other non-AUv3 hosts."

# licence page: the MIT text, followed by notices for the fonts and icon embedded in the plugin
for f in ../../LICENSE ../resources/third-party.txt ../resources/opensans-OFL.txt ../resources/ifont-licence.txt; do
    cat "$f"
    printf '\n\n'
done > pkg/LICENSE.txt

cat > pkg/distribution.xml <<END
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="1">
    <title>$PRODUCT_NAME $VERSION</title>
    <license file="LICENSE.txt"/>
    <options customize="always" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_localSystem="true"/>
    <choices-outline>$LINES
    </choices-outline>$CHOICES
</installer-gui-script>
END

SIGN=""
if [ -f ../.appleaccount ]; then
    . ../.appleaccount
    SIGN="$(security find-identity -v |
        sed -n "s/.*\"\(Developer ID Installer: .*($APPLE_TEAM)\)\"/\1/p" | head -1)"
    if [ -z "$SIGN" ]; then
        echo "Warning: the keychain has no Developer ID Installer certificate for team $APPLE_TEAM"
    fi
fi

rm -f w1limiter-*-mac.pkg

if [ -z "$SIGN" ]; then
    productbuild --distribution pkg/distribution.xml --package-path pkg --resources pkg "$PKG"
    echo "Created $PKG (unsigned and not notarised)"
    exit 0
fi

productbuild --distribution pkg/distribution.xml --package-path pkg --resources pkg \
    --sign "$SIGN" --timestamp "$PKG"

xcrun notarytool submit "$PKG" --wait \
    --apple-id "$APPLE_ACCOUNT" --password "$APPLE_PASSWORD" --team-id "$APPLE_TEAM"
xcrun stapler staple "$PKG"

echo "Created $PKG (signed and notarised)"
