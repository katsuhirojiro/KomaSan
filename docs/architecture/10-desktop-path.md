# 10 — How the Same Core Reaches Windows and macOS

**Claim to justify:** Windows/macOS come later, after Android is complete, and
**without an application rewrite**. This document shows precisely which parts
are already platform-neutral, which are added, and what is forbidden so the
claim stays true.

---

## 1. What already works on desktop, unchanged

| Component | Why it is already portable |
|---|---|
| `koma-core` (doc, paint, raster, animation, history, io, jobs) | Pure C++20, no Qt, no OS calls (rule 1 in `03` §1, enforced by CI) |
| Document format `.koma` | Platform-independent container; no absolute paths, no Android storage concepts (`05` §6) |
| Renderer `RhiCanvasRenderer` | QRhi chooses D3D11 on Windows, Metal on macOS, OpenGL/Vulkan elsewhere — one implementation |
| Shaders | Authored once, compiled to `.qsb` by `qt_add_shaders`/`qsb`, translated per backend |
| QML workspaces (draw, storyboard, animate, X-sheet, page manager) | Same QML; shells differ, components are shared |
| Brush set, stabilisation, history, exposure logic | In core |
| Test suites | Host build already runs them in CI (R11) |

## 2. What is added for desktop

| Addition | Scope | Risk |
|---|---|---|
| `koma-platform-win`, `koma-platform-mac` | `IStorage` (atomic save, recent files), `IImageImport` (native file dialogs), `IDisplay` (per-monitor DPI, colour profile), `ILifecycle` (quit/close, unsaved-changes), `IAppInfo` | Low — interfaces already exist and are exercised by `koma-platform-qt` |
| Desktop QML shell (`src/ui/desktop/`) | Menu bar, dockable/expandable panels, keyboard shortcuts, pointer-hover affordances, larger toolbars | Medium — UX design work, not architecture |
| Desktop input refinement | `QTabletEvent` pressure/tilt for Wacom/Huion/XP-Pen; mouse fallback; `Ctrl+Z`, space-drag pan | Low — same `IInputSource` seam |
| Installer/packaging | MSI or portable ZIP (Windows), signed `.app`/DMG (macOS), code signing/notarisation | Medium — operational, not architectural |
| File association for `.koma` | OS-level registration | Low |

Nothing in this list touches a line of creative logic.

## 3. Layout strategy (the only genuinely different design work)

- **Shared:** every workspace component (canvas surface, layer panel, page
  manager grid, X-sheet table, transport, tool settings) is a reusable QML
  component with properties, not a screen.
- **Different:** shells compose components into a tablet layout (bottom tool
  rail, collapsible panels, safe-area insets, gesture-first) or a desktop
  layout (menu bar, dockable side panels, keyboard-first shortcuts, multi-window
  later).
- Chosen at runtime from available width/height and platform, overridable in
  settings (a Windows tablet should be able to use the tablet shell).
- Forbidden: `if (platform === "android")` inside workspace components. Shell
  selection happens once, at the top.

## 4. Platform-behaviour differences, handled where they belong

| Concern | Android | Windows/macOS | Handled in |
|---|---|---|---|
| Storage access | SAF, app-private working copy, atomic sync | ordinary filesystem paths | `IStorage` |
| Lifecycle | process may be killed at any time; suspend flushes autosave | explicit quit with unsaved-changes prompt | `ILifecycle` |
| Input | touch + stylus + palm rejection | mouse + tablet pen + keyboard | `IInputSource` |
| Display | safe areas, 60/120 Hz panels, DPR | per-monitor DPI, multi-monitor | `IDisplay` |
| Back navigation | system back gesture | menu/shortcut | shell |
| Window model | single fullscreen activity | resizable, possibly multi-window | shell |

## 5. What would break the "no rewrite" promise (and is therefore banned)

1. Android types or `JNI` above `src/platform/android/`.
2. File paths assuming `/data/user/0/...`, or `QStandardPaths` calls scattered
   in core/UI instead of `IStorage`.
3. Screen-size assumptions baked into workspace components instead of shells.
4. A "mobile" branch of the brush engine or document model.
5. Gradle-specific build logic that the desktop targets must also satisfy.
6. Renderer code that assumes OpenGL ES.
7. Tests that only exist on Android (they must run on the host too; only *device*
   qualification is Android-specific).

Each of these is checkable: boundary lint, host-build-in-CI (R11), and the
platform-interface rule.

## 6. Sequence when desktop begins

1. Configure host Release presets for Windows/macOS; fix any host-only build
   drift (should be none by then).
2. Implement `koma-platform-win`/`-mac` against the existing interfaces; run
   the same integration suite.
3. Build the desktop shell, reusing all workspace components.
4. Add desktop input refinements and shortcuts.
5. Packaging, signing, notarisation, `.koma` association.
6. Device/workstation qualification: latency with a Wacom-class pen, large
   documents, multi-monitor DPI.

Estimated shape: shell + platform adapters + packaging. The core, document
format, renderer and animation system are already there — which is the entire
purpose of keeping the core Qt-free and the renderer behind an interface.

## 7. What we intentionally do not promise

- Multi-window editing of one project on desktop (possible later; the model's
  single-writer rule means it needs deliberate design, not an afterthought).
- Linux as a supported product, though the host build will likely work and is
  useful for development and CI.
- Feature parity on day one of the desktop release for platform-specific
  niceties (e.g. macOS trackpad gestures, Windows Ink effects).
