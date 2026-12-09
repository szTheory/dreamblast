# v0.6 single-precision float: verification and test-oracle plan

**Checked:** 2026-12-04. Research input; nothing here is decided. [OBS] read or measured this session, [INF] inferred or recommended, [UNK] unknown.
Reads with [NEXT5-DIFFERENTIAL-CPU](NEXT5-DIFFERENTIAL-CPU.md) (corpus facts, not re-measured except file counts), [V05-PHASE15](V05-PHASE15.md), [V05-PHASE17-18](V05-PHASE17-18.md), `docs/verification.md`, `.planning/milestones/v0.5-REQUIREMENTS.md`.
Method: git tree listings and file reads through the GitHub API into scratch; no corpus bytes fetched; one scratch compile with the retained cross compiler; nothing added to the repo but this file. Pass wording stays "agreement with an admitted emulator-generated subset", never hardware accuracy.

## 0. Verdict

[INF] Bit-for-bit single-precision comparison is feasible, but the pinned corpus alone is a weak judge for exactly the cases that decide correctness (fused multiply-add double rounding, denormals, NaN, saturation, rounding mode, FPSCR side effects). Three independent layers are needed: (1) the Reicast-generated vectors for breadth and plumbing, (2) a second implementation family (Berkeley TestFloat/SoftFloat, QEMU sh4 references, GCC compile-time folding) for arithmetic edges, (3) own manual-cited literals for everything the corpus gets wrong or never sets. The corpus never sets FPSCR cause or flag bits, so agreement with it says nothing about them.

## 1. Evidence inventory

### 1.1 Already-pinned SingleStepTests/sh4 corpus (commit `48975cb1a9569abb5a0cba587013ea54edf79100`)

- [OBS] MIT per the [GitHub license field](https://github.com/SingleStepTests/sh4); the generator is a hacked Reicast interpreter whose repository branch returns 404 ([NEXT5 section 1](NEXT5-DIFFERENTIAL-CPU.md)). Rights stance already adopted in `vector_manifest.json` (`rights_basis`): fetch-only, hash-verified, nothing stored or redistributed. Float files need no new rights decision if that stance is kept.
- [OBS] Tree at the pinned commit (237 blobs; every vector file 394,000 bytes, 500 records): **58 files starting `1111`** = 31 `sz0_pr0` + 11 `sz0_pr1` + 16 `sz1_pr0`, plus **8 FPUL/FPSCR transfer files** (`0000nnnn01011010`, `0000nnnn01101010`, `0100mmmm01010110`, `0100mmmm01011010`, `0100mmmm01100110`, `0100mmmm01101010`, `0100nnnn01010010`, `0100nnnn01100010`, all `sz0_pr0`). None of the 66 is in the committed manifest (167 integer names only); `build-vectors/sh4` holds 0 `1111` files.
- [INF] Classification from encodings (checked against the NEXT5 count: 41 PR=0 files = 47 minus FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS):

| Group | Files | Records | Note |
|---|---|---|---|
| Arithmetic, PR=0: FADD, FSUB, FMUL, FDIV, FMAC, FSQRT, FLOAT, FTRC, FCMP/EQ, FCMP/GT | 10 | 5,000 | need float code |
| Moves, constants, sign, mode (sz0): FMOV x7 forms, FLDI0, FLDI1, FLDS, FSTS, FNEG, FABS, FRCHG, FSCHG | 15 | 7,500 | no arithmetic |
| Pair moves (sz1, DR/XD forms) | 16 | 8,000 | SZ=1 memory and register |
| **Single-precision scope** | **41** | **20,500** | NEXT5 admits 11,310 after unaligned and RM 2/3 with FD forced to 0 [INF] |
| Transfers (LDS/STS/.L FPUL, FPSCR) | 8 | 4,000 | FPSCR reserved-bit files disagree with the manual |
| Approximate: FIPR, FTRV, FSCA, FSRRA | 4 | 2,000 | host artifacts, manual gives only an error bound; out |
| FCNVSD/FCNVDS (pr0) and all pr1 (double) | 2 + 11 | 6,500 | PR=0 FCNV is undefined; double out |

- [OBS, NEXT5] Defects relevant here: reserved FPSCR bits kept (1,000 vectors), NaN patterns are host (H'7FC00000...), FTRC overflow H'7FFFFF80 and NaN gives 0 versus the manual, SR.FD=1 in half the float vectors, RM=2/3 in half, unaligned float memory (7,466), DN=0 denormals; no vector sets cause, flag or enable. The README comparator is a tolerance and must not be ported.
- [UNK] Whether the generator computed FMAC with a host `fmaf` or `a*b+c`; NEXT5 only shows the recorded results equal an exact fused reference. So the corpus is evidence of the generator's host, and FMAC/FTRC/FSQRT rows are not hardware evidence.
- Fetchable by hash without committing downloads: [INF] yes. The fetch script (`tools/vectors.py fetch`) already does per-file HTTPS at the pinned commit with a 394,001-byte cap. New work: compute the 66 SHA-256 values once (about 26 MB), commit the manifest entries (names, sizes, hashes), and check the 233-file combined digest `9f498d4f...` from NEXT5 against the new 233-name manifest. The tree API also gives git blob SHA-1 without any download; use it only as a cross-check of the hash-computing fetch, not as the pin.

### 1.2 Other candidate sources

| Source | Facts | Fit | Fetch and rights |
|---|---|---|---|
| [GNU sim SH tests](https://gnu.googlesource.com/binutils-gdb/+/refs/heads/master/sim/testsuite/sh/) | [OBS] 80 entries; float-related: `fadd fsub fmul fdiv fmac fmov fsqrt ftrc float fabs fneg fcmpeq fcmpgt flds fldi0 fldi1 frchg fschg fpchg fcnvds fcnvsd fipr fsca fsrra`. [OBS, summarised page] `fmac.s` has five cases using only 0.0, 1.0, 2.0 and never touches FPSCR; no license header in it | Weak: exact small values, no rounding, no denormal, no NaN. Useful only as a cheap smoke second opinion for plumbing (operand order, FRn/FRm roles) | sourceware.org returned an Anubis block page to this session's fetch; googlesource worked. GPL-3.0-or-later [INF, no header]. Fetch-only, never commit |
| [QEMU tests/tcg/sh4](https://github.com/qemu/qemu/tree/master/tests/tcg/sh4) | [OBS] `float_madds.ref` (190 `res:` lines, two sections "Rounding to nearest", "Rounding to zero"), `float_convs.ref`, `float_convd.ref`; programs in `tests/tcg/multiarch/float_*.c` (Linaro, GPL-2.0-or-later). Refs were added by [commit 55948e34b1](https://github.com/qemu/qemu/commit/55948e34b1) so Makefiles stop skipping the compare; message gives no hardware provenance | [INF] These are QEMU softfloat outputs under its sh4 NaN/flush configuration, not hardware. Still independent of Reicast and carry operand/result bits plus IEEE flags for fused multiply-add (including NaN, inf, max-finite inputs) in both SH-4 rounding modes. Parse the `.ref` text as data; do not run QEMU's programs (they need libc `printf`/`fenv`) | Fetch by blob hash from a pinned QEMU commit; GPL-2.0-or-later, fetch-only. [UNK] pin commit (master is `1774f22...` today) and refs' stability |
| [Berkeley TestFloat 3e](https://github.com/ucb-bar/berkeley-testfloat-3) (head `a9c849f1b0eb`) with [SoftFloat 3e](https://github.com/ucb-bar/berkeley-softfloat-3) (head `7ba796542266`) | [OBS] BSD-3-Clause text in `COPYING.txt`; `testfloat_gen` is deterministic by `-seed`, `-level 1|2`, emits `operands, result, flags` for `f32_add/sub/mul/div/sqrt/mulAdd/eq/lt/le`, `i32_to_f32`, `f32_to_i32`; rounding modes `near_even`, `minMag` (= SH-4 RM 0 and 1), `tininessbefore/after` options; build dirs exist for x86_64 and ARM VFPv2 | Best independent IEEE oracle for binary32 edge cases (subnormal, overflow boundaries, tie cases, cancellation) which random-bit corpus rarely hits. Not SH-4: NaN patterns, flags, flush-to-zero, saturation and DN must come from our wrapper | Source tarballs fetchable by commit and hash into an ignored dir; build locally; generate in a pipe, never commit output. [UNK] whether a macOS arm64 build works with a template dir unmodified; cheapest early check |
| gcc.c-torture/execute (pinned `gcc-16.2.0.tar.xz`, sha512 already in `gcc_torture_outcomes.json`) | [OBS] `execute/ieee/` has 96 entries (about 70 `.c`, many `.x` flag files): `fp-cmp-*`, `compare-fp-*`, `mul-subnormal-single-1`, `copysign*`, `inf-*`, `mzero*`, `builtin-nan-1`. The v0.5 runner builds `-m4-nofpu` and records `needs_libgcc`; only `-mieee` is mapped for `add-options ieee`. [OBS] Local compiler with `-m4-single-only -ml -O2` emits `fmac`, `fsqrt`, `ftrc`, `float`, `fcmp`; contraction to `fmac` is on by default. `double` stays 64-bit (libgcc, not built) | Two uses: (a) self-checking float programs, third-party-written, where expected values are GCC's own compile-time (MPFR) folding versus runtime FPU results; (b) the compiled float guest. Float32-only share of the 1,692 tests is [UNK]; early census needed | Already fetch-only, extracted tree ignored. GPL-3.0-with-runtime-exception family [INF]; no new rights step |

[UNK] No hardware-captured single-precision SH-4 data set was found this session. [OBS, NEXT5] the only hardware-claiming source is the skmp FIPR/FTRV/FSCA/FSRRA model (MIT, author-claimed); it is outside v0.6 scope unless the owner adds those forms.

### 1.3 Licensing implications while the project license is open

- [INF] Tests fetched into ignored directories and read by original code create no copied-code question. Same rule as v0.5: no corpus bytes, `.ref` text, TestFloat output or derived dumps committed; the ledger holds counts, rule names, citations and hashes only.
- [INF] Committing a copy of a float library into the Core is the only license-sensitive step (owner decision 2 of v0.5 carried: MIT notice for TinyEMU SoftFP, BSD-3 for SoftFloat, or own code). The verification plan must not depend on which; but see section 6: **if the Core adopts Berkeley SoftFloat, TestFloat stops being independent** for add, sub, mul, div, sqrt and mulAdd.

## 2. Exclusion-rule design (write before the first run)

Pattern from v0.5: first-match predicates over opcode and the recorded initial state (never over the Core's result); each rule has a fact and manual citation; per-file total/admitted/excluded counts pinned; count drift, zero-use rule, unknown rule or `admitted + excluded != 500` fails; a new disagreement stops for a decision. Float rules to add in `vector_ledger.json` style (slugs are proposals; the public scan rejects ID-like names). Citations point to REJ09B0318-0600 sections; [UNK] page numbers until read at plan time (reuse the `ledger` citation shape).

| Rule slug (order) | Predicate on initial state or opcode | Why | Expected shape [INF] |
|---|---|---|---|
| `fpu-disabled` | SR.FD = 1 | Hardware raises general FPU disable (H'800, slot H'820); corpus executes the instruction | about half of every float file; replaced by own literals (section 3) |
| `reserved-rounding` | FPSCR.RM in {2, 3} (PR/SZ files only) | Reserved encodings | about half of arithmetic files |
| `unaligned-data` | FMOV memory address not aligned to access size (4, 8 for SZ=1) | Hardware address error; already a v0.5 rule, reuse | part of 7,466 float cases |
| `fp-error-denormal` | DN = 0 and any source operand is a denormal (single) | Manual: FPU error exception, not a result | few per 500; counted |
| `fp-denormal-result` | DN = 0 and the exact result is subnormal (computed by the rule's own reference) | Underflow handling differs; [UNK] manual wording to re-read | few; if the predicate needs a result computation, it uses a rule-local exact rational function in the tool, never the Core |
| `nan-pattern` | any NaN source or NaN expected result | Corpus NaN patterns are host (H'7FC00000); SH-4 quiet bit inversion and default NaN are manual facts | thin; **keep as excluded, do not rewrite**; NaN behavior comes from literals and QEMU refs |
| `ftrc-saturation` | FTRC source outside int32 range or NaN | Corpus H'7FFFFF80 and 0 contradict the manual (NEXT5 table) | about 100 of 500 |
| `fpscr-reserved-bits` | LDS/LDS.L to FPSCR with any reserved bit (31:22) set | Manual masks H'003FFFFF; corpus keeps bits | 1,000 vectors across 2 files, partly |
| `fpscr-cause-flag-enable` | any initial cause/flag/enable nonzero or enable bits set | Not present in corpus (all zero) so expected zero use; **a rule that matches nothing must fail** unless declared "tripwire" | tripwire, 0 expected |

- [INF] Do not rewrite FD to 0. NEXT5's 11,310 includes a recorded FD rewrite. Recommended: the primary admitted count is FD=0 as recorded (5,813 by NEXT5's figure); a secondary lane reports the FD=1 vectors with only the FD bit cleared on both sides as a labelled "rewritten" count, never added to the primary. Reason: the rewrite assumes the generator ignored FD, an inference.
- [INF] Do not rewrite NaN results either; exclude and cover by literals. Fewer recorded rewrites means fewer places the judge can be bent toward the Core.
- Expected admitted/excluded shape [INF]: 20,500 records in scope; primary admitted about 5,800 exact; arithmetic 5,000 shrinks hardest (about 2,500 pass RM and FD filters, less denormal/NaN/FTRC); moves lose mostly to FD, alignment; 8 transfer files 4,000 with half excluded for reserved bits, remaining compare exact. Numbers must be re-derived by a Python census **before** the C lane exists and committed to the ledger as "predicted" then "measured"; a mismatch stops.
- Coverage rule (v0.5 form): every decoded float word belongs to exactly one manifest pattern or the unjudged list; FIPR, FTRV, FSCA, FSRRA, FCNV*, and all PR=1 forms stay listed as `unsupported` with a test that they stop (not execute).
- Per-vector floor: each admitted file must keep a minimum count (e.g. 100) so a rule cannot silently empty a file; a file wholly excluded must be named.

## 3. Own manual-cited literals (not from corpus, not from the Core)

[INF] Write from the manual first, one table with section citation per row, expected values produced by a short Python script using `fractions` and integer arithmetic (no float library), stored as literals with the generating script's hash.

1. FPSCR: reset H'00040001 (DN=1, RM=01 round toward zero); LDS/LDS.L mask H'003FFFFF round trip (STS returns masked value); RM, DN, PR, SZ, FR bit positions; FR change swaps the FR/XF register view; PR=1 or enable bits nonzero stop with a named refusal (documented unsupported, since no trap path exists). Cause/flag are **not updated by arithmetic** in the intended Core: pin that as a documented divergence in docs, not as a "passing" hardware literal.
2. FD exception: SR.FD=1 on any float instruction, FPUL/FPSCR transfer (the manual-covered set to be confirmed), pair move: general FPU disable exception H'800, in a delay slot H'820 [OBS, NEXT5]; saved PC and SSR; check order versus alignment and illegal-slot [UNK, must come from manual]. If exceptions are still unsupported in the Core, the literal is an explicit stop and says so.
3. NaN: SH-4 default/quiet NaN single bit patterns (NEXT5 cites H'7FBFFFFF; QEMU's sh4 refs show `nan:0x7fbfffff` for invalid fused multiply-add [OBS]), propagation of NaN operand, FCMP/EQ and FCMP/GT with NaN give T=0, FABS/FNEG on NaN are bit operations.
4. Denormal: DN=1 flush of inputs and results (sign kept [UNK, re-read]), DN=0 input stop. At least one literal per arithmetic form each side of the smallest normal.
5. FTRC: truncation toward zero; positive overflow H'7FFFFFFF, negative overflow H'80000000, NaN result per manual 9.46 [UNK exact NaN value, NEXT5 table is the only record]. FLOAT: int32 to single, rounding per RM, `INT_MIN`, 2^24+1 (tie, differs RM 0 vs 1).
6. FMAC: FRn <- FR0 x FRm + FRn operand roles; **double-rounding discriminator**: a = b = H'3F800800 (1 + 2^-12), c = H'BF801000 (-(1 + 2^-11)) gives exactly 2^-24 (H'33800000) if the product is not rounded first, and 0 if it is (a+b products tie to even); [INF] verify by script, both RM values.
7. Rounding: RM=1 overflow gives max finite (H'7F7FFFFF), not infinity; RM=0 gives infinity; x - x sign of zero; sqrt(-0) = -0, sqrt(negative) = NaN; FDIV by zero and 0/0.
8. Pair moves: DRn/XDn register addressing, even/odd word order [OBS NEXT5: pair load puts low address in even register], pre-decrement by 8 with SZ=1, odd register field refusal or documented behavior.
9. FRCHG/FSCHG with PR=1 (manual: undefined) stop.

## 4. Negative controls, mutation lane, avoiding mirrors

### 4.1 Controls (carry v0.5 JUDGE-04 list, add float)

[INF] Portable `float_vector_contract` on synthetic project-authored records: flipped expected FR/XF/FPUL/FPSCR word, wrong sign bit, missing and extra memory access, truncated and altered file, wrong hash, missing corpus (non-zero `missing_corpus`), ledger count drift, unused rule, **tolerance-band control** (a result off by 1 ulp must fail; the README comparator would pass it), NaN payload-only difference (must fail where the rule says exact, pass only where excluded). Each control prints a counted line pinned in `tests/required-controls.json`.

### 4.2 Float mutation lane (portable where it needs no corpus)

Existing form: `MUTANT <id> killed by group <g>` lines in required controls (`timer_mutation_lane`, `paced_mutation_lane`); mutants applied to a temp copy of the Core by exact-once text anchors. Proposed `float_mutation_lane`. Groups: **L** manual literals (portable), **P** algebraic/property run (portable, section 5), **V** vector lane (local), **T** TestFloat/QEMU differential (local), **G** compiled float guest (local toolchain).

| Mutant | Intended kill | Why only that group is acceptable [INF] |
|---|---|---|
| `fadd-as-fsub`, `fsub-operand-swap` | V and L | random vectors hit instantly |
| `fmul-nofma` / `fmac-double-round` (round product first) | **L (item 6) and T**; V may survive | random exponents seldom cancel; this is the mutant the corpus alone would miss |
| `fmac-role-swap` (FRn x FRm + FR0) | V, L | |
| `rm-ignored`, `rm-swapped` (0/1) | V, L | half of corpus has RM 0/1 |
| `rtz-overflow-to-inf` | L, T, V | corpus hits overflow often with random exponents [INF] |
| `dn-ignored` (denormal not flushed), `dn0-denormal-computed` (should stop) | **L only** | corpus has "a few" per 500 and DN=0 is excluded |
| `fd-ignored` | **L only** | all FD=1 vectors excluded by rule `fpu-disabled` |
| `fd-slot-vector` (H'800 for H'820) | L | |
| `nan-host-pattern` (H'7FC00000) | L, T | excluded from corpus by rule |
| `fcmp-eq-nan-true`, `fcmp-gt-ge`, `fcmp-gt-operand-swap` | V, L | |
| `ftrc-overflow-wrong` (H'7FFFFF80 corpus behavior) | **L only** | corpus value is the mutant |
| `fpscr-reserved-kept` (corpus behavior) | **L only** | exact corpus behavior |
| `fpscr-fr-no-swap` (FR write leaves view) | V, L | |
| `float-trunc-not-rm` (FLOAT ignores RM) | T, V | |
| `fsqrt-neg-zero`, `fdiv-zero-sign` | L, T | |
| `pair-move-word-order`, `pair-predec-4`, `fmov-index-r0` | V | |
| `fschg-toggles-pr`, `frchg-fschg-swap`, `fldi-swap`, `flds-fsts-swap` | V | |
| `host-contract` (build the float with `-ffp-contract=fast`, host `float`) | T and L | proves tests detect a host-float implementation, the rejected option in NEXT5 section 5 |
| `unsupported-gate-removed` (FIPR/FTRV/FSCA/FSRRA/PR=1 execute) | L (stop literals) | corpus has files for these; they must stay unjudged |
| `exclusion-widened` (rule matches more) | ledger count drift | tooling mutant, not Core |

[INF] Target: every Core mutant killed by a named group; the three "L only" and the double-rounding mutant must also have a **second** killer (a T item) or be declared single-point. Survivors fail the lane; pin all MUTANT lines in the ledger before any Core edit, as in V05-PHASE15 item 6.

### 4.3 Avoiding tests that mirror the implementation

- Expected values only from: corpus, QEMU refs, TestFloat/SoftFloat, GCC folding, or a Python reference written from manual text and integer arithmetic. No test links or includes the Core's float helper or the float library the Core adopts. The Python reference is committed as source with the manual section per function; its outputs are cross-checked against TestFloat on 10^6 cases (independence of the reference itself).
- The test C file must not re-implement rounding; it feeds bits in and compares bits out.
- Compare 32-bit words, not host `float` values or `==`, so host flush/NaN canonicalisation cannot hide a diff. Strict C17, `-ffp-contract=off` for any host-side float in tooling.
- Hold out: write the L table and Python reference before reading the Core's float code; plan check confirms the table's commit precedes the implementation commit.
- Do not tune literals to what the Core returns; a literal that disagrees with the Core stops the phase for a manual re-read.

### 4.4 Independent oracle for FMAC, FTRC, FSQRT

- **FMAC:** (a) Python exact rational `a*b+c` then one rounding per RM; (b) `f32_mulAdd` from TestFloat in near_even and minMag; (c) QEMU `float_madds.ref` (190 cases, both modes, includes NaN/inf); (d) the double-rounding discriminator. The corpus FMAC file is a fifth, host-derived opinion. [UNK] hardware: whether SH-4 FMAC is truly fused is [OBS, NEXT5] from the manual ("rounds once") and from corpus agreement; no hardware capture found. Record as manual-grade.
- **FSQRT:** integer square root with remainder (exact, no float library) gives correct rounding in either mode; cross-check TestFloat `f32_sqrt`; edges -0, negative, NaN, inf, denormal by literal.
- **FTRC:** `trunc(Fraction)` for in-range inputs; TestFloat `f32_to_i32` with minMag for in-range only (its saturation values come from its NaN specialization and are not SH-4's); saturation and NaN by manual literal only; corpus values are the known-wrong behavior.
- **FLOAT, FCMP:** exact rational reference; TestFloat `i32_to_f32`, `f32_eq`, `f32_lt`.

## 5. Cheap checks first; cost; tiers

### Run before long suites (minutes, no Core edit)
1. [INF] Python census of the 66 files with the proposed rules: predicted admitted/excluded counts committed to the ledger first. Replicates NEXT5's 11,310/5,813 figures or explains why not.
2. Hash 66 files, check 233 combined digest, blob size 394,000 each (tree already confirms all 58+8 are 394,000).
3. Build `testfloat_gen` and SoftFloat from pinned commits on this host; round-trip a 1,000-case run against the Python reference (checks that the reference and TestFloat agree before either judges the Core).
4. Local compiler probe: `-m4-single-only -ml`, check `sizeof(double)`, which float opcodes appear, `-ffp-contract=off` effect. [OBS today] contraction produces `fmac` at `-O2` with default flags; compile-time folding assumes round to nearest while reset FPSCR is round toward zero (RM=01) so the guest startup must `lds` FPSCR RM=0 or expectations are wrong. Which flags the guest recipe uses is a plan decision; changing guest recipe files forces a guest rebuild (V05-PHASE15 lesson 1).
5. Algebraic property run in C (portable, about 1M random pairs, under a second [UNK]): commutativity of FADD/FMUL bit-exact (non-NaN), FNEG(FNEG x) = x, `x - x` = +0, FCMP trichotomy, `fmac(a, b, 0)` equals `fmul(a, b)` for non-zero results, RZ result magnitude <= RN result magnitude and within 1 ulp, FLOAT then FTRC round trip for |n| <= 2^24. These need no oracle and catch gross errors before the lanes run.
6. Three-file hand run through the bus seam: one FADD, one FMOV @Rm+, one FPSCR transfer.

### Cost
- [OBS v0.5] vector lane and integer controls run in seconds [UNK, no C timing was recorded]; paced mutation baseline plus 25 mutants took 1.8 s portable. [INF] a float mutation lane of about 30 mutants is 3 to 5 s portable; the V-group re-run per mutant is unaffordable (66 files each), so use a **kill-targeted** form: each local mutant runs only its named file(s).
- TestFloat level 1 generation per operation is small [UNK count]; level 2 is far larger. Recommend level 1 for the standing lane, level 2 once at closeout locally, seed pinned, counts printed not stored.
- Torture: [OBS] compile 21 to 28 s per level at 8 jobs; one more flag set (`-m4-single-only`) adds about that [INF]; separate local lane.
- Full local tier serial remains about 25 to 36 s plus lanes [OBS v0.4]; float adds [INF] under 15 s locally.

### Tiers
| Tier | Content |
|---|---|
| Portable | `float_vector_contract` (synthetic records, reader, ledger consistency, rule predicates on synthetic input), manual-literal suite (L), property run (P), reference-versus-literal self-check (Python), float mutation lane for L/P-killed mutants, FD/FPSCR/stop literals. No network, no corpus |
| local_toolchain / full | corpus vector lane over the 41+8 files, TestFloat differential (built from fetched tarballs), QEMU `.ref` parse-and-judge, compiled float guest and torture float subset, V/T/G mutants. Missing corpus or tool fails with `missing_corpus`, never a portable pass |

## 6. Adversarial pass: how this could pass while float is wrong

1. **Circular library.** Core on Berkeley SoftFloat judged by TestFloat (same code); or Core on TinyEMU judged only by a Python reference written by the same agent who read the implementation. Mitigation: record which family the Core uses and require the oracle from a different family; independence is the value of the QEMU refs and the integer-based reference.
2. **Corpus is the generator's host.** Agreement with Reicast-generated FMAC/FTRC/FSQRT proves nothing about hardware; the generator may share a bug with the Core (both fused via host `fmaf`, both flushing).
3. **FPSCR cause/flag never exercised.** Corpus never sets them, so an emulator that never updates flags passes while real code that reads them (or the Flycast PR 2531 stale-cause crash class [OBS NEXT5]) fails. Must be a documented limitation and a stop on enable bits, not a silent pass.
4. **Exclusions eat the hard cases.** About half the corpus is out; the remaining random-bit operands rarely stress cancellation, denormal, tie cases. Admitted counts look large (thousands) while the edge set is hundreds. Report admitted counts per rule class and per "edge category" (exponent distance, tie, zero, inf), not just totals; add TestFloat to cover edges.
5. **Rewrites that bend the judge.** FD forced to 0, NaN rewritten to the Core's NaN, FPSCR masked on one side only. Keep recorded rewrites at zero where possible; label any that remain.
6. **Tolerance or class comparison creeping in** (compare as host `float`, compare `isnan`, relative error). Fixed by word compare and the 1-ulp control.
7. **Guest passes by constant folding.** A compiled guest whose expected pixel/number is computed at compile time by GCC can match a runtime that is wrong in a way GCC shares (round-to-nearest assumption versus reset RM=1) or never executes the FPU (folded away). Check the disassembly for the instructions and use `volatile` operands and `-O0`/`-O2` both.
8. **Compiler contraction.** `fmac` emitted for `a*b+c` makes expected values depend on fusion, so a wrong non-fused Core can pass a non-fused-expecting guest. Guest pins `-ffp-contract=off` or expects fusion explicitly.
9. **Unsupported forms unexercised but decoded.** FIPR/FTRV/FSCA/FSRRA/PR=1/FCNV executing "close enough"; the coverage rule and stop literals address it.
10. **Mutation lane survivors by anchor.** A mutant that applies to dead code (shadowed decode row) survives or, worse, "kills" for the wrong reason; require each MUTANT line's first FAIL line pinned (V05-PHASE15 item 5 practice).
11. **Counts pinned together with the ledger in one commit** (pins are tripwires, review is the gate [OBS V05]).
12. **Upstream drift or deletion**: pinned commit tree is immutable only while GitHub keeps it; local cache of hashes only is not a copy. [UNK risk]; same as v0.5.
13. **Wording**: "bit for bit against third-party" must be stated per operation and source; FMAC fusion, FTRC saturation, NaN, flags rest on the manual and QEMU, not hardware.

## 7. Decisions for discuss-phase (with recommendation)

1. **Scope of forms.** Single-precision arithmetic (FADD, FSUB, FMUL, FDIV, FMAC, FSQRT, FLOAT, FTRC, FCMP/EQ, FCMP/GT), moves/pairs, constants, FNEG/FABS, FLDS/FSTS, FRCHG/FSCHG, FPUL/FPSCR transfers; FIPR, FTRV, FSCA, FSRRA, FCNV*, PR=1 as tested stops. Recommend exactly this (41 + 8 files).
2. **Float source and independence.** Recommend TinyEMU SoftFP (MIT) or own code; avoid Berkeley SoftFloat in the Core so TestFloat stays independent. If SoftFloat is chosen, drop TestFloat from the "independent" claim and rely on QEMU refs plus the integer reference. Needs owner approval before copying under an unset project license.
3. **FD handling.** Recommend: vectors with FD=1 excluded in the primary count; optional separate "rewritten" count; FD behavior from manual literals; if exception entry stays unmodeled, FD=1 on a float form is an explicit stop and says so.
4. **NaN/denormal/saturation policy.** Recommend exclusion plus literals, no result rewriting; DN=0 denormal input is a stop, not a computed result.
5. **FPSCR cause/flag/enable.** Recommend: not updated by arithmetic, enable bits nonzero refused, documented as divergence; reconsider only with a hardware or manual-cited flag model.
6. **Second oracle set.** Recommend QEMU `float_madds.ref`/`float_convs.ref` (fetch-only parse) and TestFloat level 1 (fetch-only build) as required local lanes; GNU sim as optional smoke only. Needs owner approval of one more small fetch (about 2 MB tarballs) consistent with the v0.5 fetch-only approval.
7. **Mutation lane and pins.** Recommend the 30-mutant list above, MUTANT lines pinned before the first Core edit, each "L only" mutant given a second killer.
8. **Guest recipe.** Recommend `-m4-single-only`, `-ffp-contract=off` unless a fused form is the point, startup sets FPSCR RM=0 explicitly, `double` excluded, torture float subset by census; run the early census before committing to the torture lane.
9. **Tier split.** Recommend portable: literals, property run, contract, L mutants; local: corpus, TestFloat, QEMU refs, torture, guest.
10. **Wording.** Recommend the sentence "agreement with an admitted subset of a Reicast-generated corpus, IEEE edge cases checked against Berkeley TestFloat and QEMU sh4 references, and manual-cited literals; not hardware accuracy; cause/flag bits unmodeled".
11. **Order of work.** Recommend: manifest of 66 files and Python census with predicted ledger, then literals and Python reference, then pin MUTANT lines, then Core.

Sources: [SingleStepTests/sh4](https://github.com/SingleStepTests/sh4), [GNU sim SH tests](https://gnu.googlesource.com/binutils-gdb/+/refs/heads/master/sim/testsuite/sh/), [QEMU sh4 tests](https://github.com/qemu/qemu/tree/master/tests/tcg/sh4), [QEMU multiarch float tests](https://github.com/qemu/qemu/tree/master/tests/tcg/multiarch), [Berkeley TestFloat](https://github.com/ucb-bar/berkeley-testfloat-3), [testfloat_gen docs](https://github.com/ucb-bar/berkeley-testfloat-3/blob/master/doc/testfloat_gen.html), [Berkeley SoftFloat](https://github.com/ucb-bar/berkeley-softfloat-3), [GCC ieee torture directory](https://github.com/gcc-mirror/gcc/tree/releases/gcc-16.2.0/gcc/testsuite/gcc.c-torture/execute/ieee), [SH-4 software manual](https://www.renesas.com/en/document/mas/sh-4-software-manual).
