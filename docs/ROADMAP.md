# Koma-San Roadmap (Charter J)

**Current position:** J.3–J.4 — architecture defined, technical foundation
specified, **no code written**. This is deliberate: the brief requires
architecture definition before implementation.

---

## Done

- [x] **J.1 Product understanding** — [`CHARTER.md`](./CHARTER.md)
- [x] **J.2 Research → decisions** — [`RESEARCH.md`](./RESEARCH.md) (CSP, Krita,
      OpenToonz) and [`architecture/01`](./architecture/01-technology-evaluation.md)
      (Qt 6, Android toolchain, licensing)
- [x] **J.3 Architecture** — [`architecture/`](./architecture/README.md) +
      ADRs 0002, 0004–0008: object model, rendering approach, module
      boundaries, input seam, container format, desktop path
- [x] **J.4 Technical foundation specified** — repository structure, CMake
      target graph, build presets, test layers, dependency/licence register,
      risk register

## Next, in order

1. **G0 — licence decision** (blocks distribution and module availability).
   Deliverable: route (commercial / LGPL programme / GPL) + register update.
2. **Spike 1 — canvas renderer skeleton.** One window, one tiled QRhi
   compositor, synthetic stroke replay, `RenderStats`. Purpose: G2 data,
   not a feature.
3. **Spike 2 — input probe.** Log `QInputDevice` capabilities and sample
   retention on 3 devices; add the native source if needed. Purpose: G1.
4. **Spike 3 — format round-trip.** Write/read a container with two pages, one
   template asset, one scene with holds; fault-inject a save. Purpose: G4/G5.
5. **Then, and only with gates green:** core model, brush engine, page
   manager, X-sheet, UI shells (Charter J.5 complete workflows).

**Parallel, before the X-sheet UI:** port the OpenToonz exposure algorithms
(plan [`architecture/12`](./architecture/12-opentoonz-integration-plan.md),
steps S1–S6 are pure-core and UI-independent), then complete the human parity
verification (S8) against a real OpenToonz build. Progress: S1–S6 core is
implemented and tested (docs `13`–`16`); `tools/bench`, the serialiser and the
QML presentation layer are the next core-side gaps.

Spikes are throwaway by design and are not promoted into production code
without the ADR process — Charter H.1 forbids experimental code quietly
becoming production.

## Milestones after the gates

| Milestone | Content | Exit criteria |
|---|---|---|
| M1 Draw | project/page model, 10 brushes, stabilisation, layers, undo, save/recover, tablet shell | artist can sketch and reopen reliably |
| M2 Storyboard | page manager, template import/repeat, reorder/duplicate/rename/delete, thumbnails | multipage workflow end-to-end (Charter C.1) |
| M3 Animate | levels, drawings, X-sheet (including ported OpenToonz exposure ops), holds/blanks/substitution, onion skin, playback | traditional animation workflow end-to-end (Charter C.3); reverted parity claim if S8 not done. *Core engine:* Qt-free sheet model, all ported operations (including drag-move), undo primitives, sheet-section serialisation, view contract, 15 474 assertions; *interface:* the Qt Quick X-sheet now builds and runs in CI with Qt 6.12.1 (bridge + QML runtime tests + smoke run, docs 17 §6–§8), so M3's interface item is no longer blocked — the `.koma` container and the keyboard controller are still open |
| M4 Integrate & qualify | one product, device qualification, performance report (Charter J.6) | G1–G5 green on reference hardware |
| M5 Desktop (later) | platform adapters + desktop shell | same core, no rewrite (see `10`) |

## Not planned (Charter I)

Manga production suite, print pipeline, pigment/wet media, 3D, generative AI,
cloud collaboration, social features, marketplaces, node workflows, effects
systems. New ideas must pass the Charter I five questions before entering this
list.
