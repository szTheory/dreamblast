# Phase 2 implementation patterns

Discovery level 0: existing public core, build and tests; no new library/API dependency. Graph context disabled. No configured planner skills. Reuse the supplied bounded research rather than reopening source selection.

| Planned file | Closest existing pattern | Required convention |
|---|---|---|
| header/core | include/dreamblast/dreamblast.h; src/dreamblast.c | Opaque machine, copy inspection, explicit status/stop distinction, full preflight before mutation |
| tests/test_cpu.c | tests/test_api.c | NDEBUG-independent CHECK, original uint16_t words converted explicitly to little-endian bytes, public API only |
| tests/test_cpu_metadata.py; cpu.json | tests/test_guest.py; mailbox.json | Python -I, hashlib/JSON admission, fixed independent expectations, separate checked rights statuses |
| CMakeLists.txt; scripts/check.sh | Existing strict targets and inventory | db_strict, TIMEOUT20, required enabled suites, empty-suite rejection |
| README.md | Current diagnostic profile/API table | Experimental revision, bounded rules, direct public sources, no hardware-accuracy claim |

Public interface additions: append DB_STOP_LOAD_FAULT and DB_STOP_ILLEGAL_SLOT; db_snapshot gains uint32_t pending_branch and branch_target; experimental DB_API_REVISION becomes2. Existing stop values and existing API signatures remain unchanged. Inspection is an observation, not a persisted snapshot format.

Task dependency graph: tracer creates captured branch continuation and CPU test executable → selected-operation/fault expansion → provenance/inventory/documentation. Shared core/tests force sequential tasks within one wave-1 plan. Each task changes at most five files. Calibration factor1/confidence low (zero samples); raw projection22000 tokens.
