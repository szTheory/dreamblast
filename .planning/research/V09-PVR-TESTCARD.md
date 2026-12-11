# v0.9 PVR / Device Lens — Test-Card Contract

**Date:** 2026-12-10. Read-only research upstream of GSD; no discuss, plan, execute, source, test or
planning-file changes were made.
**Scope of this lens:** the scene profile's VRAM and four PVR framebuffer registers, the host frame
extraction path, the minimal honest original test-card guest, the exact host/Core/fixture changes needed,
the refusals and wording traps, and the public source grade.
**Tags:** `[S]` external source fact · `[O]` repository observation · `[I]` inference/recommendation ·
`[U]` unknown · `[D]` owner decision.

---

## 1. Scope answer

`[O]` The scene profile already contains everything a visible test card needs: an 8 MiB raw VRAM
aperture at `0xA5000000`, four exact PVR framebuffer registers, and a framebuffer copy that honours the
guest's `FB_ADDR` as a byte offset and requires the exact 320×240 RGB565 register tuple. `[I]` A new
original guest can therefore write a deterministic 320×240 RGB565 frame and set the four registers with
**zero Core change**. The only unavoidable work is fixture/host wiring: the existing non-interactive
native host is pinned to one 484-byte guest and its self-test oracles, so the test card needs either a
new host target/lane or a deliberately re-admitted host descriptor. Do not replace the existing guest.

`[O]` A correction to the sibling scope file: the 484-byte guest is the **interactive** guest
(`case_interactive_guest_words`, `tests/test_interactive_devices.c:33-75`), not the two-page scene guest.
The two-page scene guest is **172 bytes** (`case_two_page_guest_words`,
`tests/test_scene_framebuffer.c:28-44`, `tests/fixtures/sh4/scene_framebuffer.json`). Both write VRAM and
the four registers, but only the 484-byte interactive guest is what the native host loads by default
(`tools/macos/SceneHost.m:24`, `tools/check_host.py:28-29`).

---

## 2. Exact current behaviour

### 2.1 VRAM

| Fact | Evidence |
|---|---|
| VRAM base `0xA5000000`, size `0x00800000` (8 MiB) | `[O]` `include/dreamblast/dreamblast.h:17-18` |
| Scene profile maps any span inside that window as `DB_MEMORY_VRAM` | `[O]` `src/dreamblast.c:139-141` |
| VRAM is a separate `scene_vram` allocation, zeroed on create/reset | `[O]` `src/dreamblast.c:234-236`, `src/db_internal.h:75` |
| Reads/writes are bytewise little-endian, no cache, no alias, no DMA | `[O]` `src/dreamblast.c:860-867`, `926-933` |
| Every VRAM or PVR write increments `source_revision` | `[O]` `src/dreamblast.c:934` |

### 2.2 The four PVR registers

| Symbol | Address | Notes |
|---|---|---|
| `DB_PVR_FB_CFG_1` | `0xA05F8044` | display config / enable |
| `DB_PVR_FB_CFG_2` | `0xA05F8048` | render/format config |
| `DB_PVR_FB_ADDR` | `0xA05F8050` | framebuffer start, used as a VRAM **byte offset** |
| `DB_PVR_FB_SIZE` | `0xA05F805C` | display size word |

`[O]` The addresses are exactly the header constants (`include/dreamblast/dreamblast.h:28-32`) and the
exact-address match table (`src/dreamblast.c:52-58`).

**Mapping.** `[O]` Only the scene profile (and the video profile, which is scene + Holly) maps them; only
aligned 32-bit accesses are accepted (`machine->scene != 0U && width == 4U && (address & 3U) == 0U`,
`src/dreamblast.c:195-202`). The public reader also requires a 4-byte read: `db_read_memory` passes width
0 for any other length, which fails the width check (`src/dreamblast.c:436-446`; control at
`tests/test_scene_framebuffer.c:534-544`). A byte or halfword store/load at these addresses faults; it is
not silently ignored.

**Writes.** `[O]` `write_bus` stores the value with `set_pvr_value` and no field masking
(`src/dreamblast.c:875-881`, `97-105`). The CPU has already masked the value to the access width; for a
32-bit store that is the full 32 bits. So the four registers are plain 32-bit latches in this model.
`[O]` The only extra rule is the video profile's: while the SPG runs, a change to bit 23 of `FB_CFG_1`
(the clock bit) stops as unsupported (`src/dreamblast.c:876-880`). The scene profile has no such rule.

**Reads.** `[O]` `read_bus` returns the raw stored 32-bit value (`src/dreamblast.c:843-845`); the public
`db_read_memory` copies it little-endian (`src/dreamblast.c:441-446`).

**Reset.** `[O]` All four are zeroed (`src/dreamblast.c:209-212`), matching the fixture prerequisite
"initial PVR registers are zero" (`tests/fixtures/sh4/interactive.json`, `scene_framebuffer.json`).

### 2.3 Host frame extraction: it does honour `FB_ADDR`/`FB_SIZE`, within one exact tuple

`[O]` `db_copy_framebuffer` (`src/dreamblast.c:476-500`):

1. Requires the scene profile, else `DB_UNSUPPORTED`.
2. Requires `FB_CFG_1 & 1` (display enable), else `DB_NO_OUTPUT` (`src/dreamblast.c:480`).
3. Selects a **named row** by exact `(control, write, size)` match (`src/dreamblast.c:469-489`):
   - scene accepts only `{FB_CFG_1=5, FB_CFG_2=9, FB_SIZE=0x0013BC9F}` → 320×240, stride 640,
     RGB565 LE, 153,600 bytes;
   - video additionally accepts `{1, 8, 0x00177D3F}` → 640×480, RGB555 LE, 614,400 bytes.
4. Requires `FB_ADDR` 4-byte aligned, `<= 0x00800000`, and `153600 <= 0x00800000 - FB_ADDR`
   (`src/dreamblast.c:486-489`).
5. Copies `scene_vram + FB_ADDR` for exactly the row's byte count (`src/dreamblast.c:492`).

So: `FB_ADDR` **is** honoured, but as a VRAM byte offset, and `FB_SIZE` is honoured only as the exact
size word that selects the named row; the model does not decode arbitrary size bits into geometry.
`[O]` The existing two-page scene guest relies on this: it writes `FB_ADDR = 0` and `0x40000` and gets two
different pages (`tests/test_scene_framebuffer.c:28-44`, `tests/fixtures/sh4/scene_framebuffer.json`).

`[O]` The native host calls `db_copy_framebuffer(machine, frameBytes, 153600, &snapshot)`, validates
`width=320, height=240, stride=640, format=RGB565_LE, length=153600`, and draws the bytes as a 320×240
16-bpp RGB565 little-endian `CGImage` (`tools/macos/SceneHost.m:619-669`, `394-411`). The host's 60 Hz
timer advances at most 1101 retired instructions per update (`tools/macos/SceneHost.m:777-779`,
`docs/verification.md:336-338`); the 60 Hz is presentation pacing, not Dreamcast timing.

### 2.4 What the existing native host actually shows

`[O]` The non-interactive host is hard-pinned to a **484-byte** guest and its exact digest
(`tools/macos/SceneHost.m:24`, `174-177`, `310-346`; `tools/check_host.py:28-29`). That guest is
`case_interactive_guest_words` (`tests/test_interactive_devices.c:33-75`,
`tests/fixtures/sh4/interactive.json`): it sets the same four registers (`5, 9, 0x0013BC9F`, `ADDR=0`),
writes a 16×16 tile at (64,64) into VRAM, and polls Maple. Neutral is green `0x07E0`, A-pressed is red
`0xF800` (`docs/verification.md:229-234`). `[O]` The host self-test expects exactly those pixels at work
1597/2698 (`tools/macos/host_selftest.m:982-1067`). So "run the existing native scene host" shows the
interactive tile, not the 172-byte two-page scene image and not a full test card.

---

## 3. Minimal honest original test-card contract

`[I]` This is the smallest guest that is visibly a card, stays inside the existing scene profile, and
needs no Core change.

### 3.1 Load and entry

- Profile: `dreamcast-direct-load-scene` (existing).
- Load: `db_load(machine, image, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY)`; flat 16-bit little-endian SH-4
  words; even length; `length <= 65536`; entry inside the image; entry `0x8C010000`
  (`[O]` `include/dreamblast/dreamblast.h:20-21`, `src/dreamblast.c:392-413`).
- The first 496 instructions must not fault or stop: `DBSceneHostCreate` and reset both run 496
  instructions and require `DB_STOP_BUDGET, retired == 496`
  (`[O]` `tools/macos/SceneHost.m:1037-1049`, `871-879`).

### 3.2 VRAM write

- Target: 320×240 RGB565 little-endian, stride 640 bytes, 153,600 bytes (`0x25800`), at VRAM byte
  offset 0 (`FB_ADDR = 0`). Any aligned offset with `153600 <= 0x800000 - offset` also works; offset 0 is
  the simplest and matches the existing scene page 0.
- Recommended pattern: **8 horizontal bars, 30 rows each, full 320-pixel width**, contiguous in VRAM:

| Rows | Colour | RGB565 |
|---|---|---|
| 0–29 | white | `0xFFFF` |
| 30–59 | yellow | `0xFFE0` |
| 60–89 | cyan | `0x07FF` |
| 90–119 | green | `0x07E0` |
| 120–149 | magenta | `0xF81F` |
| 150–179 | red | `0xF800` |
| 180–209 | blue | `0x001F` |
| 210–239 | black | `0x0000` (free: VRAM is zeroed) |

  Add one nonzero sentinel at the final pixel, `(319,239) = 0x7E57`, so a truncated fill cannot match a
  black tail. `[I]` This is the pattern shape the verification lens already proposes; the device-lens
  point is that horizontal full-width bars are contiguous and need no nested row-stride loop, unlike
  vertical bars or quadrants.
- Store form: the proven scene loop is `MOV.W Rm,@Rn` + `ADD #imm,Rn` + `DT Rn` + `BF`, four instructions
  per 2-byte pixel (`[O]` `tests/test_scene_framebuffer.c:14-27`; decoded loop words
  `0x2011 0x7002 0x4210 0x8BFB`). `MOV.L Rm,@Rn` (`0x2002`) + `ADD #4` is also admitted and halves the
  store count to two pixels per store. Both forms are in the scene rows (`src/db_cpu.c:435-439`).
- Cost: 7 bars × 9600 pixels = 67,200 `MOV.W` stores ≈ 268,800 retired instructions ≈ 4.1 s at
  1101 instructions per 60 Hz tick; `MOV.L` ≈ 2.0 s. A cheaper alternative (black background + four
  64×64 colour blocks) costs ~65k instructions ≈ 1 s but needs a row-stride advance. `[I]` For the first
  visible result, the 8-bar card is the clearest; if the owner wants an instant reveal, use the block
  card or set the enable bit after the fill so the host shows "No guest frame" until the card is complete.

### 3.3 Register writes

Write 32-bit values in this order (enable last, matching KOS's enable-after-config sequence):

| Register | Address | Value | Why |
|---|---|---|---|
| `FB_ADDR` | `0xA05F8050` | `0x00000000` | VRAM byte offset 0 |
| `FB_SIZE` | `0xA05F805C` | `0x0013BC9F` | exact 320×240 RGB565 size word |
| `FB_CFG_2` | `0xA05F8048` | `0x00000009` | RGB565 + dither |
| `FB_CFG_1` | `0xA05F8044` | `0x00000005` | RGB565 + display enable |

`[S]` These are the KOS `video.c` values for 320×240 NTSC RGB565: `FB_CFG_1 = 0x4` then enable → `0x5`;
`FB_CFG_2 = 0x9`; `FB_SIZE = 0x0013BC9F`; `FB_ADDR` is a VRAM offset (`base &= PVR_RAM_SIZE - 1`).
`[O]` They are exactly the values the existing scene and interactive guests use and the values
`db_copy_framebuffer` accepts. Set `FB_CFG_1` last so the host does not snapshot a half-configured tuple.

### 3.4 How it stops

`[I]` It must **not** stop. The non-interactive host requires every `db_run(1101)` to return
`DB_STOP_BUDGET` with `retired == 1101`; a guest stop or fault is reported as an error
(`[O]` `tools/macos/SceneHost.m:777-800`). After the register writes, execute an infinite self-branch:
`BRA .` = `0xAFFE` with a `NOP` (`0x0009`) delay slot. Both forms are admitted; the scene profile has no
declared exit sentinel (PR is 0, and `RTS` is program-only), so a self-loop is the honest "runs like a
program" behaviour. The loop retires 2 instructions per iteration and never exhausts a budget call.

### 3.5 Size and instruction budget

`[I]` The 8-bar card plus setup and literals is roughly 100–140 words (< 300 bytes), far under the
65,536-byte image cap. It uses only scene rows: `MOV.L @(disp,PC),Rn`, `MOV.W`/`MOV.L Rm,@Rn`,
`ADD #imm,Rn`, `DT Rn`, `BF`, `BRA`, `NOP` (`[O]` `src/db_cpu.c:426-474`). No FPU, no system
instructions, no delayed branch except `BRA` with `NOP`.

---

## 4. Changes needed

### Core — none

`[O]` `pvr_register`, `resolve_memory`, `read_bus`/`write_bus` and `db_copy_framebuffer` already implement
exactly this contract. `[I]` Keep `src/`, `include/` and `loader/` unchanged, keep `DB_API_REVISION` at 8,
and record the Core total at 3,047 lines (stop 3,500) and the loader at 333 (stop 350).

### Host — no display-path change; fixture wiring is the only question

`[O]` The display path already honours `FB_ADDR` and draws the 320×240 RGB565 window; no change is needed
to `copyCurrentFrame`, `replaceFrame` or the CGImage settings (`tools/macos/SceneHost.m:619-669`,
`394-411`).

`[O]` The obstacle is admission, not rendering: the non-interactive host compiles in a 484-byte guest and
its SHA-256 (`tools/macos/SceneHost.m:24`, `174-177`, `310-346`), and `--fixture` accepts only that exact
size/digest. The self-test also hardcodes the interactive guest's workpoints and pixels
(`tools/macos/host_selftest.m:982-1067`). `[I]` Options, in order of preference:

1. **New host target/bundle for the test card (recommended).** Reuse `SceneHost.m` with new compile-time
   macros (e.g. `DB_TESTCARD_HOST`, `DB_TESTCARD_GUEST_BYTES`, `DB_TESTCARD_GUEST_SHA256`) and a new
   `dreamblast-testcard-host` target in `tools/macos/CMakeLists.txt`. This leaves the existing host, its
   484-byte guest, its self-test and its native evidence untouched.
2. **Generalise the non-interactive descriptor** the way the interactive target already is
   (`Dreamblast_INTERACTIVE_GUEST_FILE/BYTES/SHA256`, `tools/macos/CMakeLists.txt:60-140`) and add a new
   target. Cleaner long-term, but touches shared host code.
3. **Replace the default guest.** Rejected: it breaks the existing interactive self-test oracles and
   stales the current native evidence for no milestone gain.

If the test card is made exactly 484 bytes, option 1 still needs a new digest; the length alone is not
enough because `db_load_guest` compares the digest (`tools/macos/SceneHost.m:332-344`).

### Fixture and tooling

`[O]` The scene admission is pinned hard: `tools/encode_scene_fixture.py` accepts only
`tests/test_scene_framebuffer.c` and the two reviewed case names (`KNOWN_CASES`,
`tools/encode_scene_fixture.py:8-9`), and `tests/test_scene_fixture.py:21` pins the whole reviewed
manifest digest. Editing `tests/test_scene_framebuffer.c` to add a case changes its source digest and
breaks that pin.

`[I]` Preferred: a **new original source file** (e.g. `tests/test_pvr_testcard.c`), a new small encoder
(or an explicitly extended encoder with a new case name), a new manifest under `tests/fixtures/sh4/`, and
a new admission test. This keeps `case_two_page_guest_words` and the existing scene evidence
byte-identical. If the team prefers one source file, update the pinned digest in the same commit with a
new reviewed digest and keep the existing case bytes unchanged.

`[I]` Add the new contract suite(s) to `tests/required-suites.json` and the canonical check as a separate
portable suite; do not put the native host in the canonical check (it is slow and macOS-only). Update
`tools/check_host.py` only for the new host lane; do not alter `EXPECTED_GUEST_SIZE`/`EXPECTED_GUEST_SHA256`
or the interactive negative controls.

---

## 5. Refusals and public wording

### What the milestone may claim

`[I]` An original direct-load guest writes a declared 320×240 RGB565 little-endian frame into the scene
profile's raw VRAM, sets the four framebuffer registers to the declared tuple, and the Core copies exactly
153,600 bytes from the declared VRAM offset with stride 640; the existing native host presents that frame.
The expected bytes are independently derived from a frozen pattern spec.

### What must be refused or explicitly labelled not qualified

| Must not claim | Why | Exact wording trap |
|---|---|---|
| PVR/TA rendering, polygons, tiles, textures, translucency, depth, fog | Only four FB registers and raw VRAM stores exist | "PVR emulation", "PVR renderer", "renders Dreamcast graphics", "hardware-accelerated" |
| Scan-out, VBlank, frame rate, 60 fps, real-time | The copy is a memory snapshot; the 60 Hz host timer is presentation pacing | "scanout", "VBlank", "frame rate", "real-time" |
| Hardware accuracy, cycle accuracy, matching real hardware | Values are KOS/community software evidence; no hardware measurement | "hardware-accurate", "cycle-accurate", "matches real hardware" |
| BIOS, boot, retail software, games, KOS runtime | Direct load only; no firmware, disc, BIOS or KOS | "boots Dreamcast", "runs games", "KOS" |
| Any other pixel format, resolution or register | The scene profile accepts only `{5,9,0x0013BC9F}` and refuses the 640×480 tuple | "RGB565 verified" without saying "one 320×240 tuple only"; "full PVR register support" |
| `FB_ADDR` as a physical address | It is a VRAM byte offset in this model (and KOS/dreamhal agree) | "physical framebuffer address" |
| Host-rendered pixels | The guest wrote the pixels; the host only copies and presents | "the host renders the frame" |
| Physical display output | The window pixels are software-rendered, not a measured display | "physical pixels", "screenshot proves the display" |

`[O]` The scene profile's `unsupported` text already says `other-PVR-registers,3D,timing,...` but does not
say "PVR rendering"; a public reader could over-read the four registers. `[I]` Add one explicit sentence
to the claim table: "four framebuffer registers and raw VRAM stores only; no PVR/TA rendering, textures,
scan-out, hardware timing or game compatibility." Also state that the register values are KOS/community
software evidence, not a manufacturer PVR specification.

---

## 6. Sources and evidence grade

| Source | What it supports | Grade | Verified |
|---|---|---|---|
| Renesas SH-4 Software Manual | SH-4 instruction encodings, PC-relative literals, `DT`/`BF`, address modes | **HIGH** (official manufacturer manual) | `[S]` URL returns the PDF; repo already cites it (`tests/fixtures/sh4/scene_framebuffer.json`) |
| Renesas SH7750/SH7750S/SH7750R Hardware Manual | P1/P2 address areas and cacheability | **HIGH** (official manufacturer manual) | `[S]` cited in `.planning/research/SCENE-CPU-VIDEO.md:75` |
| KallistiOS `pvr_regs.h` at `38aeee7` | Register offsets `0x44/0x48/0x50/0x5c`, PVR base, VRAM apertures | **MEDIUM** (public SDK source; community-grade, not a hardware spec) | `[S]` raw URL fetched |
| KallistiOS `video.c` at `38aeee7` | 320×240 RGB565 values `5/9/0x0013BC9F`, `FB_ADDR` as a VRAM offset (`base &= PVR_RAM_SIZE - 1`) | **MEDIUM** (software evidence) | `[S]` raw URL fetched |
| Sega DreamHAL `startup/startup_support.c` | Comment "framebuffer base is 0xa5000000 + this" for `0xA05F8050` | **MEDIUM-HIGH** for the offset fact (Sega-published, public domain); not a PVR spec | `[S]` raw URL fetched |
| Lars Olsson `powervr-reg.txt` | `fb_display_cfg` fields (pixelmode, linedouble, enable), `fb_display_size` (modulo/height/width), `fb_display_addr1` | **LOW-MEDIUM** (community reverse-engineering; does not state offset semantics) | `[S]` URL fetched |
| REFORGE Dreamcast research | Register table names and fields | **LOW-MEDIUM** (community research; no offset semantics) | `[S]` URL fetched |
| Flycast / MAME source | Emulator cross-check: `FB_R_SOF1` at `0x50`, 24-bit word-aligned VRAM address; MAME uses it as a VRAM offset | **MEDIUM** (emulator behaviour, not hardware) | `[S]` search result, repos cited below |
| KOS docs site `group__pvr__regs.html` | Secondary register descriptions | **LOW-MEDIUM** (generated docs) | `[S]` URL fetched |

`[S]` **No public manufacturer PVR register manual was found.** The existing scene research already
records this limitation (`.planning/research/SCENE-CPU-VIDEO.md:30`). Do not cite protected SDK material;
KOS is public/open source and DreamHAL is public domain, so both are citable as software evidence, not as
hardware specifications.

Source URLs:
- <https://www.renesas.com/en/document/mas/sh-4-software-manual>
- <https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware?r=1055161>
- <https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/pvr/pvr_regs.h>
- <https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/video.c>
- <https://github.com/sega-dreamcast/dreamhal/blob/master/startup/startup_support.c>
- <https://lars-olsson.sizious.com/powervr-reg.txt>
- <https://www.portthepast.com/reforge/research/dreamcast/>
- <https://kos-docs.dreamcast.wiki/group__pvr__regs.html>
- <https://github.com/flyinghead/flycast> (PVR register file `core/hw/pvr/pvr_regs.*`)
- <https://github.com/mamedev/mame> (`src/devices/video/powervr2.cpp`)

---

## 7. Risks

| Risk | Evidence | Mitigation |
|---|---|---|
| Sibling-file conflation: "484-byte scene guest" is actually the interactive guest; the two-page scene guest is 172 bytes | `[O]` `tests/test_interactive_devices.c:33-75`; `tests/test_scene_framebuffer.c:28-44`; manifests | Correct the record; keep both guests distinct in plans and docs |
| Replacing the host's default guest breaks the interactive self-test oracles and stales native evidence | `[O]` `tools/macos/SceneHost.m:24`, `174-177`, `310-346`; `tools/macos/host_selftest.m:982-1067` | New host target/lane; leave the existing host and guest untouched |
| Full-frame fill is slow at 1101 instructions per 60 Hz tick | `[O]` `tools/macos/SceneHost.m:777-779`; 67,200 `MOV.W` stores ≈ 4.1 s | Enable-last; or use `MOV.L` stores (~2 s); or a cheaper block card; record the declared workpoint |
| Host requires every tick to retire exactly 1101 and stop on budget; a stopping/faulting guest is an error | `[O]` `tools/macos/SceneHost.m:777-800` | Infinite `BRA` self-loop with `NOP`; test the first 496 instructions |
| PVR writes must be 32-bit aligned; 8/16-bit PVR accesses fault | `[O]` `src/dreamblast.c:195-202`, `534-544` test | Use `MOV.L` stores only; no byte/word PVR writes |
| Wrong register tuple returns `DB_NO_OUTPUT`/`DB_UNSUPPORTED`, not a frame | `[O]` `src/dreamblast.c:480-489` | Freeze `{5,9,0x0013BC9F}` and add wrong-value controls |
| Editing the existing scene source breaks its pinned admission digest | `[O]` `tools/encode_scene_fixture.py:8-9`; `tests/test_scene_fixture.py:21` | New source/encoder/manifest; or update the pin deliberately in one commit |
| A new guest needs a new compiled-in digest | `[O]` `tools/macos/SceneHost.m:332-344` | New host target with its own descriptor, or CMake-supplied descriptor |
| The host only accepts 320×240 RGB565; a 640×480 RGB555 card fails on the scene host | `[O]` `src/dreamblast.c:469-489`; `tools/macos/SceneHost.m:636-638` | Stay 320×240 RGB565 on the scene profile |
| `FB_ADDR` is an offset, not a physical address; writing `0xA5000000` is refused | `[O]` `src/dreamblast.c:486-489`; `[S]` KOS/DreamHAL | Write an aligned offset in `[0, 0x800000 - 153600]` |
| Native-host evidence is stale after revision 8 | `[O]` `docs/verification.md:375` | Rebuild/relaunch and record fresh evidence as the first host step |
| Rights: the new fixture is project-original; redistribution still pending | `[O]` existing manifests (`local_use: original-local-authorized`, `redistribution: not-authorized-pending-owner-decision`) | Follow the same manifest pattern; no downloaded content |
| Over-claiming from a fixture demo | `[I]` adversarial check in the owner advice | Claim table + the wording in section 5 |

---

## 8. Open questions for discuss-phase

1. `[D]` New test-card fixture, or is the existing 484-byte interactive tile plus a documented
   register/VRAM trace enough for "visible result"? (Recommendation: new fixture; the tile is not a test
   card.)
2. `[D]` New host target/lane, or replace the default guest? (Recommendation: new target; keep the
   existing guest and evidence.)
3. `[D]` Pattern: 8 horizontal bars vs checkerboard vs four colour blocks; full-frame all-pixel oracle vs
   sampled probes. (Recommendation: 8 bars + last-pixel sentinel, all-pixel Python oracle.)
4. `[D]` Fill cost/visibility: accept ~2–4 s of fill, or use a cheaper block card for an instant reveal?
5. `[D]` `FB_ADDR` offset: 0, `0x25800` (page 1), or both (to prove the host follows the register)?
   (Recommendation: 0 for the card; optionally a second run at `0x25800` as a control.)
6. `[D]` Guest form: word-array (~100–140 words) vs compiled C (local toolchain). (Recommendation:
   word-array; it stays portable and hosted-CI runnable.)
7. `[D]` Encoder/admission shape: new source+encoder+manifest vs extend the existing scene encoder with a
   new case and a new pinned digest. (Recommendation: new files, keep the existing scene evidence
   byte-identical.)
8. `[D]` Tier placement and inventory count; does the test-card suite join the portable tier and the
   sanitizer/Linux runs?
9. `[D]` Host full-frame read: add a bounded provider read (host-only) or rely on probe pixels + a
   provider digest? (The existing host exposes one-pixel reads and `DBSceneHostCopyCanvasImage`.)
10. `[D]` Claim-table rows and the exact public wording, including "four framebuffer registers and raw
    VRAM only; no PVR/TA rendering, textures, scan-out, hardware timing or game compatibility."
11. `[D]` Rights confirmation for the new fixture (local use authorized; redistribution pending the owner
    decision).
12. `[U]` Whether `open` reliably delivers a visible window on the current macOS host; the self-test's
    `window_visible` observation is the fallback evidence.
