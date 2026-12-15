# 07 — Build, Test and Deployment Strategy

**Build system:** CMake ≥ 3.25 (Qt 6.12 requirement) + Ninja, driven by
`CMakePresets.json`. Android packaging through Qt's CMake API
(`qt_add_executable`, `QT_ANDROID_*` target properties), which invokes
Gradle/AGP internally. No hand-maintained Gradle project unless Qt's template
must be overridden.

---

## 1. Toolchain pinning

| Tool | Version | Why pinned |
|---|---|---|
| Qt | 6.12.1 (LTS) | Matches current Android toolchain and Play requirements; LTS |
| CMake | 3.25+ | Qt 6.12 minimum |
| Ninja | current | Recommended by Qt; faster than Make on all targets |
| JDK | 21 | Qt 6.12 Android requirement |
| NDK | r30 (30.0.16248370) | Must match the NDK used for the official Qt Android libs (documented to avoid missing symbols) |
| Gradle / AGP | 9.5.1 / 9.2.1 | Qt 6.12 supported combination |
| minSdk / targetSdk | 28 / 36 | Qt supports API 28–37; Play's current minimum must be re-checked at every submission |
| Compiler | Clang 21 (NDK), MSVC 2022 (Windows), AppleClang (macOS) | Qt 6.12 supported compilers |
| C++ standard | C++20 | Ours; Qt itself needs C++17 |

A toolchain update is a **tested event**: update presets, run the full suite
plus the golden-image suite, record the result in the release notes. Nothing
drifts silently.

## 2. Presets (shape, not yet created)

```
default                      Debug, host (Linux/macOS dev), unit tests
dev-asan                     host + ASan/UBSan, unit + render tests
release                      host Release with LTO
android-arm64-debug          single ABI arm64-v8a, debuggable, for device work
android-arm64-release        arm64-v8a, AAB, signed (keystore from env)
android-universal-test       arm64-v8a + x86_64 (emulator + device QA)
windows-release / macos-release   added when desktop work begins
```

Each preset sets `CMAKE_BUILD_TYPE`, `QT_ANDROID_ABIS` (or
`QT_ANDROID_BUILD_ALL_ABIS` for the universal test preset),
`QT_ANDROID_MIN_SDK_VERSION`, `QT_ANDROID_TARGET_SDK_VERSION`,
`QT_ANDROID_PACKAGE_NAME`, `QT_ANDROID_VERSION_NAME/CODE`, and points
`CMAKE_PREFIX_PATH` at the matching Qt installation.

## 3. Everyday build commands (documented, not yet executable here)

```bash
# host unit tests, seconds
cmake --preset default && cmake --build --preset default && ctest --preset default

# Android device build
~/Qt/6.12.1/android_arm64_v8a/bin/qt-cmake --preset android-arm64-debug \
  -DANDROID_SDK_ROOT="$ANDROID_SDK" -DANDROID_NDK_ROOT="$ANDROID_NDK"
cmake --build --preset android-arm64-debug --target apk

# store bundle
cmake --build --preset android-arm64-release --target aab
```

Qt's `qt-cmake` wrapper sets the Android toolchain file, so we do not hand-roll
one.

## 4. Tests: layers, tools, and what each catches

| Layer | Framework | Runs on | Catches | Speed target |
|---|---|---|---|---|
| Core unit | Catch2 (BSL-1.0) — no Qt linked | host | model invariants, stroke maths, exposure semantics, format round-trip, migration | < 5 s |
| Render golden-image | our harness + Qt Gui offscreen (QRhi, software/GL) | host CI | brush regressions, tile/dirty-rect errors, onion-skin colour, determinism | < 60 s |
| Integration | Qt Test (QML harness) | host headless | save→reopen→recover, page manager ops, X-sheet edits, playback evaluation through the controller | < 120 s |
| Performance harness | `tools/bench` | device (and host as a sanity run) | G2 budgets, upload volume, eviction behaviour | manual/CI-device |
| Device qualification | scripted adb runs | real tablets | G1 input fidelity, G3 packaging, G4 recovery | per release |
| Fault injection | harness + adb | device | kill process mid-save, pull power, corrupt an entry, fill storage | per release |

Rules carried from Charter H.2/H.3:

- Tests assert concrete values; a test that cannot fail is deleted.
- **Unexecuted tests are never reported as passing.** Device rows in
  `TESTING.md` stay "not run" until a device run produces evidence.
- Golden images are approved artefacts with review; a re-approval requires an
  explanation in the PR ("brush edge got smoother because …").

## 5. CI (proposed, GitHub Actions or equivalent)

Pipeline per PR:

1. **Lint** — clang-format check, clang-tidy (host), include-boundary lint
   (`koma_lint_boundaries`), licence/allow-list check of linked Qt modules
   (fails if a GPL-only module sneaks in).
2. **Host build + unit + render + integration** (Debug, and a Release run with
   `-Werror` on our targets only).
3. **Sanitizers** — ASan/UBSan on the host suite (catches lifetime bugs in
   history/serialisation before they reach a tablet).
4. **Android build** — `android-arm64-debug`, `--target apk`; artifact kept for
   manual install. Cache the Qt install and Gradle caches, or the job will be
   unusable.
5. **Size/auth checks** — APK size budget reported per PR (regression > 2 MB
   requires justification); `aapt dump badging` sanity (min/target SDK, ABIs).
6. Nightly: universal-ABI build, golden-image suite on the release compiler,
   dependency-licence re-scan, format round-trip over all fixture documents.

Release pipeline: signed AAB (keystore via CI secret, never in the repo),
version stamping, SBOM generation (Qt provides SPDX SBOMs from 6.8; we add our
own), release notes with gate status (G1–G5), internal testing track first.

## 6. Android packaging specifics

- **ABIs:** arm64-v8a for store; x86_64 only for emulator/QA builds. 32-bit
  armeabi-v7a is out of scope for v1 (Qt supports it; our reference and target
  devices are 64-bit).
- **Plugin trimming:** `qt_import_plugins` to drop unused image formats,
  platform styles and QML plugins — this is the difference between a 25 MB and
  a 45 MB download.
- **16 KB page size:** Android 15+ requires 16 KB-aligned native libraries for
  apps targeting the newest API levels. Verify the shipped arm64 libs at gate
  **G3**; if Qt 6.12's libraries are not compliant, pin a compliant Qt patch
  release or raise it with Qt before submission.
- **Signing:** upload key in CI secrets; Play App Signing enabled. Debug and
  release use different package suffixes (`io.komasan.app` vs
  `io.komasan.app.debug`) so both can be installed side by side on a test
  tablet.
- **Storage:** app-private working directory for autosave/journal; user-chosen
  `.koma` files via Storage Access Framework, copied into the app's working
  area while open and synced back atomically on save (avoids SAF partial-write
  hazards and keeps recovery local).
- **Lifecycle:** treat `onPause`/`onStop` as "could be killed at any moment";
  flush autosave there, with the same atomic-write path used everywhere else.
- **Permissions:** none beyond per-file SAF grants. No storage-wide
  permissions, no network permission at all (Charter B.4 — and it can be
  verified by inspecting the manifest).

## 7. Desktop builds (when the time comes)

Same CMake targets, different presets: MSVC 2022 on Windows 10/11 (incl. ARM64
later), AppleClang on macOS. QRhi picks D3D11 on Windows and Metal on macOS.
Only `koma-platform-win`/`-mac` and the desktop QML shell are new; see
[`10-desktop-path.md`](./10-desktop-path.md).

## 8. Release gates (do not ship past a red gate)

| Gate | Owner | Evidence |
|---|---|---|
| G0 licence route | product + legal | written decision; module list in `08` confirmed |
| G1 stylus fidelity | input owner | probe logs + device matrix in `TESTING.md` |
| G2 rendering budgets | rendering owner | bench report with medians/p95 |
| G3 packaging/Play | build owner | internal-track upload + 16 KB check |
| G4 recovery | storage owner | fault-injection report, zero data loss |
| G5 format freeze | format owner | round-trip over fixtures, migration tests |

## 9. What we are not building

No Dockerised build farm, no Bazel, no custom package manager, no CMake
superbuild of Qt, no CI matrix explosion across five Qt versions. One Qt
version, three OS families, one job per purpose.
