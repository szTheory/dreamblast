---
phase: 28-visible-result-native-scene-host-and-pvr-test-card
reviewed: 2026-12-10T19:56:26Z
depth: standard
files_reviewed: 18
files_reviewed_list:
  - CMakeLists.txt
  - docs/verification.md
  - tests/fixtures/sh4/pvr_test_card.json
  - tests/fixtures/sh4/test_card_pattern.json
  - tests/required-controls.json
  - tests/required-suites.json
  - tests/test_pvr_test_card.c
  - tests/test_pvr_test_card_contract.py
  - tests/test_pvr_test_card_fixture.py
  - tests/test_scene_qualification.py
  - tools/check_test_card_host.py
  - tools/encode_pvr_test_card.py
  - tools/macos/CMakeLists.txt
  - tools/macos/SceneHost.h
  - tools/macos/SceneHost.m
  - tools/macos/testcard_selftest.m
  - tools/test_card_oracle.py
  - tools/verification.py
findings:
  critical: 0
  warning: 1
  info: 11
  total: 12
  necessity: 0
status: issues_found
---

# Phase 28: Code Review Report

**Reviewed:** 2026-12-10T19:56:26Z
**Depth:** standard
**Files Reviewed:** 18
**Status:** issues_found

## Summary

Iteration 3 is the final pass over the second fix pass (`62bda0f`, `90873fb`). Both requested warnings are closed without regression, and the consequential digest/manifest updates are internally consistent. I reproduced the portable evidence and the two fail-closed paths; I did not rerun the native AppKit lane (it needs a visible own window, and the committed native record is dated by design).

Confirmed closed:
- **WR-13** — `tests/test_pvr_test_card.c:95` now uses only `count > capacity / 2U`. Both call sites pass `sizeof(image)` for a real `uint8_t image[DB_SCENE_IMAGE_MAX + 1U]` buffer (`:301, :305-306, :336`), so `count <= capacity / 2 <= SIZE_MAX / 2` keeps `count * 2` in range and the removed disjunct was unreachable. `db-pvr-testcard` rebuilds cleanly from the edited source, and the contract suite's nine controls are unchanged.
- **WR-14** — `_admit` now rejects a non-object manifest, a missing/non-object `binary`/`expectation`, an empty/non-list `frames` array, a non-object first frame, and non-object `source`/`encoder`/`pattern_spec`/`oracle` records with `DriverError("IDENTITY_MISMATCH", ...)` (`tools/check_test_card_host.py:124-148`). The last-resort `except Exception` (`:480-484`) records `status: "failed"` / `HARNESS_ERROR`. I reproduced all four malformed shapes (each returned `IDENTITY_MISMATCH`) and a synthetic `ZeroDivisionError` (returned `failed`/`HARNESS_ERROR`, with the same terminal status written to `report.json`).

Digest and pin consistency (all verified this pass):
- `source.sha256` in `tests/fixtures/sh4/pvr_test_card.json:6` is `3459e2fd…6f9483`, which equals `shasum -a 256 tests/test_pvr_test_card.c`.
- The canonical manifest digest is `b08cf74e…be0e4`, equal to `REVIEWED_MANIFEST_SHA256` in `tests/test_pvr_test_card_fixture.py:23`.
- `tests/test_pvr_test_card_fixture.py build-p28/db-pvr-testcard` prints the 12 ledgered `CONTROL` lines plus `PASS: pvr_test_card_provenance` (13 ledger lines total).
- `tests/test_pvr_test_card_contract.py build-p28/db-pvr-testcard` prints the nine `CONTROL` lines plus `PASS`.
- `tests/required-controls.json` is unchanged: raw SHA-256 `cb5e4b74…c074`, 659 entries, matching the enforced `LEDGER_PINS` entry (`tools/verification.py:731`). `tests/test_evidence_contract.py` passes `ledger-controls=16/16`.
- `tests/test_scene_qualification.py` passes 22 tests; `tests/test_linux_portable.py` passes 41 controls.
- The documented 284-byte guest digest `50580e90…d07fc1` is unaffected because the WR-13 edit changed only a comment and an unreachable guard.

Hard constraints hold: no `src/`, `include/` or `loader/` change in the fix range; `DB_API_REVISION` is `8` (`include/dreamblast/dreamblast.h:40`); `tools/check_host.py` is unchanged in the fix range; the only `SceneHost.m` changes are the guarded `snapshotSourceRevision` property (`:140-147`), the guarded assignment (`:685-687`) and the guarded accessor (`:1439-1448`), all inside `#ifdef DB_TESTCARD_HOST`.

One warning remains: a residual in the same fail-closed contract as WR-14, but raised from the `finally` block rather than the guarded `try`, so the new last-resort handler cannot cover it (`WR-15`). The eleven Info findings below still hold.

## Warnings

### WR-15: The report write in `finally` escapes as a traceback when the run directory is unavailable

**File:** `tools/check_test_card_host.py:414-415`, `tools/check_test_card_host.py:485-489` (via `tools/compiled_artifact.py:80-88`)
**Issue:** `run()` sets `run_dir` before `run_dir.mkdir(parents=True, exist_ok=False)`. If that `mkdir` fails (a read-only build directory, a stale regular file at `testcard-host-check/runs`, or a full disk), the `OSError` is caught and the report is set to `failed` — but the `finally` block then calls `common.write(run_dir / "report.json", report)` into a directory that does not exist. `tempfile.mkstemp(dir=path.parent)` raises, and because the exception is raised from `finally` after the handler already returned, the new `except Exception` (`:480-484`) cannot catch it. The CLI exits with a traceback, prints no JSON and no `FAIL:` marker, and leaves no report. I reproduced both variants: a regular file at `testcard-host-check/runs` gives `NotADirectoryError`, and a `chmod 555` build directory gives `FileNotFoundError`, each escaping `run()` and `main()`. This is the same "build-path error must fail closed" class as WR-11/WR-14; the fix closes the malformed-manifest path but not this one.
**Fix:** Do not let the terminal write escape. Wrap it and keep the structured result:

```python
finally:
    report["durations_seconds"]["total"] = round(time.monotonic() - start, 3)
    if run_dir is not None:
        try:
            common.write(run_dir / "report.json", report)
        except OSError as error:  # destination unavailable; still return the structured result
            print(f"report write failed: {error}", file=sys.stderr)
```

## Info

### IN-01: Contract suite checks the guest size but not its digest

**File:** `tests/test_pvr_test_card_contract.py:105`
**Issue:** The positive run asserts `len(guest.read_bytes()) == manifest['binary']['size']` but not the SHA-256. A source edit that changes guest content without changing its length would not be caught by this suite alone (the provenance suite pins the source/case digest). Unchanged.
**Fix:** Also compare the generated guest's SHA-256 to `manifest['binary']['sha256']`.

### IN-02: C harness does not verify a supplied `--fixture` against the admitted image

**File:** `tests/test_pvr_test_card.c:188-205`
**Issue:** `read_fixture` bounds the file by size but accepts any content up to `DB_SCENE_IMAGE_MAX`; it does not verify the admitted 284-byte digest. A caller can run the harness against a different image and only the frame/descriptor checks (if an oracle is supplied) will notice. Unchanged.
**Fix:** When `--fixture` is supplied, verify size and SHA-256 against the admitted binary (or document that the harness is a raw runner and the Python suite owns identity).

### IN-03: Provenance probe check ignores probe coordinates

**File:** `tests/test_pvr_test_card_fixture.py:259-267`
**Issue:** `check_literal_probes` compares the set of palette/sentinel words in `case_probe_pixels` to the spec, but not the `x`/`y` coordinates. A changed probe coordinate would still pass the provenance; only the C harness/oracle comparison would catch a resulting wrong read. Unchanged.
**Fix:** Also pin the expected `(x, y)` per probe (or derive them from the spec) in the provenance check.

### IN-04: Scene-qualification inventory guard does not assert the new CTest registrations

**File:** `tests/test_scene_qualification.py:334-337`
**Issue:** The guard asserts the `add_test` regexes for `host_driver_contract` and `scene_qualification_contract` only. The `pvr_test_card_provenance`/`pvr_test_card_contract` registrations are covered by the canonical inventory check but not by this focused guard, so a future CMake deletion of those `add_test` lines would still leave this unit test green. Unchanged.
**Fix:** Add the two new `add_test` regexes (and their timeout membership) to the guard.

### IN-05: `_manifest_digest` duplicates `check_host.manifest_digest`

**File:** `tools/check_test_card_host.py:81-84`
**Issue:** The driver reimplements the manifest digest already available as `launch_services.manifest_digest` (`tools/check_host.py:683`). Two implementations must stay byte-compatible; a future change to one silently changes the recorded identity semantics. Unchanged.
**Fix:** Call `launch_services.manifest_digest` instead of the local copy.

### IN-06: Non-macOS returns failed (1) rather than unavailable (77)

**File:** `tools/check_test_card_host.py:417-418`, `tools/check_test_card_host.py:469-484`, `tools/check_test_card_host.py:502-509`
**Issue:** `sys.platform != "darwin"` raises `DriverError("UNAVAILABLE", ...)`, which the generic `DriverError` handler records as `status: "failed"` and `main` returns 1. The `unavailable` status and the 77 exit code exist for exactly this case. Unchanged.
**Fix:** Return 77 (and `status: "unavailable"`) for the non-macOS case, or remove the unused category.

### IN-07: Output-bound inconsistency in the driver report

**File:** `tools/check_test_card_host.py:409`, `tools/check_host.py:318`
**Issue:** The report records `limits.output_bytes = 1024 * 1024`, but the LaunchServices child collector caps combined output at 262144 bytes. The recorded limit does not describe the native launch path. Unchanged.
**Fix:** Record the actual per-path limits (or use the same cap).

### IN-09: Manifest profile/register values are not cross-checked against the header/Core

**File:** `tests/fixtures/sh4/pvr_test_card.json:20-34`, `tests/test_pvr_test_card_fixture.py:43-69`
**Issue:** `EXPECTED_PROFILE` and `EXPECTED_REGISTERS` are pinned to literals in the test, not derived from `include/dreamblast/dreamblast.h` or the Core. If the public scene constants or PVR decode changed, the manifest could stay "correct" while describing a different machine; only the guest/frame contract would notice a behavioural change. Unchanged.
**Fix:** Derive the profile/register expectations from the public header (or add a cross-check that the manifest's load/entry/VRAM constants match the header).

### IN-10: Unused `os` import in the native driver

**File:** `tools/check_test_card_host.py:16`
**Issue:** `import os` is never used in the file (all path work uses `pathlib`, and the shared helpers own process creation). The WR-14 fix did not remove it. An unused import is dead code and can mask a missing direct use.
**Fix:** Remove `import os`.

### IN-11: Contract PASS line says "eight named negative controls" while nine run

**File:** `tests/test_pvr_test_card_contract.py:145`, `tests/required-controls.json` (the `pvr_test_card_contract` PASS entry)
**Issue:** The suite executes nine `control()` calls (`wrong-stride`, `wrong-pixel`, `wrong-offset`, `truncated-fill`, `refused-tuple`, `missing-output`, `guest-fault`, `malformed-fixture`, `oracle-mutant`) and the ledger pins nine `CONTROL` lines, but the PASS line claims "eight named negative controls". The Phase 28 documentation lists nine. This is a factual evidence defect, not a behavioural one.
**Fix:** Change "eight" to "nine" in the PASS line and in `tests/required-controls.json`, then append a new `LEDGER_PINS` entry (with the new raw ledger bytes and 659 entries) in the same commit.

### IN-12: Missing-output control's observable is also satisfied by an early update failure

**File:** `tools/macos/testcard_selftest.m:115-129`
**Issue:** `runMissingOutput` drives `DBSceneHostTestFailureMissingOutput` and requires `!DBSceneHostHasGuestImage`. But `hasFrame` is already `NO` after `DBSceneHostCreate`, and any early return in `hostUpdate` (`db_submit_input` failure at `SceneHost.m:751-757`, `db_run` failure at `:810-816`) also clears the frame. So the control records `MISSING_OUTPUT` even if the update never reached `copyCurrentFrame`/`DB_NO_OUTPUT`; the report cannot distinguish the injection from an unrelated update failure. The positive lane mitigates this by proving a normal update produces a frame, but the negative itself is a weaker observation than the fix report implies. Unchanged.
**Fix:** Require a host-observable DB_NO_OUTPUT consequence in addition to `!HasGuestImage` — for example, expose/require the `hostError` (or assert `DBSceneHostStatusText` contains "No guest frame"), and record that reason in the native report for the driver to validate.

---

_Reviewed: 2026-12-10T19:56:26Z_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
