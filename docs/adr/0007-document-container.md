# ADR-0007: `.koma` container format (ZIP + JSON manifest + binary stroke blobs)

**Status:** Accepted (v1 draft; freeze at gate G5)
**Date:** 2026-12-08
**Supersedes:** ADR-0003 (single-JSON document)
**Owner:** Storage architecture (Charter G.3, E)

## Context

A project holds many pages, embedded source images, per-drawing stroke data
that can reach millions of points, and derived thumbnails. A single JSON file
would balloon in size, force a full rewrite per edit, and make partial
corruption fatal. The format must be platform-independent, versioned,
migratable, recoverable, and readable by tools.

## Decision

A ZIP container (`.koma`) with:

- `mimetype`, `manifest.json` (format version, app version, per-entry CRCs),
- `document.json` (project, pages, scenes, levels, exposures, layer metadata),
- `assets/<id>.png` — original imported bytes, never re-encoded,
- `strokes/<id>.kstb` — versioned binary stroke blobs, varint deltas,
  little-endian, fixed field widths,
- `previews/*.png` — derived, disposable,
- `workspace.json` — disposable view hints.

Rules:

1. **Never flatten.** Editable stroke records and exposure references are the
   source of truth; rendered images are derived.
2. **Build v2:** unknown JSON keys and unknown ZIP entries are preserved on
   round-trip.
3. **Versioning:** a newer major `formatVersion` is refused with a clear
   message; additive changes do not bump it; migrations are pure, individually
   tested functions with fixture documents.
4. **Atomic save:** temp file in the same directory, fsync, atomic rename;
   autosave alongside; explicit recovery prompt on open.
5. **Partial tolerance:** a damaged preview or one damaged stroke blob must not
   prevent opening the project; affected layers open read-only with a report.
6. **No absolute paths, no platform storage concepts, no device identity.**

## Consequences

- Edits rewrite only the affected stroke blob, not the whole document.
- Deterministic serialisation enables golden-file and content-hash tests.
- Two independent version numbers (container/JSON and stroke blob) so either
  can evolve without disturbing the other.
- Requires a pinned zip library in core (`miniz`, MIT) and a pinned JSON
  library (`nlohmann/json`, MIT) — recorded in the licence register.
- Undo history is session-scoped in v1; the format reserves the section name
  for a future opt-in.
