#!/bin/sh

# Signs the AAX plugin for Pro Tools with PACE Eden's wraptool. Account details come from
# .paceaccount (PACE_ACCOUNT and PACE_PASSWORD) and .windowsaccount (WINDOWS_SIGNID).
# If anything is missing, the *.unsigned.aaxplugin bundle remains for Pro Tools developer builds.

set -e

# This one is safe to put here, please change in place
PACE_WCGUID=514A4120-202E-11EF-8A3D-00505692C25A

WRAPTOOL="$(ls "C:/Program Files (x86)/PACEAntiPiracy/Eden/Fusion/Versions/"*/wraptool.exe 2>/dev/null | sed -n '$p')"

set +e
MYDIR="$(dirname "$0")"
MYDIR="$( cd "$MYDIR" ; pwd -P )"
set -e

cd "$MYDIR/build/output"

OUT="$(echo *.aaxplugin)"
RAW="${OUT%.aaxplugin}.unsigned.aaxplugin"
mv "$OUT" "$RAW"

cd "$MYDIR"

if [ ! -f .paceaccount ] || [ ! -f .windowsaccount ] || [ ! -f "$WRAPTOOL" ]; then
    echo "PACE signing unavailable; keeping $RAW"
    exit 0
fi

. ./.paceaccount
. ./.windowsaccount

"$WRAPTOOL" \
    sign --verbose --strip on \
    --account "$PACE_ACCOUNT" --password "$PACE_PASSWORD" \
    --wcguid "$PACE_WCGUID" \
    --extrasigningoptions "digest_sha256" \
    --signid "$WINDOWS_SIGNID" \
    --in "build/output/$RAW" \
    --out "build/output/$OUT" \
    --autoinstall on

rm -rf "build/output/$RAW"
