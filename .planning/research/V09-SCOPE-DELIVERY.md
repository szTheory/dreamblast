# v0.9 Scope and Delivery — Visible Result (PVR Test Card)

**Date:** 2026-12-10. Upstream of GSD: this is a scope/delivery lens, not discuss, plan or execute work.
**Selected scope (owner):** run the existing native scene host for the owner, then add an admitted original
PVR/VRAM test-card guest that writes VRAM and sets the four framebuffer registers, preferably with no Core
change. Keep the milestone small and cut workflow churn.
**Tags:** `[S]` source fact · `[O]` project observation · `[I]` inference/recommendation · `[U]` unknown ·
`[D]` owner decision.

## Proposed phases

Two phases, continuing at **28**. One visible phase and one closeout phase is genuinely smaller than three:
the host run and the test card are one coherent visible journey (fixture → load → VRAM/register writes →
copied frame), and closeout is a distinct evidence gate. A single phase would either bury closeout in the
visible phase or make the owner wait for expensive qualification before seeing the result.

### Phase 28 — Visible Result: Native Scene Host and PVR Test Card

**Goal:** The owner sees the existing native scene host run, and an admitted original test-card guest writes a
deterministic pattern to VRAM and sets the four framebuffer registers so the existing API copies it back with
an independently expected pattern — with no Core change.

**Success criteria (observable):**
1. The installed/relocated SDK and native scene host build and launch on the current Mac; the window is visible
   and draws the admitted 484-byte scene guest's 320×240 RGB565 frame (and PCM callback evidence), with the run
   recorded background-only and any own-window capture recorded `unavailable` with a reason if not authorized.
2. A new project-original test-card guest (color bars or checkerboard) is admitted with exact source revision,
   build recipe/toolchain, content digest and rights; it writes a deterministic pattern into scene VRAM and
   sets `FB_CFG_1=5`, `FB_CFG_2=9`, `FB_SIZE=0x0013bc9f` and an aligned in-VRAM `FB_ADDR`.
3. `db_copy_framebuffer` returns the expected 320×240 RGB565 little-endian snapshot (640-byte stride, 153,600
   bytes); an independent oracle (Python model or static table) matches every checked pixel; a wrong register
   value, wrong address, missing output or malformed fixture fails with a distinct reason.
4. The test card is displayed through the existing host (fixture override or a separate lane) with the admitted
   exact identity; the existing scene guest, its digest and its evidence remain unchanged.
5. No Core change: `src/` and `include/` stay at 3,047 lines (stop 3,500), `DB_API_REVISION` stays 8, and the
   loader stays 333 lines (stop 350).

**Requirements:** VIS-01, VIS-02, VIS-03, VIS-04, VIS-05.
**Depends on:** nothing in v0.9; consumes the existing scene profile, four PVR registers and native host.

### Phase 29 — Claim Table, Debt and Exact-Artifact Closeout

**Goal:** The visible-result evidence joins the canonical check with a one-page claim table, carried debt is
triaged, and the milestone closes with exact-artifact qualification, independent review/verification and a
local tag — nothing pushed or published.

**Success criteria (observable):**
1. The new suite(s) join the canonical check with the inventory pin and ledger pin in one commit; the sanitizer
   tests-stage addition is measured at the phase gate, and the 180 s bound is kept only if the measured addition
   fits.
2. `docs/verification.md` carries a one-page claim/over-claim table: what the visible result proves (host path,
   VRAM writes, four registers, copied RGB565 frame), what it does not prove (PVR/TA rendering, textures,
   hardware accuracy, game compatibility) and by which test.
3. Carried debt is triaged (fixed, deferred with trigger and owner, or accepted); public-text corrections are
   fixed before FINAL REF; `STATE.md` stays a short current-state page with history archived.
4. Exact-artifact qualification records FINAL REF, the product-only identity pair, Core/loader totals and
   bounds, inventory, per-configuration `check.json`/JUnit hashes, stage seconds, the timeout bound and the
   Linux record; runs are serial and background-only.
5. Independent review, phase verification, integration audit, local archive and local tag `v0.9` pass; nothing
   is pushed or published; check and delivery-wait costs are recorded.

**Requirements:** VER-08, QUAL-24, QUAL-25, QUAL-26, DOC-01.
**Depends on:** Phase 28.

## Requirements sketch

Use the v0.8 one-sentence, testable style. `VIS` and `DOC` are new prefixes; `VER` continues at 08 and `QUAL`
at 24. `[I]`

### Visible result

- **VIS-01**: The existing installed and relocated SDK consumers and native scene host build and launch on the
  current macOS host; the window is visible and draws the admitted 484-byte scene guest's frame, with the run
  recorded background-only and own-window capture recorded `unavailable` with a reason if not authorized.
- **VIS-02**: A project-original, source-built test-card guest is admitted with exact source revision, build
  recipe/toolchain, content digest and rights; it writes a deterministic pattern into scene VRAM and sets the
  four framebuffer registers to the scene profile's accepted row (`CFG_1=5`, `CFG_2=9`, `SIZE=0x0013bc9f`,
  aligned in-VRAM `ADDR`), with no Core change.
- **VIS-03**: `db_copy_framebuffer` returns the expected 320×240 RGB565 snapshot and an independent oracle
  matches every checked pixel; wrong register value, wrong address, missing output and malformed fixture each
  fail with a distinct reason.
- **VIS-04**: The test card is displayed through the existing host with the admitted exact identity; the
  existing scene guest, digest and evidence are unchanged.
- **VIS-05**: `src/` and `include/` stay at 3,047 lines (stop 3,500), `DB_API_REVISION` stays 8 and the loader
  stays 333 lines (stop 350).

### Verification

- **VER-08**: The new test-card suite(s) join the canonical check with the inventory pin and ledger pin in one
  commit; the sanitizer tests-stage addition is measured at the phase gate and the 180 s bound is kept only if
  the measured addition fits.

### Quality, debt and closeout

- **QUAL-24**: `docs/verification.md` carries a one-page claim/over-claim table naming what the visible result
  proves, what it does not prove and the test that proves each row.
- **QUAL-25**: Carried debt is triaged; public-text corrections are fixed before FINAL REF; `STATE.md` is kept
  short with history archived; the milestone is tagged locally and nothing is pushed or published.
- **QUAL-26**: Final exact-artifact qualification records FINAL REF, the product-only identity pair, Core/loader
  totals and bounds, inventory, per-configuration check/JUnit hashes, stage seconds, the timeout bound and the
  Linux record; independent review, phase verification and integration audit pass; check and delivery-wait
  costs are recorded.

### Process

- **DOC-01**: Each plan lands at most two commits (one implementation/test, one docs/SUMMARY) and bookkeeping
  failures are fixed inside the step; no separate prerequisite plan is created for an inventory, ledger,
  validation, security or STATE update.

## Non-goals

Cut all of these from v0.9. `[I]` They are later milestones, not "while we are here" work.

| Non-goal | Why cut now |
|---|---|
| PVR/TA rendering (polygons, tiles, textures, translucency, depth, fog) | The test card only writes VRAM and four registers; rendering needs a pixel-exact oracle and a separate milestone. |
| Any PVR register beyond the four FB registers | No new device behavior; the scene profile already refuses the rest. |
| Textures, palettes, CLUT, mipmaps, render-to-texture | Not needed for a flat RGB565 test card. |
| AICA/ARM7/DSP, new audio behavior | The existing PCM path is enough; no ARM7/DSP exists. |
| DMA, bus arbitration, timed device scheduling | Zero DMA tests today; a named later gap. |
| Master-tick time-model migration | Owner decision pending; not needed for a static test card. |
| Save states, persistence, VMU | Separate versioning/identity work. |
| Disc/media (ISO9660/GDI/CDI/CHD), BIOS/firmware boot, GD-ROM | Separate untrusted-input and boot milestones. |
| Performance work (cached interpreter, dynarec, real-time target) | Measure later; this milestone is correctness/visibility only. |
| libfuturo shim/adapter | Separate adoption decision; the current contract still lacks a Dreamcast profile. |
| New host/platform (Linux/Windows), hosted CI changes, signing/notarization | Existing authority boundaries. |
| New API profile or API revision bump | The scene profile and revision 8 already suffice. |
| Core or loader changes | "Preferably no Core change"; host/tooling/fixture work is allowed. |
| Rewiring the outside serial/video examples | Changes admitted evidence for no milestone requirement. |
| KOS/retail/game compatibility claims | A fixture demo proves the host path, not hardware or game support. |
| Screen-capture permission changes or OS privacy settings | Optional capture; denial is recorded, never a pass. |
| Push/publication/release | Public repo is a scrubbed snapshot; needs a separate owner decision. |

## Dependencies and risks

### Blockers (must resolve in Phase 28)

| Item | Evidence | Mitigation |
|---|---|---|
| Native host must be rebuilt/run against API revision 8 | `[S]` `docs/verification.md` says native-host evidence hashing the macOS host source/tools is stale after revision 8 and was deliberately not refreshed; no native host was launched for that change. | First plan is a host tracer: build portable core, stage the admitted guest, install the package, build and launch the bundle using the README steps. Record the run. |
| The owner must actually see the window | `[D]` The milestone's purpose is a visible result for the owner. | Launch in the background and tell the owner it is up; the self-test proves `window_visible` without capture permission. Do not force focus. |
| Fixture admission path is pinned | `[S]` `tools/encode_scene_fixture.py` accepts only `tests/test_scene_framebuffer.c` and the two reviewed case names. | Extend the encoder deliberately with the new case name, or add a separate encoder/admission; pin the new digest and rights. This is tooling, not Core. |

### Watch items (do not block; measure or record)

| Item | Evidence | Handling |
|---|---|---|
| Screen Recording permission | `[S]` `check_host.py` uses nonprompting `CGPreflightScreenCaptureAccess`; denial is `unavailable`, never a pass. | Do not request permission. Record capture as unavailable if not already authorized. |
| LaunchServices/`open` delivery | `[S]` v0.7/v0.8 list LaunchServices delivery unqualified; README uses `open .../dreamblast-scene-host.app`. | Prefer `open`; fall back to direct executable launch if `open` is unreliable. Record the method. |
| Sanitizer tests-stage bound | `[S]` v0.8 sanitizer tests-portable ran 178.5 s of a 180 s bound. | Measure the new suite at the phase gate; keep 180 s only if it fits; never widen after a timeout. |
| Canonical inventory growth | `[S]` inventory is 78 = 56 + 22 with six coordinated edits. | Add the new suite(s) and the ledger pin in one commit; derive counts mechanically. |
| Core/loader line bounds | `[S]` Core 3,047/3,500; loader 333/350. | No Core change expected; record both totals side by side. |
| Phase numbering/state drift | `[S]` `state.json` currently lists 25–27; continue at 28. | Make ROADMAP, REQUIREMENTS and state agree at milestone creation. |
| Branch hygiene | `[S]` branch is `gsd/phase-17-integer-breadth`, no upstream, 611+ commits ahead; `STATE.md` is 560 lines; two planning files are modified. | Rename/prune at milestone close only if the owner decides; do not push. |
| Rights | `[S]` The existing 484-byte fixture is `local_use_only`; no downloaded binary is committed. | The test card is project-original; pin source/recipe/digest/rights; no downloaded content. |
| Existing guest may already satisfy the intent | `[S]` The 484-byte scene guest already writes VRAM and sets the four registers (`case_two_page_guest_words`); the frame is a solid background with sentinel pixels, not a test card. | Biggest scope lever: confirm in discuss whether a new pattern is required or the existing guest plus a documented register/VRAM trace is enough. |

## Effort shape

Use the project's own history, not invented numbers. `[S]`

- **Milestone size:** v0.8 was 3 phases / 14 plans (4/5/5); v0.7 3/30; v0.6 3/41; v0.5 4/36; v0.4 3/8.
  v0.9 targets **2 phases / 4–6 plans**, roughly half of v0.8. Phase 28: 3 plans (host run; test-card fixture
  and admission; headless oracle and host display). Phase 29: 2–3 plans (canonical inventory and claim table;
  debt and exact-artifact; review/verification/archive).
- **Per-plan execution:** historical executor plan durations were 14–36 minutes; review, fix and verification
  handoffs were 10–40 minutes each. Plan-check revision loops cost 1–2 rounds (about 20–30 minutes each) when
  gates cannot fail or verifies are unreachable.
- **Check cost:** focused suites are seconds; full Release was 99–134 s; sanitizer 283–295 s; clean-clone
  portable 133 s; Linux translated 350 s. v0.8's four FINAL REF runs were serial and background-only.
- **Wall-clock shape:** Phase 28 is short if the host builds; the long tail is Phase 29 (sanitizer/Linux,
  review fixes, re-verification). Delivery waits hide in: owner observation timing, host build and
  LaunchServices, shared-host load on the sanitizer lane, and re-verification after any shared-file fix.
  Record `DREAMBLAST_DELIVERY_WAIT_SECONDS`; do not default it.
- **Comparison:** v0.8 spent 14 plans and 71.5% docs-touching commits; v0.9 should spend about half the plans
  and at most two commits per plan. `[S]` The 42 phase-ID commits for 14 plans (about 3 per plan) is the
  behavior to brake.

## Process brakes

Make the roadmap and requirements enforce these, so execution cannot spawn extra plans or commits. `[I]`

### Exact commit cadence

1. **Per plan: at most two commits** — one implementation/test commit and one docs/SUMMARY commit. A docs-only
   plan lands one commit. No third "state/ledger/verification" commit.
2. **Inventory and ledger pins ride in the same commit as the change that causes them** (the v0.5 lesson).
   Raise a control count and append the pin together.
3. **No separate prerequisite plan for a bookkeeping failure.** If an inventory, ledger, validation, security
   or STATE update fails, fix it inside the step that owns the change.
4. **Run validate and security at phase close**, not at the milestone audit.
5. **Refresh verifier fingerprints once at milestone end.** Fingerprints include the phase's PLAN/SUMMARY, not
   STATE/ROADMAP; do not re-verify per doc edit.
6. **One squash PR + release per phase only when the owner authorizes pushing.** Do not push the 611 local
   commits as part of v0.9.

### Artifact set

- `.planning/ROADMAP.md` — v0.9 milestone entry, phases 28–29, rolling refresh.
- `.planning/REQUIREMENTS.md` — VIS/VER/QUAL/DOC requirements.
- `.planning/phases/28-.../` and `.planning/phases/29-.../` — PLAN.md, SUMMARY.md, VERIFICATION.md; no
  per-doc-edit verification churn.
- `.planning/research/V09-SCOPE-DELIVERY.md` — this file.
- `docs/verification.md` — the one-page claim/over-claim table.
- `README.md` — one short visible-result run section (or reuse the existing host section).
- Local tag `v0.9`; nothing published; no new committed binaries.

### STATE.md

Keep a short current-state page (position, next action, limits). Archive the historical narrative rather than
growing the 560-line file. Do not turn a bookkeeping failure into a STATE novel.

## Discuss-phase confirmations

Separate from what is already settled.

### Already settled by the owner `[D]`

- Scope is a visible result: run the existing host, then a test-card guest, preferably no Core change.
- Less workflow churn: one docs/SUMMARY commit per plan, no prerequisite bookkeeping plans, bounded delivery.
- Retail Dreamcast baseline, portable C, host owns presentation, no push/publication without a decision.

### Already settled by evidence `[S]`

- Existing host path: `open "$PWD/build/macos-host/dreamblast-scene-host.app"`; `check_host.py` proves
  `window_visible` and captures pixels only when already authorized.
- Four PVR registers exist and the scene profile accepts exactly `CFG_1=5`, `CFG_2=9`, `SIZE=0x0013bc9f`,
  aligned in-VRAM `ADDR`.
- The existing 484-byte scene guest already writes VRAM and sets the four registers; no Core change is needed
  for a new guest that does the same.
- Core 3,047/3,500; loader 333/350; API revision 8; inventory 78 = 56 + 22; Release 134 s, sanitizer 295 s,
  Linux 350 s.
- Phase numbering continues at 28.

### Still to confirm in discuss-phase `[I]`

1. **New fixture vs existing guest.** Is a distinct color-bar/checkerboard test card required, or does showing
   the existing 484-byte scene guest plus a documented register/VRAM trace satisfy "visible result"? This is
   the biggest scope lever.
2. **Display path.** Existing host `--fixture` override (requires extending the host's exact 484-byte fixture
   admission), a separate host lane, or headless `db_copy_framebuffer` snapshot only?
3. **Encoder/admission shape.** Extend `tools/encode_scene_fixture.py` and its pinned case names, or add a
   separate encoder/admission path?
4. **Pattern and oracle.** Color bars vs checkerboard vs two-tone tile; all-pixel vs sampled comparison; Python
   model vs static expected table.
5. **Tier placement.** Does the test-card suite join the portable tier, the full tier, the sanitizer run and
   the Linux portable run? What is the new inventory number, and does the 180 s bound still fit?
6. **Claim-table rows.** The exact proved/not-proved rows and their placement in `docs/verification.md`.
7. **Owner observation mode.** Background launch (recommended) vs foreground; confirm no Screen Recording
   permission request and that denial is recorded `unavailable`.
8. **Host change boundary.** Confirm host/tooling changes count as "no Core change" (Core = `src/`, `include/`,
   `loader/`), and that no API revision bump is needed.
9. **Branch hygiene.** Rename the stale branch, prune ignored builds, or leave them; these are owner decisions,
   not milestone blockers.
10. **Closeout form.** Local tag `v0.9` only (recommended), with no push, PR or release.

## Post-/clear command

The standing routine's exact end-to-end command is:

```
$gsd-autonomous
```

In Claude Code the same skill is invoked as:

```
/gsd-autonomous
```

Prerequisite: the v0.9 milestone must exist in `REQUIREMENTS.md` and `ROADMAP.md`. If it does not, first run
the new-milestone entry with this file as input, then run the autonomous command:

```
$gsd-new-milestone --auto @.planning/research/V09-SCOPE-DELIVERY.md
```

Once the roadmap and requirements are created and validated, the single post-`/clear` command that runs the
whole milestone end to end is `$gsd-autonomous`.

### What the owner should expect it to do

- Read `AGENTS.md`, `AUTONOMY.md`, `PROJECT.md`, `STATE.md`, `ROADMAP.md`, `LESSONS.md`, `RETROSPECTIVE.md`,
  `config.json` and this file.
- Refresh the rolling roadmap, keep v0.9 selected, and create/validate the v0.9 requirements and the two-phase
  roadmap (28–29).
- For each phase: discuss only the material open items above, plan, execute, run the canonical check,
  independently review and verify, fix, and run bounded retests.
- Phase 28: build/install the host, launch the existing scene host in the background for the owner to see,
  add the admitted test-card fixture, run the headless pixel oracle and display the test card, with no Core
  change.
- Phase 29: add the suite(s) to the canonical check, write the claim table, triage debt, run exact-artifact
  qualification, review/verify/audit, archive and tag `v0.9` locally.
- Stop at the milestone boundary. Ask only for a material decision (for example, if discuss cannot settle the
  fixture-vs-existing-guest question). Do not push or publish; do not request Screen Recording permission;
  keep launches background and bounded.

## Open questions

- `[D]` New test-card fixture or the existing 484-byte scene guest as the visible result?
- `[D]` Host display required, or is the headless snapshot enough?
- `[I]` Pattern choice and oracle granularity (recommend a small color-bar pattern with an all-pixel Python
  oracle; it is the most legible "test card" for the owner).
- `[I]` Tier placement (recommend one portable suite plus the existing native lane; measure the sanitizer
  addition, do not pre-authorize a bound change).
- `[U]` Whether `open` delivers a visible window reliably on the current macOS host; the self-test's
  `window_visible` observation is the fallback evidence.
- `[D]` Branch rename/prune/push and build cleanup: leave for the milestone close or a separate hygiene step.
- `[D]` Time model: keep the documented retired-instruction synthetic model; no migration in v0.9.
