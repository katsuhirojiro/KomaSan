# Third-Party Attribution Register — OpenToonz

**Upstream:** <https://github.com/opentoonz/opentoonz>
**Commit inspected / pinned for reuse:** `9392ed5b81b4af2c389f24a93bf15246f6644e2c` (2026-12-07)
**Licence:** BSD 3-Clause "New" or "Revised" — see `LICENSES/OpenToonz-LICENSE.txt`
(byte-identical copy of upstream `LICENSE.txt`, SHA-256
`0d25442ea242187a08fea3ef810fe702031d55f15bb81a4f4f97b148df988f59`).
**Additional notice:** `LICENSES/Tahoma2D-NOTICE.txt` (portions adapted from
Tahoma2D upstream; not currently applicable to X-sheet code, retained for
completeness).

**Status: code has been adapted.** The first port landed in
`src/core/animation/xsheet/` (rows 1–6, 8–10, 12 below). Every ported file
carries a provenance header naming the upstream path(s), the pinned commit and
the modifications; the table records the real target file, not the planned one.
Rows are `adapted` (logic taken, rewritten around Koma-San types), `reference`
(studied, no code taken) or `planned`.

---

## 1. Obligations we accept (BSD-3-Clause)

1. **Retain the copyright notice** — `Copyright (c) 2016 - 2026, DWANGO Co.,
   Ltd.` and `Copyright (c) 2016 - 2026, the respective contributors` — plus
   the three conditions and the disclaimer, in source and binary distributions.
2. **Reproduce the notice in documentation** accompanying a binary
   distribution (in-app licences screen + store/package notice).
3. **Do not use the names** of the copyright holders or contributors to
   endorse or promote Koma-San.
4. **State modifications** for each adapted file (provenance header + §3).
5. **No reciprocity**: Koma-San's own code keeps its own licence. BSD-3
   imposes no open-source obligation on Koma-San as a whole.

Upstream files carry **no per-file copyright or SPDX headers** (verified: 0
matches across all candidate files), so attribution is constructed here rather
than copied. This is the mechanism that satisfies obligation 1 in practice.

## 2. Files planned for adaptation

| # | Upstream path | Lines | What is taken | Koma-San target | Status |
|---|---|---:|---|---|---|
| 1 | `toonz/sources/include/cellposition.h` | 57 | `CellPosition`, `CellRange` value types (Qt-free) | `src/core/animation/xsheet/cell_range.h` | adapted |
| 2 | `toonz/sources/toonzlib/txsheet.cpp` | 1 860 | cell ops: set/setCells/insert/remove/clear/getCellRange/getMaxFrame | `src/core/animation/xsheet/ops.cpp` (`setCell`, `insertFrames`, `removeFrames`, `clearFrames`) | adapted |
| 3 | same | — | `reverseCells`, `swingCells` | `ops.cpp` (`reverse`, `swing`) | adapted |
| 4 | same | — | `stepCells`, `eachCells`, `resetStepCells`, `rollupCells`, `rolldownCells`, `duplicateCells` | `ops.cpp` (`step`, `each`, `resetStep`, `rollUp`, `rollDown`, `duplicateTo`) | adapted |
| 5 | same | — | `reframeCells`, `timeStretch` | `ops.cpp` (`reframe`, `timeStretch`, `increaseStep`, `decreaseStep`, `extendHold`) | adapted |
| 6 | same | — | `incrementCells` (autoexpose) | `ops.cpp` (`autoExpose`, `exposeDrawings`) | adapted; `exposeLevel` overloads not ported |
| 7 | `toonz/sources/include/toonz/txsheet.h` | 606 | API shape / documented semantics of the above | reference only (no code) | — |
| 8 | `toonz/sources/toonz/celldata.cpp/.h` | 226 + 66 | clipboard rules: insert vs overwrite, numbers-only paste | `src/core/animation/xsheet/clipboard.{h,cpp}` | adapted; Qt mime data replaced by a value type |
| 9 | `toonz/sources/toonz/cellselection.h` | 138 | operation set and selection-range semantics | `cell_range.h`, `selection.h` (`SelectionState`) | adapted (semantics only) |
| 10 | `toonz/sources/toonz/cellselection.cpp` | 4 006 | undo *strategies* per operation (what must be recorded to reverse it) | `src/core/animation/xsheet/history.{h,cpp}` (`hist::Txn`, `UndoStack`) | adapted (strategies, not code) |
| 11 | `toonz/sources/toonzlib/onionskinmask.cpp`, `include/toonz/onionskinmask.h` | 332 + 192 | fade curve constants (0.35–0.95 by thickness 0–100), offset semantics | `src/core/animation/xsheet/onion_skin.{h,cpp}` | offset semantics ported; fade curve **not yet implemented** |
| 12 | `toonz/sources/include/tfilepath.h` (`TFrameId`) | 340 | drawing-number concept (number + optional letter), comparison/ordering | `types.h` (`DrawingNumber`, `std::string` suffix) | adapted |
| 13 | `toonz/sources/toonzlib/txshlevelcolumn.cpp` | 375 | column cell access patterns (`setCell`, `insertCell`, `removeCell`, `searchCell`) | `model.h` (`Level` sheet + sorted registry) | reference only |
| 14 | `toonz/sources/toonz/xsheetdragtool.cpp` | 2 066 | drag semantics: lift-and-insert vs overwrite, hold extension from the last frame | `ops.cpp` (`moveCells`, `extendHold`) | reference only (semantics studied, no code taken) |

**Not used, for the record:** `xsheetviewer.*`, `xshcellviewer.*`,
`xshcolumnviewer.*`, `xshrowviewer.*`, `xshnoteviewer.*`, `xsheetdragtool.*`,
`xshcellmover.*`, `xshtoolbar.*`, `xshbreadcrumbs.*`, `frameheadgadget.*`,
`exportxsheetpdf.*`, `xsheetcmd.cpp`, `columncommand.cpp`, all sound/zerary/
mesh/palette/child-level sources, and everything under `thirdparty/`.

## 3. Modifications applied to every ported file

Stated in each file's header and summarised here:

- OpenToonz types (`TXshCell`, `TXshColumn`, `TXshLevel`, `TFrameId`,
  `CellPosition`, `TRect`, `QVector`, `QString`) replaced by Koma-San value
  types (`Exposure`, `Level`, `Drawing`, `DrawingNumber`, `CellPos`, `Rect`,
  `std::vector`, `std::string`).
- Application coupling removed: `TApp`, `TUndo`, `TUndoManager`, `TApp::
  notify*`, `ToonzScene`, stage objects, FX DAG, expression monitors, sounds.
- `resetStepCells` reimplemented with `std::vector` instead of raw
  `new[]`/`delete[]` (behaviour identical, allocation bug class removed).
- Locked-column enforcement moved from the command layer to the model layer.
- No sub-x-sheet or cross-level cell references (see
  `docs/architecture/11` §5); `LevelRef` keeps the door open (ADR-0010).
- `timeStretch` clamps the resampled index to the source span; upstream reads
  one element past a `new TXshCell[oldNr]` array for growth ratios where
  `round(i*old/new) == old` (e.g. 3→6). Behavioural difference recorded in
  `docs/architecture/13` §7.
- `CellRange::none()` added because a normalising range cannot express the
  "invalid position" upstream uses for an empty intersection.
- `autoExpose` rebuilt as a single span replacement with the same alignment
  rule as `incrementCells`; unordered columns are a no-op, as upstream's
  boolean failure is.
- Formatting per Koma-San `clang-format`; names in `koma::anim` namespace.

## 4. Where the notice appears in a Koma-San distribution

| Surface | Content |
|---|---|
| Source tree | `LICENSES/OpenToonz-LICENSE.txt`, this register, per-file headers |
| App → About → Open source licences | Full BSD-3 text + "This product includes software developed by DWANGO Co., Ltd. and the OpenToonz contributors." |
| Store listing / package notes | One-line attribution + link to the licence text |
| Release notes | Attribution block repeated for the release |

## 5. Review log

| Date | Change | Reviewer |
|---|---|---|
| 2026-12-08 | Register created; upstream commit pinned; licence files copied verbatim; no code ported | architecture |
| 2026-12-08 | First port landed in `src/core/animation/xsheet/` (cell coords, ops, clipboard, history, onion offsets, drawing numbers); statuses updated to `adapted`; divergences recorded | implementation |

Any future change to the pinned commit, or any new upstream file considered,
must add a row here.
