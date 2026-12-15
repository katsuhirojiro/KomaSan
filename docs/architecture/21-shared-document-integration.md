# 21 — Shared document and workspace integration

**Status:** implemented, measured and green. Evidence: CI run `48371990942` at
commit `91eeb4a` on this branch — all 20 steps succeeded, including the two new
suites (`integration_test`, `workspace_test`). Host numbers only: no Android device has
run this, and the APK restriction is still in force.

**What this phase was for:** the illustration canvas, the storyboard pages and
the X-sheet had each become real, and each was still *its own program*: one
document for drawing, a second authoritative sheet object for animation, two
undo stacks, two entry points (`--illustration` and the bare X-sheet window).
This document records the audit that found that, the model that replaced it, and
the evidence that the three now behave as one application.

---

## 1. Audit, before any change

The audit was done against the working tree at `246c855`, not against earlier
reports. What was actually there:

| Area | Reality in the tree | Verdict |
|---|---|---|
| `doc::Document` | pages, layers (raster / vector / template), assets by reference, metadata, validation | real, Qt-free |
| Raster artwork | sparse 64×64 tiles, per-layer `RasterImage`, tile cache | real, tested (`canvas_test`, dashboards in docs 19/20) |
| Vector artwork | `VectorStroke` + points on vector layers, editing, selection, transforms | real, tested core and runtime |
| History | one `doc::History` for pixels, vectors and *structure* (page/layer add/remove/move/rename) | real — but animation was not in it |
| Multipage | `addPage`/`duplicatePage`/`movePage`/`removePage`, independent artwork | real |
| Storyboard templates | `assets` + locked template layers pointing at one asset, `createStoryboard`, refusal to delete a referenced asset | real — **no import path from an image file, no page manager UI** |
| `.koma` | versioned, CRC-checked container; pages, layers, raster, vector, assets; per-page `XSHT` | real, round-trip tested |
| X-sheet engine | `Scene`/`Level`/`Exposure`, ops, transactions, its own undo stack, virtualised view queries | real, 15 474 core checks |
| `SheetController` | a QML bridge that owned `SheetEngine` → **its own `Scene` and its own undo stack** | **competing authoritative document** |
| `Page.sheet` | `std::vector<std::uint8_t>` — the serialised sheet, opaque to the document | the document could not validate, undo or even read what it stored |
| Workspaces | `--illustration` → canvas window; no argument → X-sheet window; `--storyboard N` → canvas on N pages | **two programs, one document each** |
| Sheet ↔ artwork | none: an exposure referenced a `DrawingId` that no page, layer or file section explained | **drawings had no artwork anywhere** |

Four defects followed directly from that, and each is what this phase fixed:

1. The document held animation it could not validate, and the animation held a
   copy of itself that the document could not see. Two saves, two histories,
   two answers to "what is this project".
2. Undo in the canvas and undo in the sheet were different stacks with different
   labels, so "undo" meant two things depending on the last window you touched.
3. An X-sheet exposure named a drawing that had no artwork: the animation
   environment could time drawings nothing could draw.
4. Nothing in the application could import a reference image or navigate pages,
   even though the data model supported both.

Nothing was rewritten to fix this: the sheet engine, the tile renderer, the
stroke pipeline and the container kept their implementations and their tests.

---

## 2. One document owns the sheet

`Page` now carries the sheet as a **live, typed scene**:

```cpp
std::optional<anim::Scene> scene;          // the page's X-sheet, or nothing
std::vector<AnimationLink> drawingLinks;   // drawing id -> page with the artwork
```

* **Optional.** An illustration page pays nothing: no scene, no rows, no link
  table. Animation is attached to the page that needs it (`enableAnimation`),
  not to every page.
* **Typed.** The document validates it (`anim::validate` plus the link rules in
  `Document::validate`), so a project that would not survive a round trip cannot
  be written at all.
* **The engine edits it in place.** `SheetEngine::bindScene` points the existing
  engine at the document's scene. The engine keeps all of its operations,
  transactions and view queries; what it no longer keeps is a private copy of
  the document.

### Drawings, exposures and holds

The sheet owns **drawing identity** (`anim::DrawingId` — what an exposure names).
The document owns **artwork**, which lives in exactly one page, bound by
`AnimationLink`. Consequences, each of them a test:

| Concept | Representation | Memory |
|---|---|---|
| Blank cell | no exposure (`Exposure::blank()`) | 8 bytes |
| Exposed drawing | exposure → registered drawing id → link → one artwork page | 8 bytes per cell |
| Held frames | consecutive exposures with the *same* drawing id | 8 bytes per cell, **no artwork copied** |
| Registered but not drawn yet | drawing in the column's registry, no link (`artworkPageFor() == 0`) | 0 bytes of pixels |
| Missing drawing | exposure naming an id the column does not know — refused by `anim::validate` | — |

Those five states are what the directive calls "blank, missing and held retain
their distinctions"; the first four are separately asserted in
`integration_test::testUnifiedDocument`.

Two rules keep the graph honest:

* A page that an X-sheet still links **cannot be deleted** — the same rule as
  assets, so an exposure can never point at nothing. It is enforced in
  `Document::removePage` *and* in the operation layer the UI calls
  (`doc::ops::removePage`), because either one alone would have left a path that
  skipped the rule (the UI's path did, until `integration_test` was written).
* A link must name a drawing its own sheet has, and an existing page
  (`Document::validate`), so a corrupt or doctor-ed file is refused rather than
  loaded into a broken graph.

---

## 3. One history

`doc::History` gained three edit kinds and the sheet controller records into it:

| Kind | Payload | When |
|---|---|---|
| `SheetCells` | the cells that differ, addressed by **level id** and row | setting a cell, holding, erasing, pasting — the common case |
| `SheetScene` | the two serialised scenes | a column appeared or vanished, a rename, enabling a page's X-sheet |
| `SheetLink` | `(sheet page, drawing, before page, after page)` | pointing a drawing at its artwork |

`SheetEditRecorder` is the bridge: it snapshots the scene before an operation and
diffs it afterwards. Value changes become one `SheetCells` edit (96 entries cost
3.00 KiB in the measurement below); a change of *shape* becomes one `SheetScene`
edit, because a cell patch cannot express a column appearing.

`SheetEngine::setUndoTracking(false)` is set while bound, so there is exactly one
user-visible stack. The controller's `canUndo`/`undoLabel`/`undo` read the
**document's** history, which is why the sheet reports `"Stroke"` after a stroke
drawn on the canvas and the canvas reports `"Set Cell"` after a cell edit — both
asserted in `workspace_test::workspacesShareOneDocument`.

Rules kept from the earlier phase and re-verified: one logical action per entry,
no entry for an operation that changed nothing, ids (not indices) in every
payload, and a byte budget that drops the oldest entries first.

---

## 4. Persistence

The container keeps its shape and gains one section:

* `XSHT` still stores the serialised `anim::Scene` bytes — a format-2 file reads
  back into the same structure it always described;
* `ALNK` (new, format 3) stores `(pageIdx, drawingId, artworkPageId)` triples;
* `kKomaFormatVersion = 3`, `kMinReadableVersion = 2`: version 2 opens without
  links, version 1 and unknown versions are refused with the version in the
  message.

Rejections tested in `integration_test::testPersistenceAndRejection`:

| Input | Result |
|---|---|
| Truncated file | refused, error names the byte |
| Flipped payload byte | refused by CRC |
| Version 99 | refused, message contains `99` |
| Document that would not validate (link to a missing page) | **not written at all** |
| `XSHT` bytes replaced with noise (CRC re-signed) | refused by the sheet decoder, not silently emptied |

---

## 5. Storyboard workflow

`CanvasController::importStoryboardTemplate(path, pages, w, h)`:

1. decode the image **once** (`QImage`, converted to RGBA8888),
2. store it as one `Document::asset`,
3. `createStoryboard(pages, w, h, assetId)` — N independent pages, each with its
   own raster layer and a locked template layer referencing that asset.

The image exists once in memory and once in the file; the pages carry a pointer.
`workspace_test::storyboardTemplateImportAndPageManager` drives this through the
page manager's own controls (a real mouse click on the import button), then
checks: 6 pages, 1 asset, 6 references, zero template pixels copied, independent
artwork on two pages, reorder/duplicate/delete, save and reopen with page ids,
names, artwork and references identical.

The page manager is a list plus eight controls (add, duplicate, delete, up, down,
page list with Open, the import panel, and a summary), all tablet-sized, and
nothing in it assumes a manga page: page size comes from the document, and
`createStoryboard` accepts any size the document can hold.

---

## 6. Three workspaces, one window

`IllustrationWindow.qml` now has a workspace bar (Illustration · Storyboard ·
Animate). It is one window with one `CanvasController` and one `SheetController`:

* entering **Animate** gives the current page an X-sheet if it has none
  (`ensureAnimationForPage`, one undoable `SheetScene` step) and shows the
  X-sheet of *that page*;
* entering **Storyboard** shows the page manager for the same pages;
* returning to **Illustration** shows the same artwork, because it never left.

The binding lives in `workspace_binding.h::followCanvasPage`, the single place
that knows about both controllers: on every document change it re-points the
sheet at the active page's scene. Re-pointing (rather than re-opening) matters —
adding a drawing appends a page, which can move the scene in memory; `attach()`
re-binds without resetting the frame or the selection, which is exactly the bug
that the first run of the runtime test caught.

Switching workspaces changes no document data, so there is nothing to discard and
nothing to prompt about; the test asserts the document object is the *same*
object and holds the same number of tiles before and after.

Two controllers, no cycles: `SheetController` knows the document and the history;
`CanvasController` knows the document and the history plus the canvas; the glue
header knows both.

---

## 7. Gates

| Gate | Status | Evidence |
|---|---|---|
| **G1** unified document | **pass** | `integration_test::testUnifiedDocument` (sheet owned by the page, validated with it, holds share one drawing, five cell states, deletion refused while linked); `koma_core` is Qt-free and links the sheet library *one way* |
| **G2** storyboard workflow | **pass** | core `testStoryboardWorkflow` + runtime `storyboardTemplateImportAndPageManager` (import 1 image → 6 pages, 1 asset, 6 references, independent drawing, reorder/duplicate/delete, save/reopen compare); deleting a page a sheet uses is refused on both paths, with no history entry left behind |
| **G3** workspace integration | **pass** | runtime `workspacesShareOneDocument` (draw → Animate → cell → Storyboard → pages → Illustration, same page id, same ink) |
| **G4** shared history | **pass** | core `testSharedHistory` (7 interleaved edits, 8 states, undo/redo walk both directions) + runtime undo of a cell from the sheet and of the whole stack from the canvas |
| **G5** persistence | **pass** | representative project (6 template pages + vector + animation with holds) round-trips to an identical hash; malformed/invalid inputs refused (`testPersistenceAndRejection`) |
| **G6** runtime | **pass** | `workspace_test`: real window, real mouse clicks on the workspace bar, the page manager and the import panel; page switching; X-sheet edits |
| **G7** performance | **partial — host numbers only** | see §8: page switch, 40-page save/reopen, sheet scrolling, sheet edits, history budget, workspace switch memory. No device numbers, no frame times under a real GPU, no felt latency |

G7 is *not* claimed as passed: the directive asks for page switching, large
multipage loading, save/reopen, memory, X-sheet scrolling and workspace switching
**on the target hardware**. What exists is the same set of measurements on the CI
host, plus structural assertions (one document, no copy per workspace). A 6 GB
tablet is not the CI host, and nothing here should be read as if it were.

---

## 8. Measurements (host, run `48371990942`)

From `integration_test` (Qt-free, `-O2` release build on the CI runner):

| Measurement | Result |
|---|---|
| Create 40-page board + 1 shared 640×480 asset | 0.02 ms |
| Pixels retained for 40 pages with a stroke on each | 920 tiles, 14.38 MiB (asset stored once: 1.17 MiB) |
| Page switch (lookup by id + hash of the page) | 0.0000 ms/page over 400 switches |
| Save 40 pages | 5.0 ms → 0.32 MiB |
| Reopen 40 pages | 7.8 ms |
| X-sheet edit (96-row, 3-column sheet) | 0.001 ms/edit |
| X-sheet undo | 0.000 ms/undo |
| X-sheet scroll window (24 rows × 3 columns, 400 steps) | 0.0007 ms per window, 28 800 cells queried, never the whole sheet |
| History budget 1 KiB | 32 of 96 entries retained, 1.00 KiB held (oldest dropped) |

From `workspace_test`: switching workspaces keeps the same document object and
the same tile count (printed as `workspace switch: same document, N tiles before
and N after`).

The numbers above are the *mechanism* costs — a lookup, a diff, an encode. They
say nothing about what a stroke costs to paint (docs 20 §6) or how the UI feels
on a tablet (docs 20 §8).

---

## 9. What is still missing or unverified

1. **No device run.** Memory stayed inside a 6 GB tablet's budget *on the host*;
   nobody has measured the app there. No APK was produced.
2. **Unsaved work.** Closing the application still asks nothing. Workspace
   switching cannot lose data (it changes none), but window close can.
3. **Drawing artwork from the X-sheet.** A drawing page is created
   (`newDrawingOnSheet`) and exposed in a cell, but the X-sheet does not yet
   *navigate* to that page's canvas, and holds are not shown as thumbnails.
4. **Exposure-level drawing workflows.** Copying a drawing (not a hold), renumbering
   drawings, "next/previous drawing" keys: the engine supports them, the workspace
   does not expose them yet.
5. **Storyboard thumbnails.** The page manager lists pages by name and index; it
   does not render a thumbnail of each page. That is the next visible improvement
   for a 40-page board.
6. **One at a time.** The application still runs one document per session;
   opening a second project replaces the first (with no prompt — see 2).
7. **History is not saved.** Undo/redo does not survive close/reopen, by design
   from the earlier phase; the document state does.
8. **Per-column names in the sheet UI.** Columns are `L1..Ln` until renamed; the
   engine supports names, the panel does not edit them yet.

---

## 10. Decisions recorded

* **[ADR-0012](../adr/0012-xsheet-owned-by-document.md)** — the X-sheet belongs to
  the document, drawings are pages bound by id, and the sheet's undo entries are
  recorded in the document history.
* Format change: `.koma` v3 with `ALNK`; v2 remains readable (ADR-0012 §4).
