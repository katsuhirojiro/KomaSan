# Deliverable B — Reference analysis: ibisPaint X and Procreate

**Status:** principles only. Nothing here is a layout to copy, and no Koma-San screen is
derived from a screenshot of either product. The purpose of this document is to name the
*interaction principles* that make drawing on glass work, decide which ones Koma-San
adopts, and say plainly which ones it refuses and why.

Sources read for this document:

* Procreate Handbook — *Gestures* (two-finger undo, three-finger redo, hold for rapid undo,
  pinch/rotate/pan, four-finger full screen, Gesture Controls with conflict warnings,
  QuickMenu, Single Touch Gestures Companion, right-hand interface preference):
  <https://help.procreate.com/procreate/handbook/interface-gestures/gestures>
* Procreate help centre — *How to Undo and Redo* (undo names the action that was undone;
  sidebar arrows; 250-step session limit; history cleared on returning to the Gallery):
  <https://help.procreate.com/articles/tvicQm-undo-and-redo>
* ibisPaint — *Gestures, Keyboard shortcuts* (two-finger pan, pinch zoom, two-finger
  rotation, cancel a stroke by touching with a second finger while drawing, two-finger
  undo, three-finger redo, Alt+Ctrl+drag for brush size):
  <https://ibispaint.com/lecture/index.jsp?no=3023&lang=en>
* ibisPaint — *Frame Divider tool* (manga page frames, spacing/thickness/border controls):
  <https://ibispaint.com/lecture/index.jsp?no=38&lang=en>
* ibisPaint — animation mode as documented in its own lecture index and community write-ups
  (frame-per-layer timeline, drag a frame's edge to change its duration, short GIF-type
  animations):
  <https://ibispaintx.fandom.com/wiki/Animations>

---

## B.1 The principles that actually matter on a tablet

1. **One finger draws. Nothing else does.** Navigation is two-finger, or a control. If one
   finger can pan, an accidental palm touch becomes a moved canvas; if two fingers can
   draw, every pinch leaves a stroke. Both products keep this separation absolutely.
2. **Chrome is optional and instantly recallable.** Procreate's four-finger tap hides the
   interface entirely and brings it back identically. The canvas is treated as the screen,
   not as a pane inside the screen.
3. **The most frequent recovery command costs one gesture.** Two-finger tap to undo; hold
   to undo many; three-finger to redo. Procreate also *names the action undone* in a
   notification, which turns an irreversible-feeling gesture into a legible one.
4. **A gesture is an accelerator, never the only path.** Procreate ships a "Single Touch
   Gestures Companion" precisely so a user who cannot or will not perform multi-finger
   gestures still has Undo, Redo, Zoom, Move and Fit as buttons.
5. **The command surfaces are summoned, positioned, and dismissed.** QuickMenu, the
   layer-opacity two-finger tap, the toolbar that slides away: none of them is a permanent
   column. The artist's view of the artwork is never permanently taxed.
6. **Context stays where the object is.** Two-finger tapping a layer to grab its opacity and
   then dragging *on the canvas* is the clearest example: the control appears at the place
   the hand already is, not in a distant panel.
7. **Handedness is a preference, not a mirror of the whole app.** Procreate moves its
   sidebar to the right for a left-handed artist while its gesture vocabulary and top-level
   navigation stay put. Muscle memory is preserved; only reach changes.
8. **Conflicts are declared, not discovered.** Procreate's Gesture Controls flashes a
   warning when two behaviours are assigned the same gesture. A conflict is a design-time
   fact surfaced at configuration time.
9. **Exposure is edited by dragging an edge.** ibisPaint's animation timeline changes a
   frame's duration by dragging the edge of its cell. This is the correct *gesture* for a
   hold, and it is the one Koma-San adopts.
10. **Touching with a second finger aborts the stroke in progress** (ibisPaint). An artist
    who starts a bad line wants it gone *now*, not after a 300 ms undo.
11. **Size and opacity are the two live parameters.** Both products put brush size and
    opacity within one touch of the canvas; everything else is deeper. Eleven sliders is a
    desktop inspector, not a drawing tool.

## B.2 Adopted, with the specific Koma-San form

| # | Principle | How Koma-San uses it | Where |
| --- | --- | --- | --- |
| 1 | one finger draws | stylus or finger draws; **two fingers never draw**; a second finger cancels the stroke (already implemented as `cancelInput`) | E.1, E.2 |
| 2 | chrome optional | in Animate the sheet is *never* permanent; in Illustration every panel is a drawer or a sheet; a "canvas only" state exists | C.2, E.4 |
| 3 | recovery in one gesture | undo/redo are **both** a persistent button pair *and* a two-finger tap on the canvas; the undo label is shown in the button's accessible name and in a transient notice | E.6 |
| 4 | every gesture has a button | no function in the spec exists only as a gesture — the button may be one level down (overflow), never absent; this is the accessibility floor | E.1, E.9 |
| 5 | summoned surfaces | layers drawer, brush sheet, page manager, X-sheet, exposure menu: all summoned, all dismissed by Done / tap-outside / back | E.4 |
| 6 | context at the object | drawing actions (copy, renumber, assign, exposure) attach to the **selected cell or the current drawing**, in a small bar, not in a permanent panel | E.5 |
| 7 | handedness as reach | only the rail, the chips, the colour well, the panel handles and the drawer side move; the top bar's workspace switch and undo stay where they are | C.3, E.8 |
| 8 | conflicts declared | the exposure drag, the scrub ribbon, the sheet flick and two-finger undo have a written precedence order (E.7) instead of an accidental one | E.7 |
| 9 | drag the edge to hold | extend exposure by dragging a cell's lower edge in the X-sheet, **and** by a compact menu on the drawn frame — both hit the same engine operation | D.8, D.9, E.5 |
| 10 | abort the stroke | stylus-lift-free cancel: a second finger, or the pencil off the canvas and into the cancel zone | E.1 |
| 11 | two live parameters | size and opacity only, as chips next to the rail; everything else one row down in the brush sheet | C.4, E.3 |

## B.3 Adopted in spirit, changed in form

* **Timeline at the bottom (ibisPaint).** The *place* is right: animation controls belong to
  the bottom edge, where the thumb is. The *form* is wrong for Koma-San: ibisPaint's
  timeline is a frame list that behaves like a layer stack and grows tall. Koma-San keeps a
  16 px scrub ribbon and a 96 px bar; the full sheet is a separate summoned surface.
* **Four-finger full screen (Procreate).** Koma-San adopts "the canvas can be alone" but not
  as a hidden four-finger gesture: it is an explicit control in the overflow, so it is
  discoverable and testable, and it is not the default state.
* **Radial QuickMenu (Procreate).** Not adopted. Radial menus are excellent for 8–12
  memorised commands and terrible for discoverability and for wireframe review; Koma-San
  uses a two-level overflow sheet instead. This is a deliberate divergence, and it is the
  one place where the design accepts being slightly slower in exchange for being legible.

## B.4 Deliberately avoided

| Anti-pattern seen in the references | Why Koma-San refuses it |
| --- | --- |
| **Frame = layer.** ibisPaint's animation mode draws each frame on its own layer. | It makes "the same drawing held for three frames" inexpressible and destroys the difference between exposure, drawing and artwork that the core already models correctly (wireframe `model-identity.png`). |
| **Session-limited undo** (250 steps, cleared on leaving the gallery). | A 40-page manga is one long session; the document owns the history, and Koma-San's history is already document-level and labelled. A cap here would be a regression, not a simplification. |
| **Account required to use the app.** | §13 of the directive forbids accounts; more importantly, a drawing tool that needs a login to open a local file is a tool an artist cannot trust on a train. |
| **Gesture-only commands.** | Excluded by principle 4. Anything reachable by gesture is also reachable by button, and the buttons are what the acceptance tests click. |
| **Copying the visual language** — floating black capsules, Procreate's sidebar proportions, ibisPaint's tool grid. | Koma-San has its own restrained dark/neutral identity (docs 23 §9). State is communicated by emphasis, not decoration; no new palettes, no gradients, no icon families borrowed from another product. |
| **A permanent timeline strip** of any height. | Explicit §13 prohibition: no oversized timeline, no enlarged X-sheet as a desktop port. |
| **Frame Divider / panel templates** (ibisPaint's manga tool). | A real workflow, but it is a document-model feature (page-level vector frames) and this phase forbids restructuring the document. Recorded as an open product decision (report D-6), not smuggled in. |

## B.5 What the references cannot tell us

Both products are *general drawing tools with an animation bolt-on*. Koma-San's subject is
**manga and storyboard production with a real X-sheet**, where timing is data the artist
edits by row and column, not a list of frames. Nothing in either reference answers:

* how to inspect an exposure column on a 10-inch screen without turning the app into a
  desktop spreadsheet (answer: two densities, one engine — §C.5);
* how to make a drawing exist *because a stroke happened* (both products require an explicit
  "new frame/layer" step — this is Koma-San's own rule, D.1);
* how to keep frame, drawing and exposure identity distinguishable in the UI when three of
  the four are invisible (§C.6).

Those three are the parts of this design with no precedent, and they are flagged as such.
