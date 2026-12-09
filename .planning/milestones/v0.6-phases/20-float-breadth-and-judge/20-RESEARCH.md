# Phase 20: Float Breadth and Judge - Research

**Researched:** 2026-12-05
**Domain:** SH-4 single-precision (PR=0) FPU forms, SR.FD exception, exact-rational model, vector-judge ledger, mutation lane (portable C, Python stdlib)
**Confidence:** HIGH for encodings, FD exception, NaN, FTRC, FMAC rounding (manual read this session); MEDIUM for ledger counts (prototype, to be frozen by plan 1); LOW for FLUSH-RULE order (not separable)

Provenance tags used below: **[MANUAL]** read this session in the SH-4 Software Manual (Renesas REJ09B0318-0600 Rev 6.00, text extracted locally with pdftotext, fetch-only, nothing copied into the repo); **[REPO]** opened and read this session; **[PROTO]** computed this session by throwaway Python prototypes kept in the scratchpad, not in the repo; **[INFERRED]**; **[UNVERIFIED]**/**[ASSUMED]**.

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions
Copied in substance from `20-CONTEXT.md` (read this session); the planner must read that file for the verbatim text. Headlines:
- Plan 1 writes no Core code: form list, per-form evidence route, ledger predictions, model extension (div, sqrt via `isqrt`, fmac, float, ftrc, neg, abs, compare, ldi), model-vs-corpus cross-check; predictions frozen from encoding and initial state only, never from a Core run.
- Batches (one Core change, one lane re-run, one line check each): **A** = FD exception + FCMP/EQ, FCMP/GT, FLOAT, FTRC, FABS, FNEG, FLDI0, FLDI1, FLDS, FSTS; **B** = FDIV, FSQRT; **C** = FMAC last. Shared round-and-pack helper extracted at the start of batch B. Mask-based decode rows. Integer judge hash, float lane and pins re-run after every Core change.
- Pipeline: NaN screen, denormal operand flush (DN=1), exact computation, single rounding, result flush. Canonical NaN H'7FBFFFFF; NaN payload patterns ledgered, never rewritten. Cause/flag bits never set (CAUSE-CLEAR deviation re-asserted); enable bits stay refused. FLUSH-RULE: flush after rounding stays the ledgered default plus one edge literal, both variants kept in the model.
- FTRC of NaN: default H'7FFFFFFF in CONTEXT (to be confirmed against the manual; see Open Questions, now resolved differently).
- FD exception: every FPU-space instruction with SR.FD=1 raises the general exception at VBR+H'100, EXPEVT H'800 (H'820 in a delay slot), detected at decode before any read or write, priority over unsupported stop and FPSCR screen; SPC = instruction address (branch address in a slot), SSR=SR, SGR=R15, MD/RB/BL set, FD and IMASK unchanged; SR.BL=1 at entry stays an unsupported stop. Phase 19 tests that pin FD=1 as unsupported are repinned.
- Judging: all 13 in-lane files move to judged as forms land; 6 refused-form pins stay refused; 11 PR=1 files stay excluded by name; first matching rule wins; `nan-pattern` and `ftrc-disagree` rules plus a `disagreements` list with pinned counts; amendments after freeze are their own commit with a reason; independent oracles with no host float and no shared code.
- Mutation lane: textual exact-once anchors, shared helper factored out (not a fourth copy), baseline / zero-match / two-match / unchanged-anchor / 1-ulp controls, exit code and `FAIL group=` both required; named mutants rounding, denormal, fd-exception, nan, fmac plus one extra cheap mutant per group.
- Determinism group: full-state hashes equal across split budgets (1, 3, 7, N-1), reset and re-run, two interleaved instances; source scan forbids mutable static data, `fma`, `isnan`, `fenv`, `float`, `double` in float code.
- API revision 6 stays; no header change, no new stop value; public text has no requirement IDs or planning paths.

### Claude's Discretion
Exact plan split inside each batch, helper names, test file layout. (Decided autonomously: about 10 plans in about 7 waves; FD check once at the FPU decode arm; anchors and counts in pin tests and the required-controls ledger; exhaustive boundary plus fixed-seed generated sweep kept as source.)

### Deferred Ideas (OUT OF SCOPE)
PR=1, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, FPSCR enable bits and arithmetic exception traps, new public API, the compiled float guest extension (Phase 21), double precision, MMU, cache, Holly, ELF, disc, BIOS, hosted CI, physical hardware.
</user_constraints>

## Project Constraints (from CLAUDE.md / AGENTS.md)

- Portable C; one deterministic machine; host owns clocks, files, input. Dependencies small and justified: this phase adds none.
- SH-4 floating point is modelled from evidence; integer-only policies from other projects do not transfer.
- Disc/container/firmware/save imports are untrusted bounded input; no committed or redistributed third-party binaries or data without documented permission. Here: third-party corpus stays fetch-only, no protected manual text or vector data is committed.
- Unsigned local builds; no administrator prerequisite for core build or test.
- Launch automated apps and tests in the background by default; foreground only with a stated need.
- Public artifacts are self-contained: no private paths, planning vocabulary, requirement IDs.
- Keep owner decisions, recommendations, measured results, source observations and unknowns distinct. Name the blocker and next actor at each handoff.

<phase_requirements>
## Phase Requirements

Descriptions read from `.planning/REQUIREMENTS.md` this session.

| ID | Description (short) | Research Support |
|----|---------------------|------------------|
| FPU-01 | Execute FADD..FSTS single precision in scene and program profiles; diagnostic keeps refusing | Encodings table, decode-row plan (7 rows), Batch A/B/C order |
| FPU-03 | Results follow a model written first: reset FPSCR, mask, RZ/RN, flush, SH-4 NaN, canonical output, FMAC once, manual FTRC saturation | Model extension, manual quotes, literals list |
| FPU-05 | SR.FD=1 raises general FPU-disable at H'800 / H'820 with entry state, from manual-cited values | FD hook design, manual quotes |
| FPU-06 | Identical results across split budgets, reset, two instances; no global state or host float | Determinism group, source scan |
| FVEC-02 | Every executed form compared bit for bit or ledgered with rule, citation, pinned count | Ledger design, predicted counts |
| FVEC-03 | Own manual-cited literals for thin or wrong corpus areas incl. double-rounding FMAC | Literal list (prototype values) |
| FVEC-04 | Retained mutation lane with named mutants each killed by its group; 1-ulp-wrong expected fails | Mutation lane design |
| FVEC-05 | Counted totals reported as agreement with an emulator-generated subset, never hardware accuracy | Reporting wording, docs |
</phase_requirements>

## Summary

All thirteen in-lane forms are implementable with small exact-integer routines on top of a shared round-and-pack helper; no new package is needed. The manual settles the open recalled points: FTRC of any NaN returns H'80000000 (not H'7FFFFFFF as CONTEXT defaulted), positive overflow and +INF return +MAX (H'7FFFFFFF), the FD exception numbers and entry pseudo-code are explicit, and FMAC is rounded once. The corpus records agree with an independent exact-rational model for every form except two groups that the ledger must name: FTRC positive out-of-range (6 records, corpus disagrees with the manual's +MAX) and NaN patterns (23 records: 22 FSQRT, 1 FMAC in the prototype order).

The flush order (before versus after rounding) is still not separable by the corpus, so FLUSH-RULE stays an owner-visible OPEN item with the Phase 19 default. The decode plan needs seven mask rows and has no overlap with existing or later-phase forms. Core growth is the main risk: 2569 lines now, stop 3150, warn 2835; the CONTEXT estimate of about +245 lands near 2815, under the warn level but with little spare.

**Primary recommendation:** Follow the CONTEXT batch order. Plan 1 freezes model, rule table and predictions (below) without touching the Core. Use the manual-confirmed FTRC rule (NaN gives H'80000000) and ledger the 6 FTRC positive-overflow records as `ftrc-disagree`.

## Architectural Responsibility Map

| Capability | Primary Tier | Secondary Tier | Rationale |
|------------|-------------|----------------|-----------|
| Float arithmetic and conversion bits | Core (`src/db_fpu.c`) | `src/db_cpu.c` dispatch | Pure binary32 integer routines, no machine state |
| FPU decode rows, FD check, exception entry | Core (`src/db_cpu.c`) | existing `enter_exception` | One check at the FPU arm, reuse TRAPA-style entry |
| Expected values, ledger predictions | Python tools (`tools/float_model.py`, `tools/float_census.py`) | `tools/vectors.py` | Exact rationals, independent of Core and corpus decoder |
| Vector judging and counts | C harness `tests/vector_judge.c` | `tools/vectors.py` | Existing split: Python rules and pins, C executes |
| Mutation lane | `tests/` lane script plus shared helper | pin tests, required-controls ledger | Existing textual anchor pattern |
| Public text | `docs/verification.md`, README | -- | Agreement-not-accuracy wording |

## Standard Stack

### Core
| Library | Version | Purpose | Why Standard |
|---------|---------|---------|--------------|
| Portable C (project edition, C17) | project toolchain | Core float routines | Project rule; no host float, no `fma` |
| Python 3 stdlib (`fractions`, `math.isqrt`) run as `python3 -I` | 3.15.2 locally [REPO env probe] | Oracle model | Exact rationals; CONTEXT-locked |

### Supporting
| Library | Version | Purpose | When to Use |
|---------|---------|---------|-------------|
| CMake / ctest | 4.4.3 locally | Suite registration | Registering new suites |
| Apple clang | 21.0.0 locally | Native build | Background builds |

**Installation:** none. **Package Legitimacy Audit:** no external packages are installed by this phase; audit not applicable. The corpus is fetched by the existing fetch-only lane (hash-pinned), not installed.

## Integration Points [REPO]

- `src/db_fpu.c` (98 lines): `fpu_add`, `fpu_mul`, preconditions no NaN or denormal, flush after rounding, `FPU_GUARD_BITS 32`. Aliased in `src/db_internal.h` lines 108-109 (`#define fpu_add db_fpu_add`) with prototypes at 173-174: new routines need the same alias and prototype lines.
- `src/db_internal.h:20-29` FPSCR constants: `DB_FPSCR_MASK 0x003fffff`, `DB_FPSCR_DN 0x00040000`, `DB_FPSCR_RM 3`, `DB_FPSCR_INITIAL 0x00040001`, `DB_FPU_CANONICAL_NAN UINT32_C(0x7fbfffff)`. `DB_SR_INITIAL 0x400000f0`; no `DB_SR_FD` constant is defined in this header (grep showed none): add `0x00008000`.
- `src/db_cpu.c`: `execute_fpu` (~line 301), `arith_single` (line ~232 computes `fpu_mul(flush_operand(a), flush_operand(b), fpscr & DB_FPSCR_RM)` and `fpu_add(..., kind == 1U ? b ^ 0x80000000 : b, ...)`), the FD/PR guard near line 309, `enter_exception` (line 87), the TRAPA arm, the `DB_OP_FPU` arm (~1274), the `row_index == 0` unsupported stop, the `const had_pending` loop-end pc selection, the row table `db_rows[]` at line 375.
- Tests that currently pin FD=1 as unsupported and must be repinned in batch A: `tests/test_fpu_state.c:1226-1230` and `:1393` ("SR.FD=1 (H'8000): every pinned row word refuses..."), `tests/test_system_probe.c:65,75` (LDC R1,SR with H'400080F0 then a float word expected refused), docs lines `docs/verification.md:893-906`, `docs/compiled-guest.md:403-404`, `README.md:96`.
- Pin sites that move per batch: decode count `tests/test_system_probe.c:238` (`TABLE_ROW_COUNT == 174U`) and `:240` (`count_decoded(DB_ROW_SCENE) == 32708U`); `tests/serial_capture.c:751` (`program_count == 56074U && scene_count == 32708U && diagnostic_count == 14865U`); `tests/test_float_pins.py:33` `CUMULATIVE_ROWS = {'none': 154, 'tracer': 158, 'moves': 165, 'transfers': 174}` and `float_pins.json` stages; `tests/test_float_pins.py:315` `pinned_rows[20][2]` array size; `tests/test_scene_qualification.py:277,298` suite inventory; `tests/required-suites.json`; `docs/verification.md` inventory sentence; `tools/verification.py` LEDGER_PINS (last element `('75916c99...deb97', 383, 'added the float guest provenance, admission and contract control lines')`); `tests/required-controls.json` (383 entries live; the 374 in 19-LANE-RESULT is stale).
- Recipe-hash hazard [REPO, 19-REVIEW-FIX.md WR-03]: `tools/float_guest.py`, `tools/paced_guest.py`, `tools/compiled_artifact.py`, `tools/compiled_guest.py`, `tools/sh4-toolchain.json` are hashed into the built guest manifest (`RECIPES`, `tools/float_guest.py:40`). Editing any of them makes `installed_consumer` fail with `identity_mismatch: float recipe/tool/flags`. Phase 20 must not edit them. `tools/float_model.py` and `tools/vectors.py` are NOT in `RECIPES`, but `float_guest.py` loads both (`model`, `vectors`, lines 30-32) and uses `model.add/sub/mul` and `vectors.decode_rows/decode_row_words`; keep those function names and signatures stable. The guest scene decode set is built from `DB_ROW_SCENE` rows with `row['op'] != 'DB_OP_FPU'` plus `float_pins.json` rows (`tools/float_guest.py:159-176`), and `LATER_FLOAT` (lines 68-71) lists words the guest must not reach. Adding rows for Phase 20 forms does not alter the guest as long as `float_pins.json` rows (the 20 Phase 19 rows) stay the only pinned float words; do NOT add the new rows to `float_pins.json` `rows` without checking `scene_words()` and the guest image (a reachable-word check would not fail unless the guest uses the word, but the pinned-rows array in `tests/test_float_pins.py:315` is sized 20). Use a separate pin file (for example `float_breadth_pins.json`) for the seven new rows. [INFERRED from reading both files]

## Primary-source findings (manual, fetch-only)

Source: SH-4 Software Manual, Renesas REJ09B0318-0600 Rev 6.00 (Sep 13, 2006). Text extracted locally; no manual text is stored in the repo. Short quotes only.

**Encodings (Table, manual section 9 summary; each row also in its instruction page)** [MANUAL]
- `FLDI0 FRn  H'00000000 -> FRn  1111nnnn10001101`; `FLDI1 FRn  H'3F800000 -> FRn  1111nnnn10011101`
- `FLDS FRm,FPUL  1111mmmm00011101`; `FSTS FPUL,FRn  1111nnnn00001101`
- `FABS FRn  FRn & H'7FFF FFFF -> FRn  1111nnnn01011101`; `FNEG FRn  1111nnnn01001101` (sign flip)
- `FCMP/GT FRm,FRn  When FRn > FRm, 1 -> T  1111nnnnmmmm0101`; `FCMP/EQ  1111nnnnmmmm0100`
- `FDIV FRm,FRn  FRn/FRm -> FRn  1111nnnnmmmm0011`; `FLOAT FPUL,FRn  1111nnnn00101101`
- `FMAC FR0,FRm,FRn  FR0*FRm + FRn -> FRn  1111nnnnmmmm1110`; `FSQRT FRn  1111nnnn01101101`
- `FTRC FRm,FPUL  (long)FRm -> FPUL  1111mmmm00111101`

These equal the CONTEXT list (FDIV F003, FCMP/EQ F004, FCMP/GT F005, FMAC F00E; FSTS F00D, FLDS F01D, FLOAT F02D, FTRC F03D, FNEG F04D, FABS F05D, FSQRT F06D, FLDI0 F08D, FLDI1 F09D). The corpus record opcode word is `opcodes[1]` [REPO census reader] and the 13 file names carry the pattern.

**FTRC** [MANUAL, section 9.46]: "The rounding mode is always truncation." Constants `P_INT_SINGLE_RANGE 0x4effffff`. Special-case table: out of range positive gives "+MAX", negative "-MAX", +INF "+MAX", -INF "-MAX", **qNaN "-MAX", sNaN "-MAX"**, all marked Invalid; "When DN = 1, the value of a denormalized number is treated as 0." So FTRC(NaN) = H'80000000. This replaces the CONTEXT default H'7FFFFFFF. [PROTO] the prototype `ftrc()` returns H'80000000 for H'7FBFFFFF and H'7FC00000.

**NaN output** [MANUAL, section 6.2.2]: "Single-precision qNaN: H'7FBFFFFF"; with a NaN input "the output will always be a qNaN irrespective of the setting of the EN.V bit". The manual wording on invalid operation lists FDIV special cases (section 6.5): finite/zero gives infinity with DZ cause, zero/zero and INF/INF give "FPU Error"/qNaN. The exact text for the Invalid-enable-off case yields the canonical qNaN. [MANUAL, lines 6698-6703 and 6901-6903]

**FD exception** [MANUAL, section 5.6.2 items 11 and 12, pages 109-110]: general: "Source: Decoding of an FPU instruction* not in a delay slot with SR.FD =1"; "Transition address: VBR + H'0000 0100"; pseudo-code `SPC = PC; SSR = SR; SGR = R15; EXPEVT = H'00000800; SR.MD = 1; SR.RB = 1; SR.BL = 1; PC = VBR + H'00000100;`. Slot: "The PC contents for the preceding delayed branch instruction are saved in SPC" with `SPC = PC - 2; ... EXPEVT = H'00000820;`. Note: "FPU instructions are instructions in which the first 4 bits of the instruction code are F (but excluding undefined instruction H'FFFD), and the LDS, STS, LDS.L, and STS.L instructions corresponding to FPUL and FPSCR." Vector table (section 5.4) lists code H'800 and H'820 at VBR + H'100. Consequences: (1) the F-prefix rule means H'FFFD is not an FPU instruction (it stays an illegal-instruction case, unsupported here); (2) FD does not mask the reserved/undefined F-words in general: every F*** word except H'FFFD raises the FD exception, including words the Core would otherwise refuse as unsupported (priority per CONTEXT). (3) LDS/STS of other registers (MACH, PR etc.) are not FPU instructions. Manual also lists reset clearing FD (section 5.3.1 note 5).

**FMAC rounding** [MANUAL, section 6.4]: "Rounding is performed once in FMAC, but twice in FADD, FSUB, and FMUL." (The manual's phrase about FADD/FSUB/FMUL "twice" refers to a combination-instruction comparison; treat the FMAC "once" as the requirement and the FPU-03 text.) FMAC: `FR0*FRm + FRn -> FRn`.

**Rounding modes** [MANUAL, FPSCR RM field]: "RM = 00: Round to Nearest; RM = 01: Round to Zero; RM = 10, 11: Reserved". FSQRT page comment in the operation code: `dstf.f = sqrt(FR[n]); /* round toward nearest or even */` is pseudo-code using host sqrt and is not authority for RZ; the model rounds the exact root per RM and agrees with every in-scope corpus record [PROTO].

**Pair alignment (8 bytes)** [UNVERIFIED in this pass]: the manual passage found (section 3 operand rule) says only "a longword operand starting from a longword boundary (4n)... An address error will result if this rule is not observed"; no explicit 8-byte pair rule was located in the extracted text. Phase 19 rests on the corpus exclusion rule. This is out of Phase 20 scope (no new pair move) and stays an owner-visible known limit.

**FLUSH-RULE** [MANUAL]: the text states that with DN=1 denormal operands and results are flushed; it does not state whether a result that rounds up to the minimum normal from a value under it is flushed before or after rounding. Not settled by the manual or the corpus (below).

## Corpus counts for the 13 in-lane files [PROTO, read-only, python3 -I, counts only]

Each file holds 500 records (13 x 500 = 6500). The model used is the exact-rational prototype (div, sqrt via `isqrt`, fused fmac, to-float, ftrc, compare) with the Phase 19 flush-after-rounding default. Rule order in the prototype: FD set, reserved RM, DN clear, PR or enable bits, NaN pattern, FTRC disagreement. The real counts depend on the order of the existing `RULES` in `tools/float_census.py`; plan 1 must recompute the predictions with that order (first match wins) and freeze them. Treat these numbers as the expected shape, not final pins.

| Form | FD=1 | reserved RM | DN=0 | nan-pattern | ftrc-disagree | admitted |
|------|-----:|------------:|-----:|------------:|--------------:|---------:|
| FLDS | 258 | 135 | 49 | 0 | 0 | 58 |
| FTRC | 239 | 144 | 58 | 0 | 6 | 53 |
| FSTS | 226 | 138 | 56 | 0 | 0 | 80 |
| FLOAT | 251 | 122 | 62 | 0 | 0 | 65 |
| FNEG | 236 | 141 | 59 | 0 | 0 | 64 |
| FABS | 258 | 109 | 68 | 0 | 0 | 65 |
| FSQRT | 258 | 123 | 64 | 22 | 0 | 33 |
| FLDI0 | 242 | 127 | 72 | 0 | 0 | 59 |
| FLDI1 | 236 | 128 | 71 | 0 | 0 | 65 |
| FDIV | 204 | 138 | 78 | 0 | 0 | 80 |
| FCMP/EQ | 263 | 132 | 50 | 0 | 0 | 55 |
| FCMP/GT | 234 | 130 | 69 | 0 | 0 | 67 |
| FMAC | 238 | 132 | 72 | 1 | 0 | 57 |
| **Total** | **3143** | **1699** | **828** | **23** | **6** | **801** |

Check: 3143 + 1699 + 828 + 23 + 6 + 801 = 6500. PR/enable-bit exclusions: 0 for these files. [PROTO]

- All 801 admitted records agree bit for bit with the model; the model had no other disagreement. FTRC: the 6 positive-overflow disagreement records are all in `1111mmmm00111101_sz0_pr0.json.bin` at indices 206, 210, 359, 399, 402, 470 (ids by position, as the record reader enumerates). The corpus returns a value other than the manual's +MAX for these; the manual literal stands, the Core follows the manual, the 6 are ledgered under `disagreements`. [PROTO]
- NaN patterns (23): the corpus keeps a non-canonical NaN payload (or rewrites a NaN class) where the manual says canonical H'7FBFFFFF; those are `nan-pattern` exclusions, never rewritten (CONTEXT). They arise only in FSQRT (22) and FMAC (1) after the earlier rules. [PROTO]
- FDIV, FCMP, FLOAT, FABS, FNEG, FLDI*, FLDS, FSTS: zero NaN-pattern and zero disagreement records. [PROTO]
- Projected lane totals if the Phase 19 numbers hold [INFERRED]: Phase 19 lane `files=36 admitted=1121 excluded=16879 refused=13` (36 x 500 = 18000 records) [REPO 19-REGRESSION.md]; adding 13 files gives files=49, admitted 1121+801 = 1922, excluded 16879+5699 = 22578 (5699 = 3143+1699+828+23+6), total 24500. The `refused=13` entry is unchanged by this phase. Whether `ftrc-disagree` counts inside `excluded` or in a separate `disagreements` figure is a ledger-design choice; keep it inside `excluded` with its own named rule and also list ids in `disagreements` (see below).
- Rounding-mode split and the flush edge [PROTO]: the three variants (after, before, grid) produce identical bits on every admitted record in all 13 files; the corpus cannot separate FLUSH-RULE.

## Model extension and ledger design

### Model (`tools/float_model.py`)
Add, using `Fraction` and `math.isqrt`, no host float:
- `div(a, b, mode)`: classify operands (flush denormal operands under DN=1), special cases (finite nonzero / zero gives signed INF; 0/0, INF/INF give the canonical NaN; a flushed denormal divisor acts as zero), exact quotient rational, `round_pack`.
- `sqrt(a, mode)`: negative nonzero and -INF give the canonical NaN; sqrt(-0) = -0; +INF = +INF; exact root via integer square root of a scaled integer with a sticky remainder bit, then round per mode. RZ and RN differ (verified: sqrt(5)=H'400F1BBD RN versus H'400F1BBC RZ; sqrt(6)=H'401CC471 RN versus H'401CC470 RZ) [PROTO]. This gives a ready literal pair that kills a "RN used for RZ" mutant on FSQRT.
- `fmac(a0, am, an, mode)`: exact `FR0*FRm + FRn` in rationals, single `round_pack`; keep a `fmac_double` variant for the mutant oracle only.
- `to_float(int32, mode)`: exact signed integer to binary32 with the mode; never NaN or INF; result flush irrelevant (integers are normal or zero).
- `ftrc(x)`: flush denormal (DN=1), truncate toward zero, saturate: x >= 2^31 or +INF gives H'7FFFFFFF; x < -2^31 or -INF gives H'80000000; NaN gives H'80000000; the representable range checks use the manual constants `P_INT_SINGLE_RANGE 0x4effffff` (largest in-range positive; H'4F000000 and above saturate) and the negative bound H'CF000000 (exactly -2^31, in range, value H'80000000). Prototype: `ftrc(0x4EFFFFFF)=0x7FFFFF80`, `ftrc(0x4F000000)=0x7FFFFFFF`, `ftrc(0xCF000000)=0x80000000`, `ftrc(0xCF000001)=0x80000000`. [PROTO]
- `fcmp_eq`, `fcmp_gt` on flushed operands, +0 equals -0, NaN gives T=0, FRn unchanged. `fabs`, `fneg`, `flds`, `fsts`, `fldi0`, `fldi1`: bit edits and copies; FABS/FNEG do not canonicalize NaN or flush [CONTEXT lock; manual operation text is a plain bit operation].
- Keep `FLUSH_VARIANTS` ('after', 'before') and add the 'grid' variant already used by the prototype only if the Phase 19 cross-check expects it; otherwise keep the two existing variants. Every new routine accepts the variant parameter.

Cross-check rule: model-versus-corpus must be run per new form in plan 1 and the result recorded. Independence: no import from `tools/float_census.py` record decoding into the oracle expectations used by Core tests; shared code only in the record reader.

### Ledger (`tools/float_census.py`, `tools/vectors.py`, `tests/vector_judge.c`)
Mechanisms [REPO]: `RULES`, `RULE_FACTS`, `REFUSED_BY_DESIGN_REASONS`, `classify`, `judged_form`, `cross_check` in `tools/float_census.py`; `FLOAT_FORMS`, `FLOAT_STAGES`, `build_float_ledger`, `check_float_ledger`, `check_float_coverage`, `check_float_closure`, `judge_float_corpus` in `tools/vectors.py`; float rule enum, `classify_float`, `float_data_accesses`, `load_float_state`, `check_float_registers` in `tests/vector_judge.c`.
- Add two rule names, `nan-pattern` and `ftrc-disagree`, to the rule table in all three places (Python RULES, C enum and names, pins), each with a manual citation string and a pinned count; place them after the existing FD/RM/DN rules so those still match first.
- Stage the 13 files into the existing pending-stage machinery: batch A forms move out of `pending`, then B (FDIV, FSQRT) and C (FMAC); `pending=0` at the end. A form file with all records excluded must not count as judged (CONTEXT).
- Rule that FD=1 records are excluded by the existing FD rule: after batch A the Core raises the exception for FD=1 instead of stopping unsupported, but the corpus records for FD=1 still carry no comparable post-state; the rule stays an exclusion, citing manual section 5.6.2. [INFERRED]
- `disagreements`: a list of record ids (file name plus index) with a pinned count (6 for FTRC positive overflow, predicted). The lane fails if the count changes or an id is not found; the disagreement list must not hide an id inside `excluded` twice (count it once under the `ftrc-disagree` rule).

## Decode rows and overlap [PROTO + REPO]

Seven mask rows cover all 13 forms (7 rows added to the 174-row table, giving 181 of 255):
1. FDIV `mask F00F match F003`
2. FCMP/EQ and FCMP/GT: two rows or one `mask F00E match F004` (verify: F004 and F005 differ only in bit 0) [INFERRED from encodings]
3. FMAC `mask F00F match F00E`
4. FSTS `mask F0FF match F00D` and FLDS `F0FF/F01D`
5. FLOAT `F0FF/F02D`, FTRC `F0FF/F03D`
6. FNEG `F0FF/F04D`, FABS `F0FF/F05D`
7. FSQRT `F0FF/F06D`, FLDI0 `F0FF/F08D`, FLDI1 `F0FF/F09D`

The mask-row design that gives 7 rows must be reconciled with the existing `db_row` fields (op, n_role, m_role, profiles); the prototype run of `decode_rows` over `src/db_cpu.c` found no collision between these 7-row masks and any existing row or the Phase 19 pinned rows, and no row-order problem (each match is unique). The exact word counts added per row to the scene/program counts (current 32708 / 56074; diagnostic 14865 unchanged) must be computed by plan 1 from the masks with `vectors.decode_row_words` and frozen in the new pin file; do not read them back from the Core. The words of the refused forms (FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, double-precision selectors) must stay undecoded; the `LATER_FLOAT` list in `tools/float_guest.py:68-71` names masks of words the guest must never reach, and the 7 new rows must not intersect them (FSQRT F06D, FLDI0 F08D, FLDI1 F09D sit next to FSCA F0FD-class and FSRRA F07D neighbours, so the `F0FF` masks must be exact). [REPO, PROTO rows.py: no intersection found]

## FD hook design

- One check at the top of the FPU decode path: if `sr & DB_SR_FD` and the word's top nibble is 0xF and the word is not H'FFFD, or the word is an LDS/STS/LDS.L/STS.L of FPSCR or FPUL, take the exception. The LDS/STS words are decoded by existing rows with `DB_OP_FPU` or by separate rows; the check must be placed so that the existing row for these words reaches it (the manual lists them as FPU instructions). A check placed only at the `DB_OP_FPU` arm covers F-prefix forms and the LDS/STS rows only if those rows also dispatch through that arm; verify with `tests/test_fpu_state.c` sweep over every word with the F top nibble and the six LDS/STS words.
- Words in the F space that no row decodes (refused forms, undefined) with FD=1 also raise the FD exception per the manual; this needs the check before the "row_index == 0 unsupported stop", but only for F-prefix words (not H'FFFD), plus the six LDS/STS/LDS.L/STS.L words when their rows exist. Cost: a few lines in the fetch/decode path, not a row.
- Entry: reuse `enter_exception` (line 87) with vector offset `H'100`; EXPEVT H'800 (slot: H'820), SPC = instruction address (slot: branch address, which the TRAPA-in-slot rule already encodes as PC-2 equivalent), SSR=SR, SGR=R15, set MD, RB, BL; clear the pending delayed branch in the slot case (`had_pending` loop-end pc selection). SR.BL=1 at entry stays unsupported as for TRAPA (CONTEXT). The slot-case instruction address detail must follow the existing tracer-before-slot machinery: copy exactly how the existing slot illegal or TRAPA-in-slot handling computes SPC.
- Determinism: no static state; everything from the machine struct.
- Observability: the API snapshot cannot show EXPEVT/SPC for this (CONTEXT); tests run a guest handler at VBR+H'100 that copies results to RAM, as the TRAPA tests do (`tests/test_system_state.c`, `tests/test_system_probe.c` use the same pattern; `tests/test_system_probe.c:155` already asserts `whole->expevt == UINT32_C(0x160)` for TRAPA from a probe struct, a different API than the public one: use the private probe struct for EXPEVT and the guest RAM handler for the public path).

## Mutation lane design [REPO]

- Template: `tests/test_serial_metadata.py` (textual anchors, `MUTATIONS` items with the anchor text at a known tuple index, `compile_and_run` of a scratch tree). `tests/test_float_pins.py` `live_anchors()` loads each lane module and reads `item[anchor_index]`; pins in `float_pins.json` `anchors` (45 entries today, keyed by lane and id with a SHA-256 of the anchor text). A fourth lane means a fourth `LANES` entry, new anchors pinned in the new pin file or added to `float_pins.json` (changes its `anchors` count 45 to N; the test checks equality both ways, so any new lane must also be pinned or `anchor_unpinned` fails). [REPO tests/test_float_pins.py:277-313]
- Shared helper: the paced and serial lanes already differ only in the suite file and include lines (diff of `compile_and_run` showed three changed lines), confirming the copy-paste pattern; factor `compile_and_run`, scratch-tree creation, exact-once application, baseline control, zero/two/unchanged anchor controls and the exit-code plus `FAIL group=` assertion into one module under `tests/` used by the new lane. Do not rewrite the existing three lanes in this phase unless a pin test lets you do it without moving their anchors (their anchor text is pinned by SHA-256; moving code does not change it). Recommendation: leave the old lanes untouched; the shared helper is used by the new lane only, and adopting it in the old lanes is a Phase 21 cleanup item.
- Named mutants (each killed by its own group, corpus lane disabled): rounding (RN for RZ in the float rounder, killed by sqrt(5)/sqrt(6) and FDIV 1/3 literals: FDIV 1/3 RN H'3EAAAAAB versus RZ H'3EAAAAAA [PROTO]); denormal (ignore DN in `flush_operand`); fd-exception (ignore SR.FD); nan (host NaN pattern, e.g. propagate a payload instead of H'7FBFFFFF); fmac (replace single rounding with two roundings: the double-rounding literal below distinguishes them); plus one cheap extra per group (for example FTRC saturation bound off by one, FCMP/GT using >= , FDIV zero-divisor sign).
- 1-ulp-wrong expected literal control: the expected value is edited by 1 ulp in a scratch copy of the literal table and the group must fail.
- Controls in `tests/required-controls.json` (383 now) need the new control lines and a new LEDGER_PINS tuple in `tools/verification.py` with the new digest and count; suite registration touches `tests/required-suites.json`, CMakeLists, `tests/test_scene_qualification.py` lines 277/298, and the inventory sentence in `docs/verification.md` (line 535 per the Phase 19 record). Each new suite is +1 to the suite count 59 (42 portable, 17 local-toolchain). [REPO 19-GUEST-RESULT.md]

## Core line growth [REPO + INFERRED]

Measured Core: 2569 lines (src plus include), stop 3150, warn 2835 [REPO 19-GUEST-RESULT.md]. CONTEXT estimate: A about +80, B +65, C +60, contingency +40, ending near 2815. Observations: (1) `db_fpu.c` is 98 lines for add and mul together; div, sqrt (isqrt loop), fmac wide adder and to-float/ftrc are each comparable, so B+C at +125 is plausible but FMAC's wide exact adder is the likeliest overrun. (2) The shared round-and-pack extraction should reduce `db_fpu.c` lines at batch B; do it first and measure. (3) Seven rows add about 7 to 14 table lines. (4) The FD check adds a few lines. Recommendation: re-measure after each batch with `tests/test_core_bound.py --record`; if a batch pushes projected total above 2835, stop and ship the admitted subset (the order already puts the guest-needed forms first).

## Architecture Patterns

### Pattern: single exact round-and-pack
All arithmetic builds an exact integer significand and exponent plus a sticky flag, then calls one `round_pack(sign, exponent, significand, sticky, rounding)` that handles RN-even, RZ, overflow (RN gives INF, RZ gives max finite), and result flush under DN. FMAC supplies a wide significand (48-bit product plus the addend aligned in a 128-bit-free scheme: since the gap can be large, cap the alignment shift and fold the lost bits into sticky). [PROTO fmac matches the corpus for every admitted record]

### Pattern: judge before ledger
Predictions are computed from the model and the encoding only; the lane compares them with the corpus classification and with the Core run; any disagreement between prediction and corpus classification fails plan 1 before Core work.

### Anti-Patterns to Avoid
- Reading ledger counts back from a Core run (violates CONTEXT).
- Editing recipe-hashed tool files (breaks installed and relocated consumers, Phase 19 WR-03).
- Counting a form file as judged when it has no admitted record.
- Using host `sqrt`, `fma` or `float` anywhere in the Core, the model or the oracle.

## Don't Hand-Roll

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Exact oracle arithmetic | host float or a copied float library | `fractions.Fraction` and `math.isqrt` | Independent, exact, stdlib |
| Mutation-lane plumbing | a fourth copy of `compile_and_run` | one shared helper | Three copies already differ by three lines |
| Decode-row word counting | manual counting | `vectors.decode_row_words` | Matches the pinned totals method |
| Exception entry | a second entry routine | existing `enter_exception` | Keeps TRAPA and FD entry consistent |

## Common Pitfalls

1. **FTRC NaN default**: CONTEXT says H'7FFFFFFF; the manual table says qNaN and sNaN give -MAX (H'80000000). Use the manual; amend CONTEXT's default in the plan as a recorded correction. [MANUAL]
2. **FTRC positive overflow disagreement**: 6 corpus records disagree with the manual's +MAX; the Core follows the manual, the records go to `disagreements`. Do not patch the Core to match.
3. **Recipe hash**: changing `tools/float_guest.py` or its siblings breaks consumers.
4. **FD precedence**: FD must be checked before the unsupported stop and before the FPSCR screen; otherwise existing "refuse as unsupported" tests keep passing for the wrong reason. Repin tests at `tests/test_fpu_state.c:1393` and `tests/test_system_probe.c:75`.
5. **H'FFFD**: not an FPU instruction for the FD rule. [MANUAL]
6. **Count order**: ledger counts depend on rule order; freeze with the real `RULES` order, not the prototype order.
7. **Pin sites**: decode counts live in at least five files (test_system_probe.c, serial_capture.c, float pins, scene qualification, docs); repin all per batch from predictions.
8. **FSQRT RZ**: manual pseudo-code uses host `sqrt` rounding "to nearest or even"; the model rounds per RM and agrees with every in-scope record. Add the sqrt(5) and sqrt(6) RN/RZ literals.
9. **FMAC with sticky bits and a huge exponent gap**: fold lost addend bits into sticky or the single rounding is wrong for ties.
10. **Pending and had_pending**: the FD-in-slot case must clear the pending branch and use the branch address in SPC; copy the TRAPA-in-slot handling exactly.

## Code Examples (model literals, prototype values; plan 1 must re-derive and cite the manual)

```text
# Double-rounding FMAC (FR0=FRm=H'3F800001, FRn=H'BF800002): single rounding vs two roundings   [PROTO]
fused  = H'28800000     (RN and RZ)
double = H'00000000     (RN and RZ)
# FDIV   1/3  RN H'3EAAAAAB  RZ H'3EAAAAAA ;  2/3  RN H'3F2AAAAB  RZ H'3F2AAAAA
# FSQRT  2    H'3FB504F3 (RN=RZ) ;  5 RN H'400F1BBD RZ H'400F1BBC ;  6 RN H'401CC471 RZ H'401CC470
# FSQRT  4 -> H'40800000 root H'40000000 ; sqrt(H'00800000) -> H'20000000
# FTRC   H'4F000000 -> H'7FFFFFFF ; H'4EFFFFFF -> H'7FFFFF80 ; H'CF000000, H'CF000001 -> H'80000000
#        +INF -> H'7FFFFFFF ; -INF -> H'80000000 ; H'7FBFFFFF and H'7FC00000 -> H'80000000 ; H'3F7FFFFF -> 0
# FLOAT  RN: 1 + 2^24 + 1 -> ... H'01000001 -> H'4B800000 ; H'7FFFFFFF -> H'4F000000 ; H'80000000 -> H'CF000000
#        RZ: H'7FFFFFFF -> H'4EFFFFFF
# FDIV   1/+0 -> H'7F800000 ; -1/+0 -> H'FF800000 ; 0/0 and INF/INF -> H'7FBFFFFF
```
Note the FSQRT and FDIV hex above are bit patterns of the operand and result; operand encodings: 2.0 = H'40000000, 3.0 = H'40400000, 5.0 = H'40A00000, 6.0 = H'40C00000, 1.0 = H'3F800000. [PROTO]

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| FD=1 as unsupported stop (Phase 19 policy) | FD raises the general exception | This phase | Guest-visible contract, one-way |
| FTRC NaN default H'7FFFFFFF in CONTEXT | H'80000000 per manual table | This research | Correct CONTEXT item |
| Three copy-pasted mutation lane drivers | One shared helper for the new lane | This phase | Less drift |

## Assumptions Log

| # | Claim | Section | Risk if Wrong |
|---|-------|---------|---------------|
| A1 | Real ledger counts differ from prototype order counts by rule order only | Corpus counts | Pins need recomputation in plan 1 (already planned) |
| A2 | `excluded` total after Phase 20 = 22578 and admitted = 1922 | Corpus counts | Wrong lane pin if rule order changes counts |
| A3 | 7 mask rows (181 total) suffice; exact word deltas computed by plan 1 | Decode rows | Count pins differ |
| A4 | A separate pin file keeps `float_pins.json` rows (20) and the guest image untouched | Integration | If rows must be added there, `tests/test_float_pins.py` constants change |
| A5 | LDS/STS FPUL/FPSCR rows dispatch through the same FPU arm so one check covers them | FD hook | A second check site (a few lines) |
| A6 | Pair 8-byte alignment rule is a corpus-derived rule, not manual text | Primary sources | Known limit stays; not changed this phase |
| A7 | Moving old lanes to the shared helper is deferred | Mutation lane | Owner may prefer immediate refactor |

## Open Questions

1. **FTRC of NaN value**
   - RESOLVED: the manual table gives -MAX (H'80000000) for qNaN and sNaN. The CONTEXT default is corrected; no ledger rule is needed for NaN input (the model and Core follow the manual); the 6 positive-overflow records go to `ftrc-disagree`/`disagreements`. [MANUAL]
2. **FD slot-case SPC and priority**
   - RESOLVED: manual pseudo-code `SPC = PC - 2` for the slot form, general form `SPC = PC`; priority per CONTEXT (above unsupported and FPSCR screen). [MANUAL]
3. **FMAC single rounding**
   - RESOLVED: manual section 6.4 states one rounding; the fused prototype agrees with the corpus on all 57 admitted FMAC records and the double-rounding literal separates fused from two-step. [MANUAL, PROTO]
4. **Decode-row overlap**
   - RESOLVED: no collision found for the seven mask rows against existing rows, Phase 19 pinned rows and `LATER_FLOAT`. [PROTO]
5. **FLUSH-RULE (flush before versus after rounding)**
   - OPEN (owner-visible). Default: flush after rounding (Phase 19 default). The manual text does not state the order; the corpus does not separate it (the three variants agree on all 6500 records). Placement: ledgered as an owner-visible open rule in the Phase 20 result record and docs, with one edge literal naming the case (an exact value under the minimum normal that rounds up to it) under the default, and the model keeping both variants. If the owner prefers another default it is a one-line model plus Core change before batch B (FDIV and FSQRT are the first forms where an edge matters beyond add/mul).
6. **CAUSE-CLEAR (manual clears cause bits at the start of each arithmetic op; project keeps written cause/flag bits)**
   - OPEN (owner-visible, locked by CONTEXT as a re-asserted deviation). Default: never set or clear cause/flag bits in new forms; literal plus a mutant prove the new forms do not touch FPSCR. Placement: docs deviation line and the Phase 20 result record.
7. **8-byte pair alignment against the manual text**
   - OPEN (owner-visible, carried from Phase 19, out of scope for new forms). Default: keep the corpus-derived rule. Placement: known-limit line in the Phase 20 result record.
8. **FPSCR load evidence rests on hand-derived literals**
   - OPEN (carried). Default unchanged.
9. **Shared helper adoption by old lanes**
   - RESOLVED as a recommendation: leave old lanes unchanged this phase (anchor texts are pinned); new lane uses the helper. If the owner wants the old lanes moved, it is a separate task.

## Environment Availability

| Dependency | Required By | Available | Version | Fallback |
|------------|------------|-----------|---------|----------|
| Python 3 (`-I`) | model, ledger, lanes | yes | 3.15.2 | none needed |
| CMake / ctest | suites | yes | 4.4.3 | none needed |
| C compiler (Apple clang) | native build | yes | 21.0.0 | none needed |
| `build/` and `build-vectors/` dirs | lane runs | yes (exist) | -- | rebuild |
| SH-4 cross toolchain (`build-phase9/prefix/bin/sh-elf-*`) | not needed this phase (guest widening is Phase 21) | yes | -- | -- |
| Corpus (`build-vectors/sh4`) | lane | present locally, fetch-only | hash-pinned | refused lane if missing |

No blocking missing dependency. All native checks run in the background.

## Validation Architecture

`workflow.nyquist_validation` is true in `.planning/config.json`. [REPO]

### Test Framework
| Property | Value |
|----------|-------|
| Framework | ctest registering C suites and `python3 -I` tests (project convention) |
| Config file | `CMakeLists.txt`, `tests/required-suites.json`, `tests/required-controls.json` |
| Quick run command | `ctest --test-dir build -R '^(fpu_state\|float_pins\|float_model\|core_bound\|vector_contract)$'` |
| Full suite command | `scripts/check.sh` (background, headless) |
| Lane command | `python3 -I tools/vectors.py judge --lane float --corpus build-vectors/sh4 --harness build/db-vector-judge` |
| Integer guard | SHA-256 of `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge` equals `build-vectors/integer-judge.sha256` |

### Phase Requirements to Test Map
| Req ID | Behavior | Test Type | Automated Command | File Exists? |
|--------|----------|-----------|-------------------|-------------|
| FPU-01 | 13 forms execute, diagnostic refuses | unit (C) | `ctest -R fpu_state` (extend) | Wave 0 additions |
| FPU-03 | model literals, RZ/RN, flush, NaN, FMAC once, FTRC | unit + model self-test | `tests/test_float_model.py` (extend) and new C literal suite | extend |
| FPU-05 | FD exception H'800/H'820, entry state | C suite with handler in RAM | new suite or extend `fpu_state` / `system_state_probe` | Wave 0 |
| FPU-06 | split budgets, reset, interleaved instances, source scan | C suite + scan | new determinism suite | Wave 0 |
| FVEC-02 | ledger rules, counts, disagreements | lane | lane command above | extend |
| FVEC-03 | manual-cited literals incl. double-rounding | C suite | literal suite | Wave 0 |
| FVEC-04 | mutation lane | python lane | new lane test via shared helper | Wave 0 |
| FVEC-05 | totals reported as agreement | docs test | `tests/test_evidence_contract.py --group public` | extend |

### Sampling Rate
- **Per task commit:** quick run command above plus the new suite.
- **Per Core change (every batch):** the three existing mutation lanes, the new lane, `scripts/check.sh`, the float lane, the integer hash check, `tests/test_float_pins.py --group all --stage auto`, `tests/test_core_bound.py --record`.
- **Phase gate:** full `scripts/check.sh` Release and a sanitizer run, all background.

### Wave 0 Gaps
- [ ] Model extension plus self-tests and corpus cross-check (`tools/float_model.py`, `tests/test_float_model.py`).
- [ ] Frozen predictions and ledger rule additions (`tools/float_census.py`, `tools/vectors.py`, `tests/vector_judge.c`).
- [ ] New pin file for the seven rows and per-batch counts; repin sites listed under Integration Points.
- [ ] Literal suite, FD exception suite, determinism suite, new mutation lane plus shared helper.
- [ ] Required-suites, required-controls, LEDGER_PINS, docs inventory sentence updates.

## Security Domain

`security_enforcement` is true. [REPO .planning/config.json]

### Applicable ASVS Categories
| ASVS Category | Applies | Standard Control |
|---------------|---------|-----------------|
| V2/V3 Authentication, Session | no | -- |
| V4 Access Control | no | -- |
| V5 Input Validation | yes | Corpus records and guest words are bounded untrusted input: existing record reader checks; FD check by decode; no undefined shifts in float code (guard shifts and exponent ranges) |
| V6 Cryptography | no | -- |
| V14 Config / supply chain | yes | no new dependency; third-party data fetch-only, hash-pinned, never committed |

### Known Threat Patterns
| Pattern | STRIDE | Standard Mitigation |
|---------|--------|---------------------|
| Hostile guest drives oversize shifts or integer overflow in div/sqrt/fmac | Tampering / DoS | Fixed-width unsigned arithmetic, cap alignment shifts, sanitizer run in the phase gate |
| Host float or FPU mode leaks nondeterminism | Tampering | Source scan forbids `float`, `double`, `fma`, `isnan`, `fenv` and mutable statics in float code |
| Altered corpus file | Tampering | Existing per-file hash pin; any change fails the lane |
| Protected manual text copied into the repo | Information disclosure / rights | Citations only; short paraphrase, no committed manual text |

## Sources

### Primary (HIGH confidence)
- SH-4 Software Manual, Renesas REJ09B0318-0600 Rev 6.00 (fetched and extracted locally, fetch-only): sections 5.4/5.6.2 (FD exceptions), 6.2.2 (NaN), 6.4 (rounding), 9.x (encodings, FTRC special cases).
- Repository files read this session: `20-CONTEXT.md`, `19-RESEARCH.md`, `src/db_fpu.c`, `src/db_internal.h`, `src/db_cpu.c`, `tools/float_model.py`, `tools/float_census.py`, `tools/vectors.py`, `tools/float_guest.py`, `tests/vector_judge.c`, `tests/test_float_pins.py`, `tests/fixtures/sh4/float_pins.json`, Phase 19 records (GATE, CENSUS, LANE-RESULT, LINE-RECORD, REGRESSION, GUEST-RESULT, REVIEW-FIX), `.planning/REQUIREMENTS.md`, `.planning/ROADMAP.md`, `.planning/AUTONOMY.md`.

### Secondary (MEDIUM)
- Throwaway prototypes in the session scratchpad (model, census, sweep); reproducible, not committed.

### Tertiary (LOW)
- None used for claims.

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH (no new dependency).
- Manual-sourced behaviour (encodings, FD, FTRC, NaN, FMAC once): HIGH.
- Ledger counts: MEDIUM (prototype rule order).
- Line growth: MEDIUM (CONTEXT estimate, unmeasured).
- Flush order, pair alignment: LOW / OPEN.

**Research date:** 2026-12-05
**Valid until:** stable while the repo state and corpus hashes are unchanged; recompute counts if `RULES` order or the corpus manifest changes.
