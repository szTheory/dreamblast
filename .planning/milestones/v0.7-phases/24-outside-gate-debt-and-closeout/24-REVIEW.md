---
phase: 24-outside-gate-debt-and-closeout
reviewed: 2026-12-05T00:00:00Z
depth: deep
base: 0eae4d0
head: 7e52f542f09bc5203665c98755778aa9824745aa
files_reviewed: 26
files_reviewed_list:
  - src/db_cpu.c
  - src/db_internal.h
  - src/dreamblast.c
  - tools/outside_video.py
  - tools/outside_video_model.py
  - tools/outside_video_run.c
  - tools/verification.py
  - tests/test_core_bound.py
  - tests/test_evidence_contract.py
  - tests/test_holly_metadata.py
  - tests/test_holly_mutation_lane.py
  - tests/test_holly_state.c
  - tests/test_outside_video.py
  - tests/test_scene_qualification.py
  - tests/fixtures/sh4/holly_mutants.json
  - tests/fixtures/sh4/outside_video.json
  - tests/fixtures/sh4/outside_video_glyphs.json
  - tests/fixtures/sh4/outside_video_literals.json
  - tests/required-controls.json
  - tests/required-suites.json
  - CMakeLists.txt
  - README.md
  - docs/verification.md
  - include/dreamblast/dreamblast.h
  - tools/outside_program.py
  - tests/serial_capture.c
findings:
  critical: 0
  warning: 8
  info: 6
  total: 14
  necessity: 0
status: issues_found
---

# Phase 24: Code Review Report

**Reviewed:** 2026-12-05
**Depth:** deep
**Files Reviewed:** 26 (the 23 product files in the review scope, plus the header, `tools/outside_program.py` and `tests/serial_capture.c` read to trace calls)
**Status:** issues_found

## Summary

Scope: the 11 product commits in `0eae4d0..7e52f54`, excluding `.planning`. The Core change (618f5d4) and every caller of the bus functions it changes were traced through `db_cpu.c` (`load_access`, `store_access`, `execute_fmov`, `guest_literal`, the older load and store arms, and fetch) and `dreamblast.c` (`resolve_memory`, `read_bus`, `write_bus`, `initialize`, `db_read_memory`, create, load and reset).

Checked and confirmed:

- **API revision 7 is unchanged.** `git diff 0eae4d0 -- include` is empty.
- **The Core holds 3,003 lines:** 2,827 in `src` plus 176 in `include`. The diff adds 55 lines and removes 8, so the Core grew by 47.
- **The scene and program profiles are unaffected.** Every new path depends on `machine->video`, and the serial lookup is guarded by `machine->program`.
- **Sequence lookups stay in bounds.** The cursor test runs before `seq_words[pvr_index]` is indexed, and the index is always 0 to 7.
- **Reset clears the new state.** `initialize()` sets `cable` and `seq` to 0 on create, load and reset. Each instance has its own decode table and cursor.
- **Host reads cannot reach the new registers.** `db_read_memory` passes `allow_system=0`, so the cable and sequence kinds are never returned to it.
- **The three Phase 23 refusal rows still refuse with `STORE_FAULT`** (`sof2-store`, `border-store`, `spg-control-store`, at `test_holly_state.c:1074-1076`). The refusal now comes from the cursor test in `write_bus` instead of the address lookup.
- **The 22 listed program rows** each match one `DB_ROW_PROGRAM` row. None overlaps the opcode space of a scene row.
- **The outside group passes under sanitizers.** I built `test_holly_state.c` with the current Core under `-fsanitize=address,undefined -fno-sanitize-recover=all` and ran `--group outside`: `GROUP outside pass checks=879`, which matches the public count. The suite still has 22 groups.
- **The mutants are well formed.** All 13 outside mutant anchors occur exactly once, and each mutant names a different case.
- **The control ledger pin matches.** SHA-256 of `tests/required-controls.json` equals the new pin `85d3ec2c...`.
- **The portable model suite passes** (`python3 -I tests/test_outside_video.py`), with 6 of 6 controls rejected.
- **Downloaded files stay out of git.** `/build*/` in `.gitignore` covers `build-outside-video/` and its `work/` outputs, and no downloaded or assembled file is tracked.
- **No private paths or planning ids** appear in the new public files.
- **Glyph rights.** The glyph file carries the original-art rights line, and the packer (`outside_video.py`) and the model are separate programs.

No BLOCKER was found. The main concern is that the video-profile change does more than its comments, tests and public text say. The uncached alias now also applies to data accesses made by the newer load and store forms (WR-01). The "no unlisted row admitted" property is tested for only one row (WR-02). The tooling and docs findings are about robustness and claims staying within the evidence.

Findings that need a src or include change (WR-01's Core option and WR-03's Core part) would reopen the freeze under the rules in 24-REVIEW-SCOPE.md. Each of them also has a fix that stays in tests or docs.

## Warnings

### WR-01: The video profile now applies the uncached alias to data accesses; this is undeclared, untested and inconsistent across load forms

**Files:** `src/db_internal.h:163-167` (alias_view), `src/db_cpu.c:114,128` (load_access and store_access), `src/db_cpu.c:283` (execute_fmov), `tests/test_holly_state.c` (the `alias-fetch` case), `README.md:167`, `docs/verification.md:98`

**Issue:** `alias_view` is also called on the data address by `load_access`, `store_access` and `execute_fmov`. These carry Phase 23 scene-profile forms in the video profile: MOV.L @Rm+, the LDC.L, STC.L, LDS.L and STS.L system forms, the FPU moves and TAS. Widening the alias to `machine->video` therefore changes how those existing rows behave in the video profile, not only fetch and PC-relative reads. The older MOV arms (`DB_OP_LOAD` and `DB_OP_STORE`, around `db_cpu.c:1110-1150`) do not alias, so one address now behaves two ways. Measured with a probe built against the current Core under ASan/UBSan, in the video profile with R1 = 0xAC010020:

- `mov.l @r1+,r2` retires and reads RAM (r2 = 0x11223344).
- `mov.l @r1,r2` stops with `LOAD_FAULT` at 0xAC010020.
- In the scene profile, both forms fault.

Before 618f5d4, the first form also faulted in the video profile. Three places describe the rule as narrower than this:

- The header comment says "Instruction fetch and PC-relative reads use it".
- The test comment says "fetch and a PC-relative read run the RAM view".
- The public alias row says "RAM view for instruction fetch and PC-relative reads only; register loads and stores are refused" (README:167, verification.md:98). In the program profile that row was already wrong before this phase, since `serial_capture.c:2288` tests indexed stores through the alias.

No case or mutant covers the data path in the video profile. 24-03-SUMMARY says the alias applies to "fetch and data views", so the behaviour may be intended, but it is not tested and the public text contradicts it.

**Failure scenario:** A video guest stores through STS.L or FMOV to 0xAC.... It changes RAM, while the same store through MOV.L @Rn faults. The public contract says both are refused.

**Fix:** Choose one rule and make it visible. Option A, test and docs only (no freeze reopen): add video cases for one aliased load and one aliased store through `load_access`/`store_access`, plus the older-arm fault, and a mutant that restricts data aliasing to the program profile. Correct the header comment, the test comment and the README and verification alias rows so they state the per-form rule. Option B, a Core change that reopens the freeze: limit the video profile to the fetch and literal views, for example by adding an `alias_view_fetch()` used only at `db_cpu.c:59,662`.

### WR-02: Only one unlisted program row is tested; nothing checks that the Core's 22-row list equals the recorded list

**Files:** `src/db_cpu.c:613-623` (video_rows), `tests/test_holly_state.c:3812` (unlisted-div0u), `tests/fixtures/sh4/outside_video_literals.json` (admitted-rows), `tests/test_outside_video.py:104`

**Issue:** The focus property is that no unlisted row is admitted. The admitted-alu and admitted-memory programs show that each listed form runs, so a missing entry fails. Only DIV0U is checked for refusal. If a 23rd pair were added to `video_rows` (for example DIV1, XOR or MULS.W, which the outside-gate record saw in the disassembly), every test and every mutant would still pass. The mutant `outside-rows-all-program` admits every row at once, which DIV0U catches, but no test detects a single extra row. No test compares `video_rows` with the `admitted-rows` literal either. The literal check at `test_outside_video.py:104` only tests `mask & match == match`.

**Failure scenario:** A later edit admits an unlisted row in the video profile without any test noticing.

**Fix (tests only):** Add a metadata check that parses `video_rows` out of `src/db_cpu.c` and asserts it equals the 22 `(mask, match)` pairs in `outside_video_literals.json`. Alternatively, add a C sweep that runs the `match` word of every program-only row in the video profile and expects `UNSUPPORTED_OPCODE` unless the row is listed.

### WR-03: read_bus falls through to raw memory for unhandled kinds, so the new SEQ entry in read_refused is a memory-safety guard, and it has no mutant

**Files:** `src/db_internal.h:171-173` (read_refused), `src/dreamblast.c:823-830` (read_bus default path), `src/dreamblast.c:873` (cable word store refusal), `tests/fixtures/sh4/holly_mutants.json`

**Issue:** `read_bus` handles PVR, MAPLE, AICA, SYSTEM, HOLLY, CABLE and SERIAL explicitly. Any other kind goes to the RAM, AICA sound or VRAM byte path with `base = DB_SCENE_VRAM_BASE`. For `DB_MEMORY_SEQ`, `address - base` (0xA05F8008 - 0xA5000000) wraps to about 4 GB. The only protection is `kind == DB_MEMORY_SEQ` in `read_refused`. If that term is dropped, a guest load from a sequence word reads out of bounds. The `sequence-load-of-a-word` case would catch it, but only as a sanitizer report or crash, and no mutant pins the term. The cable word store refusal (`if (pvr_index != 0) return 0;`) is also tested (`cable-word-store`) but has no mutant.

**Failure scenario:** A refactor of `read_refused`, or a new kind added later, turns into an out-of-bounds host read reachable from a guest load.

**Fix:** Test side, no freeze reopen: add mutants that drop `kind == DB_MEMORY_SEQ ||` from `read_refused` and drop the cable word refusal, killed by `sequence-load-of-a-word` and `cable-word-store`. Core side, at the next Core opening: make the byte path in `read_bus` reachable only for RAM, VRAM and AICA sound, and return 0 for any other kind.

### WR-04: The record's image and recipe pins are never enforced

**Files:** `tools/outside_video.py:143-182`, `tests/fixtures/sh4/outside_video.json` (`image.sha256`, `image.bytes`, `recipe.code_address`, `image_base`, `stub_address`, `font_address`), `tests/test_outside_video.py:70`

**Issue:** `build()` checks the reference relink against `recipe.reference_image_*`. It never compares the host image it writes against `image.sha256` or `image.bytes`, and never compares `code_address()` or the `VECTOR`, `STUB` and `FONT` constants against the recipe fields. The portable test only checks that `image.sha256` is 64 hex digits. These are pins that cannot fail: a changed packer or stub layout gets no image-identity signal, only the end-to-end VRAM digest. The current values are consistent: 0x8C0000E0 + 289*36 rounded up to 16 gives 0x8C002990, and the image is 11,052 bytes.

**Fix:** In `build()`, refuse with `host image differs from its pin` when `len(image) != rec['image']['bytes']` or `sha(image) != rec['image']['sha256']`. Assert `address == int(rec['recipe']['code_address'], 16)` and the three address constants. In `test_outside_video.py`, check the constants against the record, which needs no download.

### WR-05: Weaker input and path checks than the sibling tool, and the docstring overstates them

**Files:** `tools/outside_video.py:2-7` (docstring), `106-111` (place), `114-120` (action_install), `143-147` (build)

**Issue:**

1. `place()` uses `absolute(args.dest)` without the `safe_dest()` symlink and not-a-directory refusal that `outside_program.py:173` applies. Any `--dest`, including a tracked directory such as `tests/fixtures/...` or a symlink, receives the downloaded source and page, so `.gitignore` no longer protects them.
2. `action_install` and `build` call `read_bytes()` on local files without a byte cap and follow links. The docstring says downloaded bytes "are read under a byte cap" (true only for `fetch`), and the sibling uses `read_pinned` with a maximum size and no link following.
3. `install` without `--from` crashes with a `TypeError` traceback instead of `NOT RUN` (reproduced). Missing files give a `FileNotFoundError` traceback.
4. On a write error, `place()` leaves `.part-*` files behind.

**Fix:** Route `--dest` through `outside.safe_dest()` and refuse a destination inside a tracked path. Read `video.s` and `sw.html` with `outside.read_pinned(path, size, digest, label, cap)`, or at least with `SOURCE_CAP + 1` and `PAGE_CAP + 1` reads and `O_NOFOLLOW`. Make `--from` required for `install` (`parser.error`) and turn `OSError` into `Refusal`. Unlink the part file in a `finally` block.

### WR-06: Fixed work-file names in a shared destination make outside_video_run race between build directories

**Files:** `tools/outside_video.py:159-200`, `CMakeLists.txt` (the `DREAMBLAST_OUTSIDE_VIDEO` default and the `outside_video_run` test)

**Issue:** `DREAMBLAST_OUTSIDE_VIDEO` defaults to `<source>/build-outside-video` for every build directory. `build()` and `invoke()` write fixed names there: `work/video.o`, `ref.elf`, `code.bin`, `host.img`, `video.vram`, `video-reset.vram` and the others. `invoke()` unlinks the dump files and then the runner rewrites them. Release and sanitizer checks run in the background on this shared host (24-COST-RECORD), so two concurrent runs can delete or overwrite each other's objects, images or dumps. The result is a spurious digest mismatch or a hash taken from the other run's file. `outside_program.py:324` avoids this with a `TemporaryDirectory` per build. The test also has no `RUN_SERIAL`, though that does not help across separate ctest invocations anyway.

**Fix:** Build and run inside `tempfile.TemporaryDirectory(prefix='.build-', dir=dest / 'work')` per invocation, as the sibling does. Keep only the verified source in `dest`.

### WR-07: The video rules are called "declared" in public text but are not published there, and the published alias row now contradicts the code

**Files:** `README.md:213-220`, `docs/verification.md:1266-1273`, `README.md:158,167`, `docs/verification.md:89,98`

**Issue:** Both public texts say the run uses "declared cable-port, cache-control, PREF and register-sequence rules". Neither states those rules: the cable addresses 0xFF80002C (long, reads back the last value written, reset to 0) and 0xFF800030 (word, reads 0, stores refused), the eight ordered sequence words with their values and two conditions, CCR from the alias in the video profile, PREF's store-queue stop, the 22 admitted forms, the exit rule, or the alias scope (WR-01). They exist only in `tests/fixtures/sh4/outside_video_literals.json`, which neither text links. The existing register tables (README:158 and 167, verification.md:89 and 98) still read as program-profile rules, and their alias row conflicts with the code (WR-01).

**Fix (docs only):** Add a short video-profile rule table to `docs/verification.md` "Video part", or link `tests/fixtures/sh4/outside_video_literals.json` as the declared source. Correct the alias rows.

### WR-08: The sanitizer cost sentence presents the run total as the sum of the two tiers

**File:** `docs/verification.md:620-621`

**Issue:** "The 52 portable suites summed 165.710 seconds and the 21 local-toolchain suites summed 114.415 seconds, 283.374 seconds in total." The two sums give 280.125. The figure 283.374 is the whole-run total from 24-COST-RECORD, which also counts configure, build, inventory and evidence. A reader checking the arithmetic finds a public count that does not add up.

**Fix:** "... summed 114.415 seconds; the whole run, including configure, build, inventory and evidence, took 283.374 seconds."

## Info

### IN-01: The Linux sentence uses a definite article for a run that was unavailable

**Files:** `README.md:441-442`, `docs/verification.md:1287-1288`

**Issue:** "the Linux run covers the portable tier only" can be read as saying a Linux run exists for this state. 24-LINUX-RUN.md records run 1 as UNAVAILABLE (container_timeout). No pass is claimed, so the wording is not wrong, but it is imprecise.

**Fix:** "No Linux run is claimed for this state; a Linux run, when recorded, covers the portable tier only."

### IN-02: "Register writes are research observations, not tested claims" reads against the 30 tested sequence and cable cases

**File:** `docs/verification.md:1272`

**Issue:** The outside group does test the sequence and cable rules. The intended meaning is presumably that the hardware meaning of those writes is not claimed.

**Fix:** "...the hardware meaning of its register writes is a research observation; only the declared acceptance rules are tested."

### IN-03: The runner indexes stop_names without a bound

**File:** `tools/outside_video_run.c:16-18,62`

**Issue:** `stop_names[r->stop]` has 10 entries and no static check. A stop code added later would read out of bounds.

**Fix:** Add `_Static_assert(sizeof stop_names / sizeof stop_names[0] == DB_STOP_SERIAL_FULL + 1, ...)` or a bounds check that prints "unknown".

### IN-04: Small test and model looseness

**Files:** `tools/outside_video_model.py:43-44`, `tests/test_outside_video.py:147-152`, `tests/fixtures/sh4/outside_video.json` (`page.phrases`)

**Issue:**

- `screen[at:at + 2] = ...` grows the bytearray instead of failing when a glyph lands past the end. Today that only shows up as a changed digest.
- `main()` prints a hard-coded `groups=6` and discards the group return values.
- `page_check` uses `outside_program.PHRASES`, not the record's `page.phrases`. The values are identical today.
- The model-independence check only looks at imports and an `outside_video` substring. An indirect load would pass it.

**Fix:** Assert `at + 2 <= len(screen)`, derive the group count, check the record's phrases, and accept the independence check as a heuristic.

### IN-05: The video profile's unsupported string does not name the new declared rules

**File:** `src/dreamblast.c:290`

**Issue:** The program profile lists `declared-boot-state,declared-exit-sentinel,...`. The video profile now has declared cable, sequence and alias rules, and `db_get_profile` does not reflect them. This is a Core change, so it waits for the next opening.

### IN-06: video_rows entries are not validated against db_rows

**File:** `src/db_cpu.c:619-623`

**Issue:** A wrong pair in `video_rows` silently matches nothing. Today the admitted-alu and admitted-memory programs catch that, because every listed form is executed. A metadata check like the one in WR-02 would also cover it.

---

_Reviewed: 2026-12-05_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: deep_
