# Phase 29: Claim Table, Debt and Exact-Artifact Closeout - Discussion Log

> **Audit trail only.** Do not use as input to planning, research, or execution agents.
> Decisions are captured in CONTEXT.md — this log preserves the alternatives considered.

**Date:** 2026-12-10
**Phase:** 29-claim-table-debt-and-exact-artifact-closeout
**Areas discussed:** Debt triage scope, Tag timing

---

## Debt triage scope

| Option | Description | Selected |
|--------|-------------|----------|
| Fix cheap Info, defer rest | Fix the six cheap local Phase 28 Info findings; defer the rest with triggers/owners. | ✓ |
| Defer all, fix public text | Defer all 11 Info findings and older debt; fix only public-text and doc errors. | |
| Fix everything fixable | Include older deferred items; largest scope. | |

**User's choice:** "follow ur recs" → Fix cheap Info findings, defer the rest with explicit triggers and owners.
**Notes:** Bounded extra work; keeps closeout from becoming a cleanup milestone.

---

## Tag timing

| Option | Description | Selected |
|--------|-------------|----------|
| Wait for observation, then tag | Tag only after the owner records seen/not-seen. | |
| Tag now, observation pending | Tag at FINAL REF; the observation stays a separate dated record. | ✓ |
| You decide | — | |

**User's choice:** "You decide" → Tag at FINAL REF with the observation recorded separately as pending.
**Notes:** The tag certifies the exact tested artifact and automated evidence; the human observation is asynchronous and does not move the tag. Nothing is pushed or published.

---

## Decided autonomously

[auto] [Claim table] — Q: "Where and in what shape?" → Selected: "One subsection in docs/verification.md, Proves / Does not prove / Proving test" (reversible technical — one docs section)
[auto] [Public text] — Q: "How to find overclaims?" → Selected: "Grep public files for banned wording and fix before FINAL REF" (reversible technical — text edits)
[auto] [Sanitizer] — Q: "Keep the 180 s bound?" → Selected: "Measure; keep only if it fits, else stop and present the measured cost" (reversible technical — measurement plus conditional gate)
[auto] [Linux] — Q: "Run the Linux record?" → Selected: "Run the Docker portable lane in the background; record unavailability with a reason" (reversible technical — re-runnable)
[auto] [Qualification] — Q: "What to record?" → Selected: "FINAL REF, identity pair, totals/bounds, inventory, hashes, stage seconds, timeout, Linux record" (reversible technical — evidence file)
[auto] [Review] — Q: "Independent gates?" → Selected: "Code review, integration check, verifier, milestone audit" (reversible technical — repeatable)
[auto] [STATE] — Q: "History?" → Selected: "Archive long history; keep STATE.md short" (reversible technical — file move)
[auto] [Tag] — Q: "Form?" → Selected: "Annotated local v0.9; nothing pushed or published" (reversible technical — local tag)
[auto] [Commit discipline] — Q: "Commits per plan?" → Selected: "At most two, per DOC-01" (reversible technical — bookkeeping inside the step)

## Claude's Discretion

- Exact claim-table wording, the debt archive filename, and the order of the qualification runs.

## Deferred Ideas

- Remaining Phase 28 Info findings and older v0.7/v0.8 debt — deferred with triggers and owner.
- Any push, merge, publication or release.
