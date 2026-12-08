# 14 — X-Sheet Storage, Performance and Optimisation Plan

**Position:** the X-sheet engine is written for measured performance on modest
Android hardware, but **no device benchmark exists yet**. Everything numeric
below is either a *memory calculation* (arithmetic, verifiable now) or a
*budget* (a pass/fail target for later measurement). Nothing is a measured
result.

---

## 1. Storage layout

### 1.1 One exposure is 8 bytes

```cpp
struct Exposure {              // 8 bytes, trivially copyable
    std::uint32_t drawing;     // DrawingId within the level
    std::uint16_t level;       // LevelRef index
    std::uint8_t  levelKind;   // LevelKind (Drawing in v1)
    std::uint8_t  flags;       // Empty | Referenced (+ reserved bits)
};
static_assert(sizeof(Exposure) == 8);
```

Compare with OpenToonz's `TXshCell`: a reference-counted level pointer
(16 bytes on 64-bit before the frame id) plus `TFrameId`, which holds a
`QString` — so many cells carry a heap allocation. Koma-San cells are value
types: no allocation, no refcounting, no destructor work per cell, safe to
`memcpy`, trivially serialisable.

### 1.2 One level is one contiguous exposure vector

```
Scene
└── Level (column) × N        { id, name, kind, visible, locked, opacity,
    ├── std::vector<Exposure> sheet   ← row-indexed, contiguous
    └── drawings registry             ← DrawingId → Drawing{number, name}
```

Consequences:

- Row lookup is `sheet[row]` — O(1), one cache line, no pointer chasing.
- A hold costs **8 bytes per frame** regardless of drawing complexity.
- Structural edits are `std::vector` insert/erase: a single memmove of 8-byte
  cells, which is close to the theoretical minimum for a dense column.
- Levels may have different lengths (OpenToonz allows this); scene length is
  `max(sheet.size())`, so an empty column costs nothing.

### 1.3 Why dense vectors, not sparse maps or run-length encoding

- Conversations with the model: the X-sheet is row-indexed and most operations
  are range-based (select, reverse, reframe, insert). Dense vectors make all of
  them linear scans with no indirection.
- Run-length encoding would halve memory for hold-heavy sheets but make
  insert/remove at arbitrary rows O(rle) and complicate the "every cell is
  addressable" contract the UI and hit-testing need.
- Sparse maps lose locality and add per-entry overhead that exceeds the 8-byte
  cell for anything denser than ~1/3 occupancy.
- **Measured before changing:** if a real document class shows memory pressure,
  RLE is revisited *with* invalidation tests. Not before.

### 1.4 Memory arithmetic (verifiable now)

| Document | Cells | Exposure bytes | Notes |
|---|---:|---:|---|
| 300 rows × 24 levels | 7 200 | 0.06 MB | typical board |
| 1 200 rows × 48 levels | 57 600 | 0.46 MB | long scene |
| 10 000 rows × 96 levels | 960 000 | **7.7 MB** | stress document |

Undo is the other consumer. Primitives store only the affected span (see §4),
so a 100-step history of typical edits stays in single-digit MB; the stack is
capped (default 64 MB of recorded cells) and drops oldest commands first.

## 2. Lookup and cached facts

| Fact | How | Invalidation |
|---|---|---|
| Row count per level | `sheet.size()` (no cache needed) | — |
| Scene length | cached `maxRows`, recomputed on structural change | any length-changing op |
| Last non-empty row per level | cached, used by `getCellRange`/`maxFrame` | writes at/after that row, or removals |
| Drawing lookup by id | `unordered_map<DrawingId, index>` per level | drawing create/remove |
| Drawing lookup by number | sorted vector per level (for autoexpose) | drawing create/rename |

Rules:

1. Every cache has a single owner (the level or the scene) and a documented
   invalidation trigger.
2. **A cache is only allowed if a test proves cached == recomputed** after
   random operation sequences (§5, `cache_consistency` property test).
3. No global caches, no static state, no lazy graphs of caches. Two caches
   exist in v1 (`maxRows`, `lastNonEmptyRow`); anything further needs an
   entry here and a test.

## 3. Incremental editing and the change stream

Every operation returns a `ChangeSet` — a small (inline-capacity 8) list of
`Change{ levelIndex, rowBegin, rowEnd, kind }`:

- `kind`: `CellsChanged`, `RowsInserted`, `RowsRemoved`, `LevelsChanged`,
  `LengthChanged`.
- The QML model forwards these to the view as `dataChanged`/`rowsInserted`
  ranges, so a 10 000-row sheet never repaints because one cell changed.
- **No operation rebuilds the sheet.** The ops are in-place vector edits; the
  only full scans are the ones the operation is *about* (e.g. `reverse` touches
  its range).

## 4. Undo without snapshots

Command = ordered list of primitives, each O(edited span):

| Primitive | Forward | Backward | Memory |
|---|---|---|---|
| `Insert{level,row,cells}` | insert cells at row | erase `cells.size()` | cells inserted |
| `Remove{level,row,cells}` | erase `cells.size()` | insert `cells` | cells removed |
| `Rewrite{level,row,before,after}` | assign `after` | assign `before` | edited range |
| `DrawingsAdded{level,ids}` | — | remove drawings (after exposures re-pointed) | ids only |
| `LevelsInserted/Removed` | insert/remove level | inverse | level metadata + sheet |

A 1 000-frame reframe records ~1 000 cells (8 KB), not the sheet. Undo replays
primitives in reverse order; redo replays forward.

**Integrity rule:** the undo stack is only mutated through the engine, and
after every undo/redo the engine re-validates structural invariants in debug
builds.

## 5. Correctness tests that protect the optimisations

| Test | Protects |
|---|---|
| `insert_remove_inverse` | vector splice symmetry |
| `cache_consistency` (random 10 000-op sequence, seeded) | `maxRows`/`lastNonEmptyRow` vs recomputation |
| `no_drawing_duplication` (drawing count before/after) | hold semantics |
| `undo_redo_fuzz` (random ops + undo all + compare) | primitive bookkeeping |
| `large_sheet_ops` (10 000 rows) | bounds and overflow |
| `change_set_ranges` | view invalidation correctness |

## 6. Virtualised QML presentation

- `XSheetModel : QAbstractItemModel` exposes `(row, level)` on demand; **no
  per-cell QObject and no `QVariant` churn for off-screen rows**.
- The QML view is a virtualised list/grid: only visible rows plus a small
  overscan are realised; row height is uniform by default with sparse
  per-row overrides.
- Scrolling paints only the visible window; cell painting uses a cached
  drawing-name string per drawing id (one allocation per drawing, not per
  cell).
- Hit testing is arithmetic on `(row, level)` from the pointer position — no
  per-cell hit objects, no scene-graph nodes per cell.
- Selection is a value in the core; the view draws one rectangle overlay.
- **The interface owns no authoritative data.** If QML is reloaded, nothing is
  lost; the model is rebuilt from the core.

## 7. Concurrency

| Thread | Allowed | Not allowed |
|---|---|---|
| GUI/core | all sheet mutations, selection, undo | — (single writer by construction) |
| Render | read an immutable snapshot produced per frame | touching the sheet |
| Workers | serialise a snapshot, render thumbnails, rasterise tiles | mutating the sheet or undo |

No document locks exist. The render thread receives a snapshot (level count,
per-level row counts, and a copy-on-write view of the visible window) so a
stroke or an X-sheet edit can never tear a frame.

## 8. Benchmark plan (harness first, numbers later)

`tools/bench/xsheet_bench` — deterministic, seeded, runs on host and device:

| Benchmark | Workload | Reports |
|---|---|---|
| `insert_middle` | insert 1 frame at row 500 of 10 000, 48 levels | µs/op, bytes moved |
| `remove_middle` | as above | µs/op |
| `reverse_1000` | reverse 1 000 rows × 8 levels | µs/op |
| `reframe_1000` | reframe 1 000 rows at step 2 | µs/op, cells written |
| `step_each_1000` | step/each over 1 000 rows | µs/op |
| `select_scan` | full-range selection + hit tests at 1 Hz for 10 s | µs/hit |
| `scroll_window` | 60 viewport updates/s over 10 000 rows | frame time |
| `undo_stack_100` | 100 edits, undo all, redo all | µs/op, peak bytes |
| `save_load` | serialise/deserialise stress document | ms, bytes |

## 8a. Host measurements (recorded, **not** device budgets)

Harness: `tools/bench/xsheet_bench.cpp` and `tools/bench/registry_probe.cpp`,
both built with the library at `RelWithDebInfo` (`-O2` + debug info) on an
x86_64 Linux container, g++ 12.2.0. Medians. Document shapes: small 300×24,
large 96 columns × 10 000 rows with a drawing every 2 frames (480 000 drawings).

**Build-type warning, learned the hard way:** the first version of this table
was measured against a Debug library and was 3–6× pessimistic. It has been
replaced by the numbers below; any future measurement must state the build type.

| Workload | Host result |
|---|---|
| build large document (96 × 10 000 cells + 480 000 drawings) | 28.6 ms (one-off) |
| build small document (24 × 300) | 0.2 ms |
| insert / remove 1 frame at row 5 000 | ≈ 0.5 µs |
| reverse 1 000 × 8 columns | 67 µs |
| step 1 000 rows, one column | 26 µs |
| each 1 000 rows, n=2 | 11 µs |
| reframe 1 000 rows, step 2 | 10 µs |
| resetStep 1 000 rows | 11 µs |
| 200 selection extends over 10 000 rows | 0.5 µs |
| `visibleAt` × 96 frames | 38 µs (≈ 0.4 µs/frame) |
| onion skin, 3 ghosts | 2.7 µs |
| engine insert + undo, 96 columns | 0.3 µs |
| undo 100 edits / redo 100 edits | 115 µs / 55 µs |
| **viewport 40 × 10 = 400 cells** (`visibleCells`) | **17.9 µs** |
| row headers, 40 rows | 0.4 µs |
| hit test | 0.1 µs |
| drag-move 8 rows + undo | 1.0 µs |
| sheet section serialise / deserialise (13.3 MB) | 21 ms / 50 ms |
| RSS, large document | 54.5 MB (was 91 MB before Phase 3) |

The interface numbers are the ones that matter for Phase 1: a 400-cell viewport
costs 17.9 µs, ~0.1 % of a 16.7 ms frame, so the frame budget belongs to
rendering, not to asking the core what to draw.

### Drawing-registry optimisation (Phase 3)

Measured with `tools/bench/registry_probe.cpp` on the benchmark document
(96 columns × 10 000 rows, one drawing every two frames = 480 000 drawings).
Both columns built with `-O2`; the first attempt at this comparison used a Debug
library and was 4× wrong, which is why the CMake default is now
`RelWithDebInfo`.

| Metric | Before (hash index + name per drawing) | After (sorted registry, sparse names) |
|---|---|---|
| `sizeof(Drawing)` | 80 B | **48 B** |
| RSS for the document | 65.2 MB | **34.3 MB** (−47 %) |
| of which cells | 7.5 MB | 7.5 MB |
| `findDrawing` (random hit) | 49 ns | 154 ns |
| `validate()` | 21 ms | 13 ms |
| deserialise 13.3 MB | 71 ms | **49 ms** |
| serialise | 21 ms | 20 ms |

What changed:

1. `Drawing` no longer owns a `std::string name`. The display name is derived
   from the drawing number (`displayName`); explicit renames live in a sparse
   `Level::drawingNames` map. Unit-file bytes do not change — the name field is
   still written, empty for unnamed drawings, so format version 1 is untouched.
2. `std::unordered_map<DrawingId, uint32_t> drawingIndex` is gone. The registry
   is kept **sorted by id** with a parallel `std::vector<DrawingId>` for the
   binary search, which keeps the search inside ~20 KB per column instead of
   touching 48-byte structs per step. `validate()` rejects a file whose registry
   is unsorted or whose parallel array disagrees, so the invariant is checked,
   not assumed.
3. Renames became undoable (`DrawingRenamed` primitive) instead of silently
   escaping the undo stack.

Accepted trade-off, stated plainly: random lookups are **~3× slower**
(49 → 154 ns) in exchange for **half the memory** and a faster load. An edit
performs one lookup (≈ 0.14 µs) against a 16 ms interaction budget, so the
trade is right for a tablet with 6 GB of RAM; a project that renames every
drawing pays back the saved memory in the side map (measured: +33.8 MB for
480 000 renames) and that cost is documented rather than hidden.

Considered and **not** taken: packing the drawing-number suffix into an inline
fixed buffer. It would save a further ~15 MB but caps suffix length at the
buffer size, which is a document restriction we have no evidence artists want.
Decision recorded here so it is not re-litigated without measurements.

### What the measurement already changed

1. **Tail copying removed.** Operations originally snapshotted from the
   selection to the end of the sheet purely to record undo. `commitSpan` now
   replaces the edited span only, and the operations snapshot just that span.
   Measured like-for-like at `-O2` against commit `adcf298` (1 000 rows in a
   10 000-row column): step 200 → 22 µs, each 173 → 11 µs, reframe 58 → 6 µs.
   This is the intended use of the harness: measure, then fix what the
   measurement names.
2. **Memory is dominated by the drawing registry, not the cells.** 10 000 × 96
   cells are 7.3 MB of `Exposure`; the process uses ≈ 91 MB for the same sheet
   because it holds ~480 k `Drawing` objects, each carrying an `id`, a
   `DrawingNumber` (with a `std::string` suffix) and a `std::string` name.
   Consequence: the doc 14 §9 memory budget is close on the *host* before any
   Android overhead, so the registry needs attention **before** M3 closes.
   Candidate (not yet decided, needs its own measurement): derive names from
   numbers on demand, intern suffix strings, or store numbers as
   `int + char` with a side table for multi-character suffixes.
3. **`validate()` was O(drawings²) per level.** The duplicate-drawing-number
   check compared every pair, so validating a large document took **8.9 s**
   inside `deserialiseScene`. Replaced by a sorted adjacent-scan: load dropped
   to 552 ms. (Validation still runs on load — it is the check that catches a
   corrupted document, not an optional extra.)
4. **Cell I/O is bulk, and that was measurable.** Writing cells byte-by-byte
   cost 312 ms and reading cost most of a second; both now `memcpy` the
   8-byte cell array (serialise 312 → 175 ms). After that the remaining load
   cost tracks the drawing registry — 480 k drawings, each with two
   `std::string`s and a hash-index insert — not the 7.3 MB of cells. The
   registry is therefore the next thing to fix, and not by guesswork: it is
   the same object that dominates RSS.
5. **No cache was added.** Nothing above required one, which is the point of
   the directive's "no complex caches without invalidation rules" rule.

## 9. Budgets (pass/fail, to be measured — **not** claimed)

Reference device: Redmi Pad SE, 6 GB (Charter G.4). "Small" = 300×24,
"large" = 10 000×96.

| Metric | Budget |
|---|---|
| Insert/remove frame, large sheet, middle | ≤ 0.5 ms |
| Reverse / reframe, 1 000 rows × 8 levels | ≤ 4 ms |
| Step / each over 1 000 rows | ≤ 6 ms |
| Selection change + hit test | ≤ 0.2 ms |
| X-sheet scroll, large sheet, 60 Hz | ≥ 58 fps, no main-thread hitch > 8 ms |
| Cell edit round-trip (input → repaint) | ≤ 16 ms |
| Undo of a 1 000-cell edit | ≤ 4 ms |
| Peak RSS, large sheet + 100-step history | ≤ 120 MB above baseline |
| Save/load, large sheet | ≤ 250 ms / ≤ 400 ms |

A miss produces a written decision (optimise, change representation, or accept
with justification) — never a silent acceptance.

## 10. What we explicitly will not do

- No RLE/interval trees/rope structures before measurements demand them.
- No multi-level caches without invalidation tests.
- No asynchronous mutation of the sheet "for smoothness" — edits are
  synchronous and fast; rendering is decoupled instead.
- No per-cell QML items or per-cell `QObject`s.
- No premature SIMD/BMI tricks; the data layout already does the work.
