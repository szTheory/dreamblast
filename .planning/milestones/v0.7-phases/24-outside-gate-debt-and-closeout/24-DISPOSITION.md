---
phase: 24-outside-gate-debt-and-closeout
plan: "01"
recorded: 2026-12-05
sources: v0.6 debt disposition (Phase 18 and 19 carry-ins), Phase 21 review (IN-02, IN-04, IN-05), Phase 22 review fix (WR-02, IN-01), Phase 23 review fix (IN-01 and the Holly literal note), Linux run 1 of this phase
---

# Phase 24 carried-debt disposition

Every carried finding has exactly one disposition: fixed, accepted with a reason, or deferred with an owner and a trigger. Each row was checked against the tree at `7f45cac` (the Core is the Phase 23 close, 2,956 lines) with the read-only command named in its Evidence cell. Finding prefixes P18-, P19-, P21-, P22- and P23- name the review of that phase and are used only in this planning record.

| Finding | Class | Disposition | Evidence | Owner | Trigger | Reason |
|---|---|---|---|---|---|---|
| P18-WR-04 | warning | deferred | `grep -n CORE_LIMIT tools/linux_portable.py` still shows the constant at 3150 (line 35) and lines 750 and 751 still refuse any result host other than arm64 or aarch64, so the portable lane still assumes one arm64 host | project owner | hosted CI or a non-arm64 runner needs the portable lane | - |
| P18-WR-08 | warning | deferred | harness timeouts under load can pin as failures; Linux run 1 of this phase is a fresh load-sensitive timeout (build stage bound, host load 34 to 48), the same family; the pinned corpus tool `tools/gcc_torture.py` is not edited | project owner | the next measured GCC corpus run | - |
| P18-WR-09 | warning | deferred | selector negation precedence in `evaluate_selector` of `tools/gcc_torture.py` (lines 564 to 567); read-only scan of the retained GCC 16.2.0 archive under gcc.c-torture: 3,918 C files, 390 target or xfail selectors on dg lines, 0 use a negation or the word not, so 0 combine a negation with another operator (scope of the scan: that directory only; it is not the pinned corpus selection logic) | project owner | the next measured GCC corpus run | - |
| P18-IN-01 | info | accepted | `git log -1 --format=%h -- tools/throughput.py` prints 133174b, unchanged since an earlier phase; no throughput A/B record is made in this milestone | - | - | no new throughput A/B record is made this milestone; if one is made, the final-arm identity tie is fixed first |
| P19-IN-02 | info | fixed | `check_limit_copies` in `tests/test_core_bound.py` compares STOP and HARD_LIMIT with `CORE_LIMIT` of `tools/linux_portable.py` on every `measure()`; differing-copy controls `limit-copy-differs` and `limit-copy-differs-first` are in `controls()`; commit ea6c5f6; 0 Core lines | - | - | - |
| P19-IN-04 | info | deferred | `tools/float_census.py` line 508 still reports `unmatched_rules`; `git log -1 --format=%h -- src/db_fpu.c` prints 2c2a565, so no float source changed since; no committed randomized Core-versus-model test exists | project owner | the first float-touching Core change | - |
| P21-IN-02 | info | accepted | `tools/float_guest.py` `check_forms` (line 380) is still a static presence check over reachable words, called at line 422 | - | - | declined by instruction in Phase 21; the 21 result rows and compare bits catch missing execution for most forms; coverage is presence plus result agreement, not executed-form coverage |
| P21-IN-04 | info | accepted | `tools/verification.py` `LEDGER_PINS` at line 584; no digest or count changed by the earlier reformat | - | - | declined by instruction and not reopened; the reformat is harmless and later pins sit on their own lines |
| P21-IN-05 | info | accepted | `tools/linux_portable.py` line 841 still guards `first.json` per scratch only; the guard is a name check inside the given scratch | - | - | the intended trade for not writing a tracked file; this phase uses `head.json` and records every run in the phase record |
| P22-WR-02 | warning | accepted | `STOP22 = 3500` at line 46 of `tests/test_core_bound.py`; the 3,117 phase stop is still enforced as the p22 stage limit | - | - | 3,500 is the owner's milestone stop; the stricter per-stage limits stay in record mode |
| P22-IN-01 | info | accepted | `src/db_cpu.c` line 658 keeps the inline TMU0 entry (`tmu_fire`) beside the shared entry noted at line 97 | - | - | the inline TMU entry statement is pinned by mutation anchors, so changing it breaks the pins |
| P23-IN-01 | info | accepted | `src/db_holly.c` line 81 still holds the `h->running == 0U` conjunct | - | - | removing the conjunct is a Core edit that moves a pinned anchor for about one line saved; no Core edit is made for debt |
| holly-literals-frame-rate-a | info | accepted | `grep -n "59.94" tests/fixtures/sh4/holly_literals.json` shows the negated not-claimed entry at line 7, pinned by `tests/test_holly_metadata.py` | - | - | class info: it is a statement that the figure is not claimed, and widening the frame-rate scan to this fixture would move the Holly provenance pins |
| holly-literals-frame-rate-b | info | accepted | `grep -n "60 Hz" tests/fixtures/sh4/holly_literals.json` shows the quoted source anchor (a register heading text) | - | - | class info: it quotes the source verbatim as an anchor, and widening the frame-rate scan would move the Holly provenance pins |
| LINUX2-holly_mutation_lane | platform difference (test bound under amd64 translation) | deferred | Linux run 2 at FINAL REF: `holly_mutation_lane` hit its 60 s CTest TIMEOUT at 60.038 s on the translated run; the same suite took 14.486 s natively in the Release full check at the same reference and passed there, in the clean clone and in the sanitizer check; JUnit `final.junit.xml` SHA-256 `7c14da5ae0d2129414d295e5a1220cd6b5992595d535c4a856ed902c4c8b3df0` | project owner | a native amd64 Linux runner, or a measured per-test bound change for the translated tier | no TIMEOUT edit or bound change is made after the final reference; the portable Linux run therefore ends 51 of 52 passed |

Counts: 15 rows, 1 fixed, 9 accepted, 5 deferred. The LINUX2 row was added by plan 24-08 for Linux run 2 (`LINUX RUN 2: EXECUTED FAILED`, one failing suite).

No row exists for Linux run 1 (no `LINUX1-` rows): the run is UNAVAILABLE with reason code container_timeout, so it produced no failing suite. The Linux run produced one tool observation that is not a carried finding and has no suite behind it: the reason text of a build-stage timeout in `tools/linux_portable.py` reports the tests-stage bound (600 s) while the build stage bound is 180 s (see the Linux run record). It is deferred, owner project owner, trigger the next change to `tools/linux_portable.py`; the file is not edited in this plan.

No Core edit was made for debt: `git diff --quiet 0eae4d0 -- src include` exits 0 at the end of this plan.

The 3,117 phase budget lapsed with Phase 22 when the owner raised the milestone stop to 3,500; it is recorded as owner-decided, not debt.
