# Phase 8: Scene Qualification and Closeout - Context

**Gathered:** 2026-11-10
**Status:** Ready for planning

<domain>
## Phase Boundary

Qualify the delivered original controller-driven scene and native host with useful
automated evidence, exact-artifact measurements and a focused opt-in CI lane.
Meet VERIFY-03, CI-02 and MEASURE-02; preserve the full Dreamcast goal and record
what this narrow direct-load scene leaves out. No new machine, game, hardware,
dependency adoption, publication, paid run or later milestone is selected.
</domain>

<decisions>
## Implementation Decisions

### Evidence and useful failure controls
- **D-01:** Keep guest progress/input/raw pixels/raw samples, real AppKit responder/production drawing, actual Audio Queue consumption, actual-window capture and loopback as separate observations. Required native seams must execute and pass. Unavailable optional observations never count as passes.
- **D-02:** Extend the existing run-scoped native driver and independent scene consumer; reuse current semantic/identity negatives. Add narrowly scoped failing-only controls for absent guest input response and blank/missing output through the actual semantic oracle, retaining the normal positive path.
- **D-03:** Preserve meaningful wrong pixel/sample, timeout, stale/foreign identity, missing artifact and harness-error controls. Each must fail for its independently expected named reason; generic nonzero, a deleted PASS flag, or mocked-positive callbacks cannot qualify.
- **D-04:** Add a bounded own-window capture availability observation using nonprompting CGPreflightScreenCaptureAccess. When authorized and supported, use system ScreenCaptureKit to capture only Dreamblast's own window and independently inspect stable canvas pixels. Denied/unsupported/no eligible window is unavailable. A capture that runs but has wrong pixels or times out is executed_fail. Never request permission, capture other content, alter OS settings, retry CUA or substitute the AppKit view cache for actual-window pixels. Loopback is explicitly not attempted for quiet tests; no audibility claim.

### Recurring verification and delivery cost
- **D-05:** Keep sh scripts/check.sh canonical and portable. Register the GUI-free host-driver tests and useful qualification-record guards in the required CTest inventory. Preserve every existing suite and all fresh-execution/JUnit/source/artifact checks.
- **D-06:** Add a separate default-false manual native-host CI input and repository-variable gate, read-only token and pinned checkout. Native CI invokes the full native package journey once, with explicit desktop/audio prerequisites and honest unavailable/failure results. Do not launch hosted CI, create remotes or enable automatic triggers. No report/app/fixture/screenshot upload is selected because redistribution/publication authority is unresolved.
- **D-07:** Record actual stage and wall times before optimizing. Reuse proven Core build identity and avoid repeated installation/configuration or duplicate commands where distinct coverage survives. Do not add caches, dependencies, speculative concurrency or broad matrices. Local times are not hosted cost results.

### Artifact-bound measurements and adopter fit
- **D-08:** Produce a scene-specific qualification record from a fixed public-API replay plus actual native smoke. Keep the v0.1 diagnostic measurement intact. Bind current check report/JUnit, recursive verification source, guest source/encoder/manifest/binary, Core source/config/archive/installed package, host source/executable/bundle, compiler/configuration and fresh run/PID identities; refuse missing/stale/drifted evidence.
- **D-09:** Report requested/completed retired SH-4 instruction work, raw sample frames/bytes/digest, framebuffer snapshot count/geometry/stride/format/digest and independent semantic outcome separately. Actual callback consumption and producer totals are separate. Host monotonic interval and check critical path have declared boundaries; no hardware cycles, timed frames/FPS, clock relation or accuracy score is inferred.
- **D-10:** Measure peak RSS inside the actual native app with getrusage(RUSAGE_SELF), retaining raw/native units and normalized bytes plus PID/executable identity. Do not measure the LaunchServices launcher or claim whole-machine memory. Missing measurement reports unavailable with reason and cannot supply a memory pass.
- **D-11:** Keep the native API; current read-only LibFuturo header/contract hashes are unchanged and no truthful Dreamcast profile/time mapping exists for the delivered independent work/snapshot/sample calls. Record concrete control/format/media/timing/reset fit without adopting or editing the sibling. Stable ABI remains unselected.
- **D-12:** Finish fresh Release and isolated sanitizer checks, independent code/security/UI-scope review and verifier-owned retained-regression notes/fingerprints for affected Phases5–7. Audit and locally archive/tag v0.2 after all selected criteria pass. Publication/license and next milestone scope remain owner boundaries. Routine human UAT is unnecessary.

### Agent discretion
The owner explicitly requested coherent automatic recommendations after role-based
fan-out. These selected decisions synthesize three focused independent artifacts,
including adversarial security, testing, native UX, DevOps/cost, measurement and
adopter lenses. This is the autonomous smart-discuss variant of discuss-phase;
no repeated acceptance prompt is needed for reversible choices inside this scope.
Implementation detail may simplify the record/commands while preserving all units,
negative controls, identity checks, privacy/rights boundaries and honest limits.
</decisions>

<canonical_refs>
## Canonical References
- .planning/ROADMAP.md — Phase8 four success criteria and full Dreamcast rolling path.
- .planning/REQUIREMENTS.md — VERIFY-03, CI-02, MEASURE-02.
- .planning/AUTONOMY.md and AGENTS.md — authorization, small dependencies, useful automation and bounded reviews.
- .planning/research/PHASE8-QUALIFICATION-DECISION.md — evidence matrix, capture primary references and negatives.
- .planning/research/PHASE8-CI-DECISION.md — current official GitHub guidance and measured check stages.
- .planning/research/PHASE8-MEASUREMENT-DECISION.md — units, native RSS source and read-only current LibFuturo fit.
- .planning/phases/07-native-scene-host/07-UI-SPEC.md — approved native interface; preserve it.
- .planning/phases/07-native-scene-host/07-VERIFICATION.md and 07-EVIDENCE.md — retained real OS integration evidence and limits.
</canonical_refs>

<code_context>
## Existing Code Insights
- tools/check_host.py already owns bounded process/LaunchServices lifecycle, strict JSON, install/relocation and before/after manifests. Extend it; avoid a parallel native runner.
- tools/macos/SceneHost.m, SceneHost.h and host_selftest.m supply production event/draw/audio paths and narrowly failing-only seams. Keep callbacks allocation-free and machine-free.
- tests/host-consumer/scene_contract.c supplies independent literal replay and wrong-pixel/sample variants. Original guest stays484bytes and APIrevision5; no Core source change is required.
- tests/test_host_check.py has portable strict-driver controls; CMakeLists.txt and tests/required-suites.json own recurring inventory.
- tools/measure.py, tools/check.py, tests/test_measure.py and docs/measurement.json provide exact-artifact patterns. Keep diagnostic output historical and add a scene record rather than relabel it.
- .github/workflows/check.yml is manual opt-in only; native desktop/audio availability is not promised by hosted runner labels.
</code_context>

<specifics>
## Specific Ideas
Keep no human visual/listening judgment in this phase. The owner made the Mac
available and full native focus checks passed. CUA previously stalled for hours;
do not retry it. Use only bounded own-app capture with nonprompting preflight.
The phase adds qualification/telemetry, not a new user-facing workflow or redesign.
</specifics>

<deferred>
## Deferred Ideas
Hardware/cycle accuracy, full SH-4/FPU/MMU/cache/exceptions, 3D, full AICA/ARM/DSP,
boot/media/VMU, source-built homebrew, additional hosts and playable retail support
remain future scope. Audio loopback, publication/redistribution/license, paid or
physical tests, stable ABI and LibFuturo adoption are not selected.
</deferred>
