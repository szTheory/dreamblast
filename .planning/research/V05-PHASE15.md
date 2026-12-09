# v0.5 Phase 15 "Third-Party Judge": upstream game plan

**Checked:** 2026-12-01. Research input only; nothing here is decided. [OBS] read or measured, [INF] inferred, [UNK] unknown.
Corpus facts and defects come from [NEXT5-DIFFERENTIAL-CPU](NEXT5-DIFFERENTIAL-CPU.md); not re-measured.
New checks used scratch builds, pinned source reads and a blobless corpus listing; no vector data fetched, no downloaded code run.

## Read first: three findings
- [OBS] Retained guest manifests hash `tools/compiled_artifact.py`, `compiled_guest.py`, `interactive_guest.py`, `paced_guest.py` and `sh4-toolchain.json`. Three of those hold hard-coded Core source lists. Editing them forces a guest rebuild, which overwrites `build-phase9|10|14/guest` in place.
- [OBS] `tests/.DS_Store` and `tools/.DS_Store` are in the verification identity. Today's source manifest (101 files) differs from frozen v0.4 (99) only by those two. Finder activity can stale or fail a check.
- [OBS] A scratch sweep of all 65,536 words, both profiles: 48 disjoint (mask, match) rows describe the current decoder exactly (scene 30,018 words, diagnostic 14,865 words and 15 forms). At corpus head `48975cb1`, all 48 rows equal one file-name pattern each; the 167 integer patterns do not overlap.

## Evidence this phase would destroy (copy first)
| What | How it is lost | Status [OBS] |
|---|---|---|
| Guest manifests, sha `a19c7abc` (9), `56bfb6cc` (10), `cb0b75dc` (14), plus `guest/` products | Rebuild after any recipe-file edit | Not archived; v0.4 `check.json` and `qualification.json` cite them |
| `build-p14*/evidence/ctest.xml` (`6387c6b9`, `9f5ae05d`) | Reusing those build directories | Not in `v0.4-EVIDENCE`; no home paths found in them |
| `consumer-*.json`, `*-controls.json`, `*-positive.json` in `build-phase9|10|14`, `package-controls.json`, `controls/no-tick.bin`, older same-config `build-phase9/consumers/package-*` | Every full-tier check | Per-configuration control copies remain in `build-p14*/evidence`; the live records and consumer files have no confirmed copy |
| `build-phase14/native/runs/` `60f737e2...` and `913321fa...` | Any paced native verify prunes runs older than 600 s | Records and reports archived and identical; bundles and SDK are not. Run no native lane in Phase 15 |

Cheapest action: copy those paths to a new ignored `build-keep-v04/` (or commit the small files), record digests, use a new `DREAMBLAST_BUILD_DIR`. Never run `compiled_guest.py bootstrap`.

## 1. File boundaries
**Recommend:** keep `src/dreamblast.c` (lifecycle API, memory map, bus, PVR/Maple/AICA/TMU, observers); new `src/db_cpu.c` (`db_run`, decode, SR/bank, exception entry, all semantics, CPU-only constants such as `DB_VECTOR_INTERRUPT`); new `src/db_internal.h` (struct, bus type, shared SR bits, a narrow interface: fetch/read/write, fault classification, TMU fire/request, decode init).
- Alternatives: also split devices or bus (more anchors move, no requirement); rename to `db_machine.c` (breaks the dormant record's `core_source` and historical citations for nothing).
- Footguns: add the header to CMake identity inputs, or CPU-struct edits leave identity unchanged. The three same-source tests (`test_audio_counter`, `test_system_probe`, `test_timer_probe`) must include both `.c` files; duplicate static names fail there. Fault classification stays scene-gated and is also used for alignment faults. Private header stays uninstalled.
- Early check: change one byte in each `src/` file on a temp copy and require a new build identity (keep as a control).

## 2. Dispatch
**Recommend:** one `static const` row table, one line per form `{mask, match, profile bits, slot-illegal bit, op}`; `db_create` expands it into a per-instance `uint8_t decode[65536]` filtered by profile (subset enumeration, about 10 lines); `db_run` indexes it and runs one `switch (op)`.
- Alternatives: nested switch on top nibble (fewest bytes, but masks become implicit, gating and slot rules repeat, mask mutants lose their anchor); per-nibble linear scan (no init, but 40+ compares in family 4 after Phase 17); function-pointer per form (line cost). Computed goto is not C17.
- Keep order: fetch check, TMU fire/accept, decode, slot-illegal, execute, commit. A fetch fault must still precede `tmu_fire`. A row absent from a profile yields UNSUPPORTED, never ILLEGAL_SLOT. Refusals return before mutation (LDC.L SR reads, then refuses).
- Keep arm statements and names (`n`, `amount`, `control`) verbatim. Profile bits must have room for a Phase 16/17 profile. Assert at most 255 rows and disjoint rows over all words.
- 64 KiB per instance grows `sizeof(db_machine)`, which probes copy on the stack [INF] harmless. A later row can shadow a widened-mask mutant (Phase 17).
- Early check: old-versus-new sweep, all words x both profiles x slot/non-slot x register seeds (RAM, RAM end, VRAM, each MMIO window, P4, unaligned, unmapped, SR.MD), comparing stop, fault address, registers and memory digest, plus PC at the RAM end. Expect zero differences. Phase 14 verification used the same technique [OBS].

## 3. Test-only memory seam
**Recommend:** NEXT5's seam: `const db_bus *bus` (NULL by default) in the private struct with `fetch`, `read(width)`, `write(width)`; widths 1, 2, 4 only. The harness links the real `dreamblast_core` archive and includes `db_internal.h`, so the judged object is the shipped one.
- Alternatives: link-time substitution of the bus (nothing in production, but needs the split first and a separate object link); compile-time macro (judges a different binary; reject); include the `.c` (acceptable only for the first spike).
- Footguns: alignment and privilege stay above the bus; RAM-only fetch and RAM/map checks go below it, because vector addresses are arbitrary. PC-relative literals must go through `read` (the lane must see them) while keeping the default fault behaviour and 64-bit overflow check. Define whether store values arrive width-masked. Per vector set private fields (`loaded`, `retired`, TMU wake, bank, pending branch); never `db_load` (26 MiB clear). Compare every record field; unmodelled registers must be unchanged or fail.
- Early check (riskiest assumption): seam on the unsplit Core, run the 48 files by hand. [UNK] corpus SR reserved bits, any Core stop on admitted vectors, literal address overflow.

## 4. Vector lane
**Recommend:**
- `tools/vectors.py fetch|verify|judge`; `scripts/check-vectors.sh` runs all three. Network only in `fetch`; CTest never fetches. Per-file HTTPS at the pinned commit into ignored `build-vectors/`, read capped at 394,001 bytes, hash checked before atomic rename.
- Committed: `tests/fixtures/sh4/vector_manifest.json` (167 names, sizes, hashes; build once and check the 233-file combined digest in NEXT5) and `vector_ledger.json` (rules with manual citations, per file total/admitted/excluded-by-rule, unjudged list).
- C reader and comparator (size and magic checked, ordered access list, `opcodes[4]` elsewhere, 4 instructions). Failures print file, index, field; values only on request, so none reach committed logs.
- Exclusions are first-match predicates over opcode and initial state, written before the first run, never over the Core's result. Candidate slugs: `trapa-no-entry`, `rte-slot-old-bank`, `enters-user-mode`, `privileged-in-user`, `unaligned-data`, `self-branch`. Per vector, so LDC SR files are partly admitted. A new disagreement stops for a decision. Count drift, zero-use rule, unknown rule, or admitted+excluded != 500 fails.
- Coverage: every decoded word of the 65,536 belongs to exactly one manifest pattern or the unjudged list; each pattern is wholly decoded and judged, or wholly refused. This forces new forms to be enrolled.
- CTest: `vector_contract` (portable; synthetic project-authored records: wrong register, missing access, extra access, truncated, altered, missing, drift, unused rule) and `integer_vectors` (`local_toolchain` array, full tier). Missing corpus exits non-zero `missing_corpus`; no skip code; portable never claims judgement. Pin both PASS lines and control lines in the ledger.
- Registration touches CMake, `required-suites.json`, three sets in `test_scene_qualification.py`, the inventory sentence, ledger and pin.
- Alternatives: new third tier (policy schema 3, many contracts); lane outside CTest (gets forgotten); tarball fetch (needs safe extraction).
- Footguns: removing an expected read leaves no value, so access reasons must outrank register reasons; the public scan rejects ID-like rule names; upstream deletion leaves only the local copy [UNK risk].
- The lane also runs the three reject controls on an in-memory copy of one admitted record, so criterion 3 is seen on real data; nothing derived is written out.
- Early check: fetch three files, verify, parse, and run one non-memory and one load form.

## 5. One-Core-file assumptions and re-anchoring
| Place [OBS] | Change |
|---|---|
| `CMakeLists.txt` library, `_db_identity_inputs`, `--core` on two mutation lanes | One list variable; pass all Core files |
| `CORE_SOURCES` in `paced_guest.py`, `interactive_guest.py`; inline list in `compiled_artifact.py`; `tests/test_package.py`; `CORE_INPUTS` in `check_host.py`, `check_interactive_host.py` (`check_paced_host.py` derives) | One helper in `verification.py` (sorted `src/`, header, CMake files), plus a control that it equals CMake's list. Recipe edits once, then one guest rebuild |
| `test_timer_metadata.py`, `test_paced_metadata.py` `make_tree`, `compile_and_run`, `observer_refusal`, flip control | Copy all Core files; mutation gains a file field; anchor exactly once across all files |
| Three tests that include the `.c` | See item 1 |
| `docs/verification.md` commands | Prose update |
| Leave alone: `f7c0729 src/dreamblast.c` citations, red-run commands, dormant `captured_with` | Historical provenance |

**Mutants:** paced 25 all land in the CPU; only four need new text (two widened masks, two removed gates, now row edits: `0xfd00`, `0xf00d`, profile bits). Timer 10 divide between files; two `tmu_refresh` self-control matches must stay two.
- Alternative: leave recipe lists naming one file and rely on build identity (keeps guest evidence, but leaves a silent hole in the consumer-record guard). Not recommended.
- Early check: before the split, save each mutant's `MUTANT id killed by group g` line (pin them, item 6) and its first `FAIL` line in scratch; compare after.

## 6. Ledger pin (do first)
**Recommend:** SHA-256 of the raw ledger bytes plus entry count in `verification.py`, as an appended history `(sha, count, reason)` whose last element is enforced by `check.py` before use and by `evidence_contract`. First entry `c2c5030e...6e9d`, 42 entries (equals the v0.4 record [OBS]); second adds the 35 MUTANT lines before any Core edit.
- Alternatives: per-entry digests (better diagnostics, more lines); separate pin file (same protection); count only (misses edits).
- Footguns: new pin controls change `evidence_contract`'s own ledger line; ledger covers 12 suites [OBS] (STATE says 11) and the pin does not widen that.
- Early check: delete one entry and change one character; both refused by `check.py` with a pin reason.

## 7. Prose out of the source identity
**Recommend:** drop `README.md` and `docs/verification.md` from `verification_source_paths`, ignore `.DS_Store`, keep workflows. Evidence acceptance (`measure.validate_check`, `qualify_paced.py`, native canonical validator) re-runs `test_evidence_contract.py --group public` on current text and refuses by name.
- Alternative: hash prose separately as advisory data (more machinery). Footguns: `check.py` before/after comparison no longer sees doc edits mid-run; the tier contract's synthetic root must supply the new call; phrase checks cannot catch new overclaims.
- Early check, in `measurement_contract`: prose edit and `.DS_Store` stay current; one edit each to src, tests, tools, CMake, fixture/manifest is stale; prose with an injected identifier is refused.

## 8. Throughput baseline
**Recommend:** small `tools/throughput.c` plus runner, committed before dispatch; old benchmark unchanged. Workloads: existing BRA/NOP (diagnostic); admitted 484-byte interactive guest, neutral input (scene, mixed ALU/memory/Maple); a short scene loop of late-chain system forms. Release, sanitizers off, same compiler and machine, at least 500M instructions per sample (about 2 s), 9 interleaved samples, median and range, load and identity recorded in the phase directory.
- Alternatives: reuse `measure.py` (1M instructions, startup-dominated); paced guest only (needs local toolchain).
- Footguns: months of host drift. At Phase 18 rebuild the baseline commit and run A/B interleaved; stored numbers are reference only. A table can slow the trivial loop.
- [OBS] viability only, not the baseline: the interactive guest ran 600M instructions with no stop in 2.7 s (one run, scratch `-O3` build, shared machine).
- Early check: two runs agree within a stated spread.

## 9. Sega developer-document link audit
Public [OBS]:
- **L1** [Maple spec] `segaretro.org/images/0/0e/01_sdhwr100e.pdf`, `docs/verification.md:77`. Request words, response header, function bytes, button bits and mask, active-low, trigger order, centre 128: also in pinned [KOS](https://github.com/KallistiOS/KallistiOS/tree/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast) (`maple.h`, `maple_queue.c`, `maple_utils.c`, `controller.c`, `controller.h`). Unused axes `80 80`: not established by KOS or [mc.pp.se](https://mc.pp.se/dc/controller.html); re-source to [Flycast](https://github.com/flyinghead/flycast/blob/12a7f18b81c0c7dc2e52c29b6615c7fe0d496ee5/core/hw/maple/maple_devs.cpp).
- **L2** Yamaha AICA manual on `manuals.plus`, `README.md:165`, `docs/verification.md:114`, `interactive.json:61`, `test_interactive_fixture.py:115`. KOS `aica.c` covers key-on, loop, addresses, pitch, AR, RR, send/pan, Q=4, master volume. KRS=F: Flycast and [MAME](https://github.com/mamedev/mame/blob/7fda042a7c8424fcbce57d070d0c844e65e0635e/src/devices/sound/aica.cpp). Filter-through (Q=4, FLV `1FFF`), even SA, half-open end: [Flycast `sgc_if.cpp`](https://github.com/flyinghead/flycast/blob/12a7f18b81c0c7dc2e52c29b6615c7fe0d496ee5/core/hw/aica/sgc_if.cpp) (MAME too for the end). Manual-only: TL at `+0x20`; it is only a second must-be-zero refusal, so restate and label the gap. DL=0 is a guest choice.
Planning notes only [OBS]: Dev.Box architecture (guest buffer addresses are free RAM choices), hardware outline and SH4 limit note (clock figures not found in code or public docs; timer ratio is declared synthetic), Holly interrupt note, Holly TA/CORE, `AICA_E.pdf`, documentation index. No public value found resting on them.
**Recommend:** replace L1 publicly; treat L2 as in scope and replace it too; label replacements community-grade (Flycast sound code credits Corlett work, whose notes cite the official spec, so not independent) and pin MAME instead of `master`. List planning links in an audit record and leave history.
- Alternative: keep links as secondary beside new sources. Footgun: editing `interactive.json` changes the pinned `REVIEWED_MANIFEST_SHA256`. Documents were not opened here; dependence is judged from repo records and replacement sources.
- Early check: `git grep -nE 'segaretro|manuals\.plus'` gives the closed inventory (9 distinct URLs).

## 10. Order, plans, lines
1. **15-01** preconditions: archive copies, ledger pin and MUTANT lines, baseline. No Core edit.
2. **15-02** riskiest: private header plus seam on the unsplit Core, manifest, fetch, reader, comparator, run 48 files. **Stop gate.** No recipe edits yet, so no rebuild if it stops. Re-size if over one executor.
3. **15-03** lane contract: pinned counts, controls, CTest and tiers, missing-corpus, ledger update.
4. **15-04** CPU split, table, sweep, re-anchor, derived source list, one guest rebuild, serial Release then sanitizer, lane again.
5. **15-05** prose identity, link audit, docs, line count.

[INF] Five plans. The roadmap puts the seam in "the first plan" after the two cheap steps; folding 15-01 into 15-02 gives four and matches that wording only if it fits one executor. Core growth: header and split 60-90, seam 40-60, table 40-80: **+140 to +230**, about 1,460-1,550 of 2,517. NEXT5's 700-900 for seam plus 119 forms then fits with little spare after Phase 16; set +250 as a Phase 15 warning line. Tests and tools [INF] +1,000 to +1,500.

## Adversarial pass
- Judging before splitting moves seam code twice; kept because it tests the stop condition cheapest. If the spike is trivial, split-first would also have been fine.
- The per-instance table may be premature: if the baseline shows a loss, a switch is the fallback; mutant re-anchoring would then differ.
- A sweep proves equivalence only for chosen seeds; mutants, dormant record and lane are the other nets.
- The runtime bus is a test hook in production and couples the harness to private layout.
- 15-02 may still be too large (the Phase 9 lesson): cut it at "seam plus a hand run on three files" before hardening the reader.
- Three recommendations (derived source list, `.DS_Store` exclusion, public re-check on acceptance) widen tooling edits; none needs a Core line.
- Rules derived from NEXT5's reference model can encode its mistakes; each needs a manual citation independent of that model. Agreement is never hardware accuracy.
- Pins are tripwires: one commit can change pin and ledger. Review is the real gate.
- Removing prose from identity weakens claim-to-artifact binding; closeout review must read the final text.
- Community re-sourcing may satisfy the wording of the requirement without adding independence.

## Discuss-phase must confirm
1. Two `.c` plus private header; runtime bus pointer (not link seam).
2. Row table with per-instance index.
3. Archive location, then one guest rebuild with the retained toolchain.
4. Per-vector exclusion rules, slug list and precedence; pin all 167 files now.
5. Lane placement: full tier local suite plus portable contract; fetch only in the explicit command.
6. Ledger pin form and MUTANT lines joining the ledger.
7. Prose set (two files and `.DS_Store`) and which acceptance paths re-check text.
8. Baseline workloads, record location, A/B re-run at close.
9. Does the Yamaha manual count as a Sega developer document; is community-grade replacement acceptable; keep or remove planning links.
10. Five-plan shape and Phase 15 line warning.
