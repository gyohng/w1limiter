#!/bin/sh

# Builds the Windows installer from what windows-build_all.sh leaves in build/output,
# with the Inno Setup compiler bundled under tools/. If .windowsaccount is present,
# windows-sign_all.sh signs both the installer and the uninstaller.

set -e

set +e
MYDIR="$(dirname "$0")"
MYDIR="$( cd "$MYDIR" ; pwd -P )"
set -e

cd "$MYDIR"

OUT=../build/output
VER="$(cat $OUT/version.txt)"

set -- "/DAppVersion=$VER"

if [ -d "$OUT"/*.vst3/Contents/x86-win ]; then
    set -- "$@" /DHAS_WIN32
fi

if [ ! -d "$OUT"/*.unsigned.aaxplugin ]; then
    set -- "$@" /DHAS_AAX
fi

if [ -f ../.windowsaccount ]; then
    TOOL="$MYDIR/../windows-sign_all.sh"
    set -- "$@" /DSIGN "/Ssigntool=\$q$MYDIR/../../tools/busybox64.exe\$q sh \$q$TOOL\$q \$f"
fi

# licence page: the MIT text, followed by notices for the fonts and icon embedded in the plugin
for f in ../../LICENSE ../resources/third-party.txt ../resources/opensans-OFL.txt ../resources/ifont-licence.txt; do
    cat "$f"
    printf '\n\n'
done > ../build/LICENSE.txt

rm -f ../build/w1limiter-*-win.exe
../../tools/innosetup/ISCC.exe "$@" w1limiter.iss
