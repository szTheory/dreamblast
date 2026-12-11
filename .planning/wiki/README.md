# Planning wiki (project second brain)

High-signal, provenance-tagged distillations that outlive a session. This is not a
spec and not a source of record. Each page links the files and sources it came from
and says how fresh it is. Re-read the primary sources before turning anything here
into a requirement or a support claim.

| Page | Purpose |
|---|---|
| [cross-project-lessons.md](cross-project-lessons.md) | Engineering lessons mined from sibling emulator projects, clustered by subsystem |
| [owner-cross-project-advice-2026-12-09.md](owner-cross-project-advice-2026-12-09.md) | Owner-supplied advice, verified claim by claim against this repo, with adopted/adapted/rejected and pending owner decisions |
| [dreamblast-adoption-plan.md](dreamblast-adoption-plan.md) | Which lessons to adopt now, next, or watch, mapped to Dreamblast milestones |

## Conventions

Label every claim with its evidence class:

- `[S]` source fact — stated in a primary source or committed code
- `[O]` project observation — something this project measured or witnessed
- `[I]` inference or recommendation
- `[U]` unknown — not established, do not treat as fact
- `[D]` owner decision

Each page ends with a Provenance line naming its inputs, date and confidence. Update a
page in place when evidence changes and note the date; do not append duplicates. Never
record protected content, private paths, credentials, or user firmware/game inventories.

## How this wiki is used

- At milestone scoping: read [dreamblast-adoption-plan.md](dreamblast-adoption-plan.md)
  for the items due in that milestone.
- During phase planning: pull the relevant cluster from
  [cross-project-lessons.md](cross-project-lessons.md) into the phase context; cite the
  original sibling path when a lesson drives a plan decision.
- At closeout: add any new observation as an `[O]` line with its date rather than
  rewriting history.

## Provenance

Inputs: six read-only surveys of sibling emulator projects (2026-12-10), plus owner-supplied
cross-project advice dated 2026-12-09 verified against this repository. Confidence: medium —
the surveys read committed docs, planning artifacts and source but did not execute the
sibling test suites. Sibling repository names and paths are deliberately omitted per the
owner's provenance rule; no private workspace locator appears in this wiki.
