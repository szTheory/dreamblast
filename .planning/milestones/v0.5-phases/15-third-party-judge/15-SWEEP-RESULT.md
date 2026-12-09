# Phase 15 table-dispatch equivalence record

These are phase-record assertions. The sweep, its negative control and the throughput comparison run outside the canonical check, so none of them is a control-ledger entry.

## Recorded planning decisions

1. The locked "assert at most 255 rows and disjoint rows" is realized as a `_Static_assert` for the row limit and as a test-level assertion for disjointness (four ledgered check lines in the system-state probe). A runtime assert in `db_create` would abort a widened-mask mutant, because the mutation lanes compile without NDEBUG, instead of letting it fail in its named group.
2. Measured loss, adopted rule: for any workload, the median B/A time ratio is above 1.05 and also above the largest A/A pair ratio in the baseline. It decides only whether the locked plain-switch fallback applies. The in-phase throughput records are evidence for that trigger alone; they are not the speed comparison, which stays deferred to Phase 18, and the baseline keeps no pass threshold.

## Sweep

- Old side: commit `0bb7d0fe575b2801dbd3aaa95f6b61ce05368ff0` (the pre-split Core, sources and headers exported with `git archive`).
- New side: commit `135786ec97cb403bc2abfa741753a28a93b195eb` (the table Core).
- Compiled with `-std=c17 -O2 -Wall -Wextra`, one program (`sweep/db_sweep.c`) built against each side's own `db_internal.h`; it touches only fields both sides have.
- Cases: both profiles, all 65,536 words, each with and without a pending delay-slot branch, 120 seed addresses, four status-register and T-bit combinations, three register-seed modes (Rn and Rm both hold the address, only Rn, only Rm), and these program counters: a normal RAM interior address, the last RAM halfword, one halfword past RAM, an odd address, an address below RAM and the top of the address space. A timer-running variant covers three seed addresses with every status combination. Budget 0 runs once per word.
- Seed addresses: RAM interior and the first and last aligned and unaligned addresses on both sides of each RAM edge (diagnostic and scene), video memory edges and neighbours, each PVR register and its neighbours, the Maple window and registers with edges, the AICA register range and its common word, the AICA sound window including its edges, the private P4 registers and their neighbours, and unaligned and unmapped addresses.
- Independence: before every case the program restores every private field the digest covers from a reference instance (registers, banks, system registers, timer, PVR, Maple, AICA register and voice fields, input, source revision, image fields); memory windows of 96 bytes around the seed address and the program counter are saved and restored; a digest of all memory is taken every 4096 words (32 lines).
- Digest per case: run status, stop, requested, retired, cumulative retired, program counter, fault address, opcode, all registers, bank, status and system registers, pending branch and target, T, timer, PVR, Maple, AICA and voice fields, source revision and the memory windows.
- Case count: 269,025,280 per profile, 538,050,560 in all, on each side. Output: 131,072 word lines (profile, word, case digest, budget-0 digest), 32 whole-memory lines and one count line.
- Differing lines, old against new: **0** (byte-identical output).
- Negative control: the current Core with the AND row mask widened from `0xff00` to `0xfd00`, run through the same program: **259** differing lines against the table Core. The control is a one-time assertion of `run-sweep.sh`, which fails unless old equals new and the control differs.
- Wall time of `sh run-sweep.sh` (builds plus the three runs in parallel): 95 s.

## Core commit

The sweep and the throughput record were both taken with `src/` and `include/` equal to this commit, the commit that last changed either directory (the throughput record's own `commit` field names a later commit that differs from it only in planning files and the sweep program). Nothing under `src/` or `include/` changes after it, in this phase.

core-commit=135786ec97cb403bc2abfa741753a28a93b195eb

## Throughput comparison (loss rule of decision 2)

Record: `15-THROUGHPUT-AFTER-TABLE.json` (9 samples of 500,000,000 instructions, three workloads, Release, same compiler, interleaved; arm A is the baseline build of commit `b66c819`, arm B is the table Core). Medians of seconds per sample, and the median of per-pair B over A ratios with the minimum and maximum:

| Workload | A median | B median | Pair ratio median (min, max) |
|---|---|---|---|
| diagnostic-branch | 2.270 | 1.129 | 0.496 (0.459, 0.521) |
| interactive-neutral | 2.275 | 1.508 | 0.657 (0.612, 0.676) |
| system-forms | 3.181 | 1.851 | 0.574 (0.422, 0.620) |

The largest A/A pair ratio in the baseline is 1.076 (system-forms). No median ratio is above 1.05, so there is **no measured loss**: the locked plain-switch fallback does not apply, the table stays, and no source or mutant anchor was edited in this task. The table Core ran about 1.5 to 2 times faster than the baseline on these three workloads. This is evidence for the loss trigger only, not the speed comparison (deferred to Phase 18). The 1-minute load average rose from 10.5 to 25.5 during the run (other work on the shared machine), which adds spread but not a direction; the arms alternate within each sample.

## Comparisons on the table Core

| Check | Result |
|---|---|
| Portable check, build-p15-portable | passed, 33 of 33; table check lines printed by the probe |
| Full Release check, build-p15 | passed, 44 of 44, 43 s; the first run failed only the host-driver timing test `test_bounded_child_output_and_deadline_fail_closed` (a deadline test, machine load average above 10) and the identical rerun passed |
| Full sanitizer check, build-p15-san | passed, 44 of 44, 65 s, no sanitizer report |
| 35 mutant results and first failing lines | identical to `15-MUTANT-BASELINE.txt` in the portable, Release and sanitizer runs; the four row mutants are killed in the same groups (neighbours, neighbours, diagnostic, diagnostic) with unchanged first lines |
| Dormant record | `GROUP dormant pass checks=111` |
| Guests | compiled `neutral=1280 pressed=1280 bytes=172` in installed and relocated runs; no recipe edit and no guest rebuild in this plan |
| Vector lane | `PASS: integer_vectors files=48 admitted=14038 excluded=9962 unjudged=0 controls=3/3 rejected` with the Release harness and with the sanitizer harness |
| Ledger | 117 entries; fifth pin element holds the digest and count 117 |
| `include/` against v0.4 | no difference |
| Source size | `wc -l` over `src/*.c`, `src/*.h` and `include/dreamblast/*.h`: 1,519 lines (db_cpu.c 504, dreamblast.c 734, db_internal.h 137, public header 144); below the 1,567 phase warning and the 2,517 limit |
