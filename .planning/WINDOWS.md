---
schema_version: 1
open_count: 1
waived_count: 0
fixed_count: 4
total_count: 5
last_updated: 2026-12-10T02:25:31.686Z
---

# Broken Windows Ledger

> Cross-phase defect register. With `workflow.windows_enforce` enabled, `/gsd-ship` blocks while `open_count > 0`.
> Waive with `gsd-tools windows waive <id> "<reason>"` (reason required).
> Mark fixed with `gsd-tools windows fixed <id>`.

| id | phase | kind | file | line | description | status | reason | recorded_at | resolved_at |
|----|-------|------|------|------|-------------|--------|--------|-------------|-------------|
| 1 | 26 | deviation | tests/test_api.c |  | api_contract pins DB_API_REVISION 7; revision 8 sync deferred to plan 26-05 | fixed |  | 2026-12-09T22:12:11.087Z | 2026-12-09T22:23:00.242Z |
| 2 | 26 | deviation | tests/consumer/main.c |  | installed_consumer static-asserts DB_API_REVISION 7; revision 8 sync deferred to plan 26-05 | fixed |  | 2026-12-09T22:12:11.186Z | 2026-12-09T22:23:00.360Z |
| 3 | 26 | deviation | src/dreamblast.c |  | serial/float boot-pr-wrong mutation anchor no longer matches after boot_pr replay; pin sync deferred to plan 26-05 | fixed |  | 2026-12-09T22:12:11.304Z | 2026-12-09T22:23:00.481Z |
| 4 | 26 | deviation | docs/verification.md |  | core_bound public line-count sentence 3003 vs measured 3047; docs update deferred to the Phase 26 docs/inventory plan | fixed |  | 2026-12-09T22:12:11.415Z | 2026-12-09T22:23:00.577Z |
| 5 | 27 | unrun-verify | .planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-02-SUMMARY.md |  | Task 2 automated verify raises KeyError 'executed' on the executed-failed Linux record; 56-suite inventory validated from the JUnit and check-record | open |  | 2026-12-10T02:25:31.686Z |  |

````json
[
  {
    "id": 1,
    "kind": "deviation",
    "phase": "26",
    "file": "tests/test_api.c",
    "line": null,
    "description": "api_contract pins DB_API_REVISION 7; revision 8 sync deferred to plan 26-05",
    "status": "fixed",
    "reason": "",
    "recorded_at": "2026-12-09T22:12:11.087Z",
    "resolved_at": "2026-12-09T22:23:00.242Z",
    "milestone": "v0.8"
  },
  {
    "id": 2,
    "kind": "deviation",
    "phase": "26",
    "file": "tests/consumer/main.c",
    "line": null,
    "description": "installed_consumer static-asserts DB_API_REVISION 7; revision 8 sync deferred to plan 26-05",
    "status": "fixed",
    "reason": "",
    "recorded_at": "2026-12-09T22:12:11.186Z",
    "resolved_at": "2026-12-09T22:23:00.360Z",
    "milestone": "v0.8"
  },
  {
    "id": 3,
    "kind": "deviation",
    "phase": "26",
    "file": "src/dreamblast.c",
    "line": null,
    "description": "serial/float boot-pr-wrong mutation anchor no longer matches after boot_pr replay; pin sync deferred to plan 26-05",
    "status": "fixed",
    "reason": "",
    "recorded_at": "2026-12-09T22:12:11.304Z",
    "resolved_at": "2026-12-09T22:23:00.481Z",
    "milestone": "v0.8"
  },
  {
    "id": 4,
    "kind": "deviation",
    "phase": "26",
    "file": "docs/verification.md",
    "line": null,
    "description": "core_bound public line-count sentence 3003 vs measured 3047; docs update deferred to the Phase 26 docs/inventory plan",
    "status": "fixed",
    "reason": "",
    "recorded_at": "2026-12-09T22:12:11.415Z",
    "resolved_at": "2026-12-09T22:23:00.577Z",
    "milestone": "v0.8"
  },
  {
    "id": 5,
    "kind": "unrun-verify",
    "phase": "27",
    "file": ".planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-02-SUMMARY.md",
    "line": null,
    "description": "Task 2 automated verify raises KeyError 'executed' on the executed-failed Linux record; 56-suite inventory validated from the JUnit and check-record",
    "status": "open",
    "reason": "",
    "recorded_at": "2026-12-10T02:25:31.686Z",
    "resolved_at": null,
    "milestone": null
  }
]
````
