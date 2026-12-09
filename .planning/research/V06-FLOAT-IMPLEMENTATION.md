# v0.6 single-precision float: where the IEEE operations come from and how the code is shaped

Lens: portable C, dependency, rights. Labels: [OBS] read or run this session, [INF] my inference, [UNK] not known.
Read: NEXT5-DIFFERENTIAL-CPU.md sec. 5 to 8, AGENTS.md, AUTONOMY.md, src/db_internal.h, src/db_cpu.c, CMakeLists.txt, MILESTONES.md, v0.5-REQUIREMENTS.md.
Scratch experiments lived in the session scratchpad; nothing but this file was written in the repo.

## 0. Bottom line

Write own C17 binary32 code (about 350 to 450 lines, one private unit `src/db_fpu.c` plus a 30-line private header section). Check it against a fetch-only, uncommitted TinyEMU SoftFP or Berkeley oracle plus the SingleStepTests vectors. Do not copy TinyEMU or SoftFloat into the tree in v0.6. Reason: no project license exists, the copy would not build strict without edits, it is mostly code v0.6 does not use, and the unit is small enough to review. Fallback if the owner prefers a copy: an attributed TinyEMU subset (sec. 1a), after the license-before-copy decision.

## 1. Facts gathered

[OBS] Project state.
- No LICENSE, COPYING, NOTICE or THIRD_PARTY file exists at the repo root. PROJECT.md line 219 and AUTONOMY.md line 116 list license, visibility and publication as open owner decisions. README.md lines 376 to 379 say no third-party binary or content is included and licensing is undecided.
- Copied or third-party material is tracked only by prose: README "Fixture provenance and limits", docs/verification.md (vector lane, fetch-only, per-file hashes), and AUTONOMY.md ("admit each fixture with exact source/revision ... rights"). No third-party source file is in `src/`, `include/` or `tools/` today [OBS: grep for copied/third-party/provenance found only those docs and CMake line 79]. A copy would be the first, so it needs a new tracking convention.
- Core size: `src/db_cpu.c` 1,134, `src/db_internal.h` 160, `src/dreamblast.c` 828, `include/dreamblast/dreamblast.h` 172; total 2,294 (`wc -l`). v0.5 stop rule was 2,517 (v0.5-REQUIREMENTS.md line 92); v0.5 closed under it.
- Build: `db_strict()` in CMakeLists.txt applies C17, `C_EXTENSIONS OFF`, `-Wall -Wextra -Wpedantic -Werror` (GNU/Clang) or `/W4 /WX` (MSVC), optional ASan/UBSan. Core sources are the list `DREAMBLAST_CORE_SOURCES = src/db_cpu.c src/dreamblast.c` (CMake line 29). Local compilers: Apple clang 21, gcc (`/usr/bin/gcc`).
- Decode: `uint8_t decode[65536]` per instance, filled once by `db_decode_init` from `db_rows[]`; row index plus one must fit a byte (`_Static_assert <= 255`). `db_rows` has 154 rows [OBS, grep count], so about 100 rows of headroom. Dispatch is `switch (row->op)` on a `db_op` enum. Unknown words stop with `DB_STOP_UNSUPPORTED_OPCODE`.
- `db_machine` is private (`db_internal.h`); `db_snapshot` is public (gpr, pc, retired, pending branch, t). `DB_SR_MASK` 0x700083f3 already carries the FD bit (0x8000). No FPU state exists.

[OBS] Upstream, downloaded to the scratchpad.
- TinyEMU 2019-12-21: `https://bellard.org/tinyemu/tinyemu-2019-12-21.tar.gz`, tarball SHA-256 `be8351f2121819b3172fcedce5cb1826fa12c87da1b7ed98f269d3e802a05555`. `MIT-LICENSE.txt` SHA-256 `a75690160a50d8085bcd25acf34faa5b1c484e15ffd0bd662e5f4d7a289da080`. Each softfp file carries "Copyright (c) 2016 Fabrice Bellard" plus the MIT text.
  - `softfp.c` 87 lines, `06b55368871da1fe972ac9ffb22ad52bad5a38f670884017af8111706517fd78`
  - `softfp.h` 181, `c408410c4795a7e78b40eb464a2dea4d0c8ebfdb95885f7023ce8c2b1d7686a0`
  - `softfp_template.h` 1,129, `5adc7e51ae3f70c3dc301e0a8b725af49d0249523967dcfe082ab8b35207bf8e`
  - `softfp_template_icvt.h` 171, `cf0de3682709ed7e359683174aa2b3c23dc927b5a27cbdc19c94dcbae01b7a81`
  - `cutils.h` 194, `ef5d66b3a8f3097bce57440e72e31e916e9baa1af0d04328c41d4b72d770f36d`
  - Sum 1,762 (NEXT5's 1,568 excludes `cutils.h`; confirmed 87+181+1,129+171).
- TinyEMU design: one macro template included per `F_SIZE`; rounding mode and flag word are arguments (`add_sf32(a, b, rm, &flags)`), no mutable globals. Modes RNE, RTZ, RDN, RUP, RMM. Flag bits V=16, Z=8, O=4, U=2, I=1 (as `1<<4..0`). Invalid returns `F_QNAN` 0x7fc00000. It has `fma_sf32` (single rounding), `sqrt_sf32`, `div_sf32`, i32/u32 conversions, compare.
- Experiment, own shim for `cutils.h` (typedef BOOL, glue macros, no GNU attributes), F_SIZE 32 only, no `byteswap.h`, no icvt: the template compiled with zero diagnostics under `clang -std=c17 -pedantic -Wall -Wextra -Werror` and under `gcc` with the same flags, and ran clean under `-fsanitize=undefined,address`. Checks run: 1.0 + 2^-24 under RTZ returned 0x3f800000 with inexact; (1+2^-23)^2 - 1 by `fma_sf32` under RTZ returned 0x34800000 (2^-22), which shows single rounding. So the template body is strict-C clean once the shim replaces `cutils.h`.
- Still not strict or portable as shipped: stock `cutils.h` includes `<byteswap.h>` (fails on macOS) and uses `__attribute__`, `__builtin_expect`; `softfp.c` uses `__builtin_clz`/`__builtin_clzll` (no MSVC equivalent, and the project has an MSVC warning policy); `offsetof` is redefined; `1 << 31` style masks in `softfp.h` (`FSIGN_MASK32`). A usable subset therefore edits 3 files, which makes it a modified copy that needs a modification note.
- Non-comment, non-blank lines in the 32-bit-relevant part of `softfp_template.h` (lines 1 to 769, covering pack, round, add, sub, mul, fma, div, sqrt) are 674 [OBS, awk]. Min/max/compare/fclass add 153; 64-bit and 128-bit conversion blocks, lines 943 and up, are dead for binary32-only use.
- Berkeley SoftFloat 3e: `https://github.com/ucb-bar/berkeley-softfloat-3`, tree at `afdc157e71f0d97508301ac0965defead49c679b` exists [OBS]; current HEAD in my clone is `7ba7965422693f5f45b41378481f25916673d3b1` (2026-12-04), so the pin in NEXT5 is an older commit, not HEAD. `COPYING.txt` SHA-256 `145ea96b4a4a04a1a7738d2a2bf9e830f861971e69606187b018d9e8fc0b95c7`, BSD-3-Clause, "applies to ... each source file individually", with a no-endorsement clause (UC Regents). `source/` holds 341 `.c` files for all formats; `f32_mulAdd.c` SHA-256 `867914dd6c8dc3a03e1369b7a65fb1cf2975ef2d1a1b5bbf3eeb1b8758cb3e2b`. Rounding mode and flags are `THREAD_LOCAL` globals `softfloat_roundingMode` and `softfloat_exceptionFlags` (`source/softfloat_state.c` lines 47 and 49); the shipped `platform.h` templates define `THREAD_LOCAL` as `_Thread_local`. NaN behavior is picked by choosing a `specialize.h` directory (8086, 8086-SSE, ARM-VFPv2, RISCV); SH-4 needs its own, so the "subset" still needs a hand-written specialization. NEXT5's closure count (49 `.c`, about 3,200 lines) is carried over, not re-measured.
- Other emulators [OBS via WebFetch]: Flycast's interpreter does FMAC as `std::fma(fr[0], fr[m], fr[n])` on the host and canonicalizes with `fixNaN` after arithmetic; FTRC maps NaN to 0x80000000 and saturates positive overflow to 0x7fffffff (comment says x86 would otherwise produce 0x80000000). The excerpt showed no rounding-mode or flush code, so where Flycast sets RZ/DN is [UNK]. QEMU's SH-4 reset sets `float_round_to_zero`, `flush_to_zero(1)`, `default_nan_mode(1)`, default NaN pattern with the sign clear and every fraction bit except the msb set (that is 0x7fbfffff), `snan_rule float_snan_bit_is_one`, and a TODO that the manual does not say whether tininess is detected before or after rounding.

## 2. Options compared

Numbers: "lines" are `wc -l` unless marked; Core cap counts `src/` and `include/`.

| | (a) TinyEMU subset copy | (b) own binary32 | (c) SoftFloat 3e subset | (d) restricted host float |
|---|---|---|---|---|
| Lines added | [INF] 1,000 to 1,300 raw for template (1,129) minus 64/128/min-max, plus shim, plus `softfp.h` cut; stock set is 1,762 | [INF] 350 to 450 | [INF] 3,000+ plus own `specialize.h` and `platform.h` | 0 library; about 60 wrapper |
| Rounding RTZ and RNE | yes, argument | write 2 modes only | yes, global | host `fesetround`; FPSCR RM 0 and 1 map, but see below |
| Flags V/Z/O/U/I | yes, argument | write | yes, global | host `fetestexcept`, optional on this compiler |
| Instance isolation | clean | clean | needs `_Thread_local` plus save/restore around each op; breaks if one host thread runs two instances mid-op only if state leaks, so wrapper must set and read around every call | process-wide FPU state, shared by the host app |
| FMAC single rounding | `fma_sf32` verified single rounded [OBS] | write; needs 48-bit product plus aligned addend, about 70 lines | `f32_mulAdd` | `fmaf` is correct only if libm has it; contraction rules differ by flags (NEXT5 sec. 5) |
| Strict `-std=c17 -pedantic` | clean after a `cutils.h` shim [OBS]; `__builtin_clz` still needs a portable `clz` (about 10 lines) | by construction | [UNK] not built here; uses `_Thread_local`, `__builtin` optional paths | clean, but behavior not portable |
| Subnormals, NaN, DN | RISC-V-style quiet NaN 0x7fc00000; wrapper rewrites to SH-4 pattern | only what SH-4 needs: with DN=1 inputs are flushed and subnormal results flushed, so no subnormal arithmetic is needed [INF] | wrapper required | host NaN and FTZ differ |
| Review burden | 3 edited files of third-party macro template, hard to read | one reviewer reads about 400 plain lines against the IEEE rules | high | low code, high uncertainty |
| License need | MIT notice must stay with the copy and any redistribution | none | BSD-3 notice in source and binary docs, no-endorsement | none |
| Defect risk | low for the lib, medium for the edits | highest of the library options, mitigated by oracle and vectors | low | corpus itself carries host artifacts (NEXT5) |

Judgment.
- [INF] (d) fails the project's own rule that float behavior is evidence-modeled and host independent; the per-instance reset value is RTZ with DN=1, and a pure-C host path cannot set per-instance rounding without mutating process FPU state. Reject.
- [INF] (c) is the strongest library and the wrong fit: globals, size, and a custom NaN specialization. Reject for v0.6; keep as a fetch-only differential oracle.
- [INF] (a) vs (b): (a) saves writing the hard bits (fma, sqrt, round-pack) but pays an edit-and-attribute cost, imports unreviewed 64-bit and 128-bit code paths unless trimmed, and needs a license decision first. (b) removes the timing dependency on the owner license decision and keeps the Core readable. Recommend (b) with (a)/(c) used as an uncommitted test oracle.

## 3. Recommended structure

Library and wrapper, separated.
- New private unit `src/db_fpu.c` (own code, pure functions): `db_f32_add/sub/mul/div/sqrt/fma(a, b, c, rm, *flags)`, `db_f32_from_i32(int32, rm, *flags)`, `db_f32_to_i32_trunc`, `db_f32_cmp`. All take and return `uint32_t` bit patterns, no `float` in the arithmetic, no globals, no `static` mutable data, no libm, no `<fenv.h>`. Only RM_RNE and RM_RTZ exist; the wrapper stops before calling with RM 2 or 3.
- Declaration in `db_internal.h`, in the same alias style as the existing `db_` cross-unit functions. Add the file to `DREAMBLAST_CORE_SOURCES`. [OBS] The source list is already a single variable and v0.5 centralised it; check the mutation lanes and identity inputs still enumerate the new file (NEXT5 sec. 6 says several tools hard-code the source list; v0.5 moved to a derived list, [UNK] whether every consumer follows it).
- SH-4 wrapper lives in `db_cpu.c` (or a small `db_fpu_sh4` section of it), never in the library: DN handling, denormal input check (stop `DB_STOP_UNSUPPORTED_OPCODE` or a new stop for DN=0 denormal), NaN canonicalization to the SH-4 qNaN (0x7fbfffff per QEMU's pattern; [UNK] confirm against the vector corpus and manual), FPSCR cause/flag/enable composition, FD (SR bit 15) check, PR/SZ/FR selection, FTRC NaN and saturation rules.
- Flag bit mapping is a shift: library V=4, Z=3, O=2, U=1, I=0 (TinyEMU convention) versus SH-4 FPSCR flag field bits 6 to 2, enable 11 to 7, cause 17 to 12 (cause has an extra E bit). [INF] Use own constants, not a copied header.

State in the instance (private `db_machine`, not public `db_snapshot`):
- `uint32_t fr[32]` (two banks of 16, bank chosen by FPSCR.FR; XF is the other bank), `uint32_t fpscr`, `uint32_t fpul`. Reset value of FPSCR is 0x00040001 (RM=RTZ, DN=1) [OBS NEXT5]. `db_reset` and `db_create` must restore them; a test that runs two instances with different FPSCR values proves isolation.
- Public API: [INF] keep revision 5 unchanged by exposing nothing in v0.6; float visibility for tests goes through the private header. If hosts need to read FR, that is a later API revision and an owner call.

Decode and dispatch.
- Float words are `0xFnnn`; decode is opcode-only, but behavior depends on dynamic FPSCR.PR and SZ, so rows map one-to-one to operations and the arm branches on PR/SZ (PR=1 stops as unsupported in v0.6). [INF] about 35 to 40 new rows (FADD, FSUB, FMUL, FDIV, FSQRT, FCMP/EQ, FCMP/GT, FLOAT, FTRC, FNEG, FABS, FLDI0, FLDI1, FLDS, FSTS, FMOV in 6 addressing forms, FMAC, LDS/STS and .L for FPSCR and FPUL, FRCHG, FSCHG); 154 + 40 = 194, under the 255 limit with headroom for about 60 more. The 64 KiB index and its overlap probe need no redesign. The `uint8_t` index becomes the constraint at roughly 255 rows; note it for the following milestone (double precision, FIPR, FTRV).
- FP-disable: with SR.FD=1 every float word, including FPSCR/FPUL transfers, raises the FP-disable exception (vectors H'800 and H'820 per NEXT5 sec. 8); this belongs in the wrapper, with own manual-derived literals.

Line budget and stop rule.
- [INF] Own library 350 to 450, wrapper arms and rows 250 to 350, state and header 40. Total 650 to 850 added to the Core cap (so 2,294 becomes about 2,950 to 3,150).
- Recommend cap: 3,150 total lines across `src/` and `include/` (current 2,294 plus 856), following v0.4's habit of adding a bounded net amount. Stop and rescope if exceeded: ship moves, FPSCR/FPUL transfers, FD checks, and the arithmetic that already passes, and report the rest unsupported.
- Interim stops: if own binary32 library passes none of its oracle checks after one plan's work (one executor), switch to option (a) only after the license decision; if the wrapper alone exceeds 450 lines, cut FSQRT/FMAC first.
- If option (a) is chosen, keep the copy out of the counted tree (`third_party/softfp/`), cap it separately by pinned file hashes (above), and keep the Core cap on own lines; report both numbers so the cap is not gamed.

## 4. Footguns, patterns, anti-patterns

- [OBS] FPSCR cause-bit staleness crashed a real game until Flycast PR 2531 (carried from NEXT5, merged 2026-10-07). Model cause as an explicit per-instruction clear-then-set, or list enables as unsupported and stop. Do not leave a flag word half-modeled.
- Rounding: FPSCR RM 0 is nearest-even, 1 is toward zero; RM 2 and 3 are reserved. Stop explicitly on RM 2/3; do not map them to RDN/RUP.
- Tininess before or after rounding is an open question even for QEMU's SH-4 model (TODO). Flush decisions at the min-normal boundary are exactly where a library and the vectors can disagree; record which side the corpus supports.
- FMAC rounds once (NEXT5 [OBS]); a software `mul` followed by `add` is wrong. Do not use `fmaf` in the runtime path (libm and contraction flags). Test with (1+2^-23)^2 - 1: single rounded RTZ gives 2^-22, double rounded gives the same only if the intermediate keeps the low bit, so use inputs whose intermediate rounding differs, and compute expectations independently.
- FTRC: NaN to 0x80000000 and saturation are in Flycast's comments; manual wording not re-read here [UNK]. Treat as a vector-checked rule, not library behavior (TinyEMU's RISC-V convention maps NaN to INT_MAX).
- FABS and FNEG, FMOV and FLDS/FSTS never canonicalize NaN; only arithmetic and conversion results do (Flycast pattern [OBS]). Putting canonicalization in the library would corrupt moves.
- Library NaN output: TinyEMU returns 0x7fc00000; SH-4 default is 0x7fbfffff per QEMU. Rewrite in the wrapper; do not edit the library constant.
- No `float` or `double` operands in Core arithmetic; do not rely on `-ffp-contract`, `-ffast-math`, `FENV_ACCESS`, or `long double`. Test oracles may use `<fenv.h>`, but they stay in `tests/` and `tools/`.
- No global rounding or flag state. A thread-local global is still shared between two instances run on one thread inside a nested host callback; pass state as arguments.
- Strict C: avoid `1 << 31` on signed int (use `UINT32_C`), shifts by 32, `__builtin_clz`; write `clz32` as a portable loop or a small table and verify with `-fsanitize=undefined`.
- Rights: never commit TestFloat, SoftFloat or TinyEMU files, vectors, or a harness derived from them without the permission rule in AGENTS.md; the oracle is fetch-only with a per-file hash manifest like the SingleStepTests lane. Generator lineage of the vector corpus is GPL-adjacent [UNK] (NEXT5), another reason to stay fetch-only.
- Anti-pattern: tolerance bands on float comparisons; use exact bits and a counted, rule-cited rewrite list (NaN pattern, FD, FPSCR mask).
- Lesson from other emulators [OBS]: Flycast relies on host `std::fma` and host float with NaN fix-ups; QEMU relies on a software float library configured once per CPU with explicit SH-4 NaN, flush and rounding policy. Dreamblast's determinism goal matches the QEMU shape, not the Flycast shape.

## 5. Adversarial pass on the recommendation

1. "Own code will have bugs; a library will not." True for the unmodified upstream, not for an edited copy. Mitigation: three independent checks (SingleStepTests float files, a fetch-only TinyEMU/SoftFloat differential over millions of random and edge operands for RNE and RTZ, and own literal tests for flags). Cost is a test tool, not shipped code. If the differential finds a defect after one repair cycle in a single rounding path, copying the TinyEMU function for that path is the fallback.
2. "400 lines is optimistic." [UNK] I did not write it. The cheapest check is a one-plan tracer: add, sub, mul in RTZ and RNE, 150 lines, differential run; extrapolate fma/div/sqrt (fma needs a 24x24=48-bit product plus a shifted addend with sticky bits, about 70 lines; div and sqrt about 35 each). If that costs more than one executor, flip to (a).
3. "A copy is cheaper and permissible." Probably true technically: MIT needs only the notice kept, and MIT is compatible with any later permissive or proprietary license. But [UNK] nothing yet recorded says the owner accepts a first third-party source file in `src/`, and 3 of the 5 files need edits (shim, clz, offsetof, signed shifts). Also the template is macro-generated code that is harder to review than 400 plain lines.
4. "Separate unit hurts the Core's single-file mutation lanes." NEXT5 flagged hard-coded single-file source lists; the v0.5 split (db_cpu.c) already forced a derived list. [UNK] whether every mutation lane and the identity input follow `DREAMBLAST_CORE_SOURCES` for a third file; the first plan must prove it with the build-identity digest changing when `db_fpu.c` changes.
5. "Instance state in db_machine breaks snapshot or replay." The public snapshot is unchanged, so replay and artifact digests of existing guests must remain identical; an explicit guard is that all 42 existing suites and the throughput baseline are rerun unchanged after the first plan.
6. "Rows near 255 limit." After ~40 float rows the table sits at about 194; the next milestone (double precision, FIPR/FTRV/FSCA) will not fit. Either widen the index to `uint16_t` (128 KiB per instance, halves cache density) or move to two-level dispatch then. Not v0.6.
7. "Throughput." Dispatch is unchanged (indexed switch); added arms only cost when executed. Re-run the throughput tool to confirm no change on existing guests; [UNK] cost of software float per op (est. tens of ns; fine for the CPU-bound guest scale, relevant only to later performance goals).
8. "Wrong NaN pattern 0x7fbfffff." Taken from QEMU, not from the manual; the vector corpus (Reicast-generated) may reflect Reicast behavior, not hardware. Report agreement as "with the admitted subset", as NEXT5 says.

## 6. Decisions to confirm, with recommendations

| # | Decision | Owner or discuss-phase | Recommendation |
|---|---|---|---|
| 1 | Float source: own code vs attributed copy | Discuss-phase can decide; owner only if a copy is chosen | Own C17 unit `src/db_fpu.c`, oracle fetch-only; copy is a fallback |
| 2 | License before any copy | Owner (open decision) | Do not copy until a project license is chosen or the owner says internal-only copying with MIT notice is acceptable; either way keep the notice, a `third_party/` provenance entry with the SHA-256s above, and a modification note. MIT and BSD-3 do not constrain a later license choice beyond the notice |
| 3 | Core cap | Discuss-phase | 3,150 total lines across `src/` and `include/` (+856); stop rule as in section 3; if a copy is used it is tracked separately |
| 4 | Where wrapper lives | Discuss-phase | In `db_cpu.c` for v0.6; extract `db_fpu_sh4.c` only if the CPU unit passes about 1,700 lines |
| 5 | State visibility | Owner if public | Private fields only, API revision 5 unchanged; no public float state in v0.6 |
| 6 | Unsupported stops | Discuss-phase | Stop on PR=1 arithmetic, RM 2/3, DN=0 with denormal input, and FPSCR enable bits; reuse `DB_STOP_UNSUPPORTED_OPCODE` unless a new stop reason is needed (public enum change is an API decision) |
| 7 | NaN canonical pattern | Evidence | Start from 0x7fbfffff, verify against the corpus and manual; record the source |
| 8 | Oracle policy | Discuss-phase | Fetch-only TinyEMU/SoftFloat/TestFloat differential in `tools/` with pinned hashes; nothing committed; fails closed if missing, never a portable-tier pass |
| 9 | Early probe | Plan 1 | Build add/sub/mul only, run the differential, then decide whether to continue or switch to option (a) |
| 10 | Index width after v0.6 | Next milestone | Defer |

Sources: https://bellard.org/tinyemu/ , https://github.com/ucb-bar/berkeley-softfloat-3 , https://raw.githubusercontent.com/flyinghead/flycast/master/core/hw/sh4/interpr/sh4_fpu.cpp , https://github.com/qemu/qemu/blob/master/target/sh4/cpu.c , https://github.com/flyinghead/flycast/pull/2531 (carried from NEXT5, not re-read).
