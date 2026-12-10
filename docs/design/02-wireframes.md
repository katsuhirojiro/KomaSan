# Deliverable C — Wireframes

**Status:** proposed foundation for implementation.

The wireframes are **generated from code**, not drawn by hand:
`python3 tools/design/make_wireframes.py` writes every PNG in `wireframes/` from the
geometry in that file. If a reviewer disagrees with a number — a 64 px top bar, a 16 px
scrub ribbon, an 84 px tool rail — the number is one line, and the picture regenerates.
This is deliberate: a wireframe that cannot be regenerated drifts from the document that
cites it.

They are drawn at **1600 × 860**, which is a 16:10 tablet at about 1/1.6 of a 2 560 × 1 600
@2× screen. Every size quoted below is in that drawing's pixels; the design rule is that
**nothing interactive is smaller than 48 dp**, and the drawings show 56 px targets because
that is the comfortable end, not the minimum.

---

## C.1 Illustration — `wireframes/illustration-rh.png`

![Illustration, right-handed](wireframes/illustration-rh.png)

What the drawing asserts, and what it deliberately does not:

* **The canvas is not a pane.** No panel is docked over it in the resting state. The page
  boundary is drawn as a dashed rectangle so the artist can see what will export; the
  viewport is larger than the page on purpose.
* **Persistent chrome is 64 px of top bar, 84 px of rail.** Workspace switch (left),
  document title with a dot for unsaved, undo / redo / overflow (right). Nothing else is
  permanent in Illustration. Compare the audit (A.2): 154 px of stacked bars plus a 300 px
  column.
* **The rail holds six tools** — pencil, brush, marker, shading, eraser, vector — each a
  56 px target with a one-word name, no nested tool menu, no combo box. The audit's brush
  *combo* plus six *mode* buttons becomes six tools and a brush sheet.
* **Two contextual chips**: size and opacity for the live tool. They sit in the thumb arc
  and disappear with the tool. Eleven sliders are behind them (§C.4).
* **The colour well and the layers button sit inside the thumb arc**, not in a top corner:
  they are the two things a hand reaches for mid-stroke.
* **The hand zone is empty.** The bottom-right quadrant carries nothing permanent and
  accepts no gesture except palm rejection, because that is where a right-handed artist's
  wrist rests.
* **The panel handle** on the trailing edge is the only permanent affordance for the
  layers drawer. Tap or drag; 18 px wide is enough for a thumb, and the edge is where a
  drawer is expected to come from.

## C.2 Illustration — contextual panels — `wireframes/illustration-panels.png`

![Contextual panels](wireframes/illustration-panels.png)

* **Layers is a drawer from the trailing edge, at 34 % of the width**, over the canvas, with
  one row per layer: name, opacity, visibility, lock, overflow. It is not resizable and it
  does not reflow the page: the drawing keeps its position and zoom when it opens or closes.
* **Brush settings is a sheet from the bottom** — size, opacity, stabiliser, prediction,
  and one "more" row. It opens from the edge nearest the caller and returns exactly where
  the artist was.
* **Both are dismissed by Done, by the back gesture, or by tapping outside.** Both cover the
  canvas only while in use; this is the "summoned surface" principle (B.1 §5).

## C.3 Handedness — `wireframes/illustration-lh.png`

![Illustration, left-handed](wireframes/illustration-lh.png)

The mirror is **partial, and deliberately so**:

| Element | Right-handed | Left-handed |
| --- | --- | --- |
| tool rail | leading (left) edge | trailing (right) edge |
| size / opacity chips | beside the rail, size before opacity | beside the rail, size before opacity |
| colour well, layers | left thumb arc | right thumb arc |
| panel handle and drawer | trailing edge, slides left | leading edge, slides right |
| hand zone (empty) | bottom-right | bottom-left |
| **workspace switch** | top-left | **top-left, unchanged** |
| **undo / redo / overflow** | top-right | **top-right, unchanged** |
| gesture vocabulary | unchanged | unchanged |

Handedness changes **reach**, not **meaning**. A left-handed artist who picks up a
right-handed colleague's tablet still finds Undo and Animate where they left them, and a
tutorial screenshot is still a map of the app. The toolbar's *contents* never mirror: only
its side does.

## C.4 Storyboard — `wireframes/storyboard.png`

![Storyboard](wireframes/storyboard.png)

The audit's Storyboard workspace is a page list with no canvas (A.2). The wireframe makes it
a **drawing workspace with a page strip**:

* the current page is the canvas; the shared template image stays locked underneath it;
* a **compact strip** of five page thumbnails, a page count and prev/next lives in the thumb
  arc, and scrolls;
* the **full page manager** — 8-up grid, add / duplicate / delete, drag to reorder — is a
  modal overlay opened from the pages button in the top bar, so it cannot tax the canvas;
* the same rail, the same chips, the same top bar as Illustration: a board page is drawn
  with the same hand as an illustration page.

## C.5 Animate, drawing mode — `wireframes/animate.png`

![Animate, drawing mode](wireframes/animate.png)

This is the screen the whole directive is about. Ten assertions:

1. **Animate opens in drawing mode.** The canvas is the screen; the X-sheet is not here.
2. **A 96 px animation bar** at the bottom edge: prev / play / next (three 56 px targets),
   then *one line of identity*: `Frame 12 / 48 · drawing 7 · level 1 of 3 · hold 2 frames`.
3. **A 16 px scrub ribbon** above the bar, draggable, with the playhead visible. It is not a
   timeline: it has no cells, no thumbnails, no heights. Dragging moves frames; releasing
   lands. It can be scrubbed through a whole scene in under a second, which is the
   traditional "flip through the drawings" check.
4. **Drawing navigation is separate**: `◀ drawing 7` and `drawing 8 ▶`. Frame 12 and frame
   13 may be the same drawing; drawing 7 and drawing 8 are never the same artwork.
5. **Onion skin is a control on the canvas**, next to drawing navigation, because it is
   about drawings, not frames.
6. **The overflow (⋯)** hides exactly five things: extend exposure, open X-sheet, onion skin
   settings, copy drawing, assign drawing. Nothing in the overflow is a view command.
7. **No `+ Drawing`.** There is no plus button anywhere in Animate. A drawing is created by
   the first stroke (flow D.1).
8. **The hand zone stays empty** in Animate too: the chips and the canvas are reachable; the
   bottom-right corner is reserved.
9. **The X-sheet is one tap away and one tap gone.** It is a door, not a tenant.
10. **Playback is finally reachable.** The timer and `playing` state already exist in
    `SheetController`; no QML calls them (A.6). Playback is persistent in Animate because the
    audit found the feature finished underneath and invisible on top.

## C.6 X-sheet — `wireframes/xsheet.png`

![X-sheet, compact and expanded](wireframes/xsheet.png)

One view, **two densities**, same engine and same controller:

| | compact | expanded |
| --- | --- | --- |
| row height | 32 px | 64 px |
| column width | 170 px | 300 px |
| what fits | overview, navigation, exposure check | touch editing, range selection, thumbnails |
| what you do there | read timing, jump, extend | select, drag exposure edges, insert/remove |

* Density is a **presentation mode**: it never touches the document, never clears the
  selection, never changes undo. Switching is a segmented control, not a settings dialog.
* Header row is 34 px with `Frame` and the level names; the compact toolbar is 52 px
  (`Undo, Redo, Insert, Remove, Copy, Paste` + density + Done). Twenty buttons become six
  plus a density switch.
* **Touch rules in both densities**: drag scrolls rows *and* columns; long-press starts a
  range; drag on the selection edge moves it; tap selects a cell. Shift and Ctrl remain on
  a keyboard but are no longer the only way to do anything.
* The sheet opens **over** the drawing as a session, not as a workspace. Done, back, or a
  downward swipe on the header returns to the exact frame and drawing.

## C.7 Screen adaptation — collapsed progressively, never scaled

The layout is one component tree with four breakpoints. Nothing is a 0.8× copy of the
tablet layout; what collapses is *which regions exist*.

| Class | Reference width | Top bar | Rail | Chips | Panels | Animate bar | Sheet |
| --- | --- | --- | --- | --- | --- | --- | --- |
| small phone (portrait) | 360–430 dp | workspace switch → single title + menu | vertical rail collapses to a **bottom tool strip** above the animation bar | two chips → one combined pill (size, tap for opacity) | full-screen sheets | 72 px, scrub ribbon becomes a progress line | compact only, full-screen |
| tablet (primary) | 768–1 024 dp | as drawn | 84 px rail | two chips | drawers / bottom sheets | 96 px as drawn | compact + expanded |
| large tablet | 1 024+ dp | as drawn | rail + labels | two chips | drawer may pin to 2 columns of layers | 96 px | both densities, side-by-side preview |
| desktop | window | as drawn + keyboard accelerators | rail with labels and tooltips | two chips | dockable, but never required | + spacebar play, arrow keys step | both densities + Shift/Ctrl accelerators |

Rules that hold at every breakpoint:

1. the canvas is the largest region and never below 240 px in any dimension;
2. no interactive target under 48 dp, in any density;
3. the same verb is always in the same *corner* (workspace top-left, undo top-right,
   playback bottom-left) even when the element that carries it changes shape;
4. a region that does not fit is **removed and reachable from the overflow**, never scaled
   down until it is unusable;
5. the hand zone is empty at every breakpoint that has a thumb.

## C.8 What the wireframes intentionally do not show

* No illustration of brush strokes, textures or typography: these are interaction
  wireframes, not visual design.
* No phone screens as separate drawings: the adaptation table above is the contract, and a
  phone wireframe would claim a layout that has not been through a device.
* No dark-mode/light-mode pairing: the product's identity is the dark neutral one already in
  the tree (docs 23 §9).
