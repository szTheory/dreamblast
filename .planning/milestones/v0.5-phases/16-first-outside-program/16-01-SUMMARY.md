---
phase: 16-first-outside-program
plan: "01"
subsystem: testing
tags: [outside-program, admission, hash-pin, sh4, python]
requires:
  - phase: 15-third-party-judge
    provides: install_verified hash-before-rename helper and the retained binutils 2.47 toolchain
provides:
  - tools/outside_program.py with fetch, build, admit and literals actions and 13 named refusals
  - tests/fixtures/sh4/outside_program.json with the full source pin committed before any fetch
  - portable suite outside_program_contract (13 counted synthetic controls)
  - local suite outside_program_admission (fails, never skips, without the fetched source or tools)
  - first Phase 16 control-ledger pin (150 entries)
affects: [16-02, 16-03, 16-09, 16-11]
status: complete
actuals:
  tokens: 10500
  tasks: 3
  commits: 6
plan_head_before: c29762cb2bc9b2e00945f64d23873f9edb800238
plan_head_after: 70ee0b5cbdc3b9c7d284fb3d8ee63da0176c5264
tech-stack:
  added: []
  patterns:
    - "record-first pin: the full source hash is committed before the first fetch; no first-use trust"
    - "fake-opener tests: fetch entry points take an injectable opener so the portable suite never touches the network"
key-files:
  created:
    - tools/outside_program.py
    - tests/fixtures/sh4/outside_program.json
    - tests/test_outside_program.py
  modified:
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/verification.md
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "A fetched source that already verifies against the pin is kept and not downloaded again; the page is always requested with --with-page"
  - "The page phrase check strips markup and entities before matching, so wrapped or tagged phrases still count"
requirements-completed: [PROG-01]
---

# Phase 16 Plan 01: Admission path Summary

One command path now fetches the serial example by its pinned size and full SHA-256, assembles it unmodified with the pinned local binutils 2.47 into an ignored directory and admits it. Admission reads `source_bytes=3365 text_bytes=448 rebuilt=1 tracked_copies=0`.

## What was done

- **Task 1 (tracer).** `tools/outside_program.py` (fetch, build, admit) and the record were committed first, with the full source pin `268dc470...72f6` taken from the earlier research files (both files carried the same 64 characters) and null tool hashes (eba8b72). The real path then ran: source fetched and verified against the full pin, `build --record-tools` produced the 448-byte text with the expected hash, `admit --toolchain build-phase9` rebuilt it and passed (see the deviation on the page request). The three local tool hashes were recorded in a second commit that changes only those values (ee8337e).
- **Task 2.** The portable suite was written first and committed red (e7ac014): it failed only because the literals validator was missing. The `literals` action was then added (9f14f87). The suite prints 13 distinct `CONTROL <label> rejected` lines and `PASS: outside_program_contract controls=13/13 rejected`. It uses invented bytes, fake openers and a private temporary directory, with no network use, no child process and no reference to the real source.
- **Task 3.** One commit (70ee0b5) registers both suites in the build list, required suites, expected sets (34 portable, 12 local; 46 total), the inventory sentence, 15 new ledger lines (135 to 150) and the first appended ledger pin.

## Verification

| Check | Result |
|---|---|
| Portable check (`build-p16-portable`), after the tool/record commits and after the suite commits | PASS, 33 then 34 suites |
| Release full check (`build-p16`) | PASS, 46 of 46 suites, `PASS: fresh executed evidence validated` |
| `outside_program_admission` with the fetched directory moved aside | fails with `missing_file: serial.s` |
| Record with a null source hash | refused `source_pin_missing` before any request |
| Second `fetch` run | PASS, same hash, no request (verified file kept) |
| `git check-ignore build-outside-program/serial.s`; tracked files under it | ignored; none tracked |
| Core total (src/ and include/) | 1,519 lines, unchanged (limit 2,517); no Core, header or guest file touched |

No sanitizer check was run (no Core change).

## Deviations from Plan

**1. [Verification gap - owner decision needed] The page rights-quote check did not pass on the live page.**
- **Found during:** Task 1 real run.
- **What happened:** `fetch --with-page` verified and installed the source, then refused the page with `rights_quote_missing: the page lacks 1 quoted phrase(s)`. The page bytes were not kept, so the observed page hash was not printed and the phrase that did not match is unknown. The earlier research observed all three phrases on 2026-12-01 and the record cites them, but this tool has not yet reproduced that observation.
- **Handling:** the first attempt had failed before any connection (`interrupted_fetch: URLError`, no route to host, then a plain connection test succeeded), so the approved two requests were the source and the page of the second attempt. A third request was not made because the owner approval covers exactly two. I changed the phrase check to strip markup and decode entities (commit e0a443f) as the most likely cause (a phrase split by tags or an entity), covered by the synthetic page in the suite; this fix has not been run against the live page.
- **Needed:** an owner decision on one more page request (or accept the 2026-12-01 research observation as the rights basis). Everything else (source pin, build, admit, suites) is complete and does not depend on it.

**2. [Rule 1 - checking order] Portable check run once over the tool-fix and record-hash commits.** The check ran on the working tree holding both changes, then the two commits were made; the final tree is the checked tree and the check was repeated after every later commit.

Otherwise the plan was executed as written.

## Known Stubs

None.

## Threat Flags

None. The new network surface (one pinned host, HTTPS only, redirect refusal, byte caps) is the plan's own threat model.

## Self-Check: PASSED

- Files present: tools/outside_program.py, tests/fixtures/sh4/outside_program.json, tests/test_outside_program.py.
- Commits present: eba8b72, e0a443f, ee8337e, e7ac014, 9f14f87, 70ee0b5.

## Orchestrator resolution of the open page-quote item (2026-12-01)

A single diagnostic read of the example's public page (saved outside the repository, not by the project's tool) returned 7,488 bytes with SHA-256
`b0a7058c254311f7c709e7e6b09390c16a3d6eccefa3dd1a534971427fcfedf0`, equal to the recorded page hash, and all three quoted phrases ("is in the Public Domain",
"no copyright claim", "no license that restricts its usage") are present once markup is stripped and entities decoded. The cause of the refusal was markup
splitting the first phrase; the fix in e0a443f addresses it. The legal effect of the author's statement in every jurisdiction remains unknown and unclaimed.
