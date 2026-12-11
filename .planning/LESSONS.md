# Workflow and engineering lessons

> Cross-project distillations live in `.planning/wiki/` (the project second brain):
> `cross-project-lessons.md` clusters lessons mined from the sibling emulator projects,
> and `dreamblast-adoption-plan.md` maps them to milestones. This file stays the
> chronological, project-local log.

## Phase 9 delivery and bootstrap

- A first tracer spanning bootstrap supervision, compiler build, guest/Core and
  installed consumer work was too large for one executor handoff: it saved only
  the lock before recovery. Preserve the coherent acceptance criterion, but use
  bounded internal execution slices with concrete saved code/results. Do not
  spend repeated handoffs waiting for a promised artifact.
- Exec session IDs can be agent-scoped. Keep a monitor in the originating agent
  while the parent does disjoint work; do not assume a returned session can be
  polled from another agent or restart an active build to recover ownership.
- Source extraction can be bounded by prevalidated aggregate member bytes.
  Full-tree disk scans per member create quadratic work; even periodic scans
  cost seconds on large trees. Internal build symlinks and disappearing temp
  files are normal: preserve containment while accepting those cases. Test the
  actual observed race before resuming expensive make stages.
- A terminated process-group leader does not prove descendant cleanup. Exercise
  an actual descendant that ignores SIGTERM and assert its heartbeat stops.
- Label unavailable RSS as unavailable. A final disk snapshot is not a measured
  instantaneous peak. Preserve source-build total and successful stage time
  separately so extraction/fix/wait overhead is visible.

## Phase 7

- A shared image renderer can pass while AppKit's flipped view draws it upside
  down. Test the real drawRect path using AppKit's compatible cached bitmap;
  distinguish it from both raw output and an actual-window screenshot.
- Do not interpret the end of an earlier PCM test window as the end of a guest
  loop. Bind callback samples to producer sample indices and distinguish muted
  guest output, copied frames and underrun zero-fill.
- An output callback proves buffer consumption, not audibility. A launcher
  process timeout does not itself terminate an app started by LaunchServices;
  retain an attributable native-process handshake for bounded cleanup.

## Phase 6

- Gate new device-specific fault classification by the selected profile as well
  as the address. Retained tiny profiles must keep their prior unmapped-access
  behavior; test both reads and writes through their original instruction set.
- Reach otherwise impractical counter limits with a small same-source private
  test rather than a public state setter. Keep the counter refusal atomic and
  test the last valid value, zero work and reset.
- A generated-binary cause mutation must stay within the selected instruction
  subset. An unsupported opcode proves refusal, not the intended input effect.

## Phase1

- Validate MVP user-story formatting at roadmap creation, before implementation;
  run user-story.validate for each phase. Format repairs do not reopen accepted scope.
- Research must stop when evidence supports the next plan/test. The narrow source
  pass overran the critical path; require concise durable artifacts first and reuse
  known sources rather than repeat broad audits.
- Recover interrupted agent artifacts before classifying work as lost. The phase1
  researcher and verifier had substantive written artifacts at interruption.
- Scope bounded rereview to concrete fixes. This finished promptly and preserved
  independent evidence without duplicating the full review.
- GSD verify-summary uses textual heuristics: a command in backticks may be parsed
  as a filename, and any failure word below a Verification heading looks like a
  failed self-check. Preserve evidence in an Execution evidence section and put
  the actual Self-Check verdict last; do not hide real failures.
- Keep strict C tests independent of NDEBUG and Python tests isolated from
  PYTHONOPTIMIZE. Original metadata needs checked policy statuses as well as text.
- Never claim a full RAM map/reset/hardware result from this diagnostic window.


- Verification-source identity must include build recipes and admitted data as well
  as language source. Hash every input under the actual source/test/recipe trees,
  excluding generated caches; test mutation of nested consumer CMakeLists too.
- Keep rereview restricted to concrete open findings. Finish reports before
  expanding checks; repeated broad report refreshes can dominate the critical path
  even when native builds/tests are fast. Do not duplicate unchanged evidence.


## Phase5

- Keep raw metadata syntax in the admission boundary: a canonical parsed-object
  pin does not detect contradictory duplicate JSON keys. Reject duplicates before
  computing/validating that pin.
- Enforce input byte caps at read(max+1), before decoding, hashing or regex work.
  A cap checked after read_text/read_bytes protects output size but not ingestion.
- Preserve real generated-binary mutation controls through the actual semantic
  oracle. A prior fixed test sentinel must not hide the intended pixel mismatch.
- Bound handoffs after implementation evidence is complete. Recover committed
  code/substantive artifacts on stalled handoffs; source review and verifier still
  own the independent gate. Keep correction rereviews limited to actual findings.


## Phase 7 delivery critical path

Native builds and regression checks completed in tens of seconds while delegated
verification and repeated contract handoffs consumed minutes each; the earlier
CUA service timeout consumed hours. Measure this orchestration overhead too.
Artifact-first, bounded correction reviews and reuse of verified contracts are
required; do not keep waiting on an unavailable UI service or repeat broad audits.


- Native telemetry must share a declared lifetime. The same audio-state atomics
  survive queue recreation; adding their cumulative snapshots at each disposal
  double-counts consumption. Read lifetime totals once and independently assert
  ring-copied guest frames do not exceed producer output; record zero-fill apart.
- A plan may share requirement IDs with later plans. Completing its implementation
  does not satisfy unimplemented later acceptance criteria; keep milestone-owned
  requirements in progress until independent phase verification.


## v0.3 compiled delivery and qualification

- A source-built compiler is not the feasibility result. Require ordinary original
  compiled C control/data flow and real input-dependent pixel semantics through
  installed and relocated SDK consumers before continuing the milestone.
- Bound tool bootstrap once and retain successful products and terminal budget.
  Subsequent guest builds must never silently renew or repeat the compiler build.
  Current installed-tool attestation is distinct from unrecorded historical bytes.
- Measure metadata rejection order with real tree digest calls before changing it.
  Validate cheap metadata of both components before scanning either tree; retain
  complete positive tree/product checks and actual content-substitution refusal.
- A stale-evidence refusal tracer can exit before later adapter seams. Read the
  actual retained positive/negative row shapes and exercise every adapter boundary
  against real current records early. Independent synthetic fixtures must match
  the producer; a fabricated shared assumption can hide a missing stream or wrong
  filesystem root. Retain both actual process streams where pass semantics use them.
- Artifact roots are API contracts: old native parent child paths are repository
  relative, while scene output paths are run relative. Test with actual files and
  corrupt child PID; labels alone cannot establish correct reader integration.
- macOS install ranlib can change a BSD archive index date. Preserve both exact
  hashes and permit only the observed strict header/date-only relation; never
  normalize all metadata or pretend distinct hashes equal.
- Foreground availability can change after startup. Record own-window transition
  state and refuse unavailable focus without reactivation or semantic success.
  User readiness to click a window is an OS-input prerequisite, not visual UAT or
  permission to force focus. Keep unrelated controls/background smoke inactive.
- Native reproduction must generate its admitted companion resource from checked
  source, not depend on a historical latest-report directory. Reuse unchanged
  current raw evidence after aggregator-only fixes only when all live maps and
  exact identities still validate.
- Final check costs and lifecycle bookkeeping are separate. Freeze source before
  final gates; rerun only affected validation after real findings. Finish archive
  actions before asserting their completion and let the verifier reroot coverage
  paths after the move without rerunning semantic tests for metadata changes.
