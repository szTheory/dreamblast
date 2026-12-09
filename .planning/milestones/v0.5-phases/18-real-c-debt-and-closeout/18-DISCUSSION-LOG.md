# Phase 18: Real C, Debt and Closeout - Discussion Log

> **Audit trail only.** Decisions are captured in 18-CONTEXT.md. This log preserves alternatives and the owner's instruction to apply a coherent recommendation.

**Date:** 2026-12-04
**Phase:** 18-Real C, Debt and Closeout
**Areas discussed:** GCC qualification lane, throughput comparison, debt and closeout

---

## GCC qualification lane

| Option | Description | Selected |
|--------|-------------|----------|
| Separate local lane at -Os and -O0 | Covers two compiler output shapes without slowing routine canonical checks; pass floor starts from the first fully classified run. | ✓ |
| Both levels in the canonical full check | Automatically enforces the floor but ties ordinary full checks to the large retained GCC archive. | |
| Separate -Os-only lane | Cheaper, but drops tests available only under -O0 and misses an optimization shape. | |

**User's choice:** The user asked to discuss all areas, synthesize recommendations and apply them.
**Notes:** The link census is a ceiling, not a pass count. The lane must name all skips/failures, never count a skip as a pass, hash sources and includes, keep GCC source and binaries out of the repository, and describe the result as same-compiler integration evidence.

---

## Throughput comparison

| Option | Description | Selected |
|--------|-------------|----------|
| Keep all three Phase 15 workloads and report each separately | Preserves the only directly comparable pre-dispatch set; avoids hiding workload-specific changes. | ✓ |
| Compare only the two scene-profile workloads | Narrows the claim but drops the diagnostic workload from the existing baseline. | |
| Add an aggregate result | Compact headline but requires arbitrary weighting and can hide a regression in one workload. | |

**User's choice:** The user asked to discuss all areas, synthesize recommendations and apply them.
**Notes:** Use at least 10 paired old/new runs of 500 million instructions per sample, with matching Release flags on the same host and no pass threshold. The current runner expects revision 6 even for the revision-5 baseline and does not verify flags; fix both before recording. Under 5% means not measurable, not proof of no change.

---

## Debt and closeout

| Option | Description | Selected |
|--------|-------------|----------|
| Use the owner-approved Ubuntu 24.04 image and keep the claim bounded | Build from official Ubuntu base/packages, record image/tool identities, run the portable tier and describe the translated x86-64 result only. | ✓ |
| If that route fails, record unavailable and leave QUAL-09 open | Preserves the approved environment boundary and reports the requirement honestly. | ✓ |
| Expand to native arm64, hosted CI or older native lanes | Adds claims and evidence outside this phase and needs new scope/authority. | |

**User's choice:** The user asked to discuss all areas, synthesize recommendations and apply them.
**Notes:** Reconcile public guest counts, profile limits, build-directory names and measurement data; explicitly retain the unrun 216-byte and 484-byte native lanes and own-window key check as unqualified. Run the current paced native lane in the background during final qualification. Older v0.4 debt items listed as out of scope stay deferred.

---

## The agent's Discretion

The owner instructed the agent to select and apply a coherent recommendation. Local helper names, manifest organization and plan slicing may follow current project patterns while preserving the captured boundaries.

## Deferred Ideas

No new ideas were introduced. Existing v0.4 debt listed as out of scope remains deferred.
