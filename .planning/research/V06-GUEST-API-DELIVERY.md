# V06 specialist: guest journey, API and delivery shape

Lens: native API / adopter / SDK / delivery. Labels: [OBS] observed this session or in a cited file, [INF] inference, [UNK] unknown.
Sources: `AGENTS.md`, `.planning/PROJECT.md`, `include/dreamblast/dreamblast.h`, `docs/compiled-guest.md`, `tools/sh4-toolchain.json`, `.planning/research/NEXT5-DIFFERENTIAL-CPU.md` (NEXT5), `V05-PHASE17-18.md`, `.planning/milestones/v0.5-MILESTONE-AUDIT.md`, `LESSONS.md`.

## 0. Probe result (toolchain present locally; nothing built or bootstrapped)

[OBS] Pinned GCC 16.2.0 `sh-elf-gcc` is at `build-phase9/prefix/bin/` (ignored scratch, not on PATH). Probe sources and objects live in the session scratchpad, not the repo. Flags: `-std=c17 -m4-single-only -ml -ffreestanding -fno-builtin -fno-pic -nodefaultlibs -nostdlib`, compile only, then `objdump -d`. [UNK] link, run and byte-exactness at the guest link script were not done.

Probe content: a 2D rotation loop, a dot product on a struct, int-to-float and float-to-int casts, compare, negate, abs, divide, and `a*b/c` with `(int)` truncation.

| Level | Opcodes emitted (besides integer and `.word` literals) |
|---|---|
| `-Os` | `fmov` (16), `fmul` (10), `fadd` (4), `fsub`, `fdiv`, `fneg`, `fabs`, `fcmp/gt`, `float` (FPUL to FR), `ftrc` (FR to FPUL), `lds Rm,FPUL`, `sts FPUL,Rn` |
| `-O2` | the same set; no new float forms |
| `-O2 -fno-math-errno`, `sqrtf` | `fsqrt` |

- [OBS] `fmov` forms seen: register to register, load `@Rm`, `@Rm+`, `@(R0,Rm)` into FR. Stores (`fmov FRm,@Rn` forms) did not appear in this probe because results returned in FR0; [INF] real guests that write floats to RAM will need them. `fldi0`/`fldi1` and `fcmp/eq` are plausible and absent from the probe; include them in the admitted set.
- [OBS] No `lds`/`sts` to FPSCR, no `fschg`, no `frchg`: single-only code never touches FPSCR. [INF] That is the cheapest possible admission: the guest runs with the reset FPSCR (NEXT5 says reset is H'00040001: round toward zero, DN=1), so expectations must be computed under round-toward-zero, or the guest must set RM (needs `lds Rm,FPSCR`, which is admitted anyway in NEXT5 phase 16).
- [OBS] `sqrtf` with default `-fno-builtin` or math-errno calls external `_sqrtf` (undefined symbol, would need libm/libgcc). Original guests must use `-fno-math-errno` and `__builtin_sqrtf`, or avoid sqrt. `fdiv` is inline, no libgcc call. `double` under `-m4-single-only` is 32-bit float [OBS: `dd(double,double)` produced `fmul` and no call].
- [OBS] Only undefined symbol across probes: `_sqrtf` in the default-math-errno build. So a freestanding single-precision guest needs no libgcc [OBS]; guests that convert float to integer 64-bit, use `long long` division or float printf would [INF] need libgcc and are out.
- [OBS] `__SH4_SINGLE_ONLY__` is defined; `-m4-single-only` is a supported multilib-free flag in this build (v0.5 recorded "local compiler built with SH-4 single support but only `all-gcc`", NEXT5 line 100). Early check from NEXT5 is therefore answered for compile and disassemble; link and run remain.
- [INF] Toolchain bootstrap cost (1,940 s, 2.7 GB; `docs/compiled-guest.md`) is not re-incurred. The change is a flag edit in `tools/sh4-toolchain.json` (`cflags` carries `-m4-nofpu`, a separate float guest block or a per-guest cflags override is needed) and it invalidates attestation/manifest hashes for the guest recipe only. [UNK] whether `attest-tools` treats the flag change as stale; budget a trial.

## 1. Candidate positive journeys

| Candidate | Adopter value | Verification cost | Risks | Verdict |
|---|---|---|---|---|
| A. Original C guest, `-m4-single-only`, no libgcc: rotation/projection of a fixed vertex set into a 320x240 tile, framebuffer plus serial result | High: the first thing an adopter writes is 3D math; follows the exact v0.2/v0.3 compiled guest pattern (`compiled.c`: source, ld script, fixture JSON, installed-SDK consumer, controls) | Low: independent pixel/value model is plain host C or Python with exact binary32 and round-toward-zero helpers; every pixel compared to literals; recipe machinery exists | Model must reproduce RZ rounding and DN=1 flush; a host-FPU model silently uses round-to-nearest (NEXT5: restricted host float rejected). Keep the model in Python `fractions` or integer arithmetic | **Recommend as primary** |
| B. Public-domain outside float program | Highest credibility ("software we did not write") | Moderate once found | [OBS] The only public-domain source already approved is Marcus Comstedt's example set (https://mc.pp.se/dc/sw.html: video.s, serial.s, maple, cdfs, sound, tatest, tetris.s). None is stated to use float; `tatest` needs the tile accelerator (not modeled); `cdfs`/`maple` need devices/newlib; `video.s`/`tetris.s` target other hardware (VMS tetris is a different CPU). [UNK] no float-using public-domain DC program with a clear grant was found. KOS examples are copyrighted (NEXT-HOMEBREW-ADOPTER line 35) and need libgcc/newlib | Do not make primary. Keep as a time-boxed lead hunt only (below) |
| C. GCC torture float lane | Broad third-party-authored coverage (cheap in effort) | Reuses `tools/gcc_torture.py`; today `-m4-nofpu` and `needs_libgcc` skip float | [OBS] 1,692 sources already run; the float subset (`gcc.c-torture/execute/ieee/*`, `*-float*`) leans on libgcc routines for double, long long conversion, `printf`, and host-style NaN/inf handling that SH-4 RZ/DN=1 semantics break. Pass-or-skip classification has a large unknown share. [INF] expected pass count small and manifest churn high | Secondary: add as a closeout lane only after the primary exists, with floor from first run; a failure there never blocks the milestone (stop rule) |

[INF] Recommended primary: **A**, with C as a tracked non-blocking breadth lane and B as a bounded research item. Rationale: A is fully under project control (rights simple, same recipe path), exercises exactly the instructions GCC emits [OBS], and its expectations are independent of Core. The "third-party" strength comes from the vector lane (Reicast corpus, bit comparison; NEXT5 sections 4-6), not from the guest.

Make A meaningful, not toy: choose operations that exercise add, sub, mul, div, int<->float conversion, compare and one mixed rounding-sensitive case (a value that differs between RN and RZ, so a nearest-rounding bug fails). 16 to 32 vertices, fixed rotation angles from a literal table, output both a rendered tile (pixels) and a small serial dump of final float bit patterns (the serial path already exists in the program profile, `db_drain_serial`). [INF] Pixels alone hide low-bit errors; the serial bit dump makes the check bit-exact at no API cost.

B hunt (time box one handoff): list candidates, record grant text, check `objdump` for `fmov/fadd` and for `jsr` to library symbols. Do not adopt an item without a literal grant sentence, per `AGENTS.md`.

## 2. Profile admission and API

- [OBS] `dreamblast.h` has three profiles: diagnostic (256-byte RAM), scene (16 MiB, framebuffer/Maple/AICA) and program (serial capture, `DB_PROGRAM_EXIT`). `db_snapshot` holds GPR, PC, retired, branch pending, T only; no FPSCR/FR/FPUL/MACH. The API revision is 6.
- [INF] Admit float in **program and scene profiles only**; the diagnostic profile must keep refusing (retained tiny profiles keep prior behavior; LESSONS Phase 6 "gate by selected profile"). The tracer (positive journey A) wants the scene profile for pixels; the serial bit dump needs the program profile. A single guest cannot use both today [OBS: serial is program-only, framebuffer scene-only]. Options: (i) the guest writes result floats to RAM, host reads them with `db_read_memory` (works in both, no change), pixels in scene only. Recommend (i): scene profile guest, final values in RAM at a documented address, plus pixels; add a program-profile variant only if the float outside-program lead appears.
- FPSCR/FR/XF visibility: [INF] hosts do not need it for adopter value; guests deliver results through memory. Final-register readout is a test convenience. Recommend **API revision 6 stays unchanged**: no new `db_snapshot` fields (struct growth changes layout and breaks the revision contract), no new functions. Float state is private; private tests include `src/dreamblast.c`/`db_cpu.c` already (NEXT5 line 73) and can read it. If a public state view is later wanted, that is a revision 7 decision with its own milestone; not a reason to add it now. [UNK] whether the vector lane's final-FR comparison needs a private-test accessor only; NEXT5 says it uses the wrapper, so private is enough.
- Stop reasons: [INF] reuse `DB_STOP_UNSUPPORTED_OPCODE` for FIPR/FTRV/FSCA/FSRRA/FCNV*/double-precision forms and for `FPSCR.PR=1`, `SZ=1` (pair moves) if SZ not admitted, FD=1, DN=0 denormal operands, RM 2/3 and enable bits (NEXT5 wrapper: explicit stop). No new `db_stop` enum value (adding one is an API change). Make each refusal atomic with no partial state change, the existing contract.
- Documentation of the contract belongs in public docs and header comments only (limits text), not the type.

## 3. Delivery shape

Phase count: three (prior plan was 15-17 in NEXT5; v0.6 renumbers 19-21). [INF] Four if the carried debt gets its own phase; recommend folding debt into phase boundaries instead, see below.

| Phase | Content | Evidence at phase close |
|---|---|---|
| 19 Float tracer | Smallest vertical slice across the whole journey: FPSCR/FPUL/FR/XF state, `fmov` forms, `fadd`, `fmul`, `float`, `ftrc`, `lds/sts FPUL`, one tiny original guest compiled `-m4-single-only` ending in a framebuffer pixel and a RAM float, installed-SDK consumer, one negative control (unsupported FIPR). Also first torture-float trial and Linux/native smoke at the start (shift left) | Journey A at 2 or 3 operations; vector lane unchanged and green |
| 20 Float breadth and vectors | Remaining single-precision forms (`fsub`, `fdiv`, `fsqrt`, `fcmp/eq|gt`, `fneg`, `fabs`, `fldi0/1`, `fsts/flds`, `fmac`, `fcnvsd` out), FP-disable (SR.FD) behavior; vector lane comparison wrapper (NEXT5 phase 16: 41+8 files, comparison exact, recorded rewrites only: NaN to SH-4 qNaN, FD to 0, FPSCR mask); exclusion ledger with manual citations | admitted/judged/refused ledger, mutant lowering a count |
| 21 Full guest, debt, closeout | Full journey A (rotation/projection with independent model), optional torture-float lane, v0.5 carried debt, throughput pair vs v0.5 (Phase 15 harness), native background lane, docs, audit | requirement coverage, closeout |

Tracer-first [INF]: phase 19 must produce a pixel from a float computation across public API before any vector wrapper work; otherwise v0.5 repeated the lesson "tracer spanning too much for one handoff" (LESSONS Phase 9) only in reverse. Keep plans bounded (each handoff a concrete artifact).

Requirement categories (IDs for roadmapper): **FPU-** state and instruction forms, refusals, FPSCR policy; **VEC-** third-party vector comparison, ledger, wrapper, controls; **GUEST-** original float guest, recipe, SDK consumer, controls; **QUAL-** (continue numbering from QUAL-13) torture float lane, throughput, debt, closeout; keep **PROG-** only if a public-domain float program is found. [INF] Expect about 14 to 18 requirements.

Core size bound [INF]: v0.5 ended at 2,294 total lines (limit was net +1,200 = 2,517). NEXT5 estimates 400-600 lines for float plus library copy; the SoftFP/SoftFloat copy is [UNK-owner decision] (NEXT5 line 108: approve MIT copy, require license, or own code). Recommend **net growth bound +900 total lines in `src/` and `include/`, ceiling 3,194, excluding any attributed third-party copy that the owner approves, which gets its own ledger and own size cap (SoftFP closure is about 3,200 lines per NEXT5 for SoftFloat; TinyEMU SoftFP smaller [UNK])**. Counting rule must be stated up front; v0.4's confusion (inserted vs net, PROJECT.md line 210) cost a discussion. Stop at 90%: 810 net lines.

Fold in from v0.5 debt (`v0.5-MILESTONE-AUDIT.md`):
- [OBS] QUAL-09 (Linux portable) was satisfied for 36/36 at the frozen ref; carried: `tools/linux_portable.py` image-build path unexecuted since CR-01 fix with no control, no HEAD rerun, `test_linux_portable.py`/`test_throughput.py` not in required suites. Recommend fold: add both suites to required, one control for the image-build path, one HEAD Linux run in phase 21 (a single check; cost [OBS] under translation, runner exists).
- GCC corpus `final.json` in ignored scratch: fold the manifest check into the closeout command list; cheap.
- 16 deferred review findings (WR-01..WR-10, IN-01..IN-06): do not take all. Triage in phase 19 start into three buckets: touches files float changes (`db_cpu.c`, `dreamblast.c`, recipe tools) fix with that work; independent small fixes batch as one plan; rest re-defer with owner-visible rationale. [INF] Cap the debt plan at one phase-slot of effort; no bucket-3 item blocks a requirement.
- Summary-metadata gaps (18-07, 15-05/15-07 frontmatter): fix mechanically at the end; they are audit noise.
- Do NOT fold: hosted CI, native arm64 Linux, LaunchServices, 216-byte and 484-byte native lanes, own-window key delivery (stay "unqualified by design", audit line).

CI and time costs [OBS where cited]: torture run 21-28 s per level at 8 jobs compile cost (V05-PHASE17-18); full check suite 50 of 50 on Release and sanitizer. New cost this milestone: vector wrapper tests (NEXT5: vector runtime "trivial", [UNK] unmeasured in C) and one added guest build (about as long as the other compiled guests; compile is seconds, not the bootstrap). [INF] A float torture lane adds roughly another 20-30 s per level if its manifest is separate; keep it a separate local lane, not inside the canonical check, as v0.5 did.

Shift-left verification [INF]:
1. Phase 19 day one: link and run the probe from section 0 as a Core-less compile check, plus the GCC float skip census (count how many torture sources contain float types and what they call), both non-evidence trials.
2. Write the independent model (Python exact-rational binary32 with RZ and DN=1) before Core code; self-test it against 20 hand-computed vectors and against the vector corpus' non-NaN single-precision arithmetic files (NEXT5 says these match an exact-rational reference bit for bit [OBS]). This catches the "model and Core agree because both are wrong" failure early.
3. Run the vector lane on every Core change after phase 19 (v0.5 rule: any Core change reruns the vector lane).
4. Reuse mutants: one Core mutant (switch RZ to RN) must change the guest result and fail the control.

Background-only native lane [per AGENTS.md]: [INF] float needs no new native behavior; the existing scene lane displays the same framebuffer. Run the guest's native check (if any) as a background launch bounded by the current native budget, record the exact artifact, and never take focus; a timeout is diagnosed, not a reason for foreground. The older 216- and 484-byte lanes stay unqualified.

## 4. Adversarial pass

How the milestone fails to deliver adopter value:
1. [INF] Passing vectors but no adopter program: the vector lane is "agreement with a Reicast-derived subset" (NEXT5). If the guest slips, the milestone ships a number with no visible behavior. Stop rule: if phase 19's tracer does not produce a float-computed pixel in the installed SDK, stop and re-plan before breadth.
2. [INF] The toy guest: a single `x*c - y*s` proves nothing about rounding. Mitigate with the RN-vs-RZ-sensitive case and a mutant control.
3. [INF] Model shares Core's bug (same author, same assumption of reset FPSCR). Mitigate: model in a different language/path (Python exact rationals), reviewed against the corpus.
4. [INF] "Float works" claim overreach: no double, no FIPR/FTRV, no FPSCR trap enables, no FPSCR.PR/SZ pair mode; public wording must say so. GCC `-m4-single-only` code can emit only the admitted forms [OBS]; guests built with `-m4` (default FPSCR switching) emit `fschg`/`frchg`/double ops and will stop with unsupported opcode, a refusal, which is good but must be documented.
5. [INF] libgcc creep: adopters who print floats or use `sqrtf` hit missing libs. Document the freestanding profile (`-fno-math-errno`, no libm) and make `_sqrtf` an example of a refusal at link time.
6. [INF] Budget blow: the SoftFP copy decision, FPSCR corner cases (RM, DN, cause/flag bits, NaN quieting; stale cause bits crashed a real game, NEXT5 line 69) and exclusion ledger can balloon. Reduce: model cause/flag with own literals or list them unsupported.
7. [INF] Toolchain attestation churn from flag changes forces a rebuild of compiled guests and torture manifest (hash change); every Core change re-runs it. Budget one guest rebuild per phase.
8. [INF] Debt fold-in sprawl: 16 findings plus Linux plus docs repeats v0.5 phase 18's size. Cap as in section 3.
9. [INF] Executor handoffs too big (LESSONS Phase 9). Plans must name a saved artifact per slice.
10. [UNK] Throughput regression from float state (more per-instruction branches); measure with the v0.5 paired harness; under 5% is not measurable (V05-PHASE17-18 section 4).

Stop rules (proposed):
- Core net growth reaches 810 lines (90%): stop, report, owner decides.
- Phase 19 tracer not green after one planning round: cut to `fmov/fadd/fmul/ftrc` and the pixel guest only.
- Vector wrapper cannot stay exact (needs rewrites beyond the recorded NaN/FD/FPSCR-mask set): cut phase 20 to moves, arithmetic that is exact, and FP-disable; mark the rest tested-unsupported with ledger entries (NEXT5 line 98).
- No public-domain float outside program after one time-boxed hunt: ship A alone; do not stretch.
- Any failed model-versus-Core disagreement is investigated before any new instruction.
- Torture float lane unclassifiable after first run: drop it; it is optional.
- Timeouts in native lanes: diagnose in background; no foreground fallback.

## 5. Decisions for discuss-phase (with recommendations)

1. Primary journey: A (original compiled C float guest). Recommend A; B as bounded research only; C optional closeout lane.
2. Profile admission: program and scene; diagnostic refuses. Recommend as written.
3. API revision 6 unchanged; no FPSCR/FR in `db_snapshot`; results via RAM and serial. Recommend unchanged; revisit only on a concrete host need.
4. Float library: approved attributed copy (SoftFloat BSD-3 or TinyEMU SoftFP MIT) versus own exact-rational code in C. Recommend own small code for add, sub, mul, div, convert, compare under RZ/RN with the vector lane as judge, unless owner prefers a copy; sqrt/fmac only if the vector lane passes. [UNK] size of own code; decide after the phase 19 tracer measures it. (Owner decision, material rights/cost.)
5. Admitted form set: `fmov` family (without SZ=1), arithmetic, compare, `float`/`ftrc`, `fldi0/1`, `fneg/fabs`, `fsqrt`, `lds/sts FPUL/FPSCR`; refuse FIPR, FTRV, FSCA, FSRRA, FCNV*, double (PR=1), pair mode, `FRCHG`/`FSCHG` [INF: GCC `-m4-single-only` never emits them [OBS]; NEXT5's phase 16 listed FRCHG/FSCHG files; recommend admitting FRCHG/FSCHG only if the vector lane makes it cheap]. Recommend approximate ops stay out (skmp model route later, per NEXT5).
6. FPSCR policy: reset H'00040001 (RZ, DN=1); accept RM 0/1, DN=1 only; stop on RM 2/3, DN=0 denormal operand, enables or cause/flag nonzero reads. Recommend as listed.
7. Core size: net +900 lines ceiling 3,194 total, third-party copy excluded with its own cap. Recommend; owner must say "total vs inserted".
8. Phase count and order: 3 phases (tracer, breadth/vectors, guest/debt/closeout). Recommend.
9. Debt fold-in: triage the 16 findings (three buckets), required suites for the two tools, one HEAD Linux run, no hosted CI/native arm64. Recommend; QUAL-09 repeat: yes, one run.
10. GCC float torture lane: optional, non-blocking, separate manifest. Recommend defer to phase 21 stretch.
11. Toolchain: add a float guest recipe (`-m4-single-only -ml`, `-fno-math-errno`) as a second block in `tools/sh4-toolchain.json`; keep the integer guests at `-m4-nofpu`. Recommend; run `attest-tools` trial first.
12. Bound the model: independent expected values in Python (exact rational) versus a second C implementation. Recommend Python; vector corpus as cross-check.
