---
phase: 29-claim-table-debt-and-exact-artifact-closeout
plan: 02
recorded: 2026-12-10
sources: the Phase 28 review (28-REVIEW.md, IN-01..IN-12), the Phase 28 review disposition, the Phase 27 carried-debt table, and the live tree at the 29-02 implementation commit
---

# Phase 29 carried-debt disposition and review scope

Every carried finding has exactly one disposition: fixed, accepted with a reason, or deferred with an
owner and a trigger. Fixed rows name the live command from this plan's Task 2 verification that proves
the fix. The Phase 28 `IN-02` identifier stays on the Phase 28 harness finding; the older v0.8 loader
pure-transform finding is recorded under the distinct identifier `V08-IN-02`, and the older
26-security-stub-sha record under `V08-security-stub-sha`.

| Finding | Class | Disposition | Evidence | Owner | Trigger | Reason |
|---|---|---|---|---|---|---|
| IN-03 | info | fixed | Task 2 verify: the provenance suite prints `CONTROL probe-coordinates refused: probe coordinates differ from the pattern spec` | - | - | `PROBE_TRIPLE` and `expected_probe_xy` pin each bar's x=0 and cumulative y plus the sentinel x/y against the frozen spec |
| IN-04 | info | fixed | Task 2 verify: `python3 -I tests/test_scene_qualification.py` asserts `PVR_TEST_CARD_CTEST` registrations and their joint `TIMEOUT` | - | - | the focused CMake guard now covers both test-card `add_test` lines and the shared timeout membership |
| IN-05 | info | fixed | Task 2 verify source assertion: `_manifest_digest = launch_services.manifest_digest`; no local definition remains | - | - | the driver reuses the shared manifest digest, so one implementation defines the recorded identity |
| IN-09 | info | fixed | Task 2 verify: the provenance suite prints `CONTROL header-profile refused: manifest profile ram_size differs from DB_SCENE_RAM_SIZE` | - | - | `check_header_contract` parses `DB_SCENE_*` and `DB_PVR_FB_*` and cross-checks the manifest profile and four register addresses |
| IN-10 | info | fixed | Task 2 verify source assertion: no `import os` line remains | - | - | the unused import is removed |
| IN-11 | info | fixed | Task 2 verify: the contract PASS line says nine; the last `LEDGER_PINS` element is `049ef58f...b75c` with 661 entries; the evidence-contract ledger group passes | - | - | the PASS line and ledger agree on nine controls and the raw ledger bytes are re-pinned in the same commit |
| IN-01 | info | deferred | the contract suite still compares the generated guest's length to `manifest['binary']['size']` and not its SHA-256 | project owner | the next edit of tests/test_pvr_test_card_contract.py | - |
| IN-02 | info | deferred | the C harness `read_fixture` still bounds the fixture by size only and does not verify the admitted digest | project owner | the next edit of tests/test_pvr_test_card.c | - |
| IN-06 | info | deferred | `sys.platform != "darwin"` still raises `DriverError("UNAVAILABLE")` and `main` still returns 1 | project owner | the next edit of tools/check_test_card_host.py or the next non-macOS run | - |
| IN-07 | info | deferred | the report still records `limits.output_bytes = 1024 * 1024` while the launch child caps combined output at 262144 bytes | project owner | the next edit of the driver report limits | - |
| IN-12 | info | deferred | `runMissingOutput` still observes only `!DBSceneHostHasGuestImage`, which an early update failure can also satisfy | project owner | the next edit of tools/macos/testcard_selftest.m | - |
| P18-WR-04 | warning | deferred | `CORE_LIMIT` remains 3150 and the Linux lane still refuses a non-arm64 or non-aarch64 host | project owner | hosted CI or a non-arm64 runner | - |
| P18-WR-08 | warning | deferred | the pinned `tools/gcc_torture.py` harness timeouts are unchanged since the last measured corpus run | project owner | the next measured GCC corpus run | - |
| P18-WR-09 | warning | deferred | `evaluate_selector` precedence is unchanged since the last measured corpus run | project owner | the next measured GCC corpus run | - |
| P19-IN-04 | info | deferred | no float source changed since the Phase 19 record and no committed randomized Core-versus-model test exists | project owner | the first float-touching Core change | - |
| LINUX2-holly_mutation_lane | platform difference | deferred | `CMakeLists.txt` still sets `TIMEOUT 60` on `holly_mutation_lane` and no bound was measured under amd64 translation | project owner | a native amd64 runner or a measured per-test bound change | - |
| alias-read-bus | warning | deferred | the program/elf alias comment, the `read_bus` hardening and the video unsupported-string wording are unchanged | project owner | the next Core change touching alias_view, read_bus or a new memory kind | - |
| holly-stops-deciding-function | docs | deferred | `tests/fixtures/sh4/holly_stops.json` is unchanged since its last fix | project owner | the next edit of tests/fixtures/sh4/holly_stops.json | - |
| suite-video-profile-comment | docs | deferred | `tests/test_holly_state.c` is unchanged since its last fix | project owner | the next edit of tests/test_holly_state.c | - |
| WR-05 | warning | deferred | the public `db_profile` struct still carries `initial_sr`, `initial_vbr`, `initial_fpscr` and `initial_pr`; removal is a public-API scope decision | project owner | the next public-API change or v0.10 planning | - |
| V08-IN-02 | info | accepted | `loader/dreamblast_elf.h` declares `dbelf_flatten` with no machine parameter, so the loader is a pure transform | - | - | the malformed-mode assertion proves the consumer itself does not mutate the machine; no loader change is needed |
| V08-security-stub-sha | docs | accepted | the audit-trail digest was refreshed in `d389c13` and the Phase 26 record now states which stub digest and control count are live | - | - | the historical measurement stays visible and is labelled historical, not live |

Rows: 22; fixed 6; accepted 2; deferred 14.

No Core, loader or product source changed in the disposition work; the six fixed rows are local test
and tool corrections committed in the 29-02 implementation unit.

## Review scope

DIFF BASE: 459cc5a09756dd093b208a956a53eb6be67dd98b
PRODUCT COMMITS: 30

### Changed files by area

- Claim table and public text: `docs/verification.md` (README.md was read and is clean).
- Inventory pins: `tests/required-suites.json`, `tests/required-controls.json`, `tools/verification.py` and `tests/test_scene_qualification.py`.
- Six Info fixes: `tests/test_pvr_test_card_fixture.py`, `tests/test_pvr_test_card_contract.py`, `tools/check_test_card_host.py` and the control ledger.
- STATE split: `.planning/STATE.md` and `.planning/milestones/v0.9-STATE-HISTORY.md`.
- Disposition record: this file.

### Focus areas

- Claim-table accuracy and traceability: every row names a suite in the canonical portable inventory.
- Public overclaim wording: no positive PVR/TA rendering, textures, scan-out, frame rate, hardware accuracy or game-compatibility claim.
- Inventory and ledger pin consistency: the 80 = 58 + 22 inventory and the raw control-ledger digest with its live entry count.
- The six Info fixes and their negative assertions: probe coordinates, CTest registrations, shared digest, header cross-check, unused import and the nine-control wording.
- The ledger re-pin: the last `LEDGER_PINS` element equals the raw ledger bytes and entry count.
- The STATE archive's no-loss property: every moved section and old debt row survives in `.planning/milestones/v0.9-STATE-HISTORY.md`.

### Review rules

- The review is a fresh-context pass over the product diff since the diff base.
- The orchestrator writes `29-REVIEW.md` and always writes `29-REVIEW-FIX.md`: after applying fixes it carries a `## Scoped re-review` section; when the review found nothing it carries the single line `REVIEW FIX: none`, so 29-03's precondition is always satisfiable.
- Fixes outside `src`, `include` and `loader` are allowed before FINAL REF; the orchestrator commits them as a product commit outside `.planning` before 29-03 starts, so 29-03's clean-tree check sees a committed product tree.
- A fix inside `src`, `include` or `loader` is a stop finding that reopens the freeze and needs a new FINAL REF.

## Scoped re-review

The scoped re-review is a fresh-context pass over the fix commit or commits and the original product
diff since the diff base. It confirms each applied fix closes its finding without regression, re-runs
the focused suites named in the Evidence column, and records the cleared findings or the remaining
ones. When the original review found nothing, `29-REVIEW-FIX.md` carries the single line
`REVIEW FIX: none` instead of this section.
