# 18 — Shared document, `.koma` container, and the input→pixels pipeline

**Status:** implemented in the Qt-free core, built and executed on the
development host and in CI; **not** measured on a device. Nothing in this
document is a claim about drawing feel on the Redmi Pad SE — that needs gate G1
and the measurement in §10.

This is steps 2 and 3 of the product completion order (directive §4), done
together because the container has nothing to wrap until the shared document
model exists, and the drawing pipeline is the first thing that proves the model
works under a real workload. Code:

| Area | Files |
|---|---|
| Geometry | `src/core/geom/curve.{h,cpp}` |
| Document | `src/core/doc/{image,layer,vector,document,history,koma_file}.{h,cpp}` |
| Pipeline | `src/core/paint/{input,sampler,stabilise,predict,stroke,live_stroke,rasteriser,tools}.{h,cpp}` |
| Tests | `tests/unit/paint_test.cpp` (487 checks) |
| Benchmark | `tools/bench/paint_bench.cpp` |
| Build | `koma_core` target in `CMakeLists.txt` |

---

## 1. One document, three modes

The brief forbids a separate implementation per mode. `koma::doc::Document`
is the single structure illustration, storyboard and animation edit:

```
Document
├── metadata (title, author, created, modified, formatVersion)
├── kind (Illustration | Storyboard | Animation)      // presentation hint only
├── assets[]                                         // images stored once
│   └── id, name, image: RasterImage
└── pages[]
    ├── id, name, width, height
    ├── layers[]                                     // bottom → top
    │   ├── id, name, kind, opacity, visible, locked
    │   ├── templateAssetId → assets[]               // LayerKind::Template
    │   ├── raster: RasterImage                      // LayerKind::Raster
    │   └── strokes: vector<VectorStroke>            // LayerKind::Vector
    └── sheet: bytes                                 // X-sheet section (doc 15 §8)
```

Decisions that follow from "one model":

- **The X-sheet is not duplicated.** `Page::sheet` holds the byte stream that
  `koma::anim::serialiseScene` already produces. The exposure model stays the
  X-sheet's own; the container transports it. There is no second exposure type
  and no per-mode document class.
- **`kind` is a hint.** A storyboard is a document with many pages and one
  locked template layer on each; an animation is a document whose pages carry
  sheet bytes. Nothing in the core branches on `kind` to pick a data layout.
- **Ids are stable and never reused inside a document** (`allocatePageId`,
  `allocateLayerId`), which is what undo, selection and the QML bridge key on.
  Callers therefore hold *ids*, never pointers into `pages` — an `addPage`
  reallocates the vector. The test suite documents that trap explicitly.
- **The imported image is stored once, referenced many times.** A template
  layer (`LayerKind::Template`, locked) holds `templateAssetId` and *no pixels*;
  the pixels live in `Document::assets`. A 40-page storyboard with a 1240×1754
  reference therefore carries **one** copy in memory and one in the file, not
  forty. Copying the image per page was the obvious implementation and is the
  wrong one: at 20 MB per import it turns a storyboard into hundreds of
  megabytes on a 6 GB tablet.
- **`Document::createStoryboard(pageCount, width, height, assetId)`** is the
  only way the core builds the multipage structure: independent pages, one
  locked template layer per page, one asset. It refuses bad arguments and
  changes nothing when it does.
- **Deleting an asset in use is refused** (`removeAsset` returns false while
  `assetReferenceCount(id) != 0`), rather than leaving layers pointing at
  nothing.
- `Document::validate()` enforces, for every template layer: locked, has a live
  asset, asset has pixels, and the layer owns no pixels or vector strokes of its
  own. Broken shapes cannot be saved, because `encodeDocument` validates first.

---

## 2. Raster: sparse 64×64 tiles

`RasterImage` stores only tiles that exist; a 2480×3508 page starts at
**zero bytes** and grows with the artwork, not with the page size. Tile storage
keeps the 6 GB-tablet memory argument honest: a mostly-empty 300 dpi page costs
nothing until ink lands on it.

Consequences that the rest of the system relies on:

- `contentHash()` is a stable FNV-1a over allocated tiles, used by the tests to
  prove "undo restored the pixels exactly" and "prediction left no trace".
- A dirty-rectangle *list* is accumulated by writers (`markDirty`), so the UI
  repaints only what changed. `clearDirty()` is `const`: loading a document can
  drop load-time dirty marks without being handed a mutable image.
- `setTile`/`eraseTile` keep the "a blank tile is a deleted tile" invariant, so
  a full save is the same size as an empty one for untouched regions.

---

## 3. Vector: an editable representation, not a picture

`VectorStroke` keeps control points, per-point pressure, width, colour, the tool
id and the flattening tolerance. Two rules:

1. The editable stroke is what is saved. `flatten()` is a display/export step
   performed at the current zoom, so a zoomed-in vector stroke re-tessellates
   instead of showing the segments of a coarser zoom it was drawn at.
2. We never call a raster layer vector, and never let a vector crossing into a
   raster layer pretend to be editable afterwards. Erase on a vector layer
   removes whole strokes; erase on a raster layer removes coverage.

---

## 4. `.koma` — the container

The container is a flat, checksummed section stream; sections the current build
does not know are skipped, not rejected, so an old reader can still open a
newer file's known parts. Truncation is caught by the payload length before any
section is parsed, so a short file never half-loads.

| Field | Size | Notes |
|---|---|---|
| magic `KOMA` + format version (`u16`) + flags | 16 | version gate: any version other than 2 is refused with a specific message |
| payload length + CRC-32 of the payload | (above) | the whole payload is checksummed before a single section is parsed |
| `META` | — | title, author, dates, kind, `formatVersion`, and the next page/layer/asset id counters (so a reloaded document cannot reuse an id) |
| `ASST` (repeated) | — | one per shared asset: id, name, size, tiles (RLE per tile) |
| `PAGE` (repeated) | — | page header, then `LAYR` per layer |
| `LAYR` | — | kind, flags, opacity, name, `templateAssetId`; then `RAST` (tiles, RLE) or `VECT` (strokes) |
| `XSHT` | — | the page's sheet bytes, verbatim (doc 15 §8) |

Measured (host, §9): a 24-page storyboard with one 1240×1754 imported reference
shared by all pages and a pencil stroke on every page encodes to **1.33 MB** in
**12 ms** and decodes in **15 ms**, hash-identical — of which the single copy of
the reference dominates the size, at **< 512 bytes per extra page**. Truncated,
corrupted (flipped CRC), wrong-magic, future-version and obsolete-version files
are all rejected by tests; a rejected file never yields a half-loaded document.

Version 1 (template pixels copied into each page) is refused rather than
misparsed. No build has shipped it, so there is no migration path to maintain;
writing one would be untested code pretending to be support.

Not implemented, and stated as such: compression codec selection, layered
(multi-resolution) storage, crash-recovery journal. None of them is needed for
G5 round-trip evidence, and each is an ADR-level decision (Charter: no
infrastructure without a measured need).

---

## 5. Input → pixels

One path, in the order the latency budget spends it:

| Stage | File | Contract |
|---|---|---|
| Acquisition | `paint/input.h` | `InputSample` carries x, y, pressure, tilt, timestamp, tool kind and **capabilities** — so a caller cannot silently treat a mouse as a pressure pen |
| Sampling | `paint/sampler.*` | keeps every sample; rejects only exact duplicates and backwards timestamps; counts both, so "missed input" is a number, not an opinion |
| Stabilisation | `paint/stabilise.*` | weighted smoothing with a **hard `maxLag`** (default 4 px): the smoothed cursor can never detach from the hand by more than the bound. Weight 0 is exact pass-through |
| Prediction | `paint/predict.*` | extrapolates at most `maxExtrapolationPx` (24 px), gated on minimum speed, suppressed while the newest sample disagrees with the smoothed motion by more than `maxTurnDegrees` (a corner in progress) — counters for accepted/suppressed |
| Curve | `paint/stroke.*` | Catmull-Rom through the stabilised samples, walked by **arc length at 0.5 px steps**, so dab spacing is independent of input rate |
| Dabs | same | spacing from radius × per-tool ratio, pressure-shaped radius and alpha, deterministic `hash2d` grain seeds |
| Commit / preview | `paint/live_stroke.*` | final dabs are burnt into the layer **once**; the unstable tail plus predicted tip are drawn as a preview whose underlying pixels were saved, so `revertPreview` restores them exactly |
| Reporting | same | every update returns the dirty rectangle actually changed; `Stats` reports per-sample µs and the worst area |

Design points worth defending:

- **Prediction leaves no trace.** The test asserts that a stroke run with
  `predictMs = 16` hashes identically to the same stroke with prediction off.
  That is the only honest way to have prediction at all: it may change what is
  on screen for one frame, never what is in the document.
- **Cost is proportional to new ink.** With the committed/preview split, a
  2 000-sample slow stroke costs 11 µs/sample rather than growing with length
  (§9), because the tail redraw is bounded by `maxLag` plus spacing.
- **Taper at emit order.** End taper applies only to dabs generated after
  `finish()`; earlier dabs are never repainted, so the taper cannot darken
  history. (An earlier implementation did exactly that; the test catches it.)

---

## 6. Tools as contracts

Each tool is a `BrushSpec` plus a compositing path; the test suite asserts the
*character* of each, not a pixel-perfect image:

| Tool | Character asserted |
|---|---|
| Pencil | grainy: high per-pixel alpha variance, mid opacity, radius small |
| Sketch pencil | lighter, wider grain, more jitter |
| Ink pen | near-opaque core, hard edge, low variance |
| Marker | translucent Multiply with per-stroke build-up, wide, no self-darkening |
| Eraser | reduces alpha, never adds colour; max-coverage so one pass erases evenly |
| Vector pen | writes `VectorStroke`s; rasterises only for preview |

Marker and eraser go through `compositeMask`: dabs are first reduced to a
per-pixel **maximum coverage** mask, which is then blended once. That is what
makes a translucent marker build up across strokes but not within one, and an
eraser erode evenly. It costs a second pass — measured, §9.

---

## 7. Undo

`History` stores one entry per stroke, holding `TilePatch`es: only the 64×64
tiles the stroke touched, before and after. Therefore:

- undo of a stroke on a 2480×3508 page is independent of page size;
- the memory cost is the ink, not the page: a measured 200-sample ink stroke
  retains **672 KiB** of tiles (10 tiles × before+after), and undo+redo of it
  takes **0.05 ms**;
- a byte budget trims the oldest entries first, so a long session cannot eat a
  tablet's memory through undo alone. Pointer-cancel uses the same recorder and
  restores the saved tiles exactly (`TileRecorder::restore`).

Vector edits are stored as whole before/after stroke arrays for now. That is
correct but not yet minimal; it is listed as open in §11 rather than papered
over.

---

## 8. What the QML layer will consume

Not written yet (step 8 of the order). The contract is fixed by what the core
returns today: a stroke begins/updates/finishes against a `RasterImage` and
returns a dirty rect per update; the UI only has to repaint that rect and blit
the preview. The existing `SheetController`/`XSheetView` stay exactly as they
are — nothing here changes the sheet interface.

---

## 9. Measured numbers (host only)

Environment: Intel Xeon @ 2.60 GHz, 2 vCPU, Debian 12, g++ 12.2.0,
C++20, `-Wall -Wextra -Wpedantic`, 2026-12-08. `paint_bench`, per sample at
120 Hz, 600-sample stroke, A4 at 300 dpi (2480×3508), page pre-warmed, timings
include preview redraw. **Not a device measurement.**

| Tool | 300 px/s | 1200 px/s | 4800 px/s | Mpx/s, 300 px/s run |
|---|---|---|---|---|
| Pencil | 20 µs | 28 µs | 105 µs | 7.1 Mpx/s |
| Sketch pencil | 27 µs | 49 µs | 170 µs | 8.2 Mpx/s |
| Ink pen | 21 µs | 37 µs | 148 µs | 11.4 Mpx/s |
| Marker | 99 µs | 187 µs | 739 µs | 7.3 Mpx/s |
| Eraser | 72 µs | 139 µs | 558 µs | 13.1 Mpx/s |
| Vector pen | 16 µs | 31 µs | 124 µs | 14.1 Mpx/s |

Other measured results:

| Check | Result |
|---|---|
| Sustained stroke, 5 000 samples (42 s at 120 Hz) | 32 µs/sample at 5 px/sample; 55 µs at 15 px/sample; no growth with length |
| Slow hand, 2 000 samples at 1 px/sample | 11 µs/sample, worst dirty rect 168 px |
| Worst reported dirty rect (all cases) | 9 312 px — comfortably inside the 20 000 px guard asserted by the tests |
| Prediction | 199/199 accepted on a smooth stroke; suppressed at a ≥75° corner; predicted stroke hashes identically to unpredicted |
| `.koma`, 24 pages + one shared 1240×1754 asset, 1.33 MB | encode 12 ms, decode 15 ms, hash-identical; < 512 B per extra page |
| Undo + redo of a 200-sample stroke | 0.05 / 0.03 ms, 672 KiB retained |
| `paint_test` | **487 checks, 0 failures** (default and `RelWithDebInfo` builds) |
| ASan+UBSan | clean, 0 failures; one fewer check because the 300 µs/sample host guard reports instead of asserting under instrumentation |

Two honest observations from the table:

1. **`-O0` and `-O2` measure the same here** (within noise, e.g. marker 739 vs
   739 µs). The workload is memory-bandwidth bound at these sizes, so these
   numbers are not an artefact of an unoptimised build. They also mean further
   SIMD-style micro-optimisation is unlikely to pay before the *number of pixels
   written* is reduced.
2. **The same code measured 20–40 % apart between the development host and the
   CI virtual machine** (CI: pencil 16 µs, marker 106 µs at 300 px/s; host:
   20 and 99 µs). Run-to-run variance of that size means these numbers are for
   *orders of magnitude and hot spots*, not for comparing tools down to a
   microsecond.
3. **Marker and eraser cost 2–3× more per written pixel** than direct dab
   rasterisation, because of the coverage-mask pass. That is a deliberate
   purchase of overlap-independent build-up and erasing, and it is the first
   thing to look at if device measurement ever shows a budget miss — with a
   measurement, not before.

**Not measured:** anything on Android, any GPU/display frame time, input
delivery on a real stylus, visible latency, or "feel". Those require the
reference tablet and remain gate G1/G2 work. The 20 000 px and 300 µs/sample
figures in the tests are host guards, explicitly labelled as such in the code.

---

## 10. Verification

`tests/unit/paint_test.cpp` — 487 checks. What it actually proves:

- geometry: arc-length resampling preserves length and corner shape; Catmull-Rom
  rounds a 90° hand corner; turn-angle measurement is exact on known cases;
- image: tile allocation/erase invariants, hashing, dirty lists, blank-tile
  deletion;
- vector: flattening tolerance, editable representation preserved on save;
- document: page/layer ids, template locking, validation rejects bad documents,
  move/duplicate/remove keep ids stable and unique;
- history: exact pixel restore (hash equality), budget trimming, redo ordering;
- container: round-trip hash equality, truncation/corruption/version rejection,
  shared `ASST` assets saved once, template layers restored as references;
- storyboard: `createStoryboard` builds independent pages, one locked template
  layer per page pointing at one asset, artwork on page 3 does not change page 5,
  per-extra-page file growth < 512 B, deleting a referenced asset refused, and
  the four broken template shapes rejected by `validate()`;
- pipeline: sampler rejection rules, stabiliser lag bound (measured path
  deviation, not just a configured constant), predictor corner suppression and
  cap, dab continuity (`gap / radius < 0.6`), tap renders a dot before release,
  prediction leaves no trace, eraser reduces coverage, per-tool character,
  sustained 3 000-sample guard under 300 µs/sample (not enforced in
  sanitiser builds, which are not benchmarks).

What it does **not** prove: that any of this looks or feels right on glass.
That is the next gate, and no amount of host testing substitutes for it.

---

## 11. Open, in the order of the plan

1. **Step 4 (tools)** — pencil/ink/eraser are implemented as distinct contracts
   above, but their *artist-level* parameter exposure (opacity, hardness,
   grain amount, pressure curves) is not wired to UI yet.
2. **Step 7 (multipage storyboard)** — the data side exists
   (`createStoryboard`, shared assets, add/delete/duplicate/reorder/rename, all
   tested), and importing an image into a lockable template layer is a container
   operation. What is missing is the *UI* that opens a project, imports from
   device storage and navigates pages.
3. Vector undo stores whole arrays; needs a minimal diff for large levels.
4. The container has no compression policy yet (all measured documents fit
   comfortably; the decision waits for a document that does not).
5. Canvas presentation (`02-rendering.md`'s QRhi tiled compositor) is still not
   written, so "immediate feedback" is proven only down to a dirty rectangle —
   the display step and its frame budget belong to step 8.
6. Device latency, palm rejection and stylus sample retention: gate G1, on
   hardware. No APK is produced before the gates in directive §6.
