---
phase: 18-real-c-debt-and-closeout
reviewed: 2026-12-04T00:00:00Z
depth: standard
files_reviewed: 24
files_reviewed_list:
  - tools/linux_portable.py
  - tools/ubuntu24-portable.Dockerfile
  - tools/gcc_torture.py
  - tools/gcc_torture_run.c
  - tools/throughput.py
  - tools/verification.py
  - tools/check_paced_host.py
  - tools/qualify_paced.py
  - tools/macos/paced/CMakeLists.txt
  - tests/test_gcc_torture.py
  - tests/test_gcc_torture_stubs.c
  - tests/test_linux_portable.py
  - tests/test_outside_program.py
  - tests/test_paced_host.py
  - tests/test_throughput.py
  - tests/serial_capture.c
  - tests/fixtures/sh4/torture_stubs.c
  - tests/fixtures/sh4/torture_stubs_selfcheck.c
  - tests/fixtures/sh4/torture_start.S
  - tests/fixtures/sh4/torture.ld
  - CMakeLists.txt
  - docs/verification.md
  - docs/compiled-guest.md
  - README.md
findings:
  critical: 1
  warning: 10
  info: 6
  total: 17
status: issues_found
---

# Phase 18: Code Review Report

**Reviewed:** 2026-12-04
**Depth:** standard
**Files Reviewed:** 24
**Status:** issues_found

## Summary

I read the tools, fixtures and CMake changes in full. I read `test_gcc_torture.py`, `test_linux_portable.py`, the head of `test_throughput.py`, and the CI workflow. I only skimmed `test_paced_host.py` and `test_outside_program.py`, and I did not read `docs/compiled-guest.md` beyond a grep.

`necessity-review.md` was not loaded, so no necessity classification was made and the `necessity:` key is omitted.

The C runner (`gcc_torture_run.c`), the SH-4 start, exit and abort bridge, the linker script and the stubs look sound. The defects are in the Python orchestration, mostly in `tools/linux_portable.py` error handling and in the validators that decide what counts as qualified evidence.

One BLOCKER is the known `buildx_config` NameError. It has a worse effect than the known note suggests (see CR-01).

## Critical Issues

### CR-01: `_prepare_image` cleanup raises NameError, masks real failures and burns the first attempt

**File:** `tools/linux_portable.py:455`
**Issue:**
- `shutil.rmtree(buildx_config, ...)` in the `finally` references an undefined name. The scratch directory is held in `build_environment['BUILDX_CONFIG']`.
- This is not only a cleanup bug. A NameError is not a `Refusal`, `OSError` or `SubprocessError`.
- On the success path the identity file `image.json` is already written, then the NameError escapes `run()` and `main()` as a traceback. No result record is written.
- Before `_prepare_image` is called, `run()` has already written the "attempt starting" preflight (line 737). So `preflight_exists` becomes true. The `first.json` guard (line 722) then refuses any later `first.json`. The one-shot first-attempt record is consumed with no evidence.
- On the failure path, an image build error is raised as `Refusal` from `command_text`. The `finally` then replaces it with NameError. The `image_build_failed` / `base_image_unavailable` classification in `run()` can never be reached for a build failure.
- `tests/test_linux_portable.py` never calls `_prepare_image`, so no test covers this.

**Fix:**
```python
    finally:
        shutil.rmtree(build_context, ignore_errors=True)
        shutil.rmtree(build_environment['BUILDX_CONFIG'], ignore_errors=True)
```
Also add a control that monkeypatches `command_text` and runs `_prepare_image` through both the success and failure paths.

## Warnings

### WR-01: Timeout and missing-docker failures are misclassified; `except TimeoutError` is dead code

**File:** `tools/linux_portable.py:198-206, 743-762`
**Issue:**
- `command_text` converts `TimeoutError` and `OSError` into `Refusal`. The `except TimeoutError` clause in `run()` therefore never fires for the `docker info`, `pull` or `build` calls.
- A hung daemon yields the message "process time limit exceeded". The substring test (`'daemon' in reason.lower()`, `'pull' in reason`) does not match it, so it is recorded as `image_build_failed`.
- A missing `docker` binary yields `[Errno 2] No such file or directory: 'docker'`. It is also recorded as `image_build_failed`.
- `bounded_process` can raise `subprocess.TimeoutExpired` from the final `process.wait`. `command_text` does not catch it, and `run()` does not catch it either. It reaches `main()` as exit 1 with no record.
- `x86_translation_unavailable` and `container_start_failed` in `REASON_CODES` are never produced.

**Fix:** Have `command_text` raise a `Refusal` subclass that carries a `reason_code`. Catch `subprocess.TimeoutExpired` alongside `TimeoutError`. Set the code at the failing call site (`docker info` gives `docker_daemon_unavailable`, `pull` gives `base_image_unavailable`, `build` gives `image_build_failed`) instead of matching message text. Delete the unused codes or produce them.

### WR-02: A recorded image that has since been removed bricks the lane

**File:** `tools/linux_portable.py:399-419`
**Issue:**
- If `image.json` exists, `_image_inspect(image_id)` is called. When the image has been pruned, `docker image inspect` fails and raises `Refusal`.
- There is no fallback to rebuild. Every later run is recorded as `image_build_failed`, until someone hand-deletes `image.json`.
- A mismatch of a recorded field also hard-fails rather than rebuilding.

**Fix:** Treat "image not present locally" as a cache miss and rebuild. Keep the hard refusal only for an identity mismatch of an image that does exist.

### WR-03: `run` exits 0 for every outcome, and the preflight swallows all exceptions

**File:** `tools/linux_portable.py:725-735, 849-871`
**Issue:**
- Every return path in `run()` is `return ..., 0`. A failed portable check, an unavailable record and a passing run are indistinguishable by exit status.
- `except Exception` around `preflight()` records programming errors (`KeyError`, `TypeError` and so on) as `preflight_blocked` "unavailable". That hides defects in the tool.
- A caller that trusts the exit code would treat a blocked or failed run as success.

**Fix:** Return nonzero for `unavailable` and for an `executed` record whose `exit_status` is nonzero. Narrow the preflight handler to `Refusal` and `OSError`.

### WR-04: The "portable" Linux lane depends on retained full-tier artifacts and hard-coded counts

**File:** `tools/linux_portable.py:35, 277-302`
**Issue:**
- `preflight` is mandatory. It requires `build-phase14/.paced-owner.json` and `paced-positive.json`, the Phase 9/10/14 guest manifests, and `build-outside-program/serial.s`.
- It also requires exactly 167 vector manifest entries and a hard `CORE_LIMIT = 2517` source-line stop.
- A clean checkout or a CI runner therefore cannot produce an `executed` record. It gets `preflight_blocked`.
- Any legitimate Core growth past 2517 lines blocks the lane. A Phase 18 closeout tool should not break on the next feature.
- `validate_record` also requires `host_machine in ('arm64','aarch64')`. A record from any other approved host is rejected.

**Fix:** Make the retained-input inventory informational for the portable tier. Derive the limit from the phase-entry ref, or drop it. Move the arm64 requirement to a documented parameter.

### WR-05: Portable JUnit validation is weaker than the shared `verification.validate_junit`

**File:** `tools/linux_portable.py:602-611, 685-690`
**Issue:**
- `_junit_summary` only counts `testcase` elements and checks `skipped`, `failure` and `error` children.
- It does not check that testcase names equal the portable inventory, are unique, or have `status="run"`. It does not check the suite-level counters. `verification.validate_junit` checks all of these.
- A report with the right number of arbitrary test names, or duplicates, passes.
- `validate_record` also trusts `check['executed']` for the count comparison.

**Fix:** Call `verification.validate_junit(path, _portable_names())`, or replicate its checks.

### WR-06: One fatal refusal lets the whole torture corpus run to completion before the error surfaces

**File:** `tools/gcc_torture.py:1525-1531`
**Issue:**
- `future.result()` is called inside `with ThreadPoolExecutor(...)`. If it raises, `__exit__` calls `shutdown(wait=True)` with no `cancel_futures`.
- All queued cases (about 1,692 sources, at two levels, with 30 s per child timeouts) still compile and run before the exception propagates.
- Several conditions raise instead of classifying because `_classify_refusal` re-raises unknown reasons. These include `harness_refusal` from an objcopy failure, `oversize_link_map`, `include_escape`, `missing_source_member` and a UnicodeError on a non-UTF-8 include.
- One odd test therefore costs the full lane time and discards its results.

**Fix:**
```python
try:
    for future in as_completed(futures):
        ...
except BaseException:
    pool.shutdown(wait=False, cancel_futures=True)
    raise
```
Also classify per-case harness refusals as `failed` records with a named outcome. Do not abort the lane.

### WR-07: Torture compiles and runs inherit the host environment and stdin

**File:** `tools/gcc_torture.py:896-902`
**Issue:**
- `run_child` passes no `env` and no `stdin`. The cross compiler sees `CPATH`, `C_INCLUDE_PATH`, `GCC_EXEC_PREFIX`, `COMPILER_PATH`, `LIBRARY_PATH`, `TMPDIR` and `SOURCE_DATE_EPOCH` from the host.
- `-nostdinc` does not suppress `CPATH`, which is searched like `-I`.
- The lane claims a closed source closure (`source_include_policy`), and the manifest pins source hashes. A stray `CPATH` can change which header is picked and therefore the outcomes. The record would not show it.
- `tools/linux_portable.py` `bounded_process` also leaves stdin inherited for non-container commands.

**Fix:** Build a minimal environment (`PATH` limited to the retained prefix bin, `LC_ALL=C`, a fresh `TMPDIR`). Pass `stdin=subprocess.DEVNULL`.

### WR-08: Load-dependent outcomes are pinned into the manifest

**File:** `tools/gcc_torture.py:896-925, 1233-1240, 1441-1445`
**Issue:**
- With up to 8 workers, every gcc, ld and runner child has a fixed 30 s wall-clock timeout (`CHILD_TIMEOUT`).
- `harness_timeout` and `harness_output_bound` are mapped to `failed`. They are then pinned by `_case_input_outcome` and compared exactly by `check_record_data`.
- On a loaded host, a slow compile flips a case between `passed` and `failed`/`harness_timeout`. That yields spurious `manifest_drift`, or a pass floor that depends on machine speed.
- A compiler diagnostic over 1 MiB on a compile failure also becomes `failed/harness_output_bound` rather than `skipped/compile_error`.

**Fix:** Classify compile-stage timeouts and output overflows as `skipped` with a distinct outcome. Exclude that class from the exact-match comparison, or require a retry before pinning. Bound guest work by instruction budget rather than wall clock where possible.

### WR-09: `evaluate_selector` gives `!` and `not` lower precedence than `||` and `&&`

**File:** `tools/gcc_torture.py:561-566`
**Issue:**
- The `!` or `not` branch runs first and negates the entire remainder. `! a || b` is evaluated as `!(a || b)`, and `! a && b` as `!(a && b)`. Tcl and DejaGnu bind `!` tighter than `&&` and `||`.
- A `dg-skip-if`, `dg-do` or `dg-xfail-if` selector written this way would skip or run the wrong tests.
- That changes pinned outcomes silently. The 25 directive controls in `tests/test_gcc_torture.py` have no negation case.

**Fix:** Split on `||`, then on `&&`, then handle a unary `!` per operand, so that `!` applies only to the operand it precedes. Add negation controls.

### WR-10: The throughput validator never pins the baseline identity

**File:** `tools/throughput.py:44-45, 113-199`
**Issue:**
- `BASELINE_COMMIT` and `BASELINE_BUILD_IDENTITY` are enforced only while the record is being produced (`qualified_arm`).
- `validate_comparison_record`, which `--validate-record` and the closing check use, accepts any 40-hex commit and any `dreamblast-<64 hex>` identity for the baseline arm.
- `tests/test_throughput.py` demonstrates this: its valid record uses `"1"*40` and `"a"*64` as the baseline.
- A record that compares two unrelated builds, or whose baseline is a different commit, validates as qualified.

**Fix:** In `_validate_arm_pair`, require `arms['baseline']['git_commit'] == BASELINE_COMMIT` and `arms['baseline']['build_identity'] == BASELINE_BUILD_IDENTITY`. Update the test fixtures to the pinned values.

## Info

### IN-01: Stale build identity is not detected for the final arm

**File:** `tools/throughput.py:471-530`
**Issue:**
- `qualified_arm` reads `identity-Release.txt` and `git rev-parse HEAD` from the source checkout. It checks that the source tree is clean.
- It never verifies that the build directory was built from that tree. The identity file is a configure-time hash of the sources. A checkout edited and committed after the last configure produces a record with the new `git_commit` and an old binary and identity.
- The record is validated as consistent.

**Fix:** Recompute the identity inputs (`core_source_paths` hashes) and compare against the build directory's `core-inputs.txt`. Alternatively refuse when any source input is newer than the binary.

### IN-02: GCC archive is verified once and then reopened twice

**File:** `tools/gcc_torture.py:146-168, 173, 297`
**Issue:** The archive is hashed in `verify_archive` and then opened by name again in `safe_archive_index` and `build_archive_source_cache`. A replacement between those steps defeats the SHA-512 admission. The scratch and archive paths are local, so exposure is limited, but the check is meant as a hard gate.
**Fix:** Open the archive once with an fd (O_NOFOLLOW), hash it, then `seek(0)` and give the same stream to `tarfile.open(fileobj=...)`.

### IN-03: Native paced driver `latest.json` is a non-atomic read-modify-write

**File:** `tools/check_paced_host.py:651-663`
**Issue:** `write_latest` reads the file, changes one key and rewrites it. Two overlapping invocations (for example `verify-positive` and `verify-controls`, which the owner may start in the background) can drop each other's pointer. `qualify_paced.py` then refuses with "native latest pointers lack a positive or controls record". The run itself gave no sign of a fault.
**Fix:** Hold an `fcntl.flock` on a lock file around the read and the write.

### IN-04: Dead and duplicate code

**File:** `tools/gcc_torture.py:25, 378, 268-281, 1604`; `tools/linux_portable.py:37-41`; `tools/throughput.py:519,524`
**Issue:**
- `_ARCHIVE_READ_LOCK` and `import threading` are unused.
- `read_member` is reachable only when `source_cache is None`, and the run path always passes a cache.
- The `--level` argument is parsed but never used.
- `REASON_CODES` includes two codes that are never produced (see WR-01).
- `qualified_arm` builds its result dict with the key `'generator'` twice.
- `import shlex` is inline inside `_compile_argv`.

**Fix:** Remove or wire up these items.

### IN-05: Formatting and robustness nits

**File:** `tools/verification.py:395`; `tools/throughput.py:640-641`
**Issue:**
- Two `LEDGER_PINS` tuples share one source line. The `c2eb42...` and `6e33f4...` entries are separated only by spaces, which hides an append-only history entry from review.
- The A/A `run()` path writes its output with a non-atomic `write_text`. It also ignores the exit status of `git()`, so a failed `git status` is reported as `clean: false` rather than an error.

**Fix:** Put each pin on its own line. Use a temp file plus `replace`, and check `returncode` in `git()`.

### IN-06: Stale Linux wording is in the README too, and the stub sanitizer interaction is unverified

**File:** `README.md:198-203`; `docs/verification.md:20-34`; `CMakeLists.txt:192-204`
**Issue:**
- This adds detail to the known stale-docs item. Both README and `docs/verification.md` still say "the final portable run remains pending" and quote 34 passed and 2 failed. The source change (`same_serial_snapshot` in `tests/serial_capture.c`) is already committed. Commit `e297710` is documented as the latest native step. Either run and record the final portable run, or reword so the pending state is tied to a named ref.
- Separate and unverified: `db-gcc-torture-stubs` defines `memcpy`, `strlen` and similar, and `outside_program_contract` is registered in the portable tier. The `clang-sanitizers` CI job (Debug, ASan and UBSan, Linux) therefore links an AddressSanitizer executable that redefines intercepted libc symbols. I could not confirm this builds or runs under Linux ASan. On macOS it is reported to pass. Consider excluding the stub canary from sanitizer builds, or confirm it in the hosted lane.

**Fix:** Update both documents together once the final portable record exists. Build `db-gcc-torture-stubs` without sanitizer flags, or add a Linux sanitizer run to the evidence.

---

_Reviewed: 2026-12-04_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
