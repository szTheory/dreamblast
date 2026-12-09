---
phase: "20"
slug: "float-breadth-and-judge"
status: verified
threats_open: 0
asvs_level: 1
created: "2026-12-05"
method: manual
---

# Phase 20 — Security

> Per-phase security contract: threat register, accepted risks, and audit trail. Written by plan 21-01 as a retroactive audit.

Method: manual and records-based. The register is the union of the threat models of plans 20-01 to 20-16 (57 numbered threats and the shared dependency threat). No suite was re-run for this record; each status cites a result copied from the Phase 20 closure record (20-CLOSURE.md), the hard-gate record (20-GATE.md), the review fix record or a command named there. A threat is closed only when such a recorded result covers its mitigation; no threat is left without a disposition.

---

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Vector corpus | Retained third-party SH-4 vectors, read only through the manifest-verified files; never committed | Counts, names and zero-based indices only |
| Core float execution | Guest instruction words reach the float state machine of the Core | Untrusted instruction words and register values |
| Evidence tools | Model, census, sweep, mutation lane and judge read local files and write pinned records | Hashes, counts, literals |
| Public text | Committed docs, tests and tools | Digests and counts; no private paths, protected manual text or planning identifiers |

---

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation evidence | Status |
|-----------|----------|-----------|----------|-------------|---------------------|--------|
| T-20-01 | Tampering | model and Core share one mistake (20-01) | high | mitigate | Model self-test `PASS: float_model literals=498 controls=14`; 8,306 hand-derived literals in 17 groups; model compared in the separate pin group (closure rows FPU-03, FVEC-03) | closed |
| T-20-02 | Information disclosure | protected manual text copied into the repository (20-01) | medium | mitigate | Public hygiene group `GROUP public pass controls=3` over the public tree (closure row FVEC-05) | closed |
| T-20-03 | Tampering | wrong FTRC NaN default propagates (20-01) | high | mitigate | FTRC NaN default H'80000000 is a pinned literal killed by a named mutant; mutation lane 21 of 21 (closure row FVEC-04, open item 5) | closed |
| T-20-04 | Tampering | predictions refit to a Core run (20-02) | high | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-05 | Tampering | altered or truncated corpus file (20-02) | high | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-06 | Information disclosure | downloaded vector values printed or committed (20-02) | medium | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-07 | Tampering | disagreement hidden inside an exclusion rule (20-02) | medium | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-08 | Tampering | literals derived from the model they check (20-03) | high | mitigate | Model self-test `PASS: float_model literals=498 controls=14`; 8,306 hand-derived literals in 17 groups; model compared in the separate pin group (closure rows FPU-03, FVEC-03) | closed |
| T-20-09 | Tampering | pins edited to match the Core later (20-03) | medium | mitigate | Pin tests parse the Core and compare: `PASS: float_pins rows=20 anchors=45 ...` and `PASS: float_breadth_pins rows=8 ... anchors=21 source=5 controls=28` (closure rows FVEC-03, FPU-06) | closed |
| T-20-10 | Denial of service | oversize generated fixture (20-03) | low | mitigate | Sweep group enforces the 256 KiB bound; `float_sweep --check` PASS records=3802 bytes=202052 (Phase 20 review fix record); the unbounded read of the check input remains carry-in P20-IN-05 | closed |
| T-20-11 | Information disclosure | protected manual text in literal cites (20-03) | medium | mitigate | Public hygiene group `GROUP public pass controls=3` over the public tree (closure row FVEC-05) | closed |
| T-20-12 | Repudiation | gate verdict not backed by commands (20-04) | medium | mitigate | Gate record written before any Core edit, one command and observed result per row; `REGRESSION CHECK final: PASSED` (closure, other final checks) | closed |
| T-20-13 | Tampering | line limits loosened to pass (20-04) | medium | mitigate | `LINE CHECK p20-final: WITHIN total=2767 limit=3050` validated live (`verdict=WITHIN`); default stop 3150 and warning 2835 not reached (closure) | closed |
| T-20-14 | Tampering | inventory sentence drifts from the registry (20-04) | low | mitigate | Evidence contract compares the inventory sentence with tests/required-suites.json; whole contract exit 0 (closure row FVEC-05) | closed |
| T-20-15 | Elevation of privilege | FD check bypassed so a float instruction executes with FD set (20-05) | high | mitigate | fd-exception group `PASS: float_literals groups=1 literals=32` and determinism FD edges pass in Release and sanitizer builds (closure criterion 2); open items and the Phase 20 review IN-02 note are the recorded residue | closed |
| T-20-16 | Denial of service | exception loop with no budget consumed (handler re-faults at once) (20-05) | medium | mitigate | fd-exception group `PASS: float_literals groups=1 literals=32` and determinism FD edges pass in Release and sanitizer builds (closure criterion 2); open items and the Phase 20 review IN-02 note are the recorded residue | closed |
| T-20-17 | Tampering | slot case leaves a pending branch and jumps to the old target (20-05) | high | mitigate | fd-exception group `PASS: float_literals groups=1 literals=32` and determinism FD edges pass in Release and sanitizer builds (closure criterion 2); open items and the Phase 20 review IN-02 note are the recorded residue | closed |
| T-20-18 | Tampering | entry with SR.BL set reaches the reset-like state (20-05) | medium | mitigate | fd-exception group `PASS: float_literals groups=1 literals=32` and determinism FD edges pass in Release and sanitizer builds (closure criterion 2); open items and the Phase 20 review IN-02 note are the recorded residue | closed |
| T-20-19 | Tampering | stale pins repaired to match a defect (20-05) | medium | mitigate | Pin tests parse the Core and compare: `PASS: float_pins rows=20 anchors=45 ...` and `PASS: float_breadth_pins rows=8 ... anchors=21 source=5 controls=28` (closure rows FVEC-03, FPU-06) | closed |
| T-20-20 | Tampering | undefined shift or signed overflow in FLOAT and FTRC (20-06) | high | mitigate | Sanitizer builds pass for fpu_state and float_literals (closure criterion 1); sweep and boundary literals pass | closed |
| T-20-21 | Elevation of privilege | mask row decodes FIPR, FSRRA or another refused word (20-06) | high | mitigate | Pin test proves disjointness from the six refused patterns; six refused-form pins held; refusal literals pass (closure criterion 3) | closed |
| T-20-22 | Tampering | FTRC NaN default taken from the superseded recollection (20-06) | high | mitigate | FTRC NaN default H'80000000 is a pinned literal killed by a named mutant; mutation lane 21 of 21 (closure row FVEC-04, open item 5) | closed |
| T-20-23 | Tampering | pins repaired to match the Core (20-06) | medium | mitigate | Pin tests parse the Core and compare: `PASS: float_pins rows=20 anchors=45 ...` and `PASS: float_breadth_pins rows=8 ... anchors=21 source=5 controls=28` (closure rows FVEC-03, FPU-06) | closed |
| T-20-24 | Tampering | ledger counts fitted to a run (20-07) | high | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-25 | Tampering | corpus disagreement absorbed by patching the Core (20-07) | high | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-26 | Repudiation | form counted judged with no admitted record (20-07) | medium | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-27 | Information disclosure | vector values in the result record (20-07) | low | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-28 | Tampering | line verdict typed rather than measured (20-08) | medium | mitigate | `LINE CHECK p20-final: WITHIN total=2767 limit=3050` validated live (`verdict=WITHIN`); default stop 3150 and warning 2835 not reached (closure) | closed |
| T-20-29 | Repudiation | regression item skipped (20-08) | medium | mitigate | Gate record written before any Core edit, one command and observed result per row; `REGRESSION CHECK final: PASSED` (closure, other final checks) | closed |
| T-20-30 | Tampering | inventory sentence drift (20-08) | low | mitigate | Evidence contract compares the inventory sentence with tests/required-suites.json; whole contract exit 0 (closure row FVEC-05) | closed |
| T-20-31 | Repudiation | mutant counted killed by a corpus run or a build error (20-09) | high | mitigate | `PASS: float_mutation_lane baseline=pass killed=21/21 self-controls=7/7`; exact-once anchor check on every run and pinned anchor digests (closure row FVEC-04); carry-in P20-IN-01 records that kills are judged by group only | closed |
| T-20-32 | Tampering | anchor drift leaves a vacuous mutation (20-09) | high | mitigate | `PASS: float_mutation_lane baseline=pass killed=21/21 self-controls=7/7`; exact-once anchor check on every run and pinned anchor digests (closure row FVEC-04); carry-in P20-IN-01 records that kills are judged by group only | closed |
| T-20-33 | Denial of service | scratch builds fill the disk or hang (20-09) | low | mitigate | Lane uses a temporary directory, child timeout and four workers; the lane ran in about 21 s (Linux run of plan 21-01) | closed |
| T-20-34 | Tampering | refactor silently changes rounding or flush of settled forms (20-10) | high | mitigate | Extraction was checked against every earlier group and the Phase 19 suites; integer judge hash equal to the baseline (closure, other final checks) | closed |
| T-20-35 | Denial of service | division by zero or non-terminating root (20-10) | high | mitigate | Sanitizer builds pass for fpu_state and float_literals (closure criterion 1); sweep and boundary literals pass | closed |
| T-20-36 | Tampering | mutation anchors stranded by the refactor (20-10) | medium | mitigate | `PASS: float_mutation_lane baseline=pass killed=21/21 self-controls=7/7`; exact-once anchor check on every run and pinned anchor digests (closure row FVEC-04); carry-in P20-IN-01 records that kills are judged by group only | closed |
| T-20-37 | Tampering | pins repaired to match the Core (20-10) | medium | mitigate | Pin tests parse the Core and compare: `PASS: float_pins rows=20 anchors=45 ...` and `PASS: float_breadth_pins rows=8 ... anchors=21 source=5 controls=28` (closure rows FVEC-03, FPU-06) | closed |
| T-20-38 | Tampering | ledger counts fitted to a run (20-11) | high | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-39 | Tampering | corpus disagreement absorbed by patching the Core (20-11) | high | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-40 | Repudiation | line verdict typed rather than measured (20-11) | medium | mitigate | `LINE CHECK p20-final: WITHIN total=2767 limit=3050` validated live (`verdict=WITHIN`); default stop 3150 and warning 2835 not reached (closure) | closed |
| T-20-41 | Tampering | undefined shift or width overflow in the wide window (20-12) | high | mitigate | Sanitizer builds pass for fpu_state and float_literals (closure criterion 1); sweep and boundary literals pass | closed |
| T-20-42 | Tampering | two roundings instead of one (20-12) | high | mitigate | fmac group literals pass (84) and the two-roundings mutant is killed (closure rows FPU-03, FVEC-04) | closed |
| T-20-43 | Tampering | pins repaired to match the Core (20-12) | medium | mitigate | Pin tests parse the Core and compare: `PASS: float_pins rows=20 anchors=45 ...` and `PASS: float_breadth_pins rows=8 ... anchors=21 source=5 controls=28` (closure rows FVEC-03, FPU-06) | closed |
| T-20-44 | Tampering | ledger counts fitted to a run (20-13) | high | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-45 | Tampering | empty refused list hides a missing form (20-13) | medium | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-46 | Tampering | corpus disagreement absorbed by patching the Core (20-13) | high | mitigate | Float lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; disagreements ledgered by id (FTRC 6, NaN-pattern 23), Core not adjusted (closure row FVEC-02, open item 5) | closed |
| T-20-47 | Repudiation | mutant counted killed by a build error or a corpus run (20-14) | high | mitigate | `PASS: float_mutation_lane baseline=pass killed=21/21 self-controls=7/7`; exact-once anchor check on every run and pinned anchor digests (closure row FVEC-04); carry-in P20-IN-01 records that kills are judged by group only | closed |
| T-20-48 | Tampering | anchor drift leaves a vacuous mutation (20-14) | high | mitigate | `PASS: float_mutation_lane baseline=pass killed=21/21 self-controls=7/7`; exact-once anchor check on every run and pinned anchor digests (closure row FVEC-04); carry-in P20-IN-01 records that kills are judged by group only | closed |
| T-20-49 | Denial of service | lane time exceeds the check bound (20-14) | low | mitigate | Lane uses a temporary directory, child timeout and four workers; the lane ran in about 21 s (Linux run of plan 21-01) | closed |
| T-20-50 | Tampering | state depends on budget slicing (for example FD entry accounting) (20-15) | high | mitigate | Determinism group `PASS: float_literals groups=1 literals=92` in Release and sanitizer, source group, `DETERMINISM CHECK: PASSED` (closure row FPU-06); carry-in P20-IN-04 records that the SSR assertion is weak | closed |
| T-20-51 | Tampering | state shared between instances (static or global) (20-15) | high | mitigate | Determinism group `PASS: float_literals groups=1 literals=92` in Release and sanitizer, source group, `DETERMINISM CHECK: PASSED` (closure row FPU-06); carry-in P20-IN-04 records that the SSR assertion is weak | closed |
| T-20-52 | Tampering | host float token enters the Core (20-15) | high | mitigate | Determinism group `PASS: float_literals groups=1 literals=92` in Release and sanitizer, source group, `DETERMINISM CHECK: PASSED` (closure row FPU-06); carry-in P20-IN-04 records that the SSR assertion is weak | closed |
| T-20-53 | Repudiation | comparison helper that cannot fail (20-15) | medium | mitigate | Determinism group `PASS: float_literals groups=1 literals=92` in Release and sanitizer, source group, `DETERMINISM CHECK: PASSED` (closure row FPU-06); carry-in P20-IN-04 records that the SSR assertion is weak | closed |
| T-20-54 | Information disclosure | planning vocabulary or private paths in public docs (20-16) | medium | mitigate | Public hygiene group `GROUP public pass controls=3` over the public tree (closure row FVEC-05) | closed |
| T-20-55 | Repudiation | documented numbers differ from the recorded evidence (20-16) | medium | mitigate | Documented numbers agree with the lane records; inventory sentence checked by the evidence contract (closure row FVEC-05) | closed |
| T-20-56 | Tampering | over-claim of accuracy or of unsupported forms (20-16) | high | mitigate | Docs state the agreement sentence and the open items; unqualified claims listed (closure, open items and criterion 5) | closed |
| T-20-57 | Tampering | recipe-hashed or public files edited in the final plan (20-16) | high | mitigate | Public headers, tools/float_guest.py, tools/sh4-toolchain.json, tests/fixtures/sh4/compiled_float.* and float_pins.json byte-identical to the Phase 19 state (closure, other final checks) | closed |
| T-20-SC | Tampering | npm/pip/cargo installs (20-01 to 20-16) | high | accept | No package-manager install; standard library only; no dependency added in this phase | closed |

*Status: open · closed · open — below block_on threshold (non-blocking)*

---

## Accepted Risks Log

| Risk ID | Threat Ref | Rationale | Accepted By | Date |
|---------|------------|-----------|-------------|------|
| AR-20-01 | T-20-SC (all sixteen plans) | The phase adds no package-manager dependency; it uses the standard library and retained tools | Plan threat models | 2026-12-05 |

---

## Residual findings carried forward

These are code-review findings, not open threats; each has a disposition in the Phase 21 debt record.

| Carry-in | Note |
|----------|------|
| P20-IN-01 | Mutation lane judges kills by group only and lacks mutants for most of the FD semantics (weakens the evidence for T-20-31, T-20-32, T-20-47 and T-20-48 but does not open them) |
| P20-IN-04 | Determinism SSR assertion is weak (weakens the evidence for T-20-50 to T-20-53 but does not open them) |
| P20-IN-05 | `float_sweep --check` reads its input unbounded (low impact, a developer check on a fixture path; relates to T-20-10) |

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-12-05 | 58 | 58 | 0 | plan 21-01 (manual, records-based) |
