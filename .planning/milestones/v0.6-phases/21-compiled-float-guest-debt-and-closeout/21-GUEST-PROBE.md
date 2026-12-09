# Phase 21 Plan 03: compiled float guest probes, red runs and flag decision

Pinned compiler: build-phase9/prefix (GCC 16.2.0 sh-elf). Probe sources live in a private scratch directory and are not committed.

## Task 1 probes (2026-12-05)

Probe source: volatile operand table read through a `const volatile float *`, two inline `lds Rm,fpscr` writes, a divide of two volatile loads, a square root builtin, volatile stores of the results.

- (a) image sha256 prefix, current flags: 517a12ce822c4594 (with the divide only: 998541f15fbcb74df053ed017191a394a081ebff06bdfc6349b3250136a550ce)
- (a) image sha256 prefix with `-frounding-math` added: identical to the current-flags image in both probe shapes (byte-identical).
- (a) with `-fno-fast-math` added: the divide-only shape is byte-identical, but the square root shape fails to link (`undefined reference to sqrtf`): the builtin becomes a library call. Never used.
- (b) listing order for the divide probe: `lds r1,fpscr` (8c010012), the two operand loads `fmov @r1,fr1` / `fmov @r1,fr2` (8c010016, 8c01001a), `fdiv fr2,fr1` (8c01001e), the result store `fmov fr1,@r1` (8c010020). The divide lies after the status register load. The ordering is held by the volatile operand loads placed after the asm (memory clobber) and the volatile result store; the real guest listing is re-checked after the pin.
- (c) `nm -u` on the probe images: empty.

FLAG DECISION: add `-frounding-math` to FLOAT_FLAGS (probe image byte-identical with and without it; `-fno-fast-math` never added; tools/sh4-toolchain.json untouched)

## Task 1 red runs

Edited consumer (7 result words, divide word typed from the regenerated literals) compiled by hand against build/libdreamblast_core.a and run on the Phase 19 admitted image (368 bytes, not yet computing the divide):

RED RUN 1: exit=77 semantic_mismatch: line 70 word(stored+4U*i)==expected[i]

The first six words of that image equal the literals, so the failing index is 6 (the divide word the old guest never stores).

Second red line: `python3 -I tests/test_float_guest.py --group provenance` fails before the guest is edited, with `identity_mismatch: float source` (the pinned source hashes no longer match the edited consumer; the fixture oracle comparison is behind it and also differs from the regenerated literals).

RED RUN 1b: provenance exit=1 identity_mismatch: float source

## Task 1 green runs

Listing of the widened Task 1 image (396 bytes, FLOAT_FLAGS now with `-frounding-math`): the second `lds r3,fpscr` is at 8c010066, the divide `fdiv fr2,fr1` at 8c010092, after it; `nm -u` is empty.

GREEN RUN 1: scratch consumer on the 396-byte image exit=0, retired=4570; ctest installed_consumer, float_guest_provenance (`PASS: float_guest provenance controls=12`), float_guest_admission and float_guest_contract (`controls=6/6`), tier_contract, evidence_contract and float_literals all passed. The 396-byte image divide word is 0x3fa38511 in both the installed and the relocated lane.

## Task 2 probes and red run

- Operand search: one deterministic stream per form (seed XOR stream index x 0x9E3779B1); selected words are printed by `python3 -I tools/float_guest.py search` and pinned in the provenance suite.
- FLDS then FSTS: one asm statement `flds %1,fpul` / `fsts fpul,%0` with outputs and inputs in float registers and the clobber `fpul`; GCC accepts the clobber and emits `flds fr1,fpul` then `fsts fpul,fr1` (listing offsets 0x198 and 0x19a of the 804-byte image).
- FTRC and FLOAT lower to `ftrc fr,fpul` + `sts fpul,rn` and `lds rm,fpul` + `float fpul,fr`, both in the scene decode set. The fused builtin lowers to `fmac` (FR0 form) and the unfused canary to separate `fmul` and `fadd` with `-ffp-contract=off`.
- Compare word, first attempt: the sum of shifted boolean values lowers to `movt` (word 0x0029), which the scene decode set does not contain (admission named it: `word 0x0029 is not decoded in the scene profile`). The scene profile also lacks the or, and, shift-by-one, negate-with-carry and subtract-with-carry forms, so no branch-free boolean-to-integer sequence exists in the decode set; the compare word is therefore built from six forward conditional branches (`bf`, decoded) each adding a constant to the volatile result word. This is the one deviation from the plan's branch-free wish and is recorded in the summary.
- Integer operand: a displacement load of the integer from the operand table (`mov.l @(52,r1),r3`, word 0x531d) is not decoded either, so the conversion integer is a separate `static const volatile` word loaded through a literal-pool address (`mov.l @r1,r3`).
- Out of line code: GCC placed the greater-than compares (`fcmp/gt`) in a block reached by the `bf` after the equality compare (reachable, covered by admission).
- Flag probe on the full guest: `-frounding-math` stays in FLOAT_FLAGS; the image is built and admitted with it (804 bytes), `nm -u` empty.

RED RUN 2: exit=77 semantic_mismatch: line 94 word(stored+4U*i)==expected[i]

The edited consumer (21 words typed from the regenerated literals) run on the Task 1 image (396 bytes; words 0 to 6 computed, word 7 square root never stored) fails at index 7.

## Task 2 retired bound

The retired count of the run is 4710; the straight-line preamble is at most 216 instructions plus the four tile loops (about 4480), about 4700 in all, doubled about 9400, rounded up to a power of two: 16384, kept (float_guest.py, the consumer bound and the fixture max_retired are equal).

## Task 2 green runs

GREEN RUN 2: scratch consumer on the 804-byte image exit=0 (all 21 words and the four tiles equal the model-derived literals; wrong-ulp and wrong-rounding exit 77); ctest float_literals, installed_consumer, tier_contract, evidence_contract, float_guest_provenance (controls=12), float_guest_admission, float_guest_contract (controls=6/6) passed in 6.12 s.

## Task 3 disassembly evidence (804-byte image, words counted from the image start, reachable words only)

First word index of each form: FADD 0x2a, FSUB 0x2f, FMUL 0x35, FDIV 0x5b, FCMP/EQ 0xad, FCMP/GT 0x10d (a block reached by the branch after the equality compare), FMAC 0x65, FSTS 0xcd, FLDS 0xcc, FLOAT 0x6a, FTRC 0x96, FNEG 0x9d, FABS 0xa3, FSQRT 0x5f, FLDI0 0xbc, FLDI1 0xc3. Support forms: float register load first at 0x26, float register store first at 0x2b, status register load first at 0x21.

`sh-elf-nm -u` on the linked image: empty. Call, link-register save and sleep words among the reachable words: none (admission refuses them on build, admit and verify). The scene decode union accepts every reachable word of the image.

Control reverts, each run once on a scratch copy of the suite: with the float literal rule widened, `non-volatile float literal: was not rejected`; with the include rule disabled, `include: was not rejected`.

## Plan 21-04 Task 1: determinism contract

Contract (written for the three modes, the consumer's unknown-mode refusal being the red state): each mode takes the admitted image (fourth argument split, reset or two-instance), first runs the guest one retired instruction at a time until the completion word first shows (R retired), and checks that baseline observation (snapshot, completion word and 21 result words, whole 320 by 240 frame) against the hard-coded literals. Every later run is compared with the baseline at exactly R retired instructions, byte for byte on all three parts, and must also equal the literals.

- split: db_reset, run s, run R minus s, for s in 0 to 48, every 37th value up to R, R minus 1, R, and each status register load boundary count minus 1, count and count plus 1.
- reset: after the baseline run db_reset must restore the initial snapshot (zero retired, entry pc) and read the completion word and result region as zero (no frame is valid right after a reset, so only the snapshot and the region are compared there); a run to R then equals the baseline; the same after a reset in the middle (R/2).
- two-instance: instance one runs to R/2, instance two is then created and loaded, both advance in slices of 17 and 5 retired instructions with exact budgets to R, and both equal the baseline and each other.
- Success prints one JSON line (schema, status, mode, image_bytes, core_identity, observations, checks) and exits 0; a mismatch prints `semantic_mismatch: <what> mode=<mode>` and exits 77.

RED RUN 3: split exit=64
RED RUN 3: reset exit=64
RED RUN 3: two-instance exit=64

(The three runs are the scratch-compiled unchanged consumer on the admitted 804-byte image; the usage refusal is the unknown-mode code. They were taken before the consumer edit.)

Deviation recorded: the opcode field of a run result is set only on a fault stop (src/db_cpu.c), so it cannot name a status register load on a budget stop. The consumer reads the instruction word at the program counter before each single step instead (mask 0xf0ff, match 0x406a).

Status register load boundaries (retired count after the load): 34, 57, 119. The split list therefore contains 33, 34, 35, 56, 57, 58, 118, 119 and 120 (the first three also lie in the dense range). R is 4710.

GREEN RUN 3: split checks=183, reset checks=3, two-instance checks=3 in both lanes (installed and relocated); `PASS: float_guest provenance controls=24`; ctest installed_consumer, float_literals, tier_contract, float_guest_provenance, float_guest_admission, float_guest_contract passed (6 of 6, 6.63 s); the consumer builds warning-free with -Wall -Wextra -Wpedantic -Werror in the installed tree; admitted image hash unchanged (fixture diff moved only the consumer source hash).

## Plan 21-04 Task 2: diagnostic modes, mutants and the sixteen control lines

RED RUN 4: diagnostic-load exit=64
RED RUN 4: diagnostic-float exit=64

(The unchanged consumer of the Task 1 commit on the admitted 804-byte image: the unknown-mode usage refusal.)

Consumer outcomes after the edit: diagnostic-load `profile_refused: db_load status=1 image_bytes=804` exit 76; diagnostic-float (eight byte probe, first word 0xf000 FADD FR0,FR0) retires in the scene profile and stops in the diagnostic profile with `unsupported_instruction pc=8c010000 opcode=f000` exit 75.

Contraction evidence: FMAC words in the admitted 804-byte image 2 (equal to the two fused calls of the source: the macro holds one call and is used twice); in the contraction mutant (-ffp-contract=fast) 4.

Mutants (all under the controls directory, never in the admitted guest directory, which still holds seven files):

- contract-fast: 800 bytes, sha256 prefix 1738903500a10941; first wrong word index 10 (the unfused canary became fused)
- nearest-only: 784 bytes, sha256 prefix 4fbf141987613ee2; first wrong word index 3 (the toward-zero add holds the nearest value)
- phase-swapped: 804 bytes, sha256 prefix e4837e12f891c5c9; first wrong word index 0 (the first phase runs toward zero)
- unsupported (FIPR word first): 804 bytes, sha256 prefix fd47e59163aac49c

GREEN RUN 4 (ctest float_guest_contract, both lanes, 0.41 s):
CONTROL float installed-wrong-ulp reason=semantic_mismatch exit=77
CONTROL float installed-wrong-rounding reason=semantic_mismatch exit=77
CONTROL float installed-diagnostic-load reason=profile_refused exit=76
CONTROL float installed-diagnostic-float reason=unsupported_instruction exit=75
CONTROL float installed-unsupported reason=unsupported_instruction exit=75
CONTROL float installed-contract-fast reason=semantic_mismatch exit=77
CONTROL float installed-nearest-only reason=semantic_mismatch exit=77
CONTROL float installed-phase-swapped reason=semantic_mismatch exit=77
CONTROL float relocated-wrong-ulp reason=semantic_mismatch exit=77
CONTROL float relocated-wrong-rounding reason=semantic_mismatch exit=77
CONTROL float relocated-diagnostic-load reason=profile_refused exit=76
CONTROL float relocated-diagnostic-float reason=unsupported_instruction exit=75
CONTROL float relocated-unsupported reason=unsupported_instruction exit=75
CONTROL float relocated-contract-fast reason=semantic_mismatch exit=77
CONTROL float relocated-nearest-only reason=semantic_mismatch exit=77
CONTROL float relocated-phase-swapped reason=semantic_mismatch exit=77
PASS: float_guest_contract installed relocated controls=16/16
PASS: float_guest provenance controls=25
