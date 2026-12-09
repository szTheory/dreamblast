---
phase: 15-third-party-judge
plan: "07"
subsystem: verification
tags: [prose-identity, public-text-gate, link-audit, ledger-pin, phase-record]

requires:
  - phase: 15-06
    provides: table dispatch Core, sweep record and core-commit, ledger count 117
provides:
  - evidence identity without README.md, docs/verification.md or .DS_Store files
  - require_public_text and one public-text gate on each of four acceptance entries (check validation, paced qualification, native canonical validator, paced host expectation)
  - 16 ledgered control lines and a sixth ledger pin element (count 133)
  - public links to the Sega developer documents and the Yamaha manual replaced by pinned community and emulator sources, with grade and gap labels
  - docs section "Third-party instruction vectors"
  - link audit (10 rows) and the phase record
affects: [16, 17, 18]

actuals:
  tokens: 8300
  tasks: 3
  commits: 3

plan_head_before: d9d8e998145457189064af25b0470f96e1ba7b8a
plan_head_after: 7c5b75ffb4b1cf0109fe129e9025afd2e92d2c0c
commits: 3
status: complete

tech-stack:
  added: []
  patterns:
    - "Prose is not identity: public text is re-checked on current files at every acceptance path instead"
    - "Each gate module holds a TEXT_ROOT constant that controls patch to a copy of the public files"

key-files:
  created:
    - .planning/phases/15-third-party-judge/15-LINK-AUDIT.md
    - .planning/phases/15-third-party-judge/15-PHASE-RECORD.md
  modified:
    - tools/verification.py
    - tools/measure.py
    - tools/qualify_paced.py
    - tools/check_host.py
    - tools/qualify_compiled.py
    - tools/check_paced_host.py
    - tests/test_measure.py
    - tests/required-controls.json
    - README.md
    - docs/verification.md
    - tests/fixtures/sh4/interactive.json
    - tests/test_interactive_fixture.py

key-decisions:
  - "The new check_host.accept_canonical_check runs the public-text gate and then the unchanged native validator; both check_host callers and qualify_compiled.canonical use it, and the raw validator keeps returning None for its own refusals"
  - "qualify_compiled converts the gate's refusal into its own Refusal type whose text carries public_text; qualify_paced gains the code public_text; check_paced_host raises DriverError with code PUBLIC_TEXT"
  - "The total-level location at offset 0x20 is labelled as a gap in public text only; no code or check changed"

requirements-completed: []

coverage:
  - id: D1
    description: "Prose edits keep a passing check current; one-byte edits to source, tests, tools, recipes, workflow, vector manifest and ledger, and a line-ending change, make it stale"
    requirement: "QUAL-11"
    verification:
      - kind: unit
        ref: "build-p15-portable measurement_contract (CONTROL prose-readme-edit, prose-verification-edit, ds-store-edit, stale-* lines)"
        status: pass
  - id: D2
    description: "Injected identifier in public text is refused by name on check validation, paced qualification, the native canonical validator and the paced expectation"
    requirement: "QUAL-10"
    verification:
      - kind: unit
        ref: "build-p15-portable measurement_contract (four CONTROL public-text-* lines)"
        status: pass
  - id: D3
    description: "Vendor links audited and replaced; one row per universe URL; MAME link pinned; gap labelled"
    requirement: "QUAL-07"
    verification:
      - kind: other
        ref: "15-LINK-AUDIT.md row count against the universe recomputed at its base commit (10)"
        status: pass
  - id: D4
    description: "Final Core equals the sweep commit; both full checks, the portable check and the vector lane pass; Core is 1,519 lines"
    requirement: "JUDGE-03"
    verification:
      - kind: integration
        ref: "build-p15, build-p15-san, build-p15-portable checks and scripts/check-vectors.sh (files=48 admitted=14038)"
        status: pass
---

# Phase 15 Plan 07: Prose identity, link audit and phase close Summary

**Wording edits no longer make executed evidence stale, yet every acceptance path still checks the current public text; the vendor links are replaced by pinned community sources with their gaps labelled; and the phase closes on a Core unchanged since the sweep (1,519 lines).**

## Accomplishments

- `verification_source_paths` no longer lists `README.md`, `docs/verification.md` or any `.DS_Store`; workflows stay in. `require_public_text(root)` runs that root's `tests/test_evidence_contract.py --group public` (isolated interpreter, 60 s limit) and refuses with `public_text` on a failure, a timeout or a missing file.
- The gate sits on four entries, each with a patchable `TEXT_ROOT`: `measure.validate_check`, `qualify_paced.qualify` (new refusal code `public_text`), the new `check_host.accept_canonical_check` (used by both host callers and by `qualify_compiled.canonical`; the third raw call is gone) and `check_paced_host.expectation` (error code `PUBLIC_TEXT`).
- `tests/test_measure.py` prints 16 fixed control lines: three "stays current" (README, verification page, `.DS_Store` including an empty one), nine "refused" stale classes (source, test, tool, `CMakeLists.txt`, cmake module, workflow, vector manifest, vector ledger, line ending) and four public-text refusals (each with the clean copy accepted first). They are ledger entries, and `LEDGER_PINS` has a sixth element (count 133).
- Links: README and `docs/verification.md` cite KallistiOS, Flycast and MAME at pinned commits, labelled community or emulator grade and not fully independent; the MAME link is pinned; "manufacturer-fixed tuple" wording is gone; the offset 0x20 total-level item is a labelled gap. `interactive.json` and its test list the new references; `interactive_provenance` failed on the old reviewed digest, then passed with the new one.
- New docs section "Third-party instruction vectors" (commands, fetch-only hash-pinned basis, portable suites make no judgement, named exclusion rules, pass is not hardware accuracy).
- Closing checks on the final tree: Release 44 of 44, sanitizer 44 of 44, portable 33 of 33, vector lane `files=48 admitted=14038 excluded=9962 unjudged=0 controls=3/3` with both harnesses, measurement run succeeds with a blank line appended to the README. Core line count 1,519 (1,567 phase warning, 2,517 stop).

## Task Commits

| Task | Commit | Description |
|---|---|---|
| 1 | 1aeb4e4 | Prose identity, four-entry public-text gate, 16 controls, sixth pin |
| 2 | 4c61d30 | Link audit and replacement, docs vector section, new reviewed digest |
| 3 | 7c5b75f | Phase record with the five success criteria, counts, limits |

## Files Created/Modified

See `key-files` above.

## Decisions Made

See `key-decisions` above. The record's wait time: the serial chain of final checks took about 164 s on a machine with a one-minute load average of 9 rising to 27.

## Deviations from Plan

None - plan executed as written. The only judgement calls were the exact error types per module (the plan left them to the module) and softening the claim that Flycast credits work "whose notes cite the official specification" to what the source shows (it credits a third-party library for part of its filter code), because the cited notes were not read.

## Issues Encountered

None. No "inputs changed during check" flake and no deadline test failure occurred.

## Requirements evidence

This plan's evidence covers QUAL-11, QUAL-10, JUDGE-03 and QUAL-07. Requirements were not marked complete here; the orchestrator closes them at phase verification.

## Known Stubs

None.

## Threat Flags

None. `require_public_text` starts one isolated local interpreter over repository files; no network path was added to any tool. Link reading was agent research with plain requests carrying no project details; nothing downloaded was committed.

## Self-Check: PASSED

- `.planning/phases/15-third-party-judge/15-LINK-AUDIT.md` and `15-PHASE-RECORD.md` exist.
- Commits 1aeb4e4, 4c61d30 and 7c5b75f are ancestors of HEAD.
- `git diff 135786ec97cb403bc2abfa741753a28a93b195eb -- src include` is empty.
