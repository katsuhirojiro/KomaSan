# Signing the qualification APK

`android/qualification-signing.p12` is the key the CI pipeline signs the qualification
package with. It is committed on purpose and it is public.

## Why a committed key

Android only replaces an installed app with a build signed by the *same* certificate. A
keystore generated per CI run — which is what a Gradle debug build does on a fresh runner —
means every qualification build would need the previous one uninstalled first, and that is
exactly the kind of friction that turns a test pass into a device reset.

So the qualification build has one fixed identity:

| | |
| --- | --- |
| Keystore | `android/qualification-signing.p12` (PKCS#12) |
| Alias | `komasan` |
| Store password | `komasan-qualification` |
| Key password | `komasan-qualification` |
| Subject | `CN=Koma-San Qualification, O=Koma-San, C=AE` |
| Validity | 10 years from 2026-12 |
| Certificate SHA-256 | `C7:ED:D4:CE:48:7D:D6:60:C2:53:EF:13:8E:97:C5:D7:33:EB:5E:CA:11:74:23:73:28:8C:28:5E:14:5D:0F:D0` |

## What it is not

This key is not a distribution key. It is the equivalent of Android's own public debug
keystore: anyone can sign with it, so it proves *consistency between builds*, not authorship.
It must never sign a release published to a store, and it should be replaced — along with a
documented uninstall step — the day Koma-San ships anywhere that cares about provenance.

## What the pipeline does with it

1. Gradle builds the release variant: `.../outputs/apk/release/android-build-release-unsigned.apk`.
   Qt's `apk` target does not sign when no keystore is configured, and an unsigned package is
   what Android calls "Package invalid".
2. `zipalign -f -p 4` lays the archive out, which the v2+ signatures require.
3. `apksigner sign` writes v1, v2 and v3 signatures with the key above.
4. `apksigner verify --print-certs` reads them back, and `zipalign -c` re-checks the layout.
5. `tools/apk-audit.sh` runs the whole device-side acceptance checklist against the signed
   file, and the job fails if any of it fails.
