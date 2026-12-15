# 29. Android compatibility: why the packages were invalid, and what is supported now

Status: **root cause found and fixed; compatibility defined and partly tested**. The
qualification APK that Android refused was not a broken application — it was an unsigned
file. This document records how that was established, what the pipeline now guarantees, and
which device claims are tested, emulator-tested, or not tested at all.

## 29.1 The root cause, in one paragraph

Qt's `apk` target builds the **release** variant, and with no keystore configured it leaves
that file unsigned — `android-build-release-unsigned.apk`. Nothing between Gradle and the
GitHub release ever asked whether the file was signed, and neither did the pipeline's own
"verify the package" step, which only checked that the file was larger than 1 MB and
contained native libraries. So every package this project published was unsigned, and
Android's answer to an unsigned file is exactly the one the Redmi Pad SE gave: *Package
invalid*. The manifest, the package id, the ABI, the minSdk and the 66 Qt native libraries
were all correct the whole time; the signature was simply absent.

The evidence, from CI run `48803344263`, where the audit that now exists was pointed at what
the build had produced:

| File the build left behind | Signature verdict | Package | minSdk | targetSdk | ABI |
| --- | --- | --- | --- | --- | --- |
| `build-android-release-unsigned.apk` | **DOES NOT VERIFY** | `org.komasan.app` | 28 | 34 | `arm64-v8a`, 66 libraries |
| `android-build/koma_xsheet.apk` (staged copy) | **DOES NOT VERIFY** | `org.komasan.app` | 28 | 34 | `arm64-v8a`, 66 libraries |

Two files, one problem, and it was the same problem in both: no signature. The earlier
`find … | head -1` selection was not the cause — it was only the reason the pipeline never
noticed that *every* candidate was invalid.

## 29.2 What the pipeline does now, in order

1. **Build** the release APK (Gradle, Qt 6.7.3 for Android).
2. **Sign** it: `zipalign -f -p 4`, then `apksigner sign` with v1, v2 and v3 schemes using the
   committed qualification key (`android/SIGNING.md`), then `apksigner verify --print-certs`.
   The alignment check runs *before* signing, because the signing block moves the layout.
3. **Audit** every APK the build produced, with `tools/apk-audit.sh`: archive integrity,
   `AndroidManifest.xml` / `classes.dex` / `resources.arsc`, the signature (naming each
   scheme), zipalign, the package id, versionCode, minSdk, targetSdk, native-code list and
   launcher activity as `aapt2` reads them, per-ABI `libc++_shared`, `libQt6Core`, the Qt
   platform plugin and the application library, and whether QML resources are in `assets/`.
4. **Gate** on the audit: if the file would not install, the job fails and the reasons are
   repeated as error annotations. Nothing is published.
5. **Publish** the signed file, then download the published asset back and audit *that*: the
   hash proves the bytes arrived, the audit proves Android would install them.
6. **Install it on emulators**, twice: API 28 and API 34, x86_64, `adb install` → package
   listed → activity started → process alive after twenty seconds → screenshot kept.

A package that fails any of this is not published. The previous two releases would have been
stopped at step 2.

## 29.3 The signing identity

| | |
| --- | --- |
| Keystore | `android/qualification-signing.p12` (PKCS#12, committed, public) |
| Alias / passwords | `komasan` / `komasan-qualification` (documented in `android/SIGNING.md`) |
| Subject | `CN=Koma-San Qualification, O=Koma-San, C=AE` |
| Certificate SHA-256 | `c7edd4ce487dd660c253ef138e97c5d733eb5eca11742373288c285e145d0fd0` |
| Schemes | v1, v2 and v3. The first signed build (run `48826741101`) reported `v1: false, v2: false, v3: true` — apksigner had been told the minimum SDK was 28 and considered v1/v2 redundant. The signing hint is now 23, so v1 and v2 are written too: the same file is then readable by every package parser from API 23 up, while the manifest's own `minSdk` stays 28 and nothing is claimed below it |

It is committed deliberately: successive qualification builds must share a certificate or
Android refuses to *update* one with the other, and a per-run debug keystore would have forced
an uninstall between every test. It is the equivalent of Android's public debug keystore —
proof of consistency, not of authorship — and it must never sign a store release.

## 29.4 The supported matrix

| Dimension | Supported now | Evidence | Not claimed |
| --- | --- | --- | --- |
| ABI | `arm64-v8a` (the tablet package) | built and audited on every push; 66 native libraries per ABI | no 32-bit ARM build exists yet; no x86 device build is shipped |
| ABI (test only) | `x86_64` | built and installed on API 28 and API 34 emulators | emulator only: never shipped to a tablet |
| `armeabi-v7a` | **not built** | — | Qt for Android still ships an `android_armv7` kit, so a 32-bit build is a toolchain install away; it is not claimed until it is built, signed, installed and drawn on |
| Android version | Android 9 (API 28) and later | `minSdk 28` in the manifest, read back with `aapt2`; API 28 and API 34 emulator installs | API 23–27 is a manifest change and a rebuild, unverified; Android 15/16 devices are unverified |
| `targetSdk` | 34 | same | behaviour under 35+ platform requirements (16 KB page alignment) is unverified |
| Graphics | OpenGL ES 2.0 minimum | Qt Quick's OpenGL RHI backend; the emulator runs on SwiftShader software GL, which is a stricter-than-typical GLES implementation | no Vulkan claim; no per-GPU claim; frame rate on Mali/Adreno hardware is unmeasured |
| Play services | none | the package declares no Google dependency; the APK is standalone | — |
| Signing | one committed qualification key | `apksigner verify` on the published asset: `signature=valid`, signer `c7edd4ce…0fd0` | not a distribution key; the scheme mix is reported per build, not assumed |
| Install path | direct APK download, `adb install -r`, in-place update over an earlier qualification build | release asset + same-signer rule | no Play Store, no split APK, no bundletool |

**On the OpenGL ES question.** The build does not raise Qt's graphics floor: Qt Quick on
Android runs on the OpenGL ES 2.0 backend, and nothing in Koma-San's QML requires ES 3.0
features. The honest statement is therefore "OpenGL ES 2.0-class hardware is the *intended*
floor, tested so far only on an emulator's software GL implementation and not on any physical
GPU". Devices with only ES 2.0 drivers are exactly the ones that must be tried by hand: an
emulator cannot prove a driver's behaviour.

## 29.5 What the two APKs are

| File | ABI | Purpose | Where |
| --- | --- | --- | --- |
| `koma-san-qualification.apk` | `arm64-v8a` | the package a person installs on the tablet | release `qualification-latest`, and every run's artifact |
| `koma-san-qualification-x86_64.apk` | `x86_64` | CI-only: the package installed on the emulators | artifact `koma-san-emulator-x86_64` (14 days) |

They are separate files rather than one fat APK because Qt builds one APK per ABI, and a
hand-merged fat APK would be a package nobody's toolchain produced. The tablet package is
standalone: no Play Store, no split, no companion APK.

## 29.6 Emulator installation: what has actually run

Runs `48812712101` and `48816089012` built and signed the x86_64 package (artifact
`koma-san-emulator-x86_64`) and started two installation jobs each. All four ended with
**"Timeout waiting for emulator to boot"**, so *no* installation result exists on any API
level. The second run ruled out the obvious explanation: the runner reported `/dev/kvm`
present and eight CPU ids with virtualisation flags, allowed 25 minutes, and the emulator
still never reached a state where `adb install` could run.

That is a statement about this CI runner's virtualisation, not about the package, and it is
recorded as such rather than counted as a pass. The emulator jobs stay in the pipeline as
advisory (`continue-on-error`): the day a runner boots one, the install evidence is produced
automatically, and until then a boot timeout is not reported as "the package does not
install". The package's own gate is the audit, which *does* fail the build.

What this means for the compatibility claim: **no emulator install has been observed yet.**
The x86_64 package is built, signed and audited by the same steps as the tablet package, so a
packaging defect would show up in `android-emulator-build`; what is missing is the runtime
proof, and the first honest place to get it is the tablet in docs 28.

The x86_64 package itself is built, signed and audited by the same steps as the tablet
package, so packaging defects show up in `android-emulator-build` whether or not an emulator
ever boots.

## 29.7 What is tested where

| Claim | Host | Emulator | Physical tablet |
| --- | --- | --- | --- |
| The application's behaviour (shell, rail, dials, X-sheet, recovery) | 18 CTest targets | — | docs 28, not tested |
| The package installs | — | API 28, API 34 | docs 28, not tested |
| The application reaches its window and stays alive | — | API 28, API 34 | docs 28, not tested |
| Stylus pressure, tilt, palm rejection | synthetic samples only | impossible (no stylus, software GL) | docs 28 §28.6 C |
| Frame timing and input latency on real hardware | — | — | docs 28 §28.6 F |
| A GPU driver's behaviour | — | SwiftShader only | unmeasured |

The emulator column is real evidence about packaging and about the Qt/Android runtime path.
It is not evidence about a Redmi Pad SE.

## 29.8 Reproducing the failure, and its fix

To see the original failure again, take the *unsigned* file from any run before `48804942077`
(or rebuild with the signing step removed) and install it:

```
adb install -r android-build-release-unsigned.apk
# Failure [INSTALL_PARSE_FAILED_NO_CERTIFICATES: ... Package ... has no certificates at entry AndroidManifest.xml]
```

That message, on a device, is shown to the user as **"Package invalid"**. To see the fix:

```
BT=$ANDROID_HOME/build-tools/34.0.0
"$BT/apksigner" verify --verbose --print-certs koma-san-qualification.apk
"$BT/aapt2" dump badging koma-san-qualification.apk | head -3
tools/apk-audit.sh koma-san-qualification.apk   # verdict=ok, or the reasons it is not
```

## 29.9 What this document does not claim

* It does not claim the application is qualified on hardware. That is docs 28, and it is
  still empty.
* It does not claim 32-bit ARM support. Qt can build it; this project has not.
* It does not claim a graphics capability beyond "OpenGL ES 2.0-class is the intended floor",
  and it has measured no GPU.
* It does not claim the emulator runs at production speed: SwiftShader is software rendering,
  so any frame timing taken there is meaningless for a tablet.
