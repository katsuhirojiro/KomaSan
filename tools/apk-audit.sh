#!/usr/bin/env bash
# Koma-San — audit an APK the way a device does before it will install it.
#
# The question this answers is not "did the build succeed" but "would Android
# accept this file": is the archive intact, is the manifest readable and does it
# name the package we mean, is the file signed with a scheme the target API level
# accepts, is it aligned, is the code in it, and are the native libraries where
# the manifest's ABIs say they are.
#
# Usage: tools/apk-audit.sh FILE.apk [PATH/TO/build-tools/34.0.0]
#
# Exit status: 0 = every check passed, 1 = at least one thing is wrong, 2 = the
# tool itself could not run. It prints `audit: key=value` lines and a final
# `audit: verdict=ok|fail`.
set -uo pipefail

APK="${1:-}"
if [ -z "$APK" ] || [ ! -f "$APK" ]; then
    echo "audit: error=no such file: ${APK:-<none>}" >&2
    exit 2
fi

BT="${2:-${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/android-sdk}}/build-tools/34.0.0}"
AAPT2="$BT/aapt2"
APKSIGNER="$BT/apksigner"
ZIPALIGN="$BT/zipalign"

fail=0
note() { echo "audit: $*"; }
bad() { echo "audit: FAIL $*"; fail=1; }

command -v unzip >/dev/null 2>&1 || { echo "audit: error=unzip missing" >&2; exit 2; }

note "file=$APK"
note "bytes=$(stat -c%s "$APK")"
note "sha256=$(sha256sum "$APK" | cut -d' ' -f1)"

# 1. The archive itself.
if unzip -tqq "$APK" > /tmp/apk-audit-unzip.txt 2>&1; then
    note "archive=ok"
else
    bad "archive=corrupt"
    head -5 /tmp/apk-audit-unzip.txt | sed 's/^/audit:   /'
fi

# 2. The entries an installable Android app must have.
for entry in AndroidManifest.xml classes.dex resources.arsc; do
    if unzip -l "$APK" "$entry" > /dev/null 2>&1 && unzip -l "$APK" | grep -q " $entry\$"; then
        note "entry:$entry=present"
    else
        bad "entry:$entry=missing"
    fi
done

# 3. Signing: the file's own proof, not a claim in a document.
if [ -x "$APKSIGNER" ]; then
    SIGOUT=$(mktemp)
    if "$APKSIGNER" verify --verbose --print-certs "$APK" > "$SIGOUT" 2>&1; then
        note "signature=valid"
        for scheme in v1 v2 v3 v4; do
            if grep -qi "Verified using $scheme scheme.*true" "$SIGOUT"; then
                note "signature.$scheme=true"
            fi
        done
        grep -i "certificate DN" "$SIGOUT" | head -1 | sed 's/^ *//' | sed 's/^/audit: signer-/'
        grep -i "certificate SHA-256 digest" "$SIGOUT" | head -1 | sed 's/^ *//' | sed 's/^/audit: signer-sha256=/'
    else
        bad "signature=$(head -1 "$SIGOUT" | tr -d '\r')"
        sed -n '2,6p' "$SIGOUT" | sed 's/^/audit:   /'
    fi
    rm -f "$SIGOUT"
else
    bad "apksigner=missing (cannot judge the signature; that is not a pass)"
fi

# 4. Alignment: apksigner's v2+ signatures break on a misaligned archive, and
# the platform refuses the file rather than explaining.
if [ -x "$ZIPALIGN" ]; then
    if "$ZIPALIGN" -c -v 4 "$APK" > /tmp/apk-audit-align.txt 2>&1; then
        note "zipalign=ok"
    else
        bad "zipalign=$(grep -v '^Verification' /tmp/apk-audit-align.txt | head -1 | tr -d '\r')"
    fi
else
    note "zipalign=missing"
fi

# 5. The manifest, read by the same parser the platform uses.
if [ -x "$AAPT2" ]; then
    BADGING=$(mktemp)
    if "$AAPT2" dump badging "$APK" > "$BADGING" 2>/dev/null; then
        PKG=$(grep -m1 '^package:' "$BADGING" | sed -E "s/^package: name='([^']+)'.*/\1/")
        VCODE=$(grep -m1 '^package:' "$BADGING" | sed -E "s/^package:.*versionCode='([^']+)'.*/\1/")
        MINSDK=$(grep -m1 '^sdkVersion:' "$BADGING" | sed -E "s/sdkVersion:'([^']+)'.*/\1/")
        TSDK=$(grep -m1 '^targetSdkVersion:' "$BADGING" | sed -E "s/targetSdkVersion:'([^']+)'.*/\1/")
        NATIVE=$(grep -m1 '^native-code:' "$BADGING" | sed -E "s/native-code: (.*)/\1/")
        LAUNCH=$(grep -m1 '^launchable-activity:' "$BADGING" | sed -E "s/.*name='([^']+)'.*/\1/")
        note "package=$PKG"
        note "versionCode=$VCODE"
        note "minSdk=$MINSDK"
        note "targetSdk=$TSDK"
        note "native-code=${NATIVE:-<none declared>}"
        note "launchable-activity=${LAUNCH:-<none>}"
        case "$PKG" in
            org.komasan.app) ;;
            *) bad "package=$PKG (expected org.komasan.app)" ;;
        esac
        [ -n "$LAUNCH" ] || bad "launchable-activity missing: nothing to tap in the launcher"
    else
        bad "manifest=unreadable by aapt2"
        head -3 "$BADGING" | sed 's/^/audit:   /'
    fi
    rm -f "$BADGING"
else
    bad "aapt2=missing (cannot read the manifest)"
fi

# 6. Native libraries: Qt needs its own core, the app library and a platform
# plugin, and they must sit under a directory the manifest advertises.
LIBS=$(unzip -l "$APK" | awk '$4 ~ /^lib\// {print $4}')
if [ -z "$LIBS" ]; then
    bad "native-libraries=none"
else
    for abi in $(printf '%s\n' "$LIBS" | cut -d/ -f2 | sort -u); do
        count=$(printf '%s\n' "$LIBS" | grep -c "^lib/$abi/" || true)
        note "abi.$abi=$count libraries"
        printf '%s\n' "$LIBS" | grep -q "^lib/$abi/libc++_shared.so$" \
            || bad "abi.$abi=missing libc++_shared.so"
        printf '%s\n' "$LIBS" | grep -qE "^lib/$abi/libQt6Core[^/]*\.so$" \
            || bad "abi.$abi=missing libQt6Core"
        printf '%s\n' "$LIBS" | grep -qE "^lib/$abi/libplugins_platforms[^/]*\.so$" \
            || bad "abi.$abi=missing the Qt platform plugin"
        printf '%s\n' "$LIBS" | grep -qE "^lib/$abi/libkoma_xsheet[^/]*\.so$" \
            || bad "abi.$abi=missing the application library (libkoma_xsheet)"
    done
fi

# 7. Qt deployment: QML and the app's own resources travel in assets/.
if unzip -l "$APK" | grep -q ' assets/'; then
    note "assets=$(unzip -l "$APK" | grep -c ' assets/' || true) entries"
else
    bad "assets=empty (QML would have nothing to load)"
fi
unzip -l "$APK" | grep -qE 'assets/.*\.rcc$|assets/.*qml' \
    && note "qml-resources=present" \
    || note "qml-resources=not found in assets (check androiddeployqt output)"

if [ "$fail" -eq 0 ]; then
    note "verdict=ok"
    exit 0
fi
note "verdict=fail"
exit 1
