# ADR-0006: The creative engine has no Qt dependency

**Status:** Accepted
**Date:** 2026-12-08
**Owner:** Core architecture (Charter G.1–G.3, H.1)

## Context

Qt is the application framework, not the creative engine. If document, brush,
animation and format code grow `QString`/`QObject`/`QImage` dependencies, we
lose host-side fast tests, we couple the product's most valuable code to
framework churn, and we lose the ability to escape a failed renderer or shell
decision without a rewrite.

## Decision

`src/core/**` (geometry, doc, paint, raster, animation, history, io, jobs):

- includes no Qt header, no Android/Windows API, no platform `#ifdef`;
- uses `std` types only (`std::string`, `std::vector`, `std::span`, `std::optional`);
- returns explicit result types; no exceptions escape module boundaries;
- is deterministic: same inputs → byte-identical records and pixels;
- is single-writer by construction (no document locks; workers receive
  immutable inputs).

Enforced by a CI lint target and by unit tests that link only core targets.

## Consequences

- Core tests run in milliseconds on any host, with no display, no QML, no Qt
  install.
- The renderer, input source and shell can each be replaced independently
  (escape routes in `01` §6 and `09` R1/R2).
- Conversion between Qt types and core types happens in adapters
  (`koma-quick`, `koma-platform-*`), in one direction at the boundary.
- A small cost: no `QJson`/`QImage` convenience inside core; `koma-io` uses a
  pinned MIT JSON library and a pinned zip library instead (see `08`).
