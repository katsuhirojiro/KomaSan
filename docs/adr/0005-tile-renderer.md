# ADR-0005: Tiled QRhi canvas renderer via QQuickRhiItem

**Status:** Accepted, subject to gate G2 (measured budgets)
**Date:** 2026-12-08
**Owner:** Rendering (Charter G.1, G.4)

## Context

The canvas must sustain 60 Hz live drawing on a 6 GB Android tablet, support
layers, onion skin and playback, update only affected regions, and remain
portable to D3D11/Metal later. The brief forbids making `QPainter` /
`QQuickPaintedItem` the default live path without demonstrating it meets
performance requirements, and forbids building several backends prematurely.

## Decision

Build **one** 2D compositor on QRhi, hosted in Qt Quick through
`QQuickRhiItem`, with:

- sparse **256×256 RGBA8 premultiplied tiles** per layer, LRU-capped;
- **dirty-tile uploads**; rasterisation only where pixels changed,
  composition only where the view changed;
- **live stroke as GPU geometry**, committed strokes rasterised on workers by
  a CPU tip rasteriser (deterministic, testable);
- onion skin and playback served from the same exposure-evaluation output;
- everything behind `ICanvasRenderer` (renderer is replaceable).

Rejected: `QQuickPaintedItem` (documented two-step rendering, full-surface
upload), Qt Canvas Painter (GPL-only open source, path-oriented not
brush-stamp-oriented), `QSGRenderNode` as the first implementation (private
API, harder composition; retained as an optimisation if G2 misses),
`QGraphicsView`+QPainter widgets, QML `Canvas`, Qt Quick `Shape` for the
canvas. Full comparison in [`../architecture/02-rendering.md`](../architecture/02-rendering.md).

## Consequences

- One extra render pass for the canvas texture; accepted as cheap on mobile
  tile GPUs and paid for by precise upload control.
- QRhi types carry limited compatibility guarantees → pin Qt minor; golden
  image suite; scheduled upgrades.
- Tile cache is a cache, never the source of truth (ADR-0002): eviction costs
  time, not fidelity.
- If G2 fails, the escalation ladder is: `QSGRenderNode` inline, GPU tip
  shader, then re-open the renderer — with core, format and brush engine
  untouched.
