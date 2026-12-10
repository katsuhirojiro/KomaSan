# Koma-San documentation

| Document | What it is |
|---|---|
| [`CHARTER.md`](./CHARTER.md) | The product charter: identity, philosophy, workflows, scope, definition of success |
| [`ARCHITECTURE.md`](./ARCHITECTURE.md) | One-screen orientation and pointer to the authoritative set |
| [`architecture/`](./architecture/README.md) | Technical architecture: stack evaluation, rendering, modules, repository, data models, Android input, build, licensing, risks, desktop path |
| [`design/`](./design/README.md) | Mobile UX and interaction architecture: current-UI audit, reference principles, wireframes, animation interaction diagrams, interaction spec, implementation plan |
| [`adr/`](./adr/) | Decision records (including superseded ones, kept for history) |
| [`RESEARCH.md`](./RESEARCH.md) | Research into Clip Studio Paint, Krita, OpenToonz, and the framework decision |
| [`TESTING.md`](./TESTING.md) | Test layers, qualification gates, and the current (empty) evidence status |
| [`ROADMAP.md`](./ROADMAP.md) | Order of work and milestones |
| [`third-party/OPENTOONZ-ATTRIBUTION.md`](./third-party/OPENTOONZ-ATTRIBUTION.md) | Attribution register for OpenToonz-derived X-sheet logic |

## ADR index

| ADR | Title | Status |
|---|---|---|
| [0001](./adr/0001-technology-strategy.md) | Technology strategy (web prototype) | **superseded** by 0004 |
| [0002](./adr/0002-stroke-records-as-source-of-truth.md) | Stroke records as source of truth | accepted |
| [0003](./adr/0003-document-format-and-migration.md) | Document format (single JSON) | **superseded** by 0007 |
| [0004](./adr/0004-qt6-cpp20-stack.md) | Qt 6.12 LTS + C++20 + CMake | accepted |
| [0005](./adr/0005-tile-renderer.md) | Tiled QRhi canvas renderer via QQuickRhiItem | accepted (gate G2) |
| [0006](./adr/0006-qt-free-core.md) | The creative engine has no Qt dependency | accepted |
| [0007](./adr/0007-document-container.md) | `.koma` container format | accepted (freeze at G5) |
| [0008](./adr/0008-input-source-abstraction.md) | Input source abstraction (Qt first, native fallback) | accepted (gate G1) |
| [0009](./adr/0009-opentoonz-xsheet-reuse.md) | Reuse of OpenToonz X-sheet logic (port-with-provenance) | accepted; first port landed (see attribution register) |
| [0010](./adr/0010-extensible-level-reference.md) | Extensible level-reference abstraction (not drawing-only) | accepted |
| [0011](./adr/0011-xsheet-engine-boundary.md) | X-sheet engine boundary (Qt-free core, QML presentation) | accepted |

## Conventions

- Architecture content lives in `architecture/`; ADRs record decisions and
  their consequences; neither duplicates the other.
- Superseded decisions are marked, never deleted — the history explains why
  the current shape exists.
- Anything unmeasured is labelled a budget, a risk or an open question. This
  documentation set contains no performance claims.
