---
phase: 01-first-public-guest-execution
plan: '01'
subsystem: native-core
summary: An original SH-4 mailbox guest now executes through the public C API and bounded headless runner.
tags: [c17, sh4, diagnostic, native-api]
requirements-completed: [BUILD-01, PROFILE-01, GUEST-01, RIGHTS-01, VERIFY-01]
key-files:
  created: [include/dreamblast/dreamblast.h, src/dreamblast.c, tools/dreamblast-headless.c, scripts/check.sh, tests/test_api.c, tests/test_guest.py, tests/fixtures/sh4/mailbox.json]
  modified: [CMakeLists.txt, README.md]
metrics:
  tasks: 3
  local-test-seconds: 0.34
---

# Phase 1 plan 01 — First public guest execution

## Outcome

Strict C17 core and headless runner execute the original six-instruction guest.
The guest writes42 in ordinary diagnostic RAM; host checks independent42,
R3=42, PC=0x8c01000c and six retired instructions. Unknown opcodes stop explicitly.
One canonical local check runs required API and semantic tests with empty-suite
and disabled-test guards. Fixture source/encoder/binary digests and rights statuses
are recorded without protected material or external dependencies.

## Task Commits

| Task | Commit | Result |
|------|--------|--------|
| 1 | 222fff5 | Actual runner/public API/SH-4 guest path, strict build |
| 2 | ce6009c | API bounds/refusal and required suite inventory |
| 3 | 9611627 | Fixture reproduction, three semantic controls, contract documentation |

## Execution evidence

- The tracer test first failed with mailbox0 and retired0 against the stub, then
  passed after implementing instruction execution. This is real semantic RED→GREEN.
- The canonical command (sh scripts/check.sh) configured/built strict targets and passed guest_semantics
  and api_contract. Most recent CTest wall time:0.34s, not emulator throughput.
- Verbose semantic run observed exact mismatch controls: original42/expected43;
  changed43/expected42; pre-store0/expected42 after four retirements.
- API checks cover copied load/inspection, initialized profile, refused replacement
  continuation, zero/oversized budgets, mapping edges/wrapped ranges, unknown
  opcode, end-of-window fetch fault, aligned-outside and in-window unaligned stores.
- CMake selected Python3.14.4; the system `python3` research observation was3.9.6.
  Both are environment observations, not broad platform qualification.
- Original fixture binary SHA-256:
  `62dc4b756baaf82cd1b50449410f6aca3a94565e04383da237ae0b1b1483504d`.

## Deviations and Lessons

Research handoff took excessive time and was interrupted after sufficient source
observations; its written artifact was recovered and checked before planning.
The independent plan checker required explicit disposition of unsupported
silicon/reset questions; fixed and rechecked. No scope changed. Future work should
reuse known evidence and request concise artifacts promptly.

Task2 adds meaningful tests of behavior already implemented in the tracer, rather
than inventing a new implementation failure to claim a second TDD cycle. No
package installs, sibling writes, hosted runs or publication occurred.

## Limits and Next

This is a 256-byte initialized diagnostic window at a KOS-compatible address,
not the full retail memory map or console reset. Only five encoding families are
supported. No cycles/FPU/MMU/cache/devices/boot/media/input/A/V/persistence or
hardware qualification. Phase2 adds selected CPU and delayed-flow diagnostics;
installed consumer and complete harness classification retain later-phase owners.
Code review and independent phase-goal verification still gate phase completion.

## Self-Check: PASSED

Created files exist, committed tasks are on this branch, canonical checks passed
and required controls executed. This plan summary does not itself mark Phase1
complete; independent review/verification remain.
