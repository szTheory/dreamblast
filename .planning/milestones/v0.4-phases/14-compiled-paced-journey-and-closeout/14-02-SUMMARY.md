---
phase: 14-compiled-paced-journey-and-closeout
plan: "02"
subsystem: compiled-guest-timer-interrupt
tags: [sh4, compiled-c, tmu0, interrupt-handler, scene-profile, installed-sdk, relocated-sdk, controls, shld, and-imm]

requires:
  - phase: 13-tmu0-timer-interrupt
    provides: TMU0 count and underflow interrupt acceptance with VBR plus 0x600 entry and RTE return
  - phase: 14-01
    provides: schema 2 tier inventory (34 suites, 27 portable, 7 local), the tier-forced canonical check and the same-commit inventory pin rule
provides:
  - original freestanding C17 guest whose picture advances only inside a TMU0 interrupt handler, with a pinned linker script placing the vector at the image start plus 0x600
  - manual-cited literals for the two encodings the scene Core did not decode (AND #imm,R0 and SHLD Rm,Rn), committed with the suite and a recorded red run before the first Core edit
  - scene-gated decodes of both forms (12 inserted Core lines) and the unregistered paced_state suite (four groups) with its db-paced-state build target
  - tools/paced_guest.py recipe module (build, admit, verify-positive, verify-controls) and the compiled_paced.json admission record with a labelled measured trace
  - installed and relocated SDK consumers (paced-consumer) running the whole journey with an independent tile model, pixel-exact frames, only-in-handler proof, reset replay, isolation, refused-load recovery and canaries
  - six named-reason controls (wrong pixel, unsupported instruction, no tick) per lane
affects: [14-03, 14-04, native paced host lane, check.py binding of the paced image, control ledger, documentation]

plan_head_before: 1a3b34f604878face1efd7491418383ecf430554
plan_head_after: eb5329d6df2ed98ae6628082b4f5e74743acd68e
commits: 5
actuals:
  tokens: 19430
  tasks: 3
  commits: 5

tech-stack:
  added: []
  patterns:
    - "probe first: the final guest image decides which encodings are needed; literals and a red run are committed before the Core edit, proved by commit ancestry"
    - "consumer keeps its own tile-colour model and updates it from the controller word it observes at each completed tick; every pixel of every compared frame is checked"
    - "pixels advance only in handlers is proved with source_revision: every change happens while the busy word is 1 and exactly 256 stores occur per tick"
    - "a no-tick control is a copy of the admitted image with the status word masked; the admitted image is never modified"

key-files:
  created:
    - tests/fixtures/sh4/compiled_paced.c
    - tests/fixtures/sh4/compiled_paced.ld
    - tests/fixtures/sh4/paced_literals.json
    - tests/test_paced_state.c
    - tools/paced_guest.py
    - tests/fixtures/sh4/compiled_paced.json
    - tests/consumer/paced.c
  modified:
    - src/dreamblast.c
    - CMakeLists.txt
    - tests/consumer/CMakeLists.txt
    - tests/test_package.py

key-decisions:
  - "TCOR0 0x100 at /4: the period is 4,112 retired instructions against a measured handler of 1,151 (A released) and 1,153 (A pressed) including the three trampoline instructions, so the period is at least 3.5 times the handler and period plus handler (5,265) stays below the 16,384-instruction wait window"
  - "The probe of the final image lists exactly two undecoded encodings, AND #imm,R0 (0xC9ii) and SHLD Rm,Rn (0x4nmD), so the Core gains two scene-gated arms and 12 inserted lines (323 of the 1,200 bound, 1,317 total lines)"
  - "The wrap is proved by redrawing: tile 0 is green from tick 1 and red from tick 17, so a missing wrap or a missing redraw changes pixels"
  - "paced.c was committed with the recipe (second save point) because the admission record binds its source digest"
  - "The recipe also walks every reachable instruction word of the entry, handler and vector and refuses a call, a link-register save or SLEEP, beyond the plan's disassembly check"

requirements-completed: [PACE-01, QUAL-01]

coverage:
  - id: D1
    description: "Final guest source and pinned linker script compile with the pinned toolchain into a 1,552-byte image with an empty undefined-symbol list, the vector and trampoline at +0x600, a leaf handler ending in rte then nop, and the status word symbol"
    requirement: PACE-01
    verification:
      - kind: integration
        ref: "python3 -I tools/paced_guest.py build --scratch build-phase14 --toolchain build-phase9 (strict admission re-run by installed_consumer and verify-positive)"
        status: pass
    human_judgment: false
  - id: D2
    description: "Probe of the final image lists two undecoded encodings; literals with table and page citations, the suite and a red run were committed before the first Core edit"
    requirement: PACE-01
    verification:
      - kind: unit
        ref: "build-p14/paced-red exit 1 with one FAIL group=literals line; git merge-base --is-ancestor 8a42d80 6be3c08"
        status: pass
    human_judgment: false
  - id: D3
    description: "AND #imm,R0 and SHLD Rm,Rn decode in the scene profile only, with neighbour refusals and unchanged diagnostic refusal"
    requirement: PACE-01
    verification:
      - kind: unit
        ref: "build-p14/db-paced-state (literals 159, neighbours 270, diagnostic 43, slot 20 checks); full check 34 of 34 in Release and sanitizer"
        status: pass
    human_judgment: false
  - id: D4
    description: "Installed and relocated SDK consumers pass the whole paced journey with literal expectations, only-in-handler proof, wrap, reset replay, isolation, refused-load recovery and canaries; measured trace pinned and labelled measured"
    requirement: PACE-01
    verification:
      - kind: integration
        ref: "ctest -R installed_consumer (JOURNEY paced installed and relocated once each); python3 -I tools/paced_guest.py verify-positive --identity-file build-p14/identity-Release.txt"
        status: pass
    human_judgment: false
  - id: D5
    description: "Six named-reason controls (wrong pixel 77, unsupported instruction 75, no tick 74, installed and relocated) with eight cases recorded"
    requirement: QUAL-01
    verification:
      - kind: integration
        ref: "python3 -I tools/paced_guest.py verify-controls (six exact CONTROL lines, PASS: paced_guest_contract installed relocated controls=6/6)"
        status: pass
    human_judgment: false
  - id: D6
    description: "Serial end state: sanitizer check then Release check at 34 suites, Release last, so the retained consumer records carry the Release Core identity"
    requirement: QUAL-01
    verification:
      - kind: integration
        ref: "DREAMBLAST_BUILD_DIR=build-p14-san sh scripts/check.sh (Debug clang sanitizers) then DREAMBLAST_BUILD_DIR=build-p14 sh scripts/check.sh, then verify-positive"
        status: pass
    human_judgment: false
  - id: D7
    description: "Manual table and page citations for the two encodings were read by the author from mirrored copies of the two manuals; no second reader checked them"
    requirement: PACE-01
    verification: []
    human_judgment: true
    rationale: "Citation accuracy cannot be proved by a test; the literals file records the independence limit"

duration: 25min
completed: 2026-11-25
status: complete
---

# Phase 14 Plan 02: Compiled Paced Guest Through the Installed and Relocated SDK Summary

**An original compiled C guest paced by the TMU0 interrupt (a leaf interrupt_handler drawing one 16 by 16 tile per tick) runs through installed and relocated SDK consumers with an independent tile model, pixel-exact frames and a source-revision proof that pixels change only inside the handler, after the Core gained two manual-cited scene decodes (AND #imm,R0 and SHLD Rm,Rn) in 12 inserted lines.**

## Performance

- **Duration:** about 25 min of wall clock, from the plan-start stamp 2026-11-25T01:31:23Z to the end-state evidence at 01:55Z; this file was written after that.
- **Tasks:** 3 of 3 (5 commits: one test commit and four feature commits, plus the docs commit that carries this file)
- **Files:** 11 changed outside the planning directory (7 created, 4 modified), +1,361 and -3 lines against the plan head

## Accomplishments

- **Guest, probe and literals (Task 1):** `tests/fixtures/sh4/compiled_paced.c` is an original freestanding C17 guest: Maple GETCOND initialisation as in the v0.3 interactive guest, VBR at the image start, IPRA level 8, TCOR0 = TCNT0 = 0x100, TCR0 = 0x0020 (UNIE, /4), STR0, then a status word load (`_paced_sr_word`, 0x40000000) and a main loop that only polls Maple into a mailbox. The handler (`interrupt_handler`, `nosave_low_regs`) sets busy first, clears UNF, draws tile (tick & 15) at x = 64 + 16 * tile, y = 64 to 79 (green 0x07E0 when bit 2 of the sampled word is set, red 0xF800 otherwise), stores tick + 1 and clears busy last. A three-instruction trampoline sits in section `.vector.interrupt` under linker asserts in `compiled_paced.ld`. `paced_literals.json` lists the probe result and the two encodings with Table 7.5 p.220 and Table 7.6 p.221 of R01UH0456EJ0702 and a second source.
- **Decodes (Task 2, first save point):** two scene-gated arms beside the TST #imm,R0 family. `tests/test_paced_state.c` (four groups, not registered) was red on the unmodified Core and passes on the new Core without change.
- **Recipe and admission (second save point):** `tools/paced_guest.py` builds in the owned workspace `build-phase14`, admits the exact image (digest equal to the probed final image), symbols, trampoline words, handler literal, status word, empty `nm -u` and a leaf handler ending in rte then nop, and refuses any reachable call, link-register save or SLEEP word.
- **Installed and relocated consumers (third save point, Task 3):** `tests/consumer/paced.c` runs from both SDK lanes inside `installed_consumer` (full tier) and prints one JOURNEY line per lane. The journey covers ticks 1-4 released, A pressed, A released, an input change while a period is incomplete, the wrap at tick 17, one full period single-stepped with the frame copied after every step, reset replay, two-instance isolation, refused loads and canaries.
- **Controls and end state:** six named-reason controls pass; the plan ends with the sanitizer check followed by the Release check, then `verify-positive` on the Release identity.

## Task Commits

1. **Task 1: guest, linker script, probe, literals, unregistered suite and red run** - `8a42d80` (test)
2. **Task 2 save point (a): the two decodes and the db-paced-state target** - `6be3c08` (feat; first Core commit of the plan)
3. **Task 2 save point (b): recipe, admission record and first-tick consumer** - `0a47988` (feat)
4. **Task 2 save point (c): paced-consumer target, package test pair, manifest argument** - `b4a3200` (feat)
5. **Task 3: full journey, measured trace, six controls** - `eb5329d` (feat)

**Plan metadata:** the docs commit that carries this file, STATE.md and ROADMAP.md.

## Files Created/Modified

- `tests/fixtures/sh4/compiled_paced.c`, `compiled_paced.ld` - the guest and its pinned layout
- `tests/fixtures/sh4/paced_literals.json` - probe record, two encodings with citations, trampoline words, model rows, red run, independence limit
- `tests/test_paced_state.c` - literals, neighbours, diagnostic and slot groups (159, 270, 43 and 20 checks)
- `src/dreamblast.c` - AND #imm,R0 and SHLD Rm,Rn in the scene profile (12 lines)
- `tools/paced_guest.py`, `tests/fixtures/sh4/compiled_paced.json` - recipe, admission record and measured trace
- `tests/consumer/paced.c`, `tests/consumer/CMakeLists.txt`, `tests/test_package.py`, `CMakeLists.txt` - consumer, its build, the optional third manifest pair and `DREAMBLAST_PACED_MANIFEST`

## Decisions Made

See key-decisions. The handler is a leaf with no register saves because entry exchanges R0-R7 into bank 1 and the compiled handler uses only R0-R7; the SHLD arm copies the amount before writing so Rn = Rm behaves as the description reads; the no-tick control masks interrupts through the data word rather than editing code so the admitted image stays untouched.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] tests/consumer/paced.c committed at the second save point**
- **Found during:** Task 2 (save point b)
- **Issue:** the admission record binds the source digest of `tests/consumer/paced.c`, so `build` and `admit` fail without the file; the plan lists the file under the third save point.
- **Fix:** a first-tick version of the consumer was written and committed with the recipe; the third save point added the consumer build, the package test and the manifest argument; Task 3 replaced the consumer body and refreshed the record.
- **Files modified:** tests/consumer/paced.c
- **Committed in:** `0a47988`

**2. [Rule 1 - Bug] wrong-pixel control did not reach the first tick**
- **Found during:** Task 3, first `verify-controls` run (`harness_error: paced negative reason`)
- **Issue:** the journey draft passed `wrong = 0` into the first `settle` call, so the retained consumer exited 0 in wrong-pixel mode.
- **Fix:** `settle` takes the control flag and the first tick passes it; the guest source and image digest did not change; the record was refreshed and the guest rebuilt.
- **Files modified:** tests/consumer/paced.c, tests/fixtures/sh4/compiled_paced.json
- **Verification:** six exact CONTROL lines; four scratch guest mutants (main-loop write, wrong wrap mask, swapped colours, busy cleared first) each stop the consumer with a semantic mismatch
- **Committed in:** `eb5329d`

**3. [Plan wording] JOURNEY line text**
- The package test line was made generic (timer-paced guest ticks drawn and compared pixel by pixel through the public SDK) before the third save point, because at that point the consumer compared two ticks only; the full check was re-run on the exact tree before the commit. Task 3 did not need to touch the file.
- **Committed in:** `b4a3200`

**4. [Plan wording] ctest summary**
- CMake 4.4.3 prints `100% tests passed out of N`; the plan's phrase `0 tests failed out of N` never appears. Per-test Passed lines and exit 0 were used, as in the previous plan.

**Total deviations:** 2 auto-fixed (1 blocking, 1 bug) and 2 wording notes. **Impact:** none on outcomes; the bug was found by the control it belongs to before commit.

## Issues Encountered

- To cite table pages the author fetched the two public manuals (the SH7750 hardware manual and the SH-4 CPU Core Architecture mirror) into the session scratch directory outside the repository; both files matched the SHA-256 prefixes recorded in the research (eb4fc675 and be2774d9). Nothing from them is committed except short cited statements in the literals file. Chapter 7 of the primary manual has only instruction tables, so the zero-extension, the five-bit amount and the shift-by-32 rule come from the second source's description; both documents' tables print Rn where the SHLD description says Rm, recorded as a reading note.
- The first process-scoped background launch returned before its inner command finished; the log was read after the process ended.

## User Setup Required

None - no external service configuration required. A fresh checkout in the full tier must run `python3 -I tools/paced_guest.py build --scratch build-phase14 --toolchain build-phase9 --timeout 60` before the full check, like the other retained guests; the portable tier needs nothing.

## Execution evidence

Environment: AppleClang 21.0.0.21000101, arm64 Darwin, CMake 4.4.3, Python 3.14.4, sh-elf-gcc 16.2.0 (pinned toolchain in `build-phase9`), branch `gsd/phase-14-compiled-paced-journey-and-closeout`, build directories `build-p14` (Release) and `build-p14-san` (Debug, clang, AddressSanitizer and UndefinedBehaviorSanitizer). Host load average was 11 to 16 during every measurement, so durations are indicative only and nothing inside roughly 20 percent is claimed.

**Probe record.** Image 1,552 bytes (0x610), SHA-256 33108bf5d4f32ec16fe8f90b62152f21c981fa1285f117196b84960a51afc64d, entry 0x8C010000, handler 0x8C0100C4, vector 0x8C010600, status word symbol at 0x8C010134, `nm -u` empty, BSS empty. Flow analysis from the entry, the handler and the vector collected 99 executed words (77 distinct); each was run alone on the unmodified Core. Undecoded encodings: **and-imm-r0** (`0xC90F` at 0x8C0100E2) and **shld** (`0x403D` at 0x8C0100E8). Two more words refused in isolation (`rte`, `ldc r1,sr`) are decoded forms refused only by an operand condition. The handler ends `rte` then `nop` and contains no jsr, bsr or `sts.l pr`.

**Red run (before the Core edit).** The image on the unmodified Core stops `DB_STOP_UNSUPPORTED_OPCODE` at pc 0x8C0100E2, opcode 0xC90F, after 4,173 retired instructions. The suite compiled ad hoc exits 1:

```
FAIL group=literals reason=stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C01000A opcode=0xC900
```

**Fail-first per group (unmodified Core).**

| Group | Result before | After the decodes |
|---|---|---|
| literals | red: first row stops DB_STOP_UNSUPPORTED_OPCODE (pc 0x8C01000A, opcode 0xC900) | pass, 159 checks |
| neighbours | red: first anchor row stops at the AND #imm,R0 word (pc 0x8C010000) | pass, 270 checks |
| diagnostic | green by design: pins the diagnostic-profile refusal that must survive the decode | pass, 43 checks |
| slot | red: first listed word in the BRA delay slot stops (pc 0x8C010006, opcode 0xC90F) | pass, 20 checks |

Scene-gate removal and neighbour-widening mutants of the new arms belong to the later mutation lane; only the four scratch guest mutants above were run here (all stopped by the consumer).

**Commit ancestry.** Literals commit `8a42d80` is an ancestor of the first Core commit `6be3c08`.

**Measured handler and timer.** Handler length 1,151 retired instructions with A released and 1,153 with A pressed, trampoline included (three instructions; entry consumes none), taken by single-stepping on the final Core. First entry at retired 4,155; entries 4,112 apart (a boundary falling between a branch and its slot is accepted one instruction later, so one pressed entry was 4,113 after the first). Longest run of steps with the busy word set (`handler_max`): 1,145. TCOR0 0x100 at /4: period 16 * (0x100 + 1) = 4,112; 2 * 1,145 = 2,290 <= 4,112; 4,112 + 1,145 = 5,257 < 16,384.

**Measured trace (pinned, labelled measured, not an oracle).** Ticks [1, 4, 7, 9, 17] completed at retired [5304, 17640, 29978, 38202, 71099]; tick 1 completes at retired 5,304 and tick 4 exactly three periods later; ticks 5 to 7 (red) finish two instructions later than green ones. The whole journey runs in about 4 s inside `installed_consumer` (3.9 s per ctest run, both lanes).

**Core size.** Insertions over `src/` and the header against f7c0729: **323** of the 1,200 bound (311 before this plan, +12). Total lines: `src/dreamblast.c` 1,173 plus the header 144 = **1,317**. `git diff --exit-code` printed nothing for the f7c0729 set, the 4a182c2 set, the 14-01 resync-row files and the 48dc07f set.

**Benchmark before the first Core edit** (`tools/measure.py`, Release, 10 samples, diagnostic profile, load average 12.5 to 13.0): chunk 1,000,000 median 0.010313 s per process (96.96 million retired instructions per host second); chunk 1,000 median 0.009818 s (101.86 million per host second). The after run is part of the later plan. The new arms are in the scene profile only and do not touch the diagnostic path measured here.

**Canonical check timings (all exit 0, `PASS: fresh executed evidence validated`, tier full, 34 of 34 suites):**

| Run | Configuration | Total | Stages (seconds) |
|---|---|---|---|
| baseline before any edit | Release | tests 25.1 | not retained |
| after the Core decodes | Release | tests 19.5 | not retained |
| after the consumer wiring (final tree of the third save point) | Release | tests 23.2 | not retained |
| end state, first | Debug clang sanitizers | **41.6** | configure 0.4, build 1.5, tests 39.5 |
| end state, second (finished last) | Release | **27.8** | configure 0.5, build 0.5, tests 26.4 |

Sanitizer then Release, serially; the Release check finished last (monotonic stamp compared), so the retained consumer records carry the Release Core identity; `verify-positive` then passed on `build-p14/identity-Release.txt`, and `verify-controls` was re-run from the same state.

**Controls (installed and relocated, observed reasons).** wrong pixel: exit 77, `semantic_mismatch: line 41 ...` (the pixel comparison); unsupported: exit 75, `unsupported_instruction pc=8c010000 opcode=ffff`; no tick: exit 74, `missing_output: no completed tick within 16384 instructions` (image copy with the status word 0x400000F0, interrupt mask 15). `paced-controls.json` records eight cases (two positives with reports and core identity, six expected failures).

**Gate G14 verdict: met.** Installed and relocated paced consumers are green on the Release identity, the six controls are green, and the Core is within bound (323 inserted lines of 1,200). Native work may start in the next plan.

**Identifier gate.** No decision, finding, requirement or planning-directory identifier and no home-directory path in the eleven public files of this plan.

## Remaining limits

- The literals are author-derived from one manual with a second reading of a mirrored copy of a second document; no hardware, third-party emulator or independent author is involved, and the page numbers were read from those copies by the author. The time model is synthetic (retired instructions), not a hardware timing claim.
- The paced image is not yet bound into the canonical check's guest evidence and its controls are not registered as a suite or ledgered; `paced_state` and the contract are run directly here. They are registered in the next plan, and the admission, provenance, mutation-lane and cross-assembly suites follow in the one after.
- Only macOS arm64 was exercised. The full tier needs the retained `build-phase14` workspace built first; a missing workspace fails `installed_consumer`, like the other retained guests.
- The consumer waits by single-stepping (at most 16,384 instructions per tick); the native host's per-frame instruction advance is not exercised here.

## Next Phase Readiness

- Native paced lane work may start: the mailbox protocol (tick 0x8C030000, sampled 0x8C030004, busy 0x8C030008 cleared last), image size 1,552 bytes and digest are fixed.
- Registration step for the next plan: add `paced_state` (portable) and `paced_guest_contract` (local) to `tests/required-suites.json`, one tier array, the hard-coded sets in `tests/test_scene_qualification.py` and the suite-count sentences in the same commit (inventory 34 to 36).

## Known Stubs

None. No placeholder data, skipped tests or unrun checks in the files of this plan.

## Threat Flags

None. The only new write path is `build-phase14/controls/no-tick.bin`, inside the owned, symlink-checked workspace, written through a temporary file and an atomic replace; no network, endpoint or auth surface was added to committed code. The planned mitigations hold: strict admission is re-run by every consumer path, the new decodes are scene-gated with neighbour and diagnostic checks, waits are bounded, and the identifier gate passes.

## Self-Check: PASSED

All seven created files exist, the five task commits (`8a42d80`, `6be3c08`, `0a47988`, `b4a3200`, `eb5329d`) are ancestors of HEAD, `check evaluation-scope --plan 14-02 --commits-only` resolved with commits on this branch, the measured commit count is 5, and the sanitizer then Release checks, `verify-positive` and `verify-controls` passed from the recorded end state.
