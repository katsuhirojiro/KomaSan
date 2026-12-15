# Licences in this repository

Koma-San's own licence is **not yet chosen** — it is gate **G0** in
[`../docs/architecture/08-dependencies-licensing.md`](../docs/architecture/08-dependencies-licensing.md).
Until that decision is recorded, no `LICENSE` file exists at the repository
root, and nothing in this directory should be read as Koma-San's licence.

This directory holds **third-party** notices and licence texts:

| File | Source | Status |
|---|---|---|
| `OpenToonz-LICENSE.txt` | OpenToonz `LICENSE.txt`, commit `9392ed5b81b4af2c389f24a93bf15246f6644e2c` | verbatim copy (byte-identical), BSD-3-Clause |
| `Tahoma2D-NOTICE.txt` | OpenToonz `stuff/doc/Tahoma2D-LICENSE.txt` | verbatim copy, BSD-3-Clause notice for Tahoma2D-adapted portions |

Attribution register and modification statements:
[`../docs/third-party/OPENTOONZ-ATTRIBUTION.md`](../docs/third-party/OPENTOONZ-ATTRIBUTION.md).

Rules:

1. Third-party licence texts are copied **verbatim** and never edited.
2. Every adapted upstream file carries a provenance header naming path,
   commit, region and modifications.
3. New dependencies are added here and in the register in
   `docs/architecture/08-dependencies-licensing.md` **before** they are linked.
