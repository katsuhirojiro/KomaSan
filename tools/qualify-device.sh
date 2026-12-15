#!/usr/bin/env bash
# Koma-San — physical-device qualification helper.
#
# Optional. Installing and testing Koma-San needs no computer at all: the APK is
# a direct download (docs 26 §26.2) and everything is done on the tablet. This
# script only adds the evidence a cable can collect — logcat, meminfo, screen
# grabs — for a session that has a computer attached.
#
# This script does not test anything by itself and it never writes a result. It
# collects the evidence a human tester needs while they run the protocol in
# docs/architecture/26-device-qualification.md and fill in the report form in
# docs/architecture/28-redmi-pad-se-qualification.md: device identity, the
# installed package, a logcat capture, memory samples and screenshots.
#
# Usage:
#   tools/qualify-device.sh identify          # model, OS build, memory, ABIs, stylus?
#   tools/qualify-device.sh verify-apk FILE   # sha256 against the CI-published value
#   tools/qualify-device.sh install FILE      # adb install -r, then confirm the package
#   tools/qualify-device.sh watch  DIR        # logcat for org.komasan.app into DIR/
#   tools/qualify-device.sh memory DIR MIN    # meminfo samples every MIN minutes into DIR/
#   tools/qualify-device.sh shot   DIR LABEL  # one screenshot named after the protocol item
#   tools/qualify-device.sh crash-report DIR  # last tombstone / ANR summary, if any
#   tools/qualify-device.sh stop              # force-stop the app (recovery test)
#
# Every file it writes is evidence with a timestamp; none of it is an opinion.
set -euo pipefail

PKG="org.komasan.app"
ADB="${ADB:-adb}"

need_adb() {
    if ! command -v "$ADB" >/dev/null 2>&1; then
        echo "adb is not on PATH. Install platform-tools and connect the device." >&2
        exit 1
    fi
    if [ "$("$ADB" get-state 2>/dev/null || true)" != "device" ]; then
        echo "No device in 'device' state. Check 'adb devices' and the USB/ADB prompt on the tablet." >&2
        exit 1
    fi
}

identify() {
    need_adb
    echo "== device =="
    for prop in ro.product.manufacturer ro.product.model ro.product.device \
                ro.build.version.release ro.build.version.sdk ro.build.fingerprint \
                ro.product.cpu.abi; do
        printf '%-28s %s\n' "$prop" "$("$ADB" shell getprop "$prop" | tr -d '\r')"
    done
    echo
    echo "== memory =="
    "$ADB" shell cat /proc/meminfo | head -3 | tr -d '\r'
    echo
    echo "== display =="
    "$ADB" shell wm size | tr -d '\r'
    "$ADB" shell wm density | tr -d '\r'
    echo
    echo "== input devices (looking for the stylus) =="
    # A stylus appears as an input device with ABS_PRESSURE; a finger digitiser
    # usually does too, so read the names and report them rather than guessing.
    "$ADB" shell dumpsys input 2>/dev/null | grep -iE "Device [0-9]+:|Stylus|Pen|Touch" | head -20 | tr -d '\r'
    echo
    echo "Record the block above verbatim in the report's device section."
}

verify_apk() {
    local apk="${1:?usage: verify-apk FILE}"
    [ -f "$apk" ] || { echo "no such file: $apk" >&2; exit 1; }
    local dir base
    dir="$(cd "$(dirname "$apk")" && pwd)"
    base="$(basename "$apk")"
    echo "bytes:  $(stat -c%s "$apk")"
    echo "sha256: $(sha256sum "$apk" | cut -d' ' -f1)"
    if [ -f "$dir/$base.sha256" ]; then
        (cd "$dir" && sha256sum -c "$base.sha256")
    else
        echo "No $base.sha256 beside the APK."
        echo "Compare the sha256 above with the value in QUALIFY.txt from the same"
        echo "CI artifact (docs/architecture/28 §28.2). Do not install on a mismatch."
    fi
}

install_apk() {
    local apk="${1:?usage: install FILE}"
    need_adb
    "$ADB" install -r "$apk"
    "$ADB" shell pm list packages | tr -d '\r' | grep -x "package:$PKG" \
        || { echo "$PKG is not installed after the command above" >&2; exit 1; }
    "$ADB" shell dumpsys package "$PKG" | grep -E "versionName|firstInstallTime|lastUpdateTime" \
        | tr -d '\r'
}

watch() {
    local dir="${1:?usage: watch DIR}"
    need_adb
    mkdir -p "$dir"
    local out="$dir/logcat-$(date -u +%Y%m%dT%H%M%SZ).txt"
    echo "capturing to $out (Ctrl-C to stop)"
    "$ADB" logcat -v threadtime | tee "$out"
}

memory() {
    local dir="${1:?usage: memory DIR MINUTES}" minutes="${2:-5}"
    need_adb
    mkdir -p "$dir"
    local out="$dir/meminfo-$(date -u +%Y%m%dT%H%M%SZ).txt"
    local end=$(( $(date +%s) + minutes * 60 ))
    : > "$out"
    while [ "$(date +%s)" -lt "$end" ]; do
        printf '=== %s ===\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" >> "$out"
        "$ADB" shell dumpsys meminfo "$PKG" | tr -d '\r' >> "$out"
        sleep $(( minutes * 60 ))
    done
    printf '=== %s (final) ===\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" >> "$out"
    "$ADB" shell dumpsys meminfo "$PKG" | tr -d '\r' >> "$out"
    grep -E "^(TOTAL|Java Heap|Native Heap)|=== " "$out" | tail -20
    echo "full samples: $out"
}

shot() {
    local dir="${1:?usage: shot DIR LABEL}" label="${2:?usage: shot DIR LABEL}"
    need_adb
    mkdir -p "$dir"
    local out
    out="$dir/$(date -u +%Y%m%dT%H%M%SZ)-$(printf '%s' "$label" | tr -c 'A-Za-z0-9._-' '_').png"
    "$ADB" exec-out screencap -p > "$out"
    echo "$out"
}

crash_report() {
    local dir="${1:?usage: crash-report DIR}"
    need_adb
    mkdir -p "$dir"
    local out="$dir/crash-$(date -u +%Y%m%dT%H%M%SZ).txt"
    {
        echo "== fatal / ANR lines for $PKG =="
        "$ADB" logcat -d -b crash | tr -d '\r' | tail -200
        echo
        echo "== tombstones =="
        "$ADB" shell ls -la /data/tombstones 2>/dev/null | tr -d '\r' || true
        echo
        echo "== exit history =="
        "$ADB" shell dumpsys activity exit-info "$PKG" 2>/dev/null | tr -d '\r' | head -60 || true
    } > "$out"
    echo "$out"
}

stop_app() {
    need_adb
    "$ADB" shell am force-stop "$PKG"
    echo "force-stopped $PKG (this is the recovery test's step, protocol item 31)"
}

case "${1:-}" in
    identify)     identify ;;
    verify-apk)   verify_apk "${2:-}" ;;
    install)      install_apk "${2:-}" ;;
    watch)        watch "${2:-}" ;;
    memory)       memory "${2:-}" "${3:-5}" ;;
    shot)         shot "${2:-}" "${3:-}" ;;
    crash-report) crash_report "${2:-}" ;;
    stop)         stop_app ;;
    *)
        sed -n '2,20p' "$0" | sed 's/^# \{0,1\}//'
        exit 2
        ;;
esac
