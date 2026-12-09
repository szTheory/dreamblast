# Deferred items

Found during plan 23-05; not caused by it and out of its scope.

1. timer_mutation_lane fails at its first step. tests/test_timer_metadata.py expects the system-memory refusal line
   `if (kind == DB_MEMORY_SYSTEM) return DB_INVALID_ARGUMENT;` exactly once in db_read_memory; the Core has carried
   `if (kind == DB_MEMORY_SYSTEM || kind == DB_MEMORY_HOLLY) ...` since commit 8be1265. Needs the timer metadata anchor
   updated (or the timer lane told about the Holly kind). Owner: next plan that may touch tests/test_timer_metadata.py.
2. The full Holly mutation lane stops at vblank-bits-swapped. The bits group prints a diagnostic line
   (`bits sweep: n=... value=... expected=...`) to stderr before its FAIL line, and tests/mutation_lane.py judges the first
   stderr line. 27 of 28 existing-code mutants are judged killed; this one needs the lane to judge the first FAIL line, or the
   suite to print the diagnostic after it. Owner: 23-06 (it finishes the lane).

Resolved: item 1 by the orchestrator in 888126a, item 2 by plan 23-06 (CHECK_NOTE prints the bits diagnostic after the FAIL line).
  status: acknowledged
