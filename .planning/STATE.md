---
gsd_state_version: "1.0"
milestone: v0.9
status: Awaiting next milestone
stopped_at: Phase 29 complete — all phases complete
last_updated: "2026-12-11T00:13:38.871Z"
last_activity: 2026-12-10
last_activity_desc: Milestone v0.9 completed and archived
state_head: a8027c1ce63174071ada1c3c128c40dc7f4052f0
progress:
  total_phases: 2
  completed_phases: 2
  total_plans: 8
  completed_plans: 8
milestone_name: Visible Result — PVR Test Card
current_phase: 29
---

# Project State

## Project Reference

See PROJECT.md (updated 2026-12-10) and ROADMAP.md. v0.9 requirements are archived in
milestones/v0.9-REQUIREMENTS.md. The long STATE history — Performance Metrics, per-plan table,
Accumulated Context decisions, Completed Local Milestone, old Operator Next Steps and the old
Deferred Items table — is archived in `.planning/milestones/v0.9-STATE-HISTORY.md`.

**Core value:** Run Dreamcast software faithfully through one deterministic machine with a clear
usable host interface and evidence explaining its actual limits.
**Current focus:** Next milestone — a Deck-runnable Linux player and the retail boot path (not yet selected).

## Current Position

Phase: Milestone v0.9 complete
Plan: —
Status: Awaiting next milestone
Last activity: 2026-12-10 — Milestone v0.9 completed and archived

## Active Decisions

Decisions are logged in the PROJECT.md Key Decisions table; the v0.9 closeout decisions are the
one-page claim table, public-text audit, debt triage, STATE archive, exact-artifact FINAL REF,
independent review and a local annotated `v0.9` tag with nothing pushed or published.

## Deferred Items

The authoritative disposition, with evidence and triggers, is
`.planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-DISPOSITION.md`.

| Category | Item | Status | Deferred At | Milestone |
|----------|------|--------|-------------|-----------|
| debt | IN-01 contract suite checks guest size not digest (trigger: next edit of tests/test_pvr_test_card_contract.py) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | IN-02 harness does not verify a supplied fixture digest (trigger: next edit of tests/test_pvr_test_card.c) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | IN-06 non-macOS returns failed not unavailable (trigger: next edit of tools/check_test_card_host.py or a non-macOS run) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | IN-07 driver report output bound differs from the launch path (trigger: next edit of the report limits) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | IN-12 missing-output control also satisfied by an early update failure (trigger: next edit of tools/macos/testcard_selftest.m) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | P18-WR-04 Linux lane retained-artifact and arm64 dependence (trigger: hosted CI or a non-arm64 runner) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | P18-WR-08 gcc_torture timeout (trigger: next measured GCC corpus run) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | P18-WR-09 gcc_torture selector precedence (trigger: next measured GCC corpus run) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | P19-IN-04 float judging corpus gaps (trigger: first float-touching Core change) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | LINUX2-holly_mutation_lane 60 s bound under amd64 translation (trigger: native amd64 runner or a measured bound) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | alias-read-bus alias comment, read_bus hardening and video wording (trigger: next Core change touching alias_view, read_bus or a new memory kind) | deferred, project owner | 2026-12-10 | v0.9 |
| docs | holly-stops-deciding-function: holly_stops.json deciding-function fields (trigger: next edit of tests/fixtures/sh4/holly_stops.json) | deferred, project owner | 2026-12-10 | v0.9 |
| docs | suite-video-profile-comment: test-private SUITE_VIDEO_PROFILE comment (trigger: next edit of tests/test_holly_state.c) | deferred, project owner | 2026-12-10 | v0.9 |
| debt | WR-05 public db_profile boot fields (trigger: next public-API change or v0.10 planning) | deferred, project owner | 2026-12-10 | v0.9 |

## Blockers/Concerns

- Phase 28 is complete and verified (15/15 must-haves, VIS-01..VIS-05). The owner-observed run is
  still `pending owner observation`; the automated evidence does not count it as a qualification.
- The Phase 28 native evidence record is dated and must be refreshed at FINAL REF (Phase 29); the
  `tools/macos` host-source hashes changed by design.
- Release and sanitizer canonical checks share a compiled-guest checkpoint; run them serially.
  Launch automated apps and tests in the background by default.
- Owner decisions pending outside v0.9: the time model (retired-instruction vs master tick) and
  hygiene (publish/merge the unpushed commits, branch rename, ignored-build prune).

## Next Actor

Orchestrator: run the independent review scoped in `29-DISPOSITION.md`, write `29-REVIEW.md` and
`29-REVIEW-FIX.md`, then execute 29-03 (FINAL REF qualification, verification, audit and local tag).

## Boundaries and Stops

Preserve CUA no-retry and OS privacy settings. Physical pixels/audibility, hardware timing, general
KOS/retail/game compatibility and hosted CI remain unqualified. Package 0.0.1 is unreleased. License,
publication, remotes/hosted spending, protected content, paid/physical tests and sibling changes
retain their authority boundaries.

## Session

**Last session:** 2026-12-10T21:53:36.742Z
**Stopped at:** Phase 29 complete — all phases complete
**Resume file:** None

## Operator Next Steps

- Start the next milestone with /gsd-new-milestone
