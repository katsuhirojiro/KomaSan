# Third-Party Attribution Register — OpenToonz

**Upstream:** <https://github.com/opentoonz/opentoonz>
**Commit inspected / pinned for reuse:** `9392ed5b81b4af2c389f24a93bf15246f6644e2c` (2026-12-07)
**Licence:** BSD 3-Clause "New" or "Revised" — see `LICENSES/OpenToonz-LICENSE.txt`
(byte-identical copy of upstream `LICENSE.txt`, SHA-256
`0d25442ea242187a08fea3ef810fe702031d55f15bb81a4f4f97b148df988f59`).
**Additional notice:** `LICENSES/Tahoma2D-NOTICE.txt` (portions adapted from
Tahoma2D upstream; not currently applicable to X-sheet code, retained for
completeness).

**Status: no OpenToonz code has been copied into Koma-San yet.** This
register fixes the obligations before the first line is ported. Rows marked
`planned` become `ported` when the corresponding Koma-San file exists and
carries its provenance header.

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
| 1 | `toonz/sources/include/cellposition.h` | 57 | `CellPosition`, `CellRange` value types (Qt-free) | `src/core/animation/xsheet/cell_position.h`, `cell_range.h` | planned |
| 2 | `toonz/sources/toonzlib/txsheet.cpp` | 1 860 | cell ops: set/setCells/insert/remove/clear/getCellRange/getMaxFrame | `cell_ops.cpp` | planned |
| 3 | same | — | `reverseCells`, `swingCells` | `ops_patterns.cpp` | planned |
| 4 | same | — | `stepCells`, `eachCells`, `resetStepCells`, `rollupCells`, `rolldownCells`, `duplicateCells` | `ops_patterns.cpp`, `ops_timing.cpp` | planned |
| 5 | same | — | `reframeCells`, `timeStretch` | `ops_timing.cpp` | planned |
| 6 | same | — | `exposeLevel` (3 overloads), `incrementCells` | `ops_expose.cpp` | planned |
| 7 | `toonz/sources/include/toonz/txsheet.h` | 606 | API shape / documented semantics of the above | reference only (no code) | — |
| 8 | `toonz/sources/toonz/celldata.cpp/.h` | 226 + 66 | clipboard rules: insert vs overwrite, numbers-only paste, type compatibility | `clipboard.cpp` | planned |
| 9 | `toonz/sources/toonz/cellselection.h` | 138 | operation set and selection-range semantics | reference + `cell_range.h` | planned |
| 10 | `toonz/sources/toonz/cellselection.cpp` | 4 006 | undo *strategies* per operation (what must be recorded to reverse it) | `koma::history` transactions | planned |
| 11 | `toonz/sources/toonzlib/onionskinmask.cpp`, `include/toonz/onionskinmask.h` | 332 + 192 | fade curve constants (0.35–0.95 by thickness 0–100), offset semantics | `onion_skin.cpp` | planned |
| 12 | `toonz/sources/include/tfilepath.h` (`TFrameId`) | 340 | drawing-number concept (number + optional letter), comparison/ordering | `drawing_number.h` (std types only) | planned |
| 13 | `toonz/sources/toonzlib/txshlevelcolumn.cpp` | 375 | column cell access patterns (`setCell`, `insertCell`, `removeCell`, `searchCell`) | `cell_ops.cpp` | planned |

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
  `docs/architecture/11` §5).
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

Any future change to the pinned commit, or any new upstream file considered,
must add a row here.
