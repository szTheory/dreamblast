---
phase: 18-real-c-debt-and-closeout
plan: 01
subsystem: testing
tags: [ubuntu, docker, gcc, portability, evidence]

# Dependency graph
requires:
  - phase: 17-integer-breadth
    provides: frozen Core, retained SH-4 toolchain, vector inventory and reviewed guests
provides:
  - bounded Ubuntu 24.04 x86-64 portable-tier runner and offline evidence checks
  - first phase-entry Linux result with retained check and JUnit reports
affects: [18-02, 18-05, 18-06, QUAL-09, QUAL-12]

# Actuals (#2632)
actuals:
  tokens: 15669
  tasks: 2
  commits: 2

# Tech tracking
tech-stack:
  added: [Docker Ubuntu 24.04 image]
  patterns: [task-owned Buildx state, offline no-mount container run, bounded Git bundle over stdin]

key-files:
  created:
    - tools/linux_portable.py
    - tools/ubuntu24-portable.Dockerfile
    - tests/test_linux_portable.py
    - .planning/phases/18-real-c-debt-and-closeout/18-PREFLIGHT.md
  modified: []

key-decisions:
  - "Keep the portable test container offline and mount-free; its writable layer is removed with the task-owned container."
  - "Bind all Linux reports to a detached checkout of the requested commit and to the inspected image content ID."
  - "Keep QUAL-09 open while the executed portable suite has failures."

patterns-established:
  - "Use Buildx state under ignored phase scratch so the approved image route does not write Buildx metadata in the host home directory."
  - "Use a temporary named ref in an isolated repository for a bounded selected-commit bundle without modifying workspace Git refs."

requirements-completed: []
coverage:
  - id: D1
    description: "Synthetic Linux evidence controls reject mismatched and incomplete reports and verify the runtime command has no mounts or network."
    requirement: QUAL-12
    verification:
      - kind: unit
        ref: tests/test_linux_portable.py
        status: pass
    human_judgment: false
  - id: D2
    description: "The first approved Ubuntu portable run is recorded against the phase-entry commit, including every test result."
    requirement: QUAL-09
    verification:
      - kind: integration
        ref: .planning/phases/18-real-c-debt-and-closeout/18-PREFLIGHT.md
        status: fail
    human_judgment: true
    rationale: "The portable tier executed all 36 tests but two related serial-capture checks failed; QUAL-09 remains open pending reviewed correction and a passing final run."

# Metrics
duration: not fully measured
completed: 2026-12-04
status: complete
---

# Phase 18 Plan 1: Linux Portable Baseline and Preflight Summary

**The bounded Ubuntu runner is in place and the first portable result is inspectable; two serial-capture checks failed, so QUAL-09 remains open.**

## Accomplishments

- Added an Ubuntu 24.04 image recipe using Ubuntu packages for GCC, libc headers, CMake, Make, Git and Python. The runner records the official base digest, built image ID, exact tool versions, x86-64 target, source commit, check report and JUnit.
- The test container uses the built image ID, non-root execution, no network, no bind mounts and no Docker socket. Buildx state and the source bundle are task-owned; the selected source commit is checked out detached inside the container.
- Recorded a 2,294-line Core against the 2,517-line hard limit. The retained GCC 16.2.0 archive is 107,200,820 bytes and matches the locked SHA-512. Seven retained SH-4 tool identities, 167 vector inputs, the outside-program inputs and reviewed guest prerequisites were present.
- Added twelve synthetic controls for wrong ref and architecture, missing image/tool identity, empty or skipped evidence, named unavailability, malformed output, source-bundle checkout, Buildx state placement, host-path redaction, and the offline mount-free runtime contract.
- The first full portable execution used Ubuntu 24.04, GCC 13.3.0, CMake 3.28.3 and Python 3.12.3 on the translated `linux/amd64` target. It ran 36 tests: 34 passed, two failed and none were skipped. The failure record and JUnit are retained under ignored `build-p18/linux/` scratch.
- The retained vector corpus verification passed for all 167 listed files.

## Issues and diagnosis

- The first preflight helper used SHA-256 instead of the archive lock's SHA-512; this stopped before Docker and is preserved separately. The helper now uses the pinned algorithm.
- Docker's default Buildx metadata path was denied by the workspace sandbox. The retry moved Buildx state to phase-owned scratch and successfully built the image. Docker's documented `BUILDX_CONFIG` setting supports this location: [Docker Build variables](https://docs.docker.com/build/building/variables/#buildx_config).
- Git refused a raw commit ID as a bundle ref, and the next container start exposed the bundle's missing default remote `HEAD`. Both were corrected with a temporary scratch ref and an explicit detached checkout; the checkout-only container diagnostic passed.
- The remaining two test failures are `serial_capture` and `serial_mutation_lane`'s baseline, both at the same successful-query comparison of `db_serial_snapshot` bytes. The C draft leaves structure padding bytes unspecified, so this comparison can fail when the fields match. A field-by-field test correction is held for independent review before source freeze: [WG14 C23 draft, §6.2.6.1](https://www.open-std.org/JTC1/SC22/WG14/www/docs/n3096.pdf#page=60).
- No Core source changed. QUAL-09 is open until the portable tier passes. QUAL-12 remains open for the phase-wide exact-artifact checks.

## Verification and measured costs

- `python3 -I tests/test_linux_portable.py` — passed 12 controls.
- `python3 -I tools/vectors.py verify` — passed for 167 files.
- `python3 -I tools/linux_portable.py check-record --record build-p18/linux/linux-run2.json --ref e88b12157325c44a5e630d39d24752d17652fba3` — validated the source, image, target, tool and report identities; classified the suite outcome as failed with two JUnit failures.
- Linux lane elapsed time was 127.98 seconds. The measured test duration was 125.375 seconds. The preflight measured 0.088 seconds across Core, toolchain/archive and reviewed-input inventory checks. Earlier diagnosed stops took 7.874 seconds, 90.083 seconds and 1.308 seconds; none of those ran the portable test suite.
- Overall plan duration and vector-verification duration were not measured. The later independent review and delivery wait have not occurred.

## Next

Plan 18-02 can proceed. The serial-capture assertion correction remains pending independent review in the pre-freeze review wave; no user action is needed now.

---
*Phase: 18-real-c-debt-and-closeout*
*Plan: 01*
