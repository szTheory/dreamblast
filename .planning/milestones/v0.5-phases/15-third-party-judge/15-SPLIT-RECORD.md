# Phase 15 CPU split record

## Pre-split Core

Pre-split commit: `0bb7d0fe575b2801dbd3aaa95f6b61ce05368ff0` (branch head before the first edit of plan 15-04). This is the old side of the later sweep.

## Move

The seam block (guest fetch, resolve, read, write, literal) and compose_sr through db_run moved statement for statement into `src/db_cpu.c`, with the four constants only the CPU uses (trap exception code, general vector offset, TMU0 interrupt code, interrupt vector offset). `src/dreamblast.c` keeps lifecycle, memory map, bus, PVR, Maple, AICA, TMU, observers, the tick table, both timer refresh call sites, the observer refusal and the flip anchor.

Cross-unit symbols carry a `db_` prefix at link level through alias macros in `src/db_internal.h` (bus read and write, memory resolve, 32-bit load, timer fire and request). The static library exports only `db_` prefixed global symbols and `db_run` is defined in `src/db_cpu.c`. No file under `include/` differs from the v0.4 tag and no guest recipe file changed.

## Comparisons on the moved Core (commit `57d6721`)

| Check | Result |
|---|---|
| Portable check, build-p15-portable | passed, 33 of 33 |
| Full Release check, build-p15 | passed, 44 of 44, no guest rebuild |
| Full sanitizer check, build-p15-san | passed, 44 of 44, no guest rebuild |
| Vector judge, both harnesses | `PASS: integer_vectors files=48` in Release and sanitizer builds, 3 of 3 controls rejected |
| 35 mutant results and first failing lines | identical to the pre-split baseline in portable, Release and sanitizer runs |
| Compiled neutral and pressed counts | equal to the preserved v0.4 values in both configurations |
| Build identity inputs | core-inputs.txt lists the header, both Core units, CMakeLists.txt and the package template |

Mutation anchors all matched exactly once across the two units; the two-matches control still reports two. The probe files kept their line counts, and no first failing line drifted.

## Source size

`wc -l` over `src/*.c`, `src/*.h` and `include/dreamblast/*.h`: 1,406 lines (db_cpu.c 395, dreamblast.c 733, db_internal.h 134, public header 144). This is below the 1,567 phase warning and the 2,517 limit. The header grew from 77 to 134 lines by taking the shared accessors and declarations.

## Throughput of the move

Record: `15-THROUGHPUT-AFTER-SPLIT.json` (9 samples of 500,000,000 instructions, three workloads, baseline commit `b66c819` as arm A, moved Core as arm B, Release, same compiler, interleaved). Medians of seconds per sample, and the median of per-pair B over A ratios:

| Workload | A median | B median | Pair ratio median (min, max) |
|---|---|---|---|
| diagnostic-branch | 2.575 | 2.692 | 1.064 (0.956, 1.232) |
| interactive-neutral | 2.658 | 2.835 | 1.068 (0.785, 1.170) |
| system-forms | 3.633 | 3.716 | 0.997 (0.871, 1.089) |

Host load average at the start was about 7.7 (1 minute) and 10.3 at the end, so the spread is wide; the baseline same-binary pairs from plan 15-01 had median ratios from 1.005 to 1.011. These figures are evidence for the locked plain-switch fallback trigger that plan 15-06 applies. They are not the speed comparison deferred to Phase 18, and no threshold is applied here.

## Durations

Portable check about 23 s of test time, full Release check 29 s wall, full sanitizer check 47 s wall, throughput run 169 s. No wait time: checks ran serially in the background with no queueing. The ".DS_Store changed during check" refusal did not occur.

## Known gap until plan 15-05

The consumer-record guard still lists the old single source file: it hashes `src/dreamblast.c` and neither `src/db_cpu.c` nor `src/db_internal.h`. The build identity, which the full tier also checks on the same records, covers both. Plan 15-05 replaces the guard list with one derived from the build list.

## Guest rebuild (plan 15-05)

One recipe commit (`da9b84b`) replaced every one-file Core source list with `core_source_paths`; the three guest builders then ran once, in order, with the retained toolchain (no bootstrap). Each builder accepted its output against the reviewed image: the compiled guest is 172 bytes, the continuing guest 216 bytes and the timer-paced guest 1,552 bytes, all unchanged. The rebuild took about 1 s wall. Only the manifests changed, because they record the recipe and source hashes.

| Guest manifest | Digest before | Digest after |
|---|---|---|
| `build-phase9/guest/manifest.json` | `a19c7abcfcef5f07151343e345d208b94c1f226e328461508552d17706d03c8e` | `3ce739dc6bf6c0100eb71911489a6a80cd8afe4cde8f929e4743da359d17cf18` |
| `build-phase10/guest/manifest.json` | `56bfb6cc7f9115dd0db07a5e2510247ad0be0f7b25c9247f0035ac6fe2f74829` | `dad09c19a199f68bdd6de1f56bfab9bfe7f7cdbcab6dfe5a8f248f50b06001dc` |
| `build-phase14/guest/manifest.json` | `cb0b75dce649353b05ba66d99c6496a5fe0dc63a9853abd9dac92864ce980094` | `34d50e80ddc14b834385dd14726348230c505712e420ca3e7c801e18d4cf1b99` |

### Comparisons after the rebuild

| Check | Result |
|---|---|
| Full Release check (`build-p15`) | 44 of 44 tests passed, evidence validated, 36 s wall |
| Full sanitizer check (`build-p15-san`, clang, Debug) | 44 of 44 tests passed, evidence validated, 51 s wall |
| Vector judge, both harnesses | `PASS: integer_vectors files=48 admitted=14038 excluded=9962 unjudged=0 controls=3/3 rejected` in both |
| 35 mutant results and first failing lines | identical to the baseline file in Release and sanitizer runs |
| Compiled neutral and pressed counts | `installed` and `relocated` output equal to the preserved v0.4 record in both builds (neutral=1280 pressed=1280 bytes=172) |
| Source size | 1,406 lines in `src/` and `include/`, unchanged by this plan; limit 2,517; `include/` identical to the v0.4 tag |

The checks ran serially in the background with no queueing. Host load average was about 11 throughout (one reading before the rebuild, one after the sanitizer check), so wait time was zero but the host was busy. The measurement suite with the three new control lines ran in about 3 s of its 60 s timeout, so the timeout stays. The first portable run after the recipe commit stopped with "verification inputs/artifacts changed during check" and the identical rerun passed; this was the known metadata-file cause, not a real failure.

### Consumer-record guard gap

The gap noted above is closed. The consumer-record guards in the compiled, continuing and timer-paced recipes, the consumer test and both host drivers now hash the list from `core_source_paths`, which names the public header, `src/db_cpu.c`, `src/db_internal.h`, `src/dreamblast.c`, `CMakeLists.txt` and the package template. The measurement suite requires that list to equal the one CMake builds identity from, and a one-byte change in each `src/` file or the public header changes the build identity.
