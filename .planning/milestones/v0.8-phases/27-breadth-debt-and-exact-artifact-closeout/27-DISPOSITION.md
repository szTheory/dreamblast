---
phase: 27-breadth-debt-and-exact-artifact-closeout
plan: "03"
recorded: 2026-12-10
sources: STATE.md Deferred Items table, the Phase 26 review (WR-05, IN-02), the Phase 25 line-check record (the stale p25-final line), the Phase 26 security register (the refreshed stub digest)
---

# Phase 27 carried-debt disposition

Every carried finding has exactly one disposition: fixed, accepted with a reason, or
deferred with an owner and a trigger. Each row was checked against the tree with the
read-only evidence named in its Evidence cell. Finding prefixes P18-, P19-, WR- and IN-
name the review of that phase and are used only in this planning record. No Core, loader
or product source changed in this task.

| Finding | Class | Disposition | Evidence | Owner | Trigger | Reason |
|---|---|---|---|---|---|---|
| P18-WR-04 | warning | deferred | `grep -n CORE_LIMIT tools/linux_portable.py` still shows `CORE_LIMIT = 3150` (line 35) and lines 750-751 still refuse any result host other than arm64 or aarch64, so the portable lane still assumes one arm64 host | project owner | hosted CI or a non-arm64 runner | - |
| P18-WR-08 | warning | deferred | the pinned corpus tool `tools/gcc_torture.py` is unchanged since `09d89f9 feat(18-03): pin GCC torture outcome floor`, so its harness timeouts are not re-measured | project owner | the next measured GCC corpus run | - |
| P18-WR-09 | warning | deferred | the selector-precedence site in `evaluate_selector` of `tools/gcc_torture.py` is unchanged since `09d89f9`; no negation-plus-operator selector was measured | project owner | the next measured GCC corpus run | - |
| P19-IN-04 | info | deferred | `git log -1 --format=%h -- src/db_fpu.c` prints `2c2a565 feat(20-12): FMAC with an exact wide adder rounded once`, so no float source changed since the Phase 19 record; no committed randomized Core-versus-model test exists | project owner | the first float-touching Core change | - |
| alias-read-bus | warning | deferred | `src/db_internal.h:103` keeps the program/elf alias comment, `src/dreamblast.c:843` keeps the `read_bus` hardening, and the video unsupported-string wording is unchanged; no Core memory-kind change has landed | project owner | the next Core change touching alias_view, read_bus or a new memory kind | - |
| LINUX2-holly_mutation_lane | platform difference | deferred | the v0.7 disposition row stands; `CMakeLists.txt:218` still sets `TIMEOUT 60` on `holly_mutation_lane` and no `TIMEOUT` was edited in Phase 27 | project owner | a native amd64 runner or a measured per-test bound change | - |
| docs-stale-counts | docs | fixed | the public-group PASS after Task 2 (`python3 -I tests/test_evidence_contract.py --group public`) with `lists 56 now` in both files | - | - | the README intro now names the video and direct-load ELF profiles and the stale 47 portable-inventory parenthetical is corrected to the live 56 in README.md and docs/verification.md |
| holly-stops-deciding-function | docs | deferred | `tests/fixtures/sh4/holly_stops.json` is unchanged since `dd03ded fix(23): pin the accepted side of the running display control guard` | project owner | the next edit of tests/fixtures/sh4/holly_stops.json | - |
| suite-video-profile-comment | docs | deferred | `tests/test_holly_state.c` is unchanged since `ba5179e fix(24): resolve the destination before the ignore check and tighten two statements` | project owner | the next edit of tests/test_holly_state.c | - |
| WR-05 | warning | deferred | the public `db_profile` struct in `include/dreamblast/dreamblast.h:65-74` still carries `initial_sr, initial_vbr, initial_fpscr, initial_pr` unchanged since `6788b58 fix(26): WR-01 document and test ELF serial drain support`, and the Phase 26 review disposition stands | project owner | next public-API change or v0.9 planning | - |
| IN-02 | info | accepted | `loader/dreamblast_elf.h:51` declares `dbelf_flatten` with no machine parameter, so the loader is a pure transform and the malformed-mode assertion proves the consumer itself does not mutate the machine | - | - | the loader is a pure transform with no machine parameter, so the malformed-mode assertion proves the consumer itself does not mutate the machine |
| p25-final-stale-core | docs | fixed | plan 27-04 refreshes the record to the live Core total via the `--live` record validation; the stale `core=3003` at `25-LINE-CHECKS.md:10` is superseded by the live `core=3047` in `27-BREADTH.md` | - | - | plan 27-04 refreshes the record to the live Core total |
| 26-security-stub-sha | docs | accepted | `26-SECURITY.md` T-26-05 now quotes the live `stub_sha=eea6f77af0b6 stub_controls=12`; `27-BREADTH.md` line 50 is the pre-fix historical measurement (`4df74e79f0d8`/7) | - | - | the audit-trail digest was refreshed in `d389c13`; the ledger digest and control count advanced again in the phase 27 review fix IN-04, and both records now state which value is live and which is historical |

Rows: 13; fixed 2; accepted 2; deferred 9.

No Core, loader or product source changed in this task; only this planning record was
written.
