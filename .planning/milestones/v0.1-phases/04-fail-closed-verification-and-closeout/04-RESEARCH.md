# Phase4 bounded source checks

2026-11-09. Existing native runner emits structured successful guest outcomes and
exit0/2/3/4; it needs selected identity/API/work-unit fields for host corroboration.
The canonical script checks registered names but does not yet prove none were
skipped during execution or record stage durations. Package tests are the current
slowest suite. Reuse proven code; no new runtime dependency is needed.

## Current primary evidence

- [CTest manual](https://cmake.org/cmake/help/latest/manual/ctest.1.html): JSON inventory,
  output-JUnit and no-tests error support permit separate discovery/run validation.
  Use only existing minimum3.26 features, not newer latest-doc additions.
- [Clang ASan](https://clang.llvm.org/docs/AddressSanitizer.html) and
  [UBSan](https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html): compile/link
  address,undefined instrumentation and no-recover undefined policy. Static core
  sanitizer link requirements must propagate to independent installed consumers.
- [GitHub workflow syntax](https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax):
  manual dispatch, explicit job gate, read-only checkout permission, bounded job
  timeout and two justified matrix profiles. No remote exists or dispatch is authorized.
- Current local LibFuturo header/contract hashes remain the initial values in
  research/SOURCES.md. Buttons-only input, contiguous load and synthetic/frame/NES
  time enums remain; no Dreamcast profile or general analog/disc source interface.
  This is local primary-source evidence, not a public upstream verification.

## Recommended verification architecture

Share pure host verdict/inventory/JUnit validators across canonical driver and
harness contract tests via explicit file loading under Python -I. Actual runner
cases:42 pass, wrong expectation, changed guest, bounded BRA loop with no mailbox
progress, unsupported FPU and malformed image. Controlled children: sleep past a
short declared deadline, no output, nonzero harness failure, invalid/inconsistent
JSON, foreign build identity. None of these doubles qualify emulation.

Require known enabled suites in inventory and matching executed JUnit test cases
with no skip/error/failure. Remove stale report before CTest. Negative samples must
prove missing/disabled/skipped/failed/empty evidence is rejected, not simply inspect
validator source. Preserve detailed child errors without silently counting them.

Measure one known BRA/NOP loop through public API, with literal PC/counter/pending
state invariant held constant and exact binary/content identity. Host process
elapsed includes startup; do not call it pure API latency. Report that limitation
and memory-unit/platform availability. Timings identify current critical path;
retain distinct package failure coverage rather than add speculative caching.

## Resolved scope

No unanswered prerequisite. No stable ABI, hardware/cycle/console boot, playable
software or hosted-CI evidence follows. License/visibility/publication and next
milestone remain separate owner boundaries.
