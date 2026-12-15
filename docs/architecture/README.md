# Koma-San — Technical Architecture Definition

**Status:** Architecture definition · **not** an implementation plan that has
been executed. No application code exists, no line of this architecture has
been validated on Android hardware yet. Everything below is a proposal with
explicit decision gates, and this document says which claims are facts
(from documentation), which are engineering judgement, and which must still
be measured.

**Companion documents**

| # | Deliverable requested | Document |
|---|---|---|
| 1 | Technology evaluation (is Qt suitable?) | [`01-technology-evaluation.md`](./01-technology-evaluation.md) |
| 2 | Rendering approach comparison | [`02-rendering.md`](./02-rendering.md) |
| 3 | Module architecture & dependency diagram | [`03-modules.md`](./03-modules.md) |
| 4 | Source-code / repository structure | [`04-repository.md`](./04-repository.md) |
| 5 | Document & animation data-model boundaries | [`05-data-models.md`](./05-data-models.md) |
| 6 | Android input & stylus strategy | [`06-input-android.md`](./06-input-android.md) |
| 7 | Build & deployment strategy | [`07-build-and-deploy.md`](./07-build-and-deploy.md) |
| 8 | Dependency & licence assessment | [`08-dependencies-licensing.md`](./08-dependencies-licensing.md) |
| 9 | Risks and how they are tested | [`09-risks.md`](./09-risks.md) |
| 10 | How the same core reaches Windows/macOS | [`10-desktop-path.md`](./10-desktop-path.md) |
| 11 | OpenToonz X-sheet investigation (files, deps, licences) | [`11-opentoonz-xsheet-investigation.md`](./11-opentoonz-xsheet-investigation.md) |
| 12 | OpenToonz X-sheet integration plan | [`12-opentoonz-integration-plan.md`](./12-opentoonz-integration-plan.md) |
| 13 | X-sheet capability matrix (Koma-San vs OpenToonz) | [`13-xsheet-fidelity-matrix.md`](./13-xsheet-fidelity-matrix.md) |
| 14 | X-sheet optimisation: storage, caches, benchmarks, budgets | [`14-xsheet-optimisation.md`](./14-xsheet-optimisation.md) |
| 15 | X-sheet data model (extensible level references) | [`15-xsheet-data-model.md`](./15-xsheet-data-model.md) |
| 16 | X-sheet verification strategy | [`16-verification.md`](./16-verification.md) |
| 17 | X-sheet interface: virtualised Qt Quick layer and core contract | [`17-xsheet-interface.md`](./17-xsheet-interface.md) |
| 18 | Shared document, `.koma` container, input→pixels pipeline, measured tool costs | [`18-drawing-pipeline.md`](./18-drawing-pipeline.md) |
| 19 | Canvas foundation: tiles, camera, cache, compositor, layers, undo, Qt item, measurements | [`19-canvas-foundation.md`](./19-canvas-foundation.md) |
| 20 | Stylus input, tools, vector editing and the measured canvas | [`20-input-tools-vector.md`](./20-input-tools-vector.md) |
| 21 | Shared document and workspace integration: one document, one history, three workspaces | [`21-shared-document-integration.md`](./21-shared-document-integration.md) |
| 22 | Drawing workflow: first stroke, identity, exposure | [`22-drawing-workflow.md`](./22-drawing-workflow.md) |
| 23 | Workflow closure and audit: what was wrong, what is now measured | [`23-workflow-closure-and-audit.md`](./23-workflow-closure-and-audit.md) |
| 24 | Android: the same C++/QML application builds and packages in CI; what that does and does not prove | [`24-android-build.md`](./24-android-build.md) |
| 25 | Crash recovery: the journal, what it refuses, and the process-death test | [`25-recovery.md`](./25-recovery.md) |
| 26 | Physical-device qualification: the APK, the protocol, and what is still pending | [`26-device-qualification.md`](./26-device-qualification.md) |
| 27 | The application shell, the project flow and the tool rail: one application, three project types, and the defects the runtime suite found | [`27-application-shell-and-tool-rail.md`](./27-application-shell-and-tool-rail.md) |
| 28 | Redmi Pad SE qualification: the package, its hash, the protocol and an empty result table (no device evidence yet) | [`28-redmi-pad-se-qualification.md`](./28-redmi-pad-se-qualification.md) |
| 29 | Android compatibility: the unsigned-package root cause, the signing identity, the supported matrix and what is tested where | [`29-android-compatibility.md`](./29-android-compatibility.md) |

Decisions are recorded as ADRs in [`../adr/`](../adr/), product context in
[`../CHARTER.md`](../CHARTER.md), research notes in
[`../RESEARCH.md`](../RESEARCH.md), acceptance/qualification in
[`../TESTING.md`](../TESTING.md), sequencing in [`../ROADMAP.md`](../ROADMAP.md).

---

## Bottom line

**Qt 6.12 LTS + C++20 + CMake + Qt Quick/QML, with a Qt-free core and a
QRhi-based tiled canvas renderer, is suitable — conditionally.**

The conditions matter, because three of them can invalidate the stack:

1. **Stylus fidelity.** Qt's Android input translation is the weakest link.
   Qt historically delivered stylus pressure/tilt on Android only after
   custom patching (Krita had to fix Qt for this). We must not assume Qt
   gives us every pressure sample and historical point. Mitigation is
   architectural, not hopeful: input acquisition sits behind an interface
   with a Qt implementation and a fallback native `MotionEvent` collector.
   → Gate **G1** in [`06-input-android.md`](./06-input-android.md).
2. **Canvas rendering performance** on a 6 GB tablet with a mobile GPU. The
   renderer is designed as a tiled, region-update compositor behind an
   interface, with a CPU tip rasteriser first and GPU tips only if measured
   necessary. QPainter-on-a-texture (`QQuickPaintedItem`) is rejected as the
   default live-canvas path on documented grounds. → Gate **G2** in
   [`02-rendering.md`](./02-rendering.md).
3. **Licensing.** Qt Canvas Painter — the most attractive ready-made GPU 2D
   API in Qt 6.12 — is **GPL-only** for open-source users. Qt Quick 3D,
   Virtual Keyboard and the QML compiler are likewise GPL-only. A
   closed-source Koma-San may use LGPLv3 essential modules only, and the
   LGPLv3 relinking/installation obligations on Android need a deliberate
   decision (commercial licence vs. LGPL compliance vs. GPL release), not an
   accident. → [`08-dependencies-licensing.md`](./08-dependencies-licensing.md).

If G1 or G2 fails on the reference device, the escape route is **not** a
rewrite: the core is pure C++ with no Qt dependency, so only the renderer
(and, if needed, the input adapter) is replaced. That is the main reason the
architecture is shaped this way.

## Stack decision (summary)

| Element | Decision | Why |
|---|---|---|
| Language | C++20, no exceptions across module boundaries, no RTTI in core hot paths | Qt 6.12 builds with C++17 minimum; C++20 is available with NDK r30/Clang 21 and MSVC 2022. Concepts/`std::span`/designated initialisers pay off in geometry and serialisation code. |
| Framework | Qt 6.12.1 (LTS) | Only mature cross-platform toolkit that covers Android tablets today **and** Windows/macOS later with one UI stack, one renderer abstraction (QRhi), and native packaging. 6.12 is the current LTS (released 2026-09-30, 6.12.1 on 2026-11-23). |
| UI | Qt Quick + QML, Material/own style | Tablet gestures, 60/120 Hz animations, declarative layouts that adapt to desktop later. |
| Core logic | Pure C++20, zero Qt, zero OS APIs | Testable on any host, portable to a future non-Qt shell, protects against Qt API churn. |
| Rendering | One bespoke QRhi 2D compositor, exposed to QML through a `QQuickRhiItem`, tiled with dirty-rect uploads; CPU tip rasteriser first | See [`02-rendering.md`](./02-rendering.md). |
| Build | CMake ≥ 3.25 + Ninja + `CMakePresets.json` | Qt 6.12 requires CMake 3.25; presets keep Android/desktop builds reproducible. |
| Storage | Documented container: ZIP + JSON manifest + binary stroke blobs | See [`05-data-models.md`](./05-data-models.md). |

Rejected outright: Kotlin as the application language (per instruction and
because it would put the creative engine on a platform-specific runtime);
QML-hosted business logic; `QQuickPaintedItem` as the live canvas;
QGraphicsView/`QPainter` widget canvas on Android; multiple renderer backends
built in parallel; cloud/network/database dependencies.

## What is *not* claimed here

- No latency, memory or frame-rate figure below is measured. All numeric
  targets are **budgets**, defined so that a later measurement can pass or
  fail them ([`02-rendering.md`](./02-rendering.md) §7).
- No Android device has run this architecture.
- No Qt version has been built in this repository.

## Interface and input

| Doc | Subject |
|---|---|
| [`27-application-shell-and-tool-rail.md`](27-application-shell-and-tool-rail.md) | the shell and the tool rail |
| [`30-input-and-interface-reset.md`](30-input-and-interface-reset.md) | why the interface did not respond: the window-wide event filter, the missing gestures, the per-sample costs, the fix, and the runtime tests that prove it |

The visual language those surfaces are drawn in lives in docs/design/08.

## Decision gates (chronological)

| Gate | Question | Evidence required | Blocks |
|---|---|---|---|
| **G0** | Licence route chosen (commercial / LGPL / GPL) | Written decision; module list confirmed against licence table | Any public distribution |
| **G1** | Does Android stylus input reach the core with pressure, tilt, full sample rate, palm rejection? | Measurement harness on reference device + 2 other tablets | Drawing quality claims, brush engine freeze |
| **G2** | Does the tiled QRhi canvas hit the latency budget on the reference device? | Automated latency/hitch harness, 3 stroke profiles | Canvas renderer freeze, brush tip strategy |
| **G3** | Does Qt 6.12 Android packaging meet Play requirements (16 KB pages, target API, ABI, size)? | Signed AAB in internal testing track | Store submission |
| **G4** | Does save/recovery survive process death and power loss? | Fault-injection tests on device | Data-integrity claims |
| **G5** | Is the document format stable enough to freeze v1? | Round-trip + golden-file tests over 3 sample documents | Beta |

Each gate has an owner and a pass/fail rule; a gate failure produces a
written ADR amendment, never a quiet workaround.

## Reading order

New contributors: this file → `01` → `03` → `05` → the ADRs. Anyone touching
the canvas: `02` then `06`. Anyone packaging: `07` then `08`. Anyone planning
the desktop release: `10`.