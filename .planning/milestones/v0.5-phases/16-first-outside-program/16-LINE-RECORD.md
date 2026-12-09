# Phase 16 closing record

This record measures the closing tree after the installed and relocated consumer
was added. The four counted Core files are `src/db_cpu.c`, `src/dreamblast.c`,
`src/db_internal.h`, and `include/dreamblast/dreamblast.h`.

## Core lines and limits

The phase opened at 1,519 Core lines. Counts below are the recorded closing
total after each plan; plans that did not touch Core show a zero delta.

| Plan | Core lines | Delta |
|---|---:|---:|
| 16-01 | 1,519 | 0 |
| 16-02 | 1,519 | 0 |
| 16-03 | 1,519 | 0 |
| 16-04 | 1,519 | 0 |
| 16-05 | 1,558 | +39 |
| 16-06 | 1,588 | +30 |
| 16-07 | 1,682 | +94 |
| 16-08 | 1,770 | +88 |
| 16-09 | 1,770 | 0 |
| 16-10 | 1,770 | 0 |
| 16-11 | 1,770 | 0 |

The final total is 251 lines above the phase start. It is 149 below the 1,919
soft cap, 197 below the 1,967 warning, and 747 below the 2,517 hard limit. The
soft cap, warning and hard limit were not exceeded.

## Vectors, suites and controls

The local vector lane covers 63 forms: 21,041 admitted and 10,459 excluded
vectors, 31,500 total, with zero unjudged forms. The final required-suite
inventory is 50 suites: 36 portable and 14 local-toolchain.

The control ledger has 232 entries. Its Phase 16 pin chain by entry count is
135, 150, 164, 166, 176, 197, 209, 213, 224 and 232. The final pin is
`405beb2d060ca70129101eea96a43349cd3892a285797351d122fc169451f8ab`.

The native-host evidence that hashes the macOS host source is stale after the
API revision change. It was not refreshed for this phase closeout.

## Remaining limits

The program profile uses instant transmit as a project declaration. Its exact
register accept sets are narrow project rules taken from the Phase 16 gate, not
a general serial-device model. The installed consumer evidence covers one
unmodified program and its greeting. BIOS and loader state, syscalls,
interrupts, timers, caches, P2 stores and register loads, receive, timing, FIFO
behavior and flow control, FPU, MMU, video, audio, input, media and cycle
accounting remain unsupported here.

## Phase success criteria and evidence

| Roadmap criterion | Suite evidence |
|---|---|
| Fetch, assemble and admit the pinned unmodified source without tracking downloaded or built content | `outside_program_contract`: `PASS: outside_program_contract controls=13/13 rejected`; `outside_program_admission`: `PASS: outside_program_admission source_bytes=3365 text_bytes=448 rebuilt=1 tracked_copies=0` |
| Installed and relocated SDK consumers receive identical greeting output through split runs, reset and two instances | `outside_program_consumers`: both `JOURNEY outside ...` lines, five distinct `CONTROL consumer-... rejected` lines, and its final `PASS:` line |
| Returning to the sentinel produces a documented stop | `outside_program_run`: `PASS: outside_program_run bytes=15 retired=326 bit_rate=26 stop=program-return`; `outside_program_consumers` also checks the return stop after the final run budget |
| Only the admitted register effects and alias are accepted, old profiles retain their behavior, and wrong output/boot controls fail | `serial_capture`: `PASS: serial_capture transmit capture, the program profile, its exit stop and its refusals hold through the public API`; `serial_mutation_lane`: `MUTANT boot-pr-wrong killed by group boot`; `outside_program_run`: `CONTROL wrong_profile rejected`, `CONTROL wrong_final_register rejected`, and `CONTROL return_alone rejected` |
| Added instruction forms are judged or recorded as exclusions, with the Core line total against its limit | `integer_vectors`: `PASS: integer_vectors files=63 admitted=21041 excluded=10459 unjudged=0 controls=3/3 rejected`; the line table above records every phase plan and the 2,517-line limit |

## Closing verification

Task 1 focused checks passed: `installed_consumer` and
`outside_program_consumers`; the latter's eight required ledger lines appeared
once each. The missing-image control was also checked by temporarily hiding the
fetched program directory; the suite failed with the named `missing-image`
reason and the directory was restored. The portable check passed all 36 suites
and reported fresh executed evidence. The closing sequence passed serially on
the committed feature tree:

- `DREAMBLAST_BUILD_DIR=build-p16 sh scripts/check.sh`: all 50 suites passed;
  fresh executed evidence validated.
- `DREAMBLAST_BUILD_DIR=build-p16-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON`:
  all 50 suites passed with no sanitizer report; fresh executed evidence
  validated.
- `DREAMBLAST_BUILD_DIR=build-p16 sh scripts/check-vectors.sh`: 63 files,
  21,041 admitted, 10,459 excluded, zero unjudged, and 3/3 controls rejected.
  The corpus already existed (`fetched=0`, `kept=167`).
- The required admission suite reports `rebuilt=1` after assembling into its
  automatically removed temporary directory and comparing with the retained
  448-byte image; it did not replace the retained guest artifact.
- `git ls-files` returned no files under `build-outside-program`, `build-vectors`,
  `build-p16`, `build-p16-san` or `build-p16-portable`.

The planned clean-working-tree predicate is not met because the shared checkout
already had `.planning/config.json` and `.planning/STATE.md` modified before
this plan started. Those edits were preserved; after removing the plan's
temporary commit ledger, no plan-owned working-tree change remains. The
config edit changes the user's runtime and standard effort preferences. STATE
contains the resume workflow's session continuity and is updated through the
required GSD closeout handlers without removing that continuity.
