---
phase: 02
status: validated
nyquist_compliant: true
wave_0_complete: true
---
# Phase 2 validation strategy

Inherited canonical command: `sh scripts/check.sh`. Existing suites are guest_semantics and api_contract. Planned cpu_diagnostics and cpu_provenance are currently absent, so new-behavior verification must fail before implementation. No execution success is claimed here. New checks use CTest TIMEOUT20 and no dependency downloads.

| Task | Requirements | Automated check | Fails when | Threat ref |
|---|---|---|---|---|
| Tracer | CPU-02/03 | sh scripts/check.sh | BRA split1/0/1/1 differs from whole3, load/refusal loses target, old behavior regresses | T-02-02 |
| Expansion | CPU-01/02/03 | sh scripts/check.sh | Literal register/bytes disagree, JMP samples target late, a slot repeats/disappears, access/slot/FPU error mutates or retires | T-02-01/02/03 |
| Admission | CPU-01/03 | sh scripts/check.sh | Missing/disabled suite, changed identity, missing case/expectation, unauthorized rights status accepted | T-02-04 |

Wave0 is embedded in tracer: create tests/test_cpu.c, register cpu_diagnostics, observe missing behavior red, implement green. Expansion and admission also begin with failing cases. No standalone harness-only task is needed. Compare snapshot fields and every RAM byte; never compare padding or derive expected results from emulator output.

## Source coverage audit

| Source | Item | Coverage |
|---|---|---|
| GOAL | Diagnose selected SH-4 results and continuation | 02-01 all tasks — COVERED |
| REQ | CPU-01 integer/signed/unsigned access | expansion + admission — COVERED |
| REQ | CPU-02 delayed flow/budget continuation | tracer + expansion — COVERED |
| REQ | CPU-03 unsupported/fault inspection | tracer + expansion — COVERED |
| CONTEXT | D-01 deterministic public core/window | tracer — COVERED |
| CONTEXT | D-02 exact selected encodings | expansion — COVERED |
| CONTEXT | D-03 retired work/zero overshoot/pending state | tracer + expansion — COVERED |
| CONTEXT | D-04 diagnostic fault/illegal slot/atomicity | tracer + expansion — COVERED |
| CONTEXT | D-05 original expectations/rights/no new dependency | expansion + admission — COVERED |
| CONTEXT | D-06 canonical/regressions/experimental limits | all tasks — COVERED |
| RESEARCH | unsigned arithmetic, explicit extension, aligned contained byte-wise memory | expansion — COVERED |
| RESEARCH | pending target, successful-load clearing, slot preflight and stable fault retry | tracer + expansion — COVERED |
| RESEARCH | backward/fixed loop, split/zero budgets, JMP capture, FPU and access negatives | expansion — COVERED |
| RESEARCH | exact source/encoding digests, original rights, TIMEOUT20/inventory | admission — COVERED |

Deferred full SH-4 exceptions, FPU/MMU/cache/devices and hardware qualification remain outside this phase. Human hardware checks are not required or authorized. Execution records actual evidence and reviews concrete changes before completion.

## Actual evidence

Canonical check passed after semantic RED→GREEN. Existing Phase1 suites and new
CPU/provenance suites executed. No manual-only behavior or hardware result claimed.
