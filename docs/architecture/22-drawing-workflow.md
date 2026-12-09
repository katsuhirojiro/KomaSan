# 22 — The drawing workflow: X-sheet, artwork, previews and unsaved work

Status: implemented, host-verified in CI. **Not** device-qualified, no APK.
Directive: *KOMA-SAN — Animation-to-Artwork Workflow Directive* (§2–§9 below).
Branch `arena/ecc71acc-komasan`, base commit `91983c50`.

This document is the §9 report. Every number below is either

* a **CI** number — produced by `.github/workflows/xsheet-ci.yml` on the GitHub
  runner, reproducible from the run id; or
* a **host** number — produced in the development sandbox with `g++ -std=c++20
  -O1` against the Qt-free core only.

There are no device numbers in this document. None were taken, and none are
claimed.

---

## 1. What was built, in one paragraph

An animator selects an exposure in the X-sheet, opens the artwork of *that*
drawing, draws, and comes back to the same sheet position with the preview of
that drawing updated. Blank, held, missing and undrawn cells are answered
instead of opening an unrelated page. The sheet shows a cached preview of every
registered drawing, invalidated by the document's own history rather than by a
list of call sites. A dirty document refuses to disappear without a Save /
Discard / Cancel decision, including a save that fails. Drawings can be copied,
renumbered and stepped through, undoably, without a second document model, a
second history stack or a second copy of any artwork.

Nothing in this phase rewrote the document model, the X-sheet engine, the
history system or the renderer. `src/core` remains Qt-free.

## 2. Files and architecture

| File | What it is now |
| --- | --- |
| `src/core/doc/history.h/.cpp` | `stateRevision()` — a counter bumped on every push, undo and redo; `EditKind::DrawingCopy`, `EditKind::DrawingNumber`; `Edit::sequence` (so `isClean()` cannot be fooled by a redo); `markClean()`, `isClean()`, `trimmedCount()`. The one place that knows what "changed" means. |
| `src/core/doc/animation_ops.h/.cpp` | `copyDrawing` (new artwork page + registered drawing + exposure, **one** history entry) and `renumberDrawing` (keeps the drawing id, so holds follow), `drawingNumberAvailable` (duplicate and zero numbers refused before anything is touched). |
| `src/core/canvas/thumbnail.h/.cpp` | Qt-free preview renderer reusing `Compositor` at 112×158 max, sparse (ink tiles only), plus the LRU cache: **6 MiB / 256 entries**, keyed by page + revision. |
| `src/ui/qml/thumbnail_provider.h/.cpp` | `QQuickImageProvider` keyed by the *provider id* (`<page>/<revision>`); `publish`, `trim`, `published`, `failures`. |
| `src/ui/qml/workspace_bridge.h/.cpp` | `openSelectedArtwork`, `canOpenArtwork`, `returnToSheet`, `showingArtwork`, `openedDrawingLabel` — the navigation contract QML calls. |
| `src/ui/qml/controller.h/.cpp` (`SheetController`) | `selectionSpot`, `selectedDrawing` (the cell state machine), `rememberSheetPosition` / `returnToRememberedPosition`, `selectPreviousDrawing` / `selectNextDrawing`, `copySelectedDrawing`, `renumberSelectedDrawing`, `rebindKeepingSelection` / `restoreSpot`, `reloadEverything`. |
| `src/ui/qml/canvas_controller.h/.cpp` | `pageArtworkRevision` derived from `History::stateRevision()`; one `historyChanged → dirtyChanged` connection; `dirty()` = `!history.isClean()`. |
| `src/ui/qml/XSheetView.qml` | Preview gutter, `thumbWidth`, number after the gutter, hold marker, dashed outline for undrawn, cell tapping and scrolling. |
| `src/ui/qml/IllustrationWindow.qml` | `artworkBanner` + `openedDrawingLabel` + `returnToSheetButton`; `unsavedDialog` (Save / Discard / Cancel) reached from close, New and Open through one `runPending(action)`. |
| `src/ui/qml/workspace_binding.h` + `main.cpp` | `GuardedQuickView : QQuickView` — `closeEvent` asks the controller first; provider registered before the QML is loaded. |
| `tests/unit/workflow_test.cpp` | Qt-free core gate: **110 checks** across G1–G6 (navigation, cell states, thumbnails, cache, dirty, copy/renumber, save/reopen, numbers). |
| `tests/qml/workflow_test.cpp` | Runtime suite `workflow_ui_test`: 7 cases + init/cleanup, driven through the real QML window. |
| `.github/workflows/xsheet-ci.yml` | The two suites run directly and verbosely; a dedicated early step prints the per-case evidence and the totals. |

Design decisions worth restating, because they are what keeps the directive's
restrictions:

* **One rendering path.** A preview is the page composite from `Compositor`,
  the same code the canvas uses. A preview can disagree with the canvas only if
  the canvas is wrong.
* **One definition of "changed".** The preview URL and the dirty flag are both
  derived from `History`. Thumbnail work calls no history method, so cache
  activity can never mark a document dirty.
* **One owner of a drawing.** `AnimationLink` maps drawing id → artwork page
  id, as before. Copying a drawing creates a page and a link; it never shares
  one.

## 3. Navigation (§2, G1)

Selecting a cell and asking for its drawing resolves through one state machine
(`SheetController::selectedDrawing`):

| Cell | `state` | What opening does |
| --- | --- | --- |
| empty | `blank` | refused, message says the cell is empty, page unchanged |
| first frame of a drawing with artwork | `drawn` | opens that artwork page |
| second or later frame of the same drawing | `held` | opens that drawing's artwork (it *is* the drawing) |
| drawing registered, no artwork page | `undrawn` | refused, message names the drawing number |
| exposure points at a drawing id that is not registered | `missing` | refused, message names the id |

Opening remembers the sheet selection, the playback frame, whether playback was
running and the first visible row; `returnToSheetButton` goes back to all four.
The artwork workspace shows a banner naming the drawing that was opened, so the
artist is never guessing which of five similar drawings is on screen.

Evidence: `openArtworkFromExposure` (drawn cell, stroke, return, relationship
intact, one `Stroke` on the undo stack) and
`refusesBlankHeldMissingAndUndrawn` (all four refusals, page id unchanged, the
document still validates). Both are runtime QML cases, not core assertions.

## 4. Thumbnails (§3, G2)

* **Keying.** `image://koma-thumb/<pageId>/<revision>`; revision is
  `History::stateRevision() * 1000003 + per-page bump`. Editing any page
  changes the number, so a stale preview cannot be shown after an edit — and no
  call site has to remember to invalidate anything.
* **Which cells.** A preview only on a drawing's first frame. A hold is the same
  drawing; repeating its preview down ten rows would claim otherwise.
* **Cost.** Sparse composite of ink tiles only, never the whole page, never the
  full-resolution artwork, at 112×158 maximum.
* **Memory.** LRU, 6 MiB / 256 entries (≈ 70 previews of 112×158 RGBA). The
  provider keeps its own bounded map and trims it.

Measured (CI, runtime): preview **112×84 px = 37 632 bytes**, cache **37 632 of
6 291 456 bytes** after the first drawing, **4 renders in total, none for the
scroll** — five pumps plus a fresh cell query after the edit re-render nothing.
Measured (host, core): **0.042 ms** per preview; 48 drawings **1.8 ms** first
pass, 48 previews, **2940 KiB** (≈ 61 KiB each); cached lookup **0.0000 ms** over
**960** scroll queries, 960 hits.

Honest weak spot: the large-sheet scroll is measured at the core level (960
queries) and in the QML view on small sheets, not through the QML view on a
200-row sheet. See §9.

## 5. Unsaved work (§4, G3)

`dirty()` is `!History::isClean()`. `markClean()` is called only after a file
was actually written. A failed save leaves the document dirty (asserted). Thumbnail
and cache work never calls into history, so it cannot dirty a document.

The prompt is one dialog with **Save / Discard / Cancel**, opened by close, New
and Open alike through `requestReplaceDocument(action)`:

* **Cancel** leaves the document, its history and its page untouched.
* **Discard** is explicit; only then does the window close or the document get
  replaced.
* **Save** must succeed; a failed save answers nothing and keeps asking.

Several changes produce one prompt per decision, not one per stroke.

Bug found and fixed here, worth recording because it was invisible: a stroke
commits with `historyChanged` only (deliberately — a stroke must not repaint the
whole viewport), so `dirty()` and the artwork revision never moved on the
commonest edit in the application. Fixed by deriving both from
`History::stateRevision()` and connecting `historyChanged → dirtyChanged` once,
instead of adding a full repaint to `endStroke`.

Evidence: `unsavedWorkSaveDiscardCancel` (clean close asks nothing; dirty close
asks; Cancel keeps it dirty with its history; a save to
`/nonexistent-directory/...` fails and stays dirty; a save to a real path writes
15 377 bytes and clears the flag; discard closes) and
`replacingTheDocumentAsksOnce` (two edits → one prompt; New with unsaved work
asks; Cancel keeps page 1 and its undo history).

## 6. Drawing operations (§5, G4)

* **Copy.** `ops::copyDrawing` builds the artwork page, the drawing registration
  and the exposure on copies first; a rejected copy leaves no trace. One history
  entry (`Copy drawing`) carries all three, so undo cannot leave the registry
  and the cells disagreeing. Nothing is shared with the source page.
* **Renumber.** The drawing keeps its id, so every hold that points at it
  follows; a number already in use, or zero, is refused with a message; a no-op
  renumber records no history.
* **Previous / next drawing** step over holds to the next *different* drawing.
* **Duplicate and invalid references** are defined before implementation:
  duplicates refused, zero refused, unregistered ids reported as `missing`
  rather than silently creating a drawing.

Evidence: `drawingOperationsThroughTheSheet` (copy through the toolbar grows the
project by one page; the new drawing becomes the selection; one undo removes
page, registration and cell; redo restores them; renumber to 77 through the
field; a duplicate number is refused; prev/next skip the hold; undo/redo of the
renumber; save and reopen at 405 bytes with the number and its artwork page
intact) and the core `workflow_test` copy/renumber section.

## 7. Input (§6)

No new input path was added and none was removed. Mouse and keyboard keep their
desktop behaviour; cell tapping, scrolling and the touch targets of the new
buttons are QML `TapHandler` / `MouseArea` as the rest of the sheet already was.
The runtime suite drives mouse input through the real window (QTest has no
stylus in this harness). **This phase makes no new stylus claim**, and none of
the touch or stylus behaviour was re-measured on a device.

## 8. Gates

| Gate | Status | Evidence |
| --- | --- | --- |
| G1 navigation | **passed (host)** | `openArtworkFromExposure`, `refusesBlankHeldMissingAndUndrawn` — drawn, blank, held, missing, undrawn, with the page id checked after every refusal |
| G2 thumbnails | **partly passed** | correctness, invalidation, memory bound and "no re-render on scroll" asserted in `thumbnailsAppearAndInvalidate` and in the core suite (960 cached queries, 6 MiB bound). Large-sheet scrolling is *not* exercised through the QML view. |
| G3 dirty state | **passed (host)** | `unsavedWorkSaveDiscardCancel` (close, save, failed save, discard), `replacingTheDocumentAsksOnce` (New with unsaved work, one prompt, Cancel) |
| G4 drawing operations | **partly passed** | copy, renumber, prev/next, undo, redo, save/reopen all asserted. "Assign" a drawing to another cell exists only as `setCell`; there is no new assign UI. |
| G5 end to end | **passed (host)** | `fullWorkflow`: multipage project saved and reopened → Animate → exposure → artwork → stroke → return → preview updated → exposures changed → undo/redo → save and reopen → every relationship checked (5 pages, drawings 1 and 2, artwork page 4) |
| G6 performance | **host numbers only** | §4 and §10. No device numbers exist. |

## 9. Known limitations

1. **No device qualification.** No run on the Redmi Pad SE, no APK, no Android
   numbers. All runtime evidence is the offscreen Qt platform on the CI runner.
2. **Thumbnail rendering is synchronous on the GUI thread**, inside the
   visible-window query. It is bounded (visible cells only, first frames only,
   0.04 ms per preview on the host, LRU-capped) but it is not a worker thread; on
   a slow device a large sheet of fresh drawings is unmeasured.
3. **Large-sheet scrolling with previews** is measured in the core (960 cached
   lookups, 0.0000 ms each) and on small sheets in QML, not through the QML view
   at 200+ rows.
4. **Copy takes over the source cell.** The copy is exposed where the source was;
   the source drawing stays registered and returns when the copy is undone.
   Other holds of the source keep pointing at the source. This is deliberate (a
   copy is the drawing you now work on) but it is a behaviour choice, not a
   convention inherited from OpenToonz.
5. **Selection restoration** after an edit, undo or redo keeps the spot only on
   the same page; a page change still starts from the clamped frame.
6. **One remembered position.** Returning to the sheet restores the last
   remembered spot and first visible row, not a stack of them.
7. **Annotation budget.** The GitHub annotations that carry the runtime evidence
   are capped per check run; in the run quoted below the totals line of
   `workflow_ui_test` fell outside the cap while every per-case line and the
   `exit 0` line were inside it.

## 10. Test results

**Core (host, Qt-free).** `g++ -std=c++20 -O1 tests/unit/workflow_test.cpp`
against the core objects: **110 checks, 0 failures**, in the seven groups
`G1 exposure → artwork`, `G4 copy`, `G4 renumber`, `G4 copy/renumber survive
save and reopen`, `G3 dirty state`, `G2 thumbnails`, `G6 workflow numbers`.

**Runtime (CI, offscreen Qt).** All **21** steps of run **48402030955** succeeded
on commit `a463763`, including `Workflow evidence (direct, verbose)`,
`Qt-free core, bridge and QML runtime tests`,
`Canvas input, vector and performance tests`,
`Shared document and workspace integration test` and both benchmarks.

`workflow_ui_test` — 7 cases + init/cleanup, `exit 0`, with the line each case
printed (verbatim from run 48399732216, the same cases and the same result in
48402030955):

```
workflow: exposure row 0 (drawing 1 ) -> artwork page 2 -> one stroke -> back to sheet page 1
workflow: blank, held, missing and undrawn cells all refused, pages kept: 2
workflow: preview 112 x 84 px, 37632 of 6291456 bytes cached, 4 renders in total, none for the scroll
workflow: close prompts - save wrote 15377 bytes and cleared the dirty state, a failed save kept it, discard closed it
workflow: two edits, one prompt; New with unsaved work asked and Cancel kept page 1 and its history
workflow: copied to number 2 then 77, undo and redo kept every link; reopened from 405 bytes
workflow: end to end - 5 pages, drawings 1 and 2 reopened, artwork page 4
```

For the six-case version of the suite the totals line read **`Totals: 8 passed,
0 failed, 0 skipped, 0 blacklisted, 4198ms`** (run 48398434628). With the
seventh case added the suite still exits 0 and every case line is present; the
aggregate line for that run fell outside the annotation cap (§9.7), so the count
is reported here as *seven cases, exit 0*, not as a totals string.

`workspace_test` — **`Totals: 5 passed, 0 failed, 0 skipped, 0 blacklisted`**.

This report itself was committed as `c3953c05` (documentation and a CI comment
only, no product code) and built and tested in run **48403434365**: 21/21 steps
green.

## 11. What was deliberately not done

* No APK, no device run, no Android performance claim.
* No second document model, no second history stack, no duplicated artwork, no
  eager full-page loading, no eager previews for invisible rows.
* No renderer rewrite: previews reuse `Compositor`; the canvas still paints
  from dirty rectangles and `endStroke` still does not repaint the viewport.
* No unrelated feature expansion: no drawing-management panel, no exposure
  tools beyond what §5 asked for, no new engine operations exposed to QML.

## 12. Completion standard

> An animator can move between an X-sheet drawing and its artwork, manage that
> drawing's exposures, and safely save without losing work.

On the host, with the offscreen Qt platform, this holds end to end
(`fullWorkflow`). On a device it has not been shown, and this report does not
claim it.
