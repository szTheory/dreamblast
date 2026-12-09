---
phase: 24-outside-gate-debt-and-closeout
plan: "07"
recorded: 2026-12-05
---

# Phase 24 review scope

Input for the orchestrator's fresh-context review. The executor did not run the review and applied no fixes.

## Range

Diff base `0eae4d0` (the phase context commit); freeze head `7e52f542f09bc5203665c98755778aa9824745aa`. Branch taken: the outside gate PASSED (core delta +47, total 3003). Core identity is in 24-FREEZE.md. Linux run 1 was UNAVAILABLE; QUAL-19 stays open until plan 24-08.

## Product commits in range (git log 0eae4d0..HEAD, product paths only)

- f6ee7b1d7d8db862ece23d38e1f150e929855331 docs(24-06): record measured Release and sanitizer check costs and sweep public counts
- 64e7acae7d468198a3f33df95182e927bafc9aab docs(24-06): publish the video qualification part, outside example result and unqualified routes
- f4055935a74f9470f42e08f57772213bf2b8956c test(24-05): give the video guest contract a sanitizer-sized ctest bound
- 469a0ce50c572de4eab800c90770fa2e55367814 test(24-05): register the outside video suites and align the inventory and ledger
- db1a41cc57e6f2f8cc396195751c08281c23bb3e test(24-04): retain outside-gate mutants
- 618f5d4eece193a1b18cff6798e3108e0d5c733b feat(24-03): run the video example under the video profile with declared rules
- b7ee11317a81410ae6f58056c9a614f6eb919332 test(24-03): fix the outside group's literal reach check and alias guest tail
- d76a0379ed9f89f56cbbf235e5ab58df212a0607 test(24-03): add failing video-profile outside-gate cases
- 4071a00926696272d39d9b19dbe7af0398ec80a6 test(24-02): add independent video model, literals and portable suite
- af1939756ca8ec8ccdf7e21c44fda49ca297c159 test(24-02): add pinned video example install, host image, runner and recorded red run
- ea6c5f6c0f8578e7019b74ce6d6854786246825c test(24-01): tie Core line limit copies to the owned limit and add p24 stages

## Changed product files by area

- Core: src/db_cpu.c, src/db_internal.h, src/dreamblast.c
- Tools: tools/outside_video.py, tools/outside_video_model.py, tools/outside_video_run.c, tools/verification.py
- Tests and fixtures: tests/test_core_bound.py, tests/test_evidence_contract.py, tests/test_holly_metadata.py, tests/test_holly_mutation_lane.py, tests/test_holly_state.c, tests/test_outside_video.py, tests/test_scene_qualification.py, tests/fixtures/sh4/holly_mutants.json, tests/fixtures/sh4/outside_video.json, tests/fixtures/sh4/outside_video_glyphs.json, tests/fixtures/sh4/outside_video_literals.json
- Build and inventory: CMakeLists.txt, tests/required-controls.json, tests/required-suites.json
- Docs: README.md, docs/verification.md

## Focus areas

Pass branch (taken):

- video decode list: no unlisted row admitted, scene unchanged
- ordered register sequence and its refusals leaving the machine unchanged (deciding function now write_bus for three Phase 23 rows)
- cable port and cache-control rules, PREF
- reset of per-instance state
- runner bounds and exit codes
- untrusted-input handling in tools/outside_video.py: pins before final names, byte caps, bounded processes, no execution of downloaded text
- model independence and controls that can fail
- glyph rights
- header anchor in the Holly metadata list

Both branches:

- line-limit equality check, ledger and inventory agreement
- public non-claims, the native statement, absence of identifiers, paths and frame-rate figures

Drop branch only (not taken): reverts complete against BASE p24-02.

## Records the orchestrator writes

- `24-REVIEW.md`: findings with severity, file and line.
- `24-REVIEW-FIX.md`: each finding fixed, accepted with reason or deferred with owner; fix commits; and a `## Scoped re-review` section judging only the fix commits.

## Rules after the freeze

- A finding that needs a src or include change is reported to the orchestrator and not fixed automatically. A Core fix reopens the freeze, reruns the Holly suites and the line record, and needs a new CORE FREEZE line.
- A fix outside src and include reruns the affected suites and the evidence contract.
- FINAL REF follows only after 24-REVIEW-FIX.md exists with its scoped re-review. Plan 24-08 checks those files.

REVIEW SCOPE: READY base=0eae4d0 head=7e52f542f09bc5203665c98755778aa9824745aa commits=11
