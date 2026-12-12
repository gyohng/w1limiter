#!/bin/sh

# Creates the Windows installer from the files left in build/output by
# windows-build_all.sh, using the Inno Setup compiler supplied in tools/. Both the
# installer and uninstaller are signed if .windowsaccount sets WINDOWS_SIGNID to a
# certificate thumbprint.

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
    . ../.windowsaccount

    TOOL="C:/Program Files (x86)/Windows Kits/10/App Certification Kit/signtool.exe"

    if [ ! -f "$TOOL" ]; then
        TOOL="$(ls "C:/Program Files (x86)/Windows Kits/10/bin/"*/x64/signtool.exe | tail -n 1)"
    fi

    set -- "$@" /DSIGN "/Ssigntool=\$q$TOOL\$q sign /tr http://timestamp.sectigo.com /sha1 $WINDOWS_SIGNID /td sha256 /fd sha256 \$f"
fi

# licence page: the MIT text, followed by notices for the fonts and icon embedded in the plugin
for f in ../../LICENSE ../resources/third-party.txt ../resources/opensans-OFL.txt ../resources/ifont-licence.txt; do
    cat "$f"
    printf '\n\n'
done > ../build/LICENSE.txt

rm -f ../build/w1limiter-*-win.exe
../../tools/innosetup/ISCC.exe "$@" w1limiter.iss
