# 04 — Proposed Repository and Source Structure

**Status:** proposal. No CMake files are created yet — the brief explicitly
asks for architecture before implementation, and placeholder modules would be
noise that later has to be deleted.

---

## 1. Repository layout

```
KomaSan/
├── README.md
├── LICENSE                     (licence route: see 08, gate G0)
├── LICENSES/                   Qt third-party notices, our notices
├── CMakeLists.txt              top level: project(), options, subdirectories
├── CMakePresets.json           android-{debug,release}, linux, windows, macos
├── cmake/
│   ├── KomaModule.cmake        helper: standard module, warnings, sanitizers
│   ├── KomaQt.cmake            Qt version pin, module allow/deny list
│   └── toolchains/             documented NDK/SDK expectations
├── docs/
│   ├── CHARTER.md  RESEARCH.md  TESTING.md  ROADMAP.md
│   ├── ARCHITECTURE.md         (pointer to architecture/)
│   ├── architecture/           this document set
│   └── adr/                    decision records
├── src/
│   ├── core/                   A. Qt-free creative engine
│   │   ├── geometry/
│   │   ├── doc/
│   │   ├── paint/
│   │   ├── raster/
│   │   ├── animation/
│   │   ├── history/
│   │   ├── io/
│   │   └── jobs/
│   ├── render/                 B. rendering engine
│   │   ├── api/
│   │   ├── rhi/
│   │   └── debug/
│   ├── quick/                  C. QML-facing C++ types and models
│   ├── ui/                     C. QML
│   │   ├── tablet/             tablet shells (Android first)
│   │   ├── desktop/            desktop shells (later)
│   │   └── components/         shared workspace components
│   ├── platform/               D. platform integration
│   │   ├── api/
│   │   ├── qt/
│   │   ├── android/
│   │   └── (win, mac later)
│   └── app/                    composition root, main.cpp, wiring
├── resources/                  icons, shaders (.vert/.frag -> .qsb), strings
├── tests/
│   ├── unit/                   core: model, paint, animation, io, history
│   ├── render/                 golden images, determinism, eviction
│   ├── integration/            save/reopen/recovery, page+scene workflows
│   ├── device/                 scripts, harnesses, recorded stroke profiles
│   └── data/                   sample documents, golden PNGs, stroke fixtures
├── tools/
│   ├── koma-fmt-lint/          validates a .koma container
│   ├── koma-thumbs/            batch thumbnailer (debug aid)
│   └── bench/                  stroke replay + latency harness (G2)
└── android/                    manifest template, Gradle overrides, icons
```

Together with the CMake target graph below, this satisfies "build Android
independently, test the core without a UI, test rendering separately, add
Windows/macOS targets later".

## 2. CMake target graph

```
koma_geometry ─┐
koma_doc ──────┤
koma_paint ────┼─► koma_core (INTERFACE/aggregate, static lib per module)
koma_raster ───┤
koma_animation ┤
koma_history ──┤
koma_io ───────┘
      │
      ├─────────────► koma_render_api ─► koma_render_rhi (Qt6::Gui) ─┐
      │                                                              │
      ├─────────────► koma_quick (Qt6::Quick, Qt6::Qml) ◄────────────┘
      │                     │
      │                     └─► koma_ui (QML module, qt_add_qml_module)
      │
      ├─────────────► koma_platform_api ─┬─► koma_platform_qt
      │                                  └─► koma_platform_android (ANDROID only)
      │
      └─────────────► koma_app (EXECUTABLE, qt_add_executable) ─► APK/AAB

tests: koma_tests_unit (no Qt), koma_tests_render (Qt6::Gui offscreen),
       koma_tests_integration (Qt6::Quick headless), all registered with CTest.
```

Notes:

- Every module is its own CMake target with `target_include_directories`
  PUBLIC/PRIVATE split, so include-linting is mechanical.
- `koma_app` is the only `qt_add_executable` target; on Android it gets
  `QT_ANDROID_PACKAGE_SOURCE_DIR`, `QT_ANDROID_PACKAGE_NAME`,
  `QT_ANDROID_MIN_SDK_VERSION 28`, `QT_ANDROID_TARGET_SDK_VERSION 36`,
  ABI list and version code properties.
- Unit tests link **only** `koma_*` core targets — that is how "test the core
  without launching the interface" is guaranteed rather than promised.
- A `koma_lint_boundaries` custom target greps for forbidden includes
  (`#include <Qt`, `<android`, `<windows.h`) under `src/core/` and fails CI.

## 3. Naming and style conventions

- Namespaces: `koma::geom`, `koma::doc`, `koma::paint`, `koma::raster`,
  `koma::anim`, `koma::io`, `koma::hist`, `koma::render`, `koma::quick`.
- Files: `snake_case.h/.cpp`; types `PascalCase`; functions `camelCase`;
  members `m_`; no Hungarian notation.
- Public headers: `src/<module>/include/koma/<module>/<name>.h`. Everything
  else is private and may change freely.
- One class per file, roughly; a class that needs the word "Manager" is
  usually two classes.
- `clang-format` (Google-ish, 4-space, 90 cols) and `clang-tidy` profiles
  committed; formatting is checked, not debated.
- Comments explain *why* and cite the Charter section or ADR when a decision
  looks odd. "What" is the code's job.

## 4. Versioning and release identity

- App version `MAJOR.MINOR.PATCH` in one place (`cmake/KomaVersion.cmake`),
  injected into QML and the document manifest.
- Android `versionCode` = `MAJOR*1000000 + MINOR*1000 + PATCH`, monotonic.
- Document `formatVersion` is **independent** of app version (see 05 §6).
- Tags: `v0.x` alpha, `v1.0` first public release, `v1.x` format-compatible.

## 5. Branch and quality conventions

- `main` always builds and passes tests for Linux desktop; Android target is
  built in CI on every PR.
- Feature branches are short-lived; no long-running "v2" branch (the format
  version handles evolution instead).
- Every PR states: reason, owning module, behavioural effect, tests added,
  gate impact. This mirrors Charter H.4 and is enforced in the PR template.
- No generated code or binaries in git; no vendored Qt.

## 6. Deliberate omissions

- No monorepo submodules for third-party code beyond what CMake FetchContent
  pins by hash (and only for test frameworks, never for Qt).
- No `src/misc/`, `src/utils/` or `src/common/` — these become dumping grounds
  and hide dependencies.
- No per-platform `#ifdef` in shared code; platform differences live in
  `src/platform/*`.
