REVIEW: FINDINGS

# 23-01 independent review: holly_stops.json, holly_mutants.json, holly_asymmetry.json

Judged against src/db_holly.c, src/dreamblast.c (resolve_memory, write_bus, read_bus), src/db_cpu.c (run loop, legacy
load/store arms, load_access/store_access), tests/test_holly_state.c and ROADMAP Phase 23 criterion 1. Read-only; nothing
built or run.

Result: no stop row has a wrong stop reason or status, no retained mutant is equivalent, and the three excluded
equivalents really are equivalent. The findings are coverage gaps and labelling issues, none of them a wrong value.

## 1. Stop table (all 38 rows re-derived, not a sample)

Derivation rules confirmed in source:
- Holly arm of resolve_memory needs machine->video, allow_system, length == 4 and width == 4 and an exact match in the nine
  holly_words; otherwise the scene/PVR branches only know FB_CFG_1/2, FB_ADDR, FB_SIZE (0x44, 0x48, 0x50, 0x5C), so
  everything else is DB_MEMORY_INVALID. The store arm then yields DB_STOP_STORE_FAULT and the load arm DB_STOP_LOAD_FAULT
  (is_maple_address and the AICA tests do not match any Holly address). video implies scene.
- write_bus Holly arm sets DB_STOP_UNSUPPORTED_OPCODE when holly_write returns 0.
- holly_write refuses index 8, mask indices 3..5 with value bits outside 0x18, and indices 6/7 when spg_accept fails.

Value refusals (iml6-bit5, iml2-bit0, iml4-bit31, status-write, stray-load-bits, stray-vint-bits): correct, stop_step 0,
UNSUPPORTED_OPCODE, producer holly_write (or spg_accept for the stray-bit rows, whose check runs before the line check).
Running refusals (different-load-running step 2, different-vint-running step 2): correct; the first LOAD 0x020C0359 is
accepted because both programmed lines are at most 524, the third store differs from h->load / h->vint.
line-above-vcount (step 1), pal-vint-line-623 (step 1): correct. The VBLANK_INT store passes (only the field-bit check),
the LOAD fails the line check (600 and 623 exceed 524).
Address refusals (hblank-int store/load, iml2/4/6 ext and err words, sof2, border, spg-control, vram-alias): correct
STORE_FAULT / LOAD_FAULT, none is in holly_words or the four PVR words. 0xA4000000 is outside RAM and VRAM (0xA5000000).
Width/alignment (istnrm-word-store, istnrm-byte-load, istnrm-unaligned-store): correct. The first two fail the
length == 4 && width == 4 test; the third fails both that and the alignment test in the db_run store arm (named db_run).
Accepted-ignored (istext-write, isterr-write): correct, holly_write falls through every branch and returns 1, holly_read
returns 0 for index 1 and 2. istnrm-other-bits: correct (0xFFFFFFE7 has bits 3 and 4 clear). load-859-columns-accepted:
correct (only the line count is checked).
Profile rows (scene, program, diagnostic; 6 rows): correct, resolve_memory has no Holly branch without machine->video.
New-core-work rows (pal-load-vcount-624, load-clock-bit-clear, clock-bit-cleared-running): each is accepted by today's
source (spg_accept never reads cfg_1 or compares vcount to 524), so "new-core-work" is correct and the stated
observed_stop is the target stop.

Literal ids in the table all exist in holly_literals.json.

## 2. Mutants (all 19 existing-code anchors checked, 6 pending rows have null anchors by design)

Every anchor occurs exactly once in its named file (counted with grep -cF; the two multi-line anchors checked with
Python). All 19 replacements change behaviour:
- vblank-bits-swapped (16 >> i swaps bits 3 and 4), vblank-fields-swapped (pairs have in != out), wrap-off-by-one,
  status-wrap-off-by-one (frame-wrap stat row reads 524 then 0; the mutant reads 0 at 524), no-latch-while-masked,
  write-zero-clears / write-clears-all (phase-1 acks one bit while another is latched), iml4-level-as-6,
  intevt-level4-as-level2, imask-compare-ge (l6-imask6 row), slot-rule-dropped, tie-goes-to-tmu,
  tmu-first-fire-dropped (tmu_level reads 0 until the first fire, so Holly wins where TMU should), imask-changed-on-accept
  (the anchor is the single `return enter_exception(...)` in take_interrupt; helpers set_sr, compose_sr, holly_level are in
  scope), retime-accepted (returns 1 without changing anything, so the stop disappears), reset-keeps-holly,
  old-profile-holly-window (scene profile gains the Holly words; the scene rows kill it), auto-clear-on-accept.
Named groups exist in test_holly_state.c for bits, ack, latch, levels, accept-matrix, entry-state, slot, reenter,
priority, schedule, status; case ids pair-a, pair-a-four-frames, frame-wrap, phase-1, unmask, uncleared, iml4, l6-imask6,
slot, irl6-wins-tie-with-tmu6, level6-imask5 are present in that file.

Excluded equivalents:
- fire-order-swap: equivalent. tmu_fire touches only tmu_* fields and tmu_refresh; holly_fire touches only holly state;
  the level choice runs after both.
- host-holly-read-refusal-removed: equivalent. db_read_memory resolves with allow_system = 0, and the Holly arm needs
  allow_system != 0, so the Holly kind is unreachable there.
- status-split-form: equivalent. With d = 200q + r, d*27/200 = 27q + floor(27r/200) exactly; they differ only on 64-bit
  overflow of d*27 (d above about 6.8e17).

## 3. Asymmetry data

Verified: pair words decode to the stated out/in (0x15=21 out, 0x104=260 in, 0x208=520, 0x105=261, 0x258=600, 0x1A=26);
in != out for every pair except the exempted symmetric-trap control; IMASK rows give each level an enter/not-enter pair
with distinct level and imask; the C file uses SUITE_PAIR_C 0x00150105, load words 0x020C/0x0359, and the iml addresses.

## Findings

F1 (medium) holly_asymmetry.json loads: every pinned load is 858 columns, a multiple of 3. The two non-multiple cases
(col859-*) are only "planned". By the mutant file's own reasoning, ceil-plus-25 cannot be killed by any pinned case, yet
holly_mutants.json marks it status "existing-code" with case col859-out26-before (a case id absent from the C tests).
Fix: mark ceil-plus-25 as pending until the rounding case lands (lands_with "rounding-case", as pair-d and col859 already
do), or make the metadata lint reject an existing-code mutant whose case id is not yet in the C suite.

F2 (low) mask_rows: iml2/iml4/iml6 all carry iml 0x00000008, so the "distinct IML values" property fails and is covered
only by the exemption iml-values-distinct (separation by address and INTEVT). Acceptable but weak; add one row with mask
0x10 (vblank-out) or distinct masks per level so a mask-array mix-up is also visible in the value.

F3 (low) sentinels: only suite_ack_words has sentinels, all eleven 0xFFFFFFFF, exempted as non-uniform by final-value
comparison. Fine if the exemption is lint-enforced against the real test values; record that the other fifteen arrays have
no sentinel by design.

F4 (medium) stop-table gaps against ROADMAP criterion 1:
- ISTEXT/ISTERR: criterion 1 lists "ISTEXT and ISTERR sources" among accesses that end as an unsupported stop. The table
  has the mask words (ext/err) refusing, but ISTEXT and ISTERR themselves are accepted-ignored writes. Either add that
  decision to the phase record as a deliberate deviation or add a refusing row/Core rule.
- Unaligned 4-byte LOAD of a Holly word (0xA05F6902 load) is missing; only a store is covered, and the load arm has its own
  alignment test.
- Sub-word and unaligned accesses are tested on ISTNRM only. Add at least a byte store to SPG_STATUS and a word load of
  SPG_LOAD (cheap, same producer).
- SPG_CONTROL load (interlace read) and IML2/IML4 bit 5 (HBlank bit on the other levels) are missing; only SPG_CONTROL
  store and IML6 bit 5 are present.
- LOAD with FB_R_CTRL never written (fresh cfg_1 is 0, so bit 23 is clear) is the common case after the clock rule lands
  but is only implied; add an explicit row. Add a vcount-523 LOAD row for the lower side of the progressive-class rule.

F5 (medium) mutant gaps. The retained lane has no mutant for the refusal logic that the stop table pins, except
retime-accepted. Suggested additional mutants, each with an exact-once anchor in src/db_holly.c unless noted:
- `if (index == 8 ||` removed (STATUS write accepted; killed by status-write).
- `(value & ~UINT32_C(0x18)) != 0U` weakened (killed by iml6-bit5, iml2-bit0, iml4-bit31).
- `(value & ~UINT32_C(0x03ff03ff)) != 0U` removed (killed by stray-load-bits / stray-vint-bits).
- `<= vcount` to `< vcount` in spg_accept (killed by a LOAD with a line equal to vcount).
- `machine->state.retired + 1U` anchor change (killed by the status and schedule rows).
- src/dreamblast.c `machine->video != 0U` replaced by `1U` in the Holly window: old-profile-holly-window only reaches
  the scene profile, so the program and diagnostic profile rows have no killer.
If the lane must stay near 22, replace the weakest of the 19 (imask-changed-on-accept and tmu-first-fire-dropped are
valid but cover paths already pinned by entry-state and priority) rather than leaving the refusal paths uncovered.

F6 (low) holly_stops.json "source.function" mixes two meanings: the deciding function (spg_accept, holly_write,
resolve_memory) for most rows and the stop-setting function (write_bus for clock-bit-cleared-running, db_run for
istnrm-unaligned-store). The stop code is always assigned in write_bus (Holly arm) or the db_run store/load arms. Fix:
state in the file note that "function" names the deciding refusal, or add a second field for the stop-setter.

F7 (info) Several referenced case ids do not exist in tests/test_holly_state.c yet (different-load-running,
scene-istnrm-store, coincide-tmu-higher, reset-mid-frame, col859-out26-before); they are scheduled for plans 23-03, 23-05
and 23-06. Those mutants should not be counted as killed until the groups land. test_holly_metadata.py is the place to
enforce that the plan that lands each case flips its status.
