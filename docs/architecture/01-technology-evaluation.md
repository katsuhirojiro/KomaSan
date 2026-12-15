# 01 — Technology Evaluation: is Qt 6 the right foundation?

**Question asked:** evaluate Qt 6 as the stack (C++20, Qt Quick/QML, CMake,
GPU 2D rendering, native document format, automated testing) **before**
implementation, and say plainly if it is unsuitable.

**Verdict:** suitable for Koma-San, with three named conditions (stylus input
fidelity, canvas renderer performance, licence route). It is not the only
technically defensible option, but it is the only one that satisfies the
hard constraint — *one core, one UI stack, Android now, Windows/macOS later,
no rewrite* — without inventing a rendering stack from scratch.

**Status of evidence:** version numbers, licence facts, platform requirements
and API behaviour below are taken from current Qt documentation (references
at the end). Performance statements are engineering judgement until gate G2
is measured.

---

## 1. Requirements the stack must satisfy

Derived from the Charter, not from framework marketing:

| # | Requirement | Source |
|---|---|---|
| R1 | Android tablet first (API 28+ devices, 6 GB RAM reference), stylus + finger | Charter D, G.4 |
| R2 | Windows/macOS later **without rewriting core or UI** | this brief §1, §10 |
| R3 | Native-quality input latency; 60 Hz sustained drawing | Charter B.2 |
| R4 | Own document format, local-first, crash recovery, no cloud | Charter B.4, E |
| R5 | Real exposure-sheet animation model, independent of UI | Charter D.3, G.2 |
| R6 | Automated unit/integration/render/device tests | Charter H.2 |
| R7 | Long-lived maintainable codebase, clear module boundaries | Charter H.1 |
| R8 | Permissive-enough licensing for a commercial desktop/tablet product | this brief §8 |
| R9 | No network, database server or plugin infrastructure | this brief §7 |

## 2. Why Qt 6 clears the bar

**R1/R3 — Android.** Qt for Android in 6.12 supports Android 9 (API 28) to
17 (API 37), arm64-v8a and x86_64, NDK r30 (Clang 21), JDK 21, Gradle 9.5.1 /
AGP 9.2.1, and produces multi-ABI APKs, AABs and AARs from CMake (`qt-cmake`,
`qt_add_executable`, targets `apk`/`aab`). Deployment is a first-class,
documented path — not a community port.

**R3 — rendering.** Qt Quick's scene graph is QRhi-based in Qt 6: no direct
OpenGL calls, shaders authored once and translated to GLSL/Vulkan/Metal/D3D.
Two documented ways to inject our own rendering exist: a texture-backed item
(`QQuickRhiItem`) and inline recording (`QSGRenderNode`, which needs
`Qt::GuiPrivate`). This gives us a real GPU path on Adreno/Mali now and
D3D11/Metal later, with one implementation. See [`02-rendering.md`](./02-rendering.md).

**R2 — desktop later.** Qt 6.12 supports Windows 10/11, Windows on ARM (MSVC
2022/2026) and macOS. The same QML, the same renderer, the same core compile
on those platforms. Desktop is a platform-layer swap plus layout work, not a
port ([`10-desktop-path.md`](./10-desktop-path.md)).

**R4 — local-first.** Qt Core `QSaveFile`-style atomic writes, `QFile`,
`QStandardPaths`, thread pool, and `QZipReader/Writer`-equivalent work in the
platform layer without any network stack. Nothing in the design requires
Qt Network, Qt SQL, Qt WebEngine or an account.

**R6 — testing.** Qt Test is LGPLv3 essential, integrates with CTest, and can
drive QML. Because the core has **no Qt dependency**, core logic is tested
with a plain C++ framework and runs in seconds on a laptop and in CI without
a display.

**R7 — maintainability.** Qt 6 guarantees source compatibility across the
major version; the module split (Core/Gui/Qml/Quick/QuickControls2/Test) maps
cleanly onto the layering the brief requires.

## 3. Where Qt is weak for *this* product

| Weakness | Consequence | Response |
|---|---|---|
| **Stylus handling on Android is the platform plugin's job, and it has a history of loss.** Qt generates touch/stylus events from Android `MotionEvent`, but pressure/tilt delivery and historical-sample handling have required patches historically (Krita carried Qt patches for Android tablet events; QTBUG-38379 concerns batched historical coordinates). | A pure-Qt input path might silently drop samples or tilt on some devices — fatal for a drawing app. | Input acquisition behind `IInputSource`; Qt implementation first; native `MotionEvent` collector as fallback/upgrade. Gate **G1**. |
| **QML invites logic leakage.** | Creative rules drifting into JavaScript, duplicating core logic. | Hard rule: QML describes layout and interaction only; all state changes go through C++ models; QML gets no document API beyond view-models. |
| **Private-ish rendering APIs.** `QSGRenderNode` requires `Qt::GuiPrivate`; `QQuickRhiItem` is public but exposes QRhi types with *limited* compatibility guarantees. | Renderer code may need adjustment on Qt minor upgrades. | Renderer isolated behind `ICanvasRenderer`; pin Qt minor per release; upgrade as a scheduled, tested task, not incidental. |
| **App size / startup** (Qt on Android ships ~20–40 MB of libraries depending on modules). | Slower first-run, larger download. | `qt_import_plugins` to trim, LTO, release-only ABI splits, single arm64-v8a for store builds, lazy QML loading. |
| **Android 15+ 16 KB page-size requirement** for apps targeting new API levels. | Rejected uploads if libraries are not 16 KB aligned. | Verify Qt 6.12 arm64 libs and our NDK flags at gate **G3** before store submission. |
| **Qt 6.12 LTS maintenance is commercial.** Open-source users get 6.12 patches only until ~2027-04, then must move to 6.13/6.14. | A closed-source product on LGPL either upgrades every ~6 months or buys commercial LTS. | Decided together with G0; cadence planned in [`07-build-and-deploy.md`](./07-build-and-deploy.md). |
| **Canvas Painter is GPL-only.** The nicest 2D GPU API in 6.12 (NanoVG-based, QRhi, `QCanvasPainterItem`) is `GPL-3.0-only` for open source. | Cannot use it in a closed-source build unless commercially licensed. | Excluded from the LGPL route; recorded in [`08-dependencies-licensing.md`](./08-dependencies-licensing.md). |

## 4. Alternatives, and why they lose

| Option | Strengths | Why not for Koma-San |
|---|---|---|
| **Kotlin + Android Views/Compose** (native) | Best possible Android input latency; full `MotionEvent` access; no licence friction | Violates the explicit instruction; Android-only by construction; the desktop version would be a second product. Still the fallback if G1 fails catastrophically — hence the Qt-free core. |
| **C++ + SDL3/skia + custom UI** | Total control of input and raster; proven in painting apps (Krita is Qt+own canvas) | We would rebuild text input, accessibility, IME, file dialogs, packaging, store integration and a UI toolkit for three platforms. Months of work with no creative value. |
| **Flutter** | Good UI velocity, decent raster | Creative engine would live behind Dart FFI or be rewritten; Impeller's custom-painting story is less direct than QRhi; platform file/lifecycle integration still needs native code. |
| **Compose Multiplatform** | Kotlin first-party | Same Kotlin problem; desktop is JVM-packaged, tablet performance on modest hardware unproven; long-term licence/ecosystem control unclear. |
| **Electron / Tauri + web canvas** | Fastest first prototype | Cannot honestly promise 60 Hz stylus drawing with pressure on a 6 GB Android tablet; defeats R3. Explicitly rejected earlier (`docs/adr/0001` superseded). |
| **JUCE / Dear ImGui** | Fine for tools | Immediate-mode/audio-oriented; not a document-creation UI toolkit. |

Also rejected: **building our own renderer *and* toolkit**, **using Qt Widgets
as the primary UI** (poor touch/gesture story, dated styling), and **QML-only
prototypes as the production base**.

## 5. Version and language pinning

- **Qt 6.12.1 LTS** (released 2026-11-23; 6.12.0 on 2026-09-30). Rationale:
  current LTS, five-year commercial support to 2031, CRA-aligned, and it is
  the version whose Android toolchain (NDK r30, Gradle 9.5.1, AGP 9.2.1, JDK
  21) matches today's Play requirements. Qt 6.8 LTS is older but its
  open-source patching ended 2025-04 and its Android toolchain is behind; 6.11
  is a short-lived minor already past open-source support.
- **Minimum CMake 3.25** (Qt 6.12 requirement), **Ninja**, **JDK 21**,
  **NDK r30 (30.0.16248370)**, **minSdk 28**, **targetSdk 36** (verify Play's
  current minimum at submission), **compileSdk 36**.
- **C++20** (`/std:c++20`, `-std=c++20`), no compiler extensions, warnings as
  errors in our own targets only (never in Qt headers), `-fno-exceptions`
  considered *not* adopted: Qt and NDK expect exceptions; instead we forbid
  exceptions escaping module boundaries and ban them in hot paths by review
  and benchmark harness.
- Toolchain updates are deliberate events with a full test run, not
  `brew upgrade` side effects.

## 6. Conditions of acceptance (what would make us walk away)

We re-open this decision, without sentiment, if any of these is true after
the gates:

1. **G1** shows Qt cannot deliver stylus pressure + full sample rate on ≥2 of
   3 test devices, *and* the native collector cannot be wired into Qt's
   Android integration without forking Qt. → Then: native Android shell for
   v1 with the same Qt-free core, desktop still Qt later. This is why
   `koma-core` has no Qt dependency at all.
2. **G2** shows the tiled QRhi compositor cannot reach median ≤45 ms
   stroke-to-photon at 60 Hz, *and* the CPU raster fallback path is also too
   slow on the reference device. → Then: evaluate Skia-backed canvas inside a
   `QSGRenderNode`, or a native shell; keep core and format.
3. **G0** cannot be resolved (no commercial licence budget *and* LGPL
   compliance judged unworkable *and* GPL release unacceptable). → Then the
   product's legal shape changes before code volume exists, which is exactly
   the right time to discover it.

## 7. What this evaluation deliberately does not do

- It does not claim Qt makes drawing fast. Qt gives us a competent scene
  graph; **our** canvas renderer and input path decide latency.
- It does not adopt every Qt module. GPL-only modules are excluded, and
  Modules we do not need (WebEngine, Network, SQL, 3D, Multimedia,
  VirtualKeyboard, Charts) are not linked.
- It does not treat "Qt is familiar" as an argument. The argument is R1–R9,
  and the risks above are the price.

## References

- Qt for Android supported configurations — <https://doc.qt.io/qt-6/android.html>
- Building Qt for Android from the command line (CMake, APK/AAB/AAR) —
  <https://doc.qt.io/qt-6/android-building-projects-from-commandline.html>
- Publishing to Google Play (signing, ABIs, target SDK) —
  <https://doc.qt.io/qt-6/android-publishing-to-googleplay.html>
- Qt Quick scene graph, QRhi, custom rendering options —
  <https://doc.qt.io/qt-6/qtquick-visualcanvas-scenegraph.html>
- `QQuickRhiItem` — <https://doc.qt.io/qt-6/qquickrhiitem.html>
- `QSGRenderNode` (inline rendering, private API note) —
  <https://doc.qt.io/qt-6/qsgrendernode.html>
- `QQuickPaintedItem` (two-step rendering warning, QImage target) —
  <https://doc.qt.io/qt-6/qquickpainteditem.html>
- Qt Canvas Painter (GPL-3.0-only for open source, NanoVG) —
  <https://doc.qt.io/qt-6/qtcanvaspainter-index.html>
- Qt licensing overview, GPL-only module list —
  <https://doc.qt.io/qt-6/licensing.html>
- Qt releases and support windows — <https://doc.qt.io/qt-6/qt-releases.html>
- Qt 6 build system requirements (CMake 3.25 for 6.12) —
  <https://doc.qt.io/qt-6/qt6-buildsystem.html>
- Input events in Qt 6 (pointer events, `QInputDevice`, pressure/tilt
  capabilities) — <https://www.qt.io/blog/input-events-in-qt-6>
- Android stylus guidance (historical samples, palm rejection, prediction) —
  <https://developer.android.com/develop/ui/views/touch-and-input/stylus-input/advanced-stylus-features>
- Krita Android tablet-event patch (evidence of Qt Android stylus limits) —
  <https://bugs.kde.org/show_bug.cgi?id=429940>
