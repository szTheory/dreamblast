# 22-04 Register-write log of the public-domain video example

Research record, input to Phase 24 only. It holds observed values and order only: no program text, no font bytes. Nothing fetched or assembled is committed. Scratch work lives in the ignored directory `build-p22-video/` (fetch, driver, run, a scratch copy of the Core, a generated build-id header).

## Pins

Date: 2026-12-05. Tools: GNU assembler (GNU Binutils) 2.47.20260726 from the retained `build-phase9` prefix (as, ld, objcopy); recipe identical to the admitted serial program (little-endian assemble, `-EL -Ttext 0x8c010000`, `objcopy -O binary -j .text`).

SOURCE_SHA256 285ac80abe97390f05ad8cc79a5cb732e162d48c4eb02fc1051cfbbb496f2de1 size=6466 match=yes
PAGE_SHA256 b0a7058c254311f7c709e7e6b09390c16a3d6eccefa3dd1a534971427fcfedf0 match=yes
PHRASES present=yes
IMAGE_SHA256 2d256cda9325921a22a6f5ce2c8a4598b855fb74c43ccf329ce2985f29410732 size=592 match=yes

Rights statement, quoted from the page's own sentence: "The sofware in this section is in the Public Domain . This means that I make no copyright claim for it, and that there is no license that restricts its usage." (spelling as on the page). The legal effect stays unknown in every jurisdiction, as for the serial program.

The fetch directory held only the two downloaded files. Neither was executed; the Python phrase check ran with `-I` and paths as arguments.

## Run

Profile: the program profile. Scratch copy of the Core with one change: PREF is a counted no-op (the repository Core is unchanged; `git diff ff992ec -- src include` is empty). A logging bus serves 16 MiB of RAM (0x8C and 0xAC aliases), summarises VRAM stores (physical 0x04000000 to 0x057FFFFF) as one count, and logs every other store. Hard caps: 1,000,000 retired per call, 4,000,000 total, 60 s wall; neither cap was reached.

Status: the program returned on its own. The run ended after 1,251,249 retired instructions in 2 calls, when the program's `rts` jumped to the profile's exit sentinel PC 0xFFFFFFF0 (with a bus installed the Core does not classify this as a program return; the driver saw an unserved fetch of that address and a stop with no fault, which is the exit). No scratch fix was needed; no other unserved read or fetch occurred.

Served reads (declared in the scratch bus): long at 0xFF80002C returned the last value written there (read once); word at 0xFF800030 returned 0x0000, bits 9 and 8 clear (read once); the long at 0x8C0000B4 was read 13 times and returned the address of a three-instruction stub that returns the address of a 256-byte table, all zero (the table was read 36 times; 0 non-zero bytes afterwards).

## Stores

Non-RAM, non-VRAM stores in order. "Retired" is the cumulative retired count before the store.

| # | retired | address | width | value |
|---|---|---|---|---|
| 1 | 7 | FF00001C | 4 | 0000090D |
| 2 | 28 | FF80002C | 4 | 000A0000 |
| 3 | 42 | A05F8008 | 4 | 00000000 |
| 4 | 45 | A05F8040 | 4 | 00000000 |
| 5 | 58 | A05F8044 | 4 | 00800001 |
| 6 | 60 | A05F8050 | 4 | 00000000 |
| 7 | 65 | A05F8054 | 4 | 00000500 |
| 8 | 84 | A05F805C | 4 | 00177D3F |
| 9 | 87 | A05F80D0 | 4 | 00000100 |
| 10 | 92 | A05F80F0 | 4 | 00240024 |
| 11 | 94 | A05F80DC | 4 | 00240204 |
| 12 | 96 | A05F80EC | 4 | 000000A4 |
| 13 | 102 | A0702C00 | 4 | 00000000 |

13 logged stores, all 32-bit, all within the first 102 retired instructions.

## Summary

- Holly interrupt registers (A05F6800 to A05F6FFF): no store. SPG_LOAD (A05F80D8): no store. SPG_VBLANK_INT (A05F80CC): no store. The program programs display timing registers other than those two but never touches interrupt status, mask, or the two registers the Phase 22 table models.
- Display register values written (names by the commonly published register map, not verified in this repository; the addresses and values are the observation): A05F8044 (FB_R_CTRL) = 0x00800001; A05F805C (FB_R_SIZE) = 0x00177D3F; A05F8050 (FB_R_SOF1) = 0x00000000; A05F8054 (FB_R_SOF2) = 0x00000500; A05F8040 (border colour) = 0; A05F8008 = 0 (written first, before the display registers); A05F80D0 (SPG_CONTROL) = 0x00000100; A05F80DC (SPG_VBLANK) = 0x00240204; A05F80EC = 0x000000A4 and A05F80F0 = 0x00240024 (display start offsets). The display registers are written once, in this order, with no read-back.
- Other stores: cache control FF00001C = 0x0000090D (once, first); FF80002C = 0x000A0000 (the cable port, then read back once; the 0xFF800030 word was read once, answered with the VGA code); A0702C00 = 0 (output select).
- PREF count: 26 (all counted in the scratch copy; the repository Core stops only PREF to the store-queue range 0xE0000000 to 0xE3FFFFFF, and this count does not say which addresses were used).
- Framebuffer store count: 307,207 stores to VRAM, range 0x05000000 to 0x05095FFE, every value zero (the font table was zero, so nothing but the clear and blank glyph cells was written).
- ROM font vector 0x8C0000B4 read 13 times; the cable-port long read once; the cable-code word read once.

## Observations for Phase 24

- The real program needs 13 stores outside RAM and VRAM; none is a Holly interrupt register or an SPG timing register that Phase 22 models (SPG_LOAD, SPG_VBLANK_INT, SPG_STATUS, the interrupt status registers). A first guest's display store can follow this order and these values without any interrupt register.
- It does set FB_R_SIZE = 0x00177D3F and FB_R_CTRL = 0x00800001, which differ from the single display tuple the scene-only observation accepts today (FB_R_CTRL 5, FB_R_SIZE 0x0013BC9F). A later display-store decision must say whether this tuple is in scope; this record does not decide it.
- Forms the unmodified Core still refuses for this program: the PREF addresses were not recorded, so whether the unmodified Core stops at its store-queue range is not established here; with a bus installed the program exit sentinel is not recognised as a program return; the program profile without a bus refuses every address outside RAM, so the stores above (cache control, cable port, Holly, output select) and VRAM stores would stop it (inferred from the Core's bus-less path, not run). The cable-port and ROM font-vector reads also have no model.
- The program runs about 1.25 million retired instructions, dominated by the screen clear; no timing or interrupt wait is present in this run.

STATUS: LOGGED
