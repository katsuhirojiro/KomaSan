# Koma-San Roadmap (Charter J)

**Current position:** the integration directive (one authoritative document, three
workspaces) is implemented and green in CI — see
[`architecture/21`](./architecture/21-shared-document-integration.md) and
ADR-0012. The X-sheet now lives inside the document, drawings are pages bound by
id, and one undo stack covers drawing and animation. Product completion order
(directive §4) steps 1–3 done in the Qt-free core — X-sheet correctness/persistence, the shared document model
with the `.koma` container, and the input→pixels drawing pipeline. Steps 4–10
(artist-level tool controls, raster+vector UI, illustration mode, multipage
storyboard, Qt/QML integration, cross-area save/reopen tests, acceptance review)
are **not** done. No APK exists and none may be produced before the gates
(directive §6).

---

## Done

- [x] **J.1 Product understanding** — [`CHARTER.md`](./CHARTER.md)
- [x] **J.2 Research → decisions** — [`RESEARCH.md`](./RESEARCH.md) (CSP, Krita,
      OpenToonz) and [`architecture/01`](./architecture/01-technology-evaluation.md)
      (Qt 6, Android toolchain, licensing)
- [x] **J.3 Architecture** — [`architecture/`](./architecture/README.md) +
      ADRs 0002, 0004–0008: object model, rendering approach, module
      boundaries, input seam, container format, desktop path
- [x] **J.4 Technical foundation specified** — repository structure, CMake
      target graph, build presets, test layers, dependency/licence register,
      risk register

- [x] **Shared document model** — pages, layers, sparse raster tiles, editable
      vector strokes, template layers, undo history, metadata (`src/core/doc/`,
      tests in `tests/unit/paint_test.cpp`), superseding the X-sheet's own
      `Scene` as the top-level document.
- [x] **`.koma` container (format v2)** — sectioned, CRC-checked, version-gated,
      sheets carried verbatim; 24-page storyboard with one shared 1240×1754
      reference round-trips in 12 ms encode / 15 ms decode at 1.33 MB, with
      < 512 bytes of growth per extra page. Details:
      [`architecture/18`](./architecture/18-drawing-pipeline.md) §4.
- [x] **Multipage storyboard, data side** — `Document::createStoryboard` builds
      independent pages with one locked template layer each, all referencing a
      single imported `Document::assets` image; artwork stays per page; deleting
      a referenced asset is refused (tests in `testStoryboard`). The import UI,
      page navigation and thumbnails are still to come (step 7).
- [x] **Input→pixels pipeline** — sampler, bounded-lag stabiliser, bounded
      predictor that leaves no trace, arc-length curve, committed-vs-preview
      dabs, dirty-rect reporting; 6 tools with distinct character
      ([`architecture/18`](./architecture/18-drawing-pipeline.md) §5–§9).
- [x] **Canvas foundation** — sparse tiles kept, camera (zoom/pan/rotation),
      composited tile cache with LRU budget and per-tile revisions, compositor,
      renderer; layer management (add raster/vector, delete, duplicate, rename,
      reorder, hide, lock, opacity, select) with exactly one undo entry each; one
      history for pixels and structure; the illustration window (`--illustration`)
      with a layer panel, page bar and a canvas item that paints visible tiles.
      Measured: a stroke on a fitted A4 page recomposes 90 of 2145 tiles in
      ~0.4–1 ms; an 8 MiB cache bounds an unbounded page by evicting
      ([`architecture/19`](./architecture/19-canvas-foundation.md)).

## Shared document and workspaces — landed

The integration phase is done: `doc::Page` owns its X-sheet as a typed scene,
`AnimationLink` binds drawings to the pages holding their artwork, `.koma` v3 adds
the link section (v2 still opens), `SheetController` edits the document's own
sheet and records into the document's history, and `IllustrationWindow.qml` has
Illustration · Storyboard · Animate over one document with a page manager and the
template-import workflow. Green in CI: `integration_test` (G1, G2, G4, G5,
G7-core), `workspace_test` (G2, G3, G4-runtime, G6). What is *not* claimed: any
device number, and the list in docs 21 §9 (X-sheet navigation to a drawing's
canvas, thumbnails, unsaved-work prompts).

## Canvas completion — landed

The brief *Artist-Facing Drawing and Canvas Completion* is implemented and green in
CI (runs `48348781310` and `48350646218`): stylus input at the document boundary, eight tools with a
Brush Studio, vector strokes that display, edit and survive save/reopen, latency
and processing time recorded apart, and the canvas measured rather than rewritten.
The record, the numbers and the list of what still needs the tablet are in docs
[`20`](./architecture/20-input-tools-vector.md).

## Next, in order

1. **G0 — licence decision** (blocks distribution and module availability).
   Deliverable: route (commercial / LGPL programme / GPL) + register update.
2. **Step 4 — tools to artist level.** Expose the existing per-tool parameters
   (opacity, hardness, grain, pressure curve, size) through one settings
   contract; no new brush engine.
3. **Step 8b — canvas presentation performance.** *Measured, not rewritten*: the
   item paints whole tiles through `QPainter` at 0.7-1.6 ms per frame on the CI
   host, and partial repaint was re-measured and is still correct but not worth
   the class of bug it invites (docs `20` §6). The GPU path (one texture per tile,
   camera on a scene-graph transform) stays the candidate for a device that
   misses its frame budget; that number does not exist until the tablet does.
4. **Spike 2 — input probe on real hardware.** The software side is done and
   tested (docs `20` §2): tablet events reach the document with pressure, tilt,
   rotation, identity and timestamps; palm rejection is counted; touch draws. What
   remains is the device: which of those values the Redmi Pad SE's digitiser
   actually reports, and what input→photon latency looks like there
   (docs `20` §8 lists every hardware-gated question). Purpose: G1.
5. **Spike 3 — format round-trip in the application.** Save/recover a real
   project through the container, fault-inject a save. Purpose: G4/G5.

**Parallel, before the X-sheet UI:** port the OpenToonz exposure algorithms
(plan [`architecture/12`](./architecture/12-opentoonz-integration-plan.md),
steps S1–S6 are pure-core and UI-independent), then complete the human parity
verification (S8) against a real OpenToonz build. Progress: S1–S6 core is
implemented and tested (docs `13`–`16`); the QML presentation layer already
builds and runs in CI (docs `17`), so the remaining core-side gaps are the
canvas presentation item and the keyboard controller.

Spikes are throwaway by design and are not promoted into production code
without the ADR process — Charter H.1 forbids experimental code quietly
becoming production.

## Milestones after the gates

| Milestone | Content | Exit criteria |
|---|---|---|
| M1 Draw | project/page model, 10 brushes, stabilisation, layers, undo, save/recover, tablet shell | artist can sketch and reopen reliably |
| M2 Storyboard | page manager, template import/repeat, reorder/duplicate/rename/delete, thumbnails | multipage workflow end-to-end (Charter C.1). *Data side:* pages, shared template assets, reorder/duplicate/rename/delete and the container are implemented and tested; the import/pick UI and thumbnails are not |
| M3 Animate | levels, drawings, X-sheet (including ported OpenToonz exposure ops), holds/blanks/substitution, onion skin, playback | traditional animation workflow end-to-end (Charter C.3); reverted parity claim if S8 not done. *Core engine:* Qt-free sheet model, all ported operations (including drag-move), undo primitives, sheet-section serialisation, view contract, 15 474 assertions; *interface:* the Qt Quick X-sheet builds and runs in CI with Qt 6.12.1 (bridge + QML runtime tests + smoke run, docs 17 §6–§8); *container:* `.koma` v1 round-trips in tests (docs 18 §4) but is not yet written by the application — the keyboard controller is still open |
| M4 Integrate & qualify | one product, device qualification, performance report (Charter J.6) | G1–G5 green on reference hardware |
| M5 Desktop (later) | platform adapters + desktop shell | same core, no rewrite (see `10`) |

## Not planned (Charter I)

Manga production suite, print pipeline, pigment/wet media, 3D, generative AI,
cloud collaboration, social features, marketplaces, node workflows, effects
systems. New ideas must pass the Charter I five questions before entering this
list.
