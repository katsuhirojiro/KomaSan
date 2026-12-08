# 17 — X-Sheet Interface: virtualised Qt Quick layer and core contract

**Status:** core contract complete and tested; the Qt Quick workspace exists as
QML (`src/ui/qml/XSheetView.qml`) and is **lint-clean against Qt 6.12.1**, but it
cannot be **built or run** in this environment (no Qt development installation —
§7). The C++ side of the bridge (`controller.h`) is a pinned, uncompiled
contract. No screenshot, frame time or touch result is claimed anywhere in this
document.

---

## 1. What the interface is responsible for, and what it is not

| Concern | Owner | Mechanism |
|---|---|---|
| Authoritative exposure data | C++ core (`Scene`) | `SheetEngine::scene()` is read-only |
| Editing | C++ core | every edit is one `hist::Txn` inside `SheetEngine::edit()` |
| Undo/redo | C++ core | `UndoStack` primitives; the UI only calls `undo()/redo()` |
| Selection, playhead, clipboard | C++ core (view state) | `SelectionState`, `PlaybackState`, `CellClipboard` |
| Geometry, scrolling, gestures | QML | reported *to* the core as `ViewGeometry` |
| Painting cells | QML | reads `CellView`/`RowView` values produced by the core |

ADR-0011 says the interface must not own document state; this document is the
concrete contract that makes that checkable: the QML layer can only ask for a
*window* of values and can only change the document through one function.

## 2. The core-side interface (`src/core/animation/xsheet/view.h`)

Pure functions, no retained state, no Qt:

| Function | Purpose |
|---|---|
| `visibleCells(scene, geometry, playhead, onionBefore, onionAfter)` | the viewport window, row-major, `CellView` per (row, level) |
| `visibleRows(scene, geometry, playhead, …)` | row headers: 1-based number, playhead flag, onion distance, "has drawing" |
| `cellView(scene, row, level, playhead)` | one cell, for hit testing and context menus |
| `hitTest(scene, geometry, x, y, row, level)` | pixel → cell, clipped to the sheet, not just to the geometry |
| `cellRect` / `rowRect` / `contentHeight` | geometry for drawing and scrollbars |
| `changedRows(changes, firstVisibleRow, visibleRowCount)` | `ChangeSet` → repaint span clipped to the viewport, plus `needsFullReload` |
| `onionDistances(...)` | per-row ghost distance for tinting |

`CellView` separates **presentation** from **data**: `CellVisual::Drawing` is the
first frame of a run, `Hold` is a continuation of the same drawing, `Blank` is
no exposure, and `Missing` is an exposure whose drawing is absent from the
registry (a corrupted document is *shown*, never silently drawn as blank).
`runStart`/`runLength` let the view draw hold brackets and extending handles
without re-deriving runs. Drawing numbers arrive as text, so `12a` displays as
`12a` with no client-side string assembly.

**Measured cost of the queries** (host, `-O2`, docs 14 §8a): a 40 × 10 viewport
of 400 cells is 17.6 µs, row headers 0.4 µs, a hit test 0.1 µs. Those are the
numbers the QML side has to fit inside for a 60 Hz scroll, and they leave the
whole frame budget to rendering.

## 3. Virtualisation: what is instantiated

Nothing in the sheet is instantiated per document cell. The QML scene contains:

1. **one `ListView`/`Flickable`** whose content height is
   `contentHeight(scene, geometry)`;
2. **one `Repeater` over the visible row window** (40–60 rows on a tablet), each
   row a `Row` of `Repeater` items for the visible *columns* only;
3. **one overlay** for selection rectangle, drag preview, playhead line and
   onion tint.

So the live object count is `visibleRows × visibleColumns` (≈ 400–600 items),
independent of the 10 000-row document. The delegation contract is: the view
asks the core for `visibleCells(...)` whenever `firstRow`, `firstLevel`,
`rowCount`, `levelCount` or the document length changes — and for nothing else.

## 4. Consuming `ChangeSet`s

Each editing call returns a `ChangeSet`. The view maps it with `changedRows`
and re-queries only that window:

```qml
property var geometry: ({ firstRow: 0, rowCount: 60, firstLevel: 0,
                          levelCount: 8, rowHeight: 24, levelWidth: 88,
                          headerWidth: 56 })

function applyChanges(changes) {
    var span = sheet.changedRows(changes, geometry.firstRow, geometry.rowCount)
    if (span.needsFullReload) { rows = sheet.rows(geometry) ; return }
    for (var row = span.firstRow; row <= span.lastRow; ++row)
        rowModel.update(row)      // touches one row, not the sheet
}
```

`CellsChanged` clips to the viewport; `RowsInserted`/`RowsRemoved`/
`LengthChanged`/`LevelsChanged`/`Metadata` set `needsFullReload`, because they
move geometry (a shift changes every row below it). This is deliberate: a
"local edit" must not silently leave stale rows, and the core — not the view —
decides which of the two cases applies.

## 5. Interaction mapping

| Gesture | Core call |
|---|---|
| Tap cell | `hitTest` → `SelectionState::begin` |
| Drag across cells | `extendTo` per hit test (no document change) |
| Shift-tap / row drag | `selectRows`, `selectLevel` |
| Erase cell | `SheetEngine::setCell(level, row, blank)` |
| Drag selected block | `SheetEngine::moveCells(fromLevel, fromRow, rows, toLevel, toRow, insert)` — inserts with a hold gesture, overwrites without |
| Insert / remove frame | `insertFrames`, `removeFrames` |
| Copy / cut / paste | `copySelection`, `pasteAt(level, row, Insert/Overwrite/NumbersOnly)` |
| Reverse, swing, step, each, roll, reframe, stretch, autoexpose | the corresponding `ops::` function through `edit()` |
| Undo / redo | `undo()`, `redo()` — never a local reverse |
| Playhead move / play | `setFrame`, `stepPlayback`, `PlaybackState` |

Every one of those goes through `SheetEngine::edit()`, which refuses to push an
empty transaction: a drag that moves nothing cannot pollute the undo stack, and
a rejected operation (locked column, out-of-range row) returns an empty
`ChangeSet` with the document untouched.

## 6. Integration tests that exist today (headless)

Because the QML layer is blocked (§7), the *sequence* behaviour is tested at the
model level, including the interaction patterns the UI performs:

- `testViewWindow` — window clamping, drawing/hold/blank/missing classification,
  run start/length, suffixed numbers, hit test edges, change→span mapping,
  onion distances.
- `testMoveCellsSameLevel` / `testMoveCellsCrossLevel` — drag semantics
  (insert vs overwrite, cross-column artwork copied once per drawing), undo
  restoring both sides, blank drags being no-ops, locked columns rejecting.
- `testAdversarialSequence` — 1 500 random operations including drags, pastes,
  reframes, stretches, renames, undo and redo, with `validate()` and a
  save/reopen checkpoint every 150 steps.
- `testLongUndoChain` — 250 edits against a 200-command limit, undo-all/redo-all.
- `testUndoFuzz` — 200 seeded sequences with full unwind.

## 7. Why the Qt Quick layer is not built here (precise blocker)

The sandbox has **no Qt development installation**:

- `qmake`/`qmake6`, `moc`, `qmlscene`: absent.
- Qt 6 headers (`/usr/include/…/qt6`): absent.
- Qt 6 CMake packages (`Qt6Config.cmake`, `Qt6Quick`, `Qt6QuickControls2`): absent.
- The only Qt binaries available are inside the `PySide6-Essentials` 6.12.1
  wheel from PyPI: runtime `.so.6` libraries and QML modules, **no headers and
  no CMake config**, so a C++ Qt application (the required stack) cannot be
  compiled against them. Using PySide6 in Python would contradict ADR-0004
  (application logic in C++).

What *is* possible here and was done: the QML is written and **verified by
`qmllint` 6.12.1** (the same Qt version as the architecture), taking the linter
from the PySide6 6.12.1 wheel; `tools/lint-qml.sh` runs it and fails on any
warning. So the QML is not an unparsed sketch: its syntax, ids, imports, pragmas
and QML types are checked. What cannot be checked without headers is the
**bridge contract** — `src/ui/qml/Koma/Sheet/sheet_bridge.qmltypes` describes
`SheetController` for IDE/build use, but the standalone `qmllint` binary cannot
resolve `typeinfo` qmltypes modules (verified with a minimal test module before
giving up on that path), so method-level checking waits for a real build.

Structure delivered:

| File | Role |
|---|---|
| `src/ui/qml/XSheetView.qml` | the workspace: toolbar, row-number header, level header, virtualised cell canvas, selection, playhead, drag |
| `src/ui/qml/Koma/Sheet/sheet_bridge.qmltypes` | type description of the C++ bridge (contract for build/IDE) |
| `src/ui/qml/Koma/Sheet/qmldir` | module index for the above |
| `src/ui/qml/controller.h` | the C++ bridge contract: properties, invokables, signals |
| `tools/lint-qml.sh` | runs `qmllint`; the only QML check that can run here |

Deliberate design choices in the QML, and why:

- **One `Canvas` paints the window.** Not one item per cell: items are created
  per *row* (headers) and the cell grid is a single repaint driven by
  `cellData`. A 10 000-row document at 40 visible rows creates ~80 items.
- **The bridge is a `var` property, not a QML-side model.** Declaring a QML
  object that mimics the document would be a second source of truth
  (ADR-0011); the loader injects the real `SheetController`.
- **Hold brackets and dimmed holds** come from `CellView.runStart/runLength`,
  so the view never recomputes runs.
- **Missing drawings paint red**, never as blanks: a corrupted document must be
  visible, not silently plausible.
- **`pragma ComponentBehavior: Bound`** so delegates can reach the root's ids
  without unqualified-access warnings; lint-clean means no such access exists.

## 8. What was verified in place of a Qt build

- 15 474 assertions pass, clean under ASan+UBSan (docs 14 §8a has the timings).
- Interface query costs measured on the host (17.9 µs per 400-cell window,
  0.1 µs per hit test, 1.0 µs per drag-move plus undo).
- `tools/lint-qml.sh` → `qmllint 6.12.1`: **clean, zero warnings**.
- Every interaction in §5 is exercised at the core level by the tests in §6.
- Nothing in this document claims a frame rate, a touch latency or a device
  result — those require the missing toolchain and hardware (§7, Phase 6).

## 9. What a real Qt build still has to do

1. Implement `SheetController` against `controller.h` (mechanical: forward to
   `SheetEngine`, translate `ChangeSet` through `changedRows`).
2. Register it (`qmlRegisterType<koma::ui::SheetController>("Koma.Sheet", 1, 0,
   "SheetController")`) and switch the QML back from the injected `var` to the
   registered type so `qmllint` type-checks every method call.
3. Replace the placeholder root window with the application shell and wire
   keyboard, touch and stylus (ADR-0008 input abstraction).
4. Run the interface on the reference tablet and record frame times — Phase 6,
   which cannot start without the Android SDK/NDK/JDK that are also absent.
