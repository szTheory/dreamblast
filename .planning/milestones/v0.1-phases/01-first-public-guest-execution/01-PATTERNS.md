# Phase 1 patterns

No production source, build files, test framework, public headers or existing
implementation patterns exist. This is discovery level 1: research already
verified the C17/CMake/CTest candidate, instruction encodings and profile address
context; planning adds no dependency or new external integration.

Follow project-owned AGENTS.md, AUTONOMY.md, Phase 1 context and research.
The plan selects one public C header, one deterministic C core, a separate host
runner, CTest, standard-library Python fixture tooling and a canonical shell
check. Core owns guest state and retired work; host owns files, expectation and
presentation. The ordinary-RAM mailbox is a test protocol, not hardware MMIO.

The three sequential tasks share files and form one wave/one execution plan:

| Task | Needs | Creates or expands | Concrete user outcome |
|------|-------|--------------------|-----------------------|
| 1 | Approved profile and researched opcodes | Header/core/runner/build/guest test | Execute the real guest and inspect 42. |
| 2 | Public API and guest path | Refusal semantics/API tests/check script | Detect invalid input and bounded unsupported stops. |
| 3 | Working runner and canonical check | Authored recipe/manifest/negative controls/docs | Reproduce admitted bytes and detect incorrect or absent results. |

No prior implementation summaries or verification commands exist. Commands are
grounded in files created by the task that first invokes them. There is no graph
or project-specific skill directory. No UI, AI or external service is in scope.
Calibration has zero samples: factor 1, confidence low, raw/calibrated projection
27000 tokens. Every task modifies five files; no same-wave parallel file owner.
