# V07 specialist: outside program and positive guest for "Holly interrupts and progressive vblank"

**Date:** 2026-12-05. **Lens:** adopter and homebrew toolchain. **State:** research input; nothing is decided. Labels: [OBS] seen this session in a file, a fetched page or a local probe; [INF] inference or recommendation; [UNK] unknown. Nothing downloaded was executed on the Core except one scratch probe described in section 1. All fetches went to the session scratchpad, none into the repo. Repo evidence: `AGENTS.md`, `V05-PHASE16.md`, `NEXT5-HOLLY-SOURCES.md` (H), `V06-GUEST-API-DELIVERY.md`, `docs/compiled-guest.md`, `tools/outside_program.py`, `tools/sh4-toolchain.json`, `include/dreamblast/dreamblast.h`, `src/`.

## 0. Verdict in six lines

1. [OBS] The roadmap's named outside program, Comstedt's `video.s`, **never touches the vblank interrupt, the Holly interrupt block or SPG_LOAD / SPG_VBLANK_INT**. It programs the display-scan-out registers, draws text into VRAM and returns. It cannot be the pass/fail test of "Holly interrupts and progressive vblank".
2. [INF] Split the journey: an **original compiled C guest** proves interrupts and vblank (primary acceptance); `video.s` becomes the **outside-software visibility gate** (scan-out of a program the project did not write), sequenced last and droppable.
3. [OBS] `video.s` needs one BIOS ROM call (the narrow ROM font through the vector at `0x8C0000B4`) and the cable-detect port. Both can be met by a declared boot-state shim with an original font; no KOS, no TA, no libc.
4. [INF] Scan-out from VRAM through the existing `FB_R_*` registers is **in scope but narrow**: a table of named accepted tuples (the existing 320x240 RGB565 and VGA 640x480 RGB555), not a PVR claim.
5. [INF] One new superset profile, API revision 7, no new function. Frame time declared coherent with the TMU relation (about 3.34 M retired instructions per VGA frame).
6. [OBS] Capacity: `src/` + `include/` total 2,767 lines against the 3,150 stop (383 lines of headroom). [INF] Both journeys need roughly +500 to +650. The bound must be re-decided in discuss, or the outside gate must wait.

## 1. Source hunt (a)

Time box: one session. Fetched 2026-12-05 from `mc.pp.se`; page hash equals the v0.5 pin.

| Candidate | Rights text and identity | Needs BIOS / KOS / TA / vblank |
|---|---|---|
| **`video.s`** `https://mc.pp.se/dc/files/video.s` | [OBS] 6,466 bytes, `Last-Modified: Thu, 28 Sep 2000 17:47:57 GMT`, SHA-256 `285ac80abe97390f05ad8cc79a5cb732e162d48c4eb02fc1051cfbbb496f2de1`. Rights: the [software page](https://mc.pp.se/dc/sw.html) (SHA-256 `b0a7058c…cfedf0`, same as v0.5) says of the example section: "The sofware in this section is in the Public Domain." and "This means that I make no copyright claim for it, and that there is no license that restricts its usage." The file carries no notice of its own; a Latin-1 byte sits in one comment (read as bytes). [UNK] legal effect in every jurisdiction | [OBS] **One ROM call**: `mov.l 0x8c0000b4,r0; mov.l @r0,r0; jsr @r0` with R1=0 returns the ROM font address. Also the cable port (`0xFF80002C` long read-modify-write, `0xFF800030` word read) and the output select (`0xA0702C00`). PVR/SPG stores: `A05F8008`, `40`, `44`, `50`, `54`, `5C`, `D0`, `DC`, `EC`, `F0`. **No** `A05F69xx`, no `CC`/`D8`, no VBR, no SR load, no interrupt, no polling |
| `serial.s` | already admitted (v0.5) | serial only |
| `tatest.tar.gz` (same page, same statement) | [OBS] 8 files, SHA-256 `0abbc1351e2ec359ecd36c0f1258b4f8283717991b9efdda21faf2884b02d6fc`, member dates 26 Oct 2000 | Out: TA lists, matrices, `-m4-single-only` plus `-lgcc -lc`. [OBS] Useful as **evidence only**: `wait_bovp` writes `0x08` to `A05F6900`, polls bit 3 and writes `0x08` again (polled vblank-in, write-1-clear); `init_pvr` polls `A05F810C & 0x1FF` for non-zero, then for zero. Same author lineage as sources C and N in H, so corroboration, not independence |
| `maple`, `cdfs`, `sound`, `tetris.s` (same page) | same statement | other devices, ARM compiler, a different CPU (VMS); not video |
| libronin (Comstedt, Bortas, Hedbor) | [OBS] copyright notices only on [dreamcast.wiki](https://dreamcast.wiki/Libronin); the Bitbucket URL returned 404. Licence **[UNK]** | library, BIOS syscalls, would pull a toolchain variant; do not adopt without a grant sentence |
| KallistiOS `examples` | BSD-style (H, row K) | need KOS runtime, libc, float; many KOS pieces are the milestone after this one |
| Other bare-metal DC examples | [OBS] three searches found none with a stated licence that does video without KOS or libronin. Forum fragments exist (DCEmulation) with no grant | no candidate |

**Probe** [OBS] (scratch, not repo): assembled `video.s` with the pinned binutils exactly as the file's header and `outside_program.py` do (`as -little`, `ld -EL -Ttext 0x8c010000`, `objcopy -O binary -j .text`): 592 bytes, SHA-256 `2d256cda9325921a22a6f5ce2c8a4598b855fb74c43ccf329ce2985f29410732`. Loaded in the current program profile it retires 24 instructions (the whole P2 hop and CCR stub, `bsr check_cable`) and stops `LOAD_FAULT` at `0xFF80002C`. The scene profile stops `UNSUPPORTED_OPCODE` at 2 retired on `0x201B` (`OR R1,R0`, a form scene does not admit). [INF] So the integer breadth from v0.5 carries `video.s` up to the first device. The Core explicitly stops `PREF` (`src/db_cpu.c` line 1049: store-queue transfer not modeled); `video.s` has two. Forms I could not judge without running past the fault: [UNK] everything after the cable port.

**Static facts that shape the work** [OBS from the listing; hand-simulated, so verify by running]:
- 640x480, 16 bit, `r5=0` means pixel mode 0 (0555 RGB). Text is `0xFFFF`, background `0x0000`, so a 565 versus 555 decode error is invisible to this program. See anti-patterns.
- `clrscr` writes 307,200 halfwords at about four retired instructions each: about 1.23 M retired, above `DB_MAX_BUDGET` (1,000,000), so the host loops over at least two `db_run` calls. [UNK] total once the text is drawn (about 20 k more by count).
- A blank or a space maps to glyph index 288 (`72 << 2`): `Hello, world!` contains a space, so the font table must be readable at offset 288*36 = 10,368 (+36). The 36-byte glyph layout is fully determined by the program's own reader: 12 bits per line, two lines in three bytes, MSB first, set bit draws. The Comstedt [system-calls page](https://mc.pp.se/dc/syscalls.html) documents the call and the 12x24 format and **states nothing about font copyright**; the real ROM font is Sega's and must never be copied, traced or reconstructed. [OBS]
- My hand arithmetic of the `FB_R_SIZE` value (`0x5DF`-shaped y field, x field from `1280-1`) looks inconsistent with a 32-bit-word x field [UNK, possible 2000-era example bug or my error]. Run the real binary and log the register writes before choosing the scan-out decode (section 4, early check 1).

## 2. Journey shape (decision D1)

| Option | Pros | Cons |
|---|---|---|
| **A (recommend): original C vblank guest is primary; `video.s` is the last, droppable outside gate** | Tests what the milestone is named for; clones the proven paced-guest recipe (compiled C, installed and relocated consumers, framebuffer tiles, controls); `video.s` gate adds visible third-party output without carrying the interrupt claim | Two journeys; the outside gate costs shim, font, PREF, 640x480 scan-out |
| B: `video.s` only (the roadmap sentence) | One outside program | Passes with zero interrupt or SPG_LOAD code ever exercised: the milestone name would be unproven. Reject |
| C: original guest only; outside gate deferred to v0.8 | Fits the line bound; no BIOS-surface claim | No program the project did not write; repeats v0.4's "all guests ours" limit |

[INF] Order: tracer (polled vblank, original guest), interrupt delivery plus compiled guest, outside gate and closeout, as three phases (22 to 24). **Stop rule:** if the outside gate exceeds its slot or the line bound, ship A and move the gate; do not stretch.

## 3. Original compiled guest (decision D2, part b)

[INF] Design, following `compiled_paced.c`: freestanding C17 through the installed SDK recipe (`tools/sh4-toolchain.json` guest block, `-m4-nofpu`, no libgcc):
1. Program `SPG_LOAD` (`A05F80D8`) = 524<<16 | 857, `SPG_VBLANK_INT` (`CC`) = 21<<16 | 520, `SPG_CONTROL` (`D0`) = `0x100` (the VGA progressive values from H section 4; no reliance on reset values, which H shows conflict).
2. Clear `ISTNRM` bit 3 (write 1), unmask it in `IML6NRM` (`A05F6930`), set VBR and a trampoline at VBR+`0x600` (existing pattern), lower SR IMASK. Level 6 gives INTEVT `0x320` (H section 2).
3. Handler: read `ISTNRM`, write-1-clear bit 3, increment a frame counter, redraw one tile per counter bit (binary bar, as in the paced guest), clear busy last. A second phase unmasks bit 4 (vblank-out) and records the in/out order in a mailbox word.
4. Cross-check the master clock: read TMU0 `TCNT0` in each handler and store the delta between consecutive vblank-in events. [INF] This turns the declared time ratio into a guest-visible number, so a scaling that contradicts the TMU relation fails a test.
5. Deterministic output: framebuffer tiles, a RAM mailbox read by `db_read_memory`, and optionally the counts on serial (bit-exact, existing drain API).

**Time declaration (needs owner-visible discuss, [INF])**: the TMU relation today is 16 retired instructions per TMU0 count at divisor 4, i.e. one retired instruction is one 200 MHz Iclk (4 Pck x 4). A VGA line is 858 pixel clocks at 27 MHz (H: count+1, F/W/X), 6,355.6 Iclk. Declare **6,356 retired per line, 525 lines, 3,336,900 per frame** (about 0.007 percent fast), counted from load, first event vblank-out at line 21. Alternative: a scaled "fast" frame (for example 64 per line): cheaper tests, but a guest comparing TMU against vblank then sees a ratio that hardware never shows. The cost of the coherent choice is about 3.3 frames per 1 M-instruction call; [OBS] the Core runs 220 to 430 M retired per second (`docs/measurement.json`), so ten frames cost about 0.1 s. Wrap length (count+1) and the 520 to 21 distance are declared choices, not sourced facts (H).

**Expectations** [INF]: tile state after N frames, event order, `TCNT0` delta, from a model written before Core code, in Python from H sources C/N/L/K first, emulators as corroboration. The oracle is community-grade; say so in the claim ("agreement with the declared model", never "Holly accuracy").

## 4. What "visible" means and scan-out scope (decision D3, part c)

[OBS] Today `db_copy_framebuffer` is a scene-only observation of one exact register tuple (`FB_R_CTRL`=5, `FB_W_CTRL`=9, `FB_R_SIZE`=`0x0013BC9F`), address `FB_R_SOF1` (`dreamblast.c` 403-418); anything else is `DB_UNSUPPORTED`, absent enable is `DB_NO_OUTPUT`. It copies VRAM; no PVR render exists. The header already says "not a timed frame, VBlank, or display clock". [OBS] Those four registers are real display-window registers, not invented ones.

| Option | Pros | Cons |
|---|---|---|
| **In, narrow (recommend)**: replace the single tuple with a **table of named accepted tuples**: the existing 320x240 RGB565 and VGA 640x480 0555; pixel format from `FB_R_CTRL[3:2]`; address `SOF1`; other tuples stay `UNSUPPORTED`, atomically | `video.s` becomes visibly checkable; the original guest's tiles use the same path; honest "register-decoded VRAM readout" wording | Grows the API contract; a 0555 format is new (host converters); the `FB_R_SIZE` meaning must be sourced |
| Out: keep 320x240 only, make `video.s` check VRAM by `db_read_memory` | No API change | The "first visible journey" becomes a hex dump; no host can show it; contradicts the roadmap sentence |
| Full scan-out (SOF2, interlace, borders, VO_STARTX/Y, pixel double, 888) | Closer to hardware | Needs interlace and blanking semantics that H marks unresolved; scope trap. Reject |

Explicitly **out**: interlace, `SOF2` and field offsets, border colour, `VO_START*`, pixel doubling, 24/32-bit formats, TA/ISP, 32-bit VRAM area `0xA4...` (only the `0xA5` linear 64-bit window the scene already maps), blanking shaped by SPG. Footgun: the unknown `FB_R_CTRL` bits that `video.s` leaves zero must be accepted explicitly, not by ignoring "don't care" masks. [INF]

**API** (revision 7, single bump for the milestone): new `DB_PIXEL_FORMAT_ARGB1555_LE` (value 2; K bit not interpreted), a documented maximum frame size constant (`DB_FRAME_MAX_BYTES` 614,400) beside the unchanged 153,600, new profile id. `db_framebuffer_snapshot` already carries width, height, stride and format, so no struct change. Hosts that allocate 153,600 bytes receive `DB_RESOURCE_EXHAUSTED` for the 640x480 mode, which fails safe. Alternative: convert to 565 inside the Core (hosts unchanged) hides the program's real format and can mask a 555 bug; reject.

## 5. Outside gate: boot state, shim and font (decision D4, part d)

[INF] **One new superset profile**, working name `dreamcast-direct-load-video`: program boot values and serial and exit sentinel, scene VRAM/Maple/AICA/TMU as today, Holly INTC and SPG (guest-programmed, no reliance on reset values), the register tuples above, and a declared BIOS-surface shim. Scene, program and diagnostic profiles stay **frozen**: existing pins say Holly, VBlank and P2 stores refuse there (`profile.unsupported` text lists "Holly-INTC,VBlank").

| Option | Pros | Cons |
|---|---|---|
| **Superset profile (recommend)** | No churn in the 5 native and installed lanes; one refusal row set (Holly regs refuse in the three old profiles) | Largest capability set; `unsupported` text needs honest edits; the shim is present for the original guest too (add a control that the original guest never reads `0x8C0000B4`) |
| Extend scene | Hosts and `SceneHost.m` work unchanged | Breaks v0.4 refusal pins; the scene already has no P2 fetch, so `video.s` would still need the program rules |
| Two profiles (holly-scene and video-program) | Smaller claims each | Doubled matrix, no need shown (V05-PHASE16 section 5 made the same call) |

**ROM font shim** (the roadmap's "original replacement font"): the profile, not the guest, installs at load: a long at `0x8C0000B4` pointing to a three-instruction stub (`MOV.L @(disp,PC),R0; RTS; NOP`) that returns the address of an **original** font table. The table (about 10.4 KB, sparse: nine glyphs for `H e l o , w r d !`, all else zero) lives in low RAM below `0x8C010000`, so `video.s` runs byte-unmodified. Alternatives: HLE trap in the Core (a hidden syscall surface and a new stop category, rejected); patch the program (defeats "unmodified"); ship the real ROM font (rights, never).
- Provenance: glyph bitmaps hand-drawn and committed as source with a one-line rights note; list "BIOS: romfont stub only, other syscalls absent, wide and Latin-1 glyphs blank" in `unsupported`. The vector table is a **declared** state, not BIOS fidelity (V05-PHASE16 section 3 wording).
- Cable: `0xFF80002C` long read-modify-write and `0xFF800030` word read return 0 in bits 9:8 = VGA, a declaration that selects the progressive path. The write to `0xA0702C00` is accepted and recorded. Composite and RGB cables refuse.
- Exit: `rts` to the program sentinel (`DB_PROGRAM_EXIT`), no new stop.
- `PREF @Rn`: admit as a no-op for addresses outside `0xE0000000-0xE3FFFFFF`; the store-queue range keeps stopping. [INF] Caches are unmodeled, so no architectural effect; the vendor wording must be cited in the table row.

**Delivery** [INF]: `video.s` follows the `serial.s` pattern exactly (`tools/outside_program.py`: fetch by hash into an ignored `build*` directory, offline assemble, admit, commit only URL, size, hashes, quote, recipe, expectations); the installed and relocated consumers receive the image path at run time; the new profile and shim ship inside the library, so installed and relocated SDKs need no extra files. Pin the assembled hash above plus the local-tier rule (fails, never skips). The tool needs a second record and a second rights quote check (same page statement; the pinned phrases already exist). Also assert the `video.s` bytes, not only the page, so an edited mirror refuses.

## 6. Measurement and size

- [OBS] Core total is 2,767 lines; stop is 3,150 (`tests/test_core_bound.py`); warn 2,835. [INF] Estimate: Holly INTC, SPG counter and scheduling and INTEVT 0x320/360/3A0 delivery +250 to 350; scan-out table +60; PREF +10; shim and font +90; cable port +30; profile and header +60. Total **+500 to +650**: it does not fit the headroom of 383. Options: raise the bound with an explicit total-versus-inserted rule (v0.4 and v0.6 both needed one), generate the font table from a committed original source at build time (keeps C lines low, not total bytes), or defer the outside gate (option C). Recommend raising to about 3,800 with a stop at 90 percent, and shipping A first.
- Throughput: the per-instruction cost of the frame scheduler is new on the hot path. Run the existing paired harness (before and after, same loads) and report; [OBS] changes under 5 percent are inside the measurement band, so state "not measurable" rather than "no regression".
- Wall: one `video.s` run is about 1.25 M retired, a few ms. Six to ten frames of the original guest are about 33 M, about 0.1 s.

## 7. Anti-patterns, footguns, lessons

From the repo [OBS]: the exit stop alone is not a pass (V05-PHASE16 adversarial); instant-drain serial was labelled "capture", never emulation; expectations must not be recorded from the Core's first output. From general emulator bring-up [INF, not checked against primary sources this session]:
- A **constant SPG_STATUS line** hangs polling programs: `tatest` spins until the line is non-zero then until it is zero, so a counter that never wraps passes by hitting the budget while proving nothing. The status line must advance with retired time and wrap.
- **Latching and clearing**: vblank-in must latch while masked and clear only by write-1; a handler that does not clear re-enters forever (H). Do not clear on delivery.
- **Handler return**: RTE restores SR from SSR; a test that never sets IMASK below 6 never sees an interrupt; an IMASK that stays 0 hides the BL and priority rules. Pin the level-6 versus level-4 and level-2 rows.
- **VRAM aliasing**: writing through `0xA4...` (32-bit interleaved) versus `0xA5...` (64-bit linear) is a classic early scan-out bug; refuse `0xA4` explicitly.
- **Pixel format puns**: white and black pass as any format. The tests need a coloured control (a project guest writing pure red and a mid-green) for the 0555 versus 565 decision; `video.s` alone cannot catch it.
- **BIOS shim creep**: each declared vector is a compatibility claim; the unsupported list must name what is absent so a later program that calls another syscall stops cleanly.
- **Hand-simulated register values** (my `FB_R_SIZE` result) are not evidence; only the run log is.

## 8. Adversarial pass: how this journey passes while proving nothing

1. `video.s` runs to its `rts` and the frame matches, yet no interrupt code ran. Fix: D1; `video.s` never counts toward the interrupt requirement, and a mutant removing Holly delivery must still fail the original guest.
2. The expected text raster is derived from the same glyph table the shim installs, so a wrong glyph index passes. Fix: a Python model of the 12x24 reader written from the program's own listing, with mutants: reversed bit order, off-by-one char, blank at 287, `ASCII - 31`.
3. The decode table accepts exactly the one tuple `video.s` writes, so anything else "passes" by refusal. Honest, but the claim is "this program's mode", not VGA support. Name it so.
4. Frame counts pass because the declared wrap and line time were chosen to match the guest. The tracer must run before the guest, with literals committed first and not regenerated.
5. The TMU delta cross-check agrees because both use one declared ratio. It proves coherence, not hardware. Write that.
6. Polled and interrupt paths share one latch bug; tests cover the polled path (as in `tatest`) and the delivered path separately, with swapped-bit, wrong-level (`0x360` for `0x320`) and auto-clear mutants (H, "Checkable from sources").
7. The shim or font is installed by the loader, so a `db_reset` that forgets to re-install it leaves a working first run and a broken second. Add reset, two-instance and refused-load controls.
8. Hosts pass because a native lane renders a 320x240 frame while the 640x480 path is only ever read by tests. Run the installed and relocated consumers on both modes; do not claim native-host display of 640x480 unless a background native lane did it.
9. The word "progressive": H lists interlace unresolved. The profile accepts VGA progressive only and lists PAL, NTSC and interlace in `unsupported`.
10. Rights: the public-domain statement is on a web page, not in the file, and the author's server may vanish. Keep the retained copy under the project's rule; do not commit the source or the binary; the original guest and font are the only committed bytes.

## 9. Decisions for discuss-phase (one recommendation each)

1. Journey: original guest primary, `video.s` as droppable last gate (section 2).
2. Profile: one new superset profile, others frozen (section 5).
3. Scan-out: narrow named-tuple table, 0555 added, no interlace or blanking (section 4).
4. Time: 6,356 retired per line, 525 lines, TMU cross-check in the guest (section 3). Owner-visible.
5. API: single revision 7 (profile id, format enum, max-frame constant); no new function, no `db_snapshot` change. Edit list follows V05-PHASE16 section 4's revision-6 list (header, `tools/verification.py`, host checks, `tests/consumer`, `host-consumer`, `macos/SceneHost.m`, docs).
6. Shim: stub plus original sparse font table, loader-installed, listed as declared state (section 5).
7. Evidence grade: owner must accept community-grade Holly/SPG sources (H verdict GO-WITH-LIMITS) and rule on the Sega documents cited earlier (H section 6).
8. Bound: re-decide the Core line bound; recommend total-line bound near 3,800 with a 90 percent stop.
9. Phases: 22 tracer (polled vblank, SPG counter, scan-out table, guest), 23 interrupt delivery and compiled guest through installed SDK, 24 `video.s` gate, closeout and measurement.

## Early checks before any Core edit

1. Run `video.s` in a scratch driver with the register-store log (probe in section 1 extended) and pin the actual `FB_R_SIZE` and `FB_R_CTRL` values.
2. Read H sources C, N and K for the `FB_R_SIZE` field meaning; resolve my hand-arithmetic doubt.
3. Second reader draws the nine glyphs and the expected 640x480 raster in Python.
4. Re-run the Core line count after the discuss decision on the bound.

## Sources

- [Comstedt software page](https://mc.pp.se/dc/sw.html), [`video.s`](https://mc.pp.se/dc/files/video.s), [`tatest.tar.gz`](https://mc.pp.se/dc/files/tatest.tar.gz), [system calls](https://mc.pp.se/dc/syscalls.html), [hardware page](https://mc.pp.se/dc/hw.html) (no licence; "may be used at your own risk"), all fetched 2026-12-05.
- [libronin (dreamcast.wiki)](https://dreamcast.wiki/Libronin); Bitbucket source link returned 404.
- Repo: `.planning/research/NEXT5-HOLLY-SOURCES.md`, `V05-PHASE16.md`, `V06-GUEST-API-DELIVERY.md`, `NEXT5-RECOMMENDATION.md`; `docs/compiled-guest.md`; `tools/outside_program.py`; `tools/sh4-toolchain.json`; `include/dreamblast/dreamblast.h`; `src/dreamblast.c`, `src/db_cpu.c`; `tests/test_core_bound.py`; `docs/measurement.json`.
