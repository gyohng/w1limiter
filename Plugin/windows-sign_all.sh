#!/bin/sh

# Signs the files named on the command line, or, when none are given, the plugin
# binaries under build/output. The certificate thumbprint is read from WINDOWS_SIGNID
# in .windowsaccount; without that setting, no signing happens.
#
# With a hardware token, signing needs no password if .windowsaccount also gives
# WINDOWS_CSP (the token's provider) and WINDOWS_KEY='[{{password}}]=container'.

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

if [ "$#" -eq 0 ]; then
    set -- build/output/*.vst3/Contents/*-win/*.vst3 build/output/VST2/*.dll
fi

# signtool only accepts the token's key alongside a certificate file
if [ -n "$WINDOWS_CSP" ]; then
    certutil -f -user -store My "$WINDOWS_SIGNID" build/signing.cer > /dev/null
fi

sign() {
    "$SIGNTOOL" sign /tr http://timestamp.sectigo.com /td sha256 /fd sha256 "$@"
}

for p in "$@"; do
    if [ -f "$p" ]; then
        if [ -n "$WINDOWS_CSP" ]; then
            sign /f build/signing.cer /csp "$WINDOWS_CSP" /kc "$WINDOWS_KEY" "$p"
        else
            sign /sha1 "$WINDOWS_SIGNID" "$p"
        fi
    fi
done
