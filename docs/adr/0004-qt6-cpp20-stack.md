# ADR-0004: Qt 6.12 LTS + C++20 + CMake as the application stack

**Status:** Accepted
**Date:** 2026-12-08
**Supersedes:** ADR-0001 (web prototype strategy)
**Owner:** Architecture (Charter G.5, J.3)

## Context

The previous foundation commit proposed a web-technologies prototype and a
later native Kotlin port. The product direction has been fixed: **Android
first, Windows/macOS later, one codebase, no rewrite**, with C++ as the
application language and Qt 6 / Qt Quick as the framework. The charter
requires the stack to be justified by evaluation, not familiarity.

The evaluation is in [`../architecture/01-technology-evaluation.md`](../architecture/01-technology-evaluation.md).
It also records the three conditions under which this decision would be
revisited.

## Decision

1. **Language:** C++20 for all application and engine code. No Kotlin
   application logic; Qt's Android integration may use platform Java/Kotlin
   *internally* as Qt ships it.
2. **Framework:** Qt **6.12.1 LTS**, essential (LGPLv3) modules only:
   Core, Gui, Qml, Quick, QuickControls2, layouts/dialogs, ImageFormats, Test
   (tests only).
3. **UI:** Qt Quick + QML, describing interface and interaction only; no
   creative logic in QML.
4. **Build:** CMake ≥ 3.25, Ninja, `CMakePresets.json`, Qt's Android CMake API
   for APK/AAB.
5. **Excluded modules:** every GPL-only Qt module, notably Canvas Painter,
   Quick 3D, Virtual Keyboard, Qml Compiler, Graphs, GRPC, MQTT, HTTP Server,
   Lottie, Quick Timeline (see ADR-0008 register and
   [`../architecture/08`](../architecture/08-dependencies-licensing.md)).
6. **No Qt in the core:** see ADR-0006.

## Consequences

- Android deployment follows Qt's documented toolchain (NDK r30, JDK 21,
  Gradle 9.5.1/AGP 9.2.1, minSdk 28) — a supported path, not a port.
- Windows/macOS later are the same core, renderer and QML components with new
  platform adapters and shells (`../architecture/10`).
- Qt's LTS tail is commercial; a closed-source product must decide between a
  commercial licence, an LGPL compliance programme, or a GPL release
  (gate G0).
- Renderer code is pinned to a Qt minor and upgraded on a schedule, with
  golden-image tests as the safety net.
- The earlier web prototype direction is withdrawn; no web code is kept.
