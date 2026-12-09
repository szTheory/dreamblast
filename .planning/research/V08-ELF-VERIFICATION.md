# v0.8 Bounded ELF32 loader: verification, rights and delivery lens

**Date:** 2026-12-09. Labels: [OBS] read in this repo this session, [INF] inferred or recommended, [BG] background
knowledge not re-verified, [UNK] unknown. Nothing here edits source or planning state; nothing was built or run.

## Evidence read

[OBS] `PROJECT.md` (v0.8; Core 3,003 of 3,500), `V07-VERIFICATION.md`, `V07-GAME-PLAN.md`, siblings
`V08-ELF-API-PLACEMENT.md` and `V08-ELF-SECURITY.md`, `tests/required-suites.json` (73 = 52 + 21),
`test_scene_qualification.py` (three hard-coded inventory sets, `len == 52`/`21`), `test_core_bound.py`,
`test_tier_contract.py` (`EXPECTED_CONTROLS = 31`), `test_evidence_contract.py` (docs inventory regex vs policy),
`mutation_lane.py` (plain `cc -O1`, no sanitizers, exact-once anchors), `test_holly_mutation_lane.py` (45 mutants,
4 workers), `required-controls.json`, `tools/verification.py` (`LEDGER_PINS` last `85d3ec2c…`, 631 entries;
`DREAMBLAST_TESTS_TIMEOUT_SECONDS` 180..900), `tools/linux_portable.py` (`CORE_LIMIT = 3150`;
`tracked_core_lines()` = `git ls-files src include`), `tools/compiled_artifact.py` (`RIGHTS`; `guest.elf` retained;
`objcopy -O binary`), `tools/outside_program.py`, `tools/qualify_compiled.py`, `docs/verification.md` (costs,
tiers, CI), `docs/compiled-guest.md`, `CMakeLists.txt` (73 `add_test`), `v0.7-MILESTONE-AUDIT.md`, and the
`v0.7-phases/24-*` freeze/qualification/cost/disposition/Linux records. No emulator, console or network was used.

## 0. Verdict

[INF] The loader is the project's first untrusted-input parser, and the gate is already near a limit. Three things
decide whether v0.8 qualifies or merely looks qualified: (a) the loader must be a separate counted tree with its
own stop, so moving parsing out of `src/` cannot read as Core savings; (b) the portable tier must carry the loader
with a fixture synthesized at test time, so no binary is committed and Linux gets loader coverage for free; (c) the
sanitizer tests-stage bound must be settled as a recorded plan decision before the first final run. Rights are easy:
every byte the loader eats is project-original or generated at test time. The one real toolchain ELF appears only in
the consumer lane, from ignored scratch.

## 1. Tiers and what a suite costs

[OBS] Schema 2: `required` is the union, `portable` and `local_toolchain` partition it exactly. The loader is pure C
with no machine, I/O or toolchain need, so it is portable; only the consumer that reads a toolchain-built ELF is
local. One new suite touches six places, each failing loudly if missed: `CMakeLists.txt` (`add_test` + `TIMEOUT`);
`required-suites.json` (required + one tier); `test_scene_qualification.py` (`expected`,
`expected_portable`/`expected_local`, the `len == 52/21` assertions, disjointness); `test_tier_contract.py` through
the ledger line `PASS: tier_contract portable=52 local_toolchain=21 … configure=portable:52 full:73`;
`required-controls.json` plus a new `LEDGER_PINS` element (digest, count, reason) in the same commit;
`docs/verification.md`'s inventory sentence, which `evidence_contract` compares with the policy file.

[INF] The cost is mechanical (~6 edits and a pin per suite). **Recommendation: five suites, 78 total (56 + 22).**

| Suite | Tier | Shape |
|---|---|---|
| `elf_loader_state` | portable | C, 36 rows (26 refusal, 10 positive) plus 3 sweeps; links `dreamblast::elf` and `dreamblast_core` |
| `elf_loader_provenance` | portable | Python: reason table, row/mutant inventory, fixture-builder constants, rights record, no-committed-binary scan |
| `elf_loader_bound` | portable | Python: the second line-count check with `--record`/`--live` stages |
| `elf_mutation_lane` | portable | Python: 14 mutants over `loader/` only |
| `elf_consumer_contract` | local | installed + relocated consumer; malformed-file control |

[INF] Do not link the loader into `holly_state` or another Core suite; `elf_loader_state` is the only place its
reasons are judged, and every other suite would just pay compile time.

## 2. The loader's own visible bound

[OBS] `test_core_bound.py` measures `git ls-files src include` through `linux_portable.py:tracked_core_lines()` and
compares two copied limits with the owned `CORE_LIMIT`. `loader/` is outside both, so the Core number cannot move —
which is exactly the risk.

[INF] **Recommendation:** `tests/test_loader_bound.py`, same shape: tracked lines under `loader/` (header and
source, same newline rule); stop **350**, warn **315** (90 percent); one owner constant with an equality control;
stages `p25-gate`, `p25-tracer`, `p25-final` printing `LINE CHECK <stage>: WITHIN total=T limit=L`; `--live`; the
loader total and stop stated in `docs/compiled-guest.md`, while the Core sentence keeps stating 3,003/3,500.

Counted anti-metric-game controls [INF]:
- **No overlap:** `loader/` absent from the Core list and `src/`/`include/` absent from the loader list.
- **No smuggling:** `dbelf_flatten` is defined in `loader/*.c`, and no copy of the field-decoding offsets or phdr
  stride exists outside `loader/`.
- **No dodge:** the loader stop is not raised in the same commit that moves code out of Core; the line record shows
  the two totals side by side so a future reader sees a split, not a saving.
- **No stale record:** `--live` requires the recorded total to equal the measured one.

## 3. Negative controls, sweeps and mutants

[OBS] Existing lanes: timer 10, paced 25, float 29, Holly 45 mutants; `EXPECTED_MUTANTS` pinned, 4 workers, scratch
Core copy built with plain `cc -O1` (not instrumented), killed only by exit 1 plus `FAIL group=<g> case=<id>`.
Holly is the only portable lane near the sanitizer cost (11.9 s instrumented, 14.5 s native).

[INF] Every refusal row names the exact `dbelf_reason`; every mutant names the reason it must stop producing.
Groups: `header`, `table`, `segment`, `arithmetic`, `overlap`, `entry`, `address`, `capacity`, `sweep`,
`positives`. Pin `ROWS = 36`, `SWEEPS = 3`, `MUTANTS = 14` so a deletion fails.

**26 refusal rows** — one per reason, with a second edge row for nine: `TOO_SMALL`; `BAD_MAGIC`; `NOT_ELF32`;
`NOT_LITTLE_ENDIAN`; `NOT_EXEC`; `NOT_SH`; `BAD_PHDR_TABLE` (phoff 51; phoff == length); `TOO_MANY_PHDRS` (0; 17);
`UNSUPPORTED_SEGMENT` (PT_DYNAMIC); `SEGMENT_FILE_BOUNDS` (offset 0xFFFFFFFF + filesz 2; filesz = length-offset+1);
`FILESZ_GT_MEMSZ`; `OUTSIDE_RAM`; `SEGMENT_OVERLAP` (file bytes; BSS tail; identical); `SPAN_TOO_LARGE` (memsz
0xFFFFFFFF; memsz = cap+1); `ODD_ADDRESS_OR_LENGTH`; `ENTRY_OUTSIDE` (before, after, BSS only, non-exec);
`NO_LOAD_SEGMENT`; `VADDR_PADDR_MISMATCH`.

**10 positive rows** — single segment; two segments with BSS; exact capacity; stripped file with garbage section
headers; same bytes twice equal state hash; entry in the second segment; adjacent segments; page-aligned; valid
payload runs to the mailbox through `db_load`; the flat path's state hash equals the ELF path's.

**3 sweeps** — every truncation prefix (~2,000 calls); each header byte at three values (156); each phdr byte at
three values (96). Fixed offset/value tables, not a PRNG, so every call is attributable; one PASS line reports the
count.

**14 mutants** — `filesz-gt-memsz-dropped`; `sum-instead-of-difference`; `phnum-bound-off-by-one`;
`phoff-eq-length-accepted`; `overlap-dropped`; `bss-tail-overlap-allowed`; `entry-in-bss-accepted`;
`entry-exec-dropped`; `vaddr-paddr-mismatch-accepted`; `odd-address-allowed`; `memsz-cap-dropped`;
`write-before-validate`; `reason-offset-wrong`; `section-headers-trusted`.

**Budget.** [OBS] The passing sanitizer run took 165.735 s in the tests-portable stage of 180 s; the v0.7 audit
records 176.8 s at the final reference, ~3 s headroom. [INF] Loader costs are small: the mutation lane compiles
`loader/*.c` plus one small suite, not the four-file Core, and the C suite starts no process. Estimate 0.4 s
(state), 0.1 s (provenance), 0.05 s (bound), 1.5 s (mutation), ~2 s total under ASan; the consumer lands in the
local stage (114.4 s of 180). **Recommendation: keep 180 s and require the p25-gate measurement to show ≤ 2 s
added; if it exceeds that, set `DREAMBLAST_TESTS_TIMEOUT_SECONDS=240` in the plan before the first final run** — the
tool accepts 180..900 and records the bound in `check.json`. A bound chosen in the plan is a decision; a bound
raised after a timeout is not.

## 4. Fixture rights

[OBS] `compiled_artifact.py` admits an original C guest, keeps `guest.elf` in scratch and flattens with `objcopy -O
binary`; `RIGHTS` says `generated_binary: original-local-authorized` but `redistribution:
not-authorized-pending-owner-decision`. `outside_program.py` never commits downloaded source or assembled bytes.

[INF] **Recommendation: commit no ELF binary at all.**
- The portable fixture is built in the suite at test time from project-original source: 52-byte header, one 32-byte
  phdr, and a payload of the hand-assembled SH-4 words the C suites already carry. Its flat-image digest is a
  project-authored expected result and is pinned. Toolchain-free, redistribution posture unchanged, Linux covered.
- The only real toolchain ELF is the compiled guest's `guest.elf`, built into ignored scratch for the consumer lane,
  read, hashed and discarded. Malformed fixtures are byte mutations of the synthesized file, generated at test time.

Recordable [INF]: source/recipe hashes, builder constants, flat-image digest, reason/row/mutant counts, expected
results, the rights statement. Not recordable: ELF or flat bytes, toolchain output, any downloaded or third-party
binary. A provenance control scans `git ls-files` for `*.elf`/`*.bin` under `tests/fixtures/` and refuses any file
not explicitly listed as project-original.

[INF] **Do not rewire `outside_program.py` to the ELF path in v0.8.** The sibling placement report suggests the
objcopy step goes away; that would change the outside program's admitted evidence and force its consumers and run
suites to be re-qualified. Keep `objcopy` for the serial example, use ELF for the project-original guest, and record
the divergence in the disposition table.

## 5. Consumer lanes

[OBS] `tests/test_outside_consumers.py` configures the copied `tests/consumer` against an installed package, then a
relocated prefix, with `EXPECTED_PREFIX`/`EXPECTED_BUILD_ID`, stale-metadata and foreign-archive controls.

[INF] Cases: `installed`, `relocated`, `installed-malformed`, `relocated-malformed`, `stale_metadata`,
`foreign_archive`, `missing_artifact`. The positive path reads `guest.elf`, calls `dbelf_flatten` then `db_load`, and
asserts the machine hash equals the flat-binary path's for the same guest — the equality is the claim. The malformed
path (bad magic; truncated phdr table) must yield the documented status with `db_inspect` and RAM hash byte-identical
to before the call. Installed and relocated PASS lines must be equal.

[OBS] The local tier needs the retained `sh-elf` toolchain and admitted manifests, which exist on macOS only, so
`elf_consumer_contract` is macOS-only; the Linux claim covers loader semantics, not the consumer. Say so publicly.

## 6. Exact-artifact qualification and delivery

[OBS] v0.7 pattern: one FINAL REF commit; the product-only identity pair (`git diff --quiet REF HEAD -- .
':!.planning'` plus an empty `git status --porcelain`); a CORE FREEZE commit with per-file SHA-256 and the Core
total; a serial run table, each run background-only and alone; any product change after FINAL REF invalidating the
evidence.

[INF] Frozen evidence must hold: FINAL REF; the identity pair before and after every run; Core freeze commit and
hashes (only if the boot profile touches `src/`/`include/`, +0 to ~40 lines) and loader freeze commit and hashes;
Core total/stop/warn, API revision (7 unless discuss-phase adds a profile id), loader total/stop/warn and
`LINE CHECK p25-final: WITHIN total=… limit=350`; inventory 78 = 56 + 22, rows 36, sweeps 3, mutants 14, self-controls,
each copied from a printed line; per configuration `run_id`, `check.json` and JUnit SHA-256, stage seconds,
`tests_timeout_seconds`, five slowest suites per tier, load samples; the installed/relocated equality and malformed
control lines; the Linux record and disposition table; and an explicit native statement (v0.8 does not change the
native host, so either record "not rerun; v0.7 native evidence is stale for this Core" or rerun the paced lane last
if `src/` changed).

Serial order, all background: clean detached clone portable tier → Release full → Clang ASan/UBSan full (after
Release) → Linux portable run → native lane last if required. Never beside another check, build, container or lane;
no window activation; sample load and wait rather than widen; `CTEST_PARALLEL_LEVEL=1` for the full runs.

## 7. Carried debt triage

[OBS] From `24-DISPOSITION.md` and the v0.7 audit:
- **P18-WR-04** (Linux `CORE_LIMIT` 3,150 vs stop 3,500; lane refuses non-arm64 hosts): reconcile the `CORE_LIMIT`
  copy with the live stop now, since v0.8 adds a second bound; leave the host restriction deferred.
- **Public-text corrections** (inventory sentence, stale "outside 879", "Four controls", "(it lists 47 now)", README
  omissions, "49 stop-table rows" vs 51): the trigger is the next README/docs edit, which v0.8 fires. Fix before
  FINAL REF.
- **Linux translated-bound row** (`holly_mutation_lane` 60 s under amd64): re-run, re-classify, defer again with the
  same trigger; never widen.
- **WR-08** (harness timeouts under load): defer; v0.8 adds only cheap suites. **WR-09** (GCC selector negation):
  defer; no corpus run. **P19-IN-04** (float census `unmatched_rules`): defer; no float change.
- **Alias-form consistency / `read_bus` hardening (WR-03)**, Holly stop-table function names, `SUITE_VIDEO_PROFILE`
  comment: defer unless the boot profile touches `alias_view` or the stop table.
- **Video guest lacks a `check.json` evidence block**: accept; covered by its suites.

## 8. What remains unqualified

[INF] General ELF (ET_DYN, PT_INTERP/PT_DYNAMIC, sections/symbols), images over 64 KiB, non-SH or big-endian ELF,
KOS/Newlib runtimes, BIOS/disc/GD-ROM boot, retail software, native arm64 Linux, hosted CI, signing and
LaunchServices delivery. A loader pass is a bounded-parser claim, never a compatibility claim.

## 9. Decisions discuss-phase must still confirm

1. Loader bound: stop 350, warn 315, own check, `loader/` outside `tracked_core_lines` (recommend yes).
2. Fixture posture: synthesized in the suite with no committed binary (recommend) versus a committed
   project-original ELF, which reopens the `redistribution: not-authorized` entry.
3. The five suite names and tier split (4 portable + 1 local; 78 total), or folding the bound check into
   `elf_loader_provenance` to save one inventory slot.
4. Counts: 36 rows, 3 sweeps, 14 mutants (recommend), and whether the sweeps gate (recommend yes — cheap and they
   are the untrusted-input claim).
5. Sanitizer budget: keep 180 s with a measured ≤ 2 s addition (recommend) or pre-authorize 240 s in the plan.
6. Linux lane: include the loader suites, raise the lane's `CORE_LIMIT` copy to 3,500, and classify a translated
   timeout as a deferred platform difference.
7. Consumer scope: installed + relocated + two malformed rows + stale/foreign controls, macOS-only.
8. Boot state: reuse the program profile (+0 Core lines) or add a profile id (+~40), which decides whether a Core
   freeze record is required.
9. Keep `objcopy` for the serial outside example (recommend yes; rewire deferred).
10. Optional libFuzzer harness, non-gating only (recommend no; the deterministic sweeps are the gate).

## Confidence

Tier mechanics, ledger/pin behaviour, bounds and costs: HIGH (read in this repo). Loader cost estimates: MEDIUM (no
prototype). Rights: HIGH for the recorded posture, MEDIUM for what the owner will accept as a new fixture.

## Sources

Every source is a repository path listed under "Evidence read"; this report consulted no external source.
