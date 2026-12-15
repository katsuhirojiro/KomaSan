# Koma-San Architecture — Orientation

This file is the **entry point only**. The authoritative architecture set is
[`architecture/`](./architecture/README.md), and decisions are recorded in
[`adr/`](./adr/). Do not duplicate architecture content here; if something in
this file disagrees with `architecture/`, the latter wins and this file gets
fixed.

---

## In one screen

Koma-San is a Qt 6.12 / C++20 application for Android tablets first, with
Windows and macOS to follow without a rewrite.

```
┌──────────────────────────────────────────────────────────────┐
│ C. Interface — Qt Quick + QML (tablet shell now, desktop     │
│    shell later); models and controllers are C++              │
├──────────────────────────────────────────────────────────────┤
│ B. Rendering — one QRhi compositor, tiled canvas, dirty       │
│    regions, live stroke geometry, onion skin, playback        │
├──────────────────────────────────────────────────────────────┤
│ A. Core creative engine — pure C++20, no Qt, no OS:           │
│    documents · pages · brushes · strokes · layers · undo ·    │
│    drawings · levels · exposures · playback · format · recovery│
├──────────────────────────────────────────────────────────────┤
│ D. Platform — storage, image import, lifecycle, display,      │
│    input (Qt events + optional native Android stylus source)  │
└──────────────────────────────────────────────────────────────┘
```

## The identities that must never blur (Charter E)

`Project` ⊃ `Page`s and `Scene`s. A `Scene` owns `Level`s; a `Level` owns
`Drawing`s plus an exposure sheet of references (or blanks). An **exposure is a
reference, not a copy**. A **page is not an animation drawing**. A **template
layer is not artwork** and is not writable. `Asset`s are preserved source
images, never re-encoded. Session state (zoom, tool selection) is not document
state.

## Read next

- [`architecture/README.md`](./architecture/README.md) — the ten deliverables,
  the stack decision and the gates (G0–G5).
- [`architecture/01-technology-evaluation.md`](./architecture/01-technology-evaluation.md) —
  why Qt, what it is weak at, when we would walk away.
- [`architecture/03-modules.md`](./architecture/03-modules.md) —
  module boundaries and dependency rules.
- [`architecture/05-data-models.md`](./architecture/05-data-models.md) —
  document and animation model, container format, migration, recovery.
- [`architecture/09-risks.md`](./architecture/09-risks.md) — risks and the
  tests that prove each mitigation.

## Status honesty

No code exists. No Android device has run this design. Every latency, memory
and frame-rate number in these documents is a **budget to be measured**, and
`TESTING.md` records that device qualification has **not** been performed.
