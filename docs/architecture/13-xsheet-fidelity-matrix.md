# 13 — X-Sheet Fidelity Matrix (OpenToonz reference → Koma-San)

**Purpose:** fix, before implementation, *which* OpenToonz X-sheet behaviours
Koma-San must reproduce, at what fidelity, and where we deliberately differ.
Parity claims are gated by [`16-verification.md`](./16-verification.md) —
never by matching function names.

**Reference build:** `opentoonz/opentoonz` @ `9392ed5b`
([`11`](./11-opentoonz-xsheet-investigation.md) has the full audit).

Fidelity levels:

| Code | Meaning |
|---|---|
| **E** | Exact behaviour: same result for the same operation sequence |
| **Q** | Equivalent: same user-visible result, different internal representation |
| **D** | Deliberate divergence: documented, with rationale |
| **P** | Planned: in the model/roadmap, not in v1 |
| **X** | Out of scope: will not be implemented |

---

## 1. Exposure and identity

| # | Behaviour | OpenToonz reference | Koma v1 | Level |
|---|---|---|---|---|
| 1 | A cell references a drawing, not an image copy | `TXshCell{m_level, m_frameId}` (`txshcell.h`) | `Exposure{level, drawingId}` | **Q** |
| 2 | A hold is the same drawing referenced by consecutive frames | repeated `TXshCell`, collapsed by `reframeCells` | repeated `DrawingId` in consecutive slots | **E** |
| 3 | Empty cell is a distinct state | `TXshCell::isEmpty()` | `Exposure::Kind::Empty` | **E** |
| 4 | Drawing identity independent of exposure | `TXshSimpleLevel` frame ids | `Drawing{id, number}` registry per level | **E** |
| 5 | Two exposures of one drawing are never separate drawings | implied by `TXshCell` equality | enforced by type + invariant tests | **E** |
| 6 | Cross-level cell reference (sub-x-sheet, mixed column) | `TXshCell` carries its own level pointer | `LevelRef` can express it; **drawing levels only in v1** | **D** (see §7) |
| 7 | Column types: drawing / sound / zerary FX / mesh / palette / child | `TXsh*Column` hierarchy | `LevelKind` reserves the kinds; no implementation | **X** |

## 2. Selection and navigation

| # | Behaviour | OpenToonz reference | Koma v1 | Level |
|---|---|---|---|---|
| 8 | Rectangular cell-range selection | `TCellSelection::Range` (`cellselection.h`) | `CellRange` + `SelectionState` | **E** |
| 9 | Corner order is irrelevant (normalised) | `selectCells(r0,c0,r1,c1)` normalises | `CellRange` normalises on construction | **E** |
| 10 | Row and column (all-levels) selection | `selectRow`, `isRowSelected`, column header | `selectRows`, `selectLevel` | **E** |
| 11 | Current cell / active cell distinct from range | viewer cursor + selection | `SelectionState{anchor, active, range}` | **E** |
| 12 | Keyboard navigation, extend selection | XsheetViewer key handling | controller + `moveCursor/extendTo` | **Q** |
| 13 | Frame/play-range navigation | `TFrameHandle`, `getPlayRange` | `PlaybackState{frame, range, step}` | **Q** |
| 14 | Frame tags / navigation tags | `NavigationTags`, `toggleTaggedFrame` | — | **P** |
| 15 | Mouse, touch and stylus interaction | mouse only | QML handlers; touch/stylus are new capability | **D** (new) |

## 3. Editing operations

| # | Behaviour | OpenToonz reference | Koma v1 | Level |
|---|---|---|---|---|
| 16 | Set / overwrite a cell | `TXsheet::setCell` | `ops::setCell` | **E** |
| 17 | Insert frames (shift down) | `insertCells` | `ops::insertFrames` | **E** |
| 18 | Remove frames (shift up) | `removeCells` | `ops::removeFrames` | **E** |
| 19 | Clear cells (leave holes) | `clearCells` | `ops::clearFrames` | **E** |
| 20 | Copy / cut | `copyCells`, `cutCells` | `CellClipboard::copy/cut` | **Q** |
| 21 | Paste (insert) with shifting | `pasteCells` | `paste(mode=Insert)` | **E** |
| 22 | Paste overwrite | `overWritePasteCells` | `paste(mode=Overwrite)` | **E** |
| 23 | Paste drawing numbers only | `overwritePasteNumbers` | `paste(mode=NumbersOnly)` | **Q** |
| 24 | Paste as duplicates (new drawings) | `pasteDuplicateCells` | `paste(mode=Duplicate)` — explicit drawing creation | **Q** |
| 25 | Drag/move cell block | `xshcellmover.cpp`, `LevelMoverTool` | QML drag → `ops::moveCells` | **Q** |
| 26 | Drag-extend / shorten a hold | `LevelExtenderTool` | `ops::extendHold` / `shortenHold` | **E** |
| 27 | Reverse | `TXsheet::reverseCells` | `ops::reverse` | **E** |
| 28 | Swing | `TXsheet::swingCells` | `ops::swing` | **E** |
| 29 | Step (repeat each run n×) | `TXsheet::stepCells` | `ops::step` | **E** |
| 30 | Increase / decrease step | `increaseStepCells`, `decreaseStepCells` | `ops::increaseStep`, `decreaseStep` | **E** |
| 31 | Each (sample every n-th row) | `TXsheet::eachCells` | `ops::each` | **E** |
| 32 | Roll up / roll down | `rollupCells`, `rolldownCells` | `ops::rollUp`, `ops::rollDown` | **E** |
| 33 | Reframe at step, optional blank spacing | `reframeCells` | `ops::reframe` | **E** |
| 34 | Reframe with empty in-betweens | `reframeWithEmptyInbetweens` | — | **P** |
| 35 | Time stretch (integer rescale) | `TXsheet::timeStretch` | `ops::timeStretch` | **E** |
| 36 | Reset step (collapse runs to one) | `resetStepCells` | `ops::resetStep` | **E** |
| 37 | Autoexpose by drawing numbers | `incrementCells` | `ops::autoExpose` | **Q** |
| 38 | Duplicate a cell pattern to a row | `duplicateCells` | `ops::duplicateTo` | **E** |
| 39 | Duplicate frames as *new drawings* | `duplicateFrames` (cellselection) | `ops::duplicateDrawings` | **P** |
| 40 | Create blank drawing | `createBlankDrawing` | `ops::createBlankDrawing` | **Q** |
| 41 | Rename cell / drawing | `renameCells` | `ops::renameDrawing` | **Q** |
| 42 | Renumber drawings in a column | `dRenumberCells` | — | **P** |

## 4. Columns, levels, timing, playback

| # | Behaviour | OpenToonz reference | Koma v1 | Level |
|---|---|---|---|---|
| 43 | Insert / remove / move column | `insertColumn`, `removeColumn`, `moveColumn` | `ops::insertLevel`, `removeLevel`, `moveLevel` | **E** |
| 44 | Column visibility, lock, opacity | `TXshColumn` flags | `Level{visible, locked, opacity}` | **Q** |
| 45 | Merge columns | `mergecolumns.cpp` | — | **P** |
| 46 | Chain / link columns | `makeColumnLinkTool` | — | **P** |
| 47 | Scene FPS and frame count | `TFrameHandle::m_fps`, `updateFrameCount` | `Scene{fps, frameCount()}` | **E** |
| 48 | Playback at scene FPS honouring holds/blanks | `TFrameHandle` + viewer clock | `PlaybackState` + `visibleAt()` | **Q** |
| 49 | Onion skin, fixed + mobile markers | `OnionSkinMask` (`m_fos`, `m_mos`) | counts-based v1; markers **P** | **Q** |
| 50 | Onion skin fade curve (0.35…0.95 by thickness) | `getOnionSkinFade` | identical formula, ported constants | **E** |
| 51 | Onion skin per-frame toggle / opacity override | `setFos/setMos`, `setFosOpacity` | — | **P** |
| 52 | Shift & trace ghost transforms | `ShiftTraceStatus` | — | **X** (no stage transforms) |
| 53 | Undo/redo per operation | `TUndo` subclasses | transaction primitives per command | **Q** |
| 54 | Undo history grouping | `TUndoManager` | `UndoStack` with labels; grouping **P** | **Q** |
| 55 | Sound columns, scrubbing, lip sync | `txshsoundcolumn.cpp` | — | **X** |
| 56 | Expressions in cells | `txsheetexpr.cpp` | — | **X** |
| 57 | X-sheet PDF export | `exportxsheetpdf.cpp` | — | **P** |
| 58 | Notes column | `txshnoteviewer` | — | **P** |

## 5. Invariants that must hold after every operation

These are what "a serious X-sheet" means, and all of them are tested:

1. **No duplicate drawings.** Exposure edits never clone a drawing; the
   drawing count changes only in explicitly drawing-creating operations.
2. **Holds survive round-trips.** Exposures of the same drawing remain the
   same id; `reframe(step=1)` is the identity.
3. **Insert/remove are inverses.** Inserting n frames then removing n at the
   same row restores the exact prior sheet.
4. **Clear ≠ remove.** Clearing leaves holes; removing shifts rows.
5. **Bounds are clamped, not wrapped.** Row indices ≥ 0; level indices valid;
   operations on empty ranges are no-ops, never crashes.
6. **Undo restores byte-identical state**, including per-level length and
   scene length.
7. **Selection never mutates data**, and normalises corners.
8. **No hidden state.** After any sequence, the cached row counts equal
   recomputation from the exposure vectors.

## 6. Behaviours we cannot reproduce (stated plainly)

| Behaviour | Why |
|---|---|
| Sound column playback and scrubbing | No audio engine in Koma-San v1 (Charter I); the timing model is frame-based only. |
| FX / zerary / mesh / palette columns | Those are compositing and asset systems outside the initial scope; `LevelKind` reserves the values but nothing implements them. |
| Cross-level cells / sub-x-sheets | OpenToonz cells carry their own level, enabling nested sheets. Koma-San exposure is `level → drawing`; supporting nesting later uses `LevelRef` without breaking v1 sheets (see [`15`](./15-xsheet-data-model.md)). |
| Per-column stage objects, cameras, peg bars | Koma-San has no stage graph; adding it is a separate architectural decision, not an X-sheet feature. |
| Shift & trace ghost transforms | Depends on the stage graph. |
| Exact widget-level interaction (drag handles, context menus) | Our UI is QML/tablet-first; the *operations* are preserved, the gestures necessarily differ. |

## 7. Documented divergences (and why they are better for Koma-San)

| Divergence | Rationale |
|---|---|
| **8-byte fixed cell** instead of pointer + `TFrameId` (with `QString`) | Cache-friendly, no per-cell heap, trivially serialisable, and the drawing/level identity stays explicit. See [`14`](./14-xsheet-optimisation.md). |
| **Explicit `Empty` exposure** rather than "level pointer is null" | Distinguishes blank from unset in serialisation and makes blank-frame semantics testable. |
| **Undo primitives, not full-sheet snapshots** | O(edited range) memory; the sheet can be 10⁶ cells. |
| **Selection as plain value state in the core** | Testable without a widget; the QML view observes it. |
| **No drawing creation inside exposure ops** | Guarantees invariant 1 mechanically, instead of relying on discipline. |
| **`timeStretch` clamps the resample index** | Upstream computes `round(i*old/new)` and indexes a `new TXshCell[old]`; for 3→6 that reads `cells[3]` of a 3-element array (out-of-bounds). Koma-San clamps to `old-1`. Visible effect: the last frame repeats the last source cell instead of reading garbage. |
| **`CellRange::none()` instead of an "invalid" `CellPosition`** | Upstream signals an empty intersection with an invalid position; a normalising range type cannot represent that, so emptiness is explicit and testable. |
| **`autoExpose` implemented as a rebuild, not in-place insert/remove** | Same alignment rule for ordered columns (run of N lasts until M starts), but one contiguous span replacement instead of O(runs) splices; a non-ordered column is a documented no-op, as upstream's boolean failure is. |
| **Cross-level paste creates one drawing per distinct source drawing** | Upstream cells carry their own level so a paste can keep pointers; Koma-San pastes *into a column*, so it copies artwork — once per distinct drawing, never once per cell. |

## 7a. Implementation status (measured, 2026-12-08)

The matrix above is the *plan*; this table is what is actually in the tree. A row
is "ported" when the Koma-San function exists **and** a test covers it; a row
marked as executed in CI was exercised by a compiled, running binary, not only
by a headless assertion.

| Matrix rows | Koma-San implementation | Test |
|---|---|---|
| 1–5 | `Exposure`, `Drawing`, `Level` (registry sorted by id) | `testLayout`, `testSingleCell`, `testLongHold`, `testRepeatedReferences` |
| 8–11 | `CellRange`, `SelectionState` | `testSelection`, `testViewWindow` |
| 16–19 | `ops::setCell/insertFrames/removeFrames/clearFrames` | `testClearVersusRemove`, `testInsertRemoveInverse`, `testBounds` |
| 20–23 | `copy`, `paste(Insert/Overwrite/NumbersOnly)` | `testClipboard`, adversarial paste storms |
| 25 | reverse | `testReverse` |
| 26 | swing | `testSwing` |
| 27–30 | step, each, rollup, rolldown | `testStepAndEach`, `testRoll` |
| 31–33 | reframe, timeStretch, resetStep | `testReframe`, `testTimeStretch`, `testResetStep` |
| 34–35 | increase/decrease step | `increase_step.parity`, `decrease_step.parity`, `testParityFixtures` |
| 36–37 | extendHold, autoexpose | `testExtendHold`, `testAutoExpose` |
| 38–40 | drag-move (new `ops::moveCells`), duplicate, copy/paste across levels | `testMoveCellsSameLevel`, `testMoveCellsCrossLevel` |
| 41–44 | level insert/remove/move, rename (now undoable) | `testLevels`, rename case in `testAdversarialSequence` |
| — | view contract (`view.h`): cell classification, windows, hit test, change→span | `testViewWindow` |
| — | QML workspace + C++ bridge (docs 17): selection, drag-move, insert/remove, clipboard, patterns, undo/redo, playback, error reporting, save/reopen | `controller_test` (6 cases), `view_test` (6 cases) — **executed in CI with Qt 6.12.1** |

Still open from the plan: frame tags (14), the keyboard controller (12 — the
window exists now, the key handling does not), sound/FX/mesh/palette columns (7,
out of scope) and everything gated by G6.

The interface row is the one that changed on 2026-12-08: the bridge and the QML
are no longer a contract, they are a running application whose behaviour is
asserted by tests that send real pointer events and read back the document.

## 8. What "fidelity" will be claimed, and when

- Until the human verification pass (gate **G6**, [`16`](./16-verification.md)
  §6) the status of every **E** row is *"ported, fixture-derived"*.
- Release notes may say "OpenToonz-compatible X-sheet operations" only after
  G6 for the operations systematically compared.
- Any row that fails G6 is demoted to **D** with a written explanation, not
  quietly dropped from this table.
