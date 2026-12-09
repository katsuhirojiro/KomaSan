# ADR-0012: The X-sheet belongs to the document; drawings are pages

**Status:** Accepted (implemented; docs [`21`](../architecture/21-shared-document-integration.md))
**Date:** 2026-12-08
**Owner:** Document architecture (integration directive §3–§4, §7–§8)
**Supersedes in part:** ADR-0011 §1–§2 (the engine was the authoritative owner
of its own scene and undo stack; it is now a view onto the document's)

## Context

ADR-0011 made the X-sheet engine independent, testable and fast, and put its
`Scene` and its undo stack inside the engine. That was right while the sheet was
the only thing it served. Once the illustration canvas and the storyboard pages
shared one `doc::Document`, the arrangement produced three concrete faults:

1. **Two authorities.** `doc::Page::sheet` held the serialised bytes while
   `SheetEngine` held the live scene. The document could not validate, undo or
   query what it stored; the engine could not be saved by saving the document.
2. **Two histories.** Undo meant different things in the two windows.
3. **Drawings without artwork.** An exposure named a `DrawingId`; no page, layer
   or file section said where that drawing's pixels were.

## Decision

### 1. The page owns the sheet

`doc::Page` carries `std::optional<anim::Scene>` — the live scene, not a copy and
not a blob. It is optional so that an illustration page pays nothing, and typed
so that `Document::validate` can refuse a project that would not survive a save.

`SheetEngine::bindScene(Scene*)` points the existing engine at that scene. The
engine keeps its operations, transactions, view queries and 15 000 assertions;
what it gives up is ownership. `bindScene(nullptr)` restores the standalone mode
the sheet-only workspace and its tests still use.

### 2. A drawing is a page, bound by id

Artwork for a sheet drawing lives in one page of the same document, bound by

```cpp
struct AnimationLink { anim::DrawingId drawing; std::uint32_t artworkPageId; };
```

* identity stays with the sheet (`DrawingId`, what an exposure references);
* artwork stays with the document (a page, with its layers and history);
* a hold repeats the drawing id — 8 bytes per held cell, no copy of pixels;
* a page that is still linked cannot be deleted, so an exposure cannot dangle;
* a link must name a drawing its sheet has and a page that exists, so a file with
  a broken graph is refused at load.

Alternatives rejected: a second artwork container inside the sheet (duplicates the
layer/render/history machinery), storing artwork per drawing in the page's layers
(one page could not time two drawings independently), and `DrawingId == pageId`
(couples two allocators that must stay independent).

### 3. One history

Sheet edits are recorded into `doc::History` through `SheetEditRecorder`, which
diffs the scene around an operation: `SheetCells` for value changes (bounded by
what the artist touched), `SheetScene` for structural ones, `SheetLink` for
drawing bindings. `SheetEngine::setUndoTracking(false)` while bound, so there is
one user-visible stack. Entries address levels and pages by **id**, never index,
and an edit that changed nothing is not recorded.

### 4. Format

`.koma` v3 keeps `XSHT` as the serialised scene — byte-for-byte the same section a
v2 file has — and adds `ALNK` for the links. `kMinReadableVersion = 2`: a v2 file
opens without links. Unknown versions are refused with the version in the message,
which is the same policy as before.

## Consequences

* Saving the document saves the animation, and there is nothing else to save.
* Undo/redo works across drawing and animation, in the order the artist worked.
* Every page insertion can move the scene in memory, so the binding re-points on
  each document change (`workspace_binding.h`), and `attach()` re-binds without
  resetting the frame or selection.
* The document can now refuse a file whose animation graph is broken, which it
  could not even inspect before.
* `koma_core` depends on `koma_anim_xsheet` — one way only: the sheet knows
  nothing about documents, pages or artwork.
* The X-sheet engine's own undo stack is still compiled and tested for the
  standalone workspace; the integrated application never shows it.

## Tests

`tests/unit/integration_test.cpp` (G1, G2, G4, G5, G7-core) and
`tests/qml/workspace_test.cpp` (G2, G3, G4-runtime, G6). Evidence and numbers in
docs [`21`](../architecture/21-shared-document-integration.md) §7–§8.
