# 30 — The input path, and why the interface did not respond

**Status:** root cause fixed; runtime tests added and passing on the host build. **No
physical-device measurement has been taken yet** — §6 lists exactly what is still
unverified, and nothing in this document claims otherwise.

---

## 1. The symptom

On the Redmi Pad SE, after opening Illustration, the application "is heavily unresponsive
and buttons frequently do not respond". The inspector in the app agreed with the artist:
`pressure: 0.00` for a finger, `input→paint 0.0 ms`, `process: 0.05 ms`. A screen that
looks correct, with controls that do not act when touched.

## 2. The cause

`CanvasInputArea` installed an event filter on the **window** and consumed every
`TouchBegin/TouchUpdate/TouchEnd` and every tablet event whose point fell inside the
canvas rectangle:

```cpp
// before — canvas_input_area.cpp
bool CanvasInputArea::eventFilter(QObject* watched, QEvent* event) {
    if (watched != window()) return ...;
    if (event->type() == QEvent::TouchBegin || ...) {
        ...
        return true;              // consumed, for the whole window
    }
}
```

An event filter on a `QWindow` runs **before Qt Quick hit-tests the scene**. Every touch
inside the canvas rectangle therefore belonged to `CanvasInputArea` — including the touches
that were aimed at a panel, a pill, a slider or a sheet drawn *above* the canvas. Those
items are above the input area in z-order and are drawn on top of it, so the interface
looked entirely correct while a finger landing on any of them was silently turned into a
stroke sample or discarded.

That is the whole defect. Everything else in this document is a cost that made it worse.

### 2.1 The costs around it

| Cost | Where | Effect |
| --- | --- | --- |
| Any second finger cancelled the stroke and was counted as a palm | `handleTouch`: `points.size() > 1 → cancelInput()` | Pinch, two-finger pan and rotate **did not exist**. Navigation was impossible; every attempt produced a cancelled stroke and a re-fit camera |
| The canvas re-uploaded every visible tile per sample | `canvas_item.cpp`: `update()` on every `canvasDirty`, `SmoothPixmapTransform` always on | GUI-thread cost proportional to page size, per pointer sample, at 106–120 samples/s |
| `pointerStatsChanged` emitted per sample | `CanvasController::handlePointer` | Every binding on the inspector and the overlay re-evaluated per sample, on the drawing thread |
| Two clocks | `deliver()` stamps `arrivalUs`; the controller measures on `m_clock` | The latency figure was arithmetically meaningless (and showed `0.0 ms`) |
| Header overflow | two 44 px rows of pills + a 300 px studio + a 120 px inspector | The page received roughly 36 % of the window; Undo/Redo and the zoom pills were rendered *under* the side panel |

## 3. The fix

### 3.1 Input is routed by the scene, not by a filter

`CanvasInputArea` now receives touch and mouse the way every Qt Quick item does: Qt Quick
hit-tests the scene and delivers to the topmost item that accepts the event. The window
filter remains **only** for stylus samples, and **always returns `false`**:

```cpp
case QEvent::TabletPress:
case QEvent::TabletMove:
case QEvent::TabletRelease:
    noteTablet(static_cast<QTabletEvent*>(event));
    return false;  // observed, never consumed
```

The stylus needs the filter because `QQuickItem` has no `tabletEvent()`; the stroke itself
is built from the mouse event Qt derives from the same sample, with pressure and tilt
filled in from the observed tablet event and declared honestly in the capability mask
(`CapNone` for a mouse — a mouse is not a stylus at pressure `1.0`).

Consequences, by design:

* A control above the canvas receives its own press, because the canvas never sees it.
* A stroke can only begin inside `inputArea`, which fills the canvas and nothing else.
* A two-finger gesture that begins on a panel is a panel gesture, not a canvas one.

### 3.2 Two fingers navigate

`handleTouch` now treats two points as navigation, in this order: pan by the centroid,
zoom about it, rotate by the twist. The stroke a first finger began is cancelled first, so
a pinch never leaves a mark — and **cancelling no longer re-fits the camera**, which is what
used to make every pinch snap the view back to zoom-to-fit:

```
// canvas_controller.cpp, Cancel branch
// The camera is *not* re-fitted here. It used to be, and it was wrong: the camera
// frames the page, a cancelled stroke never changed the page ...
```

### 3.3 The canvas stops paying for what the eye cannot see during a stroke

`CanvasController` publishes `drawingActive` (press → release). While it is true,
`CanvasItem::paint` drops `SmoothPixmapTransform`: bilinear filtering of 200–400 tiles per
sample is invisible under a moving pen tip and is not free on a GUI thread. It is restored
on release.

`pointerStatsChanged` is coalesced to one emission per frame (16 ms) with phase changes
always immediate, so a 120 Hz stylus no longer re-evaluates QML bindings 120 times a second.

### 3.4 The interface gives the pages back

Two 44 px rows of pills became one 40 px row (workspaces, document identity, brush, size,
opacity, layers, menu) and one 38 px row (history, camera, file verbs). The brush ComboBox
and the six mode pills that duplicated the tool rail were removed — the rail already names
every brush and every mode. The side panel became an **overlay** over the canvas, closed by
default and opened by Layers; the input inspector became a diagnostic that is off unless
asked for. Overlays (vector bar, layer sheet, X-sheet, page manager, side panel) each eat
the taps that land on them, so a finger resting on a panel cannot draw underneath it.

The visual language of these surfaces is superseded by docs/design/08 — the *layout*
decisions above are the ones that stay: the panel covers, it does not consume; the rail is
a tool, not a fixture; the canvas is the workspace.

## 4. What the tests now prove

New suite: `tests/qml/touch_test.cpp` (`touch_ui_test`), a real Qt Quick window, a real
touch device, real events — not screenshots, and not a host micro-benchmark standing in for
an interaction.

| Test | What it drives | What it asserts |
| --- | --- | --- |
| `theCanvasGetsTheWholeWidthUntilAPanelIsAskedFor` | opens Illustration, taps Layers | the panel starts closed; the canvas area holds ≥ 1060 of 1200 px with the panel open *and* closed; the panel is anchored to the canvas edge |
| `aFingerTouchOnEveryControlActsOnThatControl` | a real touchscreen press and release on each header control | `pressed` becomes true and false again, the control's own action happens (workspace changes, panel opens/closes, handedness flips), and `inputArea.samplesDelivered` is unchanged |
| `noControlIsCoveredBySomethingInvisible` | walks the scene graph from the window's content item | for sixteen named controls, the deepest visible item under the control's centre is the control or inside it — the structural form of "nothing invisible is lying on top of it" |
| `aTouchOnTheCanvasDrawsAndNothingElseMoves` | press, six moves, release in the middle of the page | the input area received samples, the stroke reached the document (`canUndo`), and it was classified as a finger |
| `aPanelOverTheCanvasSwallowsTheTouch` | opens the panel, presses and drags *on the panel* | zero samples delivered to the canvas, no stroke committed |
| `aDialogTakesTheWholeScreen` | draws a stroke, asks to close, then presses and drags on the canvas under the question | the dialog is visible, zero samples are delivered to the canvas, and the dialog is not answered by the touch |
| `twoFingersZoomAndLeaveNoMark` | two touch points, five spread steps, release | zoom increases by more than 20 %, no samples reach the drawing path, nothing is committed to history |
| `aStrokeIsCheapEnoughToRepeat` | 200 samples through the whole input path | prints ms/sample and fails above 8 ms/sample through the window |

The first two are the regression test for the defect: **they fail against the old
filter**, because a touch aimed at a control never reached it.

## 5. Measurements

| Quantity | Where measured | Value |
| --- | --- | --- |
| Per-sample cost through the whole input path (window → item → controller → document) | host build, `touch_ui_test` | printed in the test log; asserted < 8 ms/sample |
| Repaint cost per sample | host build, `canvas_perf_test` | unchanged benchmark, see its log |
| Latency, frame rate, stall duration **on the device** | — | **not measured** (see §6) |

The `input→paint` figure in the inspector is still not evidence: the render thread reports
paint time without notifying QML, so the readout stays at `0.0 ms`. It is left visible
because the other fields (kind, pressure, capabilities, sample counts) are real, and it is
labelled as outstanding here rather than quoted as a number.

## 6. Outstanding on the physical device

Nothing below has been verified on hardware. The APK is built and downloadable; the list is
the work that remains, and every row is `not tested`.

| # | Test | Expected result |
| --- | --- | --- |
| 1 | Open Illustration from the project browser | canvas appears within 1 s; no stall on entry |
| 2 | Tap every header control once | every tap acts; none needs a second touch |
| 3 | Draw with a finger | stroke follows the finger without visible lag |
| 4 | Draw with the stylus (if available) | pressure/tilt reported in the inspector; width varies |
| 5 | Two-finger pinch zoom | zoom follows the fingers; no stroke left behind |
| 6 | Two-finger twist | page rotates; no stroke left behind |
| 7 | Two-finger drag | page pans |
| 8 | Palm resting on the canvas while drawing | palm refused (counted), stroke uninterrupted |
| 9 | Open Layers, tap a layer, close the panel | all three act; no stroke under the panel |
| 10 | Open Brush Studio, change a slider, draw | the change reaches the stroke |
| 11 | Undo / redo while the panel is open | history acts; no stroke |
| 12 | Switch Illustration → Storyboard → Animate | no stall; the drawing survives the switch |
| 13 | Storyboard: page strip next/prev, page manager | navigation acts |
| 14 | Animate: frame step, play, X-sheet extend/insert | the defined workflow behaves as specified |
| 15 | Measure frame pacing while drawing across a full page at fit zoom | recorded, not inferred |

## 7. What is not fixed

* **The X-sheet and page-manager overlays are full-screen**; their internal hit regions are
  correct now, but their composition is part of the visual redesign (docs/design/08 §4.3).
* **The inspector still cannot show `input→paint`.** The right fix is to have
  `CanvasItem::notePaint` notify the controller on the GUI thread through a queued
  connection; it is deliberately not done here because it changes a diagnostic path that
  no acceptance criterion depends on, and a fake number was the worse defect.
* **The header described in §3.4 is a layout fix, not the final identity.** Its colours,
  type and control geometry are replaced by the design system; the geometry — 40 px row,
  56 px rail, overlay panel — is what that system specifies.

---

## 8. The four defects this round found, and the test that now holds each one

CI was green for a build; the interface was still wrong in four places, and every one
of them was found by reading a failing runtime test rather than a screenshot.

| # | Defect | Why it hid | Now held by |
| --- | --- | --- | --- |
| 1 | **Brush Studio opened inside a closed panel.** `Advanced` set its own flag on an item nobody could see, so the advanced sliders never appeared. | The panel is an overlay that starts closed by design; a control inside it can be "correct" and invisible at the same time. | The panel's `visible` follows `sidePanelOpen || brushStudio.advancedOpen`, and `CanvasTest::brushStudioChangesTheStroke` asserts the section is visible *and* that 18 px lays more ink than 1.5 px. |
| 2 | **`touch_ui_test` measured a window that never loaded.** The suite never registered `CanvasItem`/`CanvasInputArea`/`BrushPreviewItem`, so `import Koma 1.0` failed and `rig.open()` returned false. | An unregistered type fails at load, not at compile: the suite "ran", found nothing, and reported the first assertion instead of the cause. | `initTestCase` registers the three types; every case begins with `QVERIFY(rig.open(...))`. |
| 3 | **A pinch drew with its second finger.** The item counted `event->points()` to decide "two fingers", but a test harness — and some platform back ends — send one finger per event, so the count was always one. | On a device that packs both fingers into one event the same code looks correct; the bug only appears where events are unpacked. | The item now tracks the fingers that are down (`m_fingers`, with last positions); `TouchTest::twoFingersZoomAndLeaveNoMark` asserts zoom increases and **zero** samples are delivered. A lifted pinch finger keeps panning and cannot become a pen until every finger is up. |
| 4 | **Qt's synthesized mouse press was accepted as a second stroke.** Every touch produces a derived mouse event for items that only speak mouse; the canvas speaks touch. | A single finger hides it: the derived press starts a stroke the real release then ends. It takes two fingers, or one finger and a gesture, to see the double stroke. | `mousePressEvent` refuses `Qt::MouseEventSynthesizedByQt`, and a press that arrives while a stroke is open cancels it instead of leaking an unterminated stroke into the document. |

A fifth finding is about the tests rather than the product, and is worth writing down
because it produced two false failures: the ink band in
`CanvasTest::brushStudioChangesTheStroke` ran under the open inspector, and the empty
band already contains about 2100 dark samples of page edge. Both are now measured on
the drawing surface and **against the empty band**, so the assertion compares a stroke
to the same stroke's absence rather than to the furniture around it.

### The modal question is modal

`aDialogTakesTheWholeScreen` proves the property the unsaved-changes prompt depends on:
a `Popup { modal: true }` installs a modal item over the window, so a finger that lands
on the canvas behind the question delivers no sample and does not answer it. No extra
guard MouseArea was needed — the guard would have been a second invisible overlay over
the canvas, which is the class of fix this document exists to argue against.
