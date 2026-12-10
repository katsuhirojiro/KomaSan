# 24. Android: what is built, what it proves, and what it does not

Status: **build verified in CI**, device unqualified.

## 24.1 The shape of it

The application is one C++ program and one QML tree. There is no Kotlin, no second UI, no
parallel implementation: `src/ui` is compiled for Android by the same `CMakeLists.txt` that
compiles it for the desktop, and the only new files are a package skeleton:

| File | Why |
| --- | --- |
| `android/AndroidManifest.xml` | Qt for Android's package skeleton. Declares the Qt activity, a touch screen that does not require a stylus, min SDK 28, target SDK 34. |
| `android/res/values/strings.xml` | The application name. |
| `src/ui/CMakeLists.txt` | Under `if(ANDROID)`, points Qt at the skeleton and sets package name/SDK levels/ABI. Desktop is untouched. |
| `CMakeLists.txt` | Qt Quick and Qt Test are now found separately. Asking for both at once made `Qt6_FOUND` false on an Android installation (which ships no Qt Test) and silently skipped the application — the exact failure the job is meant to catch. `src/ui` is added whenever Qt Quick is present; the QML tests only when Qt Test is. |

## 24.2 The job

`.github/workflows/xsheet-ci.yml`, job `android-build`: temurin JDK 17, Android cmdline
tools + NDK 26.1.10909125, `aqt install-qt linux android <version> android_arm64_v8a`
plus the desktop Qt that supplies the host tools, configure with
`Qt6/qt.toolchain.cmake` and `QT_HOST_PATH`, then `cmake --build build-android --target apk`
— the real Gradle target, not a compile-only check.

The job then **proves the package exists** (a build and a package are different claims),
prints its size and native-library count as evidence, and deletes it. Nothing is uploaded,
no release is attached: **no APK is delivered.** An APK in a report is an invitation to
install something untested on a device, which is not what this stage claims.

## 24.3 Evidence (run 48611097129, `arena/ecc71acc-komasan`)

```
Qt 6.7.3 for Android at /home/runner/Qt/6.7.3/android_arm64_v8a (host 6.7.3 at .../gcc_64)
configure OK: 196 lines
Gradle build finished
Android package built: koma_xsheet.apk, 19768768 bytes, 66 native libraries
package deleted after verification; nothing to install was delivered
```

The same job's first run failed, and the failure is the useful part: it found two places
that only ever compiled on x86_64 GCC —

* `CanvasItem::mapCanvasToItem` narrowed `qreal` (double on Android) into an `int` member of
  a brace-initialised `Rect`. Hard error with clang, a warning on the desktop build.
* `canvas_input_area.cpp` switched on `QPointingDevice::PointerType::Palm`, which does not
  exist in this Qt's enumeration. A palm is now recognised as a touch-screen finger, which
  is what the stroke path's palm heuristics already consume.

## 24.4 What this does **not** claim

* **Not** device compatibility. Building an arm64 package proves the toolchain, the CMake
  wiring and the source compile for Android; it says nothing about whether the app runs,
  how it draws, or how it feels on a tablet.
* **Not** stylus performance. Pressure/tilt from a real S Pen or Apple Pencil-class device
  arrives through a different path than desktop tablet events, and has not been measured.
* **Not** frame timing on hardware. All performance numbers in this repository are host
  numbers unless a section says otherwise.

Qualifying on a device needs, at minimum: install on a physical Android tablet, draw with a
stylus in each of the three workspaces, measure input-to-pixel latency and frame time, and
confirm palm rejection and finger/stylus switching (D-1) with a real palm. That checklist is
in `docs/design/07-decision-register.md` (D-1) and remains open.
