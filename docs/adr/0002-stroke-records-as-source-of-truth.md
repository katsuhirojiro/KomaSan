# ADR-0002: Stroke Records as Source of Truth

**Status:** Accepted
**Date:** 2026-12-08
**Owner:** Drawing architecture (Charter G.1, E)

## Context

The document must support undo/redo, independent page editing, exposure
preservation, template preservation, reliable save/reopen and recovery —
without flattening (Charter E). Pixel-only storage would make undo,
re-rendering and non-destructive edits expensive or impossible.

## Decision

Every `Layer` stores ordered `Stroke` records (brush parameters + subpixel
points with pressure). Rendering is always a function of stroke records.
Live input stamps dabs incrementally for latency; commit records the stroke
once and re-renders from records, guaranteeing saved == displayed.

## Consequences

- Undo/redo = stroke add/remove (command stack, `history.js`).
- Thumbnails are derived caches, never sources of truth.
- Storage grows with artwork, not canvas area.
- Future pixel payloads (scans, paint) are added as a second layer payload
  type; the stroke path is unaffected.
- The renderer's tile caches (ADR-0005) rasterise the same records; format unchanged.
