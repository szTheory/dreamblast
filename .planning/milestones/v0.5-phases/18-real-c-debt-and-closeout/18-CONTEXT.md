# Phase 18: Real C, Debt and Closeout - Context

**Gathered:** 2026-12-04
**Status:** Ready for planning

<domain>
## Phase Boundary

Complete the last phase of the owner-selected v0.5 milestone locally. Run self-checking C torture programs from the retained pinned GCC archive through Dreamblast's program profile; close the before/after interpreter-throughput comparison; attempt the approved Linux portable-tier run; correct the remaining public claims and measurement record; then qualify one frozen final artifact and complete independent review, phase verification, integration audit and local archive.

This phase targets QUAL-05, QUAL-06, QUAL-08, QUAL-09 and QUAL-12. QUAL-07, QUAL-10 and QUAL-11 were already closed in Phase 15 and must remain enforced. If the approved Linux route cannot run or pass, QUAL-09 stays open. The result is local qualification, not a public release or a claim of general Dreamcast game compatibility.

</domain>

<decisions>
## Implementation Decisions

The owner asked to consider every relevant area, synthesize recommendations and apply them. Decisions marked as owner-selected were explicitly set earlier; other concrete choices below are recommendations adopted under the standing authorization in .planning/AUTONOMY.md. Static compile/link counts are not execution results.

### Self-checking GCC qualification lane

- **D-01:** Use a separate local-toolchain lane over the pinned archive's gcc.c-torture/execute C programs at both -Os and -O0. Keep it outside the canonical portable and full checks so ordinary checks do not acquire a large archive-backed run. The earlier census linked up to 1,454 tests at -Os and 1,377 at -O0 (1,481 distinct names in their union); these are upper bounds only, not expected passes.
- **D-02:** Reuse the existing pinned GCC 16.2.0/Binutils 2.47 installation. Do not rebuild the toolchain or add a runtime library. Use the declared freestanding SH-4 flags and project-written startup, linker setup and narrow C-library/abort/exit stubs. Keep the runner small and dependency-free: Python standard library plus a C runner over the public API.
- **D-03:** Implement only the closed set of GCC test directives identified in .planning/research/V05-PHASE17-18.md. Unknown directives get a named unhandled_directive skip. Keep outcomes separate: a test passes only on the program-return stop with the expected exit tag and zero result; every skip and failure has one stable reason, and a skip never counts as a pass. Do not build libgcc or silently widen support to hosted libc.
- **D-04:** Pin the outcome manifest by test name, optimization level, source hash and hashes for included source files. Any unreviewed input or outcome change fails until the manifest is deliberately updated. Establish the pass floor from the first fully classified run, after every failure has a reason; do not invent a pass target from the link census. Record each level's attempted, passed, skipped and failed counts.
- **D-05:** Add independent controls for stub behavior, return protocol and each named failure path, including abort, nonzero exit, trap, unsupported instruction, guest loop/budget, malformed protocol and stray return. Repeat passing cases with different budget chunking and compare the retired count and final state. Bound each guest run at 100 million instructions multiplied only by its recognized timeout factor, with a 30-second host timeout; the follow-up run budget is at least four times the largest passing case.
- **D-06:** Commit project-authored names, hashes, counts, rules and expected outcomes only. Never commit GCC test source or generated program binaries. Report this lane as integration evidence from the project's compiler and minimal stubs, not as independent per-instruction evidence or broad software compatibility.

### Interpreter-throughput comparison

- **D-07:** Keep the three Phase 15 workloads and publish each result separately: diagnostic-branch, interactive-neutral and system-forms. The first uses the diagnostic profile; the latter two use the scene profile. Do not replace them with one aggregate or describe them as a representative game workload.
- **D-08:** Rebuild the pre-dispatch baseline commit and compare it with the frozen final artifact on the same host using Release builds, sanitizers off, the same compiler/version and effective build flags. Alternate at least 10 old/new pairs per workload, with at least 500 million retired instructions per sample. Retain raw samples, per-workload paired ratios and ranges, build identities, platform and load before/after. Use a quiet host and report conditions; do not invent a pass threshold.
- **D-09:** Fix the measurement runner's cross-version contract before comparison. The baseline is API revision 5 and the final SDK is revision 6, so validate each arm against its own API revision and build identity. Also prove effective compiler flags match; the current runner checks compiler name/version and Release configuration but not flags. A/A and Phase 15 stored rates are noise/reference evidence, not the closing A/B result. Treat a difference under 5% as not measurable, not as proof of no change. Write the final record to docs/measurement.json and explain the limits in public docs.

### Linux portability, documentation and local closeout

- **D-10 (owner-selected):** Build a small image from the official Ubuntu 24.04 base and Ubuntu distribution packages; network access for that image/package setup was approved on 2026-12-01. Do not reuse images built for other projects. Record the image content ID and exact compiler, CMake and Python versions. Run the portable tier with GCC in the resulting x86-64 Ubuntu container under translation on this arm64 host; describe only that result, not native arm64 Linux or hosted CI. Keep test execution offline and pass a frozen source bundle into the container rather than mounting the workspace. If the approved route cannot run or pass, record it unavailable and leave QUAL-09 open; do not lower project requirements or broaden the claim.
- **D-11:** Reconcile README.md, docs/compiled-guest.md and docs/verification.md against current manifests and evidence. Correct guest numbering/counts and build-directory names; clarify the direct-load program profile and transmit-capture limits; replace the obsolete API-revision-3 measurement record with the Phase 18 comparison. State plainly that the older 216-byte and 484-byte native lanes and own-window key check were not run and remain unqualified. The current required background-only paced native lane is separate and still runs during final qualification.
- **D-12:** Keep the Phase 15 public-text checks active against current prose. Do not redo the completed Sega/Yamaha link audit, change the source-identity contract or turn planning-only citations into hardware claims. Any Core change invalidates affected vector and exact-artifact evidence and requires those lanes to be refreshed.
- **D-13:** The current src/ plus include/ total is 2,294 lines. Preserve the owner-set hard stop at 2,517 lines; Phase 18 is for bounded fixes and closeout, not new instruction families. Count every Core line and never compress code to fit. If a required fix would cross the limit, stop and report for rescope.
- **D-14:** Apply the measured efficiency policy: run cheap source/hash/census/inventory checks before expensive guest, container and paired-throughput runs. The recorded clean-clone -j8 result makes parallel portable checks a candidate; confirm it with repeated Release and sanitizer portable-tier runs (the research proposes 20 repetitions) before relying on it, otherwise keep the portable check serial. Keep full Release and sanitizer gates serial because they share compiled-guest state; do not add speculative caches or dependencies.
- **D-15:** Freeze public wording and code before exact-artifact qualification. Run the final portable clone, Release, sanitizer, vector and outside-program lanes, the GCC lane and Linux check against the corresponding final inputs; perform the throughput comparison on a quiet host; run the current paced native lane in the background last and copy its records immediately. Then validate the evidence without rerunning native work, complete independent review, phase verification and integration audit, and archive/tag locally. Record measured check and delivery-wait costs; do not infer missing durations.
- **Explicitly out of scope:** native arm64 Linux, hosted CI, rerunning the older 216-byte and 484-byte native lanes, the own-window keyboard check, broader retail compatibility, new CPU/device behavior, publication, a remote repository or a public release. The older unresolved validator, hidden-AND, timer-survivor, reachable_words/BRAF, discard_stale, draw-cause and ledger-coverage items remain outside this phase.

### the agent's Discretion

Plan slicing, local names for the new lane and manifest, and exact helper organization may follow existing patterns if all owner constraints, evidence boundaries, named outcomes and closeout gates above remain intact. Prefer a small attributed implementation over a dependency.

</decisions>

<canonical_refs>
## Canonical References

**Downstream agents MUST read these before planning or implementing.**

### Scope and owner direction
- .planning/ROADMAP.md §v0.5 and §Phase 18 — goal, success criteria, closeout boundary and limits.
- .planning/REQUIREMENTS.md §Real C, debt and closeout — QUAL-05, QUAL-06, QUAL-08, QUAL-09 and QUAL-12.
- .planning/PROJECT.md — product limits, ownership, rights and evidence language.
- .planning/AUTONOMY.md — adopted-recommendation authority, fast checks, measured efficiency and closeout rules.
- .planning/STATE.md — Phase 17 final state, current 2,294-line Core and recorded check costs.
- .planning/research/V05-GAME-PLAN.md — owner decisions and v0.5 phase sequence.
- .planning/research/V05-PHASE17-18.md §§3–7 — test runner, speed comparison, Linux lane, debt inventory and delivery evidence.

### Prior phase decisions and evidence
- .planning/phases/15-third-party-judge/15-CONTEXT.md — pre-dispatch workloads, baseline and source-identity contract.
- .planning/phases/16-first-outside-program/16-CONTEXT.md — pinned toolchain, program profile, outside-program evidence and API revision 6.
- .planning/phases/17-integer-breadth/17-CONTEXT.md — current instruction/evidence boundaries and 2,517-line stop.
- .planning/phases/17-integer-breadth/17-EVIDENCE.md — final counted instruction evidence and exact current artifact state.

### Existing implementation and public claims
- tools/throughput.c and tools/throughput.py — fixed workloads, interleaved A/B runner, current minimums and identity checks.
- tools/check.py, tools/verification.py, tests/test_tier_contract.py and tests/required-suites.json — canonical tiers, evidence contracts and synthetic refusal-control patterns.
- tools/compiled_guest.py and tools/sh4-toolchain.json — bounded pinned toolchain route; do not run its bootstrap.
- README.md, docs/compiled-guest.md, docs/verification.md and docs/measurement.json — public claims and the record to reconcile.
- GCC's official [test-directive reference](https://gcc.gnu.org/onlinedocs/gccint/Test-Directives.html) — directive semantics for the explicitly supported closed subset.
- Docker's official [multi-platform build guide](https://docs.docker.com/build/building/multi-platform/) — architecture and emulation limits for the translated Linux result.

</canonical_refs>

<code_context>
## Existing Code Insights

### Reusable Assets
- tools/throughput.c already implements the three fixed-work public-API workloads; tools/throughput.py already alternates A/A or A/B processes, records paired ratios and checks workload, retired count, identity and compiler version.
- tools/check.py already configures and validates the portable/full inventory, writes a fresh evidence report and rejects stale tier selection. tests/required-suites.json and tests/test_tier_contract.py show how to keep lane boundaries and refusal controls explicit.
- tools/compiled_guest.py and tools/sh4-toolchain.json pin and bound the local SH-4 compiler inputs. Reuse the retained extracted tree and source hashes; do not rebuild.
- tools/verification.py provides public-text checks, identity helpers, report validation and the existing tier contract.

### Established Patterns
- Keep Python tooling on the standard library and C probes on the public API; no third-party runtime dependency is justified here.
- Keep local-toolchain evidence separate from portable tests, hash exact inputs, classify failure reasons explicitly and use synthetic negative controls for the harness itself.
- Full Release and sanitizer runs are serial because they share guest build state. The portable tier has measured -j8 evidence; avoid speculative caches or parallelizing shared full-tier state.
- Prose is checked on current text even though it is outside the source identity. Evidence acceptance must stay bound to the exact source/build artifact, and missing or unavailable observations remain explicit.

### Integration Points
- QUAL-05 connects the retained GCC tree, the new outcome manifest and a public-API guest runner; it is a local closeout lane, not a CTest requirement.
- QUAL-06 updates docs/measurement.json and its public explanation; the old and current throughput arms use different API revisions.
- QUAL-09 runs through scripts/check.sh with DREAMBLAST_TIER=portable and GCC inside the approved container.
- QUAL-08 updates the README and reproduction/verification docs while preserving Phase 15 public-text validation.
- QUAL-12 consumes the frozen Release/sanitizer artifacts, vector lane, outside-program lane, GCC outcome record, Linux result and background-only paced-host evidence.

</code_context>

<specifics>
## Specific Ideas

- Treat the 1,454/1,377 link counts and 1,481-name union as a census only; the first fully classified run establishes the outcome baseline.
- The existing A/A measurements had wide enough variation to make the existing under-5% interpretation a detection limit. Report each workload separately and never call a sub-5% change no slowdown or no regression.
- A translated x86-64 Linux container verifies that target environment only. It does not establish native arm64 behavior or hosted CI support.
- Use a cheap locked-source/census/inventory check before any long run; do not let failed preconditions consume full guest, container or measurement time.

</specifics>

<deferred>
## Deferred Ideas

No new ideas were raised. Previously recorded v0.4 debt items in the explicitly out-of-scope list above remain deferred; this phase does not silently absorb them.

</deferred>

---

*Phase: 18-Real C, Debt and Closeout*
*Context gathered: 2026-12-04*
