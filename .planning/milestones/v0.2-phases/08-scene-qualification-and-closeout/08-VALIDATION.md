---
phase: "08"
slug: scene-qualification-and-closeout
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-11-10"
---

# Scene qualification validation strategy

Preserve all existing twelve required portable suites. Add portable native-driver
and qualification-record controls to the actual required inventory. Required guest
and OS seams must execute; optional capture/loopback availability stays separate.
No routine human UAT is required. The planner maps every concrete task below before
execution; completion flags require fresh executed evidence after the last source edit.

## Commands and feedback

| Scope | Command / contract |
|---|---|
| Portable recurring gate | sh scripts/check.sh |
| Focused driver | python3 -I tests/test_host_check.py |
| Native complete | python3 -I tools/check_host.py --stage all --build-dir build |
| Instrumented portable | DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON |
| Instrumented native | python3 -I tools/check_host.py --stage package --build-dir build-sanitize --config Debug |
| Record guard | python3 -I tests/test_scene_qualification.py; GUI-free required scene_qualification_contract CTest suite |
| Native bounds | Own process deadline, bounded output/read/capture; no CUA or permission prompt |
| Feedback goal | Warm portable and focused native commands under60seconds based on prior measured runs; missing/slow evidence cannot become success |

## Sampling obligations

- First tracer emits a real scene record from the independent public consumer and
  real native seams; refusal controls exist before success acceptance expands.
- Fixed input/work/sample/snapshot replay checks independent literal values;
  retired instructions, raw sample frames, snapshots, callback consumption,
  monotonic host interval and self-process RSS retain distinct fields/units.
- Wrongpixel/sample, blank/missing frame, absent input response, timeout, stale
  identity, missing artifact and harness failure each have a named independent
  expected failure reason; positive controls still execute the true native path.
- Denied/unsupported optional capture is unavailable; exercised capture with wrong
  pixels or timeout fails. Neither unavailable nor skipped is counted as passed.
- Reports bind current recursive source/recipes, workflow, check/JUnit, guest,
  Core/config/archive/installed package and host app/executable/bundle before/after.
- Native RSS comes from RUSAGE_SELF and actual appPID, not LaunchServices open.
- Real callback remains preallocated/lockfree and never calls Core/UI or waits.
- Canonical inventory/JUnit rejects missing, skipped, duplicate or empty coverage.
- CI definition is manual/defaultfalse plus repo gate, minimum permissions/pinned
  checkout; no hosted run/upload/publication is part of local acceptance.
- Both final profiles run sequentially after source edits. Reuse proven Core
  identity/install work and do not repeat unchanged checks per assertion.
- Later shared-file changes require dated retained-criteria evidence and verifier
  fingerprint refresh for Phases5–7, without reopening settled planning.

## Coverage sources

| Source | Owner/evidence |
|---|---|
| VERIFY-03; Roadmap criteria1–2 | Layered scene report and independent real semantic/control paths |
| CI-02; criterion3 | Actual required inventory, canonical check and gated native definition |
| MEASURE-02; criterion4 | Exact scene record, native interval/RSS and check stage cost; current LibFuturo fit |
| CONTEXT D01–04 | Required-vs-optional observations, real negatives and capture permission/privacy |
| CONTEXT D05–07 | Portable recurrence, gated CI and measured duplicate-work reduction |
| CONTEXT D08–11 | Exact artifacts, separate units, actualprocess memory and unselected adoption |
| CONTEXT D12 | Fresh profiles, independent gates, retained evidence and local milestone archive |
| UI baseline | Existing sixteen measurable native truths; no UI redesign/capture status leak |
| Security | Plan threat model maps evidence forgery, bounded input/process/capture, own-window privacy, dependency/export and publication boundaries |

## Executable task map

The two plans run sequentially because both extend the same existing native driver
and record validator. No scaffold-only wave is needed: 08-01 Task 1 creates its
GUI-free guard before running the real record-producing tracer. Tests use parser
fixtures only for guard behavior; positive qualification always executes the
independent consumer and native path.

| Task | Wave | Requirement | Automated verification | Completion evidence |
|---|---|---|---|---|
| 08-01 T1 real scene record tracer | 1 | VERIFY-03, MEASURE-02 | python3 -I tests/test_scene_qualification.py; python3 -I tools/check_host.py --stage all --build-dir build | Fresh fixed replay/native scene record; canonical check/JUnit bound before/after; one proven Core build |
| 08-01 T2 native telemetry and actual oracle negatives | 1 | VERIFY-03, MEASURE-02 | Same focused guard and native aggregate commands | Input suppression/blank/missing output named semantic failures; actual callback, work/output counters, native interval and RUSAGE_SELF RSS |
| 08-01 T3 portable recurring controls | 1 | CI-02, VERIFY-03 | sh scripts/check.sh | All original twelve suites plus host_driver_contract and scene_qualification_contract execute with fresh complete JUnit |
| 08-02 T1 own-window capture tracer | 2 | VERIFY-03 | Focused record guard and native aggregate | Real own-window pixels or honest unavailable; attempted error/wrong pixels/timeout fails; unchanged UI |
| 08-02 T2 opt-in native CI and limits | 2 | CI-02, MEASURE-02 | python3 -I tests/test_scene_qualification.py; sh scripts/check.sh | Actual workflow policy assertions and portable checks; no hosted run/upload; documented exact units and LibFuturo fit |
| 08-02 T3 final current evidence | 2 | VERIFY-03, CI-02, MEASURE-02 | Release aggregate; isolated sanitizer canonical; Debug package command listed above | Final exact reports, cost spans and dated affected-criteria matrix; parent-owned independent gates remain explicit |

Native --stage all runs the canonical check exactly once and validates/reuses its
current Core archive/configuration identity. It then installs/builds/runs the
existing native package journey once. Debug --stage package requires the fresh
preceding isolated sanitizer report and does not reconfigure its cache. This
contract supplies the canonical report on the native CI path without duplicate
Core builds. Source manifests include the workflow and selected documentation;
generated records remain outside source hashing to avoid self-reference.

## Multi-source coverage audit

Every selected item is covered; deferred hardware/media/playable expansion,
loopback, publication, stable ABI and LibFuturo adoption are excluded as explicitly
unselected. D-12's independent verdict/archive work is parent-owned after final
executor evidence, so its owner is visible rather than an executor claiming its
own review passed.

| Source | Item | Task / owner | Status |
|---|---|---|---|
| GOAL | Automated scene qualification and artifact-bound measurements for owner judgment | 08-01 T1–3; 08-02 T1–3 | COVERED |
| GOAL | Criterion 1: layered guest/native seams and optional observation honesty | 08-01 T1–2; 08-02 T1 | COVERED |
| GOAL | Criterion 2: all named meaningful negatives | 08-01 T1–3; 08-02 T1 | COVERED |
| GOAL | Criterion 3: canonical recurrence, opt-in native CI, measured delivery cost | 08-01 T1/T3; 08-02 T2–3 | COVERED |
| GOAL | Criterion 4: exact units/artifacts and remaining hardware/adopter limits | 08-01 T1–2; 08-02 T2–3 | COVERED |
| REQ | VERIFY-03 | 08-01 T1–3; 08-02 T1/T3 | COVERED |
| REQ | CI-02 | 08-01 T1/T3; 08-02 T2–3 | COVERED |
| REQ | MEASURE-02 | 08-01 T1–2; 08-02 T2–3 | COVERED |
| RESEARCH | Extend existing driver/independent consumer; real first record; no parallel stack | 08-01 T1 | COVERED |
| RESEARCH | Exact fixed replay units/raw outputs; actual callbacks; no new Core API/guest | 08-01 T1–2 | COVERED |
| RESEARCH | Self-only RSS, actual app PID/executable, native monotonic boundaries | 08-01 T2 | COVERED |
| RESEARCH | Strict bounded artifacts/source/check/JUnit freshness and semantic controls | 08-01 T1–3 | COVERED |
| RESEARCH | All twelve existing suites plus GUI-free recurring guards | 08-01 T3 | COVERED |
| RESEARCH | Nonprompting system own-window capture/private framework/availability | 08-02 T1 | COVERED |
| RESEARCH | Separate manual/default-false native lane and repository gate/no upload | 08-02 T2 | COVERED |
| RESEARCH | Reuse proven Core identity, measured cost/nested spans, no speculative caches | 08-01 T1; 08-02 T2–3 | COVERED |
| RESEARCH | Historical diagnostic result and read-only current LibFuturo non-fit | 08-01 T1; 08-02 T2 | COVERED |
| RESEARCH | Fresh profiles and verifier-owned retained regression updates | 08-02 T3; parent independent verifier | COVERED |
| CONTEXT | D-01 required/optional evidence layers | 08-01 T1–2; 08-02 T1/T3 | COVERED |
| CONTEXT | D-02 reuse real paths and failing-only input/output controls | 08-01 T1–2 | COVERED |
| CONTEXT | D-03 named oracle/timeout/identity/artifact/harness negatives | 08-01 T1–3 | COVERED |
| CONTEXT | D-04 own-window preflight/capture and quiet unattempted loopback | 08-02 T1 | COVERED |
| CONTEXT | D-05 canonical twelve-plus inventory and fresh JUnit | 08-01 T3 | COVERED |
| CONTEXT | D-06 manual repository-gated native CI/no hosted execution/upload | 08-02 T2 | COVERED |
| CONTEXT | D-07 actual costs and evidence-supported duplicate-work reduction | 08-01 T1/T3; 08-02 T2–3 | COVERED |
| CONTEXT | D-08 exact scene record/artifacts/check/source identities | 08-01 T1; 08-02 T3 | COVERED |
| CONTEXT | D-09 independent work/sample/snapshot/callback/host/check units | 08-01 T1–2; 08-02 T2–3 | COVERED |
| CONTEXT | D-10 actual native RUSAGE_SELF RSS and unavailable honesty | 08-01 T2; 08-02 T3 | COVERED |
| CONTEXT | D-11 native API/current read-only LibFuturo fit/no adoption | 08-02 T2 | COVERED |
| CONTEXT | D-12 fresh profiles, independent reviews/verifier/regressions/local closeout | 08-02 T3 evidence; parent review/verifier/audit/archive/tag | COVERED |

## Inherited UI truth map

08-02 T1 preserves every row; 08-02 T3 ties final real native assertions to each
row for independent UI-scope review/verifier evaluation. Existing Phase 7 oracles
are retained rather than replaced by new cosmetic tests. Optional actual-window
capture supplements the populated canvas observation only when executed.

| UI truth from 08-UI-CONSIDERATIONS | Final native evidence obligation |
|---|---|
| E1 empty | No guest image before first frame/after reset; waiting or specific failure reason |
| E1 loading | Starting scene text and no stale image during initialization/reset |
| E1 error | Frame/guest/API failure clears image; audio-only failure preserves valid video and reports audio status |
| E1 populated | Independent full-frame black background/green-red tile/orientation, 4:3 aspect and nearest sampling |
| E1 long-text | Fixed complete canvas accessibility label; no arbitrary canvas text |
| E2 loading | Reset disabled within synchronous restart; no overlapping restart |
| E2 error | Reset remains available for recovery and never labels stale output current |
| E2 long-text | Complete Reset label/focus visible at minimum size |
| E3 overflow | All bounded status templates including longest operation/code fit 480-point row |
| E3 long-text | Finite copy only; no raw paths/fixture/arbitrary errors |
| E4 overflow | Exact keyboard map and Reset fit minimum 512-point content width |
| E4 long-text | Complete fixed keyboard map with accessibility exposure |
| E5 loading | Native controls remain usable while bounded startup returns to event loop |
| E5 error | Native close remains available; safe ordered queue/storage shutdown |
| E5 overflow | Native titlebar behavior and complete content-strip recovery at minimum size |
| E5 long-text | Fixed Dreamblast title; no fixture path/arbitrary content |

Also retain ordinary Space/R key dispatch, first-responder/Tab accessibility,
neutral focus loss/regain, standard geometry, quiet queue-only audio wording and
clean close. Capture adds no product copy/control/focus change, and its diagnostic
status remains local. UI checker approved this unchanged contract; final UI review
still evaluates changed source against current executed evidence.

## Independent closeout ownership

After 08-02 final evidence, the parent runs independent code/security/UI-scope
review, resolves accepted findings with bounded retests, dispatches the independent
verifier, and ensures affected Phase 5–7 criteria have dated fresh regression notes
and verifier-owned refreshed fingerprints. Only after selected criteria pass does
the parent audit and locally archive/tag v0.2. No executor authors those verdicts;
publication/license/remote release and next milestone require their owner boundary.

## Completion record

Draft: executor records exact commands, useful RED/GREEN failures, current reports,
stage timings and artifact identities in08-EVIDENCE.md. Independent verification
checks actual requirement behavior and report guards before marking this passed.

## Plan 08-02 execution checkpoint

This strategy remains `draft` and non-compliant until fresh native evidence and
independent closeout checks complete. Task 1 capture and Task 2 CI/documentation
guards are implemented. The final reporting fix passed the focused suite and
fresh Debug sanitizer canonical inventory (14/14). The latest current-source
Release aggregate passed its canonical stage but its installed native child
failed the foreground availability guard: the window was visible, not key, and
the application was inactive. No valid current-source scene qualification
record was written. The earlier Debug package attempt failed serialization
before producing a valid scene record; its native output is not accepted.

The executor is paused before further native launches pending owner-confirmed
Mac availability. Run the exact Release aggregate and Debug package-only commands
in `08-EVIDENCE.md` sequentially once available. Until then, current-source
native scene/capture evidence is missing; parent-owned review, verifier,
Phase 5–7 dated regression notes, audit, archive and tag remain outstanding.


## Current final execution evidence — 2026-11-10

The owner made the Mac available. After the final timestamp review correction,
Release aggregate, isolated Debug canonical and Debug native package all pass.
Both profiles execute14required portable suites. Both scene records have21required
passing observations and2unavailable capture checkpoints (permission denied with
nonprompting preflight). Focus, actual drawing/callbacks, semantic negatives and
separate process/scene boundaries qualify. See final section08-EVIDENCE.md.
Independent correction review, verifier-owned retained regression/fingerprints and
milestone audit/archive remain parent-owned; execution flags alone do not close them.


## Validation verdict

All executable task obligations are satisfied by the final reviewed-source records
in08-EVIDENCE.md. Independent code review is clean and UI review24/24; no manual UAT
is required. Earlier foreground checkpoints are historical and resolved by the
owner's availability reply and final passing native runs. The independent verifier
still owns Phase5–7 retained-regression notes/fingerprints and the Phase8 goal verdict.
The security closeout ledger is updated by the orchestrator after that verdict.


## Closeout coverage reconciliation — 2026-11-10

The independent verification and retained-regression records confirm every selected
requirement has an executable behavioral test in the fresh fourteen-suite profiles
and applicable real-native journey. No missing, partial or manual-only requirement
was found. The validation lifecycle label is reconciled to validated for the
milestone scanner; test/implementation content and prior evidence are unchanged.

## Validation Audit 2026-11-10

| Metric | Count |
|---|---|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |
