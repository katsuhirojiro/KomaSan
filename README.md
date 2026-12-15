# Koma-San

A lightweight but capable 2D creative application combining drawing,
multipage storyboarding and traditional animation. Android tablets first;
Windows and macOS later, from the same core.

**Status: architecture definition. No application code yet.**

This repository currently contains the product charter and the technical
architecture set — deliberately. The direction is to settle the object model,
rendering approach, input strategy, storage format, licence position and
module boundaries before creative functionality exists, so the Android
product does not have to be rewritten for desktop.

---

## Stack (decided, with conditions)

| | |
|---|---|
| Language | C++20 |
| Framework | Qt 6.12.1 LTS — Core, Gui, Qml, Quick, QuickControls2 (LGPLv3 modules only) |
| UI | Qt Quick + QML (interface only; no creative logic in QML) |
| Rendering | One bespoke QRhi 2D compositor: tiled canvas, dirty-region updates, live stroke geometry, onion skin, playback |
| Core engine | Pure C++20, **no Qt, no OS APIs** — documents, brushes, strokes, animation, format, undo |
| Build | CMake ≥ 3.25 + Ninja + `CMakePresets.json`; Android via Qt's CMake API (APK/AAB) |
| Storage | `.koma` container: JSON manifest + binary stroke blobs + original assets |
| Animation | Koma-San model (drawings vs exposures), with exposure algorithms adapted from OpenToonz under BSD-3 — logic reused, Qt types not |

Three conditions can still change the plan, and they are gates, not
assumptions: **stylus fidelity on Android (G1)**, **canvas latency on the
reference tablet (G2)**, and **the Qt licence route (G0)**.

## Read this first

- [`docs/CHARTER.md`](docs/CHARTER.md) — what Koma-San is, and is not.
- [`docs/architecture/README.md`](docs/architecture/README.md) — the ten
  architecture deliverables, the stack decision, and the gates.
- [`docs/architecture/09-risks.md`](docs/architecture/09-risks.md) — what
  could go wrong and how each risk is tested.
- [`docs/ROADMAP.md`](docs/ROADMAP.md) — what happens next, in order.
- [`docs/TESTING.md`](docs/TESTING.md) — test layers and qualification
  status (currently: nothing executed).

## Honest status

- No source code, no CMake files, no build.
- No Android device has run this design; no latency, memory or frame-rate
  figure has been measured. The numbers in the architecture documents are
  budgets to be met, not results.
- Android drawing quality will be claimed only after device qualification
  (Charter H.3).

## Next steps

1. Decide the licence route (G0).
2. Three throwaway spikes: renderer skeleton (G2 data), input probe (G1),
   format round-trip (G4/G5).
3. Only then begin the core model and the Draw workflow.
