# Phase 23: planner source observations

**Read:** 2026-12-05 at commit 367520f, while planning. Specialist research is already folded into
23-CONTEXT.md and research/V07-*.md; this note records only what the planner checked in the
repository and what changes the plans. Labels: [OBS] read in source this session, [INF] inferred,
[UNK] unknown. Line numbers are at 367520f and move as plans land; plans cite function names first.

## 1. Observed stop reason per access (input to the stop table, plan 23-01)

Guest data accesses resolve through `guest_resolve` -> `resolve_memory(..., allow_pvr=1, allow_system=1)`
(src/db_cpu.c 20-27). [OBS]

| Access in the video profile | Path | Observed stop |
|---|---|---|
| Value refused by `holly_write` (mask bit outside 3 and 4, STATUS write, different LOAD or VBLANK_INT while running, stray bits outside 9..0 and 25..16, a LOAD line above vcount) | `write_bus` DB_MEMORY_HOLLY arm sets `*fault = DB_STOP_UNSUPPORTED_OPCODE` (src/dreamblast.c 835-839); the store arms copy `fault` into the result (src/db_cpu.c 137-141 and 1111-1117) | DB_STOP_UNSUPPORTED_OPCODE, fault_address = the register |
| Any word that is not one of the nine Holly words: SPG_HBLANK_INT 0xA05F80C8, the six EXT/ERR mask words 0xA05F6914/18/24/28/34/38, SOF2 0xA05F8054, border 0xA05F8040, SPG_CONTROL 0xA05F80D0, the VRAM alias 0xA4000000 | `resolve_memory` returns DB_MEMORY_INVALID (none of the scene windows, `pvr_register` only knows 0x44/0x48/0x50/0x5C) | stores DB_STOP_STORE_FAULT, loads DB_STOP_LOAD_FAULT (src/db_cpu.c 1103-1109, 1128-1134; `store_access`/`load_access` 112-143) |
| A 1- or 2-byte access to a Holly word | the Holly branch needs `length == 4U && width == 4U` (src/dreamblast.c 146) so it resolves INVALID | STORE_FAULT / LOAD_FAULT |
| An unaligned 4-byte access | the CPU tests `(address & (width - 1U)) != 0U` before the bus | STORE_FAULT / LOAD_FAULT |
| ISTEXT or ISTERR write | `holly_write` refuses nothing for index 1 and 2 and changes nothing | accepted and ignored; reads return 0 (`holly_read`) |
| ISTNRM write with bits other than 3 and 4 | `h->ist &= ~value`; only bits 3 and 4 can be set | accepted, no effect beyond bits 3 and 4 |
| Host `db_read_memory` of a Holly word | resolves with allow_system 0, and line 381 also refuses DB_MEMORY_HOLLY | DB_INVALID_ARGUMENT, buffer unchanged |
| The same Holly store in the scene, program or diagnostic profile | the Holly branch needs `machine->video != 0U` | STORE_FAULT |

Value refusals and address refusals already use different codes; CONTEXT says keep them distinct.

## 2. New Core refusals and how they land [OBS + INF]

- `spg_accept` (src/db_holly.c 69-75) accepts any vcount. The "one declared progressive 640x480 class" is
  pinned here as vcount 524 (the VGA value in rows guest-load-vga and load-field-vcount-high). hcount stays
  free: the 859-column schedule case needs hcount 858, and hcount only sets the declared line length.
  A PAL VBLANK_INT value (a line above 524) is accepted at its own store and refused at the later SPG_LOAD
  store by the existing line-above-vcount rule, so no separate VBLANK_INT store refusal is added and the Phase 22 negative row keeps
  its stop index. One added condition.
- Refusing SPG_LOAD while FB_R_CTRL bit 23 is clear needs `machine->pvr_fb_cfg_1` inside `holly_write` (it
  already receives the machine). One or two lines.
- Planner addition, recorded as discretion under "mid-frame retiming": once the SPG runs, an FB_R_CTRL write
  that changes bit 23 would silently change the clock the schedule assumes. Refuse it in the `write_bus` PVR
  arm (value refusal, DB_STOP_UNSUPPORTED_OPCODE, before `++source_revision`). About three lines. No retiming
  code is added.

**Ripple [OBS]:** of the Holly guest arrays in tests/test_holly_state.c, only `suite_main_words` (the tracer and
counting guest) and `suite_bits_words` store FB_R_CTRL, both with value 5 (bit 23 clear). Every other array
that programs SPG_LOAD (ack, neg, l1, l2, l3, bl, prio, sched, stat, lines; the executor confirms by grep for
`data:spg-load-address` without `data:fb-r-ctrl`) never stores FB_R_CTRL. The bit 23 refusal therefore breaks
about ten guests unless they are migrated first (plan 23-02). Cheapest shape that keeps every existing
instruction word and PC-relative displacement:
- the two guests that already store FB_R_CTRL change only the data halfword `0x0000 -> 0x0080` (value
  0x00800005); no retired count moves;
- the other guests get a four-instruction clock prologue placed by the loader at the entry (two PC-relative
  long loads of 0xA05F8044 and 0x00800005 from two longs held in the zero gap at a fixed word, one long store,
  one nop: 8 bytes), and the guest array follows at entry + 8. Because 8 is a multiple of 4 every PC-relative
  long displacement inside the guest is unchanged; every absolute retired count of those guests moves by +4
  and every guest PC by +8 bytes. Patches stay indexed into the guest array.

## 3. Mutant equivalence found while planning [OBS]

- Swapping `tmu_fire` and `holly_fire` in the Holly block of `db_run` (src/db_cpu.c 658-659) is an
  equivalent mutant: `tmu_fire` touches only TMU fields and `tmu_wake`, `holly_fire` only `machine->holly`,
  and level selection runs after both. The killable mutant for the TMU-before-SPG order is dropping the
  `tmu_fire` call inside the Holly block: at a shared boundary with TMU0 at a higher level the Holly level
  is then compared against a TMU candidate of 0 and Holly enters first. Only the TMU-higher coincidence
  case separates it (equal and Holly-higher cases enter Holly first either way).
- Removing the DB_MEMORY_HOLLY refusal in `db_read_memory` is equivalent: the host path resolves with
  allow_system 0 and never receives DB_MEMORY_HOLLY.
- The `d / 200U * 27U + d % 200U * 27U / 200U` split in `spg_line` against `d * 27U / 200U` differs only on
  64-bit overflow, which no test reaches (CONTEXT already excludes it).

## 4. The 859-column case [OBS arithmetic, model API at tools/spg_model.py `event_offset`]

`event_offset(c, hcount, vcount, line, frame)` takes hcount, so the model computes 859-column events directly.
With 858 columns, 200 * 858 = 15 mod 27, so 200 * p mod 27 is a multiple of 3 for every event pixel and
`+26` versus `+25` never differs. With 859 columns 200 * 859 = 26 = -1 mod 27, so line 26 gives remainder 1:
p = 26 * 859 = 22,334; 200p = 4,466,800 = 27 * 165,437 + 1; ceiling 165,438, the `+25` form gives 165,437.
A status-style straight-line read at d = 165,437 then sees ISTNRM 0 (ceiling) or 0x10 (mutant); at
d = 165,438 both see 0x10. The STATUS line at those reads is 25 and 26. Pair (out 26, in 260) with LOAD
vcount 524 and hcount 858 (value 0x020C035A) keeps in != out and passes the progressive-class rule.

## 5. Scan-out facts [OBS]

- `db_copy_framebuffer` (src/dreamblast.c 411-432) accepts exactly FB_R_CTRL 5, FB_W_CTRL 9, FB_R_SIZE
  0x0013BC9F, SOF1 aligned and in VRAM; the video profile has `scene = 1`, so today the migrated tracer value
  0x00800005 would be refused there. The video-profile check must mask bit 23 (plan 23-04, before the scan-out
  drop rule can matter, so the compiled guest's 320x240 frame never depends on the VGA row).
- 0x0013BC9F = modulus 1 << 20 | (240 - 1) << 10 | (320 * 2 / 4 - 1). The same formula for 640 x 480 at 2
  bytes gives 1 << 20 | 479 << 10 | 319 = 0x00177D3F, which equals the FB_R_SIZE the public-domain video
  example writes (register-write log: FB_R_CTRL 0x00800001, FB_R_SIZE 0x00177D3F, SOF1 0, SOF2 0x500,
  SPG_CONTROL 0x100, no FB_W_CTRL store). FB_R_CTRL 0x00800001 has bit 23 set and format bits 3:2 = 0.
  FB_W_CTRL for the 640 x 480 row has no source in the repository: declared.
- Revision-6 and format-1 pins [OBS, `git grep`]: include/dreamblast/dreamblast.h; tests/test_api.c:135;
  tests/consumer/main.c:5; tests/host-consumer/scene_contract.c:12,116,231 and its CMakeLists.txt:13;
  tests/fixtures/sh4/float_pins.json `api` (revision and header digest); docs/verification.md public bound
  sentence (checked by tests/test_core_bound.py); README.md:103,173; docs/compiled-guest.md:406; fresh-run
  record checkers tools/check_host.py (665, 882, 1104, 1427, 1470, 1507, 1712) and
  tools/check_interactive_host.py (173, 666) with their tests (test_host_check.py, test_interactive_host.py,
  test_paced_host.py, test_scene_qualification.py, test_compiled_qualification.py, test_harness.py,
  test_measure.py, test_throughput.py); historical records in docs/measurement.json stay as measured.
  DB_PIXEL_FORMAT_RGB565_LE users: tests/consumer/{compiled,float,interactive,paced}.c,
  tests/host-consumer/scene_contract.c, tests/test_scene_framebuffer.c, tools/macos/SceneHost.m.

## 6. Timer facts for the compiled guest [OBS]

`tmu_ticks` = {16, 64, 256} retired per count for TPSC 0..2 (src/dreamblast.c 36). `tmu_write` accepts any
TCOR0 and TCNT0 word, TCR0 only with bits UNF, UNIE, TPSC and TPSC <= 2, TSTR 0 or 1. INTEVT and TCNT0 are
4-byte system registers readable by the guest in the scene and video profiles. Whether the cross-check's
reload (TCOR0 = TCNT0 = 0xFFFFFFFF, UNIE clear, plus a short reload at underflow) behaves as the timer
literals say in the video profile is [UNK] until plan 23-10 task 1 runs it.

Frame time as implemented: event pixels advance by exactly 525 * 858 = 450,450 per frame and each event is
the anchor plus the ceiling of pixels * 200 / 27, so consecutive vblank-in events are 3,336,666 or 3,336,667
retired apart and three frames are exactly 10,010,000; an entry can wait one more count behind a delay slot.

## 7. Inventory now [OBS]

66 required suites: 49 portable, 17 local-toolchain (tests/required-suites.json; docs/verification.md line
557). The phase adds holly_state_probe and holly_mutation_lane (portable) and video_guest_admission,
video_guest_contract and holly_encoding_crosscheck (local-toolchain): 71 suites, 51 portable, 20 local.
