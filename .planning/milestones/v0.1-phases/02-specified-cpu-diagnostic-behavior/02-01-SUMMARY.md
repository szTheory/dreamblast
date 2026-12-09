---
phase: 02-specified-cpu-diagnostic-behavior
plan: '01'
subsystem: cpu
tags: [sh4, delay-slot, c17, diagnostics]
requirements-completed: [CPU-01, CPU-02, CPU-03]
key-files:
  created: [tests/test_cpu.c, tests/test_cpu_metadata.py, tests/fixtures/sh4/cpu.json]
  modified: [src/dreamblast.c, include/dreamblast/dreamblast.h, README.md, scripts/check.sh, CMakeLists.txt]
metrics:
  tasks: 3
  local-test-seconds: 0.10
---
# Phase2 selected CPU diagnostics

## Outcome

Selected ADD-immediate, byte/word stores, byte/word/long loads, EXTU.B/W, BRA and
JMP extend the original core. Snapshot pending target state supports exact
instruction-budget continuation. Loads, stores, fetches, illegal selected slot
branches and unsupported instructions have explicit stable stop behavior.
The native API revision is2; no stability promise or general exception support.

## Task commits

| Task | Commit | Result |
|------|--------|--------|
| 1 | d7fd0eb | Delayed BRA tracer and pending continuation |
| 2 | 4ba1273 | Selected widths, extension, JMP and fault diagnostics |
| 3 | See current branch's test(02-01) commit | CPU admission and canonical suite inventory |

## Execution evidence

Canonical command sh scripts/check.sh passed all required guest/API/CPU/provenance
suites; latest CTest time0.10s is harness wall time, not emulator throughput.
BRA test first rejected unsupported execution, then passed after implementation.
Expanded JMP test likewise rejected missing behavior before the new decoder.

Original cases assert literal integer/width results, neighboring-byte preservation,
same-register load/EXTU, forward/backward BRA, JMP source capture before slot
mutation, whole3 versus split1/0/1/1, fixed-budget loops, reset-by-load of pending
state, refused-load continuation, mapped edge accesses, stable slot/load/store/
fetch/FPU stops and target-fetch errors. Fault checks compare fields and RAM,
not structure padding. Original source and every case encoding have exact digests;
metadata mutations for digest, omitted case, rights and expected result reject.

## Deviations

None to selected capabilities. Reused Phase1 research/build patterns and performed
only the new primary instruction checks. No third-party fixtures/dependencies,
protected inputs, sibling changes or hosted tests.

## Limits and next

Faults are diagnostic stops, not architectural exception entry. The 256-byte
partial map, initialized state, retired-instruction budget and unsupported full
console limits remain. Independent installed embedding is Phase3; hosted CI,
complete harness classifications and throughput evidence remain Phase4.

## Self-Check: PASSED

Created files exist and task implementation is committed. Required local suites
passed; separate review and goal verification gate phase completion.
