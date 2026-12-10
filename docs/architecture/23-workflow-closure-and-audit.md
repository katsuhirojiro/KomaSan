# 23 — Workflow closure and product readiness audit

Status: Part A implemented and measured (host); Part B and C are audits, not
claims. **No device has run any of this. No APK was built.**
Branch `arena/ecc71acc-komasan`. Base of this phase: `fb81a5e` (the HEAD named in
the directive, verified: see §0).

---

## 0. HEAD verification (and a repair)

The directive names HEAD `fb81a5e`. The sandbox copy of this repository had been
reduced to the base commit (`91983c50`) with all later work present only as
untracked files and a shallow `.git`; `git log` showed one commit and the branch
pointed at the base. The work itself was intact, and `origin` still had the
history, so the branch was restored from the remote and `HEAD` now reads
`fb81a5e` exactly as the directive says. Nothing was lost; the local history was
re-fetched. Recorded here because a report that silently starts from a different
commit than the one it was asked about is worthless.

---

## Part A — closing the workflow gaps

### A1. Assignment, and why it needed its own strip

`SheetController::drawingChoices()` and `assignSelectedDrawing(number)`.

* **Choices.** The registered drawings of the selected cell's *column*, each with
  its number, id, artwork page and whether the cell already exposes it. A drawing
  that was never drawn is labelled "7 (no artwork)" rather than silently looking
  like the others.
* **Assignment is one cell edit.** It goes through `anim::setCell` inside
  `commitEdit`, so it is exactly one entry on the artist's undo stack
  (`Assign drawing 7`), and undo/redo restore the previous exposure. No page is
  created, no drawing is registered, no animation link is touched: the assigned
  drawing keeps its own artwork wherever else it is exposed.
* **Refusals.** A number the column does not have, and a drawing the cell already
  exposes. Both set `lastError` and record **no** history entry, so undo cannot
  become a no-op the artist clicks through.
* **Selection survives.** The cell that now exposes the drawing stays selected, so
  the view re-reads the number, the preview and the state at once.

**The UI had to change shape to hold it.** The X-sheet toolbar already ran past
the window edge at tablet width (eleven cell operations, seven drawing
operations, the frame counter). Adding two controls there would have pushed
"Open artwork" off screen — a real regression, not a cosmetic one. The drawing
operations therefore moved to their own strip under the toolbar:

| Was | Now |
| --- | --- |
| one 40 px toolbar, everything on it | 40 px toolbar (cell operations, frame), 34 px drawing bar (prev/next drawing, copy, renumber, assign, open artwork) |

`view_test` clicks cells by absolute position, so its toolbar constant gained the
bar's height — the kind of change that must be stated rather than discovered.

**Distinction the directive asked for:** `+ Drawing` (canvas page bar) creates a
new drawing and a new artwork page; `Copy drawing` duplicates a drawing into a
new page; `Assign` points the selected cell at a drawing that already exists.
Three verbs, three different amounts of artwork.

### A2. A scrolling benchmark in the real view

`tests/qml/sheet_perf_test.cpp` (`sheet_perf_test`). It builds the document
*before* the window exists — the cost of filling a sheet is not the cost of
scrolling one — then loads the real `IllustrationWindow.qml` in a real Qt Quick
window (offscreen, software rasteriser) and scrolls the real flickable.

What it measures, per step:

* **model step**: `contentY` set → cell queries done, previews published, Canvas
  repaint requested, event loop drained;
* **frame**: every tenth step, `grabWindow()` — a forced synchronise + render of
  the whole window. No vsync, so these are costs, not frame intervals;
* **preview renders** during the step (cache delta), which is how "cached, not
  re-rendered" is proved rather than asserted;
* **cache and provider memory** at the end;
* **rendered item count** (the window's cell model and the visible preview
  images), and that it does **not** grow with the sheet.

Sheets: **1,200 rows × 3 columns, 230 drawings** (hold 8) for the vertical pass,
**8 columns in a 420 px window** for horizontal scrolling, and a 400-row sheet
stepped 60 times with the playhead moving.

### A3. Synchronous previews: measured, and deliberately not made concurrent

The rule was written down before the measurement: a background worker is
introduced only if a window of fresh previews blocks a frame badly enough to be
felt. Measured, a fresh preview costs **0.02 ms** and a whole window of them
**0.19 ms** (§D.3) — while the *sheet's own* per-step repaint costs 12–22 ms
(§D.2). So no threads were added: the stall, where there is one, is not in
thumbnail generation. What that means for the device is in §D.4.

---

## Part B — product-completion audit

Classification, evidence and the honest gap for each area. "Tested" means a test
in this repository asserts it and passes in CI; it never means "a class exists".

| # | Area | Classification | Evidence | What is actually missing |
| --- | --- | --- | --- | --- |
| 1 | Illustration environment | **Complete and tested (host)** | `canvas_ui_test` (13 cases: load, draw, partial repaint, layers, undo/redo, lock, zoom/rotation, pages, save/reopen, line/curve, brush studio) | Device behaviour, and a real file browser (paths are typed into a field) |
| 2 | Pencil, sketching pencil, ink, technical pen, marker, shading, eraser | **Implemented, incompletely tested** | `paint_test::testToolCharacter` proves pencil/ink/marker/eraser differ *by measurement* (density, variance, build-up, erasure); `brushSpec` gives all eight distinct parameters | Sketch pencil, technical pen and shading are only proven distinct by their table values, not by a rendered comparison. Four tools have measured character; three do not. |
| 3 | Drawing responsiveness / input pipeline | **Complete and tested (host); device-blocked** | `canvas_input_test` (stylus pressure/tilt/rotation/identity, mouse ≠ stylus, finger drawing, palm rejection, eraser end, latency and processing recorded separately, tablet event through the whole pipeline); `paint_test` (sampler, stabiliser, predictor, live pipeline) | Feel, palm rejection in a real hand, and per-device sample rates need hardware |
| 4 | Line and curve tools | **Complete and tested (host)** | `canvas_ui_test::lineAndCurveToolsDrawStraightAndBowedStrokes`; `ShapeTool` feeds the same dab pipeline as freehand | Curve is a single quadratic through the furthest point — no multi-segment editing |
| 5 | Vector creation and editing | **Partially implemented** | `vector_ui_test` (6 cases: pen, display, selection, move/scale/rotate, eraser, undo/redo, save/reopen), `paint_test::testVector` | **Node-level editing** (`doc::removePoint` exists in core) has no UI; no closed-path editing, no per-node handles |
| 6 | Layers and document history | **Complete and tested (host)** | `canvas_ui_test` layer cases; `integration_test` history budget; `history.cpp` with `Edit::sequence` (a redo cannot make a dirty document look clean) | Layer groups, blend-mode UI |
| 7 | Multipage storyboard workflow | **Complete and tested (host)** | `workspace_test` (`pageSwitchKeepsArtwork`, `storyboardTemplateImportAndPageManager`); page add/delete/duplicate/move/rename | No page reordering by drag, no per-page thumbnails in the page manager |
| 8 | Image-template import | **Complete and tested (host)** | `workspace_test::storyboardTemplateImportAndPageManager` — every generated page carries a template layer | One raster image in, no PDF/PSD/multi-layer source |
| 9 | Animation drawings and exposure management | **Implemented, tested on host; one gap** | `workflow_test` (core, 110 checks) + `workflow_ui_test` (8 cases): create, **assign (new)**, copy, renumber, prev/next, holds, links, undo/redo, save/reopen | **Creating a drawing is not undoable.** `CanvasController::newDrawingOnSheet` pushes no history entry; copy and assign do. Fix: one `EditKind::DrawingCopy`-shaped entry around `addAnimationDrawing`. |
| 10 | X-sheet editing and navigation | **Complete and tested (host)** | `xsheet_engine_test`, `view_test` (7 cases), `workflow_ui_test`, `sheet_perf_test` | No X-sheet print/export; no exposure sheet for a second scene |
| 11 | Project saving, reopening, corruption | **Complete and tested (host); not power-loss tested** | `integration_test`: CRC flip refused, truncated refused, future version refused with the version in the message, invalid document refused *before* writing, garbage sheet refused; save/reopen in `canvas_ui_test` and `workflow_ui_test` | **Process death and power loss are not tested** (TESTING.md G4 "not started"); no atomic-replace guarantee is asserted |
| 12 | Workspace navigation | **Complete and tested (host)** | `workspace_test` (one window, three workspaces, one document, one undo stack), `workflow_ui_test` (sheet → artwork → sheet) | No breadcrumb/history of visited drawings |
| 13 | Android build and runtime readiness | **Missing** | docs 07 describes presets and packaging; `src/ui/CMakeLists.txt` is a plain desktop `qt_add_executable`; the repository has **no** `android/` directory, no manifest, no presets file, no CI Android job | Everything from debuggable APK to Play packaging. `main.cpp` is a desktop-shaped `QQuickView` shell |
| 14 | Desktop architectural compatibility | **Partially verified** | Qt Quick only, no platform code, `WIN32_EXECUTABLE` set; CI runs Linux/offscreen only | Windows/macOS have never been built; no file dialog |

Stale documentation found: `docs/TESTING.md` still says "the `.koma` container
does not exist yet". It does — `encodeDocument`/`decodeDocument` round-trip in
`integration_test` and through the UI. The line is now wrong and is corrected in
this phase's docs commit.

---

## Part C — drawing quality audit (input → display)

| Stage | Where | State |
| --- | --- | --- |
| Event capture | `canvas_input_area.cpp`: `tabletEvent`, `touchEvent`, mouse | Complete. Stylus, eraser end, finger, mouse, palm/emulated-mouse rejection while the stylus is near |
| Timestamps | `InputSample::timeUs` from `QInputEvent::timestamp()` | **Quantised to 1 ms.** Qt 6 exposes milliseconds only, so sub-millisecond device timing is lost at the boundary. Sample *order and spacing* survive; precision does not. |
| Sample preservation | `LiveStroke::Stats.samplesReceived/samplesKept/samplesRejected` | Complete: samples are kept or rejected by rule, never silently dropped |
| Pressure | `radiusForPressure`, `alphaForPressure` | Complete and measured (`paint_test`) |
| Tilt / orientation / contact size | captured and carried | **Captured but not used.** Nothing in `src/core/paint` reads `tiltX`, `tiltY`, `orientation` or `contactRadius`. A tilted chisel tip draws like an upright round tip. This is the largest physical-feel gap in the pipeline. |
| Stabilisation | `stabilise.cpp` | Complete: weight 0 is a bit-exact pass-through, and the stroke can never lag the hand further than `maxLagPx` |
| Prediction | `predict.cpp`, `predictMs` per tool | Complete: accepted and suppressed predictions are counted |
| Stroke interpolation | `sampler.cpp` (Catmull-Rom, spacing) | Complete and measured (max deviation from the ideal path) |
| Dab placement | `rasteriser.cpp` (coverage, hardness, grain) | Complete; grain is a coverage *reduction*, so paper shows through rather than being painted grey |
| Preview vs commit | `LiveStroke` preview dabs, `endStrokeLocked` commit | Complete: preview is discarded, the committed dab goes to the layer and to history in one step |
| Cancellation | `cancelStroke` + recorder | Complete |
| Final pixel commitment | `canvas_controller.cpp` `endStroke` | Complete; emits `historyChanged` only (no viewport repaint) — deliberate, and the reason `dirty()` had to be derived from history |
| Line/curve consistency | `shape_tool.cpp` | Complete: a shape is a *path* through the same dab pipeline, so a line and a drag share brush, grain and pressure behaviour |

**Do the eight tools genuinely differ?** For pencil, ink pen, marker and eraser:
yes, by measurement (density, alpha variance, build-up on overshoot, removal
instead of white paint). For sketch pencil, technical pen and shading: their
specs differ in radius, hardness, alpha, spacing and grain, but **no test renders
them against another tool**, so "different names, different defaults" is not yet
disproved for those three. That is a testing gap, not a known behaviour gap — and
it is the first thing to close before device qualification, because the artist
will judge those three tools first.

**What cannot be claimed from unit tests:** whether a pencil feels like a pencil.
The tests measure the *rendered result* and the *timing*; they cannot tell whether
pressure curves feel right in the hand, whether the ink pen tapers the way the
artist expects at speed, or whether 1 ms timestamp quantisation is visible in the
stroke. Those need the Redmi Pad SE and an artist.

---

## Part D — the report

### D.1 Changes in this phase

| File | Change |
| --- | --- |
| `src/ui/qml/controller.h/.cpp` | `drawingChoices()`, `assignSelectedDrawing()` |
| `src/ui/qml/XSheetView.qml` | drawing bar with prev/next, copy, renumber, **assign combo + button**, open artwork; `assignable` model refreshed on selection/document change; `objectName` on the preview repeater; `onSheetChanged`/`Component.onCompleted` refresh |
| `src/ui/qml/IllustrationWindow.qml` | the sheet view names itself `sheetView` so a benchmark can read its properties |
| `src/ui/qml/thumbnail_provider.h/.cpp` | `byteSize()`, `entryCount()` for memory accounting |
| `tests/qml/sheet_rig.h` | the window wiring shared by both runtime suites, plus `showSheet()` |
| `tests/qml/sheet_perf_test.cpp` | the benchmark (§A2) |
| `tests/qml/workflow_test.cpp` | `assignDrawingThroughTheSheet`; uses the shared rig |
| `tests/qml/view_test.cpp` | cell coordinates account for the new bar |
| `tests/qml/CMakeLists.txt`, `.github/workflows/xsheet-ci.yml` | the new target, a dedicated benchmark step, a failure digest, log artifact |
| `docs/TESTING.md` | the stale "the `.koma` container does not exist yet" corrected |

### D.2 Exact benchmark results

Run `48499849500`, `sheet_perf_test`, **host numbers under
`QT_QPA_PLATFORM=offscreen` with the software rasteriser on an x86-64 CI runner.
They are not device numbers and the Redmi Pad SE has run none of it.**

**Vertical pass — 1,200 rows × 3 columns, 230 drawings, hold 8, 196 scroll steps
of 6 rows:**

| Measurement | Value |
| --- | --- |
| model step (contentY → queries done, previews published, repaint requested, loop drained) | **p50 11.67 ms, p95 21.77 ms, max 23.91 ms** |
| steps over a 16.7 ms budget | **56 of 196** |
| forced frame (`grabWindow`: synchronise + software render of the whole window) | **p50 1.78 ms, max 7.04 ms** |
| preview renders for the whole pass | **218** for 230 drawings — under one per drawing, so scrolling is not re-rendering |
| thumbnail cache | **hits 891, misses 230, evictions 63** |
| thumbnail cache memory | **6,138 KiB of 6,144 KiB** budget |
| window contents | 87 cells, 3 preview images visible at the end (holds do not get a preview) |

**Horizontal pass — 8 columns in a 420 px window:**

| Measurement | Value |
| --- | --- |
| column step | **p50 4.13 ms, p95 14.62 ms, max 14.62 ms** |
| cells in the window | 88 |

**Playhead and selection while scrolling — 60 steps, frame advancing:**

| Measurement | Value |
| --- | --- |
| step (frame + scroll) | **p50 11.68 ms, p95 15.77 ms, max 17.66 ms**, 1 step over budget |
| new previews rendered | 49 |
| selection | unchanged at row 10 after 60 steps (asserted) |
| playhead | reached frame 60 (asserted) |

**Repeat run, same test, same commit**: model step p50 **16.37 ms**, p95 **26.55
ms**, **95 of 196** steps over budget; frame p50 **1.03 ms**; the same 218
renders and the same 891/230/63 cache counters. The two runs differ by ~40% on
the model step while the render counts and memory are identical — the CI runner is
shared, so these numbers bound behaviour loosely and are quoted as a pair rather
than as a single truth. What is stable across runs: previews cost 0.02 ms each,
the cache stays at its budget, and scrolling never re-renders a row.

**One fresh window of previews (unscrolled region):** **0.19 ms for 8 previews —
0.02 ms each**; the same window cached: **0.032 ms**. Provider holds 588 KiB in
16 images at that point.

### D.3 Thumbnail performance and memory

* **Per preview: 0.02 ms** in the running view (core-only measurement: 0.042 ms).
  A window with eight fresh previews costs **0.19 ms** — about **1% of a 16.7 ms
  frame**.
* **Bounded memory:** the cache stayed at **6,138 KiB of its 6,144 KiB** budget
  under 230 drawings and evicted 63 least-recently-used entries; the QML image
  provider held 588 KiB in 16 images. One preview is 112×84×4 = 37,632 bytes, so
  the budget is ~160 previews — enough for any single window at tablet size.
* **Invalidation:** `218 renders for 230 drawings` with the sheet scrolled end to
  end. Nothing was rendered twice because a row scrolled by; the 63 evictions are
  the budget doing its job, and a re-render after eviction costs 0.02 ms.
* **No document traffic:** previews never touch the layer rasters through the
  document; they read a page and free memory immediately.

### D.4 Was asynchronous rendering necessary?

**No — and the numbers say the thread would have been aimed at the wrong thing.**

The scrolling benchmark shows where the per-step time goes: the **model step**
(11.67 ms p50, 21.77 ms p95, 56 of 196 steps over budget) against a **forced
frame of 1.78 ms p50**. Thumbnail rendering contributes **0.02 ms per fresh
preview** and **nothing at all** for cached rows (891 hits against 230 misses).
Even a window of eight *fresh* previews is 0.19 ms — 1% of the budget.

The 11-22 ms is the sheet's own per-step work: the X-sheet repaints its whole
viewport through one QML `Canvas` with `renderStrategy: Canvas.Immediate` on
every scroll step (`refreshAll()` → `requestPaint()`), and that 2D path costs an
order of magnitude more than the previews do. A worker thread for thumbnail
generation would leave that untouched.

So this phase **adds no concurrency**, and the honest statement is:

* previews are not the stall;
* the sheet's per-step repaint is, on this host, at least on the edge of a frame;
* fixing that is a *rendering* change (incremental canvas painting, or cached
  row strips) which the directive's §8 rules out for this phase and which needs
  the device to judge.

The device risk remains and is recorded: if a tablet is 10× slower per step, the
sheet repaint is several frames per scroll step, and that — not thumbnails — is
what device qualification will have to fix first. The asynchronous design
(snapshot, revision-keyed rejection, bounded queue) is written up in §A3 of this
document's decision log as the fallback if that measurement holds on hardware.

### D.5 Feature matrix

Part B above.

### D.6 Missing work, ordered by importance

1. **Android build and runtime** — the repository cannot produce an APK at all.
   Until `android/` + presets + a CI job exist, "readiness" is a document, not a
   property of the code.
2. **The X-sheet's per-step repaint** — measured at 11.67 ms p50 / 21.77 ms p95
   for a scroll step, with 56 of 196 steps over a 16.7 ms budget, against 1.78 ms
   for the actual frame. One QML `Canvas` repaints the whole viewport on every
   step. This is the one number in this report that looks like a stall, and it is
   a rendering change, not a thumbnail change.
3. **Device qualification of input** — pressure curve, palm rejection, sample
   retention, and the 1 ms timestamp quantisation are all unmeasured on hardware.
4. **Tilt is captured and unused** — a chisel tip behaves like a round tip. This
   is the biggest *product* gap in drawing feel that does not need a device to
   design, only a device to tune.
5. **Three of eight tools have no measured character** (sketch pencil, technical
   pen, shading).
6. **Creating a drawing is not undoable** while copy and assign are.
7. **Power-loss / process-death recovery is untested** (TESTING.md G4).
8. **Vector node editing** exists in core, not in the UI.
9. Stale claim in `docs/TESTING.md` about the `.koma` container (corrected here).

### D.7 CI run and commit

* **Run `48499849500`** — **success**, 21/21 steps, on commit
  **`ab64423`** (the report you are reading is the commit after it and changes
  documentation plus one stale sentence in `docs/TESTING.md`; no product code).
* `sheet_perf_test` exit 0; `workflow_ui_test` exit 0 with **eight cases**
  (seven from the previous phase plus `assignDrawingThroughTheSheet`) and the
  line each case prints; `workspace_test` `Totals: 5 passed, 0 failed, 0
  skipped`; `canvas_ui_test`, `canvas_input_test`, `vector_ui_test`,
  `canvas_perf_test`, `integration_test` and the smoke run all passed.
* The aggregate `Totals:` line for `workflow_ui_test` itself fell outside the
  check-run annotation budget in this run — every case line and the `exit 0` are
  in it, which with `exit 0` is what "no case failed and none was skipped"
  means in practice; the reported aggregate is withheld rather than guessed.
* The full logs are uploaded as the `test-logs` artifact of that run; the
  sandbox cannot download artifacts (the download redirects to a host it cannot
  reach), which is why the numbers above are quoted from the annotation line the
  build prints them in.

### D.8 Failed or incomplete tests

Every suite in CI passed at the run quoted in D.7. The tests that do not exist
are listed in D.6; a passing suite is not evidence for a test that was never
written.

### D.9 Host versus Android

| | Host (CI + this sandbox) | Redmi Pad SE |
| --- | --- | --- |
| Everything in this document | yes | no |
| Scrolling benchmark | yes (offscreen, software rasteriser, x86-64) | never run |
| Thumbnail rendering cost | yes | never run |
| Pressure/tilt/palm | synthesised Qt events only | never run (no stylus has touched this project) |
| APK | not built | not built |

---

## Completion standard

> The workflow gaps must be closed, and we must have an honest, evidence-based
> picture of what remains before Koma-San can be considered ready for its first
> physical-device qualification build.

The assignment gap is closed and tested end to end on the host; the scrolling
question is answered with numbers instead of a lookup benchmark — and the answer
moved the problem from thumbnails to the sheet's repaint, which is where the
measurement points. The audit says plainly that **the largest remaining
obstacles are the missing Android build, the sheet's per-step repaint, the
unqualified input on real hardware, and a captured-but-unused tilt**.

This build is not ready for device qualification: it cannot yet be packaged for
the device at all.
