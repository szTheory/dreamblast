# Phase 29: Claim Table, Debt and Exact-Artifact Closeout - Context

**Gathered:** 2026-12-10
**Status:** Ready for planning

<domain>
## Phase Boundary

Close v0.9. Register the test-card suites in the canonical check with the inventory and control-ledger pins in one commit, publish a one-page claim/over-claim table in `docs/verification.md`, triage carried debt (fix the cheap local Info findings, defer the rest with triggers and owners), archive STATE.md history, run the exact-artifact qualification at FINAL REF (including the Linux record and measured sanitizer stage), pass independent review, phase verification and integration audit, and create an annotated local tag `v0.9`. Nothing is pushed or published.

</domain>

<decisions>
## Implementation Decisions

### Canonical inventory (VER-08)
- The two test-card suites (`pvr_test_card_provenance`, `pvr_test_card_contract`) are already registered by Phase 28; this phase verifies the inventory is 80 = 58 + 22 and records the pin. If any pin is missing or inconsistent, fix it inside the step, not as a separate prerequisite plan. — **Reversibility:** costly — the count is pinned across `tests/required-suites.json`, `tests/required-controls.json`, `tools/verification.py` `LEDGER_PINS`, `docs/verification.md`, the tier contract and `tests/test_scene_qualification.py`.

### Claim table (QUAL-24)
- One subsection in `docs/verification.md` beside "What is and is not qualified", with three columns: what the visible result proves, what it does not prove, and the test that proves each row. Public text must stay free of PVR/TA rendering, textures, scan-out, frame rate, hardware accuracy and game-compatibility wording.

### Debt triage (QUAL-25)
- Fix the cheap, local Phase 28 Info findings now: probe coordinates (IN-03), qualification registration assertions (IN-04), duplicate manifest helper (IN-05), manifest/header cross-check (IN-09), unused import (IN-10), and the "eight vs nine controls" wording (IN-11). Defer the rest (IN-01, IN-02, IN-06, IN-07, IN-12 and the older v0.7/v0.8 carried items) with an explicit trigger and owner in the debt ledger. Public-text corrections are fixed before FINAL REF.
- `STATE.md` becomes a short current-state page; the long history moves to a milestone archive file under `.planning/milestones/`.

### Exact-artifact qualification (QUAL-26)
- FINAL REF is the final commit SHA. Record the product-only identity pair, Core/loader totals and bounds, the 80-suite inventory, per-configuration check and JUnit hashes, stage seconds, the timeout bound and the Linux record.
- Run the existing Docker portable lane (`tools/linux_portable.py`) in the background and record it; if it is unavailable, record that with a reason rather than claiming a pass.
- Measure the sanitizer tests-stage addition at the phase gate; keep the 180 s bound only if the measured addition fits. If it does not, stop and present the measured cost before changing the bound.
- Independent review (code review on the closeout changes), phase verification, integration audit and milestone audit all run.

### Tag and publication (QUAL-25)
- Create an annotated local tag `v0.9` at FINAL REF. The owner observation is recorded separately as a dated observation, pending or seen; the tag certifies the exact tested artifact and automated evidence, not a human observation. Nothing is pushed, merged or published.

### Decided autonomously
- [Claim table] Q: "Where and in what shape?" → Selected: "One subsection in docs/verification.md beside 'What is and is not qualified', Proves / Does not prove / Proving test" — one docs section.
- [Public text] Q: "How to find overclaims?" → Selected: "Grep public files for the banned wording and fix before FINAL REF" — text edits only.
- [Sanitizer] Q: "Keep the 180 s bound?" → Selected: "Measure the tests-stage addition; keep 180 s only if it fits, else stop and present the measured cost" — measurement plus a conditional gate.
- [Linux] Q: "Run the Linux record?" → Selected: "Run the existing Docker portable lane in the background; record unavailability with a reason if it cannot run" — re-runnable.
- [Qualification] Q: "What to record?" → Selected: "FINAL REF, identity pair, Core/loader totals and bounds, 80-suite inventory, per-config check/JUnit hashes, stage seconds, timeout bound, Linux record" — evidence file.
- [Review] Q: "Independent gates?" → Selected: "Code review on the closeout changes, integration check, verifier and milestone audit" — repeatable.
- [STATE] Q: "History?" → Selected: "Move long history to a milestone archive; keep STATE.md short and current" — file move.
- [Tag] Q: "Form?" → Selected: "Annotated local v0.9; nothing pushed or published" — local tag is deletable.
- [Commit discipline] Q: "How many commits per plan?" → Selected: "At most two (one implementation/test, one docs/SUMMARY), per DOC-01" — bookkeeping stays inside the step.

### Claude's Discretion
- The exact claim-table row wording, the debt-ledger archive filename, and the order of the qualification runs.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- `tools/verification.py` — `LEDGER_PINS`, stage bounds, `check.json`/JUnit evidence, `verification.fingerprint`.
- `tools/linux_portable.py` + `tools/ubuntu24-portable.Dockerfile` — the Linux portable record.
- `scripts/check.sh` — canonical tiered check.
- `tests/test_scene_qualification.py` — inventory/tier assertions.
- `docs/verification.md` — evidence and "What is and is not qualified".
- `.planning/STATE.md` debt ledger table and Blockers/Concerns.

### Established Patterns
- Inventory and ledger pins land in the same commit as the suite registration.
- Evidence is recorded per configuration with `check.json` and JUnit hashes.
- Exact-artifact closeout mirrors `18-HEADLESS-EVIDENCE.md` and the v0.8 FINAL REF record.
- Checks and native lanes run serially and in the background.

### Integration Points
- `.planning/milestones/` archive, `ROADMAP.md` progress, `REQUIREMENTS.md` traceability, `PROJECT.md` milestone close.

</code_context>

<specifics>
## Specific Ideas
- Mirror the v0.8 exact-artifact record shape (`27-CONTEXT.md` and the v0.8 audit) for the FINAL REF qualification.
- Keep the claim table to one screen: every row names a test that actually runs in the canonical check.
- The debt ledger should distinguish fixed / accepted / deferred-with-trigger-and-owner in one table.

</specifics>

<deferred>
## Deferred Ideas
- Fixing the remaining Phase 28 Info findings (IN-01, IN-02, IN-06, IN-07, IN-12) — deferred with triggers.
- The older v0.7/v0.8 carried debt (P18-WR-04, WR-08/09, P19-IN-04, the Linux translated bound, alias/read_bus wording) — deferred with triggers and owner.
- Any push, merge, publication or release — out of scope.

</deferred>
