# Koma-San — Studio Development Charter

> **Document type:** Studio Development Charter
> **Project status:** Initial definition → Foundation prototype (this commit)
> **Product category:** 2D Drawing, Storyboarding & Animation Software
> **Primary platform:** Android tablets
> **Future platform consideration:** Windows and other desktop platforms
> **Development philosophy:** Artist-first, local-first, performance-focused

This file is the canonical product charter. It is reproduced in full in the
project history and summarised here for contributors. The authoritative
technical interpretation lives in [`ARCHITECTURE.md`](./ARCHITECTURE.md);
research-derived decisions live in [`RESEARCH.md`](./RESEARCH.md) and
[`adr/`](./adr/).

---

## A. Project Identity

Koma-San is a lightweight but capable 2D creative application combining
drawing, multipage storyboarding and traditional animation.

An artist should be able to plan a story, draw its scenes, organise its pages
and animate its drawings without constantly moving between separate
applications.

Koma-San is not intended to recreate every capability of Clip Studio Paint,
Krita or OpenToonz. Instead, it takes inspiration from the strongest parts of
those applications and develops a smaller, carefully integrated creative
environment.

Its three equally important creative areas are:

1. Drawing and painting.
2. Storyboarding and multipage documents.
3. Traditional 2D animation.

These areas share a coherent project system while retaining interfaces and
tools appropriate to their individual workflows.

### A.2 Why Koma-San exists

- Traditional paper storyboarding consumes physical space and becomes
  difficult to organise.
- Managing multiple storyboard pages should not require manually opening
  individual image files.
- Drawing applications should provide a convenient way to browse and
  organise pages.
- Animation should be accessible from the same creative environment.
- Ordinary sketching should feel immediate, including when drawing with a
  finger.
- A small, dependable brush collection is more valuable than hundreds of
  mediocre brushes.

### A.3 Positioning

Koma-San occupies the space between a lightweight drawing application and a
dedicated professional production suite. It should be:

- More organised than a basic sketching application.
- More animation-capable than an ordinary drawing application.
- Less complicated than a complete professional painting suite.
- More flexible than a dedicated storyboard-layout application.
- Fast enough to use for spontaneous sketching.

---

## B. Product Philosophy

**B.1 Simplicity without artificial limitations.** A simple interface must not
mean a fundamentally restricted application. Complexity belongs inside the
implementation whenever it does not need to be exposed to the artist.

**B.2 Performance is a product feature.** Responsiveness is not a final
optimisation task. An application that offers impressive tools but feels
unpleasant to draw with has failed its central purpose.

**B.3 Freedom of document creation.** Koma-San must not assume manga, comics
or conventional storyboards. A multipage document can contain storyboard
sheets, rough sketches, character designs, sequential illustrations, reference
drawings, animation planning sheets, or any other artwork.

**B.4 Local-first operation.** No account, internet, cloud storage,
subscription or online authentication required. Projects are stored locally.

**B.5 No unnecessary artificial caps.** Avoid arbitrary limits on pages,
frames, layers, drawings and project size. Resource management responds to
available hardware.

**B.6 No production AI.** Koma-San is an artist-operated application. Its
drawing and animation workflows do not depend on generative AI.

---

## C. Intended Users and Creative Workflows

Independent artists, storyboard artists, illustrators, animation learners and
small creative teams.

**C.1 Storyboard workflow:** create project → import image or blank page →
optionally use image as template across N pages → browse via page manager →
draw each page independently → reorder / duplicate / rename / remove → save
as one organised document. Template retained as separate locked background
layer; each page has independent artwork; no predefined panel arrangements
forced.

**C.2 Drawing workflow:** open blank canvas or existing page → select pen /
pencil / tool → draw immediately → adjust size, opacity, stabilisation →
layers and editing → save without disrupting drawing. Must work with finger
and stylus.

**C.3 Animation workflow:** create animation document/scene → create drawing
levels → draw frames → organise exposure via X-sheet → adjust timing/holds →
onion skin → preview playback → edit drawings without losing exposure
relationships. Animation and storyboarding share the project environment but
not one identical editing interface.

---

## D. The Three Creative Environments

### D.1 DRAW — Illustration and sketching

Immediate, reliable drawing. Initial brush collection (deliberately limited):

- Basic round pen, hard pen, soft pen, pencil, mechanical pencil, ink pen,
  marker, basic soft shading brush, hard eraser, soft eraser.

Brush behaviour: pressure, tilt, size, opacity, stabilisation, subpixel
positioning, smooth curves, consistent spacing, finger + stylus, proper stroke
termination, undo/redo. Input collection, visual feedback, stabilisation and
final rendering are distinct stages; stabiliser must not create unnecessary
delay; user chooses between immediate drawing and adjustable smoothing.

### D.2 STORYBOARD & MULTIPAGE DOCUMENTS

Inspired by Clip Studio Paint's multipage document and page-manager workflow,
independent of manga conventions. Project → pages, references, assets.
Page manager: thumbnails, selection, reorder, duplicate, delete, rename,
navigation, current-page indication. Page viewer: page list, quick switching,
large working area, zoom, adjacent navigation, independent editing — designed
for tablets. Image templates: select image → choose page count → generate →
image placed in each page's template layer, separate from drawings, preserved
and protected from ordinary drawing; replacement must not destroy artwork.
No fixed panels, borders, reading direction, speech bubbles, comic dimensions
or storyboard layouts imposed.

### D.3 ANIMATE — Traditional 2D Animation

Inspired by OpenToonz exposure-sheet concepts, not a reproduction of its
interface. Core concepts: scenes, drawing levels, drawings, exposure, timing,
layers, timeline navigation, onion skinning, playback. The X-sheet is a
genuine exposure-management interface (exposure, repeats, blanks, holds,
editing, substitution, navigation, timing, multiple levels) — not a decorative
table. A drawing is distinct from its exposure: one drawing can span many
frames; changing exposure must not duplicate artwork. Onion skinning:
configurable previous/next visibility with clear distinction. Playback must
reflect FPS, exposure, holds, blanks, layer visibility, scene duration.

---

## E. Shared Project and Document Foundation

Distinguish: project identity, document identity, page identity, animation
scene identity, drawing identity, asset identity, rendering state.
A storyboard page and an animation drawing are not interchangeable; an
exposure is not a duplicate drawing. Persistence: reliable saving, reopening,
recovery after interruption, undo/redo, independent page editing, exposure
preservation, template preservation, migration. Saving must not flatten the
document; editable artwork and animation relationships are preserved.

---

## F. Interface and Experience Design

Restrained, professional: dark/neutral grey, clear tool organisation, minimal
decoration, readable icons, consistent spacing, tablet-friendly controls,
expandable panels, large drawing areas. Navigation makes Draw / Storyboard /
Animate understandable without becoming three disconnected applications.
Tablet-first: finger, stylus, palm rejection where supported, gestures, tool
selection, canvas navigation, screen-space efficiency. Desktop parity is a
future decision, not a reason to overcomplicate the initial implementation.

---

## G. Technical Development Philosophy

**G.1 Drawing:** separate input capture, sampling, stroke reconstruction,
stabilisation, brush evaluation, tip generation, coverage/compositing,
rendering, history. A normal pen must not invoke advanced simulation.

**G.2 Animation:** separate drawing storage, levels, exposure data, scene
timing, playback evaluation, timeline/X-sheet presentation. Drawing identity
and exposure identity remain distinct.

**G.3 Document:** separate project, page, template, layer, reference, scene,
persistence, recovery responsibilities.

**G.4 Performance:** measured on representative hardware (reference: Redmi Pad
SE, 6 GB RAM). Avoid full-canvas operations, memory duplication, unbounded
background work, off-screen rendering, expensive simulation for ordinary
brushes. CPU rendering viable; GPU where measurably valuable.

**G.5 Technology selection:** chosen after evaluating Android performance,
stylus/touch input, rendering latency, persistence, playback, memory, future
desktop support, maintenance complexity. See
[`adr/0001-technology-strategy.md`](./adr/0001-technology-strategy.md).

---

## H. Engineering and Quality Requirements

Clear subsystem boundaries; no giant classes, duplicate implementations,
permanent compatibility layers, hidden drawing↔animation dependencies, or
experimental code silently becoming production. Testing covers drawing
(smooth curves, direction changes, input preservation, pressure, stabilisation,
consistency, undo/redo), documents (creation, templates, reorder, independent
editing, save/reopen, recovery), animation (exposure, substitution, repeats,
holds, onion skin, playback accuracy), performance (latency, memory, large
documents, navigation, playback). Synthetic/automated tests do not replace
physical-device qualification; unexecuted tests must never be reported as
passed. Every significant change needs a reason, architectural owner, known
behavioural effect, regression coverage and validation method.

---

## I. Scope Control

**Initial scope:** drawing/sketching, limited high-quality brushes, layers and
ordinary editing, multipage documents, page manager/viewer, image templates,
folder organisation, frame-by-frame animation, X-sheet/exposure, onion skin +
playback, native project storage.

**Outside initial scope:** full manga suite, print publishing, pigment/wet-media
engines, 3D, generative AI, cloud collaboration, social features, asset
marketplaces, node workflows, extensive effects/compositing. Exclusions are
not permanent prohibitions. New features must answer: which workflow requires
it, does the current app fail that workflow, can it be added without
compromising simplicity, does it belong in the long-term architecture, what is
its maintenance/performance cost.

---

## J. Product Development Order

1. Understand the product before implementation.
2. Research existing applications (CSP, Krita, OpenToonz) → architectural
   decisions, not feature lists.
3. Establish the architecture (object model, rendering, animation, storage,
   platform strategy).
4. Establish the technical foundation (structure, build, testing, persistence,
   conventions).
5. Implement complete creative workflows (drawing, multipage, animation —
   each end-to-end).
6. Integrate and qualify as one product on target hardware.

**Status of this commit:** J.1–J.5 foundation prototype. See
[`ROADMAP.md`](./ROADMAP.md) for what remains (notably J.6 device
qualification and the Android port).

---

## K. Future Direction

Desktop editions, expanded/custom brushes, advanced timing, camera operations,
audio references, sophisticated layers, animation export, project management,
reference workflows — each evaluated against actual creative needs.

## L. Project Identity and Ownership

Koma-San is an independent project with its own repository, documentation,
native document format, architectural decisions, testing standards and release
identity. It is not a reduced edition of KomaPaint. Research from KomaPaint
may inform it; its code does not automatically become a dependency.

## M. Definition of Success

An artist can open the app and sketch without input latency; create a
multipage document in seconds; import an image and repeat it across pages;
browse/manage pages comfortably; draw without mandatory comic layouts; animate
with real exposure-sheet mechanics; edit drawings/exposures without losing
relationships; save/close/reopen reliably; work offline without accounts.

**Governing principle:** Build the creative environment around the artist's
workflow. Do not build an endless collection of features and expect the
workflow to emerge afterwards.
