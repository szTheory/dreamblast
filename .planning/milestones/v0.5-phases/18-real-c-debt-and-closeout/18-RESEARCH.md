# Phase 18 Implementation Research

**Updated:** 2026-12-04  
**Scope:** Current-state deltas for planning; phase decisions and authority remain in `18-CONTEXT.md`.

## Observed current state

- `src/` plus `include/` is 2,294 lines. The recorded Phase 17 evidence pins the current Core at that size and reports 50/50 Release and sanitizer suites, 109 candidate routes, and zero unresolved forms. Phase 18 has 223 lines of headroom before the owner-set 2,517-line hard stop; only bounded fixes are in scope.
- The pinned GCC 16.2.0 archive is retained at `build-phase9/archives/gcc-16.2.0.tar.xz`. The qualified SH-4 toolchain is under `build-phase9`; do not rebuild it. The GCC torture source tree and a Phase 18 runner do not exist yet.
- `tools/throughput.py` already records the three required workloads, uses 500,000,000 instructions per sample, validates Release and compiler name/version, and alternates arm order. It currently accepts nine samples, checks a single API revision (6) for both arms, and does not compare the effective build flags.
- `docs/measurement.json` is still an API revision 3 measurement from AppleClang on Darwin/arm64. It cannot serve as the Phase 18 before/after result.
- `README.md`, `docs/compiled-guest.md`, and `docs/verification.md` contain counts and native-lane descriptions that need reconciliation. Current text includes references to the old 216-byte and 484-byte native guests and historical own-window authorization language; Phase 18 must state the present unrun/unqualified status without implying new observations.
- `docker` is installed. This establishes only that the client binary exists; daemon availability and the approved Ubuntu 24.04 route remain unverified.

## Plan implications

1. Start with cheap archive/toolchain hash and inventory checks, then make the first fully classified GCC run and the first Ubuntu container attempt before source freeze. Keep source and generated guests out of tracked files and the container run offline.
2. Keep the GCC lane separate from canonical checks. Use the closed directive and outcome classifications from `V05-PHASE17-18.md`; set the pass floor from the first fully classified run rather than the compile census.
3. Update the throughput runner for a 10-pair minimum, separate revision-5 and revision-6 arm validation, and effective-flag equality. Preserve per-workload outputs and the under-5% interpretation.
4. Reconcile the three public documents and measurement record before the final freeze. Then run the required exact-artifact lanes serially, with the current paced native lane in the background and last. Refresh stale Phase 15/16 verifier fingerprints from this final evidence rather than running duplicate pre-freeze suites.
5. Record unavailable routes as unavailable, preserve unresolved requirements as open, and keep all public claims bounded to the measured host/profile/toolchain.

## Unknowns and stop conditions

- Whether the local Docker daemon is reachable and can build/run from the official Ubuntu 24.04 image with networking only for the approved image/package setup.
- Which GCC tests pass, skip, or fail after every outcome has a stable reason; compile/link counts are not execution results.
- Whether the host is quiet enough for a useful paired throughput run; record load before and after and do not infer a result from a noisy comparison.
- Whether any required Core fix is needed. If so, count it against the 2,517-line limit and rerun affected vector and exact-artifact evidence; stop for rescope if the limit would be crossed.

## Evidence references

- `.planning/phases/18-real-c-debt-and-closeout/18-CONTEXT.md`
- `.planning/research/V05-GAME-PLAN.md`
- `.planning/research/V05-PHASE17-18.md`
- `.planning/phases/17-integer-breadth/17-EVIDENCE.md`
- `.planning/phases/17-integer-breadth/17-11-SUMMARY.md`
- `tools/throughput.py`, `tools/throughput.c`, `docs/measurement.json`
- `README.md`, `docs/compiled-guest.md`, `docs/verification.md`
