# 12 — OpenToonz X-Sheet Integration Plan

**Status:** plan only. No code written. PR review of
[`11-opentoonz-xsheet-investigation.md`](./11-opentoonz-xsheet-investigation.md)
comes first.

ADR: [`0009-opentoonz-xsheet-reuse.md`](../adr/0009-opentoonz-xsheet-reuse.md)

---

## 1. Principles

1. **Port the logic, never the types.** No OpenToonz class, header or Qt type
   enters Koma-San. Algorithm bodies are copied with minimal edits and
   retyped to `koma::anim` value types, so behaviour survives while
   dependencies do not.
2. **The core stays Qt-free** (ADR-0006). Adapted code lives in
   `src/core/animation/xsheet/` and compiles without Qt.
3. **Provenance on every file.** Each adapted file carries a header naming the
   upstream path, commit, what was taken and what changed.
4. **Do not rewrite working logic.** Where a body is copyable, copy it. Where
   it touches `TFrameId`/levels, adapt the minimum. New behaviour requires an
   ADR.
5. **Prove parity before trusting it.** Property tests derived from the
   upstream algorithms, plus a human verification pass against a real
   OpenToonz build. Until that pass happens, parity is **claimed, not
   verified**.
6. **No new dependencies.** Adaptation requires nothing beyond the standard
   library.

## 2. Where it lands

```
src/core/animation/
├── scene.h                 Scene, Level, Drawing, Exposure  (Koma types)
├── playback.h              visibleAt(scene, frame), playback evaluation
├── xsheet/
│   ├── cell_position.h     adapted from include/cellposition.h
│   ├── cell_range.h        adapted; normalisation + iteration
│   ├── cell_ops.h/.cpp     set/insert/remove/clear/getCellRange/getMaxFrame
│   ├── ops_patterns.h/.cpp reverse, swing, step, each, rollup, rolldown
│   ├── ops_timing.h/.cpp   reframe, timeStretch, resetStep
│   ├── ops_expose.h/.cpp   exposeDrawings, autoExpose (increment)
│   ├── clipboard.h/.cpp    CellClipboard: copy/paste rules, insert vs overwrite
│   ├── drawing_number.h    adapted concept from TFrameId (std::string only)
│   └── PROVENANCE.md       file → upstream path → commit → modifications
└── onion_skin.h/.cpp       OnionSkinState, fade curve, neighbour selection
```

Nothing in `xsheet/` knows about Qt, QML, undo, files or playback timing. It
is a pure library operating on the exposure sheet described in
[`05-data-models.md`](./05-data-models.md).

## 3. Type mapping

| OpenToonz | Koma-San | Notes |
|---|---|---|
| `TXsheet` | `koma::anim::ExposureSheet` (view over `Scene`) | scene owns fps + length; sheet is per-level exposure vectors |
| `TXshCell{level, TFrameId}` | `Exposure{kind, DrawingId}` | level is implicit: the vector belongs to a level |
| empty cell | `Exposure{Blank}` | explicit, per our model |
| consecutive equal cells (hold) | identical `DrawingId` in consecutive slots | same semantics, enforced by test |
| `TFrameId` (number + letter) | `DrawingNumber{ int, std::string }` | letters/`1a` supported for parity; zero-padding is presentation only |
| `CellPosition{frame, layer}` | `koma::anim::CellPos{frame, level}` | direct port |
| `TCellSelection::Range` | `CellRange` | same four corners, same normalisation |
| `TCellData` clipboard | `CellClipboard` | rules kept, `DvMimeData` dropped |
| `OnionSkinMask` | `OnionSkinState` | keep offsets + fade curve; drop traces, `QList`, per-frame toggles in v1 |
| `TXshLevel`/`TXshSimpleLevel` | `Level` + `Drawing` | no `QObject`, no file paths |

Operation-by-operation mapping:

| Upstream | Koma target | Fidelity |
|---|---|---|
| `setCell`, `setCells`, `insertCells`, `removeCells`, `clearCells` | `cell_ops` | body copied |
| `getCellRange`, `getMaxFrame`, `isColumnEmpty` | `cell_ops` | body copied |
| `reverseCells` | `ops_patterns::reverse` | body copied |
| `swingCells` | `ops_patterns::swing` | body copied |
| `stepCells`, `eachCells` | `ops_patterns::step/each` | body copied, `type` semantics preserved |
| `rollupCells`, `rolldownCells` | `ops_patterns::rollUp/rollDown` | body copied |
| `duplicateCells` | `ops_patterns::duplicate` | body copied |
| `reframeCells` | `ops_timing::reframe` | body copied; `TFrameId` comparisons → `DrawingNumber` |
| `timeStretch` | `ops_timing::timeStretch` | body copied |
| `resetStepCells` | `ops_timing::resetStep` | body copied; fix its raw-array allocation while porting (documented) |
| `exposeLevel` | `ops_expose::exposeDrawings` | adapted: fids → drawing ids; step/inc/count kept |
| `incrementCells` (auto-expose) | `ops_expose::autoExpose` | adapted drawing-number arithmetic |
| `TCellSelection` copy/paste/insert/delete | `clipboard` + shell commands | rules kept, undo re-expressed |

## 4. What the shell (Qt side) does with it

The X-sheet **QML** model (`koma-quick/XSheetModel`) and its commands are
Koma-San-native. They call the ported functions and wrap each call in a
`koma::history` transaction:

```cpp
// illustrative, not final code
auto tx = history.begin("Reframe to 2s");
tx.apply([&] {
    sheet.resizeLevels(range);                 // may insert/remove
    return xsheet::reframe(sheet, range, /*step*/2, /*withBlank*/-1);
});
```

Undo is therefore *ours*: we record the affected ranges and previous
exposures (the same strategy upstream's `SwingUndo`/`IncrementUndo` use), not
their `TUndo` classes.

## 5. Staged work plan

| Step | Content | Exit criteria |
|---|---|---|
| **S1** | `PROVENANCE.md`, provenance header template, attribution files (already prepared), copy `cellposition.h` | builds Qt-free; header present; register updated |
| **S2** | `cell_ops` + `CellRange`/`CellPos` + tests | insert/remove/clear/getCellRange parity fixtures green |
| **S3** | `ops_patterns` (reverse, swing, step, each, rollup, rolldown, duplicate) | property tests green (see §6) |
| **S4** | `ops_timing` (reframe, timeStretch, resetStep) + `DrawingNumber` | reframe collapse-then-step fixtures green |
| **S5** | `ops_expose` (exposeDrawings, autoExpose) | exposure of N drawings at step S leaves exactly S frames each |
| **S6** | `clipboard` rules + shell integration + history transactions | copy/paste/insert/delete round-trip through save/reopen |
| **S7** | `onion_skin` fade/offset model wired to renderer | visual check + unit tests |
| **S8** | Human verification vs. a real OpenToonz build | signed checklist; parity status updated from "claimed" to "verified" |

S1–S6 are pure-core work and need no UI. S7 touches rendering. S8 is a
manual gate and cannot be skipped or replaced by tests.

## 6. Parity tests (derived now, executed when code exists)

**Property tests** (cheap, catch porting slips):

- `reverse` twice = identity, on any range including single-row.
- `swing` inserts exactly `rows-1` rows below the selection and mirrors the
  original cells; undo removes exactly those rows.
- `reframe(step=1)` is identity; `reframe(step=2)` doubles rows **only for
  distinct drawings** (a 4-frame hold does not become 8 frames).
- `step(n)` then `rollUp` returns the original run for a uniform hold.
- `insert` then `remove` at the same position = identity; `clear` is not
  equivalent to `remove`.
- `duplicateCells(upTo)` never creates a new `DrawingId` (assert drawing
  count is unchanged) — this is the "holds do not duplicate artwork"
  invariant from `05` §3.1, tested at the ported layer too.
- `autoExpose` on an already-exposed level is idempotent.
- Inverted selection corners behave identically to ordered ones.

**Behaviour fixtures** (hand-derived from upstream code; marked as *derived,
not executed* until S8):

| Fixture | Expectation |
|---|---|
| 6 cells `A..F` in one level, reverse | `F E D C B A` |
| 4 cells `A..D`, swing | `A B C D C B A` (rows inserted, total 7) |
| `A A A B B` reframed at step 2, no blanks | 10 rows, 2 frames per drawing |
| `A A A B B` reframed at step 2 with 1 blank | 15 rows with blanks between |
| 5 cells, step 3 | 15 rows, each drawing held 3 |
| blank cell + drawing cell, `getCellRange` | range spans drawings only, blanks preserved inside |

These expectations were read from the upstream bodies at the inspected
commit, not produced by running OpenToonz. They are a starting point for S8,
not evidence of parity.

## 7. Attribution deliverables

| Artefact | Location | Status |
|---|---|---|
| Upstream licence, verbatim | `LICENSES/OpenToonz-LICENSE.txt` | **added**, byte-identical to upstream `LICENSE.txt` |
| Tahoma2D notice | `LICENSES/Tahoma2D-NOTICE.txt` | **added**, verbatim |
| Attribution register | `docs/third-party/OPENTOONZ-ATTRIBUTION.md` | **added** (no code copied yet; per-file rows filled at S1) |
| Per-file provenance header | every adapted file | template in §8 |
| In-app notice | About → "Open source licences" | planned (with the G0 licence screen) |
| Binary distribution notice | store listing / app bundle | planned |

## 8. Provenance header template (required on every adapted file)

```cpp
// Koma-San — adapted from OpenToonz.
//
// SPDX-FileCopyrightText: 2016-2026 DWANGO Co., Ltd. and the OpenToonz
//                          contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Upstream: https://github.com/opentoonz/opentoonz
//   path:   toonz/sources/toonzlib/txsheet.cpp
//   commit: 9392ed5b81b4af2c389f24a93bf15246f6644e2c
//   region: TXsheet::reframeCells (lines 856-920)
//
// Modifications for Koma-San:
//   - TXshCell/QVector replaced with koma::anim::Exposure/std::vector
//   - TFrameId::getNumber() replaced with DrawingNumber::number()
//   - no stage-object/FX/notify coupling; returns the same new row count
//
// The BSD-3-Clause text and disclaimer are in LICENSES/OpenToonz-LICENSE.txt.
// Koma-San's own files remain under Koma-San's licence (see LICENSES/).
```

Rules: one upstream region per header block; if a file mixes regions, list
each; if a file contains no upstream code, it gets no upstream header.

## 9. Divergences to state in code, not discover later

1. **No sub-x-sheets.** A cell cannot reference another level.
2. **Drawing levels only.** No sound/zerary/mesh/palette/child columns.
3. **No stage objects/FX per column.** Exposure is purely temporal.
4. **`resetStepCells` allocation** — upstream uses `new TXshCell[size]` and
   `delete[]`; the port uses `std::vector` (a deliberate, documented change
   with identical behaviour).
5. **Fade curve constants** kept (`MINFADE 0.35`, `MAXFADE 0.95`, thickness
   0–100) so artists get familiar onion-skin behaviour.
6. **Locked columns** are rejected by our model layer, not by the command
   layer.

## 10. Integration with the existing architecture

| Existing decision | Effect of this reuse |
|---|---|
| ADR-0006 Qt-free core | Adapted code is retyped; no exception made |
| ADR-0007 `.koma` format | Exposures stored as references; no format change needed |
| `05` §3.1 exposure invariants | Upstream semantics agree; tests reinforced |
| `09` R7 (animation degeneration) | Reuse *reduces* this risk: proven behaviours instead of new ones |
| Gate G0 (licence route) | BSD-3 is compatible with every route; no new constraint |
| Gate G5 (format freeze) | Unaffected — this is logic, not storage |

## 11. Open questions to settle at review

1. Do we support **sub-x-sheets** at all in v2? (Decides whether `Exposure`
   ever carries a level reference.)
2. Do we adopt OpenToonz's **drawing letters** (`1a`, `1b`) for parity, or keep
   numeric drawings with names? (`DrawingNumber` can carry either.)
3. Is **PDF X-sheet export** wanted later as a native feature? (Nice for
   production use; out of scope now.)
4. Which operations appear in v1's X-sheet UI? (Proposal: set/hold/blank,
   insert/remove, reverse, swing, reframe, step/each, copy/paste, time-stretch
   — the same set the ported code covers.)
