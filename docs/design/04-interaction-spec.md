# Deliverable E — Interaction specification

**Status:** proposed foundation for implementation. Normative where it says **must**, and
explicitly open where it says *decision*.

---

## E.1 Five input channels, and what each may do

The audit's best asset is that the input layer already separates devices
(`src/ui/qml/canvas_input_area.cpp`). The specification keeps that separation and adds the
rule that each channel has one job:

| Channel | Produces | May | May not |
| --- | --- | --- | --- |
| **stylus** | `PointerKind::Stylus` with pressure, tilt, rotation as reported | draw, erase with the inverted end, hover (proximity only) | pan, zoom, or open a panel; a stylus is a pen, not a finger |
| **eraser end** | `PointerKind::Eraser` | erase, whatever tool is up | be ignored because "the eraser tool is not selected" |
| **finger** | `PointerKind::Finger`, pressure only if the device reports it | draw **if no stylus has been seen** in this session; otherwise navigate and operate UI; always operate UI controls and panels | draw over a resting palm; start a stroke while a stylus is in proximity (that is a palm, and it is counted as one) |
| **multi-touch** | 2+ points | pan, zoom, rotate, undo/redo taps, cancel a stroke | ever draw; ever edit the document |
| **UI** | presses on controls | everything the control says | reach through to the canvas underneath |

**Rule E-0 (the one-finger rule).** One finger or one stylus draws. Nothing else does.
This is the principle the references get right (B.1 §1) and the reason a canvas can be
trusted.

**Rule E-0b (the stylus rule).** As soon as a stylus is in proximity, finger input stops
being ink until `palmRejectionTimeout` (500 ms, already implemented) has elapsed since the
last stylus sample. A finger cannot steal the pen's canvas while the pen is near it.

## E.2 Gesture vocabulary

Every gesture is also a button (principle B.1 §4); the button may be one level down.

| Gesture | Where | Effect | Also available as |
| --- | --- | --- | --- |
| one-finger / stylus drag | canvas | draw | — |
| **two-finger drag** | canvas | pan | nothing (pan is a gesture; the overview *Fit* button restores framing) |
| **pinch** | canvas | zoom, anchored at the gesture's centroid | `−` / `+` / `Fit` in the overflow |
| **two-finger rotate** | canvas | rotate the view in 15° steps while two fingers turn | `Rotate 90°` in the overflow (*decision D-4*) |
| **two-finger tap** | canvas | undo | undo button (top bar) |
| **three-finger tap** | canvas | redo | redo button |
| **second finger during a stroke** | canvas | **cancel the stroke in progress**, no document change | nothing — this is the panic gesture, it must have no button equivalent |
| **one-finger drag** | animation bar | scrub frames | prev / next |
| **one-finger drag horizontally** | sheet cells | scroll rows and columns | scroll bars (mouse only) |
| **long-press** | sheet cell | start a range | tap then extend |
| **drag on the selection edge** | sheet | move the selection | cut + paste |
| **drag on an exposure's lower edge** | sheet | **extend the hold** (D.7) | `⋯ → Extend exposure…` (D.6) |
| **drag on a panel handle** | canvas edge | open the drawer, or slide it in | tap the handle |
| **drag down on the sheet header** | sheet | close the sheet | `Done` |
| **drag up on the brush chip** | canvas | open brush settings | tap the chip |
| long-press on a layer row | layers drawer | reorder (drag) | overflow → Move up/down |
| **back** (system) | any | close the topmost surface: sheet → panel → nothing | the surface's `Done` |

Not adopted: edge swipes to open drawers (they collide with canvas panning and with system
navigation), four-finger tap for a hidden canvas-only mode (replaced by an explicit item in
the overflow), radial menus (B.3).

## E.3 Stylus specifics

* **Pressure** drives width and/or density per the brush's dynamics; this already exists in
  `BrushStudio` and the paint pipeline.
* **Tilt** is a brush parameter, `tiltWidth`, and it changes the *shape* of the mark and
  not its weight: the dab becomes an ellipse laid along `atan2(tiltY, tiltX)` with
  `stretch = 1 + tiltWidth·2·clamp(degrees/60, 0, 1)`, and coverage is measured in the
  dab's own space at constant area, so leaning the pen over narrows the mark across the
  lean and lengthens it along it. Sketching pencil (0.90), shading (0.75), marker (0.60)
  and pencil (0.30) declare it; ink, technical pen, vector pen and eraser are round nibs
  with `tiltWidth = 0` and render **byte-identically** with or without tilt (the round
  path is taken whenever `stretch ≤ 1.0001`). Devices that report no tilt are unaffected.
  `paint_test` renders the same path upright, leaned along and leaned across and asserts
  the band heights, the differing images, and the exact identity of the round-nib tools.
* **Rotation (barrel orientation)** is captured and unused, same rule.
* **Hover** is used only for palm rejection. No hover preview in this phase.
* **Eraser end** erases regardless of the selected tool, with the eraser tool's size and
  opacity if one is configured, otherwise the current tool's size.
* **Barrel button** (decision D-5) is proposed as "temporary eraser while held" — the
  platform most artists expect — but it depends on hardware reporting it, and the spec does
  not require it.
* **No device claim**: pressure range, palm-rejection quality and stroke latency are
  hardware-dependent and **nothing in this document asserts a measurement**. The claim the
  product may make is "the stylus channel is separated and counted", which is verifiable
  from the counters already exposed by `InputInspector`.

## E.4 Panels, navigation and the three tiers

| Tier | Contents | Behaviour |
| --- | --- | --- |
| **persistent** | undo, redo, current tool, essential navigation (workspace switch, prev/next frame, scrub, playback in Animate) | always visible; never scrolls away; never more than the top bar + one bottom bar |
| **contextual** | brush properties, layer operations, exposure operations, vector properties, selection actions | appears next to the thing it acts on, in a sheet or a small bar, only while relevant |
| **expanded** | full layers, full brush settings, full X-sheet, page manager | summoned over the canvas, full attention, dismissed with `Done`/back |

Rules:

1. A contextual surface **must not move the page**: no reflow, no rescale, no scroll reset.
2. An expanded surface **must restore** the exact frame, drawing, zoom and scroll it covered.
3. At most **one** expanded surface at a time; opening another closes the first.
4. A surface that is open when its target disappears (the drawing is deleted) closes itself
   and says why in one notice line.
5. Nothing in the persistent tier may be a menu. Everything persistent is one tap.
6. Nothing in the persistent tier may be smaller than 48 dp or closer than 8 dp to another
   target.

## E.5 Selection, and which surface owns it

* **Canvas selection** — vector strokes only today (`Select`, tool mode 4) with the
  floating transform bar. Kept as is; the bar moves into the contextual tier (bottom,
  above the animation bar, or top of the canvas depending on the hand).
* **Sheet selection** — a rectangle of cells (exists). Long-press extends on touch; tap
  selects a cell; drag on the edge moves; the selection is *the subject* of Insert, Remove,
  Copy, Paste, Erase, and Extend.
* **Drawing selection** — the drawing under the playhead in the selected column. It is what
  `Copy drawing`, `Renumber`, `Assign` and `Open artwork` act on. It is shown in the
  identity line, always, because it is invisible otherwise.
* **Ownership rule**: a selection belongs to the surface that made it. Leaving the surface
  keeps the selection (it is cheap and often wanted) but no control on another surface acts
  on it. Closing the sheet does not clear the range; opening it again shows the range and
  says so once.

## E.6 Undo / redo

* **One history.** `doc::History` stays the only stack; the sheet's edits and the canvas's
  edits are the same stack, already true today.
* **Every document edit is labelled** (`undoLabel`) and the label is used in three places:
  the undo button's accessible name, the notice after undo ("Undid *Extend exposure*"), and
  the two-finger-tap feedback line. Silence after an undo is the failure mode the references
  avoid and this spec requires.
* **Undoable**: stroke, shape, vector edit, sheet insert/remove/move/copy/paste/erase/
  pattern, **extend exposure**, **first-stroke drawing creation**, copy drawing, renumber,
  assign, add/remove page, add X-sheet, storyboard import.
* **Not undoable, by design**: playhead moves, scroll, zoom, rotation, panel open/close,
  tool choice, brush size, handedness, sheet density. View state is not history. That is the
  §10 rule "UI state must not leak into document state", read in the other direction too.
* **Undo never changes the surface.** Undoing while the sheet is open keeps the sheet open;
  undoing a drawing creation returns the frame to blank and *keeps* the frame selected.
* **Failure to undo** ("Nothing to undo") is a notice, not a modal, and never a no-op.

## E.7 Conflicts and their precedence

Conflicts are decided here rather than discovered on a device (B.1 §8).

**Order of claim** for a press, highest first:

1. an open **modal** (unsaved-changes dialog, page manager, exposure menu);
2. a **control** (button, chip, slider) — a press that begins on a control belongs to it;
3. an **expanded surface** covering the point (sheet, drawers, sheets);
4. the **canvas gesture layer** (two fingers, pinch, cancel);
5. the **canvas inking**.

Concretely:

| Situation | Resolution |
| --- | --- |
| two fingers land, one of them on the animation bar | the bar wins for that finger; the canvas does not start a gesture (a bar press is a control) |
| a stroke is in progress and the artist touches the bottom bar with another finger | stroke is **cancelled**, then the bar acts (cancellation is cheap; acting on a half-finished stroke is not) |
| a stroke is in progress and a palm lands | palm sample is refused and counted; the stroke continues (the pen is still down) |
| two-finger tap while the sheet is open | undo, and **not** closing the sheet (the sheet needs an explicit dismissal; a tap is too easy to make by accident) |
| long-press on a cell that is already in a range | starts a **new** range from that cell (a long-press never means "move") |
| drag on an exposure edge that is also the selection edge | **extend** wins if the press is in the bottom 12 dp of the span; **move** otherwise |
| pinch that begins on the canvas and crosses onto a panel | the panel takes over once the gesture's centroid is over it, and the canvas gesture ends |
| playback running while the sheet is opened | playback **stops** (a playing sheet behind a scrim wastes frames and hides state) |
| back gesture while a stroke is in progress | the stroke is cancelled first, then the surface closes |

## E.8 Handedness

* The preference is one setting with two values, `left` / `right`, per user, and it is *not*
  stored in the document (a shared file must not move someone's toolbar).
* Mirrored: tool rail side, chip side, colour well, panel handles and drawer sides, hand
  zone.
* Not mirrored: the top bar (workspace switch, undo/redo/overflow), the animation bar's
  order (prev, play, next), the sheet's row/column headers, the gesture vocabulary.
* A **drawer** opens from the trailing edge in both settings, i.e. from the side the tool
  rail is not on, so the drawing hand never covers the panel it is using.
* The **brush sheet** rises from the bottom edge, which is hand-neutral, and its Done button
  sits on the side of the tool rail so whichever thumb is free can reach it.
* Acceptance: at both settings, every persistent control is reachable by the thumb of the
  drawing hand without crossing the canvas, and the hand zone contains no target.

## E.9 Screen adaptation

The contract is the table in §C.7. Restated as rules:

1. **Collapse, never scale.** A region that does not fit is removed from that breakpoint and
   reachable from the overflow; a 24 dp-tall version of a 48 dp control is not a layout.
2. **The canvas keeps priority**: `min(canvas) = 240 dp`; every other region may collapse to
   zero to preserve it.
3. **Same corner, same verb.** Workspace top-left, undo top-right, playback bottom-left, at
   every breakpoint.
4. **Touch targets** are ≥ 48 dp in the least forgiving breakpoint, with ≥ 8 dp between
   them; hover-only affordances (tooltips) are never the only way to learn a control.
5. **No keyboard requirement** anywhere: the path field, the renumber field and the modifier
   selection in the audit are replaced by touch paths (document menu, drawing action sheet,
   long-press + drag).
6. **Desktop is an arrangement, not a port**: larger windows may pin a drawer, and keyboard
   accelerators are added — but the app is complete with a pen and a thumb.

## E.10 Empty, loading and error states

| State | What the artist sees | What must not happen |
| --- | --- | --- |
| no document | one sentence, and *New* / *Open* as two large targets | a blank window with a menu |
| document, no sheet, in Animate | the canvas and the bar, identity line reading `no X-sheet yet · tap to animate this page` | a silent empty sheet |
| empty frame | `no drawing` in the identity line; undo unchanged | an automatic drawing, or a greyed-out bar |
| sheet at the last row | prev/next frame disabled **and** the ribbon's end visible (not an empty scroll) | a scroll that looks like more sheet |
| extension refused (occupied rows) | one line naming the frame and drawing that occupy it, with `Cancel` and (if D-3 resolves that way) `Push later` | a partial write, or a silent overwrite |
| save failed | the unsaved dialog **stays open**, the document stays dirty, the error is the dialog's text | closing the dialog and marking the file clean |
| undo empty | `Nothing to undo` notice | a greyed button that does nothing when pressed |
| device without pressure | drawing works; the brush sheet says `pressure not reported by this device` once, not every stroke | a stroke that is invisible because pressure read 0 |
| palm rejected | nothing on screen; the count is in the diagnostics panel | a notice per rejection (that would be a strobe) |
| phone, portrait | the collapsed layout (§C.7), the sheet full-screen | the tablet layout scaled to 0.45 |

## E.11 Honesty clauses

* No claim of "zero latency". Latency is a device measurement and has not been made.
* No claim of palm rejection "working": the events we receive are refused and counted; the
  hardware's own filtering is outside our control.
* No claim that the sheet is fast. The previous phase measured the current painting at
  12–22 ms per step through one `Canvas` (docs 23 §D.4) and that is the *starting* point of
  the view work in §F, not a solved problem.
* No claim about Android behaviour until there is an Android build, which this phase
  deliberately does not produce.
