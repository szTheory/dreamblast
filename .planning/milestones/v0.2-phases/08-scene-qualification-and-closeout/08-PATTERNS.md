# Phase 8: Scene Qualification and Closeout - Pattern Map

**Mapped:** 2026-11-10  
**Files analyzed:** 11 implementation, test, config, and evidence seams  
**Analogs found:** 10 / 11; actual-window capture and in-process RSS have no implementation analog.

New record-writer/test paths and the scene-record destination are not named upstream; rows below describe seams, not locked filenames. All code analogs cited are tracked source (`git ls-files`).

## File Classification

| File/seam | Role | Data Flow | Closest Analog | Match |
|---|---|---|---|---|
| `tools/check_host.py` | utility/driver | batch, file-I/O, request-response | itself; `tools/check.py` | exact / role |
| `tools/macos/SceneHost.h` | component interface | event-driven, streaming | itself | exact |
| `tools/macos/SceneHost.m` | component/service | event-driven, streaming, transform | itself | exact for failpoints; no capture analog |
| `tools/macos/host_selftest.m` | test | event-driven, request-response, streaming, file-I/O | itself | exact for native report/seams |
| `tests/host-consumer/scene_contract.c` | test | request-response, transform | itself | exact fixed replay |
| `tests/test_host_check.py` | test | batch, file-I/O | itself | exact |
| New scene-record writer (path unspecified) | utility | batch, file-I/O | `tools/measure.py`; `tools/check_host.py` | role-match |
| New record/schema guard (path unspecified) | test | batch, file-I/O | `tests/test_measure.py`; `tests/test_host_check.py` | role-match |
| `CMakeLists.txt`, `tests/required-suites.json` | config | build, batch | themselves | exact |
| `.github/workflows/check.yml` | config | batch | itself | role-match; no native job yet |
| Scene record and Phase 8 evidence | config/evidence | batch, file-I/O | `docs/measurement.json`; Phase 7 evidence | role-match; keep diagnostic record historical |

## Pattern Assignments

### Native driver, reports, and portable guard tests

**Sources:** `tools/check_host.py:56-94,119-180,536-563,565-629,833-863`; `tests/test_host_check.py:161-269`; `tools/check.py:58-69`.

Copy the bounded native JSON reader: require a regular file under the byte cap, reject duplicate keys/non-finite numbers/invalid UTF-8, and require an object root. Tests already cover ambiguous, oversized, non-object JSON and FIFOs. Keep driver waits/output bounded and kill only its owned process group.

```python
descriptor = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_CLOEXEC)
info = os.fstat(descriptor)
if not stat.S_ISREG(info.st_mode) or info.st_size > NATIVE_JSON_MAX:
    raise ValueError("native JSON is not a bounded regular file")
...
document = json.loads(payload.decode("utf-8"), object_pairs_hook=pairs,
                      parse_constant=constant, parse_float=floating)
```

For every record/run, clear stale output first; bind fresh run ID, actual PID, executable/bundle digest, and per-file before/after manifests. Require complete unique observations and named outcomes. Extend source manifests for new workflow/docs inputs: current `source_files_manifest` (`tools/check_host.py:536-547`) and measurement source hashing (`tools/measure.py:65-74`) omit `.github` and `docs`. Portable `tools/check.py` deletes old JUnit and validates fresh inventory/results (`:51-66`).

For sanitizer reuse, copy the strict checks in `tools/check_host.py:340-429`: Debug reuse requires Clang ASan/UBSan settings plus a passing current Debug check, the entire required inventory, current source hashes, and matching archive. `tests/test_host_check.py:271-317` proves stale/incomplete evidence refuses reuse without reconfiguring the cache.

### Native host, app report, and independent scene replay

**Sources:** `tools/macos/SceneHost.h:63-76`; `tools/macos/SceneHost.m:20-23,577-605,656-704`; `tools/macos/host_selftest.m:530-583`; `tests/host-consumer/scene_contract.c:10-24,80-181`.

Use the existing `DB_HOST_SELFTEST`-only failpoint enum and `DB_TEST_FAIL` seam. Missing/invalid frame injection already exercises production frame clearing. Add absent-input suppression only after the real queued event reaches the production boundary; require the independent pressed pixel/sample oracle to fail with its named reason.

The consumer gives fixed units and literal semantics: exact guest admission, 1,597 + 1,101 retired instructions, full RGB565 pixels, 204 PCM frames over `[4,208)`, and reset postconditions. Wrong-pixel/PCM builds must configure and link successfully, then fail at their expected oracle; `tools/check_host.py:984-998` verifies exact stderr, expected exit, and no PASS marker. Keep work, samples/bytes, snapshots, host time, and callback consumption separate.

The self-test already records `getpid()` and executable digest (`host_selftest.m:530-583`), and the outer driver matches those to the launched PID. No app-process RSS analog exists: `tools/measure.py:38-44` uses `RUSAGE_CHILDREN` for a separate benchmark worker. Phase 8 needs RSS sampled inside the actual app with `getrusage(RUSAGE_SELF)`, raw/native units, normalized bytes, PID, and executable identity. No ScreenCaptureKit/actual-window capture code exists; the AppKit view bitmap is not window capture.

### Scene record, CTest inventory, CMake, and CI

**Sources:** `tools/measure.py:18-29,65-107`; `tests/test_measure.py:13-48`; `CMakeLists.txt:68-79`; `tests/required-suites.json:1`; `.github/workflows/check.yml:3-16`; `tools/macos/CMakeLists.txt:39-48`; `tests/host-consumer/CMakeLists.txt:45-48`.

Use `tools/measure.py` only as the fixed-work/exact-artifact structure: validate inputs and passing check before, hash sources/artifacts after, and state limits. Keep `docs/measurement.json` unchanged; it is diagnostic workload evidence, not the scene result. `tests/test_measure.py` shows actual calls plus wrong-work/identity and stale-source rejection. Add one GUI-free guard to CTest and the required inventory without dropping any of the existing twelve suites.

Keep native frameworks private to the optional host target; the consumer asserts `Dreamblast::Core` exports no link dependencies. The workflow analog is its existing default-false `workflow_dispatch` and repository-variable gate. Add a separate native boolean and variable gate, retain read-only token permissions and pinned checkout, and do not upload reports/screenshots/fixtures/app bundles. Existing CI has no qualified hosted window/audio promise.

## Shared Patterns

- **Strict fresh evidence:** `tools/check_host.py:56-94,565-629,833-863`; reject stale, missing, duplicated, drifted, or unavailable-as-pass evidence.
- **Semantic negatives:** `tests/host-consumer/scene_contract.c:14-24`; `tools/check_host.py:984-998`; expected failure reason and successful setup must both be checked.
- **Separate units and identity:** `tools/measure.py:65-107`; `host_selftest.m:530-583`; keep guest work, audio/frame units, monotonic host interval, check-stage time, and app RSS independent.
- **No analog:** own-window capture and `RUSAGE_SELF` are new seams. Capture must be nonprompting, own-window-only and optional; unavailable is not a pass, while a run capture with wrong pixels/timeout is a failure. Loopback is not attempted.

**Search scope:** tracked root CMake, `tests/`, `tools/`, `docs/`, `.github/workflows/`, and existing Phase 7 pattern artifacts. No source/build changes were made.
