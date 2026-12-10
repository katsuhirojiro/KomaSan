# Deliverable D — The eleven animation interactions

**Status:** proposed foundation for implementation.

Eleven flows, each one specified as: what the artist does, what the document does, what the
screen says, and what must never happen. The point of writing them down is that animation
UI fails exactly where **frame**, **drawing**, **exposure** and **artwork** get confused,
so every flow states which of the four it is touching.

---

## D.0 The four identities, and the notation used below

![Four identities](wireframes/model-identity.png)

The engine already separates these (`src/core/animation/xsheet/model.h`,
`src/core/doc`). The UI must not merge them back together.

| Identity | What it is | Owned by | Created by |
| --- | --- | --- | --- |
| **frame** | a row on the sheet; a position in time | the sheet's row count | inserting frames, or the end of the sheet |
| **exposure** | what a cell shows: a reference to a drawing, a hold, or blank | `Scene::cell(row)` | drawing, or an exposure edit |
| **drawing** | a registered drawing in a column: number, id, name | the column (`Level`) | first stroke (D.3) or copy (D.6) |
| **artwork** | one page of layers — the only place pixels live | the document's pages | created with its drawing |

Every state below is written as a tuple:

```
(frame, exposure@cell, drawing, artwork)
```

Examples: `(12, ref->7, 7, page#31)` is "frame 12 shows drawing 7, which is artwork page 31";
`(13, blank, -, -)` is an empty frame; `(12..14, hold of 7, 7, page#31)` is one drawing on
three frames.

Two invariants are referenced by number:

* **I1 — navigating never writes.** Moving the playhead, scrolling, changing column,
  flipping the sheet: none of these create a drawing, a page, or a history entry.
* **I2 — one edit, one undo step.** Any flow that changes the document pushes exactly one
  labelled edit — including "drawing appeared because you drew" and both doors of exposure
  extension (D.6, D.7).

---

## D.1 Enter Animate

![Automatic drawing creation](wireframes/flow-auto-drawing.png)

| | |
| --- | --- |
| **Intent** | start animating this page, or check what is already animated |
| **From** | Illustration at `(12, ref->7, 7, page#31)` |
| **To** | Animate, drawing mode, same frame, same drawing, canvas still showing it |
| **Input** | tap `Animate` in the workspace switch |
| **Document** | if the page has no sheet: `enableAnimation` + one `EditKind::SheetScene` edit labelled `"Add X-sheet"` (already implemented and undoable). If it has a sheet: **no document change at all** |
| **Feedback** | the bottom bar appears with `Frame 12 / 48 · drawing 7 · level 1 · hold 2`; the drawing on the canvas is not redrawn from scratch, it is the same artwork |
| **Forbidden** | creating a drawing; resetting the playhead to frame 0; closing the drawing that was open; adding a second sheet |
| **Engine** | `CanvasController::ensureAnimationForPage()` exists. The UI must stop *needing* a workspace switch to reach animation, but the edit stays exactly this one |

Entering Animate is the moment the design has to prove it is not a mode change with side
effects: the artist should be able to leave and return ten times and have a document that
did not change shape.

## D.2 Navigate to an empty frame

| | |
| --- | --- |
| **Intent** | look at frame 13, which is blank, and decide what belongs there |
| **From** | `(12, ref->7, 7, page#31)` |
| **To** | `(13, blank, -, -)` |
| **Input** | scrub ribbon drag to 13, or `▶`, or (in the sheet) tap row 13 |
| **Document** | **nothing** (I1) |
| **Feedback** | the canvas clears to the paper; the bar reads `Frame 13 / 48 · no drawing · level 1`; undo stays disabled with the same label it had |
| **Forbidden** | creating a drawing to "hold the place"; creating an artwork page; scrolling the sheet to a different column; showing the previous drawing *as if it were this frame's* (the onion skin may show it, visibly ghosted, and only if onion is on) |

This is the flow the audit says does not exist correctly today: the tree's only way to make
frame 13 usable is `+ Drawing`, and pressing it changes the document from a place the
artist was only *looking* at.

## D.3 Draw → a drawing is created

| | |
| --- | --- |
| **Intent** | animate frame 13 |
| **From** | `(13, blank, -, -)` |
| **To** | `(13, ref->8, 8, page#32)` |
| **Input** | one stroke: stylus down, move, up. No button, no dialog |
| **Document** | on **stroke end**, not on press: create drawing 8, create artwork page 32 linked to it, expose it at (13, level 1), push **one** labelled edit (`"New drawing 8"`) |
| **Feedback** | the cell in the compact bar's mini-indicator darkens; the bar's identity line becomes `Frame 13 · drawing 8 · level 1 · hold 1`; a one-line notice, dismissible, `Drawing 8 created` |
| **Forbidden** | creating a drawing on press *before* any pixel exists; creating one when the stroke is cancelled (second finger, palm, pointer grab lost); creating a second drawing for the second stroke of the same frame; creating an artwork page without the drawing; an undo that removes the drawing but leaves page 32 orphaned (I2) |
| **Engine** | `document.addAnimationDrawing(...)` exists (used today by `newDrawingOnSheet`), but **it pushes no history edit** and is called from a button. The work is: call it from the stroke-commit path, wrap it in the same `Edit` as the stroke, and delete the button |

Why stroke **end** and not stroke **start**: a cancelled stroke must leave no trace, and the
existing input layer already has cancellation (`cancelInput()` on a second finger, on
`mouseUngrabEvent`, on a palm rejection) — the creation has to sit downstream of all of it,
so that pen pressure never becomes a document edit until the ink is real.

## D.4 Next frame

| | |
| --- | --- |
| **Intent** | move to the next frame in time, whatever it holds |
| **From** | `(13, ref->8, 8, page#32)` |
| **To** | `(14, blank, -, -)` or `(14, hold-of-8, 8, page#32)` if 13 held for 2 |
| **Input** | `▶` (56 px), or scrub right, or (sheet) tap row 14, or via keyboard →
| **Document** | **nothing** (I1) |
| **Feedback** | the bar's identity line changes; a held frame reads `drawing 8 · hold 2 (frame 2 of 2)` so the artist is not confused by "same picture, new number" |
| **Forbidden** | auto-creating; silently skipping a hold's second frame; making a held frame look like a different drawing |

The `hold` suffix is the whole difference between "this is the same drawing, holding" and
"you have drawn the same thing twice". A UI that hides it invites the artist to draw a
duplicate.

## D.5 Navigate between consecutive drawings

| | |
| --- | --- |
| **Intent** | check drawing against drawing while drawing — the traditional flip, without playback |
| **From** | `(13, ref->8, 8, page#32)` |
| **To** | `(15, ref->9, 9, page#33)` — the next *drawing*, skipping holds and blanks on the way |
| **Input** | `◀ drawing 8` / `drawing 9 ▶` — two 56 px targets beside the onion control. **No swipe**: the scrub ribbon occupies the same 96 px strip, and two horizontal gestures one above the other is how a frame step becomes an accidental drawing step |
| **Document** | **nothing** (I1) |
| **Feedback** | the bar's frame number jumps to the drawing's first frame; the ribbon's playhead jumps accordingly; the notice line names both: `Drawing 9 · frame 15` |
| **Forbidden** | stepping by drawing while the *selected column* changes; landing on a held frame's second row and calling it a new drawing; disabling the control at the sheet's end (it wraps to the start of the range, or is disabled **consistently** — decision D-2) |

Frame navigation and drawing navigation are two different questions ("where am I in time"
and "which picture is this"), and both must be one tap from the canvas. Today both exist only
in the sheet.

## D.6 Extend exposure by compact menu

![Exposure extension](wireframes/flow-exposure.png)

| | |
| --- | --- |
| **Intent** | hold drawing 8 for two more frames |
| **From** | `(13, ref->8, 8, page#32)`, frame 14 blank, 15 blank |
| **To** | `(13..15, hold of 8, 8, page#32)` — three cells, **one** drawing, one artwork page |
| **Input** | `⋯` → `Extend exposure…` → `2 more frames` (choices 1, 2, 3, 4, custom) |
| **Document** | one exposure edit: rows 13..15 all reference drawing 8; no drawing, no page, no pixel copy; **one** undo step labelled `"Extend exposure"` |
| **Feedback** | the identity line gains `hold 3`; the ribbon shows a held span; a notice `Drawing 8 held for 3 frames` |
| **Forbidden** | copying the artwork (a hold is a reference, not a duplicate page); creating drawing 8b; two undo steps; extending past the sheet's end without first inserting rows (that is a separate, explicit edit) |
| **Engine** | `src/core/animation/xsheet/ops.h` already has `extendHold(scene, txn, level, rowBegin, rowOldEnd, rowNewEnd)` with OpenToonz's level-extender semantics. **The controller does not expose it**: `SheetController` has insert/remove/move/copy/paste/erase/pattern but no hold edit. This flow is a new controller method over an existing op |

## D.7 Extend exposure by X-sheet drag — the same edit through the other door

| | |
| --- | --- |
| **Intent** | same as D.6, done where the timing is visible |
| **From** | `(13, ref->8, 8, page#32)`, cell selected on row 13, level 1 |
| **To** | identical state to D.6 |
| **Input** | in the X-sheet: press the *lower edge* of the exposure and drag it to row 15; release |
| **Document** | the same `extendHold` call, the same one undo step. The *only* difference from D.6 is the gesture that chose `rowNewEnd` |
| **Feedback** | the held cells are drawn as one continuous span with a grab handle at its end; the bar and the ribbon update on release; the notice is identical |
| **Forbidden** | a different undo label from D.6; a drag that silently *moves* instead of extending; an extension that leaves a hole in the middle of the span; an extension that overwrites rows 14–15 if they hold another drawing — see the conflict rule below |

**Conflict rule (decision D-3, unresolved).** If rows 14–15 already hold drawings, this
design *refuses the extension before writing anything*, names the first occupied row
(`Frame 14 holds drawing 6 — extend into it?`), and offers cancel. The alternative —
ripple/push everything after it later — is a legitimate animator expectation and is
recorded as an open decision, not silently chosen.

Both doors must be one function in the controller, called from two places. A divergence
between them is a bug, and the acceptance criterion is written that way (report §11 AC-6):
extend by menu and extend by drag must produce byte-identical documents and identical
undo labels.

## D.8 Open and close the X-sheet

| | |
| --- | --- |
| **Intent** | look at the timing, or edit several frames, then get back to drawing |
| **From** | Animate drawing mode, `(13, ref->8, 8, page#32)` |
| **To** | the same state, with the sheet present, then the same state again without it |
| **Input** | `⋯` → `Open X-sheet` (or the sheet tab on the tablet edge); close by `Done`, the back gesture, or a swipe down on the sheet header |
| **Document** | **nothing** (I1). Opening a view is not an edit |
| **Feedback** | the sheet slides over the canvas with a scrim; on close the canvas is exactly where it was, same zoom, same scroll, same drawing |
| **Forbidden** | changing the frame because the sheet opened; selecting a different cell on open; re-laying-out the canvas (the audit's 300 px panel forces a resize — a sheet that resizes the page is a sheet the artist will not open mid-stroke); leaving playback running invisibly behind it |

The sheet is a **session**, and the state it must restore is the drawing state, not the sheet
state. That is `rememberSheetPosition()` / `returnToRememberedPosition()` in
`SheetController`, which already exists for the artwork round trip.

## D.9 Column navigation

| | |
| --- | --- |
| **Intent** | see or edit level 2 (the body, while level 1 holds the face) |
| **From** | `(13, ref@L1->8, 8, page#32)`, L2 blank |
| **To** | `(13, L1 unchanged, L2 selected)` |
| **Input** | tap the level header in the sheet; or `◀ level ▶` chips in the sheet header; horizontal flick in the sheet |
| **Document** | **nothing** (I1): selecting a column is view state, and the column's *contents* are untouched |
| **Feedback** | the header highlights the level; `level 2 of 3` in the identity line; the sheet scrolls horizontally so the level is whole |
| **Forbidden** | changing which level drawing operations target as a side effect of opening the sheet; hiding level 1's cells (they are the context that makes the column meaningful); resetting the vertical scroll when the level changes |

**New drawing placement** follows the selected column and is stated in the bar before the
stroke: `drawing into level 2`. If that is not visible, drawing a body line onto the face
column is the most likely destructive surprise in the whole app.

## D.10 Onion-skin inspection

| | |
| --- | --- |
| **Intent** | compare drawing 8 with drawing 7 while drawing 9 |
| **From** | `(15, ref->8, 8, page#32)` |
| **To** | same state; the canvas shows 8 green-tinted behind and drawing 6 red-tinted ahead |
| **Input** | the onion control (56 px) toggles; long-press or `⋯ → Onion skin settings` sets count and colours |
| **Document** | **nothing** (I1) |
| **Feedback** | ghosts are tinted, at reduced opacity, drawn *under* the live stroke; the control shows the current count (`2 before · 1 after`) |
| **Forbidden** | ghosting *frames* instead of *drawings* (a three-frame hold must not produce three identical ghosts); ghosting a blank frame as if it were a drawing; letting a ghost change the colour the artist is painting with; drawing a ghost above the live layer |
| **Engine** | `onion_skin.h` computes neighbours from the exposure (`onionDistances`, `includeBlank` off) and the canvas currently does **not** composite it — today onion exists only as a row tint in the sheet. This flow needs a renderer path, not a new model |

The ghost must be a *drawing* comparison. With `onionDistance` computed per row by the engine
this is already the case in the model; the canvas must consume that, not reimplement it.

## D.11 Return to drawing mode

| | |
| --- | --- |
| **Intent** | stop managing, start drawing |
| **From** | any state inside Animate, including one with the sheet open and a range selected |
| **To** | the same frame and drawing, canvas-only, tool unchanged |
| **Input** | `Done` in the sheet; back gesture; `⋯ → Draw`; or selecting a tool in the rail (which closes any panel) |
| **Document** | **nothing** (I1) |
| **Feedback** | panels close in reverse order with a short transition; the rail's active tool is still the tool; the bar returns to the drawing-mode line |
| **Forbidden** | changing the frame to the selection's origin; losing an in-progress range without saying so (if a range is selected and the artist leaves, the range is kept for the next visit and the sheet says so on return); restarting playback because the sheet closed |

Leaving a *manager* must be as cheap as entering it, or the artist will not enter it. This
is the flow the audit's workspace model gets most wrong: today, leaving the sheet means
leaving Animate, not closing a panel.

---

## D.12 The four identities in one table

What each UI control is allowed to change, in one place, because this is where bugs live:

| Control | frame | exposure | drawing | artwork |
| --- | --- | --- | --- | --- |
| scrub ribbon, `◀ ▶` frame, playback | moves | — | — | — |
| `◀ drawing ▶`, onion control | moves (to the drawing's frame) | — | reads | — |
| first stroke on an empty frame | — | creates the reference | **creates** | **creates** |
| stroke on a drawing | — | — | — | edits |
| extend exposure (menu) | may extend the sheet | **holds** | — | — |
| extend exposure (drag) | may extend the sheet | **holds** | — | — |
| X-sheet insert / remove | **changes** | shifts | — | — |
| X-sheet erase | — | **blank** | — | — |
| copy drawing | — | points a cell | **creates** | **duplicates** |
| renumber | — | — | renames | — |
| assign | — | **re-points** | — | — |
| level header, column nav | — | — | selects target | — |

The two rows that say "creates" are the two that must be undoable, and one of them
(`copy drawing`) is; the other (`first stroke`) is the flow this phase adds.
