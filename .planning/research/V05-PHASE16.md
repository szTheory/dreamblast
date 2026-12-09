# v0.5 Phase 16 "First Outside Program": upstream game plan

**Date:** 2026-12-01. **State:** research input; no decision is locked. [OBS] seen in the repo or a public source this session, or from assembling only; [INF] inferred or recommended; [UNK] unknown. Nothing downloaded was executed. "HW" is the [SH7750 hardware manual](https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware) R01UH0456EJ0702 Rev. 7.02; "SW" is the [SH-4 software manual](https://www.renesas.com/en/document/mas/sh-4-software-manual) REJ09B0318-0600.

**Gate reading** [INF]: sections 1 and 2 supply the roadmap's pre-edit listing and citations. No excluded hardware, ROM call or toolchain rebuild appears. The exit sentinel, boot values and instant transmit are project declarations, not sourced hardware behavior; discuss must accept them as such.

## 1. What the unmodified program uses

[OBS] [serial.s](https://mc.pp.se/dc/files/serial.s): 3,365 bytes, SHA-256 matches `268dc470…72f6`. Pinned binutils 2.47 under `build-phase9/prefix`, using the source's `as -little` and `ld -EL -Ttext 0x8c010000`, then `objcopy -O binary -j .text`: 448 bytes, SHA-256 `1c91915db3fadcbe9030eaceb61e9d728c9ea22886b815af099b71c312a3c2d9`.

- [OBS] A probe of project-chosen encodings on the current Core stops `UNSUPPORTED_OPCODE` for all 17 missing forms below and decodes every reused form; [INF] reachability is from static reading. **15 new executed forms:** `OR Rm,Rn`; `STS PR,Rn`; `LDS Rm,PR`; `BSR`; `RTS`; `MOVA`; `MOV.B @Rm+,Rn`; `MOV.B R0,@(disp,Rn)`; `MOV.W R0,@(disp,Rn)`; `MOV.W @(disp,Rm),R0`; `SHLR`; `SHLL16`; `ROTCL`; `DIV0U`; `DIV1`.
- **2 more only in never-called functions** (`send`, `recv`, `recvw`): `CMP/PZ`, `MOV.B @(disp,Rm),R0`.
- **Reused:** `MOV` imm and register, `ADD` imm and register, `EXTU.B`, `TST` register and imm, `AND` imm, `BT`, `BF` (dead code only), `BRA`, `JMP`, `NOP`, `MOV.B/W/L Rm,@Rn`, `MOV.L Rm,@-Rn`, `MOV.L @Rm+,Rn`, `MOV.W/L @(disp,PC)`.
- **State:** R0, R1, R2, R4, R14, R15, PR, T, M, Q. No SR load, MAC, GBR, exception, timer or ROM call.
- **RAM:** fetch in P1, and in P2 only at `0xAC01000A`–`0xAC010022`. 24 data reads; the 3 through P2 are PC-relative (image offsets long `+0x3C`, word `+0x40`, long `+0x38`). One write (R14 push, `0x8CFFFFF8` with the stack below).
- **Delay slots:** three SCIF stores sit in slots; `send_str`'s `RTS` takes the next function's first instruction (`MOV #imm`) as its slot.
- **Devices, 61 accesses** (hex; low digits of `0xFFE800xx`): CCR long write `090D`. Setup: 08=`0000`, 00=`0000`, 04=`1A`(byte), 18=`000C`, 18=`0008`, 20=`0000`, read 10, 10=`0060`, read 24, 24=`0000`, 08=`0030`. Per byte (15): read 10, byte to 0C, 10=`0000`. Flush: read 10, 10=`0020`, read 10, 10=`0020`.
- **Recommend:** add the 15; leave the 2 dead forms to Phase 17. Alternative: add all 17 so the whole image decodes. Footgun: it widens the phase for code no run reaches. Early check: before any Core edit, look up all 15 in Phase 15's pinned vector list with admitted and excluded counts [UNK until Phase 15 ends].

## 2. Registers and the P2 alias

| Item (width) | Manual | Recommended admission; everything else stops `LOAD/STORE_FAULT`, nothing changed |
|---|---|---|
| P2 `0xA0000000`–`0xBFFFFFFF` | HW 3.3.1, Fig. 3.3, pp.79–80; areas Fig. 3.5 p.82 | Uncached; upper 3 bits dropped. Admit only `0xAC000000`–`0xACFFFFFF` as a RAM view, for fetch and PC-relative reads. Register loads and all stores refuse |
| CCR `0xFF00001C` (32) | HW 4.2(1), Fig. 4.1, Table 4.4, pp.113–116 | Write `0x090D` only (ICI 11, ICE 8, OCI 3, CB 2, OCE 0), only while PC is in P2 (a manual "must"). No cache, no effect, no read, 8-instruction rule unenforced |
| SCSMR2 `00` (16) | HW 16.2.5, pp.731–733; all addresses Table 16.2 p.729 | Write `0000` (8N1, Pck) |
| SCBRR2 `04` (8) | HW 16.2.8, pp.744–745 | Any write; stored and reported, never timed |
| SCSCR2 `08` (16) | HW 16.2.6, pp.734–736 (TE 5, RE 4) | Write `0000` or `0030`. No interrupts or external clock; RE receives nothing |
| SCFTDR2 `0C` (8, write-only) | HW 16.2.4, p.731 | Capture only if TE=1 and TFRST=0, else refuse (a project rule; [INF] hardware would hold the byte) |
| SCFSR2 `10` (16) | HW 16.2.7, pp.737–743 (TEND 6, TDFE 5; reset `0060`) | Reads `0060` always (instant drain). Writes `0000`–`00FF` change nothing |
| SCFCR2 `18` (16) | HW 16.2.9, pp.745–748 (MCE 3, TFRST 2) | Write `000C` or `0008`. No FIFO; CTS assumed ready |
| SCSPTR2 `20` (16) | HW 16.2.11, pp.750–752 | Write `0000` |
| SCLSR2 `24` (16) | HW 16.2.12, p.756 | Read `0000`; write `0000` |
| SCFRDR2 `14`, SCFDR2 `1C` | HW 16.2.2, 16.2.10 | Refused (only dead code touches them) |

[INF] Recommend exact values, as Maple and AICA do today; alternative "any defined harmless bit" claims more than is tested. Area-7 aliases, other widths, reads not listed and `db_read_memory` on these addresses or P2 refuse. Footguns: fetch, PC-literal loads and `resolve_memory` check addresses separately, so one missed path breaks the alias; `MOVA` run in P2 would return a P2 pointer that register loads refuse; the CCR rule needs PC inside the store path. Early check: a second reader confirms bit values from the cited pages.

## 3. Boot-state profile and exit

- **Recommend** `dreamcast-direct-load-program`: scene-sized RAM and 64 KiB image cap, no VRAM, sound or devices from other profiles; R0–R14=0, R15=`0x8CFFFFFC`, PR=`DB_PROGRAM_EXIT`=`0xFFFFFFF0` (P4, never a code address), SR `0x400000F0`, T=M=Q=0; later GBR/MACH/MACL declared 0; RAM zero outside the image.
- **Exit:** at the run-loop top, before fetch validation, with no pending branch and PC equal to the sentinel: new `DB_STOP_PROGRAM_RETURN`, retires nothing, repeats. A budget ending exactly there reports `BUDGET`; the next nonzero call reports the return, so split runs agree.
- Alternatives: reuse `FETCH_FAULT` (no enum, but reads as a crash); sentinel in low RAM (resembles a loader, but a lost check executes memory); PR=0 (a null call looks like success).
- Proposed `unsupported` tokens: BIOS, loader-state, syscalls, system-instructions, interrupts, timers, caches, P2-stores, P2-register-loads, serial-receive, serial-timing, serial-FIFO, flow-control, FPU, MMU, video, audio, input, media, cycles.
- Footguns: [OBS] `scene != 0` selects both large RAM and devices, so split it into explicit capabilities (input, audio and framebuffer calls must stay `DB_UNSUPPORTED` here); zeroed RAM and registers hide guest initialization bugs; the low 64 KiB reads as zeros, not loader or BIOS state. Early check: a three-instruction original guest returns and stops identically for every split.

## 4. Host serial path and API revision

- **Recommend** a Core-owned fixed 4,096-byte buffer and `db_drain_serial(machine, destination, capacity, &out)`: copies and removes the oldest `min(capacity, pending)` bytes; capacity 0 queries. `out`: copied, pending, start and end byte offsets, `bit_rate_register`. Other profiles `DB_UNSUPPORTED`; unloaded or NULL with capacity is invalid; refusal preserves everything. Reset and successful load clear it; a refused load does not.
- **Overflow:** the store that needs a full buffer stops with new `DB_STOP_SERIAL_FULL` and does not retire; drain and resume. Lossless; drain timing changes call results only, never bytes or guest state. This is a host contract, not hardware behavior.
- Alternatives: drop with a sticky flag (output depends on drain timing); append-only transcript (dead end when full); callback (reentrancy); read through `db_read_memory` (opens a P4 observer); stay at revision 5 (hides new public behavior).
- Footguns: a host that ignores `SERIAL_FULL` loops with zero progress; reset discards undrained bytes; settle this shape once so Phases 17 and 18 need no revision 7. [OBS] No `switch` over `db_stop` was found in `src`, `tools` or `tests`; the diagnostic runner's stop cap of 5 (`tools/verification.py`) is unaffected.
- **Revision 6** (new function, profile id, constants, two stops; earlier API additions bumped). [OBS] Edit list: `include/dreamblast/dreamblast.h`; `tools/verification.py`, `check_host.py` (659 label, 876, 1098, 1421, 1464, 1501, 1706), `check_interactive_host.py` (175, 668), `check_paced_host.py` (249), `qualify_compiled.py` (214), `macos/SceneHost.m` (27, 29); `tests/consumer/main.c`, `host-consumer/CMakeLists.txt`, `host-consumer/scene_contract.c` (12, 116, 231); `tests/test_harness.py`, `test_measure.py` (in both, 5 also joins the foreign-revision list), `test_host_check.py`, `test_interactive_host.py`, `test_paced_host.py`, `test_scene_qualification.py`, `test_compiled_qualification.py`; prose `README.md` (204, 342), `docs/verification.md` (63, 142, 227). Leave history at 454 and 545 and `docs/measurement.json` (revision 3). CMake and the package config read the header.
- Early check: re-grep after Phase 15; after the bump run `clang -fsyntax-only` on `SceneHost.m`, whose lane otherwise runs only at closeout.

## 5. Which profile admits the new forms

- **Recommend** only the new program profile, for these forms, Phase 17's and Phase 18's C programs. It also admits every scene integer form; it refuses LDC/STC system forms, RTE, TRAPA, TMU, P4 exception registers and scene devices. Phase 18 returns its result in R0 through the exit stop, with project-written `exit`/`abort` stubs.
- [OBS] `MOV.L @Rm+,Rn` sits inside `execute_system` beside the system forms, so gating that function whole is wrong. Existing rows pin `RTS`, `MOVA`, `STS PR`, `LDS PR` refused in diagnostic and scene (`tests/test_system_state.c`), and `MOVA`, `SHLR`, `ROTCL`, `SHLL16` in scene (`tests/test_paced_state.c`). Keep them unchanged.
- Alternatives: separate serial and C profiles (double refusal matrix, no need shown); widen scene (breaks pins; excluded).
- Footguns: a return alone is not a C-test pass (check R0 and output); slot rules must be per profile. In the program profile `BSR`, `RTS`, `MOVA` in a slot stop `ILLEGAL_SLOT` (HW 5.6.3(10), p.173); elsewhere they stay `UNSUPPORTED_OPCODE`. `BSR` sets PR before its slot (SW 9.9); `RTS` captures PR before its slot (SW 9.80). The private judge seam must test the same decode rows this profile admits. Early check: one table row with a profile mask, run in all three profiles.

## 6. Independent expected values and negative controls

- **Recommend** committing literals before Core code, in two labeled classes. The alternative, recording the Core's first output, is not an oracle; never regenerate S values from it.
- **M** (source or manual): bytes `48 65 6c 6c 6f 2c 20 77 6f 72 6c 64 21 0d 0a`; SCBRR2=26 from N = Pck/(32·B) − 1 (HW p.745; source constants 50 MHz, 57,600, rounded). It catches a broken divide that the greeting alone would not.
- **S** (hand count under the instant-drain model; confirm by a second reader): exit after 326 retired; bytes visible after r retired = floor((r−131)/12)+1 for 131≤r≤299; final R0=`0x20`, R1=0, R2=`0xFFE8000C`, R4=`0x8C010074`, R14=0, R15=initial, T=0.
- Determinism: every split 0..326 with and without drains, drain sizes 0/1/15, reset mid-output, two interleaved instances. Overflow: an original guest writes 4,097 bytes.
- Wrong output: altered expected byte, missing output, extra byte, each with its own reason.
- Wrong boot state [INF, static]: scene profile stops at `0x8C010004` after 2 retired with no serial path; load at `0x8C020000` stops `UNSUPPORTED_OPCODE` at `0xAC01000A` after 5. Mutants: wrong PR, wrong sentinel check, dropped CCR P2 rule, dropped TE gate.
- Refusals: every row of section 2, neighbors (`FF000018`, `FF000020`, `FFE80028`), `1F00001C`, `1FE8000C`, `0xAD000000`, PVR and VRAM addresses; CCR write from P1; new forms, SCIF and P2 fetch in old profiles; RAM, state and serial buffer unchanged.
- Footgun: S values share one reader. Early check: record the red result from the post-Phase-15 Core before editing it.

## 7. Admission, rights and tiers

- [OBS] The [page](https://mc.pp.se/dc/sw.html) says of its example section: it "is in the Public Domain", with "no copyright claim" and "no license that restricts its usage". The file carries no separate notice. [UNK] Legal effect in every jurisdiction.
- **Recommend** an explicit `fetch` command into an ignored `build*` directory, then offline `build` and `admit`. Commit only URL, size, hashes, rights quote and date, tool versions, recipe and expected values. Missing, truncated or altered source refuses before assembly. Tests never fetch. Reuse Phase 15's fetch-by-hash helper if it fits [UNK].
- Local-toolchain tier (fails, never skips): admission, the real program, installed and relocated consumers (image path passed at run time). Portable tier: original guests for forms, devices, exit, API and refusals, plus the verifier's altered-input logic on synthetic files; its output must not say the outside program passed. Alternative: portable run from committed words, which is committing the binary.
- Footguns: [OBS] the default link adds a `.stack` section at `0x3FFFFF00` (also an SREC record), so objcopy without `-j .text` writes about 1.2 GB; a comment byte is not UTF-8, so read bytes; do not paste listings into evidence; write synthetic guests independently. The retained copy is the only one the project may keep, and the author's server may vanish. [OBS] The suite inventory is 42 (32 portable, 10 local), repeated in `tests/test_scene_qualification.py` and docs; new suites and controls need those updates and an explicit ledger update. Early check: altered-byte refusal.

## 8. Order, size and growth

0. Gate: Phase 15 green; line count; vector counts; literals; second-reader 26 and 326; red result.
1. **16-01 tracer:** admission tool, revision 6 (first commit), profile, 15 forms each judged as added, P2, CCR, SCIF, drain, exit; greeting in-tree. If one executor cannot hold it, split forms from devices and tool.
2. **16-02:** refusals, slots, split/reset/isolation/overflow, portable guests.
3. **16-03:** installed and relocated consumers, controls, tiers, ledger, docs, line record.

- [INF] **Recommend 3 plans.** Alternatives: 2 if Phase 15 leaves each form a one-row addition; forms first and devices second (later end-to-end signal). Footgun: estimates rest on a seam that does not exist yet; the step-0 line count and vector lookup are the cheap check.
- [INF] Core growth about +330 (280–450): forms and PR 100–150, SCIF/CCR 70–100, profile 40–60, drain 40, alias, header and slots 60–90. From 1,317 plus an unknown Phase 15 delta (assume +100–250), the exit is about 1,700–2,000, leaving 500–800 for Phase 17, which still has about 100 integer files (119 new at v0.5 start, minus 15). Propose a soft cap of +400 here. Stop for excluded hardware, a toolchain rebuild, unsupported behavior or the 2,517 limit.

## Adversarial pass

- **False serial claim:** instant drain passes guests that overrun the 16-byte FIFO, skip status polling or depend on timing or CTS. Call it "transmit capture", never SCIF emulation, and list the gaps in `unsupported`. A cleared TDFE reading back set is part of that stub.
- **False cache/boot claim:** accepted CCR looks like cache support, though P1 and P2 never diverge; the sentinel is not a loader, BIOS or syscalls. A greeting is not KOS, SDK or game support.
- **Overfit:** accept sets come from one program; legal values will stop. That is an honest refusal; widen only with a source and a test.
- **False success:** any jump to the sentinel reports a return; wrong-output controls and exact retired count matter, the stop alone proves little.
- **Weak oracle:** 326, final registers and device order come from one reader of one listing. Vectors judge forms, not this device model.
- **Scope:** `bit_rate_register` adds API for one assertion. Dropping it leaves the divide checked only by vectors and project guests. Two new stops could shrink to one if overflow reused `STORE_FAULT`, at the cost of ambiguity.
- **Dependency:** if Phase 15's seam cannot express profile masks or access kinds, line and plan estimates are wrong.

## Discuss-phase must confirm

1. 15 forms now, or 17. 2. P2: fetch plus PC-relative reads, or all RAM reads. 3. Exact accept sets, CCR P2 enforcement, TE gate, and generic fault stops for refusals.
4. Profile name, sentinel, stack, zero state, 64 KiB cap, no system forms. 5. Drain shape, 4,096 capacity, back-pressure, baud field; `db_snapshot` gains no PR.
6. Revision 6 once for the milestone. 7. Fetch workflow, tier membership, what the rights quote permits. 8. Plan count and the +400 soft cap.

## Sources

- [serial.s](https://mc.pp.se/dc/files/serial.s) and [example page](https://mc.pp.se/dc/sw.html), fetched 2026-12-01; page SHA-256 `b0a7058c254311f7c709e7e6b09390c16a3d6eccefa3dd1a534971427fcfedf0`.
- HW and SW manuals (links above), official Renesas copies fetched 2026-12-01; SHA-256 `eaca2e6b83cad904c2518a693e11633664841520d03b6f3ddc6de778368e95bc` and `577a998dd0f926a5dd9de756bd97c3c886b595a7892a960009b3bdbee895b1e7`. Errata notices after these editions were not reviewed [UNK].
- Repo: `.planning/ROADMAP.md`, `.planning/REQUIREMENTS.md`, `.planning/research/NEXT5-ADVERSARIAL.md`, `NEXT5-DIFFERENTIAL-CPU.md`, `V04-GAME-PLAN.md`, `src/`, `tools/`, `tests/`.
