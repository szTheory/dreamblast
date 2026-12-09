# Phase 14: Compiled Paced Journey and Closeout - Research

**Researched:** 2026-11-23
**Domain:** SH-4 compiled-C guest paced by a TMU0 interrupt; two-tier required-suite inventory; exact-artifact qualification of a third guest and an AppKit lane; local milestone closeout
**Confidence:** HIGH for the tier split, probe results and code-coupling findings (all measured or read this session); MEDIUM for plan token sizes and the native lane (no GUI app was launched); LOW only where tagged [UNK] or [ASSUMED]
Labels follow the project: [OBS] observed, [INF] inferred, [UNK] unknown. Provenance tags: [VERIFIED: ...] ran or read this session, [CITED: ...] document, [ASSUMED] not checked.

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions
- **D-14-01:** Three plans in this order: 14-01 the QUAL-02 tier split plus the Phase 13 carry-forward test (a TCOR0 write after whole ticks have elapsed, with the pin refresh); 14-02 the paced-guest tracer through the SDK (compile probe, opcode list, literal tests, guest, installed and relocated consumers) plus exact-artifact qualification; 14-03 the native host lane, documentation (QUAL-03) and closeout evidence (QUAL-04). Gate G14: no native work starts until 14-02's SDK consumer is green. Doing the tier split first means every later suite is registered once with its tier known. One executor at a time, artifact-first, on a `gsd/phase-14-...` branch with `main` fast-forwarded after verification. — **Reversibility:** reversible — plan files regenerate cheaply before execution.
- **D-14-02:** The first test of 14-01 is the Phase 13 carry-forward: one `resync` row with a TCOR0 store after whole ticks have elapsed (offset 41 at /4 with N=5: TCNT0 reads 3 and the first underflow lands at anchor+96), then the `timer.json` pin refresh. It must kill the surviving "freeze TCNT, re-arm from the old anchor" mutant.
- **D-14-03:** `tests/required-suites.json` moves to schema 2 with `portable` and `local_toolchain` arrays: the tiers are disjoint, their union equals the full list, and the inventory check demands exactly the selected tier. A CMake option `DREAMBLAST_TIER=portable|full` (default `full`) registers the compiled-guest and interactive-guest tests and the `--compiled-manifest/--interactive-manifest` arguments of `installed_consumer` only in `full`; `tools/check.py` skips compiled/interactive admission when the tier is portable and writes the tier into `check.json`; the hosted workflow file passes `-DDREAMBLAST_TIER=portable` but is never run (no remote). The local gate stays `full` and runs every existing and new suite. A portable result is never reported as qualification of compiled guests. Classification is decided by running each suite on a clean checkout without any `build-phase*` directory, not by guessing. Negative controls: a portable run with a local-tier suite present fails; a missing portable suite fails; a tier mismatch between `check.json` and the CTest inventory fails. — **Reversibility:** costly — the inventory schema, `check.py`, `verification.py`, `check_host.py`, the same-commit inventory pins in `tests/test_scene_qualification.py` and the CI contract all read it.
- **D-14-04:** Original freestanding C17 guest with minimal `__asm__` glue (`ldc`/`stc` of SR and VBR, vector trampoline at VBR+0x600); the handler is a C `interrupt_handler` leaf with `nosave_low_regs`, confirmed by disassembly with the pinned toolchain (no helper calls, `nm -u` empty). A new pinned linker script `compiled_paced.ld` places vector sections with ASSERTs; the hash-pinned `compiled.ld` and every v0.3 compiled fixture stay byte-identical.
- **D-14-05:** Probe first: compile a draft with the existing toolchain, disassemble, and list the distinct encodings the Core does not decode. Add only those that are needed, each with a manual-cited literal written before the Core edit, a scene-gated decode, and neighbour negatives; literals come from the manual, never from compiler output. Keep libgcc helpers out (no `/`, `%`, 64-bit arithmetic). Core growth is tracked against the 1,200-line insertion bound (311 used); report total lines too.
- **D-14-06:** Scene: Maple GETCOND initialisation as in the v0.3 interactive guest; the timer handler increments a mailbox tick and draws tile i of a row at y=64 in a colour chosen by the latest A-button state, so pixels advance only inside handlers and depend on both timer and input; the main loop only polls Maple into a mailbox and spins (no SLEEP). TCOR is chosen from the measured worst-case handler length so one period (16*(TCOR+1) retired instructions at /4) is at least twice the handler. Consumers wait for "tick n reached and not busy" instead of pinning exact retired counts; one measured work trace is pinned separately and labelled measured.
- **D-14-07:** Admission and fixtures follow the v0.3 pattern through a new script and fixture files (a new recipe module sharing helpers; no edit to hash-pinned tools or sources). Installed and relocated consumers derive pixel and state expectations independently of the guest source (hand-derived literals), with reset replay, two-instance isolation and refused-load recovery as in Phase 10.
- **D-14-08:** A separately identified paced-guest host/self-test lane with an exact bounded image size and digest taken from strict admission, reusing the production AppKit window, responder, drawing and reset paths; the existing 484-, 172- and 216-byte lanes stay as they are. The animation rate follows the host's instruction budget per frame, not wall time, and the documentation says so.
- **D-14-09:** Automated evidence runs in the background by default: drawing through the cached bitmap path, reset, and input through the responder interface, with no key window. Native own-window key-event injection needs a visible active key window, which is a bounded foreground action on the shared computer; it is NOT authorised by default. When 14-03 reaches that check the orchestrator asks the owner once; if it is not authorised the check is recorded as unavailable and never counts as passed (PACE-02, ROADMAP criterion 2). No computer-use retry, no privacy-setting changes, no audio or capture claims.
- **D-14-10:** QUAL-01 closes here: the canonical check executes every Phase 12-14 negative control (wrong divisor, wrong vector offset, masked, blocked, uncleared UNF, delay-slot, split budget, wrong expected value, missing output, timeout) in Release and sanitizer configurations with exact-artifact, current-source identity (the paced image digest is bound by `qualify_compiled.py`/`check.py`); empty or skipped required evidence cannot pass. Release and sanitizer runs are executed serially, never concurrently (they share one compiled-guest checkpoint).
- **D-14-11:** QUAL-03 documentation states, self-contained in public files: the oracle independence limit (author-derived, manual-cited literals, no second independent author), the synthetic time model (16/64/256 retired instructions per tick, not cycle-accurate), and the unqualified claims (hardware timing, Holly/ASIC/VBlank, KOS, retail software, FPU, physical output, SH7091 equivalence). The same pass removes the private planning path at `docs/verification.md` line 277, the Phase 12 "criterion-5" wording and the stale README scene-profile text; public artifacts carry no decision, finding, requirement or criterion identifiers or `.planning` paths.
- **D-14-12:** QUAL-04: independent code review (with the Core mutation harness approach that found real gaps in Phases 12 and 13), phase verification, then the autonomous lifecycle's milestone audit, completion and cleanup, with the local archive tied to the exact tested artifact digest. Measured check, build and delivery-wait costs are recorded without unmeasured claims. No release is made (license, visibility and publication authority are open owner decisions); the local annotated tag v0.4 is the milestone marker.
- **D-14-13:** The Core line bound is reported two ways in the closeout (inserted lines vs the f7c0729 baseline, and total lines); the insertion reading is the recorded default and the owner is asked to confirm it at milestone closeout.
- **D-14-14:** UI hint is "yes" only for the existing native-host input/drawing/reset seams: reuse the Phase 10 host UI contract, no new frontend design, no UI-SPEC generation unless a gate requires one; any UI review is advisory.
- Decided autonomously: new tests and fixtures are new files following the Phase 12 and 13 patterns, never hash-pinned files; the paced guest is compiled by the pinned toolchain with its first instructions and trampoline words also hand-asserted and cross-assembled with local `sh-elf-as` in the local tier; one executor on a `gsd/phase-14` branch with `main` fast-forwarded after verification; a Phase 14 section in `docs/verification.md` plus README and limit strings; the hosted workflow is updated to the portable tier but never run.

### Claude's Discretion
Exact handler layout, tile geometry, colours, mailbox addresses and TCOR value within D-14-06; internal file names; whether the portable-tier classification script is one Python module or part of `check.py`.

### Deferred Ideas (OUT OF SCOPE)
Hosted CI execution, a release of the exact tested artifact, license and publication decisions, SDL-class second host, Holly/SPG vblank, Core split of `src/dreamblast.c`, differential SH-4 lane: v0.5+. Review leftovers not needed for QUAL: printed-count pinning, unreachable-guard removal, the performance-only `run-fire-no-gate` survivor.
</user_constraints>

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|------------------|
| PACE-01 | Original compiled-C guest whose scene advances only through timer-interrupt handlers; independently derived pixel/state expectations through installed and relocated SDK consumers | Probe: draft guest compiles, `nm -u` empty, 1,552-byte image, handler 1,151-1,153 instructions, period 4,112 (section "Paced guest probe"); needs 2 new decodes in a draft (4 across two drafts); consumer pattern from `tests/consumer/interactive.c`; "only in handlers" is checkable with `source_revision` |
| PACE-02 | Paced guest through the installed native host with automated input/drawing/reset evidence; unavailable OS observations never count as passed | `SceneHost.m` is already descriptor-parameterised (`DB_INTERACTIVE_GUEST_BYTES`/`_SHA256`) and its poll loop fits a guest that publishes tick/sampled/busy at 0x8c030000/4/8; background-capable checks identified; own-window events recorded `unavailable` unless authorised |
| QUAL-01 | Canonical check executes the Phase 12-14 positive semantics and negative controls in Release and sanitizer builds with exact-artifact identity; empty or skipped evidence cannot pass | Today `check.py` only proves each suite exited 0 (control lines are not parsed); control ledger design, CTest 1,024-byte output cap, control inventory table |
| QUAL-02 | Portable vs local-toolchain tiers; hosted fast-job prerequisites defined and tested; full gate keeps every suite | Measured on a clean checkout (macOS and Ubuntu 24.04): 26 portable + 7 local; prototype of the CMake gating and tier-aware `check.py` passed 26/26 in 19.0 s |
| QUAL-03 | Documentation states the oracle independence limit, the synthetic time model and the unqualified claims | Stale items found (two named in CONTEXT plus four test comments with review identifiers) |
| QUAL-04 | Independent review, verification, integration audit and local archive/cleanup preserve the exact tested artifact; measured costs without unmeasured claims | v0.3 precedent artifacts; lifecycle inputs; cost recording recipe |
</phase_requirements>

## Project Constraints (from CLAUDE.md / AGENTS.md)
- Keep the spelling **Dreamblast**; portable C; one deterministic machine; retail Dreamcast baseline; model SH-4 behaviour from evidence, not other projects' policies.
- Disc/container/firmware/loader/save inputs are bounded untrusted input; no committed or redistributed protected binary, asset, firmware or disc without documented permission. The paced guest is original local code (rights string `original-local-authorized`).
- Public artifacts are self-contained: no private workspace locators/history, personal paths, credentials, protected SDK material, user inventories. Phase 14 must scrub the leaks listed under QUAL-03.
- Launch automated apps and tests in the background; foreground only when the check genuinely needs it, explained and bounded first. Diagnose background failures within existing limits; a timeout alone never justifies taking focus.
- Follow `.planning/AUTONOMY.md`: shift verification into planning and the first tracer, automated seam checks with independent expectations and negative controls, report missing/skipped/unsupported evidence honestly, freeze source before the final gates, record measured cost (check and workflow wait) and do not claim unmeasured numbers. Preserve CUA/privacy stops (no computer-use retry, no privacy-setting change).
- Keep owner decisions, recommendations, measured results, source observations, historical reports and unknowns distinct; name the blocker and next actor at handoffs.

## Summary

The three biggest findings change the plan, in this order. **(1) The tier split is cheap and already predicted:** running all 33 suites on a clean checkout with no `build-phase*` directory gives 25 pass and 8 fail; the 8 failures are exactly the compiled/interactive suites that need an admitted guest or `sh-elf-as`, and `installed_consumer` passes once its two manifest arguments are dropped, so the portable tier is 26 suites and the local tier 7. The same result came out of an Ubuntu 24.04 container (gcc 13.3, CMake 3.28.3, no network). A scratch prototype of the CMake gating and a tier-aware `check.py` passed a portable canonical check (26 suites, 19.0 s wall). The Phase 12 and 13 `tiers` records in `system.json` and `timer.json` match the measurement exactly. **(2) The paced guest is small:** a draft guest with a C `interrupt_handler` + `nosave_low_regs` handler, a three-instruction trampoline and a spinning main loop compiles cleanly with the pinned GCC 16.2 (no helpers, `nm -u` empty, 1,552-byte image), runs on a scratch Core with two extra decodes, takes 1,151 to 1,153 instructions per handler and ticks every 4,112 instructions at TCOR 0x100. Each draft needs only 2 new encodings (`and #imm,r0` plus `shld` or `mov.l @(disp,Rm),Rn` plus `bt/s`), all four verified in two Renesas/ST manuals. **(3) The costly parts are identity plumbing, not CPU work:** the existing native evidence is already stale against the new Core and is bound to ten host input files (`HOST_INPUTS`), so the paced lane must be built from new files only; `qualify_compiled.py` is hard-wired to the 216-byte lane, so binding the paced image there would also demand a foreground re-run of the old lanes; and the canonical check never parses the control lines it is supposed to prove.

**Primary recommendation:** Execute 14-01 as tier schema 2 (keep `required` as the full list, add the two arrays), CMake gating, tier-aware `check.py`, a `tier_contract` suite, a CTest-output control ledger, and the W-1 resync row; do 14-02 with a paced guest whose mailbox follows the interactive 3-word protocol (tick, sampled, busy at 0x8c030000/4/8), TCOR 0x100 and a new `tools/paced_guest.py`; build the 14-03 host lane from new files that compile the unmodified `SceneHost.m` with its existing interactive-host descriptor macros, and ask the owner one foreground question that also covers re-running the old 216-byte lane.

## Architectural Responsibility Map

| Capability | Primary Tier | Secondary Tier | Rationale |
|------------|-------------|----------------|-----------|
| Timer interrupt, SR/VBR/RTE, new decodes | Core (`src/dreamblast.c`) | - | Deterministic machine owns all guest-visible state; scene-gated decode only |
| Paced guest program and linker layout | Guest image (original C, local toolchain) | Test fixtures | Compiled by the pinned `sh-elf-gcc`; the host never sees source |
| Tick pacing of the visible frame | Host adapter (SDK consumer or AppKit host) | Core budget | Host decides how many instructions to run; the guest cannot observe wall time |
| Tier selection | CMake option + `check.py` | `required-suites.json`, workflow file | Registration decides what exists; `check.py` decides what must have run |
| Control evidence ("executed, not skipped") | `check.py` + `verification.py` (ledger) | CTest JUnit | Only the canonical check can fail closed on missing evidence |
| Exact-artifact identity | `check.json`, guest manifests, native report | qualifier script | Digests bind source, Core, image, executable and run |
| Input, drawing, reset in the native host | `SceneHost.m` canvas/responder (unchanged) | New self-test + driver | Existing production paths are reused; only the oracle is new |
| Documentation and closeout | `docs/verification.md`, README, lifecycle artifacts | `.planning` archive | Public prose must be identifier-free; archive is private |

## Standard Stack

No external packages are added; the stack is what the repository already uses.

### Core
| Tool | Version (this host) | Purpose | Why standard here |
|------|---------------------|---------|-------------------|
| C17 + CMake + CTest | AppleClang 21.0.0, CMake 4.4.3 (Ubuntu probe: gcc 13.3, CMake 3.28.3) | Core, suites, tier registration | Existing; `cmake_minimum_required(VERSION 3.26)` [VERIFIED: CMakeLists.txt:1] |
| Python stdlib, run as `python3 -I` with asserts | 3.14.4 (Ubuntu probe 3.12.3) | Drivers, admission, provenance, ledger | Existing; project needs >= 3.9 [VERIFIED: CMakeLists.txt:9] |
| Pinned SH-4 toolchain (`build-phase9/prefix/bin`) | sh-elf-gcc 16.2.0, binutils 2.47 | Build the paced image; `sh-elf-as` cross-assembly; `objdump`/`nm` | Pinned in `tools/sh4-toolchain.json`; bootstrap budget is spent, never rebuilt |
| AppKit/AudioToolbox via `tools/macos/SceneHost.m` | macOS 26.6, SDK 26.5 | Native lane | Existing production host, compiled again from unchanged source |

### Alternatives Considered
| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| Keep `required` (full list) plus the two tier arrays | Remove `required` and derive it | Removal edits ten readers of `["required"]` (`tools/check.py:58`, `tools/check_host.py:418,557,845`, `tests/test_compiled_qualification.py:119`, `tests/test_host_check.py:379`, `tests/test_scene_qualification.py:50,261`, `tests/test_system_metadata.py:277`, `tests/test_timer_metadata.py:334`); keeping it needs none. D-14-03's "union equals the full list" holds with `required` kept. |
| New `tools/qualify_paced.py` | Extend `qualify_compiled.py` (CONTEXT wording) | See Open Question 2; extension forces re-qualifying the old 484/216 lanes |
| New CMake subdirectory for the paced host | Edit `tools/macos/CMakeLists.txt` | The edit changes `HOST_INPUTS` hashes (see Pitfall 4) |

**Installation:** none. **Version verification:** versions above were read from the tools on this host this session.

## Package Legitimacy Audit

This phase installs **no external packages** (stdlib Python, C17, CMake). Nothing to run through the legitimacy gate. For the record, `apt` installed `cmake gcc libc6-dev make python3` inside a throwaway Ubuntu container during this research only; they are not project dependencies and `ubuntu:24.04` (78 MB) remains in the local Docker image store.

| Package | Registry | Verdict | Disposition |
|---------|----------|---------|-------------|
| (none) | - | - | - |

**Packages removed due to [SLOP] verdict:** none. **Packages flagged [SUS]:** none.

## 1. QUAL-02: tier split, measured

### Clean-checkout run [VERIFIED: ran 2026-11-23]
Method: `git clone` of `main` (5e65534) into a scratch directory outside the repository, no `build-*` directory, `cmake -S . -B build-clean -DBUILD_TESTING=ON`, build, `ctest --timeout 120 --output-junit`, one serial pass. macOS arm64, AppleClang 21, host load average about 8, so times are indicative only. The same 33 suites were then run in `ubuntu:24.04` (arm64, gcc 13.3, CMake 3.28.3, Python 3.12.3, `--network none` after the `apt` step): identical pass/fail set, test seconds 13.3 (macOS 13.7).

| Suite | Result | macOS s | Failure reason (clean checkout) | Tier |
|---|---|---|---|---|
| guest_semantics | pass | 0.06 | | portable |
| api_contract | pass | 0.00 | | portable |
| cpu_diagnostics | pass | 0.00 | | portable |
| compiled_cpu_support | pass | 0.00 | | portable |
| scene_framebuffer | pass | 0.02 | | portable |
| interactive_devices | pass | 0.02 | | portable |
| audio_counter_boundary | pass | 0.00 | | portable |
| system_state | pass | 0.23 | | portable |
| system_state_probe | pass | 0.04 | | portable |
| timer_state_probe | pass | 0.06 | | portable |
| timer_state | pass | 0.24 | | portable |
| cpu_provenance | pass | 0.02 | | portable |
| scene_provenance | pass | 0.23 | | portable |
| interactive_provenance | pass | 0.23 | | portable |
| installed_consumer | **fail** as registered | 0.04 | `invalid_metadata: missing bootstrap owner` (the two manifest arguments) | **portable without the manifest arguments** (passes, 3 s wall, also on Ubuntu) |
| compiled_toolchain_contract | pass | 2.40 | none: synthetic archives only | portable |
| compiled_guest_admission | fail | 0.05 | missing bootstrap owner | local |
| compiled_guest_contract | fail | 0.08 | missing bootstrap owner | local |
| interactive_guest_admission | fail | 0.04 | missing bootstrap owner (also creates `build-phase10`) | local |
| interactive_guest_contract | fail | 0.04 | missing bootstrap owner (also creates `build-phase10`) | local |
| interactive_host_driver_contract | pass | 1.83 | | portable |
| dormant_equivalence | pass | 1.25 | | portable |
| dormant_equivalence_compiled | fail | 0.04 | `compiled manifest is missing: skipped evidence is not evidence` | local |
| system_provenance | pass | 0.14 | | portable |
| system_encoding_crosscheck | fail | 0.04 | `cross-assembly tool missing (a missing tool is a failure, never a skip): sh-elf-as` | local |
| timer_mutation_lane | pass | 1.76 | | portable |
| timer_provenance | pass | 0.30 | | portable |
| timer_encoding_crosscheck | fail | 0.04 | same missing `sh-elf-as` | local |
| compiled_qualification_contract | pass | 0.24 | synthetic fixtures | portable |
| harness_contract | pass | 0.23 | | portable |
| measurement_contract | pass | 0.15 | | portable |
| host_driver_contract | pass | 3.81 | | portable |
| scene_qualification_contract | pass | 0.05 | | portable |

**Result:** portable = 26 (25 passing + `installed_consumer` without manifests); local_toolchain = 7 (`compiled_guest_admission`, `compiled_guest_contract`, `interactive_guest_admission`, `interactive_guest_contract`, `dormant_equivalence_compiled`, `system_encoding_crosscheck`, `timer_encoding_crosscheck`). Names mislead: `compiled_toolchain_contract`, `compiled_qualification_contract` and `interactive_host_driver_contract` are portable by measurement. The recorded `tiers` in `tests/fixtures/sh4/system.json` and `timer.json` (`{'portable': [...], 'local-toolchain': [...]}`) match the measurement exactly for their own suites [VERIFIED: read both files], so they need no edit; add a cross-check in the new contract suite instead (they spell the key `local-toolchain`, schema 2 spells it `local_toolchain`). Not run: Linux x86_64 and the clang ASan/UBSan lane on Linux [UNK].

### Prototype [VERIFIED: scratch copy, not the repo]
- CMake: `set(DREAMBLAST_TIER "full" CACHE STRING ...)` with a `MATCHES "^(portable|full)$"` FATAL_ERROR check; `add_test` of the 7 local suites inside `if(DREAMBLAST_TIER STREQUAL "full")`; `installed_consumer` gets its manifest arguments through a list variable. Portable configure registers 26 tests (`ctest --show-only=json-v1`), full 33, `-DDREAMBLAST_TIER=bogus` is refused.
- `check.py`: reading `DREAMBLAST_TIER:STRING=` from `CMakeCache.txt`, selecting the tier list, requiring `set(names)==set(selected)`, skipping the compiled and interactive blocks and writing `report['tier']` gave `outcome passed, tier portable, 26 executed, total 19.0 s` (configure 0.5, build 2.3, tests 16.1) on a tree with no `build-phase*`.

### Files that must change (14-01)
| File | Change |
|---|---|
| `tests/required-suites.json` | `schema 2`; keep `required` (full list, unchanged order); add `portable` (26) and `local_toolchain` (7) arrays |
| `CMakeLists.txt` | `DREAMBLAST_TIER` option; gate the 7 local `add_test` calls **and every `set_tests_properties` that names them**; five existing property lines mix portable and local suites (`compiled_toolchain_contract compiled_guest_admission compiled_guest_contract`, `interactive_guest_admission interactive_guest_contract interactive_host_driver_contract`, `dormant_equivalence dormant_equivalence_compiled`, `system_provenance system_encoding_crosscheck`, `timer_mutation_lane timer_provenance timer_encoding_crosscheck`) and must be split so the portable suites keep `TIMEOUT`/`RUN_SERIAL`; `installed_consumer` manifests only in `full`; `CTestCustom.cmake` for the ledger (below); add `"tier"` to the generated `targets-<cfg>.json` |
| `tools/verification.py` | new functions (leave `validate_inventory` untouched, `tests/test_harness.py:60` calls it): policy validation (schema 2, disjoint, union equals `required`), tier selection, exact-tier inventory equality, control-ledger validation |
| `tools/check.py` | tier from the configure arguments, forced into configure (`-DDREAMBLAST_TIER=<tier>` appended if absent, so a stale cache cannot leak a `portable` setting) and re-read from the cache; `report['tier']`; skip the two admission blocks and the two evidence blocks when portable; `report.pop('failure_stage',None)` (the prototype raised `KeyError` on the unconditional pop) |
| `.github/workflows/check.yml` | pass `-DDREAMBLAST_TIER=portable` on the one `sh scripts/check.sh` line of `required-fast`; keep the native job and gates unchanged |
| `tests/test_scene_qualification.py` | extend the hard-coded set (line 261 block) and add tier sets and the workflow assertion (the contract test at line 371 already reads the workflow) |
| new `tests/test_tier_contract.py` + CMake registration + inventory | the negative controls below, plus a real `cmake -B tmp -DDREAMBLAST_TIER=portable` / `ctest --show-only=json-v1` equality check (about 1 s) |
| `tests/test_host_check.py`, `tests/test_compiled_qualification.py` | only if the executor adds a `tier` requirement to `validate_current_canonical_check`; **not needed**: a portable `check.json` lists 26 names and `check_host.py` already requires `sorted(executed)==sorted(required)` [VERIFIED: tools/check_host.py:418-424], so it is refused. Prefer no edit (see Pitfall 4: `tools/check_host.py` is a native `HOST_INPUTS` member) |
| `docs/verification.md`, `README.md` | tier prerequisites and counts (QUAL-03 pass) |

### Negative controls to add (QUAL-02)
1. A portable run whose CTest inventory contains a local suite fails. 2. A portable inventory missing a portable suite fails. 3. `check.json` tier differs from the inventory (tier `portable` with 33 names; tier `full` with 26) fails. 4. A suite in both arrays fails. 5. A suite in neither array (union differs from `required`) fails. 6. Unknown tier name fails at configure and in `check.py`. 7. A stale cached `DREAMBLAST_TIER=portable` cannot make a plain `sh scripts/check.sh` report `full`. 8. A `check.json` with `tier: portable` offered to `validate_current_canonical_check` returns `None` (no qualification). 9. `system.json`/`timer.json` `tiers` disagree with schema 2. 10. The workflow passes the portable flag exactly once and never in the native job. Each lives in `tests/test_tier_contract.py` (portable).

### Same-commit inventory-pin rule (exact steps)
Any commit that adds or renames a suite must, in that commit: add `add_test` (+ properties) in the right tier block; add the name to `required` **and** one tier array in `tests/required-suites.json`; extend the hard-coded set (and tier sets) in `tests/test_scene_qualification.py`; fix the suite-count sentences (`docs/verification.md` lines 410, 533-534, 613 and 629-630 name 33, 28 and 22 suites). Otherwise `scene_qualification_contract` fails on the intermediate commit.

## 2. Paced guest probe

### Draft and results [VERIFIED: ran with the pinned toolchain in a scratch directory]
Flags exactly `common.FLAGS` plus `-nostdlib -nostartfiles -nodefaultlibs -Wl,--no-undefined -Wl,-T,compiled_paced.ld` [VERIFIED: tools/compiled_artifact.py:27-29, tools/interactive_guest.py:61-62]. Source shape (original, abbreviated):

```c
__attribute__((interrupt_handler, nosave_low_regs))
void paced_handler(void) {
    WORD(BUSY)=1U;  HALF(0xffd80010U)=0x0020U;          /* TCR0: clear UNF, keep UNIE, /4 */
    const u32 tick=WORD(TICK);
    const u16 color=(WORD(SAMPLED)&4U)!=0U ? 0x07e0U : 0xf800U;
    volatile u16 *row=(volatile u16 *)(0xa500a080U+32U*(tick&15U));   /* tile at y=64 */
    /* 16 x 16 nested do/while of *pixel++=color, row+=320 */
    WORD(TICK)=tick+1U;  WORD(BUSY)=0U;
}
__asm__(".section .vector.interrupt,\"ax\",@progbits\n.global _paced_vector\n_paced_vector:\n"
        "\tmov.l 1f,r0\n\tjmp @r0\n\tnop\n\t.align 2\n1:\t.long _paced_handler\n\t.text\n");
void guest_entry(void) { /* Maple GETCOND init as v0.3; WORD(TICK)=0; BUSY=0;
    ldc %0,vbr (0x8c010000); IPRA=0x8000 (16-bit); TCOR0=TCNT0=0x100; TCR0=0x0020; TSTR=1 (8-bit);
    ldc %0,sr (0x40000000); for(;;){ WORD(0xa05f6c18U)=1U; WORD(SAMPLED)=WORD(0x8c800008U); } } */
```
Linker draft (`compiled_paced.ld`): the `compiled.ld` body plus `.vector_interrupt 0x8c010600 : { KEEP(*(.vector.interrupt)) }`, `ASSERT(ADDR(.vector_interrupt) == __image_start + 0x600, ...)` and `ASSERT(SIZEOF(.text) <= 0x600, ...)`.

| Fact | Result |
|---|---|
| `interrupt_handler` + `nosave_low_regs` accepted by GCC 16.2.0 | yes, no warning with `-Wall -Wextra`; handler ends `rte` + `nop`; no prologue/epilogue because only R0-R7 are used |
| Without `nosave_low_regs` | GCC saves each used low register with `mov.l rN,@-r15` and restores with `mov.l @r15+,rN` (7 pairs here): both forms are already decoded, so `nosave_low_regs` is an efficiency choice, correct because entry sets RB=1 |
| Helpers / `nm -u` | none; `nm -u` empty; no `sts.l pr` (leaf) |
| `__attribute__((naked))` | **ignored on SH** (`warning: 'naked' attribute directive ignored`); use file-scope `__asm__` for the trampoline |
| Symbols | leading underscore: `_guest_entry`, `_paced_handler`, `_paced_vector` (`nm -n`: `8c010000 T _guest_entry`, `8c0100c0 T _paced_handler`, `8c010600 T _paced_vector`, `8c010610 R __image_end`) |
| Section naming | a vector section named `.text.*` is captured by the `*(.text .text.*)` glob first and lands at 0x130 instead of 0x600; name it `.vector.interrupt` or define it before `.text` |
| Image | 1,552 bytes (0x610, even, under the 65,536 cap); bytes 0x130..0x5FF are objcopy zero fill; `__bss_start == __bss_end == 0x8c020000` |
| Trampoline words | `0xD001` (`mov.l @(1,pc),r0`), `0x402B` (`jmp @r0`), `0x0009` (`nop`), `0x0009` (alignment nop), `0x00C0`, `0x8C01` (literal) |
| Red run on the unmodified Core | stops `UNSUPPORTED_OPCODE` at `pc=0x8c0100de opcode=0xc90f` after 4,173 steps (the first timer entry is already taken) |

### Encodings the Core does not decode [VERIFIED: classifier mirroring `db_run` + `execute_system`, src/dreamblast.c:911-976,1032-1147]
| Draft | Distinct unsupported encodings | Manual row [CITED: SH7750 Rev 7.02 via local text extraction of the mirror PDF, sha256 eb4fc675...; agrees with the SH-4 CPU Core Architecture manual, sha256 be2774d9...] |
|---|---|---|
| A (mask by `tick&15`, tile pointer from tick) | `and #imm,r0` `0xC90F`; `shld Rm,Rn` `0x403D` | Table 7.5 `AND #imm,R0  11001001iiiiiiii`; Table 7.6 `SHLD Rm,Rn  0100nnnnmmmm1101` |
| B (tile pointer kept in a mailbox, `dt` countdown wrap) | `mov.l @(disp,Rm),Rn` `0x5011`; `bt/s` `0x8D1F` | Table 7.3 `MOV.L @(disp,Rm),Rn  0101nnnnmmmmdddd`; Table 7.7 `BT/S  10001101dddddddd` |

All other words in both drafts (`mov.w @(disp,pc)`, `tst #imm,r0`, `bt`, `bf/s`, `dt`, `add`, `mov.l/mov.w/mov.b` stores, `ldc`, `rte`, `jmp`, `bra`, `nop`) are already decoded. The set depends on the compiler's choices, so **regenerate the list from the final guest** (Pitfall 9). Neighbour negatives to write: for `C9ii`: `CAii xor #imm,r0`, `CBii or #imm,r0`, `CCii tst.b`, `CDii and.b`, `CEii xor.b`, `CFii or.b`; for `4nmD`: `4nmC shad`, `4nmF mac.w`, neighbours in the `4nmB/4nmE` families; for `5nmd`: `1nmd` (decoded store), `8x00/8x01/8x04/8x05` byte/word R0 forms; for `8Dxx`: `8Fxx` (decoded), `89xx`, `8Bxx`, `8Axx`, `8Cxx`. Add each new word to the `added[]` refusal list in `tests/test_compiled_cpu.c` (not hash-pinned) so the diagnostic profile keeps stopping on it. Core growth estimate [INF]: 15-30 inserted lines (the probe patch for two forms was 8 lines); the 1,200 bound is not at risk (311 used; total 1,305).

### Measured handler, period and TCOR [VERIFIED: scratch Core with the two draft-A decodes added, single-stepped]
Handler length 1,151 instructions (A released, green path) and 1,153 (A pressed, red path); first entry at retired 4,155; period 4,112 = `16*(0x100+1)` exactly, 20 ticks observed, tiles wrap at 16, colour follows the Maple word at the moment the handler samples it. Rule from D-14-06: period >= 2 x handler gives TCOR >= 0x90 (period 2,320). **Recommend TCOR 0x100** (ratio 3.57, leaves about 2,959 idle instructions per period for the spinning main loop). **Upper bound:** every existing waiter single-steps at most 16,384 instructions per completed poll (`#define DB_INTERACTIVE_RUN_ATTEMPTS 16384U`, SceneHost.m:22; `for(unsigned i=0U;i<16384U;++i)` in tests/consumer/interactive.c:32), so `16*(TCOR+1) + handler < 16,384`, i.e. TCOR <= 0x3B7 for a 1,153-instruction handler. The game plan's "about 0x3FF" gives a 16,384-instruction period and cannot be reused with that wait window.

### Mailbox and layout
Keep the interactive 3-word protocol so the unmodified host and the consumer wait pattern apply [VERIFIED: tests/consumer/interactive.c:36 and SceneHost.m:746-748 read `0x8c030000`, `0x8c030004`, `0x8c030008`]: `0x8c030000` tick (handler writes `tick+1` after the pixels), `0x8c030004` sampled Maple word (written by the main loop), `0x8c030008` busy (handler sets 1 first, 0 last). Image at 0x8c010000, entry = load, vector at +0x600, no BSS. Maple list at 0x8c700000, receive 0x8c800000 as in v0.3.

### "Pixels advance only in handlers" has an independent check
`db_copy_framebuffer` exposes `source_revision`, which advances on every VRAM write [VERIFIED: README.md:118-120, "The source revision advances on each VRAM or modeled PVR write, including equal value writes"]. The consumer single-steps a full period and requires every revision change to occur while `busy==1`; a guest that draws from the main loop fails. Expectation for tick n: tile `(n-1)&15` at x = 64+16k, y = 64..79 in the colour implied by the A state submitted before the handler began (red when pressed, green otherwise), everything else 0.

### Control cases for the paced guest
`installed`, `relocated`, and for each lane `wrong-pixel` (exit 77, `semantic_mismatch`), `unsupported` (first word 0xFFFF, exit 75, `unsupported_instruction`), `no-tick` (image copy with the SR load patched to IMASK 0xF so the timer never interrupts; the wait loop expires with exit 74 `missing_output`/timeout reason): 8 cases, mirroring `interactive_required` (`tools/check.py:115`) plus the timeout analogue.

## 3. Native host lane

### How Phase 10 parameterised the host [VERIFIED: read]
- The host is already descriptor-driven: `tools/macos/CMakeLists.txt` takes `Dreamblast_INTERACTIVE_GUEST_FILE/_BYTES/_SHA256` (all three or none), re-verifies size and digest after every link, and compiles `SceneHost.m` with `DB_INTERACTIVE_HOST=1 DB_INTERACTIVE_GUEST_BYTES=<n> DB_INTERACTIVE_GUEST_SHA256="<hex>"`. The loader checks exact size and digest (SceneHost.m:316-342).
- In that mode `hostUpdate` single-steps (`DB_INTERACTIVE_RUN_BUDGET 1`, up to 16,384 attempts) until a completed poll: `completedPoll = busy == 0U && poll > self.interactivePoll && sampled == expectedSample;` with `expectedSample = (uint16_t)~pressed_buttons` (SceneHost.m:736-761). The guest-specific 216, tile geometry and colours live elsewhere: `tools/interactive_guest.py:44-46` (`image['bytes']!=216`, the oracle rectangle), `tools/check.py:124` (`..., 216, report['build_identity'])`), `tools/qualify_compiled.py:181` (`ident.get('image_bytes')==216`) and `:217` (`progress.get('raw_pixel')==2016`), and `tools/macos/interactive_selftest.m` (tile at (64,64) with before/after probes at 63/80).
- A paced guest that publishes tick as the poll counter fits the existing loop: each `DBSceneHostUpdate` runs until the next completed tick, so the visible rate is one tick per 60 Hz host callback in the production host (`startUpdates`, `1.0/60.0`) and exactly one tick per call in the self-test. The documentation must say the rate is set by the host's per-frame instruction advance, not wall time or audio (D-14-08).

### Cheapest design that keeps old lanes untouched
Do not edit any `HOST_INPUTS` member (`tools/macos/SceneHost.h`, `SceneHost.m`, `tools/macos/CMakeLists.txt`, `interactive_selftest.m`, `tools/check_host.py`, `tools/check_interactive_host.py`, `tests/test_interactive_host.py`, `tools/encode_interactive_fixture.py`, `tests/test_interactive_devices.c`, `tests/fixtures/sh4/interactive.json`) [VERIFIED: tools/check_interactive_host.py:28-31]. Add:
1. `tools/macos/paced/CMakeLists.txt` (new directory): same find_package/containment/descriptor checks as the old file, targets `dreamblast-paced-host` and `dreamblast-paced-selftest` built from `../SceneHost.m` (+ `paced_selftest.m`) with the existing interactive-host definitions and their own bundle ids. Zero Objective-C edits to shared code; about 70 lines.
2. `tools/macos/paced/paced_selftest.m` (about 300 lines, adapted from `interactive_selftest.m`): tile-aware expectations (after k updates tile `(k-1)&15` has the right colour and the tile right of it is still black), reset replay, controls, report fields including per-observation `status` in {`passed`,`unavailable`}.
3. `tools/check_paced_host.py` (new driver; imports `check_interactive_host` read-only for shared helpers; about 400 lines) and `tests/test_paced_host.py` (portable driver contract with synthetic reports, like `test_interactive_host.py`).
The driver must build against the SDK installed from the **canonical check's build directory** (identity equal to `check.json` `build_identity`) rather than the hard-coded `build-phase9-core` that `check_interactive_host.py:410` uses.

### Which checks need what (code reading; nothing was launched)
| Check | Needs key window? | Basis |
|---|---|---|
| Draw via cached bitmap (`bitmapImageRepForCachingDisplayInRect` + `cacheDisplayInRect`), raw and provider pixel, draw count | No | `wrong-pixel` and `missing-output` modes run in background smoke (`needsEvents` false, interactive_selftest.m:243-247) |
| Input at responder level: send synthesized `NSEvent` straight to `[DBSceneHostCanvas(host) keyDown:]` / `keyUp:` (keyCode 49 = A, 15 = reset) | No [ASSUMED: calls bypass the event queue; `keyDown:` only mutates `owner.input`, SceneHost.m:423-465] | the canvas methods are plain responder methods |
| Reset (`keyDown` 15 or the Reset button action) and reset replay | No [ASSUMED for the button route] | `resetScene` runs on the main thread (SceneHost.m:824-) |
| Suppressed-input, wrong-pixel, missing-output controls | No | self-test failure points (`DBSceneHostSetTestFailure`) |
| Own-window events through `[NSApp postEvent:]` (what `interactive_selftest.m` does) | **Yes**: app active, window key, canvas first responder | `preflightBeforeEvent` returns exit 77 `unavailable` otherwise (interactive_selftest.m:44-61) |
Worst-case foreground interval if authorised: 5 s startup deadline plus three 3 s event deadlines (interactive_selftest.m:290,316,333,419), typically under 2 s. Never reactivate after a failed preflight; record `unavailable`.

## Architecture Patterns

### System architecture (data flow)
```
tests/fixtures/sh4/compiled_paced.c + .ld --(sh-elf-gcc pinned, build-phase9)--> build-phase14/guest/{guest.bin,manifest.json}
                                                        |  strict admission (tools/paced_guest.py)
                          +-----------------------------+------------------------------+
                          v                                                            v
      SDK consumers (installed, relocated)                                 AppKit lane (new files, unmodified SceneHost.m)
      db_load -> single-step until tick n & !busy                          dreamblast-paced-selftest: DBSceneHostUpdate per tick
      -> frame oracle, source_revision, reset, isolation, refused load     -> cached-bitmap draw, responder input, reset
                          |                                                            |
                          +------> paced-controls.json / native report ----------------+
                                              v
        check.py (tier full): check.json{tier, build_identity, paced_guest{manifest,image,controls digests}}
                                              v
                tools/qualify_paced.py: Release + sanitizer check.json + native run -> qualification record
```

### Recommended structure (new files only)
```
tests/fixtures/sh4/compiled_paced.{c,ld,json}   guest source, pinned linker, admission record
tests/fixtures/sh4/paced_literals.json          manual-cited literals for the new decodes (written before the Core edit)
tests/consumer/paced.c                          SDK consumer; consumer CMake gains paced-consumer
tests/test_paced_state.c                        decode literals + neighbours + mini guests (portable)
tests/test_paced_metadata.py                    provenance (portable) + sh-elf-as cross-assembly (local)
tests/test_paced_guest.py                       admission group (local)
tools/paced_guest.py                            recipe module (workspace build-phase14), build/admit/verify
tools/macos/paced/{CMakeLists.txt,paced_selftest.m}, tools/check_paced_host.py, tests/test_paced_host.py
tests/test_tier_contract.py, tests/required-controls.json
```

### Pattern: control ledger (QUAL-01) [VERIFIED: mechanism]
`tools/check.py` today proves each suite exited 0 and ran (`validate_junit`, tools/verification.py:192-212); it does not read what a suite printed, so a suite that silently lost its controls still passes. CTest keeps only 1,024 bytes of a passed test's output in JUnit and ends it with `[This part of the test output was removed since it exceeds the threshold of 1024 bytes.]` [VERIFIED: clean-run JUnit for `timer_state`]; a `CTestCustom.cmake` in the build directory containing `set(CTEST_CUSTOM_MAXIMUM_PASSED_TEST_OUTPUT_SIZE 262144)` made the same JUnit carry all 7,778 characters and 8 `CONTROL ` lines [VERIFIED: ran]. Design: CMake writes that file at configure; `tests/required-controls.json` lists `{suite, tier, exact line}` entries; `validate_controls(junit, ledger, names)` requires each line exactly once in its suite's `system-out`, rejects the truncation marker, an empty `system-out` and a suite missing from the run (local-tier entries apply only in `full`). Negative controls: missing line, duplicate line, wrong reason text, truncated output, empty output, entry for an absent suite. Runs in Release and sanitizer because each `check.py` run validates its own JUnit.

### Anti-patterns
- Editing `tools/macos/CMakeLists.txt`, `SceneHost.m`, `tools/check_host.py` or `check_interactive_host.py` to add the paced lane (invalidates old-lane host digests).
- Pinning exact retired counts in consumers (D-14-06): wait for tick n and `busy==0`, pin one measured trace separately.
- Naming a vector section `.text.*`; using `naked` on SH; any `/`, `%`, 64-bit arithmetic (libgcc helper => `nm -u` non-empty).
- Running Release and sanitizer checks concurrently (shared compiled-guest checkpoint, observed in Phase 13: `compiled observations use another Core configuration`).

## Don't Hand-Roll

| Problem | Don't build | Use instead | Why |
|---|---|---|---|
| Guest build, admission, containment, strict JSON | A new admission stack | Import `tools/compiled_artifact.py` helpers (`strict`, `exact_keys`, `bounded`, `sha`, `write`, `execute`, `checked`, `staged_output`, `tool_id`) from the new `tools/paced_guest.py`, as `interactive_guest.py` does | Bounded reads, duplicate-key rejection, symlink/ownership refusal, process-group timeouts already exist |
| Encoding cross-check | Python re-assembler | `sh-elf-as` from the pinned prefix (as `test_timer_metadata.py` crosscheck) | Third-party encoder; a missing tool is a failure, never a skip |
| JUnit evidence | Parsing console text | CTest `--output-junit` + `CTestCustom.cmake` | Already the evidence source; avoids a second runner |
| Native process handling | New launcher | `check_interactive_host._bounded_child/_run_native` patterns and `check_host.py` LaunchServices route (import, do not edit) | Owned process group, handshake, PID/image-path checks exist |
| Mutation harness | New framework | Copy the exact-once textual lane shape of `tests/test_timer_metadata.py` (cap 10) for the new decodes if wanted | Proven; self-controls included |

## Common Pitfalls

1. **`naked`/section-glob traps.** `naked` is silently ignored on SH and a `.text.*` vector section lands in `.text`. Avoid by file-scope `__asm__` and a non-`.text.` section name plus the ASSERT on `ADDR(.vector_interrupt)`.
2. **TCOR too large for the wait window.** 0x3FF breaks every single-step waiter (see TCOR bound). Warning sign: `missing_output: newer completed matching poll`.
3. **Host protocol drift.** If the paced guest clears `busy` before the last pixel store, or does not store the raw Maple word in `sampled`, the unmodified host loop mis-completes or never completes. Keep the interactive ordering (pixels, tick, busy=0 last).
4. **Editing the old native lane's inputs.** `qualify_compiled.compiled_native` requires `ident.get(fields)==actual` over `HOST_INPUTS` and `CORE_INPUTS` (tools/qualify_compiled.py:184-186). The Core inputs (`src/dreamblast.c`, `CMakeLists.txt`) already changed in Phases 12 and 13, so the retained Phase 9-11 native evidence is already stale; a read-only call of `validate_qualification` with the default directories today ends in `Refusal: stale missing or incomplete canonical Release` [VERIFIED: ran]. Editing a `HOST_INPUTS` file adds a second reason for staleness; avoid it.
5. **CTest output cap** (1,024 bytes for passed tests) silently defeats any control ledger without `CTestCustom.cmake`.
6. **Stale tier in the CMake cache.** `-DDREAMBLAST_TIER=portable` persists in a build directory; force the tier on every configure and compare it to the cache afterwards.
7. **`failure_stage` bookkeeping in `check.py`.** The skipped blocks leave `report.pop('failure_stage')` with nothing to pop (KeyError in the prototype).
8. **Interactive suites create `build-phase10`.** `interactive_guest_admission`/`_contract` call `workspace()` which `mkdir`s `build-phase10` when absent; a "clean checkout" is clean only for the first run. Local tier only; keep them out of portable.
9. **Compiler-dependent opcode set.** Any edit to the guest source can add an encoding. Re-run the probe on the final source, and make the control cases execute both colour paths, the 16-tile wrap and a reset so every emitted branch runs on the Core.
10. **Foreground assumption.** Only own-window `postEvent` checks need a key window; do not route the whole self-test through it or it becomes unavailable-by-default.
11. **Concurrent Release and sanitizer checks** overwrite `build-phase14` retained consumer records exactly as in Phase 13; run serially (D-14-10) and keep per-configuration copies under each build's `evidence/`.

## Code Examples

### Exact-tier inventory (shape, to be written in `tools/verification.py`)
```python
def select_tier(policy, tier):                      # policy = parsed required-suites.json (schema 2)
    full, port, local = policy['required'], policy['portable'], policy['local_toolchain']
    if policy['schema'] != 2 or tier not in ('portable', 'full'): raise ValueError('unknown tier policy')
    if set(port) & set(local) or set(port) | set(local) != set(full) or len(port) + len(local) != len(full):
        raise ValueError('tiers must partition the required list')
    return list(port) if tier == 'portable' else list(full)
# check.py: names = validate_inventory(doc, selected); if set(names) != set(selected): raise ValueError('tier inventory differs')
```
### Verbatim check.py facts to preserve [VERIFIED: tools/check.py:92-94]
`required_cases={'installed','relocated','installed-wrong-pixel','installed-unsupported','relocated-wrong-pixel','relocated-unsupported','stale_metadata','foreign_archive','missing_artifact','missing_output','timeout','harness_error'}` for the compiled guest; the interactive guest uses the six `installed*`/`relocated*` names (line 115). The paced guest adds its own set (eight names above) and a `report['paced_guest']` block, retained as `evidence/paced-controls.json` per configuration.

## 4. Exact-artifact qualification and QUAL-01 controls

### How artifacts are bound today [VERIFIED: tools/check.py:63-136, tools/qualify_compiled.py]
`check.py` admits each guest (`compiled['admit']`, `interactive['admit']`), deletes the previous controls file, runs CTest (which writes `consumer-*.json` records and `*-controls.json`), then requires the exact case set, `core_identity == report['build_identity']` for the positives, an unchanged manifest and image digest (re-admitted after the run) and copies the controls file into `evidence/`; `report['artifacts']` and `verification_source_hashes` are compared before and after. `qualify_compiled.canonical` re-validates `check.json`, the JUnit and the controls against current admissions. **To bind the paced image:** add the same three steps for a third guest (`paced_guest.admit`, controls case set, evidence copy, `report['paced_guest']`), and a paced section in a qualifier.

### Phase 12-14 negative-control inventory (where each lives) [VERIFIED: ran the binaries]
| Control | Phase | Suite / location | Observed line or assertion |
|---|---|---|---|
| wrong vector offset | 12 | `system_state` (+ installed/relocated via `tests/test_package.py:84`) | `CONTROL wrong-vector reason=stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C00FE00 opcode=0x0000` |
| wrong expected literal | 12 | `system_state` | `CONTROL wrong-literal reason=mismatch:tra observed=0x00000054` |
| missing output | 12 | `system_state` | `CONTROL missing-output reason=missing-output` |
| unsupported form | 12 | `system_state` | `CONTROL unsupported-form reason=stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C010000 opcode=0x413A` |
| delay-slot violation | 12 | `system_state` | `CONTROL delay-slot reason=stop:DB_STOP_ILLEGAL_SLOT pc=0x8C010002 opcode=0xC315` |
| wrong vector / expected value / missing output | 13 | `timer_state` (+ installed/relocated, `tests/test_package.py:100-102`) | `CONTROL wrong-vector ... pc=0x8C010600 opcode=0x0000`; `CONTROL wrong-expected-value reason=mismatch:intevt observed=0x00000400`; `CONTROL missing-output reason=missing-output` |
| wrong divisor | 13 | `timer_state` | `CONTROL wrong-divisor reason=mismatch:first-entry-delta observed=0x00000040` |
| masked / blocked | 13 | `timer_state` | `CONTROL masked reason=no-entry ipra=0x8000 imask=8 bl=0 tcr=0x0120`; `CONTROL blocked reason=no-entry ipra=0x8000 imask=7 bl=1 tcr=0x0120` |
| uncleared UNF | 13 | `timer_state` | `CONTROL uncleared-unf reason=excess-entries observed=3 expected=2` |
| split budget | 13 | `timer_state` | `CONTROL split-budget reason=split-diverged at=due-boundary field=retired delta=-1` |
| mutation kill | 13 | `timer_mutation_lane` | `PASS: timer_mutation_lane baseline=pass killed=10/10 self-controls=5/5 ...` |
| stale metadata / foreign archive | 9-13 | `installed_consumer` | `CONTROL stale-metadata: ...`, `CONTROL foreign-archive: ...` |
| timeout (host process) | 8 | `harness_contract` / `tests/test_harness.py:36` `child('import time; time.sleep(1)', 'timeout', 'host-deadline', 0.05)` | assertion only, no printed line |
| timeout / harness error (consumer tooling) | 9 | `compiled_guest_contract` -> `compiled-controls.json` cases `timeout`, `harness_error` | validated by `check.py` (full tier) |
| wrong pixel, unsupported, **no-tick (timeout)**, per lane | 14 | `paced_guest_contract` -> `paced-controls.json` | exit 77 / 75 / 74 with named reasons |
| wrong pixel, missing output, suppressed input | 14 | native paced lane | named reasons like `WRONG_EXPECTED_PIXEL`, `MISSING_OUTPUT`, `SUPPRESSED_INPUT` |
Controls that exist only as exit-code assertions (host-process timeout, mutation counts beyond the printed line) belong in the ledger as printed lines or stay documented as assertion-level evidence; the roadmap word "timeout" is satisfied for v0.4 semantics only by the new paced `no-tick` control plus the existing harness assertion.

### Qualifier recommendation (flag on D-14-10)
`qualify_compiled.validate_qualification` demands, in one call, the 172/216 admissions (`require(compiled['image']['bytes']==172 and scene['image']['bytes']==216 ...)`), both canonical configurations, the old 484-byte native lane (`old_native`) and the 216-byte native lane with a passed own-window `native-positive` stage. Extending it to the paced image therefore also requires re-running both old native lanes, one of which needs a foreground key window. Create `tools/qualify_paced.py` instead (imports qualifier helpers read-only, validates the Release and sanitizer `check.json` at tier `full`, the three controls files, the paced native report, and writes `build-phase14/qualification.json`); leave `qualify_compiled.py` and its tests untouched.

## 5. Documentation and closeout

### Public-artifact fixes [VERIFIED: grep of README, docs, tests, tools, src, include, scripts, .github, cmake, CMakeLists]
| Location | Problem | Fix |
|---|---|---|
| `docs/verification.md:277` | `.planning/phases/08-.../08-EVIDENCE.md` path | rewrite as a self-contained statement (or drop the sentence) |
| `docs/verification.md:528` | "The five criterion-5 controls ..." | "The five Phase 12 controls ..." without the identifier |
| `tests/test_system_state.c:2025,2202,2308,2370` | comments `(review WR-01)`, `(review WR-02, WR-03)`, `(review WR-04)`, `(review WR-05)` | delete the review identifiers; comment-only edit does not touch any pinned array digest (provenance digests cover the word arrays, `system.json` `sources`) but the file is in the 4a182c2 guard set, so add a dated regression note instead of re-guarding it |
| `README.md:102-111` (paragraph "The scene executes the original fixture's ...", ends "This does not qualify a general compiler ABI or floating point.") | scene profile text predates Phases 12-13: no system registers, TRAPA/RTE, P4 window, TMU0, new decodes, paced guest, tiers | rewrite the paragraph and add a short paced-guest and tier section; README is part of `verification_source_paths`, so edit before the final check |
| `docs/verification.md:410,533-534,613,629` | suite counts 33/28/22 | update with the tier counts |
Add a short Phase 14 section: time model (16/64/256 retired instructions per tick, anchor at store index + 1, `TMU0-time-synthetic`), oracle independence limit (author-derived from one manual, no second reader or hardware/third-party result), unqualified claims (hardware timing, Holly/ASIC/VBlank, KOS, retail software, FPU, physical output, SH7091 equivalence, hosted CI), tier prerequisites (CMake >= 3.26, Python >= 3.9 with assertions, a C17 compiler, POSIX process groups, no network, no `build-phase*`, no SH-4 toolchain) and the paced host rate statement. Put paced reproduction detail in `docs/compiled-guest.md` (not in `verification_source_paths`, so it does not force a re-check). Optional retained gate (recommended, one portable suite): regex scan of public files for `.planning`, `/Users/`, decision/finding/requirement/criterion identifiers, plus required-phrase checks.

### Lifecycle needs from phase artifacts [VERIFIED: read workflows and v0.3 precedent]
`audit-milestone` reads every phase `VERIFICATION.md` (status `passed`, requirements coverage) and spawns `gsd-integration-checker` (output `.planning/v0.4-INTEGRATION.md`, as `v0.1`-`v0.3`); `complete-milestone` archives phases to `milestones/v0.4-phases/`, writes the MILESTONES entry (the helper undercounted tasks in v0.2; reconcile by hand), archives REQUIREMENTS/ROADMAP, then tags `v0.4`. The existing tags `v0.1`-`v0.3` are annotated (`git for-each-ref` object type `tag`); there is no remote, so skip the push step. Needed per plan: `SUMMARY.md` frontmatter `requirements-completed`, `VERIFICATION.md`, `VALIDATION.md` marked `nyquist_compliant`, REVIEW/REVIEW-FIX, SECURITY. Add `14-ARCHIVE-EVIDENCE.md` (v0.3 precedent `10-ARCHIVE-EVIDENCE.md`, `v0.2-ARCHIVE-INTEGRITY.md`): source manifest digest and Core archive hashes of both configurations from `check.json`, paced image and manifest digests, qualification file digest, byte-identity of archived phase files and the verifier's re-rooting of covered paths (LESSONS: finish archive actions before asserting them, freeze source before the final gates).
Cost recording: use `check.json` (`total_seconds`, per-stage `seconds`, per-suite JUnit `time`) for each configuration and each tier, the native report `durations_seconds`/per-stage `duration_seconds`, host load average at the time, and the plan wall time and token actuals from each SUMMARY (Phase 12-13 plans used 39k-65k actual tokens). Report delivery wait as measured wall time between plan start and end minus the summed check seconds; do not state numbers that were not measured.

## State of the Art

| Old | Current | Impact |
|---|---|---|
| One undifferentiated required list | Two tiers, local gate unchanged | Hosted fast job prerequisites defined and tested |
| Suite exit status as control evidence | Ledger of printed control lines in JUnit | "Empty or skipped evidence cannot pass" becomes enforceable |
| Hand-assembled interrupt guests only | Compiled C handler + trampoline | First compiled guest that depends on VBR, SR and TMU0 |

**Deprecated/outdated:** the game plan's TCOR "about 0x3FF"; the CONTEXT idea of extending `qualify_compiled.py`.

## Assumptions Log

| # | Claim | Section | Risk if Wrong |
|---|---|---|---|
| A1 | The hosted `ubuntu-24.04` x86_64 job and its clang ASan/UBSan lane behave like the arm64 gcc container run | 1 | A portable suite could fail only on hosted runners; the workflow never runs, so no wasted spend |
| A2 | Direct `[canvas keyDown:]` calls and `NSButton performClick:` work without a key window | 3 | Responder-level input/reset evidence would have to move to the own-window path and become `unavailable` |
| A3 | The final guest's unsupported-encoding set will differ from the two drafts (2 encodings each, 4 distinct) | 2 | Core growth and literal count change; still far below the 1,200 bound |
| A4 | Plan token estimates (14-01 about 75k, 14-02 95-105k, 14-03 90-110k planned) | Plan split | Plan checker may force a 14-04 split; Phase 13 actuals were 41% and 72% of the planned 98k and 90k (Phase 12: 39k-55k actual) |
| A5 | CTest's 1,024-byte passed-output cap and `CTestCustom.cmake` override hold on the CMake range 3.26-4.x (checked on 4.4.3 only) | 4 | Ledger would read truncated output on an older CMake; the contract test must assert the marker is absent |
| A6 | `milestone complete` produces an annotated tag, as v0.1-v0.3 | 5 | Tag type differs; fix by hand |
| A7 | The SHLD and AND semantics in the scratch probe Core are only the author's reading and are not repository code | 2 | None for the repo; the real decodes need manual-cited literals first (D-14-05) |

## Open Questions (RESOLVED)

Resolved in the 14-CONTEXT.md research addenda (2026-11-23): the qualifier choice, owner-question scope (bundled at 14-03 start with a background-only default), plan split (four plans), TCOR and window. The two unrun Linux items stay [UNK] and are not required by any criterion.


1. **Foreground authorisation scope.** CONTEXT D-14-09 asks the owner once for the paced own-window check. **RESOLVED for the paced lane** (D-14-09: asked at the start of 14-03, `unavailable` if not authorised). **OPEN, flag:** re-running the old 216-byte lane (and the 484-byte `check_host.py --stage all` lane) against the new Core also needs an own-window key event and is the only way `qualify_compiled.py` can pass again. Recommend putting both in the single owner question, with "paced lane only" as the default if declined.
2. **Where the paced image is bound** (D-14-10 names `qualify_compiled.py`/`check.py`). `check.py` binding is straightforward; the qualifier choice is open. Recommendation: new `tools/qualify_paced.py` (Section 4). Flag, do not override.
3. **Own-window events for the paced lane in the self-test.** **RESOLVED:** D-14-09; make them a separate, optional observation whose absence is `unavailable`.
4. **Which suites are portable.** **RESOLVED:** measured, Section 1 (26 + 7).
5. **TCOR value.** **RESOLVED:** D-14-06 rule; measured recommendation 0x100, bound 0x3B7.
6. **Sibling target vs parameterisation.** **RESOLVED:** D-14-08 asks for a separate lane; cheapest form is a new CMake directory compiling the unmodified `SceneHost.m` with its existing interactive-host descriptor.
7. **Core bound reading.** **RESOLVED:** D-14-13 (report both; owner confirms at closeout). Current: 311 inserted, 1,305 total lines.
8. **UI-SPEC.** **RESOLVED:** D-14-14; the config enables `ui_phase`/`ui_review`, so tell the orchestrator not to generate a new UI-SPEC and to point UI review at the Phase 10 contract.

## Environment Availability

| Dependency | Required By | Available | Version | Fallback |
|---|---|---|---|---|
| cmake / ctest | all builds | yes | 4.4.3 | none needed |
| AppleClang | Core, native host | yes | 21.0.0 | none |
| Python 3 | drivers, suites | yes | 3.14.4 | none |
| SH-4 prefix `build-phase9/prefix/bin` (gcc 16.2.0, binutils 2.47) | paced guest build, crosscheck | yes | pinned | none; bootstrap budget is spent, never rebuild |
| Retained admissions `build-phase9`, `build-phase10` | full tier, local suites | yes | present | none |
| Docker Desktop | optional Linux portable check | yes (daemon running) | 29.5.2 | skip; recorded as [UNK] |
| ScreenCaptureKit permission, foreground key window | optional own-window / capture checks | not probed (no GUI launched) | - | record `unavailable`; never count as passed |
**Missing with no fallback:** none. Host load average was about 8 throughout, so no time is claimed to better than about 10%.

## Validation Architecture

### Test Framework
| Property | Value |
|----------|-------|
| Framework | Strict C17 suites with a local CHECK macro under CTest; Python stdlib admission scripts run with `python3 -I` |
| Config file | `CMakeLists.txt`, `tests/required-suites.json` (schema 2 after 14-01), hard-coded sets in `tests/test_scene_qualification.py` |
| Quick run command | `cmake -S . -B build-p14 -DBUILD_TESTING=ON && cmake --build build-p14 --config Release && ctest --test-dir build-p14 -C Release --no-tests=error --output-on-failure -R '^(<task suites>)$'` (ignored `build*/` directory) |
| Full suite command | `DREAMBLAST_BUILD_DIR=build-p14 sh scripts/check.sh` |
| Sanitizer lane (serial after Release) | `DREAMBLAST_BUILD_DIR=build-p14-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` |
| Portable lane | in a scratch clone with no `build-*`: `DREAMBLAST_BUILD_DIR=build-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` (expect `tier portable`, 26 + new portable suites, no `compiled_guest` key) |
| Estimated runtime | quick 2-6 s; Release 19-23 s, sanitizer 29-35 s (Phase 13, load 7-10); portable about 19 s measured |

### Phase Requirements -> Test Map
| Req | Behaviour | Test type | Automated command | Exists |
|---|---|---|---|---|
| PACE-01 | new decodes with literals, neighbours, diagnostic refusal | unit | `ctest -R '^paced_state$'` | Wave 0 |
| PACE-01 | paced guest through installed and relocated SDK, reset replay, isolation, refused load, only-in-handler | integration | `ctest -R '^installed_consumer$'` shows `JOURNEY paced installed` and `relocated` | Wave 0 |
| PACE-01 | image/manifest admission, no helpers, layout ASSERTs, trampoline words | local admission | `ctest -R '^(paced_guest_admission|paced_guest_contract|paced_encoding_crosscheck)$'` | Wave 0 |
| PACE-02 | background native draw, responder input, reset, controls; own-window `unavailable` unless authorised | native (background) | `python3 -I tools/check_paced_host.py verify-controls ...` (bounded, background) | Wave 0 |
| PACE-02 | driver and report validators reject malformed or `unavailable`-as-passed records | portable | `ctest -R '^paced_host_driver_contract$'` | Wave 0 |
| QUAL-01 | every Phase 12-14 control line present exactly once per configuration; empty/truncated output refused | ledger | `check.py` run + `ctest -R '^tier_contract$'` ledger controls | Wave 0 |
| QUAL-02 | partition, exact tier inventory, tier mismatch, stale cache, workflow flag | portable | `ctest -R '^tier_contract$'`; clean-clone portable check | Wave 0 |
| QUAL-03 | required statements present, no planning identifiers or private paths | portable (recommended) | `ctest -R '^public_artifact_contract$'` | Wave 0 (optional) |
| QUAL-04 | review, verification, audit, archive digests | lifecycle | `gsd-code-review`, verifier, `audit-milestone`, `complete-milestone` | n/a |
| W-1 carry-forward | TCOR0 write after 2 ticks: TCNT0 3, first underflow anchor+96; stale-anchor mutant dies | unit | `build-p14/db-timer-state --group resync` + scratch mutant | rows to add |

### Sampling Rate
- Per task commit: the quick command for that task's suites plus `scene_qualification_contract`, `installed_consumer`, `cpu_provenance`, `dormant_equivalence`.
- Per plan: full Release then sanitizer, serially, plus `git diff --exit-code` guard below.
- Phase gate: both configurations green, portable clean-clone check green, native background lane report, Core insertion count, benchmark A/B, identifier scan.

### Wave 0 Gaps
- [ ] `tests/test_tier_contract.py`, `tests/required-controls.json`, `tests/test_paced_state.c`, `tests/test_paced_metadata.py`, `tests/test_paced_guest.py`, `tests/consumer/paced.c`, `tests/test_paced_host.py` and (optional) `tests/test_public_artifacts.py`, each registered with its tier, inventory entry and hard-coded-set entry in one commit.
- [ ] `tests/fixtures/sh4/paced_literals.json` (manual-cited, committed before the Core edit) and a recorded red run (the draft stops `UNSUPPORTED_OPCODE` at the first new encoding).
- [ ] Framework install: none.

### Guard commands
`git diff --exit-code f7c0729 -- include tests/test_cpu.c tests/test_scene_framebuffer.c tests/test_interactive_devices.c tools/encode_scene_fixture.py tools/encode_interactive_fixture.py tests/consumer/compiled.c tests/consumer/interactive.c tests/fixtures/sh4/compiled.c tests/fixtures/sh4/compiled_interactive.c tests/fixtures/sh4/compiled.ld tests/fixtures/sh4/cpu.json tests/fixtures/sh4/scene_framebuffer.json tests/fixtures/sh4/interactive.json tests/fixtures/sh4/compiled.json tests/fixtures/sh4/compiled_interactive.json` [CITED: 13-01-PLAN.md:135]. Also must stay byte-identical because they are manifest recipes or native inputs: `tools/compiled_artifact.py`, `tools/compiled_guest.py`, `tools/interactive_guest.py`, `tools/sh4-toolchain.json`, the ten `HOST_INPUTS` files. Deliberate, recorded edits only: `tests/fixtures/sh4/timer.json` with `REVIEWED_PIN` in `tests/test_timer_metadata.py` (W-1), `tests/test_timer_state.c` (W-1 rows, budget), the four comment lines in `tests/test_system_state.c`, `tests/test_compiled_cpu.c` `added[]`, `src/dreamblast.c` for the new decodes only. Core bound: `git diff --numstat f7c0729 -- src include` (expected `311 9` now) plus `wc -l`. Add a dated regression note for any earlier-phase file touched (AUTONOMY).

## Recommended plan and task split (D-14-01), with size estimates

| Plan | Tasks | Planned tokens | Notes |
|---|---|---|---|
| **14-01** tier split, W-1, QUAL-01 ledger | T1 W-1 resync row (B6: TCOR0 store at offset 41, N=5; reads `3`; first underflow `anchor+96`), scratch stale-anchor mutant killed, refresh `timer.json` digests and `REVIEWED_PIN` (about 12k). T2 schema 2, CMake gating (split mixed property lines), `check.py`/`verification.py` tier, workflow flag, `tier_contract`, same-commit pins (about 30k). T3 control ledger: `CTestCustom.cmake`, `required-controls.json`, `validate_controls`, controls (about 20k). T4 Release + sanitizer serial, portable clean-clone, pinned-file guard, docs stub (about 10k) | about 72-80k | fits; optional lane mutant 11 needs the lane cap raised |
| **14-02** paced tracer + exact-artifact binding | T1 probe record, `paced_literals.json`, red-run suite (about 20k). T2 Core decodes, `added[]`, benchmark, insertion count (about 14k). T3 guest sources, linker, `tools/paced_guest.py`, admission, `tests/consumer/paced.c`, `test_package.py` argument, registrations (about 32k). T4 controls, provenance, crosscheck, `paced_guest_contract` (about 18k). T5 `check.py` third-guest binding, `evidence/paced-controls.json` (about 12k) | about 95-105k | **Flag: at or over the 95k target.** If the plan checker agrees, move T5 and the qualifier skeleton to the start of 14-03 (Gate G14 needs only the green SDK consumer) |
| **14-03** native lane, docs, closeout | T1 `tools/macos/paced/*` + selftest + build (about 25k). T2 `check_paced_host.py`, `test_paced_host.py`, `qualify_paced.py` (about 32k). T3 docs/README/identifier scrub (about 18k). T4 closeout evidence, serial checks, background native run, owner foreground question, costs (about 15k) | about 90-110k | **Flag: likely to split.** Natural cut keeps D-14-01's order: 14-03 = T1-T2, 14-04 = T3-T4 (docs and closeout) |
Independent review, verification, audit, archive are lifecycle steps outside these plans. One executor, branch `gsd/phase-14-compiled-paced-journey-and-closeout`, background launches, save code before waiting (LESSONS).

## Security Domain

ASVS level 1, `security_enforcement` on [VERIFIED: .planning/config.json].

| ASVS Category | Applies | Standard control |
|---|---|---|
| V5 Input validation | yes | guest image bounded (even, <= 64 KiB, exact size and digest), strict JSON with duplicate-key rejection and read(max+1) caps, ledger lines compared exactly (no regex over untrusted output) |
| V12 Files | yes | `workspace()` containment, symlink refusal, owner markers, staged output; paths via argv lists, no shell |
| V14 Configuration | yes | workflow keeps `permissions: contents: read`, pinned action SHA, manual default-false gates; tier flag cannot widen permissions |
| V7 Error handling | yes | fail closed: missing/skipped/unavailable evidence refuses; never log secrets |
| V2/V3/V4/V6 | no | no authentication, sessions, access control or cryptography added (SHA-256 digests are identity, not authentication) |

| Threat pattern | STRIDE | Mitigation |
|---|---|---|
| Portable result presented as qualification | Spoofing | `tier` in `check.json`; `executed != required` already refuses in `check_host.py`; contract control 8 |
| Stale or substituted guest/Core artifact | Tampering | manifest + image + source digests re-admitted after the run; Core identity in each case record |
| Output flooding or hung child | DoS | `execute()` output bound (1 MiB), process-group kill, per-suite CTest timeouts |
| Path traversal / symlink in new workspaces | Tampering | copy the `workspace()` pattern (`name == 'build-phase14'`, parent == ROOT, owner marker) |
| Truncated JUnit hides missing controls | Repudiation | `CTestCustom.cmake` plus truncation-marker rejection |
| Foreground event injection on a shared machine | Elevation/availability | own-window checks off by default, one owner question, bounded interval, no reactivation |

## Sources

### Primary (HIGH confidence, read or run this session)
- Repository: `CMakeLists.txt`, `tools/check.py`, `tools/verification.py`, `tools/qualify_compiled.py`, `tools/interactive_guest.py`, `tools/compiled_artifact.py`, `tools/check_interactive_host.py`, `tools/check_host.py` (readers), `tools/macos/{CMakeLists.txt,SceneHost.h,SceneHost.m,interactive_selftest.m}`, `tests/{test_package.py,test_scene_qualification.py,test_system_metadata.py,test_timer_metadata.py,test_timer_state.c,test_compiled_cpu.c}`, `tests/consumer/{interactive.c,timer.c,CMakeLists.txt}`, `.github/workflows/check.yml`, `docs/verification.md`, `README.md`, `src/dreamblast.c:855-1161`.
- Phase artifacts: 14-CONTEXT, V04-GAME-PLAN sections 7-10, 12/13 VERIFICATION, 13-02-SUMMARY, STATE, ROADMAP, REQUIREMENTS, AUTONOMY, LESSONS, v0.3 audit and archive evidence, 10-HOST-DECISION.
- Runs: clean-checkout ctest (macOS and Ubuntu 24.04 container), scratch tier prototype, probe compile/disassembly/scratch Core, CTest JUnit cap experiment, read-only `validate_qualification` call.
### Secondary (MEDIUM)
- Renesas SH7750/SH7750S/SH7750R Hardware Manual Rev 7.02 (R01UH0456EJ0702) and the STMicroelectronics/Hitachi SH-4 CPU Core Architecture manual (ADCS 7182230F), read as local text extractions of mirror PDFs (hashes above); instruction table rows Table 7.3, 7.5, 7.6, 7.7. The extractions were untrusted data, read only.
### Tertiary (LOW)
- None used for decisions.

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH, nothing new is introduced.
- Architecture and tier split: HIGH, measured on two OSes plus a prototype.
- Pitfalls: HIGH for items 1-8, MEDIUM for 9-11 (process lessons).
- Native lane: MEDIUM, code reading only by design.

**Research date:** 2026-11-23
**Valid until:** 2026-12-23, or the next edit to `src/dreamblast.c`, `tools/check.py` or the host sources, whichever is first
