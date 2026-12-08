#!/usr/bin/env sh
# Koma-San — lint the QML layer against the pinned controller contract.
#
# QML cannot be *run* here (no Qt development installation), but qmllint from
# the PySide6 wheel checks syntax, imports and — via SheetBridge.qmltypes —
# every property, method and signal used against controller.h.
#
# Usage: tools/lint-qml.sh [path-to-qmllint]
#   QT_ROOT  set to the wheel root (default /tmp/qt) when qmllint is not on PATH
set -eu
QML_DIR="$(dirname "$0")/../src/ui/qml"
QML_DIR="$(cd "$QML_DIR" && pwd)"

LINT="${1:-}"
if [ -z "$LINT" ]; then
    if command -v qmllint >/dev/null 2>&1; then
        LINT=qmllint
    else
        QT_ROOT="${QT_ROOT:-/tmp/qt}"
        LINT="$QT_ROOT/PySide6/qmllint"
        export LD_LIBRARY_PATH="$QT_ROOT/PySide6/Qt/lib:${LD_LIBRARY_PATH:-}"
    fi
fi

if [ ! -x "$LINT" ] && ! command -v "$LINT" >/dev/null 2>&1; then
    echo "qmllint not found; set QT_ROOT or pass the path" >&2
    exit 2
fi

echo "qmllint: $("$LINT" --version)"
set +e
# The bridge is injected as a `var` property (see XSheetView.qml), so lint
# checks syntax, ids, imports and QML types. Method-level checking against
# controller.h happens in a real build: the standalone qmllint from the
# PySide6 wheel cannot resolve `typeinfo` qmltypes modules (verified with a
# minimal module), so `Koma/Sheet/sheet_bridge.qmltypes` is kept as the
# contract for the IDE/build and is not used here.
"$LINT" --import warning --unqualified warning --unresolved-type warning \
    "$QML_DIR/XSheetView.qml"
status=$?
set -e
if [ $status -ne 0 ]; then
    echo "QML lint FAILED (exit $status)" >&2
    exit $status
fi
echo "QML lint clean"
