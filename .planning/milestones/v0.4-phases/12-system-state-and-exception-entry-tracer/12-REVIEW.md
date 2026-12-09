---
phase: 12-system-state-and-exception-entry-tracer
reviewed: 2026-11-24T00:08:55Z
depth: standard
files_reviewed: 17
files_reviewed_list:
  - src/dreamblast.c
  - tests/test_system_state.c
  - tests/test_system_probe.c
  - tests/dormant_runner.c
  - tests/consumer/system.c
  - tests/consumer/CMakeLists.txt
  - tests/test_system_metadata.py
  - tests/test_dormant_equivalence.py
  - tests/test_package.py
  - tests/test_compiled_cpu.c
  - tests/test_scene_qualification.py
  - tests/required-suites.json
  - tests/fixtures/sh4/system.json
  - tests/fixtures/sh4/system_literals.json
  - tests/fixtures/sh4/system_p4_baseline.json
  - tests/fixtures/sh4/dormant_equivalence.json
  - CMakeLists.txt
findings:
  critical: 0
  warning: 7
  info: 9
  total: 16
  necessity: 3
status: issues_found
---

# Phase 12: Code Review Report

**Reviewed:** 2026-11-24T00:08:55Z
**Depth:** standard
**Files Reviewed:** 17
**Status:** issues_found

## Summary

I found no defect in the Core and no critical issue. Every Core finding is Info. The seven warnings are test blind spots.

**Core.** I traced `src/dreamblast.c` (`set_sr`, `execute_system`, `load32`/`store32`, the P4 kind, the slot predicate, `initialize`) against the SH7750 Table 7.8 encodings and the D-12 decisions.

- The SR mask 0x700083F3 sums correctly.
- The bank swap happens only when RB changes.
- `LDC.L @Rm+,SR` increments before the swap.
- Refusals and faults mutate nothing, and I found no mutable globals.
- `db_read_memory` cannot reach the new P4 kind, because it passes `allow_system=0`.
- Entry and RTE arithmetic is wrapped `uint32_t`.
- The diagnostic profile is reached only through `machine->scene` gates.

**Verification I ran.**
- The canonical check passed in a fresh build dir (28 of 28 suites).
- `test_system_state.c` and `test_system_probe.c` passed under ASan and UBSan, compiled in scratch.
- The hash-pinned files (`tests/test_cpu.c`, `tests/test_scene_framebuffer.c`, `tests/test_interactive_devices.c`, both encoders, `tests/consumer/compiled.c`, `tests/consumer/interactive.c`, `tests/fixtures/sh4/compiled.c`, `tests/fixtures/sh4/compiled_interactive.c`, `tests/fixtures/sh4/compiled.ld`) are byte-identical to `f7c0729`.
- The recorded Core digest in the dormant and baseline fixtures equals `f7c0729:src/dreamblast.c`.

**Test independence.** I hand-decoded the tracer guest, the RTE-slot-fault guest and the full breadth guest against the manual.

- The expected mailbox values are independent of the Core.
- The tracer's `after_r1` and `entry_r1_2` values really do discriminate "RTE swaps the bank before its slot" from "after".
- The P4 refusal table is tied to a baseline printed by the unmodified Core.

**Mutation probe.** To test the suites themselves, I built 75 single-edit mutants of `src/dreamblast.c` in scratch copies. The harness is outside the repo (`.../scratchpad/mutate.py`, `mutate2.py`); no repo file was touched.

- 59 mutants were killed by `system_state` or `system_state_probe`.
- 16 survived: 3 are behaviourally equivalent (the Core carries inert code, IN-01 to IN-03) and 13 expose real test gaps (WR-01 to WR-05).

The remaining findings concern provenance and gate quality in the Python admission suites, and documentation currency.

## Warnings

### WR-01: Test gap: an SR write that leaves RB unchanged is never checked to leave R0-R7 alone

**File:** `src/dreamblast.c:728` (suite: `tests/test_system_state.c:489-628`, `case_system_forms_words`)
**Issue:** Mutant `if (((machine->sr ^ masked) & DB_SR_RB) != 0U)` -> `if (1)` (swap on every SR write) survives every suite. All RB-changing writes are checked, but no RB-preserving write is.
- The forms guest's RB-preserving `LDC R9,SR` (word 18) runs while all of bank 0 is still zero.
- The forms guest's `LDC.L @R10+,SR` (word 35) is followed by no R0-R7 observation.
- There is no TRAPA taken while RB is already 1.
- There is no RTE with SSR.RB=1 returning from RB=1.

A swap on a non-changing write is a silent register-corruption bug in the single SR writer, and it is the exact "RB swap" hazard the research (Pitfall 3) named.
**Fix:** Extend the breadth guest, or add a third small guest, with these steps:
1. Put non-zero markers in bank-0 R0-R7, then `LDC` an SR with the same RB (for example 0x400003F1) and store R0-R7. Expect the markers.
2. `LDC` 0x600000F0 (MD, RB=1, BL=0), set bank-1 markers, `LDC` the same SR again, and expect the markers.
3. From that state, execute `TRAPA` (RB stays 1, no swap) and check that the handler sees the same R0-R7.
4. `RTE` with SSR.RB=1 from RB=1 and check R0-R7.

### WR-02: Test gap: T is never shown to live only in `state.t`, and TRAPA entry's effect on T is never observed

**File:** `src/dreamblast.c:735`, `src/dreamblast.c:841-845` (suite: `tests/test_system_state.c:489-628`)
**Issue:** Two surviving mutants cover D-12-08 ("`state.t` stays the single source of truth for T"):
- `machine->sr = masked & ~1` -> `machine->sr = masked` survives. No guest does `LDC SR` with T=1, then clears T (`TST`, `DT`), then `STC SR`. A stale T bit in `sr` would be OR-ed back by `compose_sr`.
- Clearing `state.t` right after SSR is saved in TRAPA entry survives. The forms guest enters with T=1, but its handler never reads SR (only SSR, SPC and SGR), and RTE restores T from the saved SSR, so the clear is invisible. The tracer enters with T=0.

The manual leaves T unmodified on exception entry, and a handler's `BT`/`BF` depends on it.
**Fix:**
- Add `... LDC Rm,SR (T=1); TST #0xFF,R0 with R0 != 0 (T=0); STC SR,Rn`, expecting T=0 in the stored word.
- Add `STC SR,Rn` to the forms handler, expecting 0x700002A1 (T=1 preserved), and assert it in `suite_system_forms_expected`.

### WR-03: Test gap: TRAPA immediates at or above 0x80 are never exercised

**File:** `src/dreamblast.c:843` (suite: `tests/test_system_state.c:39`, `tests/test_system_state.c:489`)
**Issue:** Every TRAPA immediate in the suite and consumer is below 0x80 (0x15, 0x2A, 0x07, 0x03, 0x21, 0x33, 0x44, 0x01). Two mutants survive:
- Sign extension, `(uint32_t)((int32_t)(int8_t)imm) << 2`.
- A 7-bit mask, `imm & 0x7F`.

The manual encoding is 8-bit unsigned: TRA bits 9:2 hold imm, so 0x80 gives 0x200 and 0xFF gives 0x3FC.
**Fix:** Add a second TRAPA in the forms or entry guest with `#0x80` and `#0xFF`, and check TRA = 0x00000200 and 0x000003FC in the handler mailbox. Add literal ids in `system_literals.json`.

### WR-04: Test gap: the new `.L` and post-increment forms have untested alignment, bus-fault and fault-address paths

**File:** `src/dreamblast.c:746-785` (`access_fault_stop`, `load32`, `store32`) (suite: `tests/test_system_state.c:1099-1160`)
**Issue:** Four mutants survive:
- Dropping `(address & 3) != 0U` in `load32`.
- Dropping `(address & 3) != 0U` in `store32`.
- Disabling the Maple branch of `access_fault_stop`.
- Disabling the AICA branch of `access_fault_stop`.

`resolve_memory` returns `DB_MEMORY_RAM` for an unaligned in-RAM span, so removing the alignment test turns a refusal into an unaligned access. The only unaligned-access test (`test_rte_slot_fault`) uses the legacy `MOV.L` arm (0x6192), not `load32`.

Two more mutants survive because the faulting-form tests only use addresses 0 and 0xFFFFFFFC:
- `load32` writing `fault_address = 0` survives, because 0 is also the default and the faulting address.
- A wrong `fault_address` in the `write_bus` failure branch of `store32` (`result->fault_address = address;`) survives, because no test reaches that branch. An example that would reach it is an `STC.L` to Maple MDST with a value that makes `maple_start` fail.

**Fix:** Add rows, with non-zero fault addresses, for:
- `LDC.L @Rm+,SR`, `STC.L SR,@-Rn` and `MOV.L @Rm+,Rn` on an in-RAM unaligned address.
- `MOV.L @Rm+,Rn` and `LDC.L` from a non-register Maple address (for example 0xA05F6C1C) and from an AICA address, expecting `MAPLE_FAULT` and `AICA_FAULT`.
- `STC.L` to an AICA or Maple register with a rejected value, expecting the fault stop with `fault_address` equal to the store address.

Pointer, `pc` and RAM must be unchanged. Extending the P4 matrix table (`suite_system_p4_cases`) and `build_p4_guest` is the cheapest route.

### WR-05: Test gap: legal system forms in a delay slot are never run, so an over-broad slot predicate would pass

**File:** `src/dreamblast.c:739-743` (suite: `tests/test_system_state.c:1163-1249`)
**Issue:** `test_slot_matrix` proves the four illegal forms stop `ILLEGAL_SLOT`. The only legal-slot proof is `STC SR,R1` in RTE's slot. Two mutants survive, widening the predicate to `(opcode & 0xf00f) == 0x400e` and `== 0x4007`. They would wrongly refuse `LDC Rm,VBR/SSR/SPC` and `LDC.L @Rm+,VBR/SSR/SPC` in a slot. Per manual sec. 5.6.3(10), only the SR-writing LDC forms (plus TRAPA and RTE) are slot-illegal.
**Fix:** Run `LDC Rm,VBR`, `LDC Rm,SSR`, `LDC Rm,SPC`, `LDC.L @Rm+,VBR`, `STC.L SR,@-Rn`, `STC SGR,Rn` and `MOV.L @Rm+,Rn` in the slot of `BRA`, `JMP` and `RTE`. Assert that they retire, update their register, and that the branch completes.

### WR-06: Dormant-equivalence negative controls do not assert why they were rejected, and its count gate does not compare

**File:** `tests/test_dormant_equivalence.py:295-300`, `tests/test_dormant_equivalence.py:322-329`, `tests/test_dormant_equivalence.py:265`
**Issue:**
- `expect_rejected` accepts any `Rejected`, unlike `test_system_metadata.expect_rejected`, which asserts an expected fragment. A control such as "a changed digest" or "a changed budget" could be satisfied by an unrelated rejection (schema, inventory, runner) and the mutation that was meant to be detected would go unproven.
- `checked > 0` (line 265) is the only count gate. It does not compare against the expected 20 portable programs or 2 compiled programs, so a table or selection change that silently skips programs still passes with "N programs match".

**Fix:** Give each control an expected message fragment (for example `'observed state differs'`, `'recorded budget differs'`, `'record keys differ'`, `'runner exited 3'`) and assert it. Compare `checked` with the exact expected count per group (`len(portable_table())` for words, 2 for compiled).

### WR-07: The "expected values agree with the literals file" gate silently skips more than half of its rows

**File:** `tests/test_system_metadata.py:215-220`
**Issue:** For each expected row, the loop only checks tokens in the trailing comment that name a literal with a hex `value`; a row with no such token is skipped without error. I measured coverage:
- `suite_system_tracer_expected`: 20 of 25 rows are linked.
- `suite_system_forms_expected`: 9 of 33 rows are linked. The other 24 (all of `sr_roundtrip`, `ldcl_*`, `stcl_*`, `postinc_*`, `handler_*` and so on) have no literal at all.

The suite header claims "Expected values are literal constants (literal-file ids in comments)", so the admission suite overstates what it proves. Deleting or misspelling an id comment on any row disables its check without a failure.
**Fix:** Make the gate total. Require every expected row to carry either a literal id whose hex `value` is compared, or an explicit `derived:` tag with a one-line derivation, and fail on rows with neither. Add literals (kind D) for the forms rows, or accept a counted allow-list.

## Info

### IN-01: Inert guard: `if (m != n)` before the post-increment is behaviourally a no-op

**File:** `src/dreamblast.c:796`
**Category:** necessity
**Issue:** `MOV.L @Rm+,Rn` runs `if (m != n) gpr[m] += 4U; gpr[n] = value;`. When m == n the increment would be overwritten by the next statement, so the guard changes nothing. The comment ("with m == n the loaded value wins and Rm is not incremented") attributes the manual rule to the guard, but the rule is already enforced by statement order. Removing the guard leaves all suites green (mutant `postinc-eq-increments` survives), and cannot do otherwise. This rests partly on judgment, because the guard documents the manual rule and would protect a future reordering, so it is Info.
**Fix:** Either drop the branch and keep the comment on the assignment order, or keep it and add a test that would fail if the order were reversed (load first, increment second).

### IN-02: Impossible state: `| DB_SR_MD` in TRAPA entry

**File:** `src/dreamblast.c:845`
**Category:** necessity
**Issue:** SR.MD is always 1 in this model:
- The initial SR has it (`src/dreamblast.c:265`).
- `LDC Rm,SR` and `LDC.L @Rm+,SR` refuse MD=0.
- `RTE` refuses SSR.MD=0.
- `TRAPA` itself sets it.

So the OR is a no-op (mutant `trapa-no-md-set` survives). It does mirror the manual's pseudocode and would become load-bearing if user mode is ever modelled, so it rests on judgment.
**Fix:** Keep it with a comment ("MD is always 1 here; kept for manual fidelity when user mode lands"), or drop it and cite the invariant.

### IN-03: Redundant condition: `length == 4U` in the P4 branch of `resolve_memory`

**File:** `src/dreamblast.c:201`
**Category:** necessity
**Issue:** The enclosing block already requires `width == 4U`. Every caller passes `width == length` for 4-byte access:
- `db_read_memory` passes `length == 4U ? 4U : 0U`.
- The load/store arms pass `width, width`.
- `load32`/`store32` pass `4U, 4U`.

So `length == 4U` cannot be false inside the branch (mutant `p4-len-check-drop` survives). It is a harmless second guard on a trust-adjacent decision, so it rests on judgment.
**Fix:** Drop it, or comment it as defence in depth against a future caller that passes `width != length`.

### IN-04: `db_read_memory` has no explicit refusal for `DB_MEMORY_SYSTEM`

**File:** `src/dreamblast.c:387-415`
**Issue:** The decision text (research addendum "Core integration shape") calls for explicit P4 branches in `db_read_memory`, `read_bus` and `write_bus`. Only the last two have one. `db_read_memory` relies on the literal `0` for `allow_system` at line 387. If that argument is ever flipped, a `DB_MEMORY_SYSTEM` result falls through to the VRAM tail and `memcpy`s from `scene_vram + (0xFF000024 - DB_SCENE_VRAM_BASE)`, which is out of bounds. This is latent, not live, and ASan did not trigger it.
**Fix:** Add `if (kind == DB_MEMORY_SYSTEM) return DB_INVALID_ARGUMENT;` before the generic copy, as defence in depth. The existing refusal test in `tests/test_system_state.c` (`test_diagnostic_and_observer_refusals`) already covers the path.

### IN-05: The Maple/AICA fault-stop mapping now exists in three copies

**File:** `src/dreamblast.c:746-750` (`access_fault_stop`), `src/dreamblast.c:931-934`, `src/dreamblast.c:955-958`
**Issue:** The legacy store and load arms inline the same Maple/AICA expression that `access_fault_stop` now implements. The helper's two branches are unexercised (WR-04). Divergence between the copies would change fault classification for one form only.
**Fix:** After WR-04 adds coverage, have the legacy arms call `access_fault_stop`. The decision against refactoring legacy blocks was a phase-12 constraint and can lapse.

### IN-06: README.md scene-profile description is stale

**File:** `README.md:102-110`, `README.md:185-192`
**Issue:** `docs/verification.md` documents the Phase 12 forms, but the user-facing README still lists the scene instruction set without `LDC/STC`, `TRAPA`, `RTE`, `MOV.L @Rm+,Rn` or the P4 window. Its slot sentence ("a delay slot containing another delayed branch, BF/BT/BF/S or PC-relative MOV ... stops as `ILLEGAL_SLOT`") omits TRAPA, RTE and `LDC SR`. The closing sentence, "These stops do not implement full architectural exception entry/handler state", is now ambiguous next to a working TRAPA/RTE.
**Fix:** Add one paragraph pointing to the new forms and limits (`docs/verification.md`, "Phase 12 system state"), and extend the slot sentence.

### IN-07: Core line budget: 23 lines of headroom, and the closeout figure is gross rather than total

**File:** `src/dreamblast.c`, `include/dreamblast/dreamblast.h`
**Issue:** Totals are 1,033 lines in `src/dreamblast.c` plus 144 in the header, 1,177 against the 1,200-line v0.4 bound (D-12-16), so Phase 13 will exceed it. `docs/verification.md` reports "183 inserted lines", which is a gross diff figure, and does not state the total or the remaining headroom.
**Fix:** Record "1,177 of 1,200, 23 remaining" in the closeout and flag the owner-rescope trigger at Phase 13 planning, since interrupt acceptance plus TMU0 will cross it.

### IN-08: Public fixtures carry stale or private-planning references

**File:** `tests/fixtures/sh4/system_literals.json` (the `red_run` object; entry `ssr-masked-on-ldc`), `tests/test_system_state.c`
**Issue:**
- `red_run.first_failing_check` cites `tests/test_system_state.c:580`, but the committed suite reports that failure at line 769.
- `ssr-masked-on-ldc` is sourced as "research assumption A2; later plan".
- `system_literals.json` has 24 references and `tests/test_system_state.c` has 5, to planning identifiers (`D-12-xx`, `research F8/F4/F11`, "criterion 5").

AGENTS.md asks that public artifacts be self-contained and cite public evidence. A reader without `.planning/` cannot resolve these.
**Fix:** Mark the red-run line as "at recording time", or drop the line number. State the SSR-mask choice and the SGR-load decision in the fixture's own words, with the manual page for the absence of SGR loads.

### IN-09: Hard-coded and weak count gates in the sweep and provenance suites

**File:** `tests/test_system_state.c:1804`, `tests/test_system_metadata.py:330`
**Issue:**
- `CHECK(window_count > 2U)` in `sweep_guest` proves only that one TRAPA/RTE window was found. It does not compare against the expected event count (tracer: 2 TRAPA and 2 RTE; forms: 1 and 1), so a guest edit that drops a TRAPA still passes.
- The provenance PASS line prints a literal "10 mutation controls executed and rejected" rather than a counted value, so removing a control leaves the message unchanged. The current number is correct.

**Fix:** Pass the expected event count into `sweep_guest` and compare it. Count executed controls in `provenance()` and print the counter.

---

_Reviewed: 2026-11-24T00:08:55Z_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
