# Dreamblast autonomous workflow

Prepared 2026-11-09. The owner requested the established emulator-project
setup pattern. This carries forward routine autonomous GSD progress, portable
C, source-grounded milestone research, a rolling roadmap, automated evidence
and releases when ready and authorized. It does not select a first milestone.

## Initialization and milestone work

Use `$gsd-new-project --auto @.planning/bootstrap/PROJECT-SEED.md` for an
uninitialized project. After GSD creates and validates its roadmap, use
`$gsd-autonomous` for the selected milestone. Later milestones use the installed
new-milestone flow, then autonomous execution within the selected scope.

At each milestone discussion, read current decisions, state, roadmap,
requirements, lessons, source, tests, CI and qualification gaps. Recheck only
sibling/LibFuturo evidence that can change the decision. Research independent
questions across hardware, API/host/media, verification/rights, performance,
security and user value. Use subagents only when the active session authorizes
them and independent work saves time; otherwise work inline. For lightweight
Codex delegation, prefer GPT-6 Luna with xhigh reasoning; reserve stronger
synthesis/review for consequential tradeoffs. Include an adversarial pass and
stop adding research when it no longer changes the recommendation or test.

Distinguish accepted direction, reversible defaults, proposals and open material
choices. Recommend a concrete path with evidence and practical consequences.
Ask only where the answer changes scope, authority, risk, cost, an irreversible
action or a required milestone boundary. Once authorized, carry the selected
phase through implementation, appropriate local builds/tests, CI, review, fixes
and bounded retests. Runtime length alone is not an approval gate. Preserve
specific resource caps, no-retry rules and unresolved safety stops.

Keep a rolling roadmap toward playable rights-cleared Dreamcast software and
broader accuracy/performance. Narrow diagnostic milestones are sequencing,
not a permanent product ceiling. Consider native API quality and LibFuturo fit
from initial architecture; require actual consumer evidence for adoption.

## Verification and efficiency

Owner update, 2026-11-09: use these defaults for every discussion and verification
phase, including future milestones. The owner authorized specialist subagents and
automatic adoption of coherent recommendations within selected scope.

### Discussion and decision synthesis

- Enumerate the decisions that can change the phase outcome. Fan out independent
  questions across relevant stakeholder roles: emulator/CPU/device architecture,
  rendering/audio/input, native API/host, product/adopter usability, rights,
  security, testing, performance and delivery as applicable. Pick relevant lenses;
  unrelated technologies and roles add no value.
- Compare viable alternatives, concrete examples, tradeoffs, failure modes,
  anti-patterns and lessons from this project or other ecosystems. Verify material
  external claims against reputable primary sources, preferably current upstream
  documentation/specifications. Label inferred or unknown behavior.
- Give one focused context question to each subagent and concise written findings
  first. Run an adversarial pass on the combined recommendation. Reuse agents and
  existing evidence; fan out further only where unresolved questions can change
  the design or verification. Stop at diminishing returns, then synthesize one
  coherent recommendation per decision and apply it within authorized scope.
- Prefer a small, attributed local implementation or permissible copy over a new
  dependency when it stays understandable and maintainable. A necessary dependency
  is acceptable after checking provenance, license, tree size, maintenance, build
  and runtime consequences. Record the reason; keep trees small and flat.

### Automation and delivery defaults

- Shift useful verification into planning and the first implementation tracer.
  Prefer automated integration, end-to-end, smoke and seam checks with independent
  semantic expectations and negative controls. Aim for zero routine manual UAT;
  ask the owner only for observations that cannot be obtained usefully by tools.
- Automate as far as it yields useful feedback. Temporary probes and local scripts
  are appropriate; retain CI checks when their recurring value justifies their
  cost. Avoid tests that merely mirror implementation or pointless automation.
- When a later phase changes shared files covered by an earlier phase, use fresh
  retained regression evidence to verify its affected criteria, add a clearly
  dated regression note and refresh verifier-owned fingerprints. Do not reopen
  settled discussion/planning solely because the old fingerprint is stale. A
  missing criterion or failed regression is a real gap and must be resolved.
- Record each verification result, limitation and selected remedy in phase
  artifacts. Consult that evidence next time instead of reopening settled choices
  or repeating the same manual handoff. Scope repeated review to changed behavior
  and concrete findings; preserve meaningful independent verification.
- During and after each CI run, and while preparing release/CD steps, inspect the
  measured critical path, duplicate builds/setup/fetches, matrix coverage and
  avoidable serialization. Apply evidence-supported efficiency improvements that
  preserve coverage; do not add speculative caches, dependencies or concurrency.
- Phase approval covers required local builds, checks, review fixes and bounded
  retests. Continue across the selected milestone automatically. Ask only for a
  new material consequence, authority boundary or unavoidable human observation.

- Establish one canonical local check aligned with required fast CI. Add tests
  at useful seams: component, deterministic headless guest, public API,
  installed/relocated package and host integration as those boundaries exist.
- Use fresh isolated state, named profiles, fixed logical input at guest-time
  boundaries, bounded execution, semantic guest progress and separate machine
  time, video, audio and host-presentation observations.
- Add meaningful negative controls: wrong expected result, missing output,
  malformed input, timeout, guest failure and harness failure. Report missing,
  skipped and unsupported evidence honestly. Hash agreement proves repeatability,
  and differential emulation proves agreement, not original hardware accuracy.
- Admit each fixture with exact source/revision, build recipe/toolchain,
  content digest, boot/profile prerequisites, expected-result source and rights
  for code, assets, generated binaries and redistribution. Do not infer all
  those rights from a repository's top-level license.
- Measure emulator throughput, latency, memory and CI critical path separately.
  Hold correct results constant. After each CI run inspect duplicate builds,
  setup/fetches, unnecessary matrix cells and slow jobs; optimize measured cost
  without losing distinct failure coverage. Avoid speculative caches/dependencies.
- At closeout keep main green, triage PRs, record remaining limits, update roadmap
  and lessons, and target a release of the exact tested artifact when rights,
  license, visibility, qualification and publication authority permit. Software
  versions and GSD milestone labels are distinct.

## Material boundaries

License, repository visibility, first publication and release channel remain
open owner decisions. No protected firmware, games, saves or SDK material may
be committed or redistributed without documented permission. Physical hardware,
owner-held files, paid services/budgets, destructive actions and materially new
risk need their own applicable authority. Initial setup does not authorize any
of them, sibling modifications or a new milestone's execution. Continue useful
local work within scope while a separate publication/qualification gate is open.


## Delivery time correction — 2026-11-10

The owner flagged ten hours of elapsed work and asked whether the workflow was
spinning. Track workflow/review waiting alongside build/test cost. Prioritize a
concrete durable artifact early in each delegated handoff; keep later reviews
limited to real findings and changed acceptance criteria. Reuse current verified
research/contracts and source-bound evidence. Do not let repeated planning,
status checks or unavailable computer-use services consume the delivery path.
Stop an unproductive handoff, preserve its artifacts and resume with a narrowly
specified output. Preserve meaningful independent gates and explicit safety stops.


Phase8 execution uses one executor at a time on its local agent safety branch,
with workflow.use_worktrees=false explicitly recorded. Both plans edit shared
native/driver files and depend sequentially; no concurrent source mutation needs
worktree fan-out. The existing branching_strategy:none remains unchanged. This
reduces dispatch overhead while retaining independent read-only review contexts.

## Fresh-context milestone entry

For a new milestone, use `$gsd-new-milestone` with the restart brief in
[NEXT-MILESTONE.md](NEXT-MILESTONE.md), then `$gsd-autonomous` after scope and the
roadmap are selected and validated. The brief carries the owner's discussion
fan-out, primary-source research, flat-dependency, useful automated verification,
CI/release efficiency and bounded-delivery preferences across context resets.

## Shared computer correction — 2026-11-10

Launch automated apps/tests in the background by default. A specific real
foreground requirement must be explained before activation and bounded; a timeout
alone does not justify taking focus. The owner confirmed availability for the
Phase 10 own-window native keyboard/reset check. That narrow authorization does
not make unrelated automation foreground by default. Preserve CUA/privacy stops.


## Standing new-milestone routine — 2026-11-23

Owner instruction, applies to every `$gsd-new-milestone` without being re-asked:

1. Refresh the rolling roadmap in ROADMAP.md (near/mid/long-term priorities,
   ordered with dependency reasoning) and select the next immediate milestone.
2. Fan out specialist subagents for an upstream game plan of the selected
   milestone: all relevant role lenses, pros/cons/tradeoffs, patterns,
   anti-patterns, footguns, lessons from other ecosystems, primary sources, an
   adversarial pass, then one coherent recommendation per decision. Stay upstream
   of GSD: do not do discuss/plan/execute work; list decisions discuss-phase must
   still confirm. Save findings under .planning/research/.
3. Prefer a small attributed copy over a new dependency; keep trees flat. Run
   cheap consistency checks before long suites and look for bottlenecks early.
4. End the milestone-start handoff with the exact post-`/clear` command that runs
   the whole milestone end to end (`$gsd-autonomous`).
