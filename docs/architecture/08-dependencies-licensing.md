# 08 — Dependency and Licence Assessment

**Purpose:** audit every dependency before adoption, and record the licence
consequences of the stack. Not legal advice — it is the engineering input a
legal decision needs, and it is written down so the decision is not
rediscovered later.

---

## 1. Qt modules: what we use and under which licence

Qt's open-source offering is **LGPLv3** for the essential modules, with a set
of modules available **only under GPLv3** (or a commercial licence). That list
grows: Qt Canvas Painter, Qt Quick 3D, Qt Quick Timeline, Qt Virtual Keyboard,
Qt Graphs, Qt GRPC, Qt MQTT, Qt HTTP Server, Qt Lottie, Qt CoAP, Qt Network
Authorization, Qt Qml Compiler, Qt Wayland Compositor.

| Qt module | Licence (open source) | Use in Koma-San | Decision |
|---|---|---|---|
| Core | LGPLv3 | base | **Use** |
| Gui | LGPLv3 | event types, images, QRhi | **Use** |
| Qml | LGPLv3 | QML engine | **Use** |
| Quick | LGPLv3 | scene graph, `QQuickRhiItem` | **Use** |
| QuickControls2 | LGPLv3 (Basic/Fusion/Material; native Android style is Apache-2.0) | UI controls | **Use** |
| Quick Layouts / Dialogs | LGPLv3 | UI | **Use** |
| Test | LGPLv3 | integration tests | **Use (test-only)** |
| Image Formats | LGPLv3 | PNG import/export | **Use** |
| Concurrent | LGPLv3 | worker plumbing (optional; core has its own interfaces) | **Use sparingly** |
| **Canvas Painter** | **GPLv3-only** | would be a convenient GPU 2D API | **Excluded** (see §2) |
| **Quick 3D**, Quick Timeline, Virtual Keyboard, Qml Compiler, Graphs, GRPC, MQTT, HTTP Server, Lottie | **GPLv3-only** | none | **Excluded** — not linked, and an allow-list check in CI fails the build if one appears |
| Network, SQL, WebEngine, Multimedia, Bluetooth, Nfc, Positioning | LGPLv3 (WebEngine LGPLv3+GPL) | none | **Excluded** — not linked; no network permission in the manifest |

**`Qt::GuiPrivate`** is needed only if we ever adopt the `QSGRenderNode` route
(the headers for QRhi live in the Gui private module). It is still part of Qt
Gui (LGPLv3), but private headers carry **no source/binary compatibility
guarantee**. That is an engineering risk (ADR-0005), not a licence risk.

`QQuickRhiItem` is public API but *exposes* QRhi types that have limited
compatibility guarantees. Practical consequence: our renderer pins a Qt minor
version, and a Qt upgrade is a scheduled task with a golden-image run.

## 2. Why Canvas Painter is excluded (and what it costs)

Qt 6.12's Canvas Painter is a hardware-accelerated, canvas-2D-like API on
QRhi (NanoVG-derived) with `QCanvasPainterItem` for Qt Quick. It is exactly the
kind of convenience that would make a first canvas quick to write.

It is also **`LicenseRef-Qt-Commercial OR GPL-3.0-only`** for the module, and
Qt's own licensing page lists it among GPL-only modules for open-source users.
Adopting it in a closed-source product therefore requires a commercial Qt
licence, or releasing Koma-San under the GPL.

Consequences we accept by excluding it:

- we write our own compositor and tip rasteriser (`02`), which we would have
  had to do anyway for brush stamping, tile control and determinism;
- we keep our options open if the licence route later becomes commercial
  (ADR-0005 can then be revisited, but the brush engine will not change).

## 3. Third-party libraries (proposed, each with a reason)

| Library | Licence | Why | Where | Risk |
|---|---|---|---|---|
| **Catch2** (v3) | BSL-1.0 | core unit tests without Qt | tests | very low; header/lib, test-only |
| **Qt Test** | LGPLv3 | QML/integration tests | tests | low |
| **nlohmann/json** | MIT | JSON parse/write in `koma-io` (core must not depend on `QJson`) | core | low; header-only, widely used; pinned version |
| **miniz** (or deferred to Qt's zip support via platform layer) | MIT / public-domain-ish (miniz: MIT) | `.koma` container read/write in core; keeps io Qt-free | core | low; single-file, auditable |
| **xxHash** (optional) | BSD-2 | fast content hashing for dirty tracking / golden tests | core/tools | trivial |
| **clang-format / clang-tidy** | Apache-2.0 | formatting/lint (build-time only) | dev | none (not distributed) |
| **Google Breakpad / Crashpad** | BSD-style | future crash reporting **if** added; must remain local-only (no upload without consent) | later | medium — a network-adjacent dependency in a "no network" product; only with an explicit offline report file |

Rejected or avoided on purpose:

- **Skia** — huge, and its build/deployment on Android alongside Qt is a
  maintenance project in itself. Also unnecessary: our raster needs are
  tile blitting and dab stamping.
- **OpenCV, Eigen** — no computer vision / linear algebra requirement.
- **Qt WebEngine** — contradiction of local-first, enormous binary.
- **any analytics/telemetry SDK** — contradicts Charter B.4 and B.6.
- **OpenToonz as a library or vendored subtree** — only specific exposure
  algorithms are adapted under BSD-3 (ADR-0009); `thirdparty/` is never
  touched, and no OpenToonz class enters Koma-San.
- **a database engine** — the container format is the database.

## 4. LGPLv3 obligations on Android, plainly stated

If Koma-San ships closed-source under LGPLv3 Qt, we must:

1. **Link dynamically** (Qt `.so` libraries inside the APK — the default for
   Qt for Android). Static linking would drag our application into the LGPL.
2. **Ship the LGPLv3 text and a prominent notice** that the app uses Qt under
   LGPLv3 (in-app About screen and store listing).
3. **Provide the complete corresponding source of Qt** used, including any
   patches, or a written offer — including if unmodified.
4. **Allow the user to replace/re-link the Qt libraries** and run the result
   ("installation information" / no tivoisation). This is the hard one on
   Android: a signed APK/AAB cannot have its native libraries swapped by an
   end user the way a desktop `LD_LIBRARY_PATH` swap allows.
5. **Not add terms that restrict those freedoms** (including store terms that
   would).

Point 4 is the crux and the reason this is gate **G0**, not a footnote. There
are three defensible routes:

| Route | How it satisfies LGPL on Android | Cost / consequence |
|---|---|---|
| **A. Commercial Qt licence** | No LGPL obligations; also unlocks LTS patches to 2031, CRA conformity declaration, support, and (if desired) Canvas Painter/Quick 3D | Recurring cost; must be budgeted before public release |
| **B. LGPL compliance programme** | Dynamic linking, notices, Qt source publication, published build instructions + unmodified-source builds so a user can rebuild and install their own build; legal review of the store's terms | Cheapest in cash, most expensive in process; must be maintained every release |
| **C. GPLv3 release of Koma-San** | Trivially compliant (whole product GPL) | Commits the project to open source; may be perfectly acceptable and even desirable, but it is a *product* decision |

**Recommendation:** decide G0 before the beta, because it changes what modules
are available (Canvas Painter, Quick 3D), how releases are signed and what the
About screen must say. Do not discover it at submission time.

Note: Qt 6.12 is LTS with commercial support to 2031; **open-source users do
not receive the LTS tail** — they get 6.12 patches for a limited window and are
expected to move to 6.13/6.14 (roughly every six months). Route B therefore
implies a recurring upgrade cadence, which is planned in `07` §1 rather than
discovered.

## 5. Register format (to be filled in as dependencies appear)

Every dependency entry must state:

```
name | version (pinned) | licence (SPDX) | upstream URL | why needed
     | linked into (module) | distributed? | obligations | owner | review date
```

The CI allow-list check reads this register: an unlisted library or Qt module
fails the build. That turns licence policy into a mechanical check instead of a
memory exercise.

## 6. Current register

| Name | Version | Licence | Module | Distributed | Obligations | Status |
|---|---|---|---|---|---|---|
| Qt Core/Gui/Qml/Quick/QuickControls2/Layouts/Dialogs/ImageFormats | 6.12.1 | LGPL-3.0-only (or commercial) | multiple | yes | §4 | pending G0 |
| Qt Test | 6.12.1 | LGPL-3.0-only | tests only | no | none beyond Qt | accepted |
| Qt Canvas Painter | — | GPL-3.0-only | — | — | — | **not used** |
| Qt Quick 3D / Virtual Keyboard / Qml Compiler / Graphs / GRPC / MQTT / HTTP Server / Lottie / Quick Timeline | — | GPL-3.0-only | — | — | — | **not used** |
| Catch2 | 3.x | BSL-1.0 | tests | no | none | proposed |
| nlohmann/json | 3.11.x | MIT | core-io | yes (statically) | attribution | proposed |
| miniz | 3.x | MIT | core-io | yes | attribution | proposed |
| xxHash | 0.8.x | BSD-2 | tools/tests | no | none | proposed |
| **OpenToonz** (adapted X-sheet logic) | commit `9392ed5b` | **BSD-3-Clause** | core-animation (retyped, no upstream types) | yes (as adapted source) | retain notice + disclaimer; state modifications; no endorsement | **planned**, see [`../third-party/OPENTOONZ-ATTRIBUTION.md`](../third-party/OPENTOONZ-ATTRIBUTION.md) |

## 7. Assets and content licensing

- Brush tip masks, icons and UI graphics are made in-house; no third-party
  icon packs without a recorded licence.
- The app bundles **no fonts** in v1 beyond Qt's bundled fallbacks, to avoid
  font redistribution questions; a UI font is chosen with an explicit OFL
  licence and recorded here if added.
- Sample documents used in tests are in-house; no borrowed artwork.

## 8. Open licensing questions for G0

1. Is the product intended to be closed-source commercially, or open source?
2. If closed: commercial Qt licence or LGPL compliance programme?
3. If LGPL: who maintains the Qt source/notice publication, and has legal
   reviewed store terms against LGPLv3 §4/§6?
4. Does the product need any GPL-only module later (Canvas Painter for a faster
   canvas, Quick 3D for camera previews)? If yes, route A or C becomes a
   prerequisite, not an optimisation.
