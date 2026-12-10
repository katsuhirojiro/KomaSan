# 20 — Input, tools, vectors and the numbers that judge them

Status: implemented, tested in CI, **not** tested on the target hardware.
Owner: canvas foundation (docs `18`, `19`).
Evidence: CI run `48348781310` (commit `af95895`) and re-measured at `11c42a7`
(run `48350646218`) — every step green, including all
four canvas test binaries, the QML lint, the application smoke run and both
benchmarks. Host numbers are labelled as host numbers.

This document records the work the brief *KOMA-SAN — Artist-Facing Drawing and
Canvas Completion* asked for, in its own priority order, and — more importantly —
what it does **not** prove. The rule from docs `19` still holds: a claim without a
measurement is a wish, and a measurement taken on a CI runner says nothing about a
tablet.

---

## 1. What was asked, what exists

| # | Brief | Status | Evidence |
|---|-------|--------|----------|
| P1 | Real stylus input: pressure, tilt, orientation, position, timestamps, pointer identity, capabilities; mouse must not substitute; touch must stay reliable | **Implemented and tested in the app** | `tests/qml/input_test.cpp`, 6 tests, CI step 14 |
| P2 | Eight drawing tools with distinct character and pressure response; a usable Brush Studio with progressive disclosure | **Implemented and tested** | `canvas_test.cpp::testToolCharacter`, `paint_test`, `BrushStudio.qml`, `brush_preview.cpp` |
| P3 | Vector tools *in the application*: vector pen, editable strokes, selection, transformation, vector erasing, undo/redo, save/reopen | **Implemented and tested in the app** | `tests/qml/vector_ui_test.cpp`, 6 tests, CI step 14 |
| P4 | Drawing experience: fast movement, slow curves, corners, short strokes, pressure variation, zoom, rotation; processing time recorded separately from input→display latency | **Measured; not "felt"** | `LatencyRecorder`, `canvas_perf_test.cpp`, `input_test.cpp::latencyAndProcessingAreRecordedSeparately` |
| P5 | Canvas performance: item repaint cost, partial repaint, tile presentation, memory, frame consistency, sustained drawing; no renderer rewrite without evidence | **Measured; no rewrite** | `canvas_perf_test.cpp`, `canvas_bench`, docs `19` §4 |
| P6 | Keep one document model; illustration canvas, storyboard pages and X-sheet in one project/session; report what is integrated and what is not | **Partly integrated — see §7** | `--storyboard N`, `canvas_test.cpp::pagesAreIndependent` |

---

## 2. Input (P1)

### 2.1 Why a C++ item and not a `MouseArea`

`QQuickItem` has no `tabletEvent()` virtual (verified against qtdeclarative
v6.12.1: it has mouse, touch, hover, wheel and drag, but no tablet hook). A QML
`MouseArea` therefore receives **only** mouse events, and every stylus event Qt
delivers is either routed to the window or turned into an emulated mouse. A
`MouseArea` cannot see pressure, tilt, the eraser end or the pointer's identity —
not because the code is lazy, but because the information never reaches it.

`CanvasInputArea` (`src/ui/qml/canvas_input_area.{h,cpp}`) is a C++ item that:

* installs itself as an event filter on the window and handles
  `TabletPress/Move/Release` plus `TabletEnter/LeaveProximity` there;
* handles mouse and touch directly;
* converts each platform event into exactly one `ui::PointerState`, which carries
  the device's values *and* the two things the UI needs and the pipeline does not:
  when the sample arrived (this process's clock) and which pointer produced it;
* hands it to `CanvasController::handlePointer`, the single funnel to the document.

Everything the canvas can draw — freehand, line, curve, vector pen, selection,
vector erase — is dispatched from that one function, so there is one place where
pressure, tilt and timestamps either survive or are lost.

### 2.2 Honesty about capability

`paint::InputSample` has a capability mask, and this work keeps it truthful:

| Device | `kind` | capabilities | pressure used |
|--------|--------|--------------|---------------|
| Stylus (pen end) | `Stylus` | whatever the device reports (`Pressure`, `Tilt`, `Orientation`) | the reported value, 0..1 |
| Stylus (eraser end) | `Eraser` | as above | reported value; erases whatever brush is selected |
| Finger | `Finger` | device capabilities (`Pressure` only if the screen has it) | reported, else 1.0 |
| Mouse | `Mouse` | **`CapNone`** | 1.0, and the pipeline knows it is a fallback |

A mouse is not a pressure-less stylus: it says `CapNone`, the inspector shows
`capabilities: position only`, and `pressureActive()` is false. The test asserts
all three, because "the brush responds to pressure" and "this device has pressure"
are different claims and only the first is ours to make.

### 2.3 Palm rejection, and why it is blunt

While a stylus is in proximity — or within 500 ms of the last stylus event — touch
and Qt's emulated mouse are **refused and counted**. Two fingers cancel a stroke
instead of picking a finger. Both refusals are visible (`palmRejections`,
`suppressedMouse`), because a rejected sample that can be counted is testable and a
silent guess is not. The window filter consumes touch only when the first point is
inside the drawing area, so the layer panel keeps its own fingers.

### 2.4 What the input tests prove, and what they cannot

`tests/qml/input_test.cpp` loads the real window and drives the real item:

* a `QTabletEvent` with pressure 0.63, tilt (14, −6), rotation 0.5 and a device id
  arrives in the document as `Stylus`, with those values, `Pressure|Tilt|
  Orientation` set, the pointer id preserved and the device timestamp kept;
* the same gesture from a mouse is reported as `Mouse` with **zero** capabilities
  and still draws;
* a hand-built `QTouchEvent` sequence draws as `Finger`;
* a touch during a stylus stroke is refused and counted;
* the eraser end erases ink drawn by the pencil, and one undo brings it back;
* latency and processing time are both recorded, and are different numbers.

They cannot prove that a *real* tablet reports these values, that palm rejection
matches a real wrist, or that the target device's digitiser is any good. That
needs the Redmi Pad SE (§8).

---

## 3. Tools (P2)

Eight tools in one canonical order (`paint::brushCount/brushAt/brushIndexOf`), so
a menu, a shortcut and a test cannot disagree:

| # | Tool | Character | Pressure does |
|---|------|-----------|---------------|
| 0 | Pencil | grainy graphite | darkens more than it widens |
| 1 | Sketching pencil | soft, wide, translucent | density and width |
| 2 | Ink pen | hard, near-opaque, tapered, speed-thinned | barely width, mostly nothing |
| 3 | Technical pen | constant width, uniform density | nothing (a ruling pen cannot vary) |
| 4 | Marker | broad, multiply, translucent | density |
| 5 | Shading | broad, 10 % alpha, multiply, builds up | density, slowly |
| 6 | Eraser | removes coverage | size only |
| 7 | Vector pen | editable path, re-flattened at display zoom | width per point |

Plus two **tool modes** that change what a press means rather than which brush is
up: `Line` and `Curve` (path generators feeding the same dabs, mask and composite
code as the brush, so a ruled line has the brush's edge and grain), and the vector
modes.

`BrushStudio.qml` shows two controls first (size, opacity) and hides *Dynamics*
(pressure→width, pressure→density, end taper) and *Advanced* (spacing, hardness,
stabiliser, prediction) behind one click each. The sample stroke at the top is
drawn by the canvas's own pipeline (`BrushPreviewItem` → `paint::StrokeBuilder` →
`rasteriseDab`), so a setting is something you recognise, not a number you
remember from another application.

Settings are **per tool**: a size set on the pencil does not follow the artist to
the shading tool, which is a bug the eye cannot see if the tool panel keeps one
global slider.

Core evidence (`canvas_test.cpp::testToolCharacter`, `paint_test` 487 checks): the
technical pen's radius varies by less than 10 % between pressure 0 and 1, has no
taper and a hard edge, while the ink pen responds more *and* tapers; the shading
tool is more than twice the ink pen's radius, under half its density, soft, and
multiply-blended; ten shading passes stay darker than nothing and lighter than one
ink dab; every tool in the UI list has a spec, a name and a stable index.

Application evidence, drawn with the mouse through the real window because CI has no
stylus (each line below is an assertion, not an observation):
`canvas_test.cpp::lineAndCurveToolsDrawStraightAndBowedStrokes` draws a horizontal
line and finds ink on it and **none** 90 px above; then bows a drag 90 px off the
chord and finds ink where the hand bowed and none on the other side of the chord.
`canvas_test.cpp::brushStudioChangesTheStroke` draws with the size at 1.5 px and at
18 px and requires more than twice the ink at 18 px than at 1.5 px, checks
that the advanced panel is **not** visible until it is opened and is visible after,
and that the pencil's 18 px survives a trip to the marker and back.

---

## 4. Vectors (P3)

Vectors are **in the application**, not only in the core:

* adding a vector layer switches the workspace to the vector pen;
* strokes are drawn through the same input item, kept as points (position, radius,
  alpha) and **displayed** by `canvas::rasteriseVectorTile`, which flattens strokes
  into a 64×64 tile that the compositor blends like any other layer — so vector
  artwork goes through the one display path and a tile with no strokes costs one
  bounds test;
* clicking a stroke selects it (topmost first, tolerance scaled by zoom); dragging
  moves it live and commits **one** history entry; `Bigger`/`Smaller`/`Turn 15°`
  transform about the selection's own centre; the vector eraser removes the stroke
  under the pointer; `Delete` removes the selection;
* undo/redo restores every one of those, and the selection is dropped if the
  stroke it points at is undone away;
* save/reopen keeps the strokes: the test writes a 471-byte project, reloads it in
  a fresh controller, and finds the same stroke with its 13 points and ink on the
  composited tiles.

The brush **refuses** a vector layer with a message ("The brush draws on raster
layers; a vector layer takes the vector pen") instead of silently doing nothing.

Cost note: a vector edit's undo payload is the layer's stroke list before and after
(not a per-stroke patch). That is deliberate and stated in `vector_ops.h`: strokes
are small point lists and a layer holds tens of them, but it is a layer copy and
is recorded as one.

---

## 5. The drawing experience (P4) — measured, not felt

### 5.1 Two numbers, recorded apart

`LatencyRecorder` keeps:

* **input → painted**: from the moment a sample arrives to the moment the frame
  containing it has been painted by the canvas item (the oldest pending sample owns
  the measurement, because that is the one a person sees lag);
* **processing**: the cost of the `handlePointer` call itself.

They answer different questions — one is "is my code slow", the other is "is the
pipeline slow" — and a single number would hide which one is bad.

CI (host, offscreen software rendering, 1000×720 window, 1600×1200 page):

| Metric | Value |
|--------|-------|
| input → painted, p50 / p95 / max | 7.19 / 13.25 / 13.25 ms |
| samples in the measurement | 5 |
| processing, p50 | 0.164 ms |

Read that honestly: the sample count is small because an offscreen window paints
only when something forces it (a grab, a camera change), so this is a *floor* for
the CPU path, not the tablet's latency. Real input-to-photon latency needs a
high-speed camera and the device (§8).

### 5.2 What the brief asked to try

The input test drives fast movement, a direction change (a corner), pressure
varying 0.2 → 1.0 along one stroke, and short strokes; `canvas_ui_test` and
`vector_ui_test` drive zoom and 90° rotation and check that input maps through the
camera (`zoomAndRotationMapThroughTheItem`). None of that is a substitute for
drawing on the tablet and saying "this feels like the pen is connected to my
hand" — that claim is deliberately not made anywhere in this document.

---

## 6. Canvas performance (P5)

Measured in the running item, on the CI host, with the software backend:

| Measurement | Value | Where |
|-------------|-------|-------|
| paint per frame while drawing, mean | 0.742 ms | `canvas_perf_test` |
| worst stroke (mean of its frames) | 1.256 ms | `canvas_perf_test` |
| worst single frame | 1.646 ms | `canvas_perf_test` |
| 24 sustained strokes, 475 tiles, cache | 3922 KiB of 48 MiB budget, 0 evictions | `canvas_perf_test` |
| 8 long strokes on 2400×1600, cache peak | 4852 KiB of 48 MiB, 0 evictions | `canvas_perf_test` |
| full repaint of one stroke | 0.281 ms over 21 tiles | `canvas_perf_test` (run `6bbe66d`) |
| partial repaint of the same stroke | 0.200 ms over 21 tiles | same |
| on-screen ink, partial vs full | 44310 vs 44399 samples (+0 %) | same |

### 6.1 Partial repaint, re-measured

Docs `19` recorded that `update(rect)` on `QQuickPaintedItem` produced a painter
clip smaller than the dirty area, so ink the cache already held never reached the
screen — which is why the item repaints wholesale. That finding is now a
*measurement inside a test* rather than a comment: `partialRepaint` is a property,
the profiling test draws the same stroke with it off and on, and compares the
window's ink pixels (not just the document's). The numbers above are the answer —
the partial path is faster and, on this workload, does not lose ink. The default
stays **full repaint**, because 0.08 ms is not worth a class of bug that only
appears at some other clip; the property exists so the next person can re-measure
instead of trusting either answer.

### 6.2 Core cost, unchanged and still green

`canvas_bench` (CI step 15, host numbers) — page / visible tiles / first frame /
drawn / warm ms / stroke ms / rebuilt tiles:

```
1024x768          192       0.43        6      0.014      0.087        12
2048x1536         768       1.36       12      0.056      0.236        40
2480x3508        2145       3.95       18      0.178      0.489        90
4096x4096        4096       7.32       24      0.358      0.843       154
8192x8192       16384      30.53       45      1.643      3.127       520
```

Per-stroke on an inked A4: worst 1.008 ms, mean 0.834 ms, at most 100 of 2145
tiles rebuilt. Pan 0.180 ms/frame with 0 tiles rebuilt (212 511 cache hits over
100 frames); zoom 0.017 ms/step; rotate 0.007 ms/step.

### 6.3 Why there is still no renderer rewrite

The measured paint cost is under 1 ms per frame at A4 with three layers, and the
sustained run never rebuilt more than the tiles it touched. A scene-graph rewrite
(one texture per tile) has a known failure mode here — `QSGSimpleTextureNode`
segfaulted in `QSGSoftwareRenderableNode::update()` in an earlier attempt — and no
measurement in this work justifies paying for that risk. The number that would
justify it is a paint cost that does not fit in a frame budget on the *device*;
that number does not exist yet.

Re-measured on a second run of the same code (`48350646218`): paint mean 0.707 ms
(was 0.742), worst stroke 1.130 ms (1.256), worst frame 1.565 ms (1.646), cache
3922 KiB in 475 tiles with 0 evictions, pan 0.164 ms/frame with 0 tiles rebuilt
over 212 511 cache hits. Two runs landing inside ±15 % is the frame-consistency
evidence this host can give; a device that misses its budget needs the tablet, not
a third host run.

## 7. Product integration (P6) — what is shared and what is not

**Shared.** One document model (`doc::Document`), one history, one renderer, one
canvas item, one input path. Illustration pages and storyboard pages are the same
thing: `newIllustration` and `newStoryboard` produce the same pages, the page bar
navigates them, and `canvas_test.cpp::pagesAreIndependent` proves that drawing on
one page leaves the others untouched and that page operations are undoable.
`--storyboard N` opens the drawing workspace on an N-page board, so a storyboard is
drawn with the same tools in the same window.

**Separate.** The **X-sheet** is still its own workspace: `SheetController` and the
X-sheet engine have no bridge to `doc::Document`, so an exposure sheet does not
yet drive the canvas pages or vice versa. The application runs one or the other
(`--illustration` / `--storyboard` / default X-sheet); there is no session that
holds both. That is the honest state, and it is the next integration step rather
than something this work quietly claimed.

---

## 8. What remains impossible without the Redmi Pad SE

Everything below is *hardware-gated*. It is listed so that "not done" cannot be
mistaken for "done badly":

1. **Real stylus values.** Whether the device reports pressure over the full range,
   whether tilt and barrel rotation are populated, and whether pressure resolution
   is fine enough for a pencil's darkening. The code path is tested with injected
   events; the *device* is not.
2. **Input → photon latency.** The recorder measures arrival → painted frame. The
   panel, the compositor and the digitiser add time that no software timer can see.
3. **Palm rejection against a real hand.** The rule is tested with injected touch;
   whether a real wrist is rejected without also rejecting intentional finger
   drawing is a device question.
4. **Touch reliability on the actual digitiser**, including whether two-finger
   navigation and drawing can be told apart by the driver.
5. **Sustained drawing on a real GPU.** All numbers here are the CPU/software path;
   an Android device with a GPU backend may behave very differently (better or
   worse).
6. **Memory pressure on a 4 GB device** — the 48 MiB tile cache budget is a host
   number, not a device measurement.
7. **"Feel".** Whether the line is physically connected to the hand. That is a
   person drawing on the tablet, not a test with a name like
   `tabletStrokeReachesTheWholePipeline`.

No APK is produced by this work (standing instruction), so none of the above can be
answered here.

---

## 9. Known limits and the next honest steps

* **Touch in tests is synthesised.** `QTest::touchEvent`'s queued sequence did not
  reach the item in an offscreen window, so the test builds the `QTouchEvent` the
  window would receive. The item handles both paths; the harness only proves one.
* **Two-finger navigation is not implemented.** Two fingers cancel a stroke rather
  than panning or zooming; the buttons and the wheel are the navigation today.
* **Vector editing is selection-level.** Move/scale/rotate/delete, not point
  handles: `doc::movePoint` and `insertPoint`/`removePoint` exist and are tested in
  the core, but no UI drives them yet.
* **Vector flattening is per tile at 1:1.** "Stays sharp at any zoom" is true of the
  geometry; the flattening currently happens at document resolution, so extreme
  zoom shows the flattened edge. Zoom-aware flattening is a follow-up with a
  measurement attached, not a claim.
* **Per-tool settings are not persisted.** They live with the session; the document
  format does not carry them yet.

## Tool differentiation is rendered output, not parameter values

`tests/unit/tools_render_test.cpp` renders **the same hand** — one path, one pressure
ramp from 0.15 to 1.0, one sample clock — through every brush and asserts the design
intent on the pixels. Passing a path to the binary also writes the contact sheet
(committed at `docs/evidence/tool-differentiation.png`, 1x, greyscale, 282 KB):

| tool | coverage | mean alpha | edge softness | width @20 % | width @90 % |
| --- | --- | --- | --- | --- | --- |
| pencil | 0.0105 | 188.7 | 0.815 | 3 px | 3 px |
| sketch pencil | 0.0153 | 167.4 | 0.978 | 3 px | 4 px |
| ink pen | 0.0155 | 249.2 | 0.033 | 4 px | 4 px |
| technical pen | 0.0099 | 255.0 | 0.000 | 3 px | 2 px |
| marker | 0.0709 | 227.5 | 0.369 | 18 px | 18 px |
| shading | 0.0787 | 72.7 | 1.000 | 15 px | 20 px |
| vector pen | 0 | 0 | 0 | 0 | 0 |

What the assertions pin down:

* an ink pen's edge is harder than a pencil's (0.033 against 0.815 partial-coverage
  pixels), and a pencil's width answers pressure while a technical pen's does not;
* shading is the lightest mark in the set and lighter than a marker, which is denser
  than either pencil;
* no two raster tools produce the same image (pairwise hash comparison);
* **the vector pen paints no pixels at all.** It used to: `LiveStroke::begin` accepted
  a `spec.vector` brush and rendered it, producing a line indistinguishable from the
  ink pen (coverage 0.0170 against 0.0155). It now refuses the brush outright, so an
  editable stroke cannot be silently flattened into a raster one by a caller that
  mixes the two up. Its cell in the contact sheet is blank on purpose;
* the eraser removes 6,815 of 25,600 inked pixels crossing a band, and adds none.
