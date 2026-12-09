# Phase 24 Outside gate input record

BASE p24-02 1ff084877cd8b934489f63bb8b27a66fe29bb012

Date: 2026-12-05. Plan 24-02. No Core edit in this plan (`git diff --quiet 0eae4d0 -- src include` exits 0).

## Pins

PIN source 285ac80abe97390f05ad8cc79a5cb732e162d48c4eb02fc1051cfbbb496f2de1
PIN reference-image 2d256cda9325921a22a6f5ce2c8a4598b855fb74c43ccf329ce2985f29410732
PIN relinked-image c22afc92590561e742b90e72ff69e86fd7128eab2bfde3bb123739864b671c25

- Source: 6,466 bytes, URL and page pinned in tests/fixtures/sh4/outside_video.json. Measured: the retained Phase 22 copies installed by hash into the ignored build directory; size, source hash, page hash and the three licence phrases all matched. No network fetch was made.
- Licence quote (the page's own sentences, spelling as on the page): "The sofware in this section is in the Public Domain . This means that I make no copyright claim for it, and that there is no license that restricts its usage." Legal effect: unknown in every jurisdiction.
- Tool identity: GNU binutils 2.47.20260726 from the retained pinned prefix; as, ld, objcopy and objdump hashes match the record.
- Recipe reproduction (measured): `as -little`, `ld -EL -Ttext 0x8c010000`, `objcopy -O binary -j .text` gives 592 bytes with the Phase 22 hash above. Reproduced.
- Host image, assembled from the pinned source (measured): image base 0x8C0000B4 (font vector), stub 0x8C0000B8, stub literal 0x8C0000C0, font table 0x8C0000E0 (289 glyphs of 36 bytes, original art), code address 0x8C002990 (16-aligned; relinked text VMA 0x8C002990, 592 bytes), total 11,052 bytes. Phase 22 image hash and relinked image hash differ and are both recorded above.

## Red run (measured, unmodified Core, video profile, public API)

RED: stop=unsupported-opcode pc=0x8c002994 opcode=0x201b retired=2

Opcode 0x201b is OR Rm,Rn, the first program-only form; observed before any Core edit.

## Model expectation (from the independent model only)

Expected VRAM image 614,400 bytes, SHA-256 27c12cd447c7d8c394d1e44efdae0a502c2cba7e5d8acc7395581f968fb878a5. Controls, each different:

- reversed-bit-order 277714d2fd71fdf91da7b22ae42a78d7f837950bf71530e6644674a3d9e8685b
- off-by-one-character-cell cd5438622cfa52a5fd2af3a7569c9c1d77d3b5ee7a5434e78fa2879117679ac7
- blank-at-287 eb5d08fd46eda28aede9a121c0b9335cb8a36456273f57ee0890239593a142a0
- ascii-minus-31 fd14d9ca61065720537d4932f4464bf55307af3ee218f713f0fc125b07ba93a3
- coloured-ink-7fff d17c5a3eaae2b074bb4b3a9cb76e8323b9bdb8f5ee4a75777a9fea7da406f548
- coloured-ink-7c00 81806da110afe928d62bdd7a9d4c4076f649789d28d1c735374d24ef93a1eaf8

Image-side controls (wrong table pointer, scene profile) are implemented in judged mode of the tool and have not been run; they need the Core change of plan 24-03.

## Admitted rows and declared rules

The admitted row list (22 mask and match pairs) and the declared rules (font vector, exit rule, uncached alias, cache control value, cable port, PREF rule, register sequence and its two conditions) are the rows of tests/fixtures/sh4/outside_video_literals.json. Observation: the disassembly of the relinked image confirms the listed mnemonics (or, and, sts, lds, bsr, jsr, rts, mova, bt.s, cmp/gt, cmp/ge, shll, shll2, shll8, shlr8, shll16, rotl, rotr, mov.b, pref). It also shows bf.s, bra, jmp, xor, swap.b, shld and muls.w; which of those are executed was not traced here, so plan 24-03 must confirm each executed form against the red-run sequence. Unknown: the exact executed set beyond the first two retired instructions.

## Time box

The time box spans plans 24-02, 24-03 and 24-04: one red-first Core commit, one mutant round, no extension. Drop triggers and drop actions are as recorded in the phase context. No trigger fired in this plan.

## Invariants

- No tracked file has the source, Phase 22 image or relinked image hash (checked by the verify command below).
- No tracked product file holds a listing label.
- build-outside-video and build-p22-video are untracked (ignored).

GATE INPUTS: READY

## Red record (plan 24-03, unmodified Core, outside group committed first)

- `db-holly-state --group outside` first failing line: `FAIL group=outside case=cable-long-after-reset tests/test_holly_state.c:808: db_run(machine, budget, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == budget` (the first case: the cable port long read stops the video profile). Exit 1.
- `python3 -I tools/outside_video.py run --runner build-p24/db-outside-video-run` prints `NOT RUN: declared exit not reached in both runs` and exits non-zero.

## Core step (plan 24-03)

Measured: the judged run printed `PASS: outside_video_run exit=fetch-fault pc=0 vram=27c12cd447c7 reset=equal controls=2/2 rejected`: the video profile reached the declared exit (fetch fault at 0) in the first run and after db_reset, both VRAM digests equal the model expectation fixed in plan 24-02, the wrong-table-pointer image gave a different digest and the scene-profile run did not reach the exit. `db-holly-state --group outside` passes (879 checks). No model, glyph or expectation edit; the model digest was not touched.

Measured, executed-form check: a one-instruction-at-a-time trace of the relinked image on a Core admitting the listed rows (163 distinct executed words, ending in the fetch fault at 0) executes every one of the 22 listed rows at least once. The disassembly forms named in plan 24-02 resolve as follows: bf.s, bra, jmp and shld are executed and are existing scene rows; xor, swap.b and muls.w are not executed (data after the program end). No row outside the 22 is needed.

Note on the deciding function: under the ordered-sequence design the deciding function for the Phase 23 rows sof2-store, border-store and spg-control-store moves from resolve_memory (an unmapped address) to write_bus (the sequence cursor and value rule); their pinned fixture rows and stops are unchanged (all three still stop STORE_FAULT on a fresh video instance) and the Holly metadata test passes.

CORE COMMIT: 618f5d4eece193a1b18cff6798e3108e0d5c733b total=3003 delta=+47

## Mutant round (plan 24-04, pass branch, one round, no fix round needed)

Thirteen named mutants of the gate code were added (group outside, status existing-code, exact-once anchors, 12 in the Core C files and 1 in the internal header alias rule) and run once, alone, after the Core commit with no Core edit. Each was killed by the named case:

- outside-rows-scene-profile: admitted-alu
- outside-rows-all-program: unlisted-div0u
- outside-alias-program-only (anchor in src/db_internal.h alias_view): alias-fetch
- outside-ccr-any-value: cache-control-other-value
- outside-cable-word-nonzero: cable-word-reads-zero
- outside-cable-long-not-stored: cable-long-last-written
- outside-cable-long-not-reset: cable-long-cleared-by-reset
- outside-cable-in-scene-profile: cable-scene-load
- outside-seq-cursor-ignored: sequence-border-first
- outside-seq-value-unchecked: sequence-first-wrong-value
- outside-seq-sof2-condition-dropped: sequence-sof2-before-control
- outside-seq-size-condition-dropped: sequence-later-word-before-size
- outside-seq-cursor-not-reset: sequence-accepted

The 32 earlier mutants and 8 of 8 self-controls were judged as before. Measured: ctest of holly_provenance and holly_mutation_lane passed (lane 19.64 s native on a quiet host); the verbatim result line, captured from a second run of the same lane on the unchanged tree (18.68 s):
PASS: holly_mutation_lane baseline=pass killed=45/45 self-controls=8/8
LANE SECONDS: native=19.64 bound=60 mutants=45
MUTANT ROUND: 13/13 killed

## Verdict

OUTSIDE GATE: PASSED (core delta +47 lines, total 3003, mutants 13/13 killed)
