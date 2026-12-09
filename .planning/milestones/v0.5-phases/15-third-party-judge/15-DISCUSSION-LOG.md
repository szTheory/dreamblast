# Phase 15: Third-Party Judge - Discussion Log

> **Audit trail only.** Do not use as input to planning, research, or execution agents.
> Decisions are captured in CONTEXT.md — this log preserves the alternatives considered.

**Date:** 2026-12-01
**Phase:** 15-third-party-judge
**Areas discussed:** order and stop gate; CPU split, seam and dispatch; vector lane; ledger pin and baseline; prose identity and link audit; plan shape

No question was put to the owner. The same-day research (`research/V05-PHASE15.md`, with
its adversarial pass) is reused instead of a second specialist fan-out, and its
recommendations are adopted under the standing instruction in `AUTONOMY.md`.

---

## CPU split, seam and dispatch

| Option | Description | Selected |
|--------|-------------|----------|
| Two units plus private header, runtime bus pointer | Judged object is the shipped one | ✓ |
| Link-time bus substitution | Nothing in production; needs the split first | |
| Compile-time test macro | Judges a different binary | |
| Row table with per-instance index | One line per form, profile bits | ✓ |
| Nested switch / linear scan / function pointers | Implicit masks, hot-path cost or line cost | |

## Vector lane

| Option | Description | Selected |
|--------|-------------|----------|
| CTest suites in both tiers plus explicit fetch | Missing corpus fails by name | ✓ |
| New third tier | Policy schema change, many contracts | |
| Lane outside CTest | Gets forgotten | |

## Ledger pin

| Option | Description | Selected |
|--------|-------------|----------|
| Digest plus count history in `verification.py` | Small; catches edits | ✓ |
| Per-entry digests | Better diagnostics, more lines | |
| Count only | Misses edits | |

## Prose identity and link audit

| Option | Description | Selected |
|--------|-------------|----------|
| Drop two prose files from identity, re-run public checks on acceptance | Simple | ✓ |
| Hash prose separately as advisory data | More machinery | |
| Replace vendor links with lower-grade sources | Owner decision, 2026-12-01 | ✓ |
| Keep vendor links as secondary | Declined with the owner decision | |

## Adversarial notes carried forward

- Judging before splitting moves seam code twice; kept because it tests the stop condition cheapest.
- Rules derived from the research reference model can encode its mistakes; each needs a manual citation.
- Pins are tripwires; review is the real gate.
- Removing prose from identity weakens claim binding; closeout review reads the final text.

## Decided autonomously

[auto] [Vector lane] — Q: "Names of the lane commands, script, suites and exclusion rules?" → Selected: "As listed in context; planner may adjust" (reversible technical — decided autonomously: local names with few call sites)
[auto] [Delivery] — Q: "Where do step-zero copies go?" → Selected: "Ignored build-keep-v04 with recorded digests" (reversible technical — decided autonomously: local ignored files)

## Claude's Discretion

None.

## Deferred Ideas

New instruction forms, speed comparison, public limitation wording and wider ledger coverage.
