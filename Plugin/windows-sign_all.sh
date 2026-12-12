#!/bin/sh

# Sign the plugin binaries in build/output using the certificate thumbprint
# stored as WINDOWS_SIGNID in .windowsaccount. Skip signing if it is absent.

set -e

set +e
MYDIR="$(dirname "$0")"
MYDIR="$( cd "$MYDIR" ; pwd -P )"
set -e

cd "$MYDIR"

if [ ! -f .windowsaccount ]; then
    echo ".windowsaccount not found; binaries will remain unsigned"
    exit 0
fi

. ./.windowsaccount

SIGNTOOL="C:/Program Files (x86)/Windows Kits/10/App Certification Kit/signtool.exe"

if [ ! -f "$SIGNTOOL" ]; then
    SIGNTOOL="$(ls "C:/Program Files (x86)/Windows Kits/10/bin/"*/x64/signtool.exe | tail -n 1)"
fi

if [ ! -f "$SIGNTOOL" ]; then
    echo "Install the Windows SDK to enable signing"
    exit -1
fi

for p in build/output/*.vst3/Contents/*-win/*.vst3 build/output/VST2/*.dll; do
    if [ -f "$p" ]; then
        "$SIGNTOOL" sign \
            /tr http://timestamp.sectigo.com \
            /sha1 "$WINDOWS_SIGNID" \
            /td sha256 /fd sha256 \
            "$p"
    fi
done
