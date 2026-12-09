---
phase: "11"
slug: qualification-and-local-closeout
status: validated
nyquist_compliant: true
wave_0_complete: true
---

# Phase 11 Validation Strategy

Execution is gated on independently passed Phase 10. One sequential plan covers
the qualification concern; no same-wave file conflicts or parallel source edits.
Discovery is Level 0: existing stdlib/admission/native-validator patterns, no new
dependency or external API. Graph context is disabled. Calibration has no samples:
factor 1, low confidence; projected execution is 48,000 tokens across three tasks.

The first task creates `tools/qualify_compiled.py` and
`tests/test_compiled_qualification.py`; no absent test is assumed runnable today.
Its real retained-evidence tracer must reject stale/missing evidence after source
additions. Focused tests also exercise a complete independently specified positive
bundle and reason-specific corruptions. Only final actual executed evidence can
establish positive qualification; synthetic positive fixtures cannot replace it.

Canonical local entry is `sh scripts/check.sh`. The final Release check is run
exactly once by `python3 -I tools/check_host.py --stage all --build-dir build-phase9-core`,
which also obtains old native/audio regressions. The compiled-native driver uses
that same actual Core build. The separate Debug Clang ASan/UBSan command below
uses `build-phase9-sanitized`. Execute configurations sequentially because shared
admission controls intentionally mutate and restore fixture metadata. Do not run
an additional Release canonical gate before the old-native all-stage command.
The driver independently encodes and digest-admits the old companion resource
from checked source into its owned run; fresh old-native evidence comes from
`build-phase9-core/host-check`, with no historical report dependency. No implicit GNU bootstrap or hosted provisioning.

## Task-to-feedback map

| Task | Requirements | Automated feedback | Completion evidence |
|---|---|---|---|
| 11-01.1 tracer | QUAL-01, QUAL-02, QUAL-03 | `python3 -I tests/test_compiled_qualification.py --retained-tracer` | Both real admissions, raw canonical/native validators, complete-bundle positive and actual stale/missing CLI refusal; no semantic rerun |
| 11-01.2 expansion | QUAL-01, QUAL-02, QUAL-04 | `python3 -I tools/compiled_guest.py build --scratch build-phase9 --timeout 60 && python3 -I tests/test_compiled_qualification.py && python3 -I tests/test_compiled_guest.py --group toolchain && python3 -I tests/test_compiled_guest.py --group admission --manifest build-phase9/guest/manifest.json` | Exact canonical registration; malformed second-component metadata measured before/after; both full source/product checks and actual source-content substitution rejection; restored positive attestation |
| 11-01.3 final qualification | QUAL-01, QUAL-02, QUAL-03, QUAL-04 | Final execution sequence below, once after source freeze | Fresh raw records, source/artifact/native executable identity, measured costs, explicit unavailable limits and closeout gate ledger |

Final execution sequence (background by default; explain/bound required own-window
focus, preserving confirmed availability, privacy and CUA no-retry stops):

1. `python3 -I tools/check_host.py --stage all --build-dir build-phase9-core`
2. `DREAMBLAST_BUILD_DIR=build-phase9-sanitized sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON`
3. `python3 -I tools/check_interactive_host.py verify-controls --scratch build-phase10 --toolchain build-phase9 --timeout 60`
4. `python3 -I tools/qualify_compiled.py --release-build build-phase9-core --sanitizer-build build-phase9-sanitized --toolchain build-phase9 --scratch build-phase10 --old-native-dir build-phase9-core/host-check --output build-phase11/qualification.json`

The plan's final verify command is part of this sequence, not an instruction to
repeat the sanitizer run. Freeze all verification-source docs/code before it;
planning/evidence notes remain outside the verification source set. Fixes after
freeze require fresh affected regressions and a final current qualifier result.

| Requirement | Required independent feedback |
|---|---|
| QUAL-01 | Both real admissions/current image/rights/runtime identities; bounded malformed/output-link controls |
| QUAL-02 | Fresh complete nonempty required suites/raw semantics/JUnit in Release and sanitizer; stale/missing controls refuse |
| QUAL-03 | Raw installed/relocated and separate old/new native evidence, exact IDs/units and explicit unsupported/unavailable limits |
| QUAL-04 | Measured absent/repeated output build and canonical costs; measured metadata-order remedy preserves content checks; independent audit/local archive |

Wave 0 is the first tracer task's test scaffold, not another standalone plan.
Canonical `compiled_qualification_contract` runs GUI-free portable checks only;
it cannot call the final qualifier recursively or require final native outputs.
Source/link/timeout safety fixes are already independently reviewed in Phase 10;
retain their outside-sentinel controls, do not implement the fix again.

## Source coverage audit

| Source | Item | Planned coverage | Status |
|---|---|---|---|
| GOAL | Reproduce/inspect trustworthy exact artifacts, limits and local completion | 11-01.1–3 plus explicit independent lifecycle continuation | COVERED |
| REQ | QUAL-01 | 11-01.1 both actual admissions/live identities/rights/bounds; 11-01.2 corruptions | COVERED |
| REQ | QUAL-02 | 11-01.1 raw semantics/JUnit/config/source checks; 11-01.2 required inventory; 11-01.3 actual profiles | COVERED |
| REQ | QUAL-03 | 11-01.1 installed/relocated and old/new native validators; 11-01.3 fresh records/limits | COVERED |
| REQ | QUAL-04 | 11-01.2 measured metadata order; 11-01.3 guest/check costs, local CI placement and gated actual lifecycle | COVERED |
| RESEARCH | Bounded strict shared helpers; no new dependencies; final native pixel schema | 11-01.1 final API reads, actual admissions/semantic validators | COVERED |
| RESEARCH | Raw configs/current source/images/executables; meaningful corruption/refusal | 11-01.1–2 positive/negative validator seams | COVERED |
| RESEARCH | Measured absent/repeated guest output and two-pass attestation; full source/product/substitution checks | 11-01.2–3 retained before/after and actual content refusal | COVERED |
| RESEARCH | Source freeze, one Release via old-native all-stage, sequential sanitizer, both native lanes | 11-01.3 final execution sequence | COVERED |
| RESEARCH | Local gated/unrun hosted CI; no bootstrap renewal; background/privacy stops | 11-01.3 docs/evidence and execution limits | COVERED |
| RESEARCH | Independent review/verification, dated 9/10 regressions, cross-phase audit/archive cleanup | 11-01.3 explicit orchestrator-owned continuation | COVERED |
| CONTEXT | D-11-01 read-only aggregator and no false pass | 11-01.1–3 | COVERED |
| CONTEXT | D-11-02 local qualification and honest hosted prerequisites | 11-01.3 | COVERED |
| CONTEXT | D-11-03 measured metadata-first remedy without weaker hashes | 11-01.2–3 | COVERED |
| CONTEXT | D-11-04 rights/claim limits and independent local lifecycle | 11-01.1, 11-01.3 | COVERED |
| CONTEXT | D-11-05 background automation/finite own-window exception | 11-01.3 | COVERED |
| CONTEXT | D-11-06 reuse reviewed output-safety fix and regressions | 11-01.1–3 | COVERED |

Threat references T-11-01 through T-11-06 and reserved T-11-SC are unique and
mapped to concrete plan tasks under ASVS level 1; no install task is planned.

## Independent closeout ordering

Implementation handoff records fresh qualifying execution and pending gates,
then the orchestrator obtains independent review/security/phase verification,
verifier-owned dated Phase 9/10 regression notes/fingerprints and cross-phase
integration/milestone audit. Only after these pass does the authorized installed
milestone lifecycle create the actual local archive/tag and perform cleanup on
green main. Update `11-CLOSEOUT.md` with their actual paths/results afterward;
QUAL-04/final milestone completion cannot be asserted before this happens.
No next milestone, publication, redistribution or remote/hosted run is selected.

D-11-07 archive relation maps to11-01.1: strict known BSD index/date-only
comparison with both actual hashes; invalid header/date/length/non-date changes
refuse. This is observed packaging metadata, not an emulation exception.


## Executed reconciliation — 2026-11-11 UTC

All three tasks are green. The first real CLI refused stale evidence; independent
complete validator bundles and meaningful corruptions run as the required GUI-free
compiled_qualification_contract. Actual raw SDK rows and ROOT-relative native
children exposed/fixed integration seams, with six focused methods and real-file
PID corruption coverage. Both final22-suite profiles execute nonempty/no-skip JUnit
and complete installed/relocated controls. Final old-native bad572… and compiled
native87c0… pass actual aggregation on current source/artifacts. Complete hashes,
timings and build samples are in11-EVIDENCE.md. No test generation/extra semantic
rerun is needed; all task feedback already executed. Independent goal and local
lifecycle gates remain explicit in11-CLOSEOUT.md; this validation is not a future
archive claim. No routine visual/listening human UAT was required.
