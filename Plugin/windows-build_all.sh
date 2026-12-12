#!/bin/sh

set -e

CMAKE_PROJECT_NAME="W1Limiter"
CMAKE_PRODUCT_NAME="W1 Limiter"
PRODUCT_NAME="George Yohng's W1 Limiter"

# Set BUILD_LEGACY=1 to include 32-bit x86; 0 builds x64 and ARM64 only
BUILD_LEGACY="${BUILD_LEGACY:-1}"

TARGETS="win64 arm64"
if [ "$BUILD_LEGACY" = "1" ]; then
    TARGETS="$TARGETS win32"
fi

MSVS_PATH="`"C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere" -latest -property installationPath`"
set +e # workaround for busybox64 bash
MSVS_PATH="$(echo "$MSVS_PATH" | sed 's,\\,/,g' )"

MYDIR="$(dirname "$0")"
MYDIR="$( cd "$MYDIR" ; pwd -P )"
set -e # workaround for busybox64 bash

cd "$MYDIR"
mkdir -p build

CMAKEPATH=
for f in \
    "$MSVS_PATH/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe" \
    "`which cmake`" \
    "C:/Program Files/CMake/bin/cmake.exe" \
; do
    if [ -f "$f" ]; then
        CMAKEPATH="$f"
        break
    fi
done

if [ "$CMAKEPATH" == "" ]; then
    echo Please install CMake for Visual Studio
    echo Alternatively install CMake from https://cmake.org/download/
    exit -1
fi

cmake() {
    "$CMAKEPATH" "$@"
}

for platform in $TARGETS; do
    cd "$MYDIR/build"
    rm -rf $platform
    mkdir -p $platform
    cd $platform

    cmake -G "Ninja" \
        "-DCMAKE_TOOLCHAIN_FILE=${MYDIR}/../tools/toolchain-clang-$platform.cmake" \
        -DCMAKE_BUILD_TYPE=Release \
        -DUSE_BUILDNUMBER=1 \
        ../..
    cmake --build . --config Release
done

# Assemble the combined output
cd "$MYDIR/build"
rm -rf output
mkdir -p output
cd output

mkdir VST2
cp ../win64/version.txt .

# Use the win64 icon and VST3 module information; add the other binaries below
RELDIR="${CMAKE_PROJECT_NAME}_artefacts/Release"
cp -r "../win64/$RELDIR/VST3/$CMAKE_PRODUCT_NAME.vst3" "$PRODUCT_NAME.vst3"
cp -r "../win64/$RELDIR/AAX/$CMAKE_PRODUCT_NAME.aaxplugin" "$PRODUCT_NAME.aaxplugin"

for platform in $TARGETS; do
    case $platform in
        win64) arch=x64 ;;
        win32) arch=x86 ;;
        arm64) arch=ARM64 ;;
    esac

    src="../$platform/$RELDIR"
    if [ $platform != win64 ]; then
        cp -r "$src/VST3/$CMAKE_PRODUCT_NAME.vst3/Contents/"*-win "$PRODUCT_NAME.vst3/Contents"
    fi
    cp "$src/VST/$CMAKE_PRODUCT_NAME.dll" "VST2/$PRODUCT_NAME $arch.dll"
done

for f in "$PRODUCT_NAME".*/Contents/*/"$CMAKE_PRODUCT_NAME".*; do
    mv "$f" "$(dirname "$f")/$PRODUCT_NAME.${f##*.}"
done

cd "$MYDIR"
sh ./windows-sign_all.sh
sh ./windows-sign_aax.sh
sh ./installer-win/build_installer.sh
