#!/bin/sh

set -e

# Set the project name and product name to match the CMake project
CMAKE_PROJECT_NAME="W1Limiter"
CMAKE_PRODUCT_NAME="W1 Limiter"
PRODUCT_NAME="George Yohng's W1 Limiter"

# BUILD_LEGACY=1 adds a macOS 10.13 SDK build with i386 and macOS 10.9+
# support; BUILD_LEGACY=0 builds only against the macOS 11 SDK
BUILD_LEGACY="${BUILD_LEGACY:-1}"

# This one is safe to put here, please change in place
PACE_WCGUID=514A4120-202E-11EF-8A3D-00505692C25A

# Note: do not pay attention to the warnings that say that some object files
# were built for newer macOS version (10.11) than being linked (10.9)

MYDIR="$(dirname "$0")"
MYDIR="$( cd "$MYDIR" ; pwd -P )"

cd "$MYDIR"

# .appleaccount sets APPLE_ACCOUNT, APPLE_PASSWORD and APPLE_TEAM;
# without it, plugins have an ad-hoc signature that works only on this machine
DEVELOPER_SIGNATURE="-"
if [ -f .appleaccount ]; then
    . ./.appleaccount
    DEVELOPER_SIGNATURE="$(security find-identity -v -p codesigning |
        sed -n "s/.*\"\(Developer ID Application: .*($APPLE_TEAM)\)\"/\1/p" | head -1)"
    if [ -z "$DEVELOPER_SIGNATURE" ]; then
        echo "Error: the keychain has no Developer ID Application certificate for team $APPLE_TEAM"
        exit 1
    fi
fi

# .paceaccount sets PACE_ACCOUNT and PACE_PASSWORD; AAX is signed for
# Pro Tools only with this file, wraptool and a Developer ID available
WRAPTOOL=/Applications/PACEAntiPiracy/Eden/Fusion/Current/bin/wraptool
HAS_PACE_ACCOUNT=0
if [ -f .paceaccount ] && [ -f "$WRAPTOOL" ] && [ "$DEVELOPER_SIGNATURE" != "-" ]; then
    . ./.paceaccount
    HAS_PACE_ACCOUNT=1
fi

NOTFOUND_PACKAGES=""

for f in git ninja cmake ccache; do
    if ! which $f >/dev/null; then
        NOTFOUND_PACKAGES="$NOTFOUND_PACKAGES $f"
    fi
done

if [ "$NOTFOUND_PACKAGES" != "" ]; then
    echo Error: the following packages were not found:$NOTFOUND_PACKAGES
    echo install: brew install$NOTFOUND_PACKAGES
    exit 1
fi

if [ ! -d "$HOME/MacOSX-SDKs" ]; then
    git clone https://github.com/phracker/MacOSX-SDKs.git "$HOME/MacOSX-SDKs"
fi

if [ ! -e "$HOME/MacOSX-SDKs/MacOSX10.13.sdk/usr/include/c++/v1" ]; then
    ln -s "../../../../MacOSX11.3.sdk/usr/include/c++/v1" "$HOME/MacOSX-SDKs/MacOSX10.13.sdk/usr/include/c++/v1"
fi

if [ ! -e "$HOME/MacOSX-SDKs/MacOSX10.15.sdk/usr/include/c++" ]; then
    ln -s "../../../MacOSX11.3.sdk/usr/include/c++" "$HOME/MacOSX-SDKs/MacOSX10.15.sdk/usr/include/c++"
fi

export CMAKE_C_COMPILER_LAUNCHER=ccache
export CMAKE_CXX_COMPILER_LAUNCHER=ccache
export CMAKE_OBJC_COMPILER_LAUNCHER=ccache

build() {
    cd "$MYDIR"
    rm -rf "build/$1"
    mkdir -p "build/$1"
    cd "build/$1"
    cmake -G Ninja -DUSE_BUILDNUMBER=1 -DBUILD_MACOS11=$2 -DCMAKE_BUILD_TYPE=Release ../..
    cmake --build .

    echo "Renaming bundles"
    cd "${CMAKE_PROJECT_NAME}_artefacts/Release"
    for bundle in */"$CMAKE_PRODUCT_NAME".*; do
        mv "$bundle/Contents/MacOS/$CMAKE_PRODUCT_NAME" "$bundle/Contents/MacOS/$PRODUCT_NAME"
        mv "$bundle" "$(dirname "$bundle")/$PRODUCT_NAME.${bundle##*.}"
    done
    find . -name "*.plist" -exec sed -i '' -e "s/string>$CMAKE_PRODUCT_NAME/string>$PRODUCT_NAME/g" {} \;
    cd "$MYDIR"
}

sign() {
    codesign -v -f -o runtime --timestamp --deep \
        --preserve-metadata=entitlements \
        --generate-entitlement-der \
        --sign "$DEVELOPER_SIGNATURE" \
        --digest-algorithm=sha1,sha256 \
        --entitlements "build/macos11/${CMAKE_PROJECT_NAME}_artefacts/JuceLibraryCode/${CMAKE_PROJECT_NAME}_$1.entitlements" \
        "build/output/$2"
}

# Take the bundle from the oldest build; legacy builds also gain the
# arm64 slice from the macos11 binary
splice() {
    cd "$MYDIR"

    ditto "build/$BASE/${CMAKE_PROJECT_NAME}_artefacts/Release/$1/$2" "build/output/$2"
    OUTPUTBIN=`echo "build/output/$2/Contents/MacOS/"*`
    MACOS11BIN=`echo "build/macos11/${CMAKE_PROJECT_NAME}_artefacts/Release/$1/$2/Contents/MacOS/"*`

    strip -x -S "$OUTPUTBIN"
    if [ "$BASE" != "macos11" ] && lipo -info "$MACOS11BIN" | grep 'arm64' >/dev/null; then
        strip -x -S "$MACOS11BIN"
        lipo "$MACOS11BIN" -thin arm64 -output build/output/arm64bin
        lipo -create "$OUTPUTBIN" build/output/arm64bin -output "$OUTPUTBIN"
        rm -rf build/output/arm64bin
        strip -x -S "$OUTPUTBIN"
    fi

    if [ "$1" == "Standalone" ]; then
        rm -rf "build/output/$2/Contents/PlugIns/${PRODUCT_NAME}.appex"
        ditto "build/output/${PRODUCT_NAME}.appex" "build/output/$2/Contents/PlugIns/${PRODUCT_NAME}.appex"
        rm -rf "build/output/${PRODUCT_NAME}.appex"
    fi

    if [ "$3" != "nosign" ]; then
        sign "$1" "$2"
    fi
}

# AUv3 requires the macOS 11 SDK (no i386 / Objective-C 2), so it is not part
# of the macos10 build; take the whole bundle from the macos11 build instead.
copyMacos11Only() {
    cd "$MYDIR"

    ditto "build/macos11/${CMAKE_PROJECT_NAME}_artefacts/Release/$1/$2" "build/output/$2"
    OUTPUTBIN=`echo "build/output/$2/Contents/MacOS/"*`
    strip -x -S "$OUTPUTBIN"

    sign "$1" "$2"
}

spliceAll() {

    splice AU "$1.component"
    copyMacos11Only AUv3 "$1.appex"
    splice Standalone "$1.app"
    splice VST "$1.vst"
    splice VST3 "$1.vst3"

    if [ "$HAS_PACE_ACCOUNT" = "1" ]; then
        splice AAX "$1.aaxplugin" nosign
        mv "build/output/$1.aaxplugin" "build/output/$1.unsigned.aaxplugin"
        "$WRAPTOOL" \
            sign --verbose --strip on \
            --account "$PACE_ACCOUNT" --password "$PACE_PASSWORD" \
            --signid "$DEVELOPER_SIGNATURE" \
            --wcguid "$PACE_WCGUID" \
            --dsig1-compat on \
            --dsigharden \
            --extrasigningoptions "
                --preserve-metadata=entitlements
                --generate-entitlement-der
                --digest-algorithm=sha1,sha256
                --entitlements \"build/macos11/${CMAKE_PROJECT_NAME}_artefacts/JuceLibraryCode/${CMAKE_PROJECT_NAME}_AAX.entitlements\"
            " \
            --in "build/output/$1.unsigned.aaxplugin" --out "build/output/$1.aaxplugin" \
            --autoinstall on
        rm -rf "build/output/$1.unsigned.aaxplugin"
    else
        # Without PACE signing, only developer builds of Pro Tools can load this
        splice AAX "$1.aaxplugin"
        mv "build/output/$1.aaxplugin" "build/output/$1.unsigned.aaxplugin"
    fi
}

# Compile plugins and standalone
rm -rf build/output
mkdir -p build/output

BASE=macos11
if [ "$BUILD_LEGACY" = "1" ]; then
    BASE=macos10
    build macos10 0
fi
build macos11 1

spliceAll "$PRODUCT_NAME"

installer-mac/build_package.sh
