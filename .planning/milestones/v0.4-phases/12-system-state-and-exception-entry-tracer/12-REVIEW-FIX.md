---
phase: 12-system-state-and-exception-entry-tracer
fixed_at: 2026-11-24T00:27:47Z
review_path: .planning/phases/12-system-state-and-exception-entry-tracer/12-REVIEW.md
iteration: 1
findings_in_scope: 9
fixed: 9
skipped: 0
status: all_fixed
---

# Phase 12: Code Review Fix Report

**Fixed at:** 2026-11-24T00:27:47Z
**Source review:** `.planning/phases/12-system-state-and-exception-entry-tracer/12-REVIEW.md`
**Iteration:** 1

**Summary:**
- Findings in scope: 9 (WR-01 to WR-07, IN-08, IN-09)
- Fixed: 9
- Skipped: 0
- Out of scope, untouched: IN-01 to IN-07

Status `all_fixed` is the workflow's spelling of "fixed". Every fix is test-only or fixture-only.
`src/dreamblast.c` and `include/dreamblast/dreamblast.h` are unchanged, so the Core budget is
unchanged: 1,033 lines in `src/dreamblast.c` plus 144 in the header, 1,177 of the 1,200-line bound
(23 remaining). `git diff --numstat f7c0729 -- src include` still reports `183 9 src/dreamblast.c`,
the same as before the fixes. API revision 5 and the public header are untouched.

## Fixed Issues

None of the findings is a logic error in code under test; each is a test or gate gap, so none is
marked "requires human verification". The test-gap fixes are proved by re-applying the review's
mutation to a scratch copy of the Core (outside the repo) and confirming the suite now fails.

### WR-01: an SR write that leaves RB unchanged is never checked to leave R0-R7 alone

**Files modified:** `tests/test_system_state.c`, `tests/fixtures/sh4/system.json`, `tests/test_system_metadata.py`
**Commit:** f0fc28b
**Applied fix:** A new suite-only guest (`suite_system_bankkeep_words`) puts markers that differ at
every index into both banks and stores R0, R3 and R7 (all eight for the first step) after
`LDC Rm,SR` 0 to 0, 1 to 1, `LDC.L @Rm+,SR` 1 to 1, a TRAPA taken with RB already 1, an RTE with
SSR.RB=1 from RB=1, then 1 to 0 and 0 to 1. Expected values are literals derived from the guest
listing. The review's `swap-always` mutant (`if (1)` in `set_sr`) is now killed by `system_state`
(it survived before). The guest also joins the split sweep.

### WR-02: T is never shown to live only in `state.t`, and TRAPA entry's effect on T is never observed

**Files modified:** `tests/test_system_state.c`, `tests/fixtures/sh4/system.json`, `tests/fixtures/sh4/system_literals.json`, `tests/test_system_metadata.py`
**Commit:** c48c571 (shared with WR-03, one guest covers both)
**Applied fix:** A new guest (`suite_system_tflag_words`) loads SR with T=1, clears T with
`TST #0xFF,R0` (R0 nonzero) and requires `STC SR` to read T=0, so a stale T bit in the stored SR is
caught. It then takes a TRAPA with T=1 whose handler reads SR and must see 0x700000F1, and checks
that RTE restores T=1. Expected values are new kind-D literals (`tflag-sr-t1`, `tflag-sr-t0`,
`tflag-entry-sr-t1`) derived from the manual's TRAPA entry text. The review's `set-sr-keeps-t-bit`
and `trapa-clears-t` mutants are now killed (both survived before).

### WR-03: TRAPA immediates at or above 0x80 are never exercised

**Files modified:** same as WR-02
**Commit:** c48c571
**Applied fix:** The same guest takes TRAPA #0x80 and #0xFF; the handler reads TRA through the P4
window and the expected values are 0x200 and 0x3FC (`tflag-tra-80`, `tflag-tra-ff`, derived from
`tra-from-imm`; #0x2A gives 0xA8). The `trapa-imm-sext` and `trapa-imm-7bit` mutants are now killed
(both survived before).

### WR-04: the new `.L` and post-increment forms have untested alignment, bus-fault and fault-address paths

**Files modified:** `tests/test_system_state.c`, `tests/test_system_probe.c`, `tests/fixtures/sh4/system.json`, `tests/test_system_metadata.py`
**Commit:** 611ed53
**Applied fix:** Twelve non-zero-address refusal rows for `LDC.L @R1+,SR`, `STC.L SR/VBR,@-R1` and
`MOV.L @R1+,R2`: unaligned RAM, a hole in the Maple window, a hole in the AICA register window,
unaligned AICA sound RAM, a Maple hole as an `STC.L` target, and two `STC.L` stores that the Maple
MDST and an AICA register reject (the `write_bus` failure branch of `store32`). Each row must leave
the pointer register, pc, state and RAM unchanged (`stable_fault`). Four of the rows were also added
to the same-source probe for whole-struct atomicity. They are a separate table, not additions to
the P4 matrix, because the matrix is tied to a baseline printed by the unmodified Core, which has
no decoder for these forms. The review's six surviving mutants (`load32-skip-align`,
`store32-skip-align`, `fault-stop-maple`, `fault-stop-aica`, `fault-address-wrong-load32`,
`store32-write-fault-address`) are all killed now.

### WR-05: legal system forms in a delay slot are never run, so an over-broad slot predicate would pass

**Files modified:** `tests/test_system_state.c`, `tests/fixtures/sh4/system.json`, `tests/test_system_metadata.py`
**Commit:** 3765c43
**Applied fix:** A legal-slot guest runs ten forms in the slot of BRA, JMP and RTE (thirty
combinations): `LDC Rm` and `LDC.L @Rm+` into VBR, SSR and SPC, `STC.L SR,@-Rn`, `STC SGR,Rn`,
`MOV.L @Rm+,Rn` and `STC SR,Rn`. In each the slot must retire, change its register or memory word
as the manual says (SSR keeps only the SR mask bits), and the branch must complete to its target
(for RTE, a slot write to SPC must not redirect the branch already in flight). The `slot-wide-ldc`
and `slot-wide-ldcl` mutants are now killed (both survived before).

### WR-06: dormant-equivalence negative controls do not assert why they were rejected, and its count gate does not compare

**Files modified:** `tests/test_dormant_equivalence.py`
**Commit:** d4fa873
**Applied fix:** `expect_rejected` now takes a message fragment per control, so each control must
fail for its own reason. A seventh control (a silently skipped program) proves the new count gate.
The gate compares the selection, the exercised count and the record length with the exact numbers
(words 20, compiled 2, record 22) instead of `checked > 0`, and the PASS line prints the counted
number of controls (7, also compared with the reviewed number). Run against the current Core:
`dormant_equivalence` words group, 20 programs, 7 controls; the compiled group passes in the
canonical check.

### WR-07: the "expected values agree with the literals file" gate silently skips more than half of its rows

**Files modified:** `tests/test_system_metadata.py`, `tests/test_system_state.c`
**Commit:** 2084342
**Applied fix:** The gate now covers every `tracer_field` table in the suite, fails on an unparsed
row, and requires each row to carry a literal id whose hex value equals the expected value, or a
`derived:` tag with its derivation; ids after `derived:` are prose and are not compared. Five tracer
rows were linked to existing literals; 24 forms rows (and the new guests' rows) carry derivations
that were read from the guest listings, not from a run. The admitted line now reports the totals
(4 tables, 48 rows compared with a literal, 53 derived). A new provenance control removes the tag
from a row and must be rejected for exactly that reason.

### IN-08: public fixtures carry stale or private-planning references

**Files modified:** `tests/fixtures/sh4/system_literals.json`, `tests/fixtures/sh4/system.json`, `tests/test_system_state.c`, `tests/test_system_metadata.py`, `tests/test_compiled_cpu.c`
**Commit:** 818060a
**Applied fix:** Every `D-12-xx`, research finding or assumption, success-criterion number and the
requirement id is gone from the literals file (48 lines), seven suite comments, the
provenance comment and one comment in `test_compiled_cpu.c`. Model decisions are stated in the
entry's own words: the initial direct-load state, the SSR mask choice (now stated as a model choice
because the manual does not say how reserved SSR bits read back), the SGR-load refusal (the absence
of an SGR load row in Table 7.8, and that sh-elf-as accepts the encoding), the privilege, BL=1 and
slot-illegal limits, and the P4 store-as-written simplification. The red-run entry records the
failing check without a line number. No word array or expected value changed; the `system.json`
digests and the reviewed pin are refreshed.

### IN-09: hard-coded and weak count gates in the sweep and provenance suites

**Files modified:** `tests/test_system_state.c`, `tests/test_system_metadata.py`
**Commit:** e4bf416
**Applied fix:** `sweep_guest` counts the TRAPA and RTE instructions a guest retires and compares
them with the stated numbers (tracer 2 and 2, forms 1 and 1, entry-rule guest 1 and 1,
RTE-slot-fault guest 1 and 1); a scratch copy with a wrong number fails. The bank-preservation and
T-bit guests join the sweep (1 and 1, 3 and 3). The provenance group counts its controls as they
run, prints the counted value, and fails if the count differs from the reviewed number (11).

## Skipped Issues

None.

Out of scope and left as found: IN-01, IN-02 and IN-03 (necessity findings about inert Core code),
IN-04 and IN-05 (latent Core hardening and a duplicated mapping), IN-06 (README staleness) and
IN-07 (Core budget note; the measured figures are above).

## Verification

**Where it ran:** the main checkout on the current branch (`workflow.use_worktrees` is `false`), with
a separate gitignored build directory `build-fix`, so the numbers are reproducible from this tree.

- **Canonical check:** `DREAMBLAST_BUILD_DIR=build-fix sh scripts/check.sh` passed after the last fix:
  28 of 28 suites, "fresh executed evidence validated". The suite count stays 28; no suite was added,
  so `tests/required-suites.json` and the hard-coded set in `tests/test_scene_qualification.py` are
  unchanged. A baseline run before the first fix also passed 28 of 28.
- **Sanitizers:** `test_system_state.c` and `test_system_probe.c` pass under ASan and UBSan,
  compiled in scratch.
- **Mutation sweep:** the reviewer's 75-mutant harness, re-run against the fixed suites: 72 killed,
  3 survive. The three survivors are the behaviourally equivalent mutants the review already
  classed as necessity findings (IN-01 `postinc-eq-increments`, IN-02 `trapa-no-md-set`, IN-03
  `p4-len-check-drop`). The review listed 16 survivors: 13 exposed WR-01 to WR-05 and all 13 are
  killed now.
- **Hash-pinned files:** `tests/test_cpu.c`, `tests/test_scene_framebuffer.c`,
  `tests/test_interactive_devices.c`, both encoders, `tests/consumer/compiled.c`,
  `tests/consumer/interactive.c`, the compiled fixture sources and the linker script show an empty
  diff against `f7c0729`. `tests/consumer/system.c` and the shared `case_system_*` arrays are unchanged.
- **Fixture digests:** adding suite-only tables and literals changed digests pinned in
  `system.json`; it was regenerated by a script from the committed sources after each commit, and
  `REVIEWED_PIN` in `tests/test_system_metadata.py` now equals
  `09bc4d6132b229124c3dae6323a862f223eb141d92a177f21b53eddbaf078236`. `system_provenance` was green
  at every commit.

**Core line count (measured):** `src/dreamblast.c` 1,033 + `include/dreamblast/dreamblast.h` 144 =
1,177 of 1,200; `git diff --numstat f7c0729 -- src include` = `183 9 src/dreamblast.c`.

---

_Fixed: 2026-11-24T00:27:47Z_
_Fixer: Claude (gsd-code-fixer)_
_Iteration: 1_
