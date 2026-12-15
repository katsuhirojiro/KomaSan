# 17 — X-Sheet Interface: virtualised Qt Quick layer and core contract

**Status (2026-12-08, last green run `48127218023`):** the X-sheet application
**builds and runs**. The Qt
Quick workspace (`src/ui/qml/XSheetView.qml`), the C++ bridge
(`src/ui/qml/controller.{h,cpp}`) and the application shell
(`src/ui/qml/main.cpp`) compile against **Qt 6.12.1** and are exercised by two
Qt test executables in CI (`.github/workflows/xsheet-ci.yml`, run
[48122446026](https://github.com/katsuhirojiro/KomaSan/actions/runs/48122446026):
3/3 suites green, QML lint clean, `--smoke-test` exits 0). The agent sandbox
still has no Qt development installation (§7), so every build/run claim below
is a **CI** claim with the runner named; nothing here claims a device frame
time, a touch latency or Android readiness (§9).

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

1. **one `Flickable`** whose content height is
   `sheet.rowCount × rowHeight` and whose scroll position is the `firstRow` the
   view reports back to the bridge;
2. **one `Canvas`** that paints the whole visible window — grid, drawing
   numbers, hold brackets, selection rectangle and playhead — from `cellData`
   (the `cells()` window) in a single repaint;
3. **one `Repeater` over the visible row window** for the row-number header and
   **one `Repeater` over the levels** for the column header, each in its own
   clipped band;
4. **one error banner** that shows `lastError`.

Measured in CI on a **576 000-cell** document (96 levels × 6 000 rows): the
whole scene is **65 `QQuickItem`s**. That number, not a design intention, is
what `view_test::largeDocumentKeepsItemCountSmall` asserts against.

The delegation contract is: the view asks the bridge for `cells()`/`rows()`
whenever the window, the document length or the orientation changes — and after
an edit only for the rows the bridge names.

## 4. Consuming `ChangeSet`s

Every editing call returns a `ChangeSet`. The **bridge** maps it through
`changedRows(...)` and emits `changed(span)`; the view never sees a `ChangeSet`
and never decides what is stale:

```qml
Connections {
    target: root.sheet
    function onChanged(span) { root.patchSpan(span) }      // one row, or all
    function onDocumentChanged() { root.refreshAll() }
    function onFrameChanged(frame) { root.followPlayhead() }
    function onSelectionChanged() { root.selectionInfo = root.sheet.selection() }
}

// patchSpan: re-query only the rows the span names
let fresh = root.sheet.cells(row, 1, root.firstLevel, root.visibleLevels, 2, 1)
```

`CellsChanged` clips to the viewport; `RowsInserted`/`RowsRemoved`/
`LengthChanged`/`LevelsChanged`/`Metadata` set `needsFullReload`, because they
move geometry (a shift changes every row below it). This is deliberate: a
"local edit" must not silently leave stale rows, and the core — not the view —
decides which of the two cases applies.

`SheetEngine::edit` reports `LengthChanged`/`LevelsChanged` only when the
document really changed shape. Before that fix every single-cell write asked
the view to reload the whole sheet; the runtime test caught it because the
`changed` span carried `needsFullReload` for an operation that touched one
row.

## 5. Interaction mapping (QML → bridge → core)

| Gesture | Bridge invokable | Core |
|---|---|---|
| Tap cell | `hitTest(x, y)` → `selectCell(row, level)` | `view::hitTest`, `SelectionState::begin` |
| Drag a cell or the selection | `moveSelection(level, row, insert)` on release | `moveCells(..., insert)` |
| Shift-tap / shift-drag | `extendSelection(row, level)` — never moves | `SelectionState::extendTo` |
| Header tap | `selectRows`, `selectLevel` | selection only |
| Insert / remove frame | `insertFrames`, `removeFrames` | `ops::insertFrames/removeFrames` |
| Copy / cut / paste | `copySelection`, `cutSelection`, `paste(level,row,mode)` | `clipboard::copy/paste` |
| Erase | `eraseSelection`, `setCell(row, level, number)` | `clearFrames`, `setCell` |
| Patterns (reverse, swing, step, each, roll, reframe, stretch, autoexpose, ±step) | `applyPattern(name, arg, arg2)` | the matching `ops::` function |
| Undo / redo | `undo()`, `redo()` | `UndoStack` (never a local reverse) |
| Playhead / play | `setFrame`, `stepFrame`, `setPlayRange`, `togglePlayback`, `stopPlayback` | `PlaybackState`, `advanceFrame` |
| Window query | `cells(...)`, `rows(...)`, `setViewport(...)` | `view::visibleCells/visibleRows` |
| Document | `newDocument`, `saveSheet`, `loadSheet` | `Scene`, `serialiseScene`/`deserialiseScene` |

Properties the QML binds to: `rowCount`, `levelCount`, `frame`, `canUndo`,
`canRedo`, `undoLabel`, `levelNames`, `playing`, `lastError`. Signals it
consumes: `changed(span)`, `documentChanged`, `frameChanged`, `selectionChanged`,
`playingChanged`, `errorOccurred`.

Every mutating invokable goes through `SheetEngine::edit()`, which refuses to
push an empty transaction: a drag that moves nothing cannot pollute the undo
stack, and a rejected operation (locked column, out-of-range row, unknown
drawing number) returns `false`, leaves the document untouched and emits
`errorOccurred` — the error banner in the view shows exactly that, which is what
`view_test::rejectedEditIsReportedInTheUi` asserts.

## 6. Tests: core, bridge and QML runtime

Three executables, all built and run by `ctest`:

| Executable | What it proves |
|---|---|
| `tests/unit/xsheet_engine_test` | the Qt-free engine (15 474 assertions) |
| `tests/qml/controller_test` | the bridge contract: properties and their notifications, selection sync, `ChangeSet` spans, undo/redo, clipboard, drag-move, frame insert/remove, playback timer, error handling, save→reopen→continue, 288 000-drawing document |
| `tests/qml/view_test` | the QML running in a real `QQuickView`: loads and paints (`grabWindow()` non-null at window size), click selects, shift-click extends, a real pointer drag moves an exposure and undo restores it, the playhead scrolls the window, a rejected edit reaches the error banner, and a 576 000-cell document instantiates **65 items** |

The model-level sequence tests remain as the fast path (they run without Qt):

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

## 7. Where the build happens (and why not in the agent sandbox)

The agent sandbox has **no Qt development installation**:

- `qmake`/`qmake6`, `moc`, `qmlscene`: absent.
- Qt 6 headers (`/usr/include/…/qt6`): absent.
- Qt 6 CMake packages (`Qt6Config.cmake`, `Qt6Quick`, `Qt6QuickControls2`): absent.
- The only Qt binaries available are inside the `PySide6-Essentials` 6.12.1
  wheel from PyPI: runtime `.so.6` libraries and QML modules, **no headers and
  no CMake config**, so a C++ Qt application (the required stack) cannot be
  compiled against them. Using PySide6 in Python would contradict ADR-0004
  (application logic in C++).

**The build therefore happens in CI**, which is the only environment with a Qt
SDK. `.github/workflows/xsheet-ci.yml` installs Qt 6.12.1 (`aqt`, arch
`linux_gcc_64`) on `ubuntu-24.04`, configures with CMake+Ninja, builds the core,
the application and both Qt test executables, runs `ctest` with
`QT_QPA_PLATFORM=offscreen` and `QT_QUICK_BACKEND=software`, lints the QML with
the SDK's own `qmllint`, and runs the application with `--smoke-test`.

Method-level QML checking now happens for real: `controller.cpp` is compiled and
the QML binds to it at run time, so a renamed property or signal breaks a test.
The `Koma/Sheet/sheet_bridge.qmltypes` file is kept for IDEs, not as the check.

Findings from the first runtime runs (each was a defect the linter could not
see, fixed in `20f7648..`):

| Defect | Symptom | Fix |
|---|---|---|
| Column/row headers overlaid the first rows | clicks on row 0 were swallowed by the level header; the drag test selected nothing | headers get their own bands above/beside the sheet |
| Two `Connections` blocks for the same target, the older one still using the pre-scroll formula | the playhead scrolled to a row the document does not have | one block, removal of dead handlers |
| `Flickable` stole the grab mid-drag | drags never reached `onReleased`, so a drag silently did nothing | `preventStealing` + `interactive: !pointer.pressed` |
| The playhead scrolled past the last full window | the frame was off-screen at the end of the sheet | target clamped by `contentHeight − height`, measured from the flickable |
| Clipboard survived document replacement | a paste could reference another document's `DrawingId`s | clipboard dropped on `newDocument`/`loadSheet` |
| `SheetEngine::edit` reported `LengthChanged` for every cell write | every single-cell edit forced a full window reload | shape flags reported only when the shape changed |

Structure delivered:

| File | Role |
|---|---|
| `src/ui/qml/main.cpp` | application shell: creates the controller, injects it, loads the QML resource, `--smoke-test` mode |
| `src/ui/qml/controller.{h,cpp}` | the bridge: properties, invokables, signals; every edit through `SheetEngine::edit` |
| `src/ui/qml/XSheetView.qml` | the workspace: toolbar, header bands, virtualised canvas, selection, playhead, drag, error banner |
| `src/ui/CMakeLists.txt` | the `koma_xsheet` target (built only when a Qt SDK is found) |
| `src/ui/qml/Koma/Sheet/{qmldir,sheet_bridge.qmltypes}` | type description of the bridge for IDEs (not the check any more — the build is) |
| `tools/lint-qml.sh` | `qmllint`, fails on any warning; run in CI with the SDK's own binary |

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

## 8. What has been verified, and what has not

**Compiled and executed** (CI runner, Qt 6.12.1, offscreen/software):

- core, bridge, application and both Qt test executables build with the
  repository's warning flags and no Qt warnings of their own;
- `ctest`: `xsheet_engine_test`, `controller_test`, `view_test` — 3/3 green;
- the application window loads the QML resource, injects the bridge, renders a
  frame and exits 0 under `--smoke-test`;
- `qmllint` from the SDK: clean, zero warnings.

**Measured in that environment:** a 576 000-cell document instantiates 65 QML
items (virtualisation holds); a real pointer drag produces `press=1 move=1
dragActive=1 selection=1x5` and then a completed overwrite move.

**Not verified anywhere yet:** GPU/display frame times, touch and stylus
behaviour, any Android build or device run (§9), and `.koma` round-trip — the
container does not exist yet, so persistence is exercised on the standalone
sheet stream (`saveSheet`/`loadSheet`) only.

**Measured in CI on the bridge path** (`controller_test::largeDocumentRendersWindowOnly`,
288 000-drawing document): building the document through `newDocument` 1 743 ms;
one 400-cell `cells()` window **272 µs** (average of 50), 100 windows 26.9 ms.
That is 15× the host's raw core call (17.9 µs) and the difference is the
`QVariantMap`/`QVariantList` marshalling, not the model: nine `QVariant` keys per
cell. It stays inside 2 % of a 60 Hz frame, which is why it is recorded rather
than optimised — a packed array or a `QAbstractListModel` would be the measured
next step if a window ever has to be built twice per frame.

**Measured on the host** (`-O2`, docs 14 §8a): 400-cell core window 17.9 µs, hit
test 0.1 µs, drag-move+undo 1.0 µs. `findDrawingByNumber` is still a linear
scan and was measured rather than assumed: **4.35 µs** per hit on a
5 000-drawing level (2 500 comparisons on average) and **10.3 µs** for an
absent number, against **138 ns** for `findDrawing` by id. Decision: keep the
scan — it is only reached by artist-initiated number lookups, not by the
per-frame path — and revisit with an index if a level above ~2 000 drawings
enters a hot path (paste by number across a large selection is the first
candidate).

## 9. What is still missing

1. **Keyboard and gesture input.** Mouse/touch selection, shift-extend and
   drag-move are wired and tested; the keyboard controller (doc 13 §7a item 12)
   is not, and stylus pressure/eraser is not.
2. **Frame tags and comments** (doc 13 §7a item 14) are neither modelled nor
   shown.
3. **`.koma` container.** Persistence is the standalone sheet stream behind
   `saveSheet`/`loadSheet`; a real document needs the container gate G5, which
   does not exist yet.
4. **Insert-drag destination semantics.** A Ctrl-drag that inserts lands the
   block one row above the drop row, and a *downward* insert-drag shorter than
   the block is a no-op (`ops::moveCells` clamps the insertion point). That is
   the behaviour the runtime test pins; it has **not** been compared with
   OpenToonz, so it is recorded as a question, not as parity. There is no drag
   ghost yet: the cells jump on release.
5. **Registered type instead of injected `var`.** The loader injects the
   controller with `setInitialProperties`, which keeps the QML free of a
   duplicate API description but also means `qmllint` cannot type every call.
   `qmlRegisterType` becomes worthwhile once the module is packaged.
6. **Device qualification.** Frame times, touch latency and an Android build
   need the Android SDK/NDK/JDK and a tablet — none of which exist in either
   environment, so Phase 6 has not started.

Deliberate scope note: none of the above is a new X-sheet feature. They are the
gaps between "runs on a desktop CI runner" and "the tool an animator uses".

## 10. Acceptance report (split, as required)

**Compiled and executed**

- `koma_xsheet` (Qt Quick application), `controller_test`, `view_test`,
  `xsheet_engine_test`: all build with Qt 6.12.1 in CI.
- The application renders a window from `qrc:/XSheetView.qml` with the bridge
  injected and exits 0 under `--smoke-test`.

**Automated tests passed**

- `xsheet_engine_test`: 15 474 assertions, 0 failures (host, ASan/UBSan clean).
- `controller_test`: 7 cases (document load, window queries + clamping, selection
  sync and notifications, change spans, undo/redo, clipboard incl. cross-column
  paste and clipboard-after-document-replacement, drag-move + undo, frame
  insert/remove, playback timer, error handling leaving the document untouched,
  selection clamping after structural edits, save → reopen in a fresh controller
  → continue editing, 288 000-drawing document).
- `view_test`: 8 cases (load + paint + bridge handshake, click selection,
  shift-extend, pointer drag-move with undo, Ctrl-drag insert with the exact
  resulting layout, playhead-driven scrolling, error banner, view destroyed
  under the controller leaving it intact, 576 000-cell virtualisation at 65
  items).
- `qmllint` (SDK 6.12.1): clean.

**Runtime interaction verified**

- Pointer press/move/release on the sheet (real events through the window):
  a tap-then-drag moves one cell (overwrite), Ctrl-drag inserts and shifts the
  rows in between, Shift-tap/drag extends the range without moving, and undo
  reverses each of them. Note the gesture rule this forced: dragging used to
  rubber-band a range and then move it, so a single-cell move was impossible;
  now a press inside the selection (or a plain tap) arms a move and Shift is the
  only way to extend.
- Scrolling: the playhead scrolls the window and the last full window is not
  overshot (`contentY = contentHeight − height`).
- Rendering: `QQuickWindow::grabWindow()` returns a frame of the window size.
- Errors: a rejected operation reaches the banner in the UI.

**Android verified:** nothing. No SDK/NDK/JDK, no device, no emulator.

**Not tested:** GPU/display frame times (offscreen/software backend only),
touch/stylus input, keyboard controller, `.koma` container round-trip, frame
tags, OpenToonz parity (gate G6 has not started).

**Blocked:** Android qualification (toolchain and hardware absent); `.koma`
container (gate G5 not started); device-level performance budgets (doc 14 §9).

## 11. Column management (added after the audit)

The model has always had one column per level, with `Scene::addLevel`/`Scene::removeLevel`,
`Level::name`, `Level::visible` and `Level::locked` — and no interface reached any of it, so
a sheet's column count was whatever the document was created with (docs 23, Part B).

What was added: `SheetController::addLevel(name)` and `removeLevel(index)`, both through
`commitEdit`, so each is **one** history entry — `addLevel` records the new column with its
name, `removeLevel` records the removal, and undo restores the column and the name together.
`removeLevel` refuses, with a message that names the column, while that column still exposes
drawings, and refuses to remove the last column: a sheet always has at least one.

Both are reachable from the sheet toolbar (`addColumnButton`, `removeColumnButton`). Adding
two more buttons to a 44 dp strip risked pushing controls off the window in portrait, so the
left-hand tools now live in a horizontally flickable strip
(`Flickable { id: toolsScroll … }`) that scrolls instead of clipping: a clipped button cannot
be pressed. The right-hand group (frame counter, step, density) stays pinned.

Verified by `view_test::columnManagementIsReachableAndUndoable`, which presses both buttons
through the real QML, asserts the target is at least 44×44 and inside the window, asserts the
single undo step, and asserts that removing a column that holds drawings is refused with a
reason. Still missing from the interface: rename, kind, visibility and lock.
