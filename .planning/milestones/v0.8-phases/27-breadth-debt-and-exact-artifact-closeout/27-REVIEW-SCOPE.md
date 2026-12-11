---
phase: 27-breadth-debt-and-exact-artifact-closeout
plan: "04"
recorded: 2026-12-10
---

# Phase 27 independent review scope

This record scopes the orchestrator's fresh-context review of the product diff and its single fix pass.
It is a planning record only: this plan does not run the review, does not apply fixes, and changes no
product file. The review and its fixes run after this plan hands back and before plan 27-05 starts.

DIFF BASE: e2ca96eef1c8d54ec7273560595f3e4fa69a2c95
PRODUCT COMMITS: 34

The diff base is the annotated `v0.7` tag commit (`git rev-parse v0.7^{commit}`). `PRODUCT COMMITS` is
the live count of commits touching product files since that base
(`git rev-list --count e2ca96eef1c8d54ec7273560595f3e4fa69a2c95..HEAD -- . ':!.planning'`), recomputed
at this tree; it is 34, not the 33 estimated at planning time, because the plan 27-03 public-text
correction commit (`0e4fd9e`) also touches `README.md` and `docs/verification.md`.

## Changed files by area

37 product files changed since the diff base.

**Core (`src/`, `include/`)**

- `include/dreamblast/dreamblast.h`
- `src/db_internal.h`
- `src/dreamblast.c`

**Loader (`loader/`)**

- `loader/dreamblast_elf.c`
- `loader/dreamblast_elf.h`

**Tests and fixtures**

- `tests/consumer/CMakeLists.txt`
- `tests/consumer/elf.c`
- `tests/consumer/main.c`
- `tests/elf_loader_cases.h`
- `tests/elf_loader_mutant_harness.c`
- `tests/fixtures/sh4/elf_mutants.json`
- `tests/fixtures/sh4/elf_stub_literals.json`
- `tests/fixtures/sh4/float_pins.json`
- `tests/host-consumer/CMakeLists.txt`
- `tests/host-consumer/scene_contract.c`
- `tests/required-controls.json`
- `tests/required-suites.json`
- `tests/test_api.c`
- `tests/test_elf_consumers.py`
- `tests/test_elf_loader_metadata.py`
- `tests/test_elf_loader_state.c`
- `tests/test_elf_mutation_lane.py`
- `tests/test_float_pins.py`
- `tests/test_loader_bound.py`
- `tests/test_measure.py`
- `tests/test_scene_qualification.py`
- `tests/test_serial_metadata.py`
- `tests/test_tier_contract.py`

**Tools**

- `tools/verification.py`
- `tools/macos/SceneHost.m`

`tools/linux_portable.py` and `tools/check.py` did not change since the diff base; the Core line
measurement and the check driver are unchanged and were reviewed in the v0.7 closeout.

**Public docs**

- `README.md`
- `docs/compiled-guest.md`
- `docs/verification.md`

**CI, build and license**

- `.github/workflows/check.yml`
- `.github/workflows/release.yml`
- `CMakeLists.txt`
- `LICENSE`

## Review focus areas

1. **Loader bounds arithmetic and purity.** `loader/dreamblast_elf.c` computes program-header
   arithmetic, file and memory bounds, and span sizes; check for overflow, truncation, off-by-one and
   any mutation of borrowed input or global state. The loader must stay a pure transform with no
   allocation, I/O or mutable globals.
2. **Refusal attribution.** Every rejected input maps to exactly one `dbelf_reason`, with the correct
   `reason_file_offset` (the offending field or program-header record, or the input length when the
   fault is "too short"). Check the 26 refusal rows and 10 positive rows against the enum.
3. **ELF profile boot state and reserved region.** The direct-load ELF profile boots with
   round-to-nearest and DN=1, PR is the program-exit sentinel, and the reserved region and syscall slots
   are enforced as documented.
4. **Stub ledger reachability and validation.** The 17-row stub ledger cites reachable tests and its
   validation rejects unreachable, duplicated or unprofiled entries; the ledger control count matches.
5. **Installed/relocated consumer equality and malformed paths.** The host consumer, the installed
   consumer and the relocated consumer agree on the ELF-versus-flat result, and malformed paths are
   refused rather than silently mis-resolved.
6. **Canonical inventory and ledger pin.** `tests/required-suites.json`, `tests/required-controls.json`,
   `tools/verification.py` and `tests/test_tier_contract.py` agree at 78 = 56 + 22, and the ledger pin
   still validates.
7. **Public-text corrections from plan 27-03.** The README intro and `docs/verification.md` name the
   live 56 portable suites and the loader profiles; no stale 47 count or contradictory public claim
   remains, and the loader line sentence matches the live total, stop, warning and API revision.

## Review records and rules

- The review is a fresh-context pass over the product diff from `DIFF BASE` to the review head. It is
  not a re-read of this scope file.
- The orchestrator writes `27-REVIEW.md` with findings that carry severity, file and line, and a
  disposition for each finding.
- For any finding, the orchestrator writes `27-REVIEW-FIX.md` recording each finding as fixed, accepted
  with a reason, or deferred with an owner and trigger, with the fix commits and the suites rerun.
- Fixes outside `src`, `include` and `loader` are allowed before FINAL REF.
- A fix inside `src`, `include` or `loader` reopens the freeze: it needs a new `27-FREEZE.md` record
  with refreshed freeze commits and per-file hashes, and a new FINAL REF and rerun. Report such a
  finding to the orchestrator; do not fix it silently.
- This plan does not run the review. Plan 27-05 does not start until both `27-REVIEW.md` and
  `27-REVIEW-FIX.md` exist.

## Scoped re-review

The scoped re-review judges only the fix commits recorded in `27-REVIEW-FIX.md`, against the findings
they claim to address. It must:

- read each fix commit diff, not the whole product diff again;
- confirm each claimed fix actually addresses its finding without introducing a new defect;
- confirm no fix touches `src`, `include` or `loader` without reopening the freeze and recording a new
  `27-FREEZE.md` and FINAL REF;
- confirm the suites named in `27-REVIEW-FIX.md` were rerun and pass.

The re-review is recorded in a `## Scoped re-review` section of `27-REVIEW-FIX.md`.

## Hand-back

After this file is written and committed, the executor stops and hands back to the orchestrator. The
orchestrator then runs the independent review explicitly via `/gsd-code-review 27`, applies the fix
pass, and writes `27-REVIEW.md` and `27-REVIEW-FIX.md` before plan 27-05 starts.
