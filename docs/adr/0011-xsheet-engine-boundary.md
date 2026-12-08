# ADR-0011: X-sheet engine boundary and virtualised presentation

**Status:** Accepted (implemented in `src/core/animation/xsheet`)
**Date:** 2026-12-08
**Owner:** Animation architecture (Charter G.2, H.1; brief §3)

## Context

The directive requires the X-sheet engine to be independent of Qt, with eight
clearly separated concerns, and requires the interface not to own the
authoritative exposure data. OpenToonz instead interleaves the sheet, the
command layer, `TApp` singletons, `TUndo`, and Qt Widgets views, which is
exactly what we must not import.

## Decision

The engine is a Qt-free library with these components, in this dependency
order:

```
types / cell_range / model        exposure data (authoritative)
        │
ops / clipboard                  editing operations (transactional)
        │
history                          undo primitives
        │
selection / navigation           view state (never authoritative)
        │
playback / onion_skin            timing evaluation (pure functions)
        │
sheet_engine                     facade: scene + history + selection + ChangeSet
        │
(Qt boundary)                    XSheetModel, QML view, input handlers
```

Rules:

1. **`sheet_engine` is the only mutation path**; it applies ops, pushes undo
   primitives, updates selection and returns `ChangeSet`.
2. **QML never holds document data.** The model is a `QAbstractItemModel`
   view over the core, virtualised: only visible rows are realised, and change
   notifications carry row ranges.
3. **All timing is pure**: `visibleAt(scene, frame)` and onion-skin neighbours
   are functions of the scene, so the view, playback and future export share
   one evaluation.
4. **Undo is primitive-based**, not a snapshot of the sheet (see ADR & `14` §4).
5. **Operations return `ChangeSet`**, enabling incremental repaint instead of
   full invalidation.
6. No Qt type crosses into the engine; the engine's tests link no Qt.

## Consequences

- The X-sheet can be tested headlessly and ported to desktop unchanged.
- Selection/navigation bugs cannot corrupt documents because that state is
  separate from the exposure data.
- The QML layer is replaceable (tablet vs desktop layout) without touching the
  engine.
- Drag gestures, keyboard shortcuts and touch handling remain presentation
  concerns; they call engine operations rather than mutating cells.
