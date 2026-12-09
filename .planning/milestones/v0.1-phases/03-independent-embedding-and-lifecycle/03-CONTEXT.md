# Phase3 context

Autonomous single-pass decisions within API-01/API-02/PKG-01; no owner decision needed.

- D-01: Use only installed public headers and exported Dreamblast::Core from a copied
  out-of-tree consumer source. Test a fresh install and a relocated copy while the
  original prefix is hidden; inspect imported paths to disallow source-tree fallback.
- D-02: Instances own copied content and state. Define db_reset(instance) to restore
  the last successful copied image/load address/entry and initial diagnostic state,
  clearing pending branch and guest writes. NULL/unloaded reset refuses unchanged.
- D-03: Prove two isolated instances, independent snapshots/RAM copies, refused load
  continuation, reset reproducibility and survival after destroying the other handle.
- D-04: Add experimental API revision3 and an immutable content/config-derived build
  identity exposed by native library and package. It identifies artifacts, not ABI
  stability/authentication. Require the independent consumer to pin the expected ID.
- D-05: Stale expected package metadata must reject at configure; a foreign/corrupted
  library with plausible metadata must reject at runtime for exact identity reason.
  Test-owned equal-size identity mutation avoids a duplicate whole-core build.
- D-06: CMake package export/relocation with standard built-in helpers, no new runtime
  dependency or global installation. Keep original diagnostics as regressions.

Publication/license/visibility remain separate. This is a local installed consumer,
not a public SDK release. Follow .planning/LESSONS.md and keep artifacts concise.
