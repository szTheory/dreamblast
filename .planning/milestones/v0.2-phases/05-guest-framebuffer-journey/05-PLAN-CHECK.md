## ISSUES FOUND

**Phase:** 05 — Guest Framebuffer Journey  
**Plans checked:** 2  
**Status:** 0 blockers, 1 warning

### Coverage and structure

- Roadmap requirements: PROFILE-02, CPU-04, VIDEO-01, API-03, and RIGHTS-02 are all claimed and mapped to executable tasks across 05-01/05-02. Phase-relevant PROJECT.md constraints are represented.
- Context: D-01 through D-07 are implemented in plan actions; no deferred Phase 6/7 capability or publication/redistribution claim is added.
- Both plans pass `verify.plan-structure`: 05-01 has 3 complete tasks; 05-02 has 2. Dependencies are acyclic and consistent (05-01 Wave 1; 05-02 Wave 2, depends on 05-01). No same-wave plan pair exists.
- Scope: 8 and 6 distinct files; neither exceeds file/task thresholds. Calibrated estimates are 36,000 tokens (36% of 100,000) and 18,000 (18%); both have low confidence because the project has no completed-phase actuals.
- Guest-origin, freshness, bounds, CPU/bus fault atomicity, caller-output atomicity, independent pixel expectations, fixture recipe/source/rights admission, and final Release plus isolated Clang ASan/UBSan coverage are specified concretely. Each of the five automated task commands has a non-empty `<fails_when>` direction.
- Architectural Responsibility Map check skipped: phase RESEARCH.md has no such map. Research-resolution check skipped: no Open Questions section. AGENTS.md constraints are respected.

### Warning

**1. [task_completeness] Every revision-sensitive protocol validator has a negative control for an otherwise valid stale-revision record.**

- Plan: 05-01, Task 2.
- Evidence: the task requires revision-3, foreign-revision, and boolean-revision records to fail, and updates both `tools/verification.py` and `tools/measure.py`. Its file list includes `tests/test_harness.py` but omits the existing `tests/test_measure.py`; the latter currently checks a boolean `api_revision` mutation but has no otherwise-valid revision-3 benchmark control. The action does not identify another test that exercises `measure.validate_benchmark` with that stale record.
- Example fix (non-binding): include a stale-revision benchmark control in the planned verification scope, such as extending `tests/test_measure.py`, and assert rejection at API-revision validation.

### Structured Issues

```yaml
issues:
  - plan: "05-01"
    dimension: "task_completeness"
    severity: "warning"
    required_property: "Every revision-sensitive protocol validator has a negative control for an otherwise valid stale-revision record"
    description: "Task 2 requires stale revision-3 records to fail and changes tools/measure.py, but its files omit tests/test_measure.py; the current test only mutates api_revision to boolean and no other planned test is identified for a valid stale-revision benchmark record."
    task: 2
    fix_hint: "Add a stale-revision benchmark control to the verification task scope and assert that the measurement validator rejects it at API-revision policy validation."
```

### Recommendation

One warning requires revision before the plan gate passes. The planner should make the measurement validator's stale-revision negative control executable and traceable; then re-run this review.

## Orchestrator refinement before execution

The warning was resolved in the executable plan by explicitly assigning
 tests/test_measure.py as Task2's fifth file and requiring otherwise-valid
revision4 benchmark records mutated to stale3, boolean revision and foreign
identity to reject. Structure validation still passes with no errors/warnings.
No blocker remains; implementation review/verifier will check actual execution.
The original independent finding above is retained as history.
