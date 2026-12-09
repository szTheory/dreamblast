# Phase 16: First Outside Program - Discussion Log

> **Audit trail only.** Do not use as input to planning, research, or execution agents.
> Decisions are captured in CONTEXT.md — this log preserves the alternatives considered.

**Date:** 2026-12-01
**Phase:** 16-first-outside-program
**Areas discussed:** forms; profile and exit; memory and devices; host serial path and API revision; fetch, rights and tiers; verification; plan shape

No question was put to the owner. The same-day research (`research/V05-PHASE16.md`, with its adversarial pass) is reused; the roadmap already named the
API revision and the profile as expected work. Recommendations are adopted under `AUTONOMY.md`.

---

## Instruction forms

| Option | Description | Selected |
|--------|-------------|----------|
| Add the 15 forms the program executes | Smallest set that runs the program | ✓ |
| Add all 17 so the whole image decodes | Widens the phase for code no run reaches | |

## Profile and exit

| Option | Description | Selected |
|--------|-------------|----------|
| Stop code at a sentinel return address | New stop, retires nothing, split-stable | ✓ |
| Reuse fetch fault | Reads as a crash | |
| Sentinel in low RAM | Resembles a loader, a lost check would execute memory | |
| Return address zero | A null call would look like success | |

## Memory and devices

| Option | Description | Selected |
|--------|-------------|----------|
| Exact accepted values, everything else refused | Matches earlier Maple and AICA practice | ✓ |
| Any defined harmless bit | Claims more than is tested | |

## Host serial path

| Option | Description | Selected |
|--------|-------------|----------|
| Core-owned buffer, drain call, stop on full | Lossless, drain timing changes only call results | ✓ |
| Drop with a sticky flag | Output depends on drain timing | |
| Callback | Reentrancy | |
| Read through observer memory | Opens a P4 observer | |
| Stay at revision 5 | Hides new public behavior | |

## Fetch and tiers

| Option | Description | Selected |
|--------|-------------|----------|
| Explicit fetch, offline build and admit, local-toolchain tier | Nothing downloaded committed | ✓ |
| Portable run from committed words | Amounts to committing the binary | |

## Adversarial notes carried forward

- Instant drain passes guests that overrun the real FIFO; name it transmit capture and list the gaps.
- Accepted cache write looks like cache support; the sentinel is not a loader.
- The retired count and device order come from one reader of one listing; a second reader confirms before code.
- A return alone proves little; check the greeting, count and R0.

## Decided autonomously

[auto] [Delivery] — Q: "Names of the fetch/admission commands, suite names and record files?" → Selected: "Planner's choice following the Phase 15 patterns" (reversible technical — decided autonomously: local names with few call sites)
[auto] [Verification] — Q: "Where to keep the second-reader record of expected values?" → Selected: "A committed phase-directory note and the committed literals file" (reversible technical — decided autonomously: documentation only)

## Claude's Discretion

None.

## Deferred Ideas

Remaining integer forms; C test programs; serial receive, timing and FIFO.
