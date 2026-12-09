# Phase 6 Plan Check

## VERIFICATION PASSED

**Phase:** Interactive Guest Journey  
**Plans checked:** 2  
**Status:** All checks passed; no issues found.

### Goal and requirement coverage

The plans deliver the Phase 6 goal: a scene developer can submit logical input to an original guest and replay guest-produced graphics and PCM with independent device-output evidence. Every Phase 6 requirement is claimed in both plan frontmatters and has specific implementing and verification tasks.

| Requirement | Covering tasks | Status |
|---|---|---|
| INPUT-01 | 06-01 tasks 1, 3; 06-02 task 1 | Covered |
| AUDIO-01 | 06-01 tasks 1, 3; 06-02 task 1 | Covered |
| TIME-01 | 06-01 tasks 1, 3; 06-02 task 1 | Covered |
| API-04 | 06-01 tasks 2, 3; 06-02 task 2 | Covered |
| GUEST-02 | 06-01 task 1; 06-02 tasks 1, 2 | Covered |

### Plan structure and scope

`verify.plan-structure` reports both plans valid. Every task has files, action, verification command, and measurable completion criteria.

| Plan | Tasks | Files listed | Wave | Dependency | Status |
|---|---:|---:|---:|---|---|
| 06-01 | 3 | 9 | 1 | none | Valid |
| 06-02 | 2 | 6 | 2 | 06-01 | Valid |

The plans are ordered correctly. Their shared CMake and suite-inventory edits occur in different waves, and no same-wave plan pair can conflict. Task and file counts are below the documented warning/blocker thresholds.

Calibrated estimate checks: 06-01 is 65,000/100,000 tokens and 06-02 is 35,000/100,000; neither is over budget. Both estimates have **low confidence** because the project has zero completed-phase actuals for calibration, so they are directional rather than precise.

### Locked decisions and technical coverage

All locked decisions D-01 through D-10 have implementing tasks and are not reduced or contradicted. The plans preserve the Phase 5 public layouts, behavior, fixture pins and source identity; they add API revision 5 and exercise valid stale revision 4/3, boolean and foreign-record controls. The plan names `tools/verification.py` as the revision source and tests `tools/measure.py` through its shared validator path; it does not assume a separate revision literal.

The selected Maple path is complete in the plan: one port A/unit 0 GETCOND descriptor with the pinned `0x01000000` function word and literal response bytes; bounded aligned physical-to-P1 translation; complete spans and non-overlap checks; local preflight followed by atomic immediate completion; and explicit stops before partial mutation for unsupported requests.

The selected AICA path uses guest RAM/register provenance and the manufacturer-supported slot-0 PCM16 tuple, including filter-through, unity pitch/envelope/gain/pan/master settings, and zero TL in both disputed locations. It limits direct-send changes to 0/F, covers one-shot and forward-loop half-open sample vectors, and explicitly refuses unsupported modes and active register changes.

Separate copied input, retired CPU work, framebuffer snapshots and bounded audio-sample calls are covered. The plans include zero-count metadata/no-advance behavior, 4096/4097 frame limits, short-capacity and overflow refusals, unchanged outputs/state on refusal, reset, copied ownership, two-instance isolation, split/replay and destruction-order checks. The original guest, literal packet/pixel/sample expectations, causal mutation controls, bounded generated fixture, exact provenance and per-item local-use/redistribution rights are assigned to tasks. Phase 7 host work and Phase 8 qualification work remain deferred as decided.

### Validation and project constraints

All five tasks provide automated commands and stated failure conditions. The phase has a `VALIDATION.md` with a Validation Architecture; the task checks cover required device behavior, generated-binary admission, retained suites, and sequential Release plus isolated Clang Debug ASan/UBSan checks. Project `AGENTS.md` and `.planning/AUTONOMY.md` constraints are respected: portable C and standard-library fixture tooling, no new dependency, no protected/external content, and no publication or hardware claim.

Research Resolution has no open questions to resolve. Architectural Tier Compliance is skipped because `06-RESEARCH.md` has no Architectural Responsibility Map. No `REVIEWS.md` was supplied. Project skill discovery returned no configured plan-checker skills, and no `.codex/skills/` or `.agents/skills/` directory is present.

### Issues

None.

Plans are ready for execution.
