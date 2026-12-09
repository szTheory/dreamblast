# v0.5 candidate selection: adversary and adopter advocate

**Date:** 2026-12-01. **State:** proposal; nothing selected. Labels: [OBS] fetched or measured this session or read in the repo, [INF] inferred, [UNK] unknown.
Holly/vblank sources and the SingleStepTests/FPU lane are assessed elsewhere; they are only ranked here.

## Verdict

[INF] Select **v0.5 "Third-party integer breadth"**: first an unmodified public-domain Dreamcast program, then integer SH-4 widening judged by third-party oracles, then a measured known-answer workload. Four changes to the rolling order: move FPU and the float guest out of v0.5; drop the trigger that lets Holly swap ahead of integer breadth; pull the first third-party Dreamcast program forward from v0.8 without its ELF loader; do dispatch rework now, with the already planned file split.

The rolling roadmap's gap: every candidate so far ends in another guest the project wrote itself. The universal blocker is integer instructions. [OBS] The Core decodes about 48 instruction forms (28 general, 20 system): no `rts`, `jsr`, `bsr`, `sub`, `or`, `cmp/eq` (`src/dreamblast.c` `db_run`, `execute_system`).

## What was measured

Method: compile or assemble only, with the pinned GCC 16.2.0 (`-m4-nofpu -ml -ffreestanding`); nothing built from downloads was executed. A "form" is a mnemonic plus operand shape, not one encoding.

### GCC execution torture tests (already inside the pinned tarball)

- [OBS] The sha512-pinned GCC archive already used by the bootstrap holds, in its local extracted tree, 1,692 top-level `gcc.c-torture/execute/*.c` programs written to check themselves through `abort`/`exit`. No new download (the tree is ignored scratch; the archive is pinned).
- [OBS] At `-Os`: 1,496 compile with default flags; **1,257 need only abort/exit/mem*/str* stubs and no libgcc**; 191 need libgcc (mostly soft float and division); 48 need more libc. 1,254 of the 1,257 have text under the 64 KiB image cap (object text, before stubs).
- [OBS] **0 of the 1,257** fit today's decode set. They need 69 more forms (71 at `-O2`). Greedy order: +10 forms covers 46%, +20 61%, +30 74%, +40 83%, +60 99%. `rts`, `jsr`, `sts.l pr`, `lds.l pr` gate nearly all; then compares, `bt.s`, displacement moves, `and`/`or`, shifts. Common libgcc calls: double compare/add/multiply, signed and unsigned divide, 64-bit shifts, block move.
- [OBS] Weakness: tests are small. Only 783 have more than 20 static instructions, 337 more than 50; median object text is 76 bytes. Compile-time folding removes work. A program count is not coverage; also run `-O1` or `-O0` and count executed encodings.
- [OBS] At `-Os`, 117 compiles failed and 79 lacked headers. The census also ignored the `dg-options`/`dg-require`/`dg-skip-if` lines in 197 files, which a real runner must honor.
- [INF] Rights: GCC tree, GPL (per-file terms not audited [UNK]); use from the pinned archive, never commit. A pass is integration evidence, not per-instruction proof.

### Other self-checking C

| Source | Terms [OBS] | Forced work | Judgment [INF] |
|---|---|---|---|
| [CoreMark](https://github.com/eembc/coremark) `1f483d5b` | Apache-2.0 plus an acceptable-use agreement for the mark; art. 1.2 bars the mark with modified copies | Five core files: ~6 KB text at `-Os`, 52 missing forms, one libgcc call `__udivsi3_i4i`; port layer is ours | Best single known answer: CRCs for 5 seed/size sets are in `core_main.c`. Publish no score |
| [Embench-IoT](https://github.com/embench/embench-iot) | Repo GPL-3.0; sampled sources mostly SPDX GPL-3.0-or-later even where first public domain; md5sum MIT | Not compiled [UNK] | Fetch-only; adds little over torture at first |
| [Csmith](https://github.com/csmith-project/csmith) | BSD 2-clause | Build and run a C++ generator; 64-bit ops need libgcc [INF] | Later random differential lane |
| [c-testsuite](https://github.com/c-testsuite/c-testsuite) | Harness MIT; each case has its own terms | Needs stdout/libc | Skip: per-case rights work |

- [OBS] No libgcc is built: the lock allows only `all-gcc`/`install-gcc` (`tools/compiled_guest.py` `validate_lock`) and STATE says no bootstrap rebuild. Start with the 1,257. For CoreMark either reopen that boundary or write one division routine to GCC's special SH register convention.
- Host comparison is the weaker oracle. [OBS] SH: `long`/pointer 4, macOS arm64 8; SH `long long` alignment 4 (`{char; long long}` is 12 bytes); both signed `char`; SH little-endian with `-ml`. [INF] Linux AArch64 needs `-fsigned-char`; shift counts, misalignment, float-to-int and evaluation order can differ legitimately. Prefer self-check or published answers; use a host build only to triage a failure.

### The nearest third-party Dreamcast software needs no ELF loader

- [OBS] Marcus Comstedt's [example software](https://mc.pp.se/dc/sw.html) is explicitly **public domain** ("The sofware in this section is in the Public Domain"): `video.s`, `serial.s`, Maple, CD, sound and tile-accelerator examples. The makefiles and file comments read link at `0x8c010000`, the existing scene entry, as SREC. The sampled sources carry no separate license notice, so the page statement is the permission record.
- [OBS] `serial.s` (sha256 `268dc470ce9b9c0d6eb87001c354159d84fb74d1af86def7afc0d2415ac872f6`) links to 448 bytes and prints `Hello, world!`. Missing: 17 forms (including `bsr`, `rts`, `div0u`/`div1`/`rotcl`); a jump into the P2 alias `0xac01....`; a CCR write at `0xff00001c`; SCIF registers at `0xffe800xx`; a defined PR, since `main` returns to its loader.
- [INF] So the slice is a new named boot-state profile (PR exit sentinel, P1/P2 RAM alias, declared CCR stub, always-ready SCIF transmit capture through a new host call, hence API revision 6); retained profiles keep their refusals. The existing `db_load` takes the flat bytes. Size S-M. Adopter gain: serial output, the usual homebrew debug channel. Oracle: the author's string, plus baud register value 26 worked by hand from the source's divide. SCIF/CCR citations from the SH7750 manual are expected but not re-read [UNK].
- [OBS] Ladder after it: `video.s` (592 bytes, 22 forms) calls the ROM font vector `0x8c0000b4`, so it needs an original replacement font behind HLE, never Sega's; Maple adds device-info and exit calls; `tatest` needs FPU and TA, and its sources poll `0xa05f6900` and `0xa05f810c`: a lead for the Holly assessment, not verified hardware meaning.
- [OBS] [KOS is BSD-licensed](https://github.com/KallistiOS/KallistiOS/blob/master/doc/LICENSE.md); rights are not its blocker, startup surface is (`NEXT4-ADOPTER-GRAPHICS.md`). [INF] A KOS ELF needs PT_LOAD loading plus boot SR/SP/PR/VBR/FPSCR, then FPU, timers, ASIC, Maple DMA, BIOS syscalls. A loader first adds an attack surface and runs nothing new.

### Performance and structure

- [OBS] Scratch probe, retained Release library, Apple M5 Pro, load about 7, best of 5: 213 (branch/nop), 246 (ALU/load/store), 266 (post-increment load) million retired instructions per second. Trivial predictable loops; not a game workload.
- [OBS] `docs/measurement.json` records API revision 3 (current 5) and only `BRA`/`NOP`. Decode is a linear if-chain that computes nine predicates on every instruction.
- [INF] Against a 200 MHz dual-issue SH-4, headroom is thin before any device cost. But a perf milestone has no representative guest yet. Move to table or top-nibble dispatch **before** adding 70 forms (guarded by the existing dormant-equivalence suite), then measure on CoreMark. No dynarec work.

### File split and v0.4 debt: no separate phase

- [OBS] 1,173 lines is still reviewable. A split touches: mutation lanes anchored on exact once-only source text (10 timer, 25 paced), three tests that `#include "../src/dreamblast.c"`, source lists in CMake and at least five tools, and "Core citation" strings.
- [INF] Dispatch rework breaks those anchors anyway: split and re-anchor once, first. Pin the control ledger digest then (small). The ledger covers 12 of 42 suites. Image sizes and digests (`172`, `216`, `484` in `qualify_compiled.py`, `check.py`, `check_host.py`) are real pins, not by themselves defects; retire them when their lane is next touched.
- [OBS] GCC 16.2 `-Wall -Wextra -Wpedantic -Werror -fsyntax-only` (front end only) with scratch libc stubs passes `src/dreamblast.c`; two tests show `uint32_t` format errors specific to ILP32. This is a proxy, not a Linux run [UNK]. Do one Linux portable run early (gcc never run here); a phase is not warranted.

## Delivery cost that buys little confidence

| Observed cost | Cheaper replacement that keeps verification [INF] |
|---|---|
| [OBS] v0.4: +323 Core lines; +19,797 test, +2,347 tool, +12,267 planning lines. Phase 14 (2 decodes, paced guest, closeout): +12 `src`, +3,484 tests, +2,347 tools, +6,208 planning. The two decodes alone have a 644-line state suite and 25 mutants. Repeating that for ~70 forms is not credible | One decode-table row and manual citation per encoding, one generic runner, third-party oracle instead of per-opcode literal files |
| [OBS] Handoffs 10-40 min each, and 1-2 plan-check rounds per phase at about 20-30 min each, against 25-36 s checks (RETROSPECTIVE) | One plan check, one review with findings; no report-only plan; record wait per phase |
| [OBS] `README.md` and `docs/verification.md` are in the source identity (`tools/verification.py`), so wording fixes stale frozen evidence; known wording debt was left for that reason | Remove prose from the identity set; regenerate `check.json` at the tag; stop copying digest ledgers while nothing is published |
| [OBS] 42 suites are listed in CMake, `required-suites.json` and hard-coded sets with counts (`test_scene_qualification.py`) | One list, compared with `ctest --show-only=json-v1` |
| [OBS] Source-text mutants break on refactor | Mutate decode rows; require the third-party corpus to catch each mutant |

Keep: literals-before-Core and negative controls for devices with no third-party oracle (TMU, SCIF), sanitizers, independent review (it found real gaps), installed consumers.

## Ranking

| # | Option | Adopter value | Oracle independence | Size | Risk |
|---|---|---|---|---|---|
| 1 | Self-checking third-party C (torture, CoreMark; task option 1) | High: ordinary C runs | High as integration; poor localization; compiler shared with build | M-L | Medium: triage, stubs, libgcc |
| 2 | Third-party Dreamcast flat program, named boot state, no ELF (option 2 reshaped) | High per line: first software we did not write; serial output for developers | Medium: narrow but external | S-M | Low-medium: stubs are claims |
| 3 | Differential SH-4 vectors, integer only (FPU subset: larger, defer) | Low alone | High per encoding; shares generator bugs | M (L-XL with FPU) | Medium; FPU tolerance and data rights |
| 4 | Holly interrupts + SPG vblank | High later (pacing) | Low without hardware observation [INF] | L | High: sources; no third-party guest can run yet |
| 5 | Split and debt phase alone (option 4) | None | n/a | S-M | Low, but spends a phase |
| 6 | Performance baseline/structure alone (option 3) | Low now | n/a | M | Premature workload |
| 7 | ELF32 loader plus KOS-class binary (option 2 as framed) | None until XL surface exists | Would be strong, unreachable | XL | High |

## Recommendation

Ranks 2 and 1 plus the integer part of rank 3, as one three-phase milestone (rank 2 goes first because it is the smallest complete journey):

1. **Tracer:** first plan, a behavior-preserving split and dispatch rework; then unmodified `serial.s` (fetched by SHA-256; not committed while the license is open) prints its string through an installed consumer, with wrong-output and wrong-boot-state controls.
2. **Breadth:** admit integer encodings table-wise; vectors judge each encoding where that lane's rights allow; torture runs as the integration oracle. Exit: a named, counted pass list over the 1,257, every skip with a reason, decode mutants caught, nothing skipped counted as pass. Set the numeric target after the first run [UNK].
3. **Workload:** CoreMark CRC self-check, throughput record, debt closure, one Linux run.

Stop rules: no FPU, Holly, ELF, libc beyond named stubs, or toolchain rebuild without a recorded decision. If vector rights or flat-profile work stalls, torture plus manual-cited edge literals still delivers; rare encodings the compiler never emits then stay unqualified.

Re-rank next: if the Holly assessment finds bit-level primary sources, take Holly in v0.6 with the Maple or `video.s` rung as its external gate; otherwise FPU in v0.6.

## Strongest argument against

This milestone shows no new Dreamcast behavior beyond a serial string. Torture tests and CoreMark are generic SuperH programs, mostly tiny, built by the same compiler as the project's guests; players gain nothing, and the Dreamcast-specific unknowns (interrupt controller, video timing, TA) age without progress. If bit-level Holly sources are in hand now, taking them while they are fresh is defensible. The answer [INF]: any guest that could exercise Holly beyond a project-written one needs these instructions first, so Holly now would again be self-authored guest against self-authored expectation. That answer fails if the owner values a visible Dreamcast journey over third-party evidence.

## Not established

[UNK] Whether any torture program or CoreMark passes (nothing ran); dynamic form coverage; runtime stub cost; SCIF/CCR manual text; per-file torture terms; vector admission; real-game speed need; Linux/gcc execution; legal sufficiency of the page statement (music data in the sound archive not examined).
