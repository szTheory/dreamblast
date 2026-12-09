---
gsd_state_version: "1.0"
milestone: v0.8
current_phase: 26
current_phase_name: ELF Boot Profile, Stub Ledger and Consumer Lane
status: planning
stopped_at: Phase 25 complete, ready to plan Phase 26
last_updated: "2026-12-09T19:47:07.020Z"
last_activity: 2026-12-09
last_activity_desc: Phase 25 complete, transitioned to Phase 26
state_head: d11bd2a5e85adf17f040506c54fc4e1e6551983c
progress:
  total_phases: 3
  completed_phases: 1
  total_plans: 4
  completed_plans: 4
  percent: 33
milestone_name: Bounded ELF32 Loader
---

# Project State

## Project Reference

See PROJECT.md (updated 2026-12-05), REQUIREMENTS.md and ROADMAP.md.

**Core value:** Run Dreamcast software faithfully through one deterministic machine
with a clear usable host interface and evidence explaining its actual limits.
**Current focus:** Phase 26 — ELF Boot Profile, Stub Ledger and Consumer Lane

## Current Position

Phase: 26 — ELF Boot Profile, Stub Ledger and Consumer Lane
Plan: Not started
Status: Ready to plan
Last activity: 2026-12-09 — Phase 25 complete, transitioned to Phase 26


## Performance Metrics

**Velocity:** v0.5 Phases 15 and 16 complete; Phase 17 Plan 01 complete (19 plans). v0.4: 3 phases, 8 plans,
29 tasks. v0.3: 3 phases, 5 plans, 13 planned tasks. Record measured check and
delivery-wait cost (QUAL-12); do not infer unmeasured durations. The per-plan
duration table below is historical and does not record those QUAL-12 costs.

2026-12-03 Plan 17-01 checks: focused `vector_contract` 0.64 s; portable check
36.95 s for 36 suites; offline baseline judgment and census each under one
second. Cross-session execution duration and delivery wait were not measured.

2026-12-03 Plan 17-02 checks: Release passed 50 suites in 41.36 s; Clang
sanitizer passed 50 suites in 68.76 s. Offline judgment passed 80 files with
25,909 admitted and 14,091 excluded records. Cross-session delivery wait was not
measured.

2026-12-03 Plan 17-03 checks: Release passed 50 suites in 39.36 s. Offline
judgment passed 92 files with 31,909 admitted and 14,091 excluded records. The
measured Core is 1,945 lines; the post-stop tail projection is 2,445 lines, or
2,495 with reserve. Cross-session delivery wait was not measured.

2026-12-03 Plan 17-04 checks: Release passed 50 suites in 39.97 s. Offline
judgment passed 109 files with 40,409 admitted and 14,091 excluded records. The
measured Core is 2,048 lines; the post-stop tail projection is 2,435 lines, or
2,485 with reserve. Cross-session delivery wait was not measured.

2026-12-03 Plan 17-05 checks: final Release passed 50 suites and fresh evidence
validation in 39.49 s. Offline judgment passed 121 files with 46,409 admitted
and 14,091 excluded records. The measured Core is 2,124 lines; the post-stop
tail projection is 2,431 lines, or 2,481 with reserve. An earlier mutation-lane
failure was fixed by keeping SHAD source anchors distinct from SHLD; two stale
B3 output controls and the ledger pin were updated before the final pass.
Cross-session delivery wait was not measured.

2026-12-03 Plan 17-06 checks: final Release passed 50 suites and fresh evidence
validation in 38.89 s. Offline judgment passed 126 files with 48,909 admitted
and 14,091 excluded records. The measured Core is 2,168 lines; the raw tail
projection is 2,461 lines, or 2,511 with reserve, and the five existing tested-
unsupported routes reduce it to 2,428 lines, or 2,478 with reserve. The five
multiply files pass result judgment; two STS files remain manual-routed with
input census retained. Cross-session delivery wait was not measured.

2026-12-03 Plan 17-07 checks: final Release passed 50 suites in 42.64 s and
Clang sanitizer passed 50 suites in 64.97 s. Offline judgment passed 134 files
with 51,432 admitted and 15,568 excluded records. The measured Core is 2,207
lines; the raw B7–B9 projection is 2,447 lines or 2,497 with the Phase 18
reserve, and the five existing tested-unsupported routes reduce it to 2,414
lines or 2,464 with reserve. Cross-session delivery wait was not measured.

2026-12-03 Plan 17-08 checks: final Release passed 50 suites in 44.24 s and
Clang sanitizer passed 50 suites in 75.34 s. Offline judgment passed 148 files
with 56,397 admitted and 17,603 excluded records. The measured Core is 2,268
lines; the raw B8–B9 tail projection is 2,415 lines or 2,465 with the Phase 18
reserve, and the five frozen tested-unsupported routes reduce it to 2,381 lines
or 2,431 with reserve. Cross-session delivery wait was not measured.

2026-12-04 Plan 17-09 checks: Release and Clang sanitizer each passed all 50
tests. Offline judgment passed 151 forms with 57,897 admitted and 17,603
excluded records. The measured Core is 2,287 lines; the raw B9 projection is
2,347 lines or 2,397 with reserve, and the frozen tested-unsupported stops
reduce it to 2,327 lines or 2,377 with reserve. Cross-session delivery wait was
not measured.

2026-12-04 Plan 17-10 checks: Release passed all 50 tests in 40.93 s and Clang
sanitizer passed all 50 in 68.80 s. Offline result judgment passed 151 files
with 57,897 admitted, 17,603 excluded and one unjudged no-file form (PREF).
The six B9 input-only files contain 3,000 records: 1,753 admitted and 1,247
excluded. The measured Core is 2,294 lines; with the 50-line Phase 18 reserve,
the projection is 2,344, below the 2,467 tripwire and 2,517 hard stop.
Cross-session delivery wait was not measured.

2026-12-04 Plan 17-11 checks: full Release passed all 50 required tests in 45.67 s; Clang sanitizer passed all 50 in 76.36 s. Offline result judgment passed 151 files with 57,897 admitted and 17,603 excluded; the 16-file input-only census admitted 4,006 and excluded 3,994. Final breadth evidence reconciled 109 candidates across 167 files with zero unresolved candidates. The Core is 2,294 lines; the 50-line Phase 18 reserve projects to 2,344, below the 2,467 tripwire and 2,517 hard limit.

2026-12-04 Plan 18-03 checks: the complete GCC 16.2.0 suite classified 1,692
cases at both `-Os` and `-O0` in 55.316 s; recorded pass floors are 1,265 and
1,224, with five repeat-budget conflicts excluded and two guest faults retained
as failures. The portable tier passed all 36 suites in 35.40 s. A temporary
ADD-immediate decoder mutant lowered the O0 judgment to 1,223 and was rejected
by the pinned manifest. The Core remains at 2,294 lines. Cross-session delivery
wait was not measured.

2026-12-04 Plan 18-04 checks: the pinned revision 5 baseline and revision 6
trial rebuilt with matching AppleClang Release compile options. A one-pair,
one-million-instruction smoke completed across three workloads; its record stays
`trial` and is deliberately refused by the qualification validator. The
25-case throughput contract suite and public-text group passed. This is not a
performance comparison; the ten-pair, 500-million-instruction-per-sample run
remains for the frozen artifact.

2026-12-04 Plan 18-05 checks: the public-text gate passed and the focused
`serial_capture` plus `serial_mutation_lane` checks passed in 4.03 seconds.
Independent review accepted the field-wise padding correction; the Core remains
at 2,294 lines.

2026-12-04 Plan 18-06 checks: the clean portable clone passed 36/36; Release
and Clang/Debug sanitizer passed 50/50 each; vector verification passed all 167
pinned files. The final GCC corpus and network-disabled Linux portable route
matched the frozen ref, with Linux passing 36/36. The schema 2 throughput record
passed ten alternating 500-million-instruction pairs for each of three
workloads in 122.170 s; the record defines a 5% measurement band and no pass
threshold. Quiet-host delivery wait was not precisely timed because execution
resumed during that wait.

2026-12-04 Plan 18-07 checks: the background positive and controls actions
both stopped before observations with `NATIVE_LAUNCH` after LaunchServices
reported `kLSNoExecutableErr`; durations were 2.393 s and 1.920 s. Both built
arm64 executables were present and executable. The qualifier refused the stale
native pointer with `identity_mismatch` in 0.371 s and removed its stale working
qualification file; the original is verified in the v0.4 archive. The signed, metadata and explicit-target positive retries also failed before observations. No native positive or controls result qualifies for the frozen artifact; no controls followed a failed positive and no foreground fallback occurred.

| Phase | Plans | Total | Avg/Plan |
|-------|-------|-------|----------|
| 12 | 2 | - | - |
| 13 | 2 | - | - |
| 14 | 4 | - | - |
| 15 | 7 | - | - |
| 16 | 11 | - | - |
| 18 | 7 | - | - |
| 19 | 16 | - | - |
| 20 | 16 | - | - |
| 21 | 9 | - | - |
| 22 | 10 | - | - |
| 23 | 12 | - | - |
| 24 | 8 | - | - |
| 25 | 4 | - | - |
**Per-Plan Metrics:**

| Plan | Duration | Tasks | Files |
|------|----------|-------|-------|
| Phase 12 P01 | 18 min | 3 tasks | 12 files |
| Phase 12 P02 | 20 min | 3 tasks | 13 files |
| Phase 13 P01 | 19 min | 4 tasks | 10 files |
| Phase 13 P02 | 12 min | 4 tasks | 8 files |
| Phase 14 P01 | 14 min | 3 tasks | 11 files |
| Phase 14 P02 | 25 min | 3 tasks | 11 files |
| Phase 14 P03 | 21 min | 4 tasks | 10 files |
| Phase 14 P04 | 21min | 5 tasks | 11 files |
| Phase 15 P01 | 15 min | 3 tasks | 13 files |
| Phase 15 P02 | about 4h | 3 tasks | 14 files |
| Phase 15 P03 | 55min | 3 tasks | 9 files |
| Phase 15 P04 | 50min | 2 tasks | 12 files |
| Phase 15 P05 | 25min | 2 tasks | 11 files |
| Phase 15 P06 | 16min | 3 tasks | 11 files |
| Phase 15 P07 | 45min | 3 tasks | 14 files |
| Phase 16 P01 | 60min | 3 tasks | 9 files |
| Phase 16 P02 | 45min | 3 tasks | 5 files |
| Phase 16 P04 | 10min | 1 tasks | 9 files |
| Phase 16 P05 | 40min | 2 tasks | 12 files |
| Phase 16 P06 | ~2h | 2 tasks | 10 files |
| Phase 16 P07 | 2 sessions | 3 tasks | 10 files |
| Phase 16 P08 | 75min | 3 tasks | 6 files |
| Phase 16 P09 | 40min | 2 tasks | 8 files |
| Phase 16 P10 | 35min | 2 tasks | 8 files |
| Phase 16 P11 | 26 min | 2 tasks | 11 files |
| Phase 18 P1 | not fully measured | 2 tasks | 4 files |
| Phase 18 P02 | 25 min | 2 tasks | 6 files |
| Phase 19 P01 | 40 min | 2 tasks | 8 files |
| Phase 19 P02 | 90min | 3 tasks | 7 files |
| Phase 19 P03 | 55 min | 2 tasks | 11 files |
| Phase 19 P04 | 45 min | 3 tasks | 7 files |
| Phase 19 P05 | 40 min | 3 tasks | 7 files |
| Phase 19 P06 | 10 min | 2 tasks | 6 files |
| Phase 19 P07 | 40 min | 2 tasks | 4 files |
| Phase 19 P08 | 55 min | 3 tasks | 10 files |
| Phase 19 P09 | 12 min | 2 tasks | 4 files |
| Phase 19 P10 | 40 min | 3 tasks | 12 files |
| Phase 19 P11 | 25 min | 2 tasks | 4 files |
| Phase 19 P12 | 40 min | 3 tasks | 8 files |
| Phase 19 P13 | 55 min | 2 tasks | 9 files |
| Phase 19 P14 | 25min | 2 tasks | 6 files |
| Phase 19 P15 | 25 min | 2 tasks | 8 files |
| Phase 19 P16 | 35min | 2 tasks | 6 files |
| Phase 20 P01 | 55 min | 3 tasks | 3 files |
| Phase 20 P02 | 40 min | 3 tasks | 3 files |
| Phase 20 P03 | 60 min | 3 tasks | 5 files |
| Phase 20 P04 | 25min | 3 tasks | 6 files |
| Phase 20 P05 | 40min | 3 tasks | 9 files |
| Phase 20 P06 | 50 min | 3 tasks | 10 files |
| Phase 20 P07 | 45min | 3 tasks | 7 files |
| Phase 20 P08 | 20min | 3 tasks | 6 files |
| Phase 20 P09 | 45min | 3 tasks | 10 files |
| Phase 20 P10 | 75 min | 3 tasks | 12 files |
| Phase 20 P11 | 40min | 3 tasks | 9 files |
| Phase 20 P12 | 60 min | 3 tasks | 12 files |
| Phase 20 P13 | 35min | 3 tasks | 9 files |
| Phase 20 P14 | 40min | 3 tasks | 7 files |
| Phase 20 P15 | 55 min | 3 tasks | 6 files |
| Phase 20 P16 | about 35 min | 3 tasks | 6 files |
| Phase 21 P01 | 90 min | 3 tasks | 18 files |
| Phase 21 P02 | approx 1h | 3 tasks | 11 files |
| Phase 21 P03 | ~2h | 3 tasks | 10 files |
| Phase 21 P04 | 50min | 3 tasks | 11 files |
| Phase 21 P05 | 5min | 2 tasks | 2 files |
| Phase 21 P06 | 100 min | 3 tasks | 11 files |
| Phase 21 P07 | 1h | 3 tasks | 7 files |
| Phase 21 P08 | 40min | 3 tasks | 5 files |
| Phase 21 P09 | 25 min | 3 tasks | 4 files |
| Phase 22 P01 | 90min | 3 tasks | 10 files |
| Phase 22 P02 | 20min | 2 tasks | 5 files |
| Phase 22 P03 | 25 min | 3 tasks | 5 files |
| Phase 22 P04 | 20min | 2 tasks | 1 files |
| Phase 22 P05 | 55 min | 2 tasks | 13 files |
| Phase 22 P06 | 70min | 3 tasks | 7 files |
| Phase 22 P07 | 55min | 2 tasks | 5 files |
| Phase 22 P08 | 2h | 3 tasks | 3 files |
| Phase 22 P09 | 40min | 2 tasks | 5 files |
| Phase 22 P10 | 25min | 3 tasks | 4 files |
| Phase 23 P01 | 45 min | 3 tasks | 10 files |
| Phase 23 P02 | 90min | 3 tasks | 6 files |
| Phase 23 P03 | not recorded | 3 tasks | 9 files |
| Phase 23 P04 | n/a | 3 tasks | 14 files |
| Phase 23 P05 | long session | 3 tasks | 12 files |
| Phase 23 P06 | 90min | 3 tasks | 12 files |
| Phase 23 P07 | 45 min | 3 tasks | 15 files |
| Phase 23 P08 | 35 min | 3 tasks | 20 files |
| Phase 23 P09 | 60min | 3 tasks | 11 files |
| Phase 23 P10 | long | 3 tasks | 11 files |
| Phase 23 P11 | ~1h | 3 tasks | 15 files |
| Phase 23 P12 | 50min | 3 tasks | 6 files |
| Phase 25 P01 | 4min | 2 tasks | 5 files |
| Phase 25 P02 | 8min | 3 tasks | 2 files |
| Phase 25 P04 | 8min | 2 tasks | 3 files |
| Phase 25 P03 | 8min | 3 tasks | 11 files |

## Accumulated Context

### Decisions

Decisions are logged in the PROJECT.md Key Decisions table. Affecting v0.4:

- 2026-11-23: Owner selected the researched v0.4 Timed Interrupts recommendation
  (three phases: system state/exception tracer, TMU0 interrupt, paced journey and closeout).
- TMU0 counting uses a declared synthetic profile time model, never a hardware
  timing claim; instruction budget, snapshot and audio sample units stay separate.
- Oracle literals are author-derived from the Renesas SH7750 manual, cited per
  literal, written before implementation and paired with negative controls.
- QUAL-01 closes in Phase 14; Phases 12 and 13 each own their own negative controls
  in the canonical check.
- [Phase 12]: 12-01: dormant-equivalence is recorded once from the unmodified Core and compared per program; recorded Core digests are provenance only
- [Phase 12]: 12-01: only LDC Rm,SR/VBR, STC SR/VBR/SSR/SPC/SGR, TRAPA and RTE are decoded for the tracer; refusals return before any mutation as UNSUPPORTED_OPCODE
- [Phase 12]: 12-01: commits live on branch gsd/phase-12-system-state-and-exception-entry-tracer because the commit guard classes main as protected; owner or orchestrator must ff-merge or set git.allow_default_branch_commits
- [Phase 12]: 12-02: LDC/STC/.L breadth refusals return before any mutation as UNSUPPORTED_OPCODE and faulting .L or post-increment forms commit nothing; SSR is masked, SPC and VBR keep every bit
- [Phase 12]: 12-02: the pre-Phase-12 P4 neighbour behaviour is a committed 76-line baseline from f7c0729 that the current Core reproduces and the provenance suite renders from the suite table
- [Phase 12]: 12-02: Gate G12 passes with 183 inserted Core lines against the 1,200-line bound; the literals stay author-derived (QUAL-03) and the verifier accepts the gate
- [Phase 13]: 13-01: the tracer Core implements the whole TMU0 register model at once (three divisors in one table, full TCR and TSTR refusal predicate, phase-preserving re-anchor); 13-02 adds the tests that pin /16, /64 and the refusals
- [Phase 13]: 13-01: interrupt acceptance runs at the run-loop top after the fetch-validity check; entry consumes no budget and no tick, and wake is 0 while UNF and UNIE are both set so the hot path stays one compare otherwise
- [Phase 13]: 13-01: the tracer literals are hand-derived and the handler SR is 0x70000071 (the handler's TST sets T before STC SR); first timer src commit 9d11d0f follows the literals and red-run commit bd17086; Core insertions 311 of 1200
- [Phase 13]: 13-02: no Core change was needed for the breadth groups; every group passed on the 13-01 Core and the Core stays at 311 inserted lines of 1200 (1305 total lines with the header)
- [Phase 13]: 13-02: the new handlers read SR as their first instruction so entry is shown to leave IMASK and T unchanged; the p4-neighbours output (76 rows plus its GROUP line) is the committed pre-timer baseline
- [Phase 13]: 13-02: Gate G13 passes (split equality, ten of ten mutants killed in their named groups, no scheduler or Holly routing, 311 insertions); expectations are author-derived with a throwaway reference interpreter, so literals stay non-independent (QUAL-03)
- [Phase 14]: 14-01: the TCOR0-after-whole-ticks resync rows are a separate suite-only guest (suite_timer_resync_tcor_*), so the five-block resync guest and its pinned digests are unchanged; the stale-anchor mutant survives the 48dc07f suite (checks=24) and dies on the new rows (checks=34)
- [Phase 14]: 14-01: tests/required-suites.json is schema 2 (required 34 kept as the full list, portable 27, local_toolchain 7); DREAMBLAST_TIER=portable|full is forced on every configure, re-read from the cache and recorded in check.json; a portable result never stands in for compiled-guest qualification
- [Phase 14]: 14-01: every later suite is added to required, exactly one tier array and the hard-coded expected, expected_portable and expected_local sets in tests/test_scene_qualification.py in the same commit; tier_contract (10 counted controls) is the 27th portable suite
- [Phase 14]: 14-02: TCOR0 0x100 at /4 gives a 4,112-instruction period against a measured handler of 1,151 (A released) and 1,153 (A pressed); the period is at least 3.5 times the handler and period plus handler stays below the 16,384-instruction wait window
- [Phase 14]: 14-02: the probe of the final image lists exactly two undecoded encodings (AND #imm,R0 and SHLD Rm,Rn); the Core gains two scene-gated arms, 12 inserted lines (323 of 1,200, 1,317 total lines); literals precede the first Core commit by ancestry
- [Phase 14]: 14-02: the paced consumer keeps its own tile-colour model updated from the sampled word it observes at each completed tick; the wrap is proved by redrawing tile 0 red over green at tick 17 and pixels-only-in-handlers by source revision changes while busy is 1 (256 per tick)
- [Phase 14]: 14-02: Gate G14 met at the serial end state (sanitizer check then Release check at 34 suites, verify-positive on the Release identity, six controls green); paced_state and paced_guest_contract are registered in 14-03
- [Phase 14]: 14-03: owner answered Background only (2026-11-25): the own-window observation is unavailable with reason not-authorised and never counted as passed, and the old 216-byte and 484-byte native lanes are not re-run on the current Core
- [Phase 14]: 14-03: the native paced lane compiles the unmodified shared host source with the admitted descriptor; background input is delivered by direct canvas responder calls (window not key, app not active, zero queued OS events), and the lane rebuilds per run from the canonical Release directory
- [Phase 14]: 14-03: the paced image digest is bound into the Release and sanitizer full-tier checks (manifest, image and controls digests, eight cases, per-configuration evidence copy); tools/qualify_paced.py claims only what passed and refuses with six named codes; inventory is now 37 suites (29 portable, 8 local); Core size unchanged at 323 inserted lines, 1,317 total
- [Phase 14]: 14-04: the control-ledger output-cap check runs just before the tests stage, not right after configure, so the existing harness contract keeps its meaning
- [Phase 14]: 14-04: QUAL-04 stays open; this plan produced its exact-artifact inputs (frozen-source digests, Core size both ways, measured costs) and independent review, verification, audit, archive and tag remain lifecycle steps
- [Phase 14]: 14-04: owner answer Background only carried through closeout; own-window evidence unavailable (not-authorised) and the old 216-byte and 484-byte native lanes not re-run on the current Core

Affecting v0.5:

- 2026-12-01: Owner selected v0.5 Outside Programs and Integer Breadth (four phases, 15–18) over the
  float and vblank scopes, and approved fetch-only, hash-pinned test vectors and the public-domain
  serial example with nothing derived from them committed.
- 2026-12-01: Owner chose to audit Sega developer-document links in v0.5, then re-source or remove
  any link a value rests on alone.
- [v0.5 roadmap]: QUAL-07, QUAL-10 and QUAL-11 moved into Phase 15; QUAL-06 closes in Phase 18 with its
  baseline taken in Phase 15 before the first dispatch change; QUAL-08 stays in Phase 18.
- [v0.5 roadmap]: instruction forms added in Phase 16 are judged by the Phase 15 lane as they are
  added; Phase 17 covers only the remaining forms.
- 2026-12-01: Owner approved the v0.5 roadmap and wording corrections. No downloaded vector data, program
  source or binary is committed; project-authored hashes, names, counts, rules and expected results are.
- 2026-12-01: Owner chose to replace the Yamaha audio-manual links with the Sega links, to build a small
  Linux image from official Ubuntu 24.04 packages (network approved; no other project's image), and to end
  `LDTLB`, `MOVCA.L`, `OCBI`, `OCBP` and `OCBWB` as tested unsupported stops.
- 2026-12-01: Upstream game plan saved in `research/V05-GAME-PLAN.md`; read it before any v0.5 phase work.
- 2026-12-01: Owner chose net growth for the Core size stop: total lines in `src/` and `include/` may not
  pass 2,517 (`v0.4` total 1,317 plus 1,200), checked in Phases 15–18. This replaces the v0.4
  inserted-lines reading for v0.5.
- [Phase 15]: 15-01: control ledger pinned by raw-byte SHA-256 and entry count; appended history, last element enforced, pin control lines are fixed labels — A ledgered line that held its own digest would depend on its own bytes; the history keeps earlier states visible
- [Phase 15]: 15-01: ledger now holds 86 required entries; every later ledger change appends a new pin element in the same commit — Removing or changing a required control must fail the canonical check before the ledger is used
- [Phase 15]: 15-01: throughput baseline commit b66c819 taken on a loaded host; A/A pair ratios 0.95 to 1.08 are the noise floor for later A/B comparison — No pass threshold; closeout rebuilds the baseline commit and alternates old and new
- [Phase 15]: LDC and LDC.L to SSR store the source word unchanged (manual section 9.50 operation lines); hardware SSR reserved-bit readback stays an unknown
- [Phase 15]: Coverage: a decoded manifest pattern with no judged form, or a judged pattern the Core refuses, fails as unjudged_mismatch; decoded-word total not pinned
- [Phase 15]: CPU split: the guest seam block moves with the CPU; shared accessors are static inline in the private header
- [Phase 15]: CMake sorts the identity source names so core-inputs.txt equals the derived Core source list in order
- [Phase 15]: 15-06: decode is a 48-row static table with a per-instance index and one switch; disjointness is a probe assertion, no runtime assert; no measured loss so the table stays
- [Phase 15]: Public text is checked on current files at every acceptance path; README, the verification page and .DS_Store files are outside the evidence identity
- [Phase 16]: 16-01: source pinned by full SHA-256 in the record before any fetch; a verified source is kept, not re-downloaded
- [Phase 16]: Plan 16-02: no stop condition at the first reader's reading; verdict left to the independent second reader of 16-03
- [Phase 16]: 16-06: program flag adds only large RAM and the exit rule; the scene flag stays the device flag (A-02)
- [Phase 16]: 16-07: DIV1 shifts Rn in place first, so with m equal to n the operand is the shifted value
- [Phase 16]: 16-08: SCBRR2 accept set is exactly 0x1A per the gate record and A-12 (plan text any-byte superseded)
- [Phase 16]: 16-08: Serial store values are masked to access width before the exact-value test
- [Phase 16]: 16-08: Drain pending is bytes left after the call; start_offset is the next byte's offset when nothing is copied
- [Phase 16]: serial_pending in the outside runner line is the held count before the single drain; the drain itself reports bytes left.
- [Phase 16]: Both serial guests write bit rate 26 (accept table admits only 0x1A); alias-extended-by-one mutant is equivalent, lane uses end-moved-down
- [Phase 16]: Keep the outside program consumer in a separate full-tier suite and pass its image path and literal-derived expectations at runtime.
- [Phase 16]: The public snapshot does not expose PR directly; verify the literal PR through final PC and DB_STOP_PROGRAM_RETURN.
- [Phase 17]: 17-01: freeze the 109-form candidate identity before changing Core; the baseline is 1,770 `src/` plus `include/` lines, with 50 lines reserved for Phase 18.
- [Phase 17]: 17-01: compare data accesses in corpus cycle order; those events follow their instruction fetch by one cycle, and fetch values come from the opcode table.
- [Phase 17]: 17-01: the current 32-bit private bus judge accepts byte, word and long accesses; malformed widths and access-list overflow are refused.
- [Phase 17]: 17-03: commit B2 manual expectations before Core; admit its twelve rows only in the program profile; use sign-bit-biased unsigned comparisons for signed predicates and keep the existing unsupported routes.
- [Phase 17]: 17-04: commit B3 manual expectations before Core; admit its seventeen arithmetic and logic rows only in the program profile; use widened unsigned carry/borrow and sign-bit overflow formulas without signed overflow in C.
- [Phase 17]: 17-04: keep the five existing tested-unsupported routes; B3 leaves the post-stop estimate at 2,435 lines or 2,485 with the Phase 18 reserve, so B4 may proceed.
- [Phase 17]: 17-05: commit all twelve B4 manual expectations before Core; follow §9.83's Rm operation text for SHAD despite the Table 7.6 label discrepancy; use unsigned masks for portable arithmetic right shifts and SHAD's negative shift-by-32 case.
- [Phase 17]: 17-05: all twelve B4 vector files admit 500/500 records; the 2,124-line Core leaves the raw tail projection at 2,464 lines or 2,514 with the Phase 18 reserve, and the five existing tested-unsupported routes remain frozen.
- [Phase 17]: 17-06: write B5 manual expectations before Core; keep seven forms program-only and MACH/MACL private, with five multiply files result-judged and both STS files manual-routed because their vector outputs select the opposite MAC half.
- [Phase 17]: 17-06: retain all 3,500 B5 input records in the census; at 2,168 Core lines, the raw B6–B9 projection is 2,461 lines or 2,511 with Phase 18 reserve, and the five existing tested-unsupported routes reduce it to 2,428 or 2,478, so B6 may proceed.
- [Phase 17]: 17-07: all eight B6 forms use offline vector judgment; their 4,000-record census admits 2,523 and counts 1,477 unaligned-data exclusions. Keep the forms program-only and commit memory updates only after checked accesses succeed.
- [Phase 17]: 17-07: at 2,207 Core lines, the raw 36-form B7–B9 projection is 2,447 lines or 2,497 with reserve; after the five frozen unsupported routes it is 2,414 or 2,464, so Plan 17-08 may proceed.
- [Phase 17]: 17-08: all fourteen B7 forms use offline vectors; their 7,000-record census admits 4,965 and counts 2,035 unaligned-data exclusions. Correct the four `110011xx` immediate operation labels against Renesas Table 7.5 before Core changes; at 2,268 lines the raw B8–B9 projection is 2,415 or 2,465 with reserve, while the five frozen stops reduce it to 2,381 or 2,431.
- [Phase 17]: 17-09: add CLRS, SETS, and TAS.B only to the program profile; keep DBR, Rn_BANK and SGR transfers tested-unsupported. Correct the LDC.L classifier to use bits 11–8 before judging results; at 2,287 lines, B9 remains below the Core tripwire with the 50-line Phase 18 reserve.
- [Phase 18]: The first GCC tracer is 20000121-1.c at -Os: it has an explicit zero return and needs no headers or directives.
- [Phase 18]: Accept only DB_PROGRAM_EXIT with DB_STOP_PROGRAM_RETURN, tag 0x45 and R0 zero; tag abort as 0x46.
- [Phase 18]: 18-04 keeps A/A separate from revision 5/6 A/B; qualification requires at least ten alternating pairs and 500 million retired instructions per sample. The pre-freeze smoke remains trial evidence, and changes below 5% are below the measurement band without a performance pass threshold.

Affecting v0.6:

- 2026-12-04: Owner selected v0.6 Single-Precision Float over Holly/vblank (three phases, 19–21). Holly/vblank is the v0.7
  candidate. Read `research/V06-GAME-PLAN.md` before discussing or planning any v0.6 phase.
- [v0.6 roadmap]: requirements map to the phase that completes them: Phase 19 FPU-02, FPU-04, FVEC-01, GUEST-01; Phase 20
  FPU-01, FPU-03, FPU-05, FPU-06, FVEC-02..05; Phase 21 GUEST-02, GUEST-03, QUAL-13..16. SZ=1 pair moves moved from the game
  plan's Phase 20 to Phase 19 so FPU-02 closes in one phase; Phase 19's guest is the add/sub/mul tracer and Phase 21 widens it.
- [v0.6 roadmap]: Core stop is 3,150 total lines in `src/` and `include/` (v0.5 total 2,294 plus 856), warn at 2,835; total versus
  inserted reading, own code versus a copied float library, the TestFloat/QEMU reference fetch, cause/flag and FTRC NaN policy,
  the outside-program hunt and guest startup FPSCR are discuss-phase confirmations. API revision stays 6.
- [v0.6 roadmap]: the project license now also gates any copied float library; own C17 code avoids that gate.
- [Phase 19]: Float model defaults to flush after rounding; flush-before kept as a variant argument pending evidence
- [Phase 19]: Bank mapping: vector fp1 is the FR view and fp0 the XF view for either FPSCR.FR (fixed-physical-bank assumption false)
- [Phase 19]: FLUSH-RULE open: corpus cannot separate flush before from after rounding; flush after rounding used
- [Phase 19]: Plan 19-03: flush after rounding used while FLUSH-RULE stays OPEN; FADD refuses already-loaded FPSCR outside the reachable subset
- [Phase 19]: Float guest uses two rounding phases with a plain inline LDS FPSCR; scene profile kept; later-phase float list explicit
- [Phase 19]: Stage line limits are 3150 - 500 - remaining: tracer 2470, moves 2540, transfers 2630, refusals 2650, final 2650
- [Phase 19]: Float ledger pending entries name a stage (moves or transfers), not a plan id, so the public fixture carries no planning vocabulary
- [Phase 19]: 19-08: pair FMOV stores go only to memory whose writes cannot refuse; a pair store to a device window faults with nothing written
- [Phase 19]: Plan 19-10: FADD, FSUB and FMUL share one wrapper; FLUSH-RULE stays OPEN with no edge literal
- [Phase 19]: Float coverage bus read carries DN so LDS.L FPSCR is decoded; FLUSH-RULE stays OPEN
- [Phase 19]: FD=1 refuses float forms as unsupported until Phase 20 adds the FPU-disable exception (FD1-REFUSAL)
- [Phase 19]: Float lane closure compares ledger and manifest sums with the pinned composition 36 + 13 = 49 and 49 + 6 + 11 = 66
- [Phase 19]: 19-14: float consumer reads image via freopen; two-phase literals only; float.c in fixture source hashes
- [Phase 19]: Float guest controls: two-phase shape, wrong-rounding expects the toward-zero add value; ledger pinned at 383 entries
- [Phase 20]: FTRC of any NaN is H'80000000 per the manual table; FLUSH-RULE stays OPEN because the manual worked FMUL example matches neither implemented flush variant but matches a third (grid), now in the model
- [Phase 20]: Division and square root have no flush edge (proved in the model test comments); the edge literals sit on multiply, fmac and the manual example
- [Phase 20]: Breadth predictions frozen: 801 admitted, 5699 excluded, 6 ftrc-disagree ids; no fpscr-flags-set rule (zero FPSCR changes)
- [Phase 20]: 20-03: literals and sweep use the grid flush reading; flush-grid literals are a separate pending group never counted until the Core adopts the rule
- [Phase 20]: Flush rule decided by the manual worked example (grid); Core change in 20-10; flush-grid pending until then; gate PASSED
- [Phase 20]: FD exception: one check before the unsupported stop; entry retires nothing and consumes no budget; not-taken BT/S stays an ordinary-instruction model (slot case pinned with BF/S)
- [Phase 20]: 20-06: bit-edit forms (FSTS, FLDS, FNEG, FABS, FLDI0, FLDI1) need only the PR guard; FCMP, FLOAT, FTRC also re-check the supported FPSCR; no new arm touches cause or flag bits
- [Phase 20]: 20-07: breadth ledger core_commit carries the breadth freeze commit; judged_without_records applies to breadth files
- [Phase 20]: Batch B/C estimates revised to ~93/86 lines from measured 1.43x batch A growth; limits unchanged, projection 2892 under 3150
- [Phase 20]: Float mutation lane generic functions live in a shared module; older lane scripts untouched
- [Phase 20]: 20-10: shared round-and-pack tail uses the grid flush rule; FDIV and FSQRT land with two rows; flush-grid entries of batches A and B counted, FMAC entry pending
- [Phase 20]: 20-11: batches A and B landed in the float lane; FMAC is the only refused form until batch C; nan-pattern records ledgered under the pre-written rule
- [Phase 20]: FMAC: 64-bit window with top bits at bit 60 plus sticky, one rounding through the shared tail; NaN screened in the wrapper
- [Phase 20]: Plan 20-13: float lane judges all 49 files equal to the frozen prediction; FMAC nan-pattern record ledgered, empty refused list accepted and controlled
- [Phase 20]: Plan 20-14: lane holds 20 mutants (19 plus flush-after-rounding from the flush amendment); both flush mutants judged by group flush-grid
- [Phase 20]: 20-15: determinism mutant added, lane 21 mutants; program profile sets SR.FD by host event at fixed retired count; Core refuses FPSCR without DN so only rounding mode changes
- [Phase 20]: Phase 20 closed: public float docs state seven open items; closure verdict PASSED, final Core 2767 lines
- [Phase 21]: Linux gate 21-01: EXECUTED FAILED with PASSED-AFTER-FIX (GCC-only warning in mutant replacement text, test defect); final-reference run in 21-07 proves the fix, QUAL-15 stays open
- [Phase 21]: 21-02: no new literal needed; all eight added float mutants killed by existing hand-written literals under named case ids
- [Phase 21]: 21-02: determinism saved-SR check is per profile and variant (scene: handler word; program: SR at fault with T of last FCMP/GT)
- [Phase 21]: 21-03: compare word built from forward conditional branches because the scene profile decodes no flag-to-register transfer; conversion integer is a separate volatile word (no displacement load decoded)
- [Phase 21]: 21-03: -frounding-math added to FLOAT_FLAGS (probe image byte-identical); -fno-fast-math never added
- [Phase 21]: Float guest determinism: status register load boundaries read from the instruction word at the program counter (run result opcode is fault-only); reset mode skips the frame right after reset (not valid until drawn)
- [Phase 21]: ORDER MECHANISM: two-invocations; full tier runs portable suites first in their own CTest invocation because JUnit report order is registration order and COST only changes execution
- [Phase 21]: Second Linux run recorded unavailable (invalid_runtime_evidence, tests-stage bound); QUAL-15 OPEN; verdict PASSED-QUAL-15-OPEN
- [Phase 21]: Plan 21-08: Linux run 3 at FINAL REF 2 executed 47 suites, 46 passed, harness_contract failed (test defect: asserts 180 s default while Linux route exports 600 s); QUAL-15 OPEN, verdict STOPPED, fix is a new plan and new final reference
- [Phase 21]: Plan 21-09: FINAL REF 3 8be1416; Linux run 4 EXECUTED PASSED, QUAL-15 SATISFIED, verdict PASSED

Affecting v0.7:

- 2026-12-05: v0.7 Holly Interrupts and Progressive Vblank started (three phases, 22-24). Read `research/V07-GAME-PLAN.md`
  before discussing or planning any v0.7 phase. The owner accepted community-grade Holly/SPG evidence, labelled: claims are
  agreement with those sources and declared choices, never hardware accuracy.
- [v0.7 roadmap]: requirements map to the phase that completes them: Phase 22 HOLLY-01, HOLLY-02, SPG-01, VER-01, VER-03;
  Phase 23 HOLLY-03, SPG-02, SPG-03, VID-01, VID-02, VID-03, VER-02; Phase 24 OUT-01, QUAL-17..20. The video profile and first
  frame-counting guest arrive in the Phase 22 tracer; VID-02 and VID-03 close in Phase 23.
- [v0.7 roadmap]: Core stop is 3,500 total lines in `src/` and `include/` (now 2,767), warn at 90% (3,150); on overrun drop
  scan-out tuples and the outside gate first. API revision stays 6 unless the Phase 22 tracer needs an additive revision 7.
- [v0.7 roadmap]: the `video.s` gate (OUT-01) is droppable with a recorded reason and never blocks the milestone; its register
  writes are logged in the Phase 22 gate before any font shim is written. The Sega ROM font is never copied.
- [v0.7 roadmap]: P19-IN-04 stays deferred unless a float-touching change triggers it.
- [Phase 22]: Legacy stage tables stay frozen at 3,150 and 2,835; STOP22 3,500 and WARN22 3,150 drive the default mode and p22 stages
- [Phase 22]: Plan 22-02: the SPG model returns anchor offsets and the digest is pinned only after hand frames and an independent exact-fraction recompute agree
- [Phase 22]: Plan 22-03 gate PASSED on the owner's reading (K header plus emulator keys, community-grade shared lineage, no hardware measurement); four rows re-derived by fresh-context reviewers, latch row on a second attempt
- [Phase 22]: Holly state lives in one private nested struct; public header untouched, API revision stays 6; stray-bit refusal applies to SPG_LOAD too
- [Phase 22]: 22-06: Holly guests are short tagged word arrays; cases differ only by patched pool data halfwords
- [Phase 22]: 22-07: suite constants are tied to the literal table by row name or derived tag, events agree three ways, entry-state and slot use different pairs so the due instant lands on both slot and non-slot boundaries
- [Phase 22]: Logging handler (INTEVT appended at a log pointer, source cleared by branching on INTEVT) serves the priority and schedule guests; schedule entry counts follow a hand-derived parity rule
- [Phase 22]: Holly controls: value-free reasons where possible; record holds control names and reason prefixes checked against the suite source
- [Phase 22]: API revision stays 6 for the video profile; Core 2,938 of 3,117, no limit raised
- [Phase 23]: Stop codes stay distinct: value refusals UNSUPPORTED_OPCODE, address refusals STORE_FAULT or LOAD_FAULT; new-core-work stop rows are pinned before the Core knows them
- [Phase 23]: Plan 23-02: clocked guests load behind a four-instruction prologue writing r0/r1; patch indices stay guest-relative and moved counts are old value plus 4 (PC plus 8 bytes)
- [Phase 23]: ISTEXT and ISTERR sources read as sources that never set; stores stay accepted and ignored. Clock refusals: SPG_LOAD with FB_R_CTRL bit 23 clear and a bit 23 change while the SPG runs. Core total 2,944.
- [Phase 23]: Scanout cases reuse the stops guest through a park hook; the crosscheck assembles hand-written mnemonics, never regenerated text
- [Phase 23]: Holly probe covers the 38 video refusal rows; the reset case reads four registers before any guest write
- [Phase 23]: 23-06: status rows patch the existing stat guest per row; lane prints mutant time on its own line so MUTANT lines are ledgerable
- [Phase 23]: 23-07: fresh-run checks read the API revision from the header helper; the throughput 5-to-6 comparison stays historical
- [Phase 23]: Drop rule keep: scan-out projection 2962 of 3150; API revision 7 additive
- [Phase 23]: 23-09: VGA row ships from a named frame row table; FB_W_CTRL 0x8 and the K bit copy stay declared; scene profile searches only the first row
- [Phase 23]: TMU0 reload 0xFFFFFFFF accepted; counter equation exact at three entries; video guest handler restricted to decoded opcodes and admission refuses others
- [Phase 23]: Unsupported-profile control asserts fault 0xA05F6930 (first scene-refused entry store), not the stale 0xA05F80CC
- [Phase 23]: Ledger lines follow what suites print: float lane 29/29, Holly crosscheck 29 guests 1180 words

Affecting v0.8:

- 2026-12-09: Owner settled four v0.8 decisions (do not reopen): separate `dreamblast-elf` loader module with its own 350-line bound; 128 KiB ELF profile window (`0x8C010000–0x8C030000`); a new boot profile id with FPSCR round-to-nearest (`0x00040000`) and `DB_API_REVISION` 8; stub ledger documents current behaviour only.
- [v0.8 roadmap]: requirements map to the phase that completes them — Phase 25 ELF-01..ELF-07, VER-05, VER-06; Phase 26 BOOT-01..BOOT-04, STUB-01..STUB-02, CONS-01..CONS-04; Phase 27 VER-04, VER-07, QUAL-21..QUAL-23 (24/24 mapped). Loader stop 350 (warn 315) for `loader/`; Core stop stays 3,500.
- [v0.8 roadmap]: Core and loader totals are recorded side by side, never as a saving; no ELF or flat binary is committed; no KOS/retail/BIOS/disc/hardware-accuracy/hosted-CI/signing claim.
- [Phase 25]: Loader checks EI_VERSION only and ignores OSABI/ABIVERSION
- [Phase 25]: e_phnum 0 or above the enforced bound of 16 is refused as a bad program-header count
- [Phase 25]: Reason names live in a static const table; loader uses only memset/memcpy with no allocation or I/O
- [Phase 25]: Refusal edge rows use phoff==length and filesz=length-offset+1 so the real bounds checks fire
- [Phase 25]: Loader mutation lane stays loader-only: plain cc -O1 over loader sources plus one harness, never the Core or a sanitizer
- [Phase 25]: Each mutant owns a distinct harness case, so a kill is attributable to its exact group and case; the baseline unmutated copy must pass first
- [Phase 25]: 14 named mutants kill cleanly without memory unsafety: the span-sum mutant produces a safe false refusal and the phnum off-by-one is killed by a wrong acceptance
- [Phase 25]: 25-03: the provenance suite derives the 25/26/10/14 counts from the header, case tables and fixture and asserts them; the loader record reads the Core total live and uses core_limit=3500
- [Phase 25]: 25-03: loader/ is now copied into the measurement contract's synthetic source tree so the root dreamblast_elf target configures with BUILD_TESTING=OFF

### Pending Todos

None.

### Blockers/Concerns

- Phase 16 is complete and independently verified. The unmodified serial example passes through installed and
  relocated SDK consumers under the separate direct-load program profile. Its Windows runner remains unqualified
  because the subprocess path is POSIX-oriented.
- Native evidence remains bounded by the owner's "Background only" answer: own-window key-event delivery is
  unavailable, and the older 216-byte and 484-byte native lanes remain unqualified. Phase 16 documents these limits.
- Phase 17 is complete: all 11 plans passed, with 109 witnessed candidate routes, zero unresolved forms, final Release and sanitizer checks, and the counted evidence report. The 2,294-line Core preserves the 50-line Phase 18 reserve. See `phases/17-integer-breadth/17-EVIDENCE.md`, `17-11-SUMMARY.md` and `17-VERIFICATION.md`.
- Phase 18 owns the remaining v0.5 closeout requirements. Hosted CI remains unqualified.
- Plan 18-06 is complete: the frozen portable, Release, sanitizer, GCC, Linux and paired throughput evidence is recorded in `phases/18-real-c-debt-and-closeout/18-HEADLESS-EVIDENCE.md`. The A/B record is validated; its 5% measurement band has no performance pass threshold.
- Plan 18-07 is blocked: direct launch aborts in AppKit `RegisterApplication` before guest observations. LaunchServices is running. A privileged service restart is an optional local host diagnostic, not a prerequisite for building or testing the emulator core. Controls remain gated on a passing positive. Signing/notarization are deferred until distribution; Spotlight is unrelated.
- The retained local toolchain and downloaded vector corpus live only in ignored build directories; do not rebuild
  the toolchain or commit downloaded source/data/binaries.
- Release and sanitizer canonical checks share a compiled-guest checkpoint; run them serially. Launch checks in the
  background by default and preserve existing no-retry and authority stops.

## Deferred Items

| Category | Item | Status | Deferred At | Milestone |
|----------|------|--------|-------------|-----------|
| debt | P18-WR-04 Linux lane retained-artifact and arm64 dependence (trigger: hosted CI or a non-arm64 runner) | deferred, project owner | 2026-12-05 | v0.7 |
| debt | P18-WR-08, WR-09 gcc_torture timeout and selector precedence (trigger: next measured GCC corpus run) | deferred, project owner | 2026-12-05 | v0.7 |
| debt | P19-IN-04 float judging corpus gaps (trigger: first float-touching Core change) | deferred, project owner | 2026-12-05 | v0.7 |
| debt | LINUX2-holly_mutation_lane 60 s per-test bound under amd64 translation (trigger: native amd64 runner or a measured bound) | deferred, project owner | 2026-12-05 | v0.7 |
| debt | video-profile data-alias form consistency, src/db_internal.h alias comment, read_bus hardening, video unsupported-string wording (trigger: next Core change touching alias_view, read_bus or a new memory kind) | deferred, project owner | 2026-12-05 | v0.7 |
| docs | stale public counts and the README intro in docs/verification.md and README.md; holly_stops.json deciding-function fields; test-private SUITE_VIDEO_PROFILE (trigger: next edit of those files) | deferred, project owner | 2026-12-05 | v0.7 |

## Completed Local Milestone

v0.3 Compiled Homebrew: 3 phases, 5 plans, 12/12 requirements, independently
verified and locally archived under .planning/milestones/v0.3*; local annotated
tag v0.3. Details: MILESTONES.md and milestones/v0.3-MILESTONE-AUDIT.md.

## Boundaries and Stops

Original bootstrap completed within 2 jobs/12 GiB/5400 seconds; no renewal/rebuild.
Preserve CUA no-retry and OS privacy settings. Launch automated apps and tests in
the background by default. Physical pixels/audibility, hardware timing, general
KOS/retail/game compatibility and hosted CI remain unqualified. Package 0.0.1 is
unreleased. License/publication/visibility, remotes/hosted spending,
protected/owner-held content, paid/physical tests and sibling changes retain their
authority boundaries.

## Next Actor

The orchestrator presents the v0.8 roadmap for approval; on approval, planning starts at Phase 25 (`/gsd-discuss-phase 25`). v0.8 research (four V08-ELF reports plus the adversarial game plan) is complete; requirements and roadmap are written; no phase is planned yet.

## Operator Next Steps

- Review the v0.8 roadmap (Phases 25–27, 24/24 requirements), then approve and start planning at Phase 25.

## Session

**Last session:** 2026-12-09T19:17:26.674Z
**Stopped at:** Phase 25 complete, ready to plan Phase 26
**Resume file:** None
