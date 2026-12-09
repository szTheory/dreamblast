# Phase4 context

Autonomous single-pass choices for VERIFY-02/CI-01/FIT-01/MEASURE-01.

- D-01: Add a host harness that distinguishes pass, semantic mismatch, no semantic
  progress within guest budget, missing output, guest fault, refused request,
  host deadline timeout and harness/protocol failure. Real core cases prove guest
  outcomes; explicit controlled child doubles prove timeout/protocol handling.
- D-02: Cross-check native structured report against declared expected value,
  budget, profile, API and selected build identity. An inconsistent exit/report,
  missing runner or malformed/missing record cannot pass.
- D-03: Keep one canonical scripts/check.sh. Persist configure/build/inventory/test
  durations and validate fresh CTest JUnit against required inventory, refusing
  skipped/disabled/missing/failed evidence. Test the checker with negative samples.
- D-04: Local Release and separate Debug ASan+UBSan checks are authorized. Prepare
  manual-only, explicit opt-in hosted CI definition with GCC Release and Clang
  sanitizer cells; no dispatch/publication/paid resources. No hosted green claim.
- D-05: Measure fixed correct public-API loop work, host process elapsed/call cost,
  peak resident memory where available and canonical-check critical path separately.
  Bind report to exact binaries/archive hashes, profile, fixture and build identity;
  retired instructions are not cycles and timing is not playable performance.
- D-06: Recheck LibFuturo header/contract against delivered API. Still no adoption,
  adapter or sibling writes. Closeout names full-console gaps and concrete playable
  promotion evidence; next milestone execution needs owner scope selection.

No new material owner choice; these complete the selected milestone. Read LESSONS
and avoid broad repeated research or caches/concurrency/dependencies without evidence.
