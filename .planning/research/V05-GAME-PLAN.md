# v0.5 upstream game plan (Phases 15–18)

**Date:** 2026-12-01. Read before discussing or planning any v0.5 phase. "Owner" items
are decisions; everything else is a recommendation for discuss and plan to confirm.
Labels in the source reports: [OBS] observed, [INF] inferred, [UNK] unknown.
Detail: [Phase 15](V05-PHASE15.md), [Phase 16](V05-PHASE16.md),
[Phases 17–18](V05-PHASE17-18.md), [candidate research](NEXT5-RECOMMENDATION.md).

## Owner decisions on record (2026-12-01)

- Replace the Yamaha audio manual links as well as the Sega links with pinned community or
  emulator sources, labelled lower grade; label the one unsourced check as a gap.
- Linux run: build a small image from the official Ubuntu 24.04 base with gcc, CMake and
  Python from Ubuntu's package servers. That network use is approved. Record the image
  content ID and tool versions. Do not use images built for other projects.
- `LDTLB`, `MOVCA.L`, `OCBI`, `OCBP` and `OCBWB` end as tested unsupported stops.
- Core limit: 2,517 total lines in `src/` and `include/`.
- Vectors and the serial example are fetched by pinned hash; no downloaded data, source or
  binary is committed.

## Step zero: preserve v0.4 evidence before any build, test or tool edit

Editing guest tool files forces a rebuild that overwrites unarchived v0.4 outputs.
Copy to a new ignored `build-keep-v04/` and record digests:

- `guest/` in `build-phase9`, `build-phase10` and `build-phase14` (manifests and products).
- `evidence/ctest.xml` in `build-p14` and `build-p14-san`.
- The live consumer, control and positive records listed in the Phase 15 report.
- `build-phase14/native/runs/` (records are archived; bundles and SDK are not).

Then use a new build directory. Never run the toolchain bootstrap. Run no native lane
before Phase 18. Finder `.DS_Store` files in `tests/` and `tools/` already change the
source identity; Phase 15 excludes them.

## Phase 15: Third-Party Judge (about 5 plans)

1. Preconditions: step zero, control-ledger pin (digest plus count) including the
   mutant result lines, throughput baseline with A/A pairs. No Core edit.
2. **Stop gate:** private header and bus pointer (NULL by default) on the unsplit Core,
   harness linked to the shipped library, run the 48 decoded vector files. No recipe
   edits yet. Cut to three files first if this exceeds one executor.
3. Lane contract: explicit fetch, per-file hashes, C comparator, first-match exclusion
   rules written before the first run, missing corpus fails, portable contract suite.
4. Split into `dreamblast.c`, `db_cpu.c`, `db_internal.h`; one decode row table with a
   per-instance 64 KiB index and one switch; old-versus-new sweep over all words and
   profiles; one derived source list; re-anchor mutants with the same groups; one guest
   rebuild.
5. Remove prose from source identity while public-text checks still run; replace vendor
   manual links; record line count.

The planner may fold plans 1 and 2 if one executor can hold them.

## Phase 16: First Outside Program (about 3 plans)

- Add the 15 forms the program executes; leave its two dead-code forms to Phase 17.
- Profile `dreamcast-direct-load-program`: return-address sentinel and new return stop,
  zeroed registers, scene-sized RAM, no video, audio or input devices.
- Uncached alias: RAM fetch and PC-relative reads only. Cache control and serial
  registers accept only the exact values the program writes, cited from the SH7750 manual.
- Host output: Core-owned 4,096-byte buffer and a drain call; a full buffer stops without
  retiring. API revision 6, once for the milestone.
- **Changed from the report:** do not expose the baud register in the public API. Check
  the expected value 26 through a private test seam.
- Expected greeting, baud value and retired count (326, hand count) are committed before
  Core code and confirmed by a second reader.
- Call it "transmit capture". It is not serial-port emulation, cache support or a loader.

## Phase 17: Integer Breadth

- Batches: calls and memory; compare; arithmetic and logic; shifts; multiply (about 63
  forms), then the tail: multiply-accumulate moves, global-base-register forms, other
  transfers, hints and hard cases (about 44 forms).
- Only the program profile admits new forms; diagnostic and scene refusals are unchanged.
- Admit global-base-register forms. Debug-base, register-bank and saved-register moves,
  `TRAPA`, `RTE` and status-register loads stay unsupported in this profile.
- `PREF`: no effect on RAM, refusal for store-queue addresses, manual values first.
- Fix the remaining-form list from the real decode table before the first batch. After
  the first batch, project the remaining lines from measured lines per form.

## Phase 18: Real C, Debt and Closeout

- Runner: `-Os` and `-O0`, project startup and stubs, return sentinel, closed directive
  table, one named reason per test, committed outcome list with source hashes. Any change
  fails until updated; the floor comes from the first fully classified run. Separate local
  lane required at closeout.
- Compile census (nothing ran): 1,454 `-Os` and 1,377 `-O0` programs link out of 1,692.
- Speed: rebuild the baseline commit and alternate old and new at least 10 pairs; treat
  under 5% as not measurable; no pass threshold.
- Order: first test run, Linux attempt and trial speed run; fixes; public wording and
  lists; independent review; freeze; serial gates with the native lane last, copying its
  records at once; verification; integration audit; archive; tag.

## Core line budget

| Phase | Estimate | Ceiling (warn) | Running total at ceiling |
|---|---|---|---|
| 15 | 140–230 | 250 | 1,567 |
| 16 | 280–450 | 400 | 1,967 |
| 17 | 470–720 | 500 | 2,467 |
| 18 | fixes | 50 | 2,517 |

Unused room rolls forward. The central case ends near 2,362; the all-high case near
2,797. Cut order, each as a tested unsupported stop: multiply-accumulate, `SLEEP` and
saved-register loads; then the cache and memory-management forms (already decided). A
further cut of vectored forms needs the owner. Never compress code to pass the limit.

## Delivery

One plan check per phase, a second only for blockers. Portable tier with parallel jobs
(measured 23.4 s to about 11 s; confirm with repeated Release and sanitizer runs). Full
serial checks at phase end. Review before freeze. Record wait time per phase.

## Adversarial pass on the combined plan

| Challenge | Response |
|---|---|
| About 16 or more plans, roughly twice v0.4 (synthesizer estimate) | Each phase has a stop gate; Phases 15 and 16 stand alone |
| Line budget likely trips in Phase 17 | Forms the C programs need come first; cut order fixed above |
| Judge exclusions could encode a mistaken reading | Every rule cites the manual and is written before the first run |
| A test hook lives in the production structure | Private header, NULL by default, never installed; sweep proves behavior |
| Serial and cache writes become compatibility claims | Exact accepted values, listed unsupported items, narrow naming |
| Hand-counted serial expectations share one reader | Second reader before code; never regenerate them from the Core |
| Test programs are tiny and share the compiler | Integration evidence only |
| Replacement audio and input sources are not independent | Labelled lower grade; no new hardware claim |
| Removing prose from identity weakens claim binding | Public-text checks run at acceptance; closeout review reads final text |

## Confirm at discuss

- **15:** file split and runtime bus pointer; table dispatch; exclusion rules; lane tiers;
  ledger pin form; prose set; baseline workloads.
- **16:** 15 forms; alias scope; accepted register values; profile name, sentinel and
  state; drain shape; revision 6; fetch tiering and the rights quotation.
- **17:** batch list; unsupported list above; budget tripwires.
- **18:** runner levels, stubs, directive table and budgets; speed band; debt list;
  parallel portable tests.
