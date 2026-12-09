---
phase: 14-compiled-paced-journey-and-closeout
plan: "01"
subsystem: verification-inventory
tags: [tiers, required-suites, cmake, canonical-check, tmu0, resync, mutation, workflow]

requires:
  - phase: 13-tmu0-timer-interrupt
    provides: timer_state suite with the resync group, timer.json pin and the ten-mutant lane
provides:
  - resync rows for a TCOR0 write after whole ticks that kill the stale-anchor mutant, with the timer.json digests and reviewed pin refreshed
  - schema 2 tests/required-suites.json (required 34, portable 27, local_toolchain 7)
  - DREAMBLAST_TIER CMake option (portable or full, default full) and a tier-forced, tier-checked canonical check that records the tier in check.json
  - tier_contract portable suite with ten counted controls and real portable and full configures
  - hosted fast job passes the portable tier flag (workflow never run)
affects: [14-02, 14-03, 14-04, qualification readers of check.json, every later suite registration]

plan_head_before: e79b07ac5364054e0fbf758d1715ec22105e1b83
plan_head_after: 6c5e1b1402f279710d7d5c8d0986c56eb60f25c8
commits: 3
actuals:
  tokens: 9500
  tasks: 3
  commits: 3

tech-stack:
  added: []
  patterns:
    - "tier is forced on every configure and re-read from the CMake cache; a stale cache can never decide which suites must have run"
    - "exact-tier inventory: enabled CTest names must equal the selected tier list, and the executed list in check.json must equal it again"
    - "every commit that changes tests/required-suites.json changes the hard-coded expected, expected_portable and expected_local sets in the same commit"
    - "scratch mutants of the tier helpers are killed by named controls of tier_contract"

key-files:
  created:
    - tests/test_tier_contract.py
  modified:
    - tests/test_timer_state.c
    - tests/fixtures/sh4/timer.json
    - tests/test_timer_metadata.py
    - tests/required-suites.json
    - CMakeLists.txt
    - tools/verification.py
    - tools/check.py
    - tests/test_scene_qualification.py
    - tests/test_harness.py
    - .github/workflows/check.yml

key-decisions:
  - "The new TCOR0-write block is its own suite-only guest, so the five-block resync guest, its expected table and their pinned digests stay byte-identical (the plan allowed this layout)"
  - "required stays the full list (33 names, same order) and the two tier arrays are added, so none of the nine readers of the full list changes"
  - "validate_tier_evidence also refuses a portable report that carries guest evidence and a full report that lacks it, so a portable result can never stand in for compiled-guest qualification"
  - "check.py refuses a cached tier that differs from the requested tier after configure, in addition to forcing the tier on every configure"

requirements-completed: [QUAL-02, QUAL-01]

coverage:
  - id: D1
    description: "TCOR0 write after two whole ticks keeps count and phase: TCNT0 reads 3 at offsets 43 and 44, 0 at offset 95 and the new TCOR0 at offset 96; the stale-anchor mutant survives the previous suite and dies on the new rows"
    requirement: QUAL-01
    verification:
      - kind: unit
        ref: "build-p14/db-timer-state --group resync (GROUP resync pass checks=34); scratch mutant pre-row survived (checks=24), post-row killed on row b6_after_a"
        status: pass
    human_judgment: false
  - id: D2
    description: "Schema 2 inventory partitions the required list into 27 portable and 7 local_toolchain suites, pinned by hard-coded sets in the same commits"
    requirement: QUAL-02
    verification:
      - kind: unit
        ref: "tests/test_scene_qualification.py#test_required_gui_free_suites_are_registered_once_with_timeouts (ctest scene_qualification_contract)"
        status: pass
    human_judgment: false
  - id: D3
    description: "A portable configure registers exactly the portable array without installed-consumer manifests, full registers all 34, and an unknown tier is refused at configure"
    requirement: QUAL-02
    verification:
      - kind: integration
        ref: "ctest --show-only=json-v1 inventories (26 at the tier commit, 27 final); cmake -DDREAMBLAST_TIER=bogus exits 1 with the refusal message; ctest tier_contract"
        status: pass
    human_judgment: false
  - id: D4
    description: "A portable canonical check in a fresh clone with no build directories passes with tier portable and no guest evidence; the full check in Release and sanitizer executes every required suite with tier full"
    requirement: QUAL-02
    verification:
      - kind: integration
        ref: "fresh-clone DREAMBLAST_BUILD_DIR=build-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable (26 suites at d7ed7b9, 27 at 6c5e1b1); DREAMBLAST_BUILD_DIR=build-p14 sh scripts/check.sh (34 of 34); build-p14-san Debug clang sanitizer (34 of 34)"
        status: pass
    human_judgment: false
  - id: D5
    description: "tier_contract rejects ten counted controls, the hosted workflow passes the portable flag exactly once and never in the native-host job"
    requirement: QUAL-02
    verification:
      - kind: unit
        ref: "python3 -I tests/test_tier_contract.py (PASS: tier_contract portable=27 local_toolchain=7 controls=10/10 rejected configure=portable:27 full:34); six scratch mutants of the helpers and driver killed"
        status: pass
      - kind: unit
        ref: "tests/test_scene_qualification.py#test_native_ci_is_separately_manual_gated_and_has_no_publication_route"
        status: pass
    human_judgment: false

duration: 14min
completed: 2026-11-24
status: complete
---

# Phase 14 Plan 01: Tier Split and the TCOR0 Resync Carry-Forward Summary

**The required-suite inventory is now schema 2 with a 27-suite portable tier and a 7-suite local_toolchain tier enforced by a CMake option, a tier-forced canonical check and a ten-control tier_contract suite, and four new resync rows kill the stale-anchor TMU0 mutant that survived Phase 13, with the Core untouched at 311 inserted lines.**

## Performance

- **Duration:** about 14 min of wall clock, from the first command stamp (2026-11-25T01:15Z, 20:15 local) to this file (01:29Z). The start stamp was not captured by the plan-start step, so it is derived from that first command; reading before it is not counted.
- **Tasks:** 3 of 3 (3 commits, plus the docs commit that carries this file)
- **Files:** 11 changed in the tree (1 created, 10 modified), +570 and -102 lines against the plan head, plus planning files

## Accomplishments

- **Carry-forward test (Task 1):** a new suite-only guest `suite_timer_resync_tcor_words` (50 words, 13 data words) starts a /4 count with TCOR0 = TCNT0 = 5, stores TCOR0 = 9 at offset 41 after two whole ticks, and reads TCNT0 at offsets 43, 44, 95 and 96. The table `suite_timer_resync_tcor_expected` expects 3, 3, 0 and 9, plus the mailbox sentinel. `group_resync` now runs the five-block guest and then this one; `GROUP resync pass checks=24` became `checks=34`. Every existing guest word, expected row and pinned digest is unchanged.
- **Tier split (Task 2):** `tests/required-suites.json` is schema 2 (`required` unchanged, `portable`, `local_toolchain`). `CMakeLists.txt` gains the cache string `DREAMBLAST_TIER` and refuses anything but `portable` or `full`; the seven local suites, their properties and the installed consumer's two manifest arguments exist in the full tier only, and the five mixed property lines are split so the portable suites keep their TIMEOUT and RUN_SERIAL values. `tools/verification.py` has `validate_policy`, `select_tier`, `validate_tier_inventory`, `validate_tier_evidence`; `tools/check.py` has `tier_arguments` and `cached_tier`, forces the tier on every configure, skips compiled and interactive admission when portable, and writes `tier` into `check.json`.
- **Contract suite and workflow (Task 3):** `tests/test_tier_contract.py` (`tier_contract`, portable, TIMEOUT 120) counts ten controls and compares real configures with the policy. The hosted fast job passes the portable flag as the first argument of the one `sh scripts/check.sh` line; nothing else in the workflow changed.

## Tier lists (schema 2 after this plan)

- **local_toolchain (7):** compiled_guest_admission, compiled_guest_contract, interactive_guest_admission, interactive_guest_contract, dormant_equivalence_compiled, system_encoding_crosscheck, timer_encoding_crosscheck.
- **portable (27):** guest_semantics, api_contract, cpu_diagnostics, scene_framebuffer, cpu_provenance, scene_provenance, interactive_devices, interactive_provenance, audio_counter_boundary, installed_consumer, harness_contract, measurement_contract, host_driver_contract, scene_qualification_contract, compiled_cpu_support, compiled_toolchain_contract, interactive_host_driver_contract, compiled_qualification_contract, dormant_equivalence, system_state, system_state_probe, system_provenance, timer_state_probe, timer_state, timer_mutation_lane, timer_provenance, tier_contract.
- `required` (34) is the 33 earlier names in their old order plus `tier_contract`. Every later suite is added to `required`, exactly one tier array and the hard-coded sets in one commit.

## Task Commits

1. **Task 1: resync rows and pin refresh** - `8e26b7f` (test) - message starts with the agreed prefix "test(14-01): pin a TCOR0 write after whole ticks"
2. **Task 2: tier split end to end** - `d7ed7b9` (feat)
3. **Task 3: tier_contract and the workflow flag** - `6c5e1b1` (feat)

**Plan metadata:** the docs commit that carries this file, STATE.md, ROADMAP.md and REQUIREMENTS.md.

## Decisions Made

- The stale-anchor kill rows live in their own guest instead of a sixth block of the five-block guest. A sixth block would have moved the literal pool and changed the first six PC-relative words of an already reviewed guest; the separate guest keeps all existing digests and rows byte-identical and adds two `suite_only` entries to `timer.json`.
- `required` stays as it was so the readers of the full list (`tools/check_host.py`, three test files, `tools/check.py`) need no edit and `check_host.py` already refuses a portable report because its executed list differs from `required` (control 8 proves it with an accepted full twin and a refused portable report).
- `validate_tier_evidence` adds two guest-evidence rules beyond the planned executed-list equality (see Deviations). A portable report must not carry `compiled_guest` or `interactive_guest`; a full report must carry both.
- The cache guard in `check.py` compares the cached tier with the requested one after configure, so even `-U` style arguments that reset the cache entry fail closed.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] harness_contract mock cache lacked the tier line**
- **Found during:** Task 2, first verify run (`harness_contract` 6 of 7 passed)
- **Issue:** `tests/test_harness.py` drives `check.py` main with a mocked configure and a CMakeCache holding only `CMAKE_BUILD_TYPE`. The new post-configure tier guard stopped at `configure` instead of the `inventory` stage the test expects.
- **Fix:** the mock cache now also carries `DREAMBLAST_TIER:STRING=full`, the line a real configure writes. One line; the test still reaches the inventory stage and asserts it.
- **Files modified:** `tests/test_harness.py` (not named in the plan's file list, not hash-pinned)
- **Verification:** the seven-suite verify passes (`100% tests passed out of 7`)
- **Committed in:** `d7ed7b9`

**2. [Rule 2 - Missing critical] guest evidence must follow the tier**
- **Found during:** Task 2 design of `validate_tier_evidence`
- **Issue:** equality of the executed list alone would let a report that says portable still carry compiled-guest evidence, or a full report omit it.
- **Fix:** a portable report with `compiled_guest` or `interactive_guest` is refused (`must not carry guest evidence`), and a full report must carry both. Control 3 of `tier_contract` pins the portable direction. The later plans that add a paced-guest block extend the same rule.
- **Files modified:** `tools/verification.py`, `tests/test_tier_contract.py`
- **Committed in:** `d7ed7b9`, `6c5e1b1`

**3. [Rule 3 - Blocking] ctest summary wording**
- **Found during:** Task 1 verify
- **Issue:** CMake 4.4.3 prints `100% tests passed out of N`, so the plan's phrase `0 tests failed out of N` never appears. Every run shows the per-test Passed lines and exit 0.
- **Fix:** none needed in code.

**4. [Plan variant, not a deviation] resync rows in a separate guest**
- The plan allowed `suite_timer_resync_tcor_words` when a sixth block would be awkward; see Decisions Made.

**Total deviations:** 3 auto-fixed (2 blocking, 1 missing critical). **Impact:** none on the plan outcomes; the first two touch one test line and one stricter validator rule.

## Issues Encountered

- `validate_current_canonical_check` resolves its inputs and report paths against its own repository root, so a synthetic check report in a temporary directory could not be offered to it directly. Control 8 builds a temporary root with copies of `tests/required-suites.json` and `tools/verification.py`, points the validator at it, and shows that the same synthetic files with the full list are accepted while the portable list returns None.
- The plan-start stamp was not recorded at the start of execution (see Performance).

## Execution evidence

Environment: AppleClang 21.0.0.21000101, arm64 Darwin, CMake 4.4.3, Python 3.14.4, branch `gsd/phase-14-compiled-paced-journey-and-closeout`, build directories `build-p14` (Release), `build-p14-san` (Debug, clang, ASan and UBSan) and a fresh clone in a temporary directory outside the repository. Host load average was 13.6 to 17.7 during every measurement, well above earlier phases, so durations below are indicative only and nothing inside roughly 20 percent is claimed.

**Fail-first record (Task 1).** The Core already implements the reload-only TCOR0 rule, so the new rows pass on the unmodified Core by design; the red evidence is the mutant.

| Run | Core | Suite | Result |
|---|---|---|---|
| baseline | unmodified `src/dreamblast.c` | new suite | `GROUP resync pass checks=34`, exit 0 |
| pre-row | scratch mutant | `git show 48dc07f:tests/test_timer_state.c` | `GROUP resync pass checks=24`, exit 0: the mutant survived |
| post-row | scratch mutant | new suite | exit 1: `FAIL group=resync row=b6_after_a tests/test_timer_state.c:2662: mb[fields[i].index] == fields[i].value`, then the group check at line 2886 |

Mutant anchor text, applied to a temporary copy only (the repository `src/` was never written): the exact-once Core text `machine->tmu_tcor = value;` followed by ` if (machine->tmu_str0 != 0U) { machine->tmu_tcnt = tmu_count(machine, now); tmu_arm(machine, machine->tmu_anchor); }`. The old suite cannot see it because its TCOR0 write comes before the first whole tick, where freezing at the write and re-arming from the old anchor agree with the correct model. The Phase 13 lane keeps its ten mutants; this mutant is a recorded scratch result, not a lane member, and `timer_mutation_lane` still reports ten of ten.

**Resync check counts.** Before 24 (`GROUP resync pass checks=24`); after 34 (create, load, run, read, outer match and five counted rows added: ten more checks).

**Pin refresh.** `timer.json` changed only in `sources.suite_only` (two entries added, existing digests `f7d7865f...` and `1037eb6d...` unchanged); `tests/test_timer_metadata.py` changed only the `REVIEWED_PIN` line. `timer_state`, `timer_provenance`, `timer_mutation_lane` and `timer_encoding_crosscheck` passed (cross-assembly with `sh-elf-as` reproduces the 50 new words).

**Tier classification (measured on a clean checkout in the research and re-confirmed here by the portable inventory).** A portable configure registers 26 names at `d7ed7b9` and 27 at `6c5e1b1` (the plan's inventory check printed `portable inventory 26 local 7`); `-DDREAMBLAST_TIER=bogus` exits 1 with `DREAMBLAST_TIER must be portable or full` once.

**Canonical check timings (all exit 0, `PASS: fresh executed evidence validated`):**

| Run | Tier | Suites | Total | Stages (seconds) | Load average before to after |
|---|---|---|---|---|---|
| fresh clone, no build directories, at `d7ed7b9` | portable | 26 | 24.0 s | configure 0.7, build 3.5, tests 19.7 | 13.6 to 15.5 |
| `build-p14` Release at `d7ed7b9` | full | 33 | 21.3 s | | 13.8 to 16.9 |
| `build-p14` Release at `6c5e1b1` | full | 34 | 24.4 s | configure 0.4, build 0.4 (incremental), tests 23.2 | 14.3 to 17.7 |
| `build-p14-san` Debug clang sanitizer at `6c5e1b1`, run after Release | full | 34 | 41.3 s | configure 0.9, build 3.2, tests 36.8 | 17.7 to 17.5 |
| fresh clone at `6c5e1b1` | portable | 27 | 21.9 s | configure 0.5, build 2.6, tests 18.7 | 15.3 to 14.5 |

Release and sanitizer runs were serial (one background script, the sanitizer started after the Release check returned). The portable runs have no `compiled_guest` or `interactive_guest` key in `check.json`; the full runs have both. `tier_contract` took 2.3 s in the Release check.

**tier_contract.** `PASS: tier_contract portable=27 local_toolchain=7 controls=10/10 rejected configure=portable:27 full:34`, printed exactly once. Controls: local suite in a portable inventory, missing portable suite (and a missing suite in a full inventory), tier and executed list disagree in both directions plus guest evidence in a portable report, suite in both arrays, suite in neither, unknown tier (selector, driver, conflicting flags and a real configure), stale portable cache (a real main run against a stale cache fails at configure with `configured tier portable differs from requested tier full`, then a forced configure caches full), portable report offered to the native canonical-check validator, a phase tier record that moves a suite, and three workflow mutations (flag absent, doubled, in the native job).

**Control sensitivity (scratch copies, not in the repository).** Six mutants of the helpers and the driver each fail `tier_contract`: extra suite allowed, evidence list unchecked, overlap allowed, tier not forced, cache guard dropped and guest evidence allowed in a portable report.

**Core size and pinned files.** Insertions over `src/` and the header against f7c0729: **311** of the 1,200 bound (unchanged from Phase 13). Total lines: `src/dreamblast.c` 1,161 plus the header 144 = **1,305** (reported, not the bound). `git diff --exit-code` printed nothing for the f7c0729 set (header, native host inputs, recipes, v0.3 compiled fixtures), the 4a182c2 set (Phase 12 pins) and the 48dc07f set (`src`, `timer_literals.json`, `test_timer_probe.c`, `tests/consumer/timer.c`).

**Identifier gate.** No decision, finding, requirement or planning-directory identifier and no home-directory path in the eleven touched files.

## Remaining limits

- The hosted workflow was never run: no remote exists, so hosted runs, the Ubuntu job and the sanitizer job on Linux stay unqualified. Only macOS arm64 was exercised in this plan; the earlier research measured the 26-suite portable tier on Ubuntu 24.04.
- A portable result is never compiled-guest or native-host qualification. It proves only the prerequisites of the hosted fast job.
- The tier lists are checked against what CMake registers and what the check executed, not against what a suite needs; the clean-checkout run is what justified the split.
- Timings were taken at a host load average of 13.6 to 17.7 and are not a performance claim.
- Native host requalification, the control ledger and documentation of the tiers belong to the later plans of this phase; the documentation suite-count sentences still name 33 suites.

## Known Stubs

None. No placeholder data, skipped tests or unrun verifies.

## Threat Flags

None. `tier_contract` runs `cmake` and `ctest` with argument lists, a timeout on every child, closed stdin and temporary directories only; no network, endpoint or auth surface was added. The planned mitigations hold: the tier is validated against the executed list before the outcome is written (T-14-01), forced on every configure and compared with the cache (T-14-02), the partition is validated and pinned in the same commit (T-14-03) and only the check line of the workflow changed (T-14-04).

## Self-Check: PASSED

All eleven touched files and `tests/test_tier_contract.py` exist, the three task commits (`8e26b7f`, `d7ed7b9`, `6c5e1b1`) are ancestors of HEAD, `check evaluation-scope --plan 14-01 --commits-only` resolved with commits on this branch, the measured commit count is 3, and the final Release and sanitizer checks and the fresh-clone portable check passed with the counts above.
