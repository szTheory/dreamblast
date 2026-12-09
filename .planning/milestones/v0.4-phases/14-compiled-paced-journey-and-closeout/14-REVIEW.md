---
phase: 14-compiled-paced-journey-and-closeout
reviewed: 2026-11-25T14:18:56Z
depth: standard
files_reviewed: 33
files_reviewed_list:
  - src/dreamblast.c
  - tests/fixtures/sh4/compiled_paced.c
  - tests/fixtures/sh4/compiled_paced.ld
  - tests/fixtures/sh4/compiled_paced.json
  - tests/fixtures/sh4/paced_literals.json
  - tests/fixtures/sh4/timer.json
  - tools/paced_guest.py
  - tests/consumer/paced.c
  - tests/consumer/CMakeLists.txt
  - tests/test_paced_state.c
  - tests/test_paced_metadata.py
  - tests/test_paced_host.py
  - tests/test_tier_contract.py
  - tests/test_evidence_contract.py
  - tests/test_timer_state.c
  - tests/test_system_state.c
  - tests/test_package.py
  - tests/test_harness.py
  - tests/test_scene_qualification.py
  - tests/test_timer_metadata.py
  - tests/required-suites.json
  - tests/required-controls.json
  - CMakeLists.txt
  - tools/check.py
  - tools/verification.py
  - tools/qualify_paced.py
  - tools/check_paced_host.py
  - tools/macos/paced/CMakeLists.txt
  - tools/macos/paced/paced_selftest.m
  - .github/workflows/check.yml
  - README.md
  - docs/verification.md
  - docs/compiled-guest.md
findings:
  critical: 0
  warning: 7
  info: 12
  total: 19
  necessity: 0
status: issues_found
---

# Phase 14: Code Review Report

**Reviewed:** 2026-11-25T14:18:56Z
**Depth:** standard (phase base 48dc07f to HEAD 2ce8c1e; the newest commit adds a planning document only)
**Files Reviewed:** 33
**Status:** issues_found

## Summary

No critical issue was found. The two new Core decodes are correct, the paced guest protocol holds, and the
tier, ledger and qualifier logic is sound in the cases it covers. The findings are about how much of that
logic the committed tests actually pin: every warning is a demonstrated mutant survivor or a demonstrated
undetected weakening, not a speculative concern.

What was verified directly (not taken from the plan summaries):

- **Core decodes (`src/dreamblast.c:1050-1061`).** An exhaustive differential sweep of all 65,536 opcodes, run
  one instruction at a time on a prefix that loads R0-R15 with distinct values, compared the phase-base Core
  with the current Core. Scene profile: exactly 512 opcodes changed (all 256 `0xC9xx` and all 256 `0x4nmD`),
  zero collisions with any neighbour encoding. Diagnostic profile: 0 changes, so both forms still stop as
  unsupported. All 512 changed opcodes match a reference model (zero-extended immediate, low-five-bit amount,
  left for non-negative Rm, `32 - amount` right shift for negative Rm, amount 0 with Rm < 0 gives 0, T and all
  other registers unchanged, pc + 2). The decode runs clean under ASan and UBSan (`<<` and `>>` amounts are
  always 0..31). Delay-slot behaviour is covered by the slot group.
- **Paced guest.** Disassembly confirms `BUSY=1` is the third handler instruction, all 256 pixel stores follow
  it, then `TICK`, then `BUSY=0`, then `rte` and its slot. I measured the handler at 1,151 retired
  instructions (A released) and 1,153 (A pressed), as the docs state. Period 4,112, so the margin is more than
  3.5x. T is restored by `rte` (SSR carries it).
- **Pins.** The hash-pinned files (ten native host inputs, compiled and interactive sources, linker script,
  header, `qualify_compiled.py`, the three frozen test files and both encoder tools) are byte-identical to
  f7c0729. The portable-tier canonical check (32 suites) passed in a fresh build directory.
- **Public text.** A scan of every changed file found no decision, finding, requirement or criterion
  identifier, no planning path and no home or private path. The remaining wording issues are in IN-06.
- **Necessity.** `necessity-review.md` was read; no provable necessity finding exists, so `necessity: 0`.

### Mutation results

All mutants were built in scratch copies outside the repository; no repository file was modified.

**Core decode mutants, 41 valid single-edit mutants** (four first-attempt mutants had a dangling-`else` or
build error and were discarded and redone), each run against the committed `paced_state` suite and against the
committed `paced.c` consumer with the retained 1,552-byte guest image:

| Class | Mutants | Killed by `paced_state` | Survived `paced_state` |
|---|---|---|---|
| Wrong operation, operand, mask, immediate width, T clobber, sign test, shift edge, rotate, truncated register index, extra or narrowed decode | 27 | 27 | 0 |
| Equivalent or out-of-neighbourhood (no change to either decoded form) | 4 | not applicable | 4 (expected) |
| Clobber of an unrelated register or of system state | 10 | 0 | 10 (see WR-01) |

The ten clobber survivors: `and-clobbers-r4`, `and-clobbers-r12`, `and-clobbers-r15`, `and-clobbers-sr`,
`and-clobbers-vbr`, `and-rn-dest-and-r0` (AND also zeroes the encoding's Rn field, R9), `shld-clobbers-r4`,
`shld-clobbers-r15`, `shld-right-clobbers-r4`, `shld-clobbers-vbr`. The `paced.c` consumer kills only the two
that corrupt VBR; it is not an instruction-semantics oracle, since the guest uses only `and #4,r0`, so 7-bit
immediates, T clobbers and high-bit retention also survive it.

**Tier, ledger and qualifier mutants, 67 single-edit mutants** against the committed portable suites:

| Area | Mutants | Killed | Survived |
|---|---|---|---|
| `verification.py` tier and policy, incl. executed-set compare | 7 | 4 | 3 |
| `verification.py` ledger and `validate_ctest_custom` | 15 | 7 | 8 (1 equivalent) |
| `check.py` tier arguments and cache comparison | 5 | 4 | 1 |
| `check.py` post-test evidence wiring | 7 | 0 | 7 |
| `qualify_paced.py` | 22 | 5 | 17 |
| `check_paced_host.py` validators | 11 | 8 | 3 |

Survivor names are in WR-04 to WR-07 and IN-12. The suite-weakening experiment is in WR-02.

## Warnings

### WR-01: AND and SHLD tests never observe R4-R15 or system registers, so a clobbering decode passes

**File:** `tests/test_paced_state.c:228` and `tests/test_paced_state.c:260-261`
**Issue:** The semantics literal states that no register other than the destination and not T changes
(`paced_literals.json`, id `and-imm-r0`: "no other register and not the T bit changes"). `run_value_row`
asserts only `gpr[0..3]` and T; `run_high_row` asserts only `gpr[0]`, `gpr[1]`, `gpr[12]`, `gpr[13]`. R4-R11,
R14, R15, and SR, VBR, SSR and SPC are never compared, and the guest prefix never loads them with markers. The
Python second statement (`check_row_tables`, `tests/test_paced_metadata.py:208`, `before + [0] * 12`) has the
same blind spot. Ten single-edit mutants survive both the committed suite and the committed mutation lane
(list in the mutation results above), including a realistic one: `machine->state.gpr[n] = 0U` appended to the
AND arm, which models treating bits 11-8 of `0xC9ii` (the value 9) as a destination.
**Fix:** Load R4-R15 with distinct pad markers in `suite_paced_value_words` (pool loads or `mov #imm`), compare
the whole `gpr[16]` array against `row->in` with only the destination replaced, and add a system-register
check (for example `STC SR,Rn` / `STC VBR,Rn` readbacks in the guest, since `db_snapshot` has no SR field).
Add the surviving mutants to `MUTATIONS` in `tests/test_paced_metadata.py` (group `literals`).

### WR-02: Weakening the paced decode suite is undetected; the printed check counts are never compared

**File:** `tests/test_paced_state.c:498`, `tests/required-controls.json` (no `paced_state` entry),
`tests/test_paced_metadata.py:41-52`
**Issue:** Each group prints `GROUP NAME pass checks=N`, and the file header presents these as "counted passing
checks", but nothing compares N with an expected value: the control ledger has no `paced_state` line, and no
Python gate parses them. Demonstrated: in a scratch copy I deleted the T-unchanged assertion from
`run_value_row` and the pc and R3 assertions from `run_slot_row`. `paced_provenance` still passed 13/13, the
committed mutation lane still reported `killed=10/10`, and the suite itself still printed PASS. The lane has no
T-bit mutant (`and-clears-t`, `shld-sets-t`, `shld-clears-t` are killed only by the assertion that was
deleted) and no delay-slot mutant, so the T-unchanged and slot requirements in the literals file are
protected by nothing but the assertions themselves.
**Fix:** Add the four `GROUP ... pass checks=N` lines (and the final PASS line) to `tests/required-controls.json`
for `paced_state` in both tiers, so a lost check changes a pinned line. Add `and-clears-t`, `shld-sets-t`,
`shld-clears-t` and a slot mutant to the lane.

### WR-03: Native `wrong-pixel` control passes for any draw failure, not only a wrong expectation

**File:** `tools/macos/paced/paced_selftest.m:375-379`
**Issue:** The control is meant to isolate "only the expectation is wrong". `observeExpectedSample:wrong:YES`
flips the expected colour at one centre point and `drawOK` is the conjunction of every probe point, so
`!first.drawOK` is true when the production cached-bitmap draw is broken anywhere. The `cause` expression
adds only that the raw and provider centre pixels equal the true green, so a draw path that renders black or
the wrong colour still reports `WRONG_EXPECTED_PIXEL` and the control is recorded as expected. The Python
validator (`tools/check_paced_host.py:195-198`) cannot tell either, since it sees only the reported reason and
the green pixel. The positive journey independently proves the draw in the same build, so this is a precision
loss in the control, not an escaped defect.
**Fix:** In wrong-pixel mode compute the draw match twice for the same bitmap, once with the true expectation
and once with the flipped one, and require the first to pass and the second to fail before reporting
`WRONG_EXPECTED_PIXEL`; otherwise report `UNEXPECTED_CONTROL_RESULT`.

### WR-04: Seventeen qualifier refusal paths have no control; stale-record acceptance is only partly pinned

**File:** `tools/qualify_paced.py:83-101`, `:110-120`, `:123-152`, `:212-225`, `:331-337`; `tests/test_paced_host.py:339-398`
**Issue:** `qualifier_controls` runs eight refusals: the full-tier check, identical Release and sanitizer
identities, differing paced digests, a missing evidence copy, a skipped JUnit case, a stale native Core
identity, an unauthorised own-window pass and an unavailable background observation. I removed each of the
following singly and `python3 -I tests/test_paced_host.py` still printed PASS: the `outcome == passed` check,
the `configuration` check, the `build_identity` check, the `run_id` format check, the `executed` equality
check, the `artifacts` equality check (the stale-artifact path, code `stale_check`), the schema check, the
paced observation inventory check, the block-to-admission binding, the evidence-copy digest check, the
evidence-copy admission binding, the eight-case inventory check, the positive-case Core identity check, the
control exit-code check, the control reason-prefix check, `own_window()` returning `passed` unconditionally,
and the `discard_stale(output)` calls in `main`. Defence in depth catches some of these elsewhere, but the
qualifier is the component whose purpose is to refuse stale inputs, and its own contract suite does not pin
those refusals.
**Fix:** Add one control per `require` using the existing synthetic `check()` and `paced_evidence()` builders:
damage exactly one field and assert the exact refusal code. Add a `main()` control that runs a refusal with a
pre-existing `qualification.json` and asserts it is removed.

### WR-05: `check.py` post-test evidence wiring has no committed test; seven wiring mutants survive

**File:** `tools/check.py:99`, `:135`, `:146`, `:196-226`, `:233`; `tests/test_harness.py:88-99`, `tests/test_tier_contract.py:146`
**Issue:** The validators are unit-tested in isolation, but the calls that make them mandatory are not. The only
tests that drive `check.main` stop at the inventory stage (`test_harness.py:99`) or at the configure stage
(`test_tier_contract.py:146`). Each of these single edits left every committed suite green: deleting the
`validate_ctest_custom` call, deleting the `validate_controls` call, deleting the `validate_tier_evidence`
call, inverting the `tier == 'full'` gate (so a portable run would attempt guest admission and a full run
would skip it), changing the paced no-tick exit code in `paced_exit`, dropping `relocated-no-tick` from
`paced_required`, and deleting the `report['paced_guest']` block. A regression that silently stopped
enforcing the control ledger, or stopped requiring paced evidence, would still print PASS from every suite;
only a real full-tier run against retained guests, which the portable tier cannot do, exercises these lines.
**Fix:** Extend `test_harness.py` with a controlled `main()` that feeds synthetic CTest JSON, a synthetic JUnit
and synthetic guest evidence through the test stage for both tiers, and asserts: the ledger is consulted (a
missing control line fails), the portable report carries no guest keys, and a full report without
`paced_guest` fails. See also WR-06.

### WR-06: `validate_tier_evidence` does not require paced guest evidence and its full-tier branch is untested

**File:** `tools/verification.py:194` and `:231-247`; `tests/test_tier_contract.py:83-87`
**Issue:** `GUEST_EVIDENCE_KEYS = ('compiled_guest', 'interactive_guest')` omits `paced_guest`, which
`check.py` now writes for every full report. A full-tier report with no paced block passes this validator;
only the inline code in `check.py` guards it (see WR-05). The test fixture `GUEST` (`test_tier_contract.py:83`)
also lacks `paced_guest`, and there is no control for a full report that lacks guest evidence at all:
deleting the `tier == 'full' and len(present) != ...` branch, and shortening the key tuple to one entry, both
survive `tier_contract`. Likewise the `set(executed) != set(selected)` comparison survives (a same-length list
with different names passes), because the controls only vary the length.
**Fix:** Add `'paced_guest'` to `GUEST_EVIDENCE_KEYS`, and add controls: a full report missing each key in turn,
and an `executed` list of the right length with one name swapped.

### WR-07: The ledger's "exact whole line" rule and three validator rules have no control

**File:** `tools/verification.py:349` and `:273-286` (`validate_ctest_custom`); `tests/test_evidence_contract.py:89-115`
**Issue:** The `control_ledger_errors` docstring and `README.md` state that each control line must appear
exactly once as a whole line. Replacing `candidate == line` with `line in candidate` leaves
`test_evidence_contract.py` green: no control uses a line that merely contains the ledger text (for example an
observed value or reason extended with extra characters, which a substring match would accept). Further rules
survive single-edit removal: `validate_ctest_custom` checking the FAILED output cap, taking the last rather
than the first `set(...)` when a file repeats it, the one-line rule for ledger text (`'\n' in line`), and the
rule that every entry's `tiers` includes `full` (the unknown-tier control reaches the same message first). The
committed ledger lines are fixed-width, so no current line is exposed, but the stated contract is unpinned.
**Fix:** Add controls: a control line followed by extra text must be refused; a `CTestCustom.cmake` with only
the PASSED cap raised must be refused; a file that sets a low value then a high one must follow the documented
rule; an entry with `tiers: ["portable"]` must be refused for its own reason.

## Info

### IN-01: The ledger covers 11 of 42 suites; `tier_contract` and the provenance suites are not pinned

**File:** `tests/required-controls.json`, `docs/verification.md:665`
**Issue:** Suites that print counted control lines and a PASS line with counts but have no ledger entry include
`tier_contract` (a new suite, `controls=10/10`), `system_provenance`, `timer_provenance`, both older encoding
cross-checks, `compiled_qualification_contract` and `measurement_contract`. They self-assert their counts, so
removing a control still fails them unless the constant is edited with it, which is exactly the case the ledger
is meant to catch. The public sentence "lists every required control line" reads as complete.
**Fix:** Either add the remaining suites' PASS and control lines, or reword the sentence to say which suites
the ledger covers.

### IN-02: Stale qualification record is removed only on a handled refusal; `discard_stale` matches any `build-phase14` directory

**File:** `tools/qualify_paced.py:306-311` and `:331-337`
**Issue:** `main` calls `discard_stale` only inside the two `except` clauses. An exception type outside
`(Refusal, OSError, ValueError, KeyError, TypeError, common.Refusal)` (for example an `AttributeError` or
`IndexError` from future code) exits with a traceback and leaves the earlier passing `qualification.json` in
place. `discard_stale` itself unlinks any file named `qualification.json` whose parent directory is named
`build-phase14` anywhere on disk, not only the repository's scratch directory. Line 265 also spreads each dict
over itself (`{**release, 'paced_guest': release['paced_guest']}`), which is a no-op.
**Fix:** Call `discard_stale` once at the start of `main` for the resolved repository path, and compare against
`ROOT / 'build-phase14' / 'qualification.json'` instead of by name.

### IN-03: Native run directories: failed runs are never pruned and a finishing run can delete another run's in-flight directory

**File:** `tools/check_paced_host.py:552-562` and `:617-626`
**Issue:** `prune_runs` runs only after a passed or unavailable record is written, keeping only run ids named in
`latest.json`. Failed runs and `build` runs, each holding an installed SDK and two app bundles, accumulate until
a later pass. Conversely, any hex-named directory not in `latest.json` is removed, which includes the
directory of a different invocation still building or running; the documented flow is sequential, so this
only matters if two drivers overlap. Because the loop is inside `finally`, an exception from `write_latest`
or `read_json` there would replace the returned record.
**Fix:** Prune superseded and failed directories older than a bound, skip directories modified recently or
holding a `running` record, and guard the `finally` block against secondary exceptions.

### IN-04: Portable tests create `build-paced-*` temporary directories inside the repository

**File:** `tests/test_paced_host.py:186`, `:359`, `:404`, `:444`
**Issue:** `tempfile.TemporaryDirectory(..., dir=ROOT)` creates directories in the source tree. They are
gitignored, but a read-only checkout fails the suite, an interrupted run leaves residue, and
`tests/test_tier_contract.py` states "nothing is written inside the repository" for the same tier.
**Fix:** Use the system temporary directory; the code under test only checks directory names, not location.

### IN-05: Dead arithmetic in an admission control

**File:** `tests/test_paced_metadata.py:570`
**Issue:** `with_image(0x600 - 0 * start, 0x01)` multiplies by zero; `start` is irrelevant to the offset.
**Fix:** `with_image(0x600, 0x01)`.

### IN-06: Public wording overstates independence and misattributes two controls

**File:** `README.md:115`, `docs/verification.md:669`
**Issue:** `README.md` says "Every added form has independent literal checks"; `paced_literals.json` and the
Phase 14 section both state the literals are author-derived and "not an independent oracle". The README
sentence is accurate only if "independent" means "not copied from the Core source". At
`docs/verification.md:669` the sentence "With the paced no-tick, timeout and harness-error controls, ..."
attributes timeout and harness-error to the paced lane; the paced lane has exactly three controls (wrong
pixel, unsupported instruction, no tick), and timeout and harness-error are compiled-lane cases.
**Fix:** Say "literal checks derived from the manual and not from the Core source", and split that sentence.

### IN-07: `reachable_words` ignores BRAF and can raise an uncaught `IndexError`

**File:** `tools/paced_guest.py:106-125`
**Issue:** The reachability walk follows BRA, BSR-family, BT, BF, BT/S, BF/S, RTS, RTE and JMP, but not `BRAF`
(`0x0023`), whose target would be skipped. A malformed image that falls off the end raises `IndexError` from
`le_word`, which the CLI's `except (Refusal, OSError, ValueError, KeyError, TypeError)` does not catch.
Neither is reachable for the pinned image (its hash is checked first), so this is robustness only.
**Fix:** Treat `BRAF` like a delayed unconditional branch, and bound `pc` against `len(data)`.

### IN-08: Handler length is reported as 1,151 to 1,153 in the docs and 1,145 in the record

**File:** `docs/compiled-guest.md` (paced section), `tests/fixtures/sh4/compiled_paced.json` (`handler_max`), `tools/paced_guest.py:192`
**Issue:** The docs give the retired-instruction length of the whole handler path (I measured 1,151 and
1,153). The fixture's `handler_max` is 1,145: the longest run of single steps with the busy word set. Both are
correct measures but neither document explains the other, and the margin gate in `paced_guest.py:192`
(`2 * handler > PERIOD`) uses the smaller one.
**Fix:** Add one sentence naming the two measures; keep the gate on the larger one.

### IN-09: Own-window authorisation is a self-asserted command-line flag

**File:** `tools/check_paced_host.py:643-647`, `tools/macos/paced/paced_selftest.m:335`
**Issue:** `--own-window authorised` is the entire authorisation mechanism, and the report's
`own_window.authorised` is simply `true` whenever the mode is `own-window`. The qualifier counts such a record
as passed. Nothing ties the flag to a recorded owner decision, so the "never counted unless authorised"
guarantee holds only as long as nobody passes the flag unprompted.
**Fix:** Record the authorisation source in the run record (for example a required token written into the
record and echoed in the qualification claim), or state in the docs that the flag is the authorisation.

### IN-10: The "pixels change only inside the handler" proof covers one period

**File:** `tests/consumer/paced.c:94-112`, `docs/compiled-guest.md` (paced section)
**Issue:** `only_in_handler` single-steps one full period (tick 17 to 18) and requires every
`source_revision` change to occur with busy set and the count to equal 256. The docs say "a source-revision
proof shows that every change happens while the busy word is set" without the one-period limit. The proof is
strong for that period, and the disassembly confirms there is no VRAM store outside the handler, but the other
17 periods are checked only through frame comparisons at completed ticks.
**Fix:** State the one-period scope in the docs, or run the stepped comparison across a second period.

### IN-11: The paced native driver depends on private helpers of another tool

**File:** `tools/check_paced_host.py:72-78`, `:437`, `:452`
**Issue:** It imports `tools/check_interactive_host.py` and calls underscore-prefixed names
(`_manifest_digest`, `_bounded_child`, `_process_image_path`, `_run_native`) and a module-level global
(`shared.launch_services.RUN`). That file is hash-pinned and unchanged, so this works today, but any future
rename there breaks the paced lane at run time and only a macOS run would notice.
**Fix:** Expose a small public surface in the shared module in a later phase, or add a portable test that
asserts each used name exists.

### IN-12: Native record validation silently skips the canonical-check binding when the expectation lacks it

**File:** `tools/check_paced_host.py:345`
**Issue:** `any(key in expect and identity[key] != expect[key] for key in ("check_run_id", "check_sha256"))` is
fail-open: if `expect` has no `check_run_id` or `check_sha256`, the record is accepted without that binding.
`expectation()` always supplies both, so production use is safe, and the test helper omits them, which is why
the guard is shaped this way. A future caller that builds `expect` by hand would lose the binding without
noticing.
**Fix:** Require both keys in `validate_record` and have the test helper provide them.

---

_Reviewed: 2026-11-25T14:18:56Z_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
