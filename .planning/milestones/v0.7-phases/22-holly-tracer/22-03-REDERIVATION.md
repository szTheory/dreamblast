# 22-03 Re-derivation record

Status: PERFORMED 2026-12-05 by fresh-context subagents launched from the orchestrating session (the plan executor had no subagent facility, so it recorded STOPPED first). Reviewers had no access to the repository, the table or any planning file. Attempt 1 covered all four rows with sources limited to K, N, C and R; the latch row mismatched there (no explicit statement in those sources). By owner decision a second fresh reviewer re-derived only the latch row against its own cited emulator keys (M, F, X); both attempts are kept.

## Selection (deterministic, recomputed by the gate group)

- Table digest (literals list, sorted keys, compact separators): 3d2dd7a3c13cf87b8fe14302f62b617f14d159e16d9e56dff681abf661c2c80e
- Eligible rows: 28 (in slice, not declared, not control-only, at least one primary key)
- Chosen by index digest mod 28, then plus 9, then plus 18: addr-spg-status, ist-latch-while-masked, accept-imask-unchanged
- None of the three is a bit 3, bit 4 or field row, so the fourth is the first bit 3 row in id order: bit3-vblank-in

## Questions prepared for the reviewer (not sent, values withheld)

The reviewer is to be given only these questions and the public source names with revisions, told to fetch the sources itself, quote the passage and give the value, never open the repository, the table or any planning file, and say plainly when a source does not state the value.

1. At what aligned 32-bit address is the SPG sync status word in the Holly register block? Sources: KallistiOS (video.c, video.h, pvr_regs.h at the pinned revision), and the emulator sources named in the table.
2. In the Holly interrupt status registers, what happens to a status bit whose mask bit is clear when its event occurs: is it latched, or dropped? Sources: NetBSD sysasic.c at the pinned revision, and the emulator sources named in the table.
3. When an interrupt is accepted by the SH-7750 family core, is the SR interrupt mask field changed by the acceptance? Source: the Renesas SH7750 hardware manual, revision 7.02.
4. Which bit of the Holly normal interrupt status word is the vblank-in event, and which bit is the vblank-out event? Sources: KallistiOS asic.h and video.c, NetBSD pvr.c and sysasic.c, the Comstedt PowerVR page.

## Answers (verbatim reports, attempt 1: rows 1-4)

1. addr-spg-status: reviewer answer 0xA05F810C (offset 0x10c on base 0xa05f8000). Quotes: pvr/pvr_regs.h line 152 `#define PVR_SYNC_STATUS 0x010c`, line 52 `PVR_GET(REG) (* ((volatile uint32_t *)(0xa05f8000 + (REG))))`; video.c lines 582-587 vid_waitvbl polls `PVR_GET(PVR_SYNC_STATUS) & 0x01ff`. Not stated as one literal; computed from base plus offset. MATCH.
2. ist-latch-while-masked: reviewer limited to K and N. NetBSD sysasic.c lines 229-243 "clear pending event if any" before enable and after disable; no source states latch or drop outright; inference only that status bits can be set while masked. NOT FOUND in those sources: MISMATCH under the plan rule (attempt 1).
3. accept-imask-unchanged: Renesas R01UH0456EJ0702 Rev. 7.02 section 19.4.1 note: "The interrupt mask bits (IMASK) in the status register (SR) are not changed by acceptance of an interrupt in this LSI." Also 19.2.2 and 19.2.3. MATCH.
4. bit3-vblank-in: KallistiOS asic.h lines 57-59 `ASIC_EVT_PVR_VBLANK_BEGIN 0x0003`, `ASIC_EVT_PVR_VBLANK_END 0x0004`, `ASIC_EVT_PVR_HBLANK_BEGIN 0x0005`; lines 36-39: two 8-bit integers, top is the register 0xa05f6900+4*regnum, bottom is the bit index. Register 0, bit 3 = begin (vblank-in), bit 4 = end (vblank-out); begin=in and end=out is the reviewer's reading of the names. NetBSD and Comstedt give nothing. MATCH on bit and event.

## Answers (attempt 2, latch row only, owner-approved second reviewer on the row's cited emulator keys)

Reviewer conclusion: all three sources set the status bit regardless of the mask and keep it until software writes 1 (inferred from code; none states it as hardware fact; line numbers from a summarising fetch and approximate).
- M (dc.cpp 7fda042a): event handlers OR the bit in with no mask test (about L100, L120, L137, L202, L212: `dc_sysctrl_regs[SB_ISTNRM] |= ...`); masks only applied when computing the CPU level (about L276-292: `regs[SB_ISTNRM] & regs[SB_IML6NRM]`); clear at about L358-359 `regs[SB_ISTNRM] = old & ~(data | 0xc0000000)`.
- F (holly_intc.cpp 12a7f18b): asic_RaiseInterrupt sets `SB_ISTNRM |= mask` (about L48); masks only in asic_RL6/4/2Pending (about L13); Write_SB_ISTNRM comment "writing a 1 clears the interrupt" with `SB_ISTNRM &= ~data`.
- X (asic.c b3575f0a): asic_event sets the PIRQ bit before any mask test; mask write re-evaluates lines so a latched masked event is delivered on unmask; clear via PIRQ0 write masked with 0x3FFFFFFF. One uncertainty about the |= on an MMIO_READ macro.
Caveat: emulator behaviour, not confirmed silicon. MATCH (community, shared lineage B).

## Result

Four rows, independence fresh-context-subagent, all four match (row 2 on the second attempt).
