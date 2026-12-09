# Freeze inputs

**Status:** reviewed candidate prepared; exact-artifact qualification is pending.
**Candidate commit:** `3f78d9a92a18fffa48fac13b880e6f82b8144294`
**Review:** [18-PREFREEZE-REVIEW.md](18-PREFREEZE-REVIEW.md)
**Date:** 2026-12-04

This record binds the pre-freeze decision. Plan 18-06 must freeze this reviewed
source and wording, or record the later commit and refresh every affected hash
after an accepted change. The first Linux result and first GCC run are
preliminary evidence; their retained reports are not final-artifact results.

## Candidate source and wording identities

The tracked Core remains unchanged. Its four source files total 2,294 lines,
below the 2,517-line stop. The original inventory is SHA-256
`df3431f4e532dd93dcc46fab3d6595863dae6e4f20333467aa1a2f57559c42f7`; per-file
hashes are repeated here for the candidate.

| Candidate input | SHA-256 |
|---|---|
| `include/dreamblast/dreamblast.h` | `0d1af195cf2fd8c757d532c2ebbda74a915c46efdce4273e7ca1edc49eb62db8` |
| `src/db_cpu.c` | `c232fd3599fa910e3eaedf919ff5db77b68f2319d534aa36ef3aa3c5e0fb47c4` |
| `src/db_internal.h` | `6f8221900762a26b83a59e44c313253c23e18d748cf84eba3a29190c56849cc9` |
| `src/dreamblast.c` | `396fcb14e6ea9c2d0bd89993add87ef3d5987f070f010969e49302b48a115f54` |
| `tests/serial_capture.c` | `6a94bed33b6fcc9bdbda60756050dd7139ceee8850eb61ce5a040f7d87169da7` |
| `tests/required-suites.json` | `8a4762965cd48317b2ef41cffb8e6dd911cd6b956c1f3e7f31b312af2cdf8c95` |
| `tests/fixtures/sh4/gcc_torture_outcomes.json` | `d8f478fc6ca38211165c3dafcac44db7847a8e1bfeadabd7470d5040c41301d4` |
| `tests/fixtures/sh4/outside_program.json` | `a1e7712f4440f3c853d37a59ed207bf6e1aeb99cf33e1df8ffb4ff457217cccc` |
| `tests/fixtures/sh4/vector_manifest.json` | `011a6fda1733827456598bc0b70bdebe4e656dc5abc9eb659bb3cd3bd0871adc` |
| `tests/fixtures/sh4/vector_ledger.json` | `eff06f83488ec9868290edc8078a2d0742cc975203d0ef2aef9fd426bdf1fd8b` |

Public wording and current public data are pinned separately:

| Public file | SHA-256 |
|---|---|
| `README.md` | `07a96b64d15f45de736ae027951718e6037f2e7cbd934334294ac167b724cc19` |
| `docs/compiled-guest.md` | `666d74048628669b058fd917e312e840f5b71e99ec6f88c4e5c43ac8bca7fea2` |
| `docs/verification.md` | `587a31df9236fb17e786364782548b4e2e5eca46b5476b8821cb73b552811f7b` |
| `docs/measurement.json` | `cc82b7eb53aeff487d2e1ec76d3f8f457f4c3e8fa7a65cc7847aeb3ebb904f6f` |

`docs/measurement.json` is still the historical API-revision-3 fixed-work
record. Plan 18-06 is expected to replace it atomically with the validated
revision-5/revision-6 comparison and update the documentation hash. Changes to
planning/evidence files during closeout do not change this candidate's
executable inputs or reviewed public wording.

## Preliminary finding and triage

The first approved Ubuntu 24.04 `linux/amd64` run, translated on the arm64 Mac,
executed 36 portable suites: 34 passed, two failed, and none were skipped. Both
failures were the `serial_capture` suite and its mutation-lane baseline at a
bytewise comparison of `db_serial_snapshot`. The C standard leaves struct
padding bytes unspecified on store ([WG14 C23 draft, §6.2.6.1](https://www.open-std.org/JTC1/SC22/WG14/www/docs/n3096.pdf#page=60)).
The smallest correction compares the five named fields in
`tests/serial_capture.c`. Independent review accepted it; the focused native
Release checks pass. No Core correction is indicated. A fresh approved Linux
run on the frozen candidate remains required; this failure is not classified
as unavailable.

The first GCC 16.2.0 corpus run classified 1,692 cases per level: 1,265 passes,
348 skips and 79 failures at `-Os`; 1,224 passes, 372 skips and 96 failures at
`-O0`. The five repeat-budget conflicts and named guest faults remain excluded
from the floors and open to no reclassification without measured evidence. No
Core fix is proposed. This run is compiler integration evidence, not hardware
or general ABI qualification.

| Preliminary finding | Evidence and cost | Triage and smallest in-scope action |
|---|---|---|
| Linux portable test portability | The first Ubuntu run took 127.98 s (125.375 s in tests); `serial_capture` and `serial_mutation_lane` failed at the same successful-query padding comparison. | Reviewed field comparison in `tests/serial_capture.c`; Core unchanged. The focused native retest passed; the final translated Ubuntu run remains required. |
| GCC guest memory faults | The 55.316 s corpus run recorded `20090113-1.c` (`-Os`) loading `0x8D000000` and `20020503-1.c` (`-O0`) storing `0x90FFFF62`. Both addresses are outside the program profile's 16 MiB RAM window at `0x8C000000`. | Keep both as named, unqualified failures; this identifies the observed address class, not the program's intent. No in-scope memory-map expansion or Core correction is justified. |
| GCC run-budget outcomes | Four `-O0` cases reached the fixed 100-million-instruction base budget without returning. Five first-run passes could not meet the required repeat budget under the same authorized cap. | Keep their named outcomes and exclude repeat conflicts from the pass floors. Do not raise the bound or expand runtime support. |
| Throughput smoke | One pair per workload, one million instructions per sample, 0.088 s total under the recorded high host load. | Keep `status=trial`; no performance conclusion. Use the final ten-pair, 500-million-instruction protocol on a quiet host. |

## Required next evidence

Run these lanes against the exact frozen commit, preserving each fresh report
before another run can replace it:

1. Detached clean-clone portable check, serial (`CTEST_PARALLEL_LEVEL=1`).
2. Full Release then full Clang/Debug sanitizer check, serial and in that order.
3. Validate public text and all 167 pinned vector inputs; use the full checks'
   recorded vector and outside-program results rather than duplicate runs.
4. Re-run GCC at `-Os` and `-O0` against the pinned manifest on the final
   Release runner.
5. Re-run the approved offline Ubuntu portable route against the frozen ref.
   If it cannot execute for a named standing stop, record that result as
   unavailable and leave the portability requirement open.
6. Run the paired throughput comparison alone on a quiet host: at least ten
   alternating pairs for each of three separate workloads and at least
   500,000,000 retired instructions per sample. Write the validated data to
   `docs/measurement.json`; under 5% is inside the measurement band, with no
   pass threshold.
7. Only after all headless lanes and the comparison validate, run the approved
   background paced-native positive and named controls last. Preserve the
   Phase 14 evidence hashes first. Do not activate a window or use the older
   216-byte/484-byte native lanes.

Expected evidence destinations are `18-FROZEN.md`,
`18-HEADLESS-EVIDENCE.md`, `docs/measurement.json` and the later
`18-EVIDENCE/` native records. No final result is present yet.

## Approved inputs and preserved stops

- Reuse the retained GCC 16.2.0/Binutils 2.47 SH-4 toolchain and the pinned GCC
  archive. Do not rebuild the toolchain or commit upstream sources or guest
  binaries.
- Reuse the verified vector corpus (167 entries), the admitted original guest
  manifests and local outputs, the pinned external serial example and the
  revision-5 throughput checkout/build. Keep downloaded content and generated
  images in ignored build storage.
- The Ubuntu 24.04 image and package setup were approved earlier. Keep test
  execution offline and mount-free; no alternate Linux claim is authorized.
- The source line cap remains 2,517. No new instruction family, runtime
  dependency, hosted CI, publication or release is in scope.
- Keep the 216-byte interactive native lane, 484-byte scene/audio lane and
  own-window OS key delivery unrun. The only authorized native observation is
  the final background paced lane; it measures software pixels, not physical
  display, audio output or console timing.
- Preserve the CUA/privacy no-retry stop, do not change OS privacy settings,
  and do not start a foreground app or keyboard test. No native process is
  running or needed during Plan 18-06.
- Run portable and full checks serially: no repeated experiment demonstrates
  that parallel execution is both faster and complete in both portable
  configurations. Do not use `ctest -j` for the shared Release/sanitizer pair.

## Measured cost and delivery wait

| Lane or interval | Recorded cost | Result/limit |
|---|---:|---|
| First Linux portable run | 127.98 s (tests 125.375 s) | 36 executed, 34 pass, 2 fail |
| Linux image/bundle diagnostic stops | 7.874 s, 90.083 s, 1.308 s | None executed portable tests |
| Phase 18-02 tagged GCC tracer plan | about 25 min | Includes measured tool and guest controls |
| GCC corpus observation | 55.316 s | Both optimization levels; first-run floors |
| Portable contract after GCC lane | 35.40 s | 36 suites passed |
| Throughput preflight smoke | 0.088 s | One pair, 1,000,000 instructions; not qualification |
| Throughput contract tests | 0.775 s | 25 tests passed after final implementation |
| Serial portability focused retest | 4.03 s | `serial_capture` and `serial_mutation_lane` passed |
| Independent review wait | not measured | Separate standards and specification readers |
| Plan 18-05 total execution/delivery wait | not measured | No reliable plan-level timer was captured |

The first throughput smoke ran under a high load average and is explicitly
non-qualifying. Plan 18-06 must record its own check, comparison and delivery
wait costs; do not extrapolate missing durations from wall-clock gaps.
