---
phase: 17-integer-breadth
verified: 2026-12-04T07:12:26Z
status: passed
score: 5/5 roadmap success criteria verified
behavior_unverified: 0
---

# Phase 17: Integer Breadth Verification Report

**Phase Goal:** As a homebrew developer, I want to run the remaining integer instruction forms, so that I can rely on counted and stated evidence for the instructions my code needs.

**Status:** passed. The final source identity reviewed was commit b20c7e6; Core SHA-256 f1ecc39e8c47acc0ae5c5bd3333595dc5744028f9deb626e8a01ec9deae76769.

## Goal Achievement

| # | Roadmap success criterion | Status | Evidence |
|---|---|---|---|
| 1 | Each frozen remaining form executes in the admitting profile and receives vector judgment when usable vectors exist. | VERIFIED | The final B9 breadth evidence gate passed with 109 candidate dispositions across 167 manifest files and zero unresolved candidates. The report binds each form to its encoding, profile, route and counts. The offline result judgment passed 151 files with 57,897 admitted and 17,603 excluded records. |
| 2 | Diagnostic and scene profiles preserve their refusals. | VERIFIED | Direct runtime controls and the serial_capture and vector_contract focused suites passed. Both suites are included in the final full Release and Clang sanitizer checks, each of which passed all 50 required tests. |
| 3 | Wrong or absent vectors receive manual-cited expectations written before Core changes or a tested unsupported stop. | VERIFIED | The final report identifies 3 manual and 18 tested-unsupported routes. It checks manual-oracle commit ancestry for STS MACH/MACL and PREF before their Core changes. Five candidate forms lack manifest files; PREF is accounted for as manual-covered rather than unresolved. |
| 4 | Counted admitted, excluded and unsupported evidence is publicly stated with its emulator-generated-subset limitation. | VERIFIED | 17-EVIDENCE.md records 88 vector-result routes, 3 manual routes, 18 unsupported routes, all manifest and record totals, exclusions by rule, and zero unresolved candidates. docs/verification.md contains a self-contained statement tied to the pinned corpus revision and explicitly limits the claim to the admitted emulator-generated subset. |
| 5 | Core line count is reported and the Phase 18 reserve remains within the configured limits. | VERIFIED | The final tracked Core has 2,294 lines. With the 50-line Phase 18 reserve it projects to 2,344, below the 2,467 tripwire and 2,517 hard limit. |

## Requirements Coverage

| Requirement | Status | Evidence |
|---|---|---|
| INT-01 | SATISFIED | Profile-specific candidate routes, vector results and direct refusal controls passed in the final checks. |
| INT-02 | SATISFIED | Manual expectations or explicit tested-unsupported stops cover all forms with wrong or absent vectors; exclusions remain separately counted. |
| INT-03 | SATISFIED | The evidence report and public verification page state measured totals and their limits without claiming hardware accuracy. |

## Final Verification Evidence

- Full Release: passed all 50 required tests; full tier, Release configuration; 45.67 seconds.
- Clang sanitizer: passed all 50 required tests; full tier, Debug configuration with sanitizers; 76.36 seconds.
- Both checks used the same Core SHA-256 and control ledger. All 117 verification-source hashes matched across both records and the current working source; sorted aggregate SHA-256 0e28515f64f2649c6ca6a28ddf439ec93dd8dbc14b56cc32e0c1705ae487b241.
- Final breadth gate on the tested Release harness: passed, 109 candidates, 167 files, zero unresolved candidates, 2,294 tracked Core lines.
- Offline result judgment: passed, 151 files, 57,897 admitted and 17,603 excluded. Input-only census: 16 files, 4,006 admitted and 3,994 excluded.
- Required control ledger: 338 entries, SHA-256 1a716ab55b543e511fc88a715a101bcac752ce9f48d64f5620059b8ba9682e95.

## Honest Limits

A vector pass demonstrates agreement with an admitted subset of the pinned emulator-generated corpus. It does not establish Dreamcast hardware accuracy. Input-only exclusions are not result judgments; manual routes and unsupported stops remain separate. Phase 18's Linux/GCC run and remaining milestone closeout had not started at the time of this original verification.

---
*Verified: 2026-12-04*

## Phase 18 regression verification — 2026-12-04

The later portability fix changed the serial snapshot test to compare defined
fields, and the verification helper gained additional source tracking. No Core
file, integer-vector decoder, vector manifest or result ledger changed. The
Phase 17 generated evidence fingerprints were refreshed from the current B9
inputs; the original Phase 17 final-check appendix remains intact.

- The current Release and Clang/Debug sanitizer checks each passed all 50
  required full-tier cases. Their 140-entry verification-source sets match;
  sorted source-set SHA-256: f7c4628169a3886fd33a6c206ee4fc08513f70140f49a801aed493c9268800bd.
- The Core remains SHA-256 f1ecc39e8c47acc0ae5c5bd3333595dc5744028f9deb626e8a01ec9deae76769 at 2,294 tracked lines. The admitted compiled, interactive and paced guest image and manifest hashes match across both configurations.
- The final Release B9 check passed with 109 candidates, 167 files and zero unresolved candidates. The refreshed evidence reflects the current 344-entry control ledger, SHA-256 eb0e2ab46af1ab3cf2e054636f26d48bbc827d9b3a8ded703035940c8b16892a.
- These checks revalidate the affected integer-vector and test-evidence criteria after the later verification-source and serial-test changes. Detailed configuration reports remain in the Phase 18 headless evidence.
