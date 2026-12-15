# Deliverable F — Implementation plan

**Status:** proposed foundation for implementation. No code in this phase; this is the plan
the code will follow once the design is reviewed.

The plan is organised by **what changes**, not by screen, because the same component appears
in three workspaces. It assumes the two constraints that outrank convenience:

* the Qt-independent core (`doc`, `animation`, `canvas`, `paint`) is not restructured;
* one document, one history, one `.koma` file — nothing here creates a second of anything.

---

## F.1 Component architecture

```
AppWindow (as IllustrationWindow is today)
├── Theme.qml (singleton)                 metrics: dp scale, spacing, touch target, colours
├── Handedness.qml (singleton)            left/right, resolved once, read by every component
├── TopBar.qml                            workspace switch · title · undo/redo/overflow
│   ├── WorkspaceSwitch.qml
│   ├── DocumentMenu.qml                  New / Open / Save / Save as / recent (replaces path field)
│   └── OverflowSheet.qml                 canvas-only, fit, rotate, pages, playback range…
├── CanvasStage.qml                       the canvas, the only always-present region
│   ├── CanvasItem                        unchanged (renders tiles)
│   ├── CanvasInputArea                   extended: gesture routing (F.3)
│   ├── VectorActionBar.qml               contextual, exists today as vectorBar
│   ├── OnionOverlay                      new render path, existing onion computation
│   └── ContextChips.qml                  size / opacity, thumb arc
├── ToolRail.qml                          six tools, 56 dp, side by Handedness
├── PanelHost.qml                         one expanded surface at a time
│   ├── DrawerPanel.qml                   edge, width, drag handle, scrim
│   ├── BottomSheet.qml                   height, drag handle, scrim
│   ├── LayerDrawer.qml                   re-hosted LayerPanel rows
│   ├── BrushSheet.qml                    re-hosted BrushStudio parameters
│   ├── PageManagerSheet.qml              re-hosted page manager
│   └── XSheetSession.qml                 re-hosted, behaviour-changed XSheetView
├── AnimationBar.qml                      only in Animate: prev/play/next · identity · ⋯
│   ├── ScrubRibbon.qml
│   ├── DrawingNav.qml
│   ├── OnionControl.qml
│   └── OverflowSheet.qml                 extend exposure · X-sheet · onion settings · copy · assign
└── StoryboardStrip.qml                   page strip in the thumb arc
```

Nine of these are **re-hosts** of what exists; six are new (`Theme`, `Handedness`,
`DocumentMenu`, `OnionOverlay`, `PanelHost`, `AnimationBar`), and the rest are splits of the
811-line window.

## F.2 Reused without modification

| Component | Reuse |
| --- | --- |
| `core/doc`, `core/animation`, `core/canvas`, `core/paint` | untouched |
| `doc::History`, `anim::hist::Txn` | untouched; every new edit goes through them |
| `SheetController::rows/cells/hitTest/geometry/setViewport` | untouched — the sheet's *model* is already virtualised |
| thumbnail provider, `pageArtworkRevision`, `ThumbnailCache` | untouched; measured at ~0.02 ms per fresh preview |
| `SheetController` playback (`togglePlayback`, timer, `playing`) | untouched, and finally *reached* by a control |
| `ensureAnimationForPage`, `copySelectedDrawing`, `renumberSelectedDrawing`, `assignSelectedDrawing` | untouched, re-homed to touch controls |
| `rememberSheetPosition` / `returnToRememberedPosition` | untouched; now also used to close a sheet session |
| `CanvasInputArea` device separation, palm rejection, counters | kept; extended, not replaced (F.3) |
| unsaved-changes dialog behaviour | kept; becomes the house pattern for refused edits |

## F.3 New C++, and why each is unavoidable

1. **Gesture routing on the canvas.** `CanvasInputArea` today cancels on a second point and
   does nothing else. It must additionally recognise pan, pinch (zoom) and two- and
   three-finger taps, and *emit intent* rather than act: `panRequested(dx,dy)`,
   `zoomRequested(factor, centroid)`, `rotateRequested(angle, centroid)`, `undoTapped()`,
   `redoTapped()`, `strokeCancelled()`. Keeping the recognition in C++ is deliberate — QML
   `PinchHandler` cannot see the tablet events that already flow through this item, and two
   competing gesture systems on one surface is how "the pinch left a line" happens.
2. **Exposure from the drawing surface.** Two invokables over the existing op:
   `CanvasController::extendExposure(level, row, frames)` and the sheet's
   `SheetController::extendHoldTo(level, row, newEnd)`, both calling
   `koma::anim::extendHold(scene, txn, …)`. One function body, two entry points (§D.7).
3. **Automatic drawing creation.** A commit hook in the stroke path: when a stroke ends on
   an empty frame and the workspace is Animate, create the drawing and its page **inside the
   same edit as the stroke** (D.3, I2). This is the one place where a small core addition may
   be needed — see F.4.
4. **Settings.** Handedness, sheet density, onion count: `QSettings`-backed, per user, never
   in the document.
5. **Diagnostics stays.** `InputInspector` moves behind a debug item in the overflow; its
   counters are what makes the input claims reviewable.

## F.4 The one core question, stated rather than assumed

`doc::Edit` carries a `kind` and its payloads (stroke, sheet before/after, page changes —
`EditKind::SheetScene` is used for "Add X-sheet" today). "Draw the first stroke on an empty
frame" is *three* changes in one step: page artwork, exposure, and a new page + drawing.

* If an existing edit can express all three atomically, **no core change at all** and this is
  a controller change.
* If it cannot, the smallest acceptable core addition is a **composite edit** (several edits
  applied and undone as one). That is a change to the history contract, it touches the one
  thing everything else depends on, and it must be reviewed on its own, not smuggled into the
  stroke path.

This is **decision D-7** in the report. Implementation order below assumes the cheaper case
and isolates the expensive one in its own step, so the expensive answer is a day's work
rather than a rewrite.

## F.5 QML-only changes

Everything visual, and all navigation:

* the three workspaces become **one window with one canvas** and three destinations;
* the X-sheet becomes `XSheetSession` over the canvas, not a workspace;
* Storyboard gains a canvas and loses its whole-workspace page list;
* twenty sheet buttons become a compact bar + a selection action bar;
* the renumber field and assign combo become a **drawing action sheet**;
* the 300 px side panel becomes `PanelHost` with a drawer and sheets;
* the animation bar, scrub ribbon and drawing navigation are new QML over existing bridge
  calls;
* the phone and desktop arrangements from §C.7;
* every literal pixel becomes a `Theme` metric.

## F.6 The sheet view work (the known performance problem)

Docs 23 §D.4 measured the stall: 12–22 ms per step, 218 renders, and the cause is one
`Canvas` with `renderStrategy: Canvas.Immediate` repainting the entire viewport on every
step. Three options, in order of preference:

1. **Dirty-rect repaint**: keep one `Canvas`, repaint only the changed rows (the controller
   already computes a `span` in `changed(span)` and the view already tracks `firstRow`;
   the missing piece is clipping the paint to the span plus the playhead's old and new row).
2. **Thin row delegates**: a virtualised `ListView` of row items, each painting one row; more
   objects, but Qt Quick then clips and caches per row.
3. **Leave it and shorten the sheet**: unacceptable — it makes the sheet useless precisely
   when the artist is checking a long scene.

Option 1 is the smallest change that removes the measured cost, and it is verifiable with
the existing benchmark (`sheet_perf_test`) without any new harness. It must be measured
**after** the change, not asserted before it (§E.11).

Also in this step and independent of painting: `flickableDirection` gains horizontal flick,
and `interactive: !pointer.pressed` is replaced by an explicit "a drag from a cell selects,
a drag from the gutter scrolls, and a long-press then drag moves" rule, because today the
sheet body cannot be dragged at all — the press arms a cell gesture and the sheet only moves
when the playhead moves (§A.5).

## F.7 Onion skin on the canvas

`onion_skin.h` already computes neighbour drawings from the exposure. The canvas needs:

* a render pass that draws ghost drawings **under** the live layer, tinted, with a configurable
  count before/after;
* a bounded cache keyed by `(drawingId, revision)`, because a ghost is a whole page render —
  this must not become an unbounded ghost cache;
* a clear failure mode: if a ghost is not ready, draw nothing and do not block the stroke.

This is UI + renderer plumbing; the *semantics* (which drawings are neighbours) stay in the
core, where they are already correct.

## F.8 Implementation order

Each step is independently shippable and each ends with the CI pipeline green.

| # | Step | Touches | Why this order |
| --- | --- | --- | --- |
| 1 | `Theme` + `Handedness` + `TopBar` + `ToolRail` + `CanvasStage` shell | QML only | puts the canvas in the centre with no behaviour change to drawing |
| 2 | Gesture routing (pan/pinch/undo taps/cancel) | `CanvasInputArea` + QML | the single largest usability gap; independent of animation |
| 3 | `PanelHost`: layers drawer, brush sheet, document menu | QML + settings | removes the 300 px column and the path field |
| 4 | `AnimationBar`, scrub ribbon, drawing nav, playback, identity line | QML over bridge | playback and frame/drawing identity appear; nothing new in the core |
| 5 | Automatic drawing creation on first stroke | controller (+ composite edit if needed) | the product rule of the directive; needs step 2's cancellation to be correct first |
| 6 | Exposure: `extendHold` through menu **and** sheet drag | controller + QML | needs step 4 (menu) and step 7 (drag surface) — see note |
| 7 | `XSheetSession`: overlay, densities, touch gestures, dirty-rect repaint | QML + view | the heaviest view work, and it must land before exposure drag |
| 8 | Onion skin on the canvas | renderer plumbing + QML | visible only once drawings are created automatically (step 5) |
| 9 | Phone and desktop arrangements; keyboard accelerators | QML | collapse rules from §C.7, once the components exist |
| 10 | Audit pass: every claim re-measured, docs 23 §D.6 gaps closed or re-filed | — | the phase ends with numbers, not adjectives |

Steps 6 and 7 are ordered together on purpose: the menu door can land before the sheet is
touch-capable, but the drag door cannot, and the acceptance criterion (identical documents
from both doors) only becomes testable when both exist.

## F.9 Risks, and what pays for them

| Risk | Consequence | Mitigation |
| --- | --- | --- |
| Composite edit turns out to need a history change (D-7) | step 5 slips | isolated in its own step; the stroke path can land without auto-creation and the button kept temporarily |
| Gesture routing fights the existing cancel-on-two-fingers behaviour | sporadic cancelled strokes | the cancellation rule is specified (E.7) and the counters in `InputInspector` make regressions visible |
| Sheet repaint fix does not remove the stall | the sheet stays slow | fall back to row delegates (option 2); the benchmark already exists to prove either way |
| Onion ghosts cost more than the stroke | drawing becomes laggy with onion on | bounded cache, ghost drawn only if ready, onion count default 1/1 |
| Touch targets grow the chrome back to 154 px | the directive's central promise fails | `Theme` metrics with a hard budget: persistent chrome ≤ 64 dp top + ≤ 96 dp bottom in Animate, and a test that reads the components' heights |
| Scope creep into the document model | the one thing forbidden by §10 | this plan has exactly one core question (F.4) and it is flagged, not taken |

## F.10 What this plan deliberately does not do

* No engine rebuild, no second document, no second history, no new file format.
* No async thumbnail pipeline: previews are 0.02 ms and the stall is the repaint (docs 23
  §D.4); threads here would add risk for no measured gain.
* No Android build in this phase, and therefore no Android performance claim.
* No cloud, accounts, subscription or production AI.
* No enlarged X-sheet as a desktop port, no oversized timeline, and no permanent panels.
* No `+ Drawing`.
