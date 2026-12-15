# Deliverable A — Audit of the current user interface

**Status:** proposed foundation for implementation. This document describes the tree at
`fafd0c7` on `arena/ecc71acc-komasan`, not an earlier report of it.

Everything below was read out of the repository in this session. Where a statement is a
judgement rather than an observation it says so. No screen was photographed: there is no
device build in this sandbox, and the numbers quoted are declarations in the source.

---

## A.1 What the tree actually contains

| File | Lines | Role |
| --- | --- | --- |
| `src/ui/qml/IllustrationWindow.qml` | 811 | the only window: three workspaces, canvas, side panel, page bar, dialogs |
| `src/ui/qml/XSheetView.qml` | 721 | the sheet: two 74 px operation strips, a 28 px header, one `Canvas`, one `MouseArea` |
| `src/ui/qml/BrushStudio.qml` | 208 | eleven sliders and a preview — a desktop inspector |
| `src/ui/qml/LayerPanel.qml` | 176 | layer rows |
| `src/ui/qml/InputInspector.qml` | 145 | live pointer diagnostics (kind, pressure, tilt, capability mask, counters) |
| `src/ui/qml/canvas_input_area.cpp/.h` | — | the only real input path: stylus, eraser, finger, mouse, palm rejection |
| `src/ui/qml/canvas_controller.cpp/.h` | 1 700+ | presentation-to-core bridge: tools, strokes, zoom, pages, undo, drawings |
| `src/ui/qml/workspace_bridge.cpp/.h` | — | selected drawing ↔ open artwork, sheet ↔ canvas |
| `src/ui/qml/main.cpp` | — | `QQuickView`, `qrc:` source, a fixed `resize(1400, 900)` |

**One window. One document. One history.** That is the strongest thing the current tree has,
and the whole target design keeps it.

## A.2 Screens and navigation as they exist

`IllustrationWindow.qml` is a single `ColumnLayout` of always-present bars with three
mutually exclusive bodies selected by `visible: root.workspace === n`:

```
workspace bar   38 px   Illustration | Storyboard | Animate + file path field + Save/Open/New + dirty dot
toolbar         44 px   brush combo + six tool-mode buttons + Undo/Redo + zoom −/+/Fit/Rotate
canvas row      ↑       canvas (min 240 px)  +  side panel 300 px (max 340)
artwork banner  34 px   only while a drawing is open: "◂ Back to X-sheet"
page bar        38 px   < > + page label + Page/Dup/Delete + status line
```

* **Illustration** is the only workspace with a drawing surface.
* **Storyboard** (`workspace === 1`) is a `ListView` of pages plus a 260 px column of
  buttons, a template path `TextField` and a `SpinBox`. It has **no canvas**: it is a page
  manager, not a place where a storyboard is drawn. That is a gap, not a design choice
  recorded anywhere.
* **Animate** (`workspace === 2`) is a 42 px strip (`+ Drawing`, `Selected:`, `X-sheet of …`,
  `Open artwork ▸`) above `XSheetView`, which adds its own 40 px strip, 34 px strip and
  28 px level header.

So on this tree the artwork is reached *through* the sheet (`Open artwork`) or by switching
workspace; the sheet is a **workspace**, and it is where animation begins. Both of those
are reversed by the target design (§C).

Vertical chrome before the canvas on a 900 px window: 38 + 44 = 82 px in Illustration,
plus 38 px of page bar below it and a 300 px panel that never hides. The canvas gets
roughly 1 100 × 620 in the default window — the largest element on screen, and the one the
target design is built around, but not the only thing competing for the edges.

## A.3 Controls inventory (counted, not estimated)

* **Twenty** buttons on the sheet's two strips: `Undo, Redo, Insert, Remove, Copy, Cut,
  Paste, Erase, Reverse, Swing` on the first; `◀ Drawing, Drawing ▶, Copy drawing`,
  a renumber field + button, an assign combo + button, `Open artwork ▸` on the second;
  plus `◀`/`▶` frame stepping at the right edge.
* `IllustrationWindow.qml`: three workspace buttons, a path `TextField`, `Save/Open/New`,
  a brush `ComboBox`, six tool-mode buttons, `Undo/Redo`, `−`/`+`/`Fit`/`Rotate`, eight
  vector-transform buttons in a floating bar, page `</>/+Page/Dup Page/-Page`, five page
  manager buttons and two move-page buttons, import field + spin box + import button,
  `+ Drawing`, `Open artwork ▸`, `Back to X-sheet`, and the save dialog's three buttons.
* Controls are themed individually (`color: "#1b1e24"`, `"#101216"`, `"#e0a24a"`, …):
  there is **no theme singleton, no spacing scale, no metrics module**. Every size in the
  UI is a literal pixel value.

## A.4 Touch and stylus behaviour that exists

`CanvasInputArea` is the one part of the tree built for a pen, and it is good:

* separate identity for stylus, eraser end, finger and mouse, carried into
  `paint::InputSample`; a mouse carries **no** capability bits rather than pressure 1.0;
* pressure, tilt, rotation and device capabilities are captured and exposed (`lastTiltX`,
  `lastOrientation`, `lastCapabilities`, counters);
* palm rejection: while a stylus is in proximity **or within 500 ms** of the last stylus
  event, touch and emulated mouse are refused and **counted** (`m_palmRejections`,
  `m_suppressedMouse`) — explainable and testable, exactly the right shape;
* a touch that begins outside the drawing area is not consumed (`if (!inside && !m_touchActive) return false`),
  so panels keep their own presses;
* **two fingers during a stroke cancels the stroke** (`handleTouch`, `points.size() > 1` →
  `cancelInput()`), which is an unadvertised cancel gesture;
* `mouseUngrabEvent` cancels a half-open stroke.

What does **not** exist:

* **no pinch, pan or rotate gesture.** `grep` for `Wheel`, `Pinch` or a two-finger
  transform finds nothing; zoom is four buttons plus `rotateBy(90)`, and the canvas centre
  is the only anchor (`zoomAt(w/2, h/2, …)`);
* **no gesture layer in QML at all**: four `MouseArea`s and **zero** `TapHandler`,
  `DragHandler` or `PinchHandler` in the whole UI;
* **no long-press anywhere**, no drag handles, no swipe between workspaces, no undo
  gesture, no stroke-cancel affordance, no edge-swipe back;
* **no touch-target system**: sheet rows are **24 px** (`rowHeight`), buttons 28–44 px,
  level header 28 px — below every comfortable-target figure on a tablet;
* **no DPI awareness**: no `Screen.pixelDensity`, no device-pixel-ratio handling, no
  density units. The same 24 px row is a different physical size on every device.

## A.5 Sheet behaviour that exists — and the parts that are wrong for touch

Present and working (from `XSheetView.qml` and `controller.cpp`): virtualised rows and
levels driven by `firstRow`/`firstLevel`, a preview `Repeater` fed by the thumbnail
provider, playhead auto-follow (`followPlayhead`), onion tint per row (`onionDistance`),
shift-extends-range, press-inside-selection arms a move, Ctrl-drag inserts instead of
overwriting, `Flickable` vertical flick.

Wrong for a tablet, in order of severity:

1. **One `Canvas` repaints the whole viewport on every step** (`renderStrategy: Canvas.Immediate`),
   which the previous phase measured at 12–22 ms of the 16.7 ms budget (docs 23 §D.4).
2. `flickableDirection: Flickable.VerticalFlick` — horizontal sheet scrolling is not a
   gesture; `contentX` exists but nothing flicks it.
3. `interactive: !pointer.pressed` plus a `MouseArea` with `preventStealing: true` that
   fills the flickable: **the sheet body cannot be scrolled by dragging at all**, with any
   pointer. The row-number header is a passive `Column`, so it does not scroll either.
   Today the sheet moves only because `followPlayhead()` moves it. On a tablet, dragging the
   sheet is the first thing an artist will try, and it will select cells instead.
4. No long-press range selection; range comes from Shift, a keyboard modifier.
5. No drag-to-extend exposure: a drag *moves* a selection. Extending a hold is not
   expressible by gesture.
6. The sheet is a workspace, so opening it costs the canvas; there is no way to keep a
   drawing visible while checking the sheet.

## A.6 Animation flow that exists (and the identity confusions it leaves)

* Entering Animate calls `ensureAnimationForPage()`, which is **undoable** (`EditKind::SheetScene`,
  label `"Add X-sheet"`). Good: entering a workspace is a document edit, and it is one.
* Creating a drawing requires the **`+ Drawing` button** → `newDrawingOnSheet(0)`. It
  creates a drawing, an artwork page, and pushes **no history edit**, so it cannot be
  undone. It also never touches the canvas: the artist must then find the cell and press
  `Open artwork ▸`.
* `Assign` (`assignSelectedDrawing()` + combo) and `Copy drawing` are two more verbs for
  what the engine treats as one relation. `+ Drawing`, `Copy drawing`, `Assign` are three
  different buttons for "make a cell point at a drawing".
* Frame stepping (`stepFrame`) and drawing stepping (`selectPreviousDrawing`) are both
  present, and both live in the sheet — the canvas workspace has neither.
* **Onion skin is a sheet colouring only.** `onionDistance` tints rows and provider images;
  the canvas composes one drawing. An animator on the drawing surface cannot see the
  previous drawing, which is the single most used animation check.
* **Playback exists in the bridge and is unreachable from the UI.** `SheetController` has
  `playing`, a `QTimer`, `togglePlayback()` and `stopPlayback()` (covered by
  `tests/qml/controller_test.cpp`), and **no QML file calls any of them**: `grep` for
  `togglePlayback` inside `src/ui/qml/*.qml` returns zero. The feature is finished
  underneath and absent on top. Playback is a persistent control in the target design
  because it is the cheapest large win available — it needs a button, a bar and a timer
  that already runs.

## A.7 Error and conflict surfaces

* `reportError(...)` strings in the controller (`"This page is a drawing an X-sheet uses; remove the exposure…"`,
  `"A document keeps at least one page"`, `"Nothing to undo"`), surfaced as a status line
  or a 24 px banner in the sheet. They are honest and specific — they are kept.
* Destructive sheet operations (Remove, Erase) have no confirmation and no preview of what
  will be removed; they are undoable, which is the better trade, but only if undo is
  reachable at that moment.
* The only modal is the unsaved-changes dialog (`Save / Discard / Cancel`), with
  `closePolicy: Popup.NoAutoClose` and a save that keeps the dialog open on failure. This
  is exactly the behaviour the target design needs elsewhere; it is the model to copy.

## A.8 Reusable, as-is

| Element | Why keep it |
| --- | --- |
| `CanvasInputArea` pointer identity, capabilities, palm rejection, counters | the device separation the design depends on already exists and is correct |
| `CanvasController` history integration (`undoLabel`, `dirty`, `stateRevision`) | one history, labelled; nothing new is needed under it |
| `SheetController` virtualised `rows()` / `cells()` + hit test | the sheet model is already windowed; only the view needs replacing |
| thumbnail provider + `pageArtworkRevision` | bounded cache with a measured cost (~0.02 ms per preview) |
| `WorkspaceBridge` | selected drawing / open artwork without controllers knowing each other |
| unsaved-changes dialog | the house pattern for a blocking decision |
| `dirtyLabel` (a dot, not a sentence) | the restrained state vocabulary the design keeps |

## A.9 To replace

1. **Workspace bar as the top-level navigation.** Replaced by three destinations with the
   canvas always present, and the X-sheet as an overlay rather than a workspace.
2. **Storyboard-as-page-manager.** A board has to be drawn on; the manager becomes an
   overlay (wireframe `storyboard.png`).
3. **`+ Drawing`.** Replaced by automatic creation on the first stroke (flow D-1).
4. **The 20-button sheet strips.** Replaced by a compact bar plus a selection action bar.
5. **Renumber `TextField` and assign `ComboBox`.** Desktop idioms; they become a drawing
   action sheet.
6. **The permanent 300 px side panel.** Becomes a drawer and a sheet.
7. **The single 44 px toolbar with a brush combo, six tool modes and every view command.**
   Split into a persistent minimum, a contextual row, and an overflow.
8. **The typed file path `TextField`.** Replaced by a document menu; a text field is not a
   touch control and a path is not a document name.
9. **`BrushStudio` as a monolith.** Keep the parameter set and the bindings; re-home eleven
   sliders into "size/opacity now, everything else behind one row".
10. **Every literal pixel.** Replaced by a scale in one place, so phone/tablet/desktop are
    arrangements of the same components rather than three UIs.

## A.10 What the tree does not have and this design must not pretend it has

* **No Android target**: `src/ui/CMakeLists.txt` uses `qt_add_executable` and links Qt;
  there is no QML module target, no package metadata, no deployment step. Docs 23 §D.6
  records this as the first ordered gap, and it is still true.
* No measured latency, on any device. Nothing in this design phase claims one.
* No palm rejection claim beyond "refused and counted on the events we receive" — the
  hardware decides the rest.
* No playback *control* (the mechanism exists — see A.6), no export of animation, no phone
  layout, no desktop keyboard map beyond the text fields.

## A.11 Conclusion of the audit

The core and the input layer are ahead of the interface. The interface is a **desktop
inspector wrapped around a good canvas**: permanent panels, three tools-in-a-combo,
modifier-based selection, pixel literals, a sheet that must be entered rather than glanced
at, and a drawing creation flow that starts with a button instead of a stroke.

The target design therefore does not need a new engine. It needs a **navigation and control
architecture**: one canvas, minimal persistent chrome, contextual panels that appear where
the hand already is, and an X-sheet that can be summoned over the drawing and dismissed.
Deliverables C–F are that architecture; §F states what is QML-only and what needs the
bridge.
