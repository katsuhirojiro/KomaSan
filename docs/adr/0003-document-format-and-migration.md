# ADR-0003: Document Format, Persistence and Migration

**Status:** SUPERSEDED by ADR-0007 (container format) — kept for history only
**Superseded by:** [0007-document-container.md](./0007-document-container.md)
**Date:** 2026-12-08
**Owner:** Document architecture (Charter G.3, E)

## Context

Koma-San needs its own native document format (Charter L) supporting reliable
saving, reopening, recovery after interruption, undo/redo, independent page
editing, exposure preservation, template preservation and migration — locally,
without accounts or cloud (Charter B.4).

## Decision

- **Format:** versioned JSON, `formatVersion: 1`, extension `.komasan.json`.
  Contains project metadata, assets, pages, scenes, levels, drawings,
  exposures and stroke records. Never a flattened bitmap.
- **Prototype storage:** `localStorage` under a single key, debounced
  autosave on every mutation, plus explicit Save. On launch, a dirty
  autosave newer than the last explicit save is restored and reported as
  recovered work.
- **Android storage:** same manifest schema; large assets move to files
  (Room for metadata, files for images). The schema is the contract.
- **Migration:** pure `migrate(doc)` function, tested. Unknown future
  versions are rejected with an explicit error, never silently mangled.
- **Export:** full-fidelity `.komasan.json` + derived PNG (current page or
  animation frame) for sharing. PNG is never re-imported as the source of
  truth (it may be imported as a new template asset instead).

## Consequences

- Recovery is a designed path, not an accident of browser behaviour.
- Format evolution is additive; old projects always open.
- Template replacement swaps `assetId` only; artwork is preserved by
  construction.
