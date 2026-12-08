# ADR-0009: Reuse of OpenToonz X-sheet logic (port-with-provenance)

**Status:** Accepted (investigation complete; implementation not started)
**Date:** 2026-12-08
**Owner:** Animation architecture (Charter D.3, G.2, J.2)
**Evidence:** [`../architecture/11-opentoonz-xsheet-investigation.md`](../architecture/11-opentoonz-xsheet-investigation.md),
[`../architecture/12-opentoonz-integration-plan.md`](../architecture/12-opentoonz-integration-plan.md)

## Context

Koma-San is permitted to reuse the official OpenToonz X-sheet implementation.
An audit of upstream `9392ed5` found:

- the exposure engine lives in `toonzlib/txsheet.cpp` (cell ops, reverse,
  swing, step, each, rollup, rolldown, reframe, time-stretch, exposeLevel,
  increment),
- the model types are **Qt-typed** (`TXshLevel` is a `QObject`, `TFrameId`
  holds a `QString`, `TXsheet` includes `QVector`, `OnionSkinMask` uses
  `QList`),
- `TXsheet` is coupled to the scene graph (stage objects, FX DAG, sounds,
  expressions, observers),
- the licence is **project-level BSD-3** with **no per-file headers**,
- the viewer is Qt Widgets/`QPainter` (~12 000 lines) and not reusable for a
  Qt Quick tablet UI.

## Decision

1. **Port the logic, not the types.** Algorithm bodies from the exposure
   engine are adapted into `koma::anim::xsheet` using Koma-San value types,
   preserving behaviour, with no OpenToonz class crossing the boundary.
2. **Only one file is copied nearly as-is:** `include/cellposition.h`
   (Qt-free, 57 lines).
3. **Never vendor** `TXsheet`, `TXshCell`, `TFrameId`, the viewer, the command
   layer, `TApp`, `TUndo`, sound/FX/zerary/mesh/palette/child-level code, or
   anything from `thirdparty/`.
4. **The core remains Qt-free** (ADR-0006). Adapted code lives in
   `src/core/animation/xsheet/`.
5. **Provenance is mandatory:** every adapted file carries upstream path,
   pinned commit, region, and modification list; the register is
   `docs/third-party/OPENTOONZ-ATTRIBUTION.md`.
6. **Licence compliance:** reproduce upstream `LICENSE.txt` verbatim
   (`LICENSES/OpenToonz-LICENSE.txt`), retain the Tahoma2D notice, add in-app
   attribution, and state no endorsement.
7. **Koma-San's own licence is unaffected** — BSD-3 is permissive; no
   copyleft reaches Koma-San code.
8. **Parity is claimed, then verified.** Property tests plus a human
   verification pass against a real OpenToonz build (step S8). Until that
   pass, no "OpenToonz parity" claim may appear in release notes.

## Consequences

- ≈900–1 300 lines of adapted, tested exposure logic instead of a
  from-scratch X-sheet, with OpenToonz's semantics for holds, blanks,
  reframing, swinging and stepping.
- No new dependencies and no Qt in the core.
- Attribution work is real work: register rows, file headers, About screen,
  release notes.
- The X-sheet **UI** is still fully Koma-San-native (QML), so tablet
  interaction is designed for our product rather than inherited from a
  desktop widget stack.
- Divergences are explicit: no sub-x-sheets, drawing levels only, no stage
  objects/FX, locked columns enforced at the model layer.
- If the upstream commit is ever changed, this ADR and the register must be
  re-verified rather than assumed.
