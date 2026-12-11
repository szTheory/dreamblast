# Owner-supplied cross-project advice — 2026-12-09, verified

The owner passed a read-only cross-project meta-analysis of ~20 sibling emulator
projects (their planning records, docs and git history; nothing built or run). This page
records what was checked against Dreamblast's own evidence, what was adopted, adapted or
rejected, and what needs an owner decision. It is dated input, not authority.

Tags: `[S]` source fact · `[O]` project observation · `[I]` inference/recommendation ·
`[U]` unknown · `[D]` owner decision.

## Method

Six read-only lenses ran on 2026-12-10, each verifying claims against this repository's
code, git history and planning records; no builds, no sibling test suites. Sibling
repository names and paths are deliberately omitted per the owner's provenance rule.

## Verdicts

| Claim from the advice | Verdict | Evidence | Decision |
|---|---|---|---|
| 986 commits/30d; 421 on 2026-12-05 | PARTLY / stale | `git rev-list --count HEAD` = 999; 2026-12-05 = 421 exactly | Adopt the 12-05 spike as real; ignore the stale total |
| 107 `build*` dirs, ~4.5 GB | STALE count, true size | 109 dirs, 4.4 GB, all matched by `.gitignore:/build*/` | Recommend pruning stale ones; keep `build-phase9` (toolchain/guest evidence) |
| Branch says phase 17, state says phase 27 | TRUE | `gsd/phase-17-integer-breadth`; `STATE.md:3` phase 27 | Rename at milestone close |
| Remote CI never run | FALSE (obsolete) | 9 `gh run` entries, latest green 2026-12-09; public remote | Fix the stale `ROADMAP.md:117` sentence; no action otherwise |
| Unpushed commits | TRUE | Branch has no upstream; 611 commits ahead of remote `main` | Owner decision — do not push (public repo is a scrubbed snapshot) |
| No stale worktrees | TRUE (none) | `git worktree list` = one entry | Orphaned `agent-*` branches are dead weight, not worktrees |
| ~548 docs commits / >45% | PARTLY; worse | 714/999 = **71.5%** touch `.planning` or `docs` (`.planning` alone 628) | Adopt as the headline process signal |
| ~3.4k core C vs ~72 tests | PARTLY | 3,047 core + 314 loader = 3,361 lines; 60 `tests/test_*` files | Size right; test count stale |
| STATE past a few hundred lines | TRUE | 549 lines | Archive history; keep a short current-state page |
| Phases past ~15 plans | TRUE historically | Max 16 (v0.6); current 4/5/5 | Watch, not urgent |
| Verification fingerprints include planning files | TRUE for PLAN/SUMMARY; false for STATE/ROADMAP | Fingerprint unions the phase's PLAN/SUMMARY; shared planning docs excluded | Adopt: refresh reports at milestone end, not per doc edit |
| Generic no-retry rules on a flaky harness | PARTLY | Rules scoped to CUA/expensive lanes | Reject the generalization; keep scoped rules |
| Owner flagged ten hours of ceremony | TRUE | `RETROSPECTIVE.md:51` exact quote | Adopt the process brakes below |
| ~3 commits/plan | TRUE | 42 phase-ID commits for 14 plans in phases 25–27 | Adopt: one docs commit per plan, not three |
| No PVR beyond four registers | TRUE | `dreamblast.h:29-32`; `src/dreamblast.c:52-57` | Already known |
| No AICA beyond a PCM counter | STALE (understated) | 2,561-word register file, voice tuple, key-on/loop, PCM16 from 2 MiB RAM | Correct the record; no ARM7/DSP is the real gap |
| No GD-ROM/firmware/media | TRUE | No such symbols in `src/`/`include/`/`loader/` | Already known |
| No Maple | FALSE | Four registers + bounded GETCOND writing buttons/triggers/stick | Correct the record |
| Owner has seen nothing real | PARTLY (owner-observed) | Host opens a window, draws a 320×240 RGB565 frame, plays PCM; `check_host.py` asserts `window_visible` and captures pixels | Run and show it; then add the cheap PVR test card |
| KOS hello is long term behind SPU/Maple/GD/serial | TRUE | `ROADMAP.md:108-109` | Reject KOS as the first visible milestone |
| ~151 SH-4 integer forms | PARTLY | 182 decode rows: 154 integer + 28 FPU; "151" is the vector-file count | Correct the number in future docs |
| SingleStepTests are emulator-generated, not hardware | TRUE | Pinned manifest; `docs/verification.md:912-918,946`; `README.md:105` | Already explicit |
| Oracle literals frozen before code | PARTLY | True for CPU/Holly and later float breadth; original float code predates its literal fixture | Keep the discipline; don't overclaim ancestry |
| Mutation lanes | TRUE | Four lanes: elf 14/14, holly 45/45, serial 10/10, float 29/29 | Already strong |
| Claim ladder / evidence tiers | FALSE (absent) | Only the wiki's `[S]/[O]/[I]/[U]/[D]` tags and prose limits | Adopt a small claim table |
| External oracles | PARTLY | Third-party emulator-generated vectors + vendor manual; no hardware oracle | Keep; label the gap |
| Bugs live at bus/DMA/interrupt/device seams | PARTLY | ~43 seam/device suites, ~23 CPU/float, ~12 infra; **DMA: 0 tests** | Adopt DMA as a named gap |
| Real-time target | FALSE (aspirational only) | `AGENTS.md:14`; roadmap L5 unstarted; `docs/verification.md:543-544` disclaims | Adopt a measured target + gate at the performance milestone |
| Throughput measured | TRUE | 159.2M → 262.8M instr/s, separate from stage costs | Keep the two records distinct |
| Time model is retired-instruction | TRUE | `DB_MAX_BUDGET`; `profile.work_unit`; synthetic TMU/Holly ratios | Owner decision: keep or move to a master tick |
| ABI/behaviour/state-format separate | FALSE | One `DB_API_REVISION`; no state format; no save state | Adopt before save states |
| Bus/DMA timed ordering | PARTLY | Interrupts ordered at loop top; bus is a test seam; no DMA | Adopt a design note before DMA |
| libfuturo fit doc stale | TRUE | Dated 2026-11-09; header/contract hashes changed; maps Dreamblast as rev 4 | Adopt: re-hash and re-map now |
| libfuturo is frame-granular, no time units/snapshots | PARTLY | Synthetic-step and NES-tick units exist; snapshots exist with fresh-process exceptions | Adapt: request a *Dreamcast* unit/profile |
| Dreamblast supports a narrow scene adapter | TRUE | Rev 8, opaque handle, caller-owned buffers, analog triggers, RGB565/555, PCM16 | Adopt: host-side shim, labelled non-conforming |

## Adopted

1. **Visible result before more breadth (recommended milestone scope).** `[I]` First run
   the existing native scene host for the owner (window + tile + PCM, already proven by
   `check_host.py`), then the cheapest genuinely new visible core result: an admitted
   ~484-byte PVR/VRAM test-card guest on the scene profile that writes VRAM and sets the
   four FB registers — no Core change. Adversarial check: a fixture-only demo proves the
   host path, not hardware or game compatibility; label it as evidence, not a support claim.
2. **Process brakes.** `[I]` One docs/SUMMARY commit per plan instead of three; fix a
   bookkeeping failure inside the step rather than spawning a prerequisite plan; archive
   STATE history and keep the current-state page short; record delivery-wait cost; one
   squash PR + release per phase when the owner authorises pushing. Adversarial check:
   reduce bookkeeping, never the safety gates or the evidence.
3. **Claim table.** `[I]` Add a small claim/over-claim table to `docs/verification.md`
   (what is proved, what is not, and by which test), rather than a new ceremony.
4. **Performance target and gate.** `[I]` At the performance milestone, set a measured
   real-time/throughput bar and an instruction-count gate with an expiring allowlist.
   Keep the existing throughput record and stage costs separate.
5. **libfuturo refresh + narrow shim.** `[I]` Re-hash the current header/contract and
   re-map Dreamblast (now rev 8, input/audio/serial present); build a host-side
   `db_*` shim labelled non-conforming (scene profile, RGB565→RGB24 in host, buttons-only
   input, retired-instruction budget as `LF_TIME_SYNTHETIC_STEP`), proved by one generated
   fixture and one installed consumer. Report the eight extension requests explicitly
   rather than bending the Core.
6. **DMA gap and four-axis versioning.** `[I]` Name DMA as the unmodeled seam; decide
   behaviour-revision and state-format axes before any save-state work.

## Adapted

- "No-retry rules" → keep the existing scoped rules (CUA, expensive lanes); do not add a
  generic rule.
- "libfuturo has no time units/snapshots" → it has synthetic-step/NES-tick units and
  snapshots; request a *Dreamcast* unit and profile/snapshot identity instead.
- "Verification fingerprints include every doc edit" → only the phase's PLAN/SUMMARY;
  STATE/ROADMAP edits are excluded.

## Rejected / not applicable

- **KOS hello as the first visible milestone** — explicitly long-term behind SPU, Maple,
  GD syscalls and serial (`ROADMAP.md:108-109`); the scene host and a PVR test card are the
  honest near-term visible results.
- **Pushing the 611 local commits now** — the public remote is a scrubbed snapshot; this
  needs an owner decision and a publication review, not an autonomous push.
- **Deleting all `build*` dirs** — safe (all ignored) but `build-phase9` holds retained
  toolchain/guest evidence; prune only after checking.

## Owner decisions needed

1. **Next milestone scope** `[D]`: visible-result milestone (recommended) vs more breadth.
2. **Time model** `[D]`: keep the documented retired-instruction synthetic model, or
   schedule a master-tick migration before AICA/ARM7/PVR breadth.
3. **Hygiene** `[D]`: whether to publish/merge the 611 unpushed commits (public repo is a
   scrubbed snapshot) and rename the branch; whether to prune ~4.4 GB of ignored builds
   (preserve `build-phase9`).

## Provenance

Inputs: owner-supplied cross-project advice dated 2026-12-09; six read-only verification
lenses run 2026-12-10 against this repository's code, git history and planning records.
No sibling repository was built or run; sibling names and paths are omitted. Confidence:
high for the file/commit evidence cited; medium for recommendations. This page records
verification and recommendations, not owner decisions.
