# v0.5 candidate: Differential SH-4 Core (feasibility, size, shape)

**Checked:** 2026-12-01. Nothing is selected. [OBS] fetched or measured, [INF] inferred, [UNK] unknown.
Method: pinned data read with throwaway scripts kept outside the repo; no downloaded code run or copied. "Reference model" means a Python reading of SH-4 semantics written for this check. The Core was **not** run against vectors.

## Verdict

[INF] Feasible. Three phases is right only if cut as in section 8. The proposal understates the Core opening and integer growth, and overstates float risk: basic float arithmetic can be compared bit for bit. It must not trust the corpus raw: several whole files contradict the manual or test nothing.

## 1. Corpus facts: [SingleStepTests/sh4](https://github.com/SingleStepTests/sh4)

- [OBS] MIT (2024 SingleStepTests). Head `48975cb1a9569abb5a0cba587013ea54edf79100` (2026-06-14), 24 commits; API lists no issues or pull requests, open or closed. No newer commit since the v0.4 research.
- [OBS] 233 `*.json.bin`, each 394,000 bytes (500 records of 788: initial state, final state, 4 cycle records, 5 opcodes; little-endian, size and magic fields). 116,500 vectors, 91.8 MB; commit tarball 38.6 MB, 3.9 s here.
- [OBS] SHA-256 over the name-sorted `<file sha256><2 spaces><name>` lines: `9f498d4f5dad693281c4b380c8ad8b23c4ccf87222f18e25488f9cda8c7fb253` (233 lines, 23 KB).
- [OBS] Generator (README): parts of the author's own emulator hacked into Reicast's interpreter, one file per encoding and PR/SZ; [INF] register and operand values are random bits. README branch `raddad_testgen` of `github.com/ncarrillo/reicast`; repo and branch return 404. [UNK] generator license; it cannot be inspected, rerun or fixed here.
- [OBS] 175 non-`1111` files (8 of them FPUL/FPSCR transfers), 58 `1111` files. No MAC.W, MAC.L, PREF. No exception coverage; every initial FPSCR has cause, flag and enable zero, and no float arithmetic vector sets one.

## 2. What a harness must provide

- [OBS] Flat 32-bit memory. Fetch at PC..PC+6 returns `opcodes[0..3]` (NOP, op, `ADD R1,R1`, NOP); any other address returns `opcodes[4]` (`ADD R2,R2`). Run 4 instructions; the third is the delay slot for branches.
- [OBS] At most one read and one write per instruction (1, 2, 4, 8 bytes); check address, size, value, and that none is missing or extra. 9 vectors have data inside the code window.
- [OBS] Not stated in the README text: a data access is recorded one cycle **after** its instruction's fetch (README's own example shows it).
- [OBS] `R` is the active bank, `R_` the other; they swap when effective bank (MD and RB) changes. `FP1` is always the active FR bank and `FP0` is XF, whatever FPSCR.FR says. DRn high word is the even register; a pair load puts the low address in the even register.
- [OBS] Do not port the README float comparator: `(theirs - mine) < 0.0000001` accepts every larger result, plus four hard-coded exceptions. README calls `fetch_val` bugged (6 of 466,000 differ from the opcode table); use `opcodes`.

## 3. Measured oracle quality

[OBS] Reference model over all integer and FPU-transfer vectors: after applying the access-timing and effective-bank rules of section 2, only 9 files disagree. [INF] This is strong evidence the integer corpus is usable; it is not hardware truth.

| Disagreement or defect [OBS] | Vectors | Manual ([SH-4 software manual](https://www.renesas.com/en/document/mas/sh-4-software-manual), REJ09B0318-0600) [OBS] |
|---|---|---|
| TRAPA: no exception entry; SSR, SPC, SGR unchanged | 500 of 500 | 9.100: saves PC+2, SR, R15; jumps to VBR+H'100 |
| RTE: delay slot runs on the **old** register bank | all 200 bank-changing | 9.79: slot sees restored SR (Core matches the manual) |
| LDC / LDC.L to SR (and RTE): RB cleared when new MD=0 | 135 / 120 | SR = value AND H'700083F3 |
| LDS / LDS.L to FPSCR: reserved bits kept | 500 + 500 | masked with H'003FFFFF |
| FCNVSD, FCNVDS generated with PR=0 only; nothing changes | 1,000 | PR=0 is undefined: vacuous files |
| FTRC single: large positive gives H'7FFFFF80; NaN gives 0 | 98 + 2 | 9.46: H'7FFFFFFF and H'80000000. Hardware [UNK] |
| NaN results are the host's (H'7FC00000, H'7FF80000...) | e.g. 109 FSQRT.S | qNaN H'7FBFFFFF / H'7FF7FFFF FFFFFFFF |
| SLEEP stalls PC; BF/S or BT/S onto itself runs a 5th instruction | 500; 3 | generator artifacts [INF] |

- [OBS] The corpus also executes states hardware would trap or leaves undefined: unaligned data (14,117 integer, 7,466 float), privileged forms with MD=0 (3,982 further integer vectors by my filter), SR.FD=1 (half of float), reserved RM=2/3 (half of float), denormal input with DN=0.
- [OBS] Float: with RM 0 or 1, FADD, FSUB, FMUL, FDIV, FSQRT (single and double), FMAC (fused), FLOAT, FCMP and double FTRC match an exact-rational reference bit for bit, apart from NaN pattern and DN=0 denormals. All 31 move, sign, constant, FRCHG and FSCHG files (15,500) match. Special cases are thin (a few NaN or denormal operands per 500 tests), and only about 95 of 500 single FADD pairs are close enough in magnitude to stress alignment.
- [OBS] Approximate ops are host artifacts: FIPR matches a float fused-multiply-add chain 178/178 (FTRV 621/739); FSRRA matches two-step host float 114/114. Manual 6.6.1 gives only an error bound for FIPR/FTRV; FSCA and FSRRA are not in that manual.

**Admission under a hardware-valid policy** [OBS counts, INF policy]:
- Integer: 167 files; the Core decodes 48 today, **119 are new**. Setting aside TRAPA, RTE, both SR loads and SLEEP leaves 81,000; drop unaligned, privileged-in-user and 3 self-branches: **62,898 admitted, all agreeing with the reference model**. The Core's user-mode refusal may remove a few more [INF].
- Single precision (41 `1111` files, PR=0, includes pair moves): 20,500; drop unaligned and reserved-RM arithmetic: **11,310** with SR.FD forced to 0 on both sides (5,813 if FD=1 is dropped). DN=0 denormals and disputed FTRC ranges come off too. Plus the 8 transfer files.

## 4. Other oracles

| Source | License | Use |
|---|---|---|
| [GNU sim SH tests](https://sourceware.org/git/?p=binutils-gdb.git;a=tree;f=sim/testsuite/sh;hb=HEAD): 77 `.s` incl. MAC, FPU | [OBS] sample has no header; [INF] GPL-3.0-or-later | Best second opinion not from Reicast. Self-asserting assembly, pass/fail by trap. Fetch-only; later |
| [QEMU tests/tcg/sh4](https://github.com/qemu/qemu/tree/master/tests/tcg/sh4): MACL, MACW, ADDV, SUBV, float refs | [OBS] GPL-2.0-or-later (MACL file) | Leads; user-mode programs, QEMU-made float refs |
| [skmp FIPR/FTRV/FSCA/FSRRA model](https://gist.github.com/skmp/4bd7b38149fc455978b5104201573236) | [OBS] MIT, 498 lines, integer-only C99, file SHA-256 `cc95d6a3ede9ab57b6f332fcec5dacc97cda16515699dcdcd4bcf4978c869d2f` | [OBS] author claims 0 mismatches on a real Dreamcast ([write-up](https://skmp.dev/blog/sh4-fpu/), says manual pseudo-code is partly wrong). [UNK] independently unverified. Route for the later approximate slice |
| Berkeley TestFloat (not fetched) | [UNK] | Possible IEEE library check, not SH-4 |

## 5. Host-independent float in strict C17

Differences to control: FPSCR PR/SZ/FR; reset value H'00040001 (**round toward zero**, DN=1) [OBS]; DN=1 flushes, DN=0 denormal input raises an FPU error [OBS]; SH-4 inverts the quiet/signalling NaN bit [OBS]; FMAC rounds once [OBS]; double FADD/FSUB has a silicon erratum (manual 6.7.4) no IEEE library reproduces [OBS].

| Option | Size and license | Judgment [INF] |
|---|---|---|
| Restricted host float | 0 files | Reject. Needs rounding-mode control; fused contraction depends on flags ([GCC](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html): off under `-std=c17`, fast otherwise [OBS]); host NaNs and FTZ differ; the corpus itself carries these artifacts |
| [TinyEMU SoftFP](https://bellard.org/tinyemu/) 2019-12-21 | [OBS] MIT; `softfp.c/.h` + 2 templates (1,568 lines) + `cutils.h` (194); rounding and flags passed as arguments, no mutable globals; portable path without 128-bit ints; has fused multiply-add | **Prefer.** `cutils.h` has GNU attributes and includes `byteswap.h` outside Windows ([INF] absent on macOS), so needs a small shim. [UNK] strict-C17 warning build |
| [Berkeley SoftFloat 3e](https://github.com/ucb-bar/berkeley-softfloat-3) `afdc157e71` | [OBS] BSD-3; f32/f64 closure 49 `.c` + 7 headers, about 3,200 non-comment lines; global mode/flags, `THREAD_LOCAL` empty by default | Fallback. Mature, larger; globals break instance isolation unless defined thread-local |
| Own binary32 core | [INF] 300 to 500 lines | Avoids the license timing question; more defect risk. Vectors plus a host differential can check it |

Keep an SH-4 wrapper outside any copy: screen NaN and denormals, apply DN, canonical qNaN, explicit stop for DN=0 denormals, enable bits and RM 2/3. [OBS] Lesson: stale FPSCR cause bits crashed a real game until [Flycast PR 2531](https://github.com/flyinghead/flycast/pull/2531) (merged 2026-10-07). Model cause/flag with own literals or list them unsupported.

## 6. Seam, fetch and commit

- [OBS] `src/dreamblast.c` (1,173 lines) fetches and reads PC literals straight from RAM; data paths are inline; no PR, GBR, MAC, DBR or float state; `set_sr` swaps banks on RB only (safe only while MD=0 is refused). Tests already include the `.c` file for private probes.
- [INF] Seam: route all fetch/read/write (widths 1, 2, 4, 8) through three private functions; add a NULL-by-default bus pointer in `db_machine` that only a same-source test unit sets. Alignment and privilege checks stay above the bus. Public header and API revision 5 unchanged.
- [OBS] Do not call `db_load`/`db_reset` per vector: scene initialization clears about 26 MiB. Set private fields.
- [OBS] The one-file assumption is hard-coded in CMake identity inputs, several `tools/` source lists, two mutation lanes, the dormant check and tests. [INF] Growth will pass 2,000 lines, so split the CPU into a private unit once, first, with one derived source list.
- **Commit:** fetch script, per-file hash manifest, own C reader, exclusion ledger (file, rule, manual citation, pinned counts). **Never commit:** vectors, JSON transcodes, failing-state dumps or fixtures copied from them; regressions get own manual-derived literals.
- **Fetch:** by commit, verify each file's hash (not the archive's [INF]), bounded reader, ignored directory. Do not run `transcode_json.py`. Missing corpus fails the lane and is never a portable-tier pass. [UNK] data license effect of GPL-lineage generator: stay fetch-only.

## 7. Pros, cons, anti-patterns

**Pros:** first third-party breadth check; about 74,000 admitted vectors; exact float policy; adopter float guest; safety net for a later JIT. [INF] Vector runtime should be trivial; [UNK] unmeasured in C.
**Cons:** no help for exceptions, timing, MMU or devices; one quiet upstream with known defects and no retrievable generator; delays Holly/vblank; Core roughly doubles.
**Anti-patterns:** tolerance bands; file skips without a rule and count; letting exclusions change silently (fail on count drift or a rule that matches nothing); relaxing Core alignment or privilege rules for tests; changing the Core to satisfy TRAPA or RTE; reporting "116,500 tested" instead of admitted and excluded counts.
**Prior art:** QEMU had to [fix RTE delay-slot privilege handling](https://lists.gnu.org/archive/html/qemu-devel/2017-05/msg05665.html) (fetch uses the old mode) and configures SH-4 NaN, flush and reset behavior [explicitly in soft-float](https://github.com/qemu/qemu/blob/master/target/sh4/cpu.c) [OBS].

## 8. Slicing (3 phases, about 7 to 8 plans [INF])

v0.4 bounded inserted lines at 1,200 for the whole milestone; this one needs more.

| Phase | Scope and exit | Inserted Core lines [INF] |
|---|---|---|
| 15 Seam and integer | Plan 1: source list, split, bus seam, fetch/verify/reader, the 48 already-decoded files under the ledger, controls (flipped expectation, wrong hash, truncated file, missing corpus, extra access). Then 119 forms in family batches. SR/RTE/TRAPA keep own literals; MAC.W/L only with own literals or explicit unsupported | 700 to 900, excluding moved lines |
| 16 Single-precision float | 41 + 8 files: FPSCR, FR/XF, pair moves, FP-disable H'800/H'820 (covers FPUL/FPSCR transfers; own literals), wrapper plus library. Comparison exact; only recorded rewrites: arithmetic NaN results to SH-4 qNaN, FD to 0, FPSCR mask | 400 to 600, excluding the copy |
| 17 Float guest and closeout | Original C, `-m4-single-only`, no libgcc; expected pixels computed independently; SDK, native background lane, qualification | small |

**Out:** double precision (cheap later; vectors look good), FIPR, FTRV, FSCA, FSRRA, FCNV*, float exception traps, user mode.
**Stop rules:** if phase 15 exceeds its bound, ship the admitted integer set plus FP-disable only; if phase 16 cannot stay exact, cut it to moves and FP-disable and drop the float guest.
**Riskiest assumption [INF]:** the Core can open to a flat bus and absorb 119 forms without breaking the 42 suites and artifact-identity chain within one phase. **Cheapest check:** phase 15 plan 1; stop and re-size if it overruns one executor.
**Second early check (same plan):** [OBS] the local compiler was built with SH-4 single support but only `all-gcc` (no libgcc), guests use `-m4-nofpu`. Compile a short float probe with `-m4-single-only -nodefaultlibs`, link it and list its opcodes. [UNK] until run. The guest must set rounding mode or compute expectations under the round-toward-zero reset.

## Recommendation

Select v0.5 as the three re-cut phases above: private bus seam and integer admission against a fetch-only pinned corpus with a manual-cited exclusion ledger; exact-bit single-precision float behind an SH-4 wrapper over an attributed TinyEMU SoftFP copy (own code if the copy is refused); then a compiled float guest. Call passes "agreement with an admitted Reicast-generated subset", never hardware accuracy. If the roadmap's Holly source swap trigger has fired, decide that first (not assessed here).

**Owner decisions:**
1. Select this milestone and shape, or integer plus FP-disable only (two phases).
2. Float source: approve an MIT copy before the project license is chosen (permissive notice must be retained), require the license first, or write own code.
3. Approve fetch-only network use of the corpus (38.6 MB), with its local lane required for closeout and no corpus-derived data committed.
4. Confirm the line bounds as stop rules.
