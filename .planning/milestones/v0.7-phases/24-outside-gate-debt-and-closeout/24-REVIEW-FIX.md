---
phase: 24-outside-gate-debt-and-closeout
fixed_at: 2026-12-05T00:00:00Z
review_path: .planning/phases/24-outside-gate-debt-and-closeout/24-REVIEW.md
iteration: 1
findings_in_scope: 14
fixed: 12
skipped: 2
status: partial
---

# Phase 24: Code Review Fix Report

**Fixed at:** 2026-12-05
**Source review:** 24-REVIEW.md
**Iteration:** 1

**Summary:**
- Findings in scope: 14 (8 warnings, 6 info)
- Fixed: 12 (WR-01 to WR-08 in tests and docs only, IN-01 to IN-04 in part)
- Declined: 2 (IN-05, IN-06 need Core edits); parts declined inside fixed findings are listed per finding
- Core frozen: `git diff --quiet 618f5d4 -- src include` holds; Core total stays 3,003 (`test_core_bound.py` PASS); no limit raised; no float-touching change; no new mutant row (13 outside rows, 45 of 45 total unchanged).

## Fixed Issues

### WR-01: video profile data alias undeclared and inconsistent across forms

**Status:** fixed (tests and docs only); Core part deferred to the project owner
**Files modified:** `tests/test_holly_state.c`, `tests/fixtures/sh4/outside_video_literals.json`, `README.md`, `docs/verification.md`
**Commit:** d42eeee (alias test pins and alias rows), f4fcf33 (video rule table), ba5179e (re-review wording)
**Applied fix:** New cases `alias-data-postinc-long` (MOV.L @Rm+ reads RAM through the alias), `alias-data-postinc-byte`, `alias-data-ldc-l`, `alias-data-stc-l`, `alias-data-fmov` (load and store) pin the forms that use the alias. `alias-data-load-long` (MOV.L @Rm,Rn at the same address faults with LOAD_FAULT) and `alias-data-store-long` (MOV.L Rm,@Rn faults with STORE_FAULT and RAM unchanged) pin the older arms. TAS.B is not admitted in the video profile, so it stops unsupported (covered by the unlisted-word cases). Each expectation comes from reading the code path named in the case comment (`load_access`, `store_access`, `execute_fmov` call `alias_view`; `DB_OP_LOAD` and `DB_OP_STORE` do not) plus the image's data bytes, not from copying a Core run. The cases run last in the outside group, so every retained mutant keeps its named killing case (the lane first stopped on `outside-alias-program-only` being killed by a new case, and the order was changed, not the mutant table). The README and verification alias rows (program profile), the video rule table and the literals note now say precisely which forms use the data alias. Test comment corrected.
**Deferred:** The header comment in `src/db_internal.h` ("Instruction fetch and PC-relative reads use it") still understates the rule, and making the forms consistent (for example `alias_view_fetch()` for fetch and literals only) needs a Core change. Owner: project owner. Trigger: the next Core change that touches `alias_view`. Until then the split is a pinned declared behaviour, not a hardware claim.

### WR-02: only one unlisted row tested; no check that video_rows equals the recorded list

**Status:** fixed (tests only)
**Files modified:** `tests/test_outside_video.py`, `tests/test_holly_state.c`
**Commit:** 9478d5d (sweep), d42eeee (runtime unlisted words)
**Applied fix:** `group_literals` now parses `db_rows` and `video_rows` from `src/db_cpu.c`, decodes all 65,536 words the way `db_decode_init` builds the video index (a scene row, or a program row on the video list) and compares the result with the scene rows plus the 22 recorded pairs. It also requires each recorded pair to be exactly one program row. Controls: a 23rd listed row (DIV1), a dropped row and a record pair that is no row each fail. The sweep reads the tables, not a running machine; a runtime sweep would reinitialise 16 MiB of RAM and 8 MiB of VRAM per word. The Holly state suite adds `unlisted-word` runtime refusals for eight program-only words (DIV1, XOR, MULS.W, TAS.B, MOV.W @Rm+, MOV.L @(disp,Rm), MOV.B R0,@(disp,Rn), LDS.L @Rm+,PR). This also covers IN-06's test-side half.

### WR-03: read_bus fallthrough guard and cable word store refusal untested by name

**Status:** fixed (tests only); Core hardening declined
**Files modified:** `tests/test_holly_state.c`, `docs/verification.md`
**Commit:** b84d2a5
**Applied fix:** Eight `sequence-load-reset-N` cases (a load of each sequence word from reset stops with LOAD_FAULT; expectation from the declared rule "loads never" in the comment above `seq_words`, and resolve order puts SEQ first) and two cable cases (`cable-word-store-vga-bits`, `cable-word-store-after-long`) beside the existing `sequence-load-of-a-word` and `cable-word-store`. No mutant added (constraint).
**Declined:** Making the `read_bus` byte path reachable only for RAM, VRAM and AICA sound needs a Core change; accepted with reason: the Core is frozen, every current kind is handled, and a missing `read_refused` term is caught by the new cases as a stop or a sanitizer report. Owner: project owner; trigger: the next Core change touching `read_bus` or a new memory kind.

### WR-04: image and recipe pins never enforced

**Status:** fixed
**Files modified:** `tools/outside_video.py`, `tests/test_outside_video.py`
**Commit:** 730d583
**Applied fix:** `build` refuses `host image differs from its pin` when the image length or SHA-256 differs from the record, and refuses when `VECTOR`, `STUB`, `FONT` or the computed code address differ from the recipe fields (`pin_problems`, also checked without a toolchain by the portable suite with negative controls). Verified against the real toolchain: the run passes with the same VRAM digest (`27c12cd447c7...`), so the pins are consistent.

### WR-05: weaker input and path checks than the sibling

**Status:** fixed
**Files modified:** `tools/outside_video.py`
**Commit:** 730d583, ba5179e
**Applied fix:** The destination goes through `outside.safe_dest` and must be outside the repository or ignored by it (resolved before the check). Local files are read through `read_capped` (regular file, no link following, byte cap). `install` without `--from` prints `NOT RUN` instead of a TypeError; `OSError` ends as `NOT RUN`; part files are removed in a `finally`. The docstring now describes what is enforced. Behaviour change: a destination inside the repository that is not ignored is refused.

### WR-06: fixed work-file names race between build directories

**Status:** fixed
**Files modified:** `tools/outside_video.py`
**Commit:** 730d583
**Applied fix:** `build` and `run` work in `tempfile.TemporaryDirectory(prefix='.build-')` under `<dest>/work`, as the sibling does; only the verified source stays in the destination.

### WR-07: video rules called declared but not published

**Status:** fixed (docs)
**Files modified:** `docs/verification.md`, `README.md`
**Commit:** f4fcf33, d42eeee
**Applied fix:** New table "Declared video-profile rules" with the exact tuples: cable long and word addresses, values and refusals, cache control value and alias condition, the eight ordered sequence stores with values and the two conditions, PREF, the 22 admitted forms, the alias split and the exit rule. The README points to it. The program-profile alias rows are corrected as described under WR-01.

### WR-08: sanitizer cost sentence

**Status:** fixed
**Files modified:** `docs/verification.md`
**Commit:** f4fcf33
**Applied fix:** "... summed 114.415 seconds; the whole run, including configure, build, inventory and evidence, took 283.374 seconds."

### IN-01: Linux sentence

**Status:** fixed
**Files modified:** `README.md`, `docs/verification.md`
**Commit:** f4fcf33
**Applied fix:** "No Linux run is claimed for this state; a Linux run, when recorded, covers the portable tier only" in the three places that used the definite article. No Linux pass is claimed; run 1 was unavailable.

### IN-02: register-writes sentence

**Status:** fixed
**Files modified:** `docs/verification.md`
**Commit:** f4fcf33
**Applied fix:** "the hardware meaning of its register writes is a research observation, and only the declared acceptance rules below are tested."

### IN-03: runner indexes stop_names without a bound

**Status:** fixed
**Files modified:** `tools/outside_video_run.c`
**Commit:** 2e60331
**Applied fix:** `_Static_assert` ties `stop_names` to `DB_STOP_SERIAL_FULL + 1` and a `stop_name()` lookup prints `unknown` for a code outside it. The runner compiles without warnings under `-Wall -Wextra -Wpedantic` and the real run passes.

### IN-04: small test and model looseness

**Status:** fixed (cheap items); heuristic item declined
**Files modified:** `tools/outside_video_model.py`, `tests/test_outside_video.py`
**Commit:** 03d9400
**Applied fix:** The model raises when a glyph pixel would land past the buffer end; the portable suite prints the group count from the list it ran (still 6); the record's page phrases must equal the page check's phrases. 
**Declined:** The model-independence check stays a heuristic over imports and names. An indirect load is not detected. Reason: a stronger check needs a design the review did not require; the model is also exercised against the recorded digest, which it cannot match without computing it.

## Skipped Issues

### IN-05: video profile unsupported string does not name the declared rules

**File:** `src/dreamblast.c:290`
**Reason:** declined: needs a Core edit and the Core is frozen. Owner: project owner; trigger: the next Core change. The rules are published in the verification guide instead (WR-07).
**Original issue:** The program profile lists its declared rules in the unsupported string; the video profile does not name the cable, sequence and alias rules.

### IN-06: video_rows entries not validated against db_rows

**File:** `src/db_cpu.c:619-623`
**Reason:** declined for the Core side (a runtime validation in `db_decode_init` needs a Core edit). The test-side half is done under WR-02: each recorded pair must be exactly one program row and the video list must equal the record, so a wrong pair now fails the portable suite.
**Original issue:** A wrong pair in `video_rows` silently matches nothing.

## Checks run

All in the shared checkout, serially, in the background, after the final fix commit unless noted. The orchestrator runs the full Release and sanitizer table.

| Check | Result |
|---|---|
| Holly state suite (all 22 groups) built with ASan and UBSan, `-fno-sanitize-recover=all` | PASS; `GROUP outside pass checks=1337` (was 879) |
| `tests/test_holly_mutation_lane.py` (full lane, after the data alias cases were moved last) | PASS: killed 45/45, self-controls 8/8, baseline pass |
| `tests/test_outside_video.py` | PASS: groups=6 controls=6/6 rejected |
| `tests/test_holly_metadata.py` | PASS |
| `tests/test_core_bound.py` | PASS: lines=3003 stop=3500 warn=3150 |
| `tests/test_evidence_contract.py` | PASS: ledger-controls 16/16, public-controls 4/4, public files clean |
| `tools/outside_video.py run` (real pinned toolchain, runner built from the current Core) | PASS: exit=fetch-fault pc=0, VRAM `27c12cd447c7...`, reset equal, controls 2/2 rejected |
| `git diff --quiet 618f5d4 -- src include` | holds (Core unchanged) |

The two verification-environment facts: the Holly suite and the runner were built by hand with the system compiler (the build header from an existing local build tree), not through ctest, and the checks above ran in the main checkout, not in an isolated worktree. The final-ref table is the orchestrator's.

## Count changes

- Outside group checks 879 to 1,337 (public sentence in `docs/verification.md` updated, one place).
- Groups (22), suites (73: 52 portable, 21 local-toolchain), mutants (13 outside, 45 total), controls (6 model, 16 ledger) unchanged. No suite, mutant row, required-control or required-suite entry was added, so the ledger pin, `tests/required-controls.json`, `tests/required-suites.json` and the tier contract needed no edit.

## Scoped re-review

Judged only the fix range `31e6db7..HEAD` (nine commits, no `.planning` files), read as a diff, adversarially.

**Checked and held:**
- No pin weakened: no existing case, mutant row, expected value or anchor was changed or removed; cases were only added, and the one reordering made new cases run last so the named killing case of each mutant is still first. The lane confirmed 45 of 45.
- Independence of the new expectations: each alias and sequence expectation is derived from named code paths, the declared "loads never" rule or the image's data bytes (80 7F 00 00 read little-endian as 0x00007F80), typed as literals. The first run of the new cases passed without adjustment except for one wrong fault address in my own test, which I corrected from the program's own store address.
- Core-visible behaviour: none changed (`git diff 618f5d4 -- src include` is empty). The runner change is under `tools/`.
- Anchors: the 13 outside mutant anchors are in the Core and were not touched; the header anchor for the Holly metadata list is unchanged.
- Docs against code: the alias rows, the video rule table and the sentence counts were compared with the code paths and the case list. The outside group count appears once in the public text and matches the printed 1,337.
- Public text: no private path, planning id, requirement id, credential or frame-rate figure was added; the evidence contract's public-file scan is clean.

**New issues found and fixed in the range:**
1. The first ordering of the new alias cases made `outside-alias-program-only` die on a new case instead of `alias-fetch`; the lane reported a lane error. Fixed by running the data alias cases last (965bb19), not by editing the mutant table. The count dropped by one check when the call became a return value, so the public sentence was corrected in the same commit (1,338 to 1,337).
2. `checked_dest` compared an unresolved destination with the repository root, so a path through a symlinked parent could skip the ignore check. Fixed by resolving first (ba5179e).
3. A test comment said "below" for code that sits above, and the neighbour row of the cable table claimed more than the load-only case pins. Both corrected (ba5179e).

**Residual, stated honestly:**
- The 65,536-word sweep checks the tables as written in the Core source, not a running machine; runtime refusals are pinned for eight unlisted words only. A bug in `db_decode_init` itself would not be seen by the sweep.
- The alias split is now a pinned and documented behaviour that the Core header still describes more narrowly; that contradiction is visible only in `src/db_internal.h` until a Core change.
- `read_capped` and `checked_dest` change what `tools/outside_video.py` accepts (links and unignored in-repo destinations are refused); the CTest route uses the ignored default destination and was exercised by the real run.

---

_Fixed: 2026-12-05_
_Fixer: Claude (gsd-code-fixer)_
_Iteration: 1_
