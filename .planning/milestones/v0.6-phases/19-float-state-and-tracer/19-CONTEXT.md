# Phase 19: Float State and Tracer - Context

**Gathered:** 2026-12-05
**Status:** Ready for planning

<domain>
## Phase Boundary

Add single-precision (PR=0) FPU state to the scene and program profiles, the data-movement forms (FMOV.S all forms, FPUL, LDS/STS and LDS.L/STS.L for FPSCR and FPUL, FRCHG, FSCHG, SZ=1 pair moves), the first arithmetic forms (FADD, FSUB, FMUL), the refusal policy, the fetch-only vector lane for the single-precision and FPUL/FPSCR transfer files, and one original compiled float guest that shows a computed pixel through installed and relocated SDK consumers. The diagnostic profile keeps refusing every float form.

Requirements owned: FPU-02, FPU-04, FVEC-01, GUEST-01. FADD/FSUB/FMUL are exercised as a tracer; FPU-01 and FPU-03 close in Phase 20. Not in scope: FDIV, FSQRT, FMAC, FLOAT, FTRC, FCMP, FABS, FNEG, FLDI, FLDS/FSTS (Phase 20), FD exception (Phase 20), double precision, FIPR/FTRV/FSCA/FSRRA, public API changes.

</domain>

<decisions>
## Implementation Decisions

Adopted under the standing recommendation authority in .planning/AUTONOMY.md, from .planning/research/V06-GAME-PLAN.md and its four specialist reports. No owner prompt was needed: none of these changes scope, authority, risk or cost.

### Float source and structure
- Write own C17 binary32 code in a new private unit src/db_fpu.c: pure functions on uint32_t, rounding mode passed in, no globals, no host float, host fma, host isnan or host rounding mode, no SoftFloat. Float state (fr[32], fpscr, fpul) lives in the private machine; the SH-4 wrapper (DN, NaN, PR/SZ/FR, stop-on-unsupported) is in db_cpu.c. — **Reversibility:** costly — a copied library would be the first third-party source file and needs the unresolved license decision.
- Fallback: a TinyEMU SoftFP (MIT) copy only if the tracer overruns one executor or the Core bound, and only after the owner's license decision. Otherwise stop and report.
- About 40 new decode rows must keep the decode table under the 255 one-byte index limit.

### Public API
- API revision stays 6. No FPSCR/FR snapshot fields, no new stop value, no header change. Guests report through RAM; private tests read float state through the private includes. If the tracer needs a public header change, a host float mode or a copied library, stop and report. — **Reversibility:** one-way — a public layout change breaks the revision contract.

### FPSCR policy and refusals
- Reset FPSCR is H'00040001 (round toward zero, DN=1); write mask H'003FFFFF. The profile does not pre-seed FPSCR; the guest sets what it needs.
- An FPSCR write (LDS, LDS.L) that would select PR=1, SZ=PR=1, RM=2 or 3, DN=0 or any enable bit ends as DB_STOP_UNSUPPORTED_OPCODE with the machine unchanged. FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS and every PR=1 form also stop. Reachable state therefore has PR=0, DN=1, Enable=0, RM in {0,1}.
- Cause and flag bits: bits written by LDS are kept; arithmetic does not set cause/flag; a test pins the stale-bit pattern. — **Reversibility:** costly — changes visible FPSCR reads.

### Evidence order (hard gate, before any Core edit)
- Write and self-test the Python exact-rational binary32 model first (RZ and RN, DN=1 flush, SH-4 NaN encoding), run the corpus census, compute hashes of the 41 single-precision and 8 FPUL/FPSCR transfer files (hash-only manifest), pre-write exclusion-ledger predictions, pin existing mutant lines, record the float probe opcode list.
- Then the riskiest assumption first: one float state change and one arithmetic form through the vector lane before breadth.
- Expected values are written before the code. The guest expectation comes from the independent Python model, never from the Core.

### Vector lane
- Extend the existing fetch-only lane: every float file hash-checked; a missing, altered or truncated file fails; no downloaded data committed; project hashes, names, counts and rules only. The forms this phase adds are compared with admitted vectors in the change that adds them. NaN and FD=1 results are excluded, not rewritten. Results are agreement with an emulator-generated subset, never hardware accuracy. The extra TestFloat/SoftFloat/QEMU fetch is deferred to Phase 20.

### Compiled float guest
- Original C guest, scene profile (pixels), built with the pinned GCC using -m4-single-only, -fno-math-errno, -ffreestanding, no libgcc, pinned -ffp-contract. Results (float bit patterns) are written to RAM at a documented address and read with db_read_memory; the guest sets round mode explicitly or the model computes under round toward zero. Phase 19 uses only add, subtract, multiply, moves and the tracer's needed forms; if the compiler emits other float forms the tracer is reshaped to avoid them, not widened. Install and relocated consumers follow the v0.2/v0.3 compiled-guest pattern.
- Toolchain flag change (cflags carries -m4-nofpu) uses a separate float guest block or per-guest override; a trial must show attestation treats it correctly. Do not run the toolchain bootstrap.

### Core size
- Stop rule: 3,150 total lines in src/ and include/ (total, not inserted lines); warn at 90% (2,835). Current total 2,294 (2,122 counted by wc on src/ and one include file path; measure with the project script). If Phase 19 exceeds one executor, ship moves, FD and add/sub/mul only and rescope.

### Decided autonomously
- [Tracer] Q: "Which profile hosts the tracer guest?" → Selected: "scene profile with results in RAM" — reversible, a program-profile variant can be added later.
- [Debt] Q: "When is the 16-finding review debt triaged?" → Selected: "Phase 21 per requirement QUAL-15; Phase 19 fixes only items in files it already changes" — reversible scheduling choice.
- [Checks] Q: "Check ordering" → Selected: "cheap source/hash/census checks before the vector lane, guest and native runs; native checks background only" — reversible local process.

### Claude's Discretion
Plan slicing, local names, test file layout and helper organization may follow existing patterns. Prefer small attributed code over a dependency. Keep trees flat.

</decisions>

<canonical_refs>
## Canonical References

**Downstream agents MUST read these before planning or implementing.**

- .planning/research/V06-GAME-PLAN.md — synthesis, recommendations, shift-left checks, adversarial pass.
- .planning/research/V06-FPU-SEMANTICS.md, V06-FLOAT-VERIFICATION.md, V06-FLOAT-IMPLEMENTATION.md, V06-GUEST-API-DELIVERY.md — specialist reports.
- .planning/research/NEXT5-DIFFERENTIAL-CPU.md — earlier vector corpus and differential evidence.
- .planning/ROADMAP.md §Phase 19 and its hard gate; .planning/REQUIREMENTS.md (FPU-02, FPU-04, FVEC-01, GUEST-01).
- .planning/AUTONOMY.md, AGENTS.md — authority, background-only native checks, rights rules.
- .planning/milestones/v0.5-phases/15-third-party-judge/15-CONTEXT.md and 16-first-outside-program/16-CONTEXT.md — vector lane and compiled guest patterns.
- docs/compiled-guest.md, tools/sh4-toolchain.json, tools/compiled_guest.py, tests/vector_judge.c, tests/test_vectors.py.

</canonical_refs>

<code_context>
## Existing Code Insights

### Reusable Assets
- src/db_cpu.c, src/dreamblast.c, src/db_internal.h: private machine and decode table; private tests include the sources.
- tests/vector_judge.c and tests/test_vectors.py: existing fetch-only hash-checked lane for integer vectors.
- tools/compiled_guest.py, tools/sh4-toolchain.json, tests/test_compiled_guest.py, tests/consumer: compiled guest recipe and installed/relocated consumers.
- tests/test_cpu.c, tools/check.py, tests/required-suites.json, tests/test_tier_contract.py: unit seam, canonical check and required-suite contract.

### Established Patterns
- Python stdlib tooling, C probes over public API, synthetic negative controls, hash-only manifests, gate by selected profile.

### Integration Points
- New decode rows and state in db_cpu.c/db_internal.h; new src/db_fpu.c in CMakeLists.txt; vector lane manifest for float files; a new float guest source, fixture and consumer check; required-suites update.

</code_context>

<specifics>
## Specific Ideas

- Pixel tile from a small fixed computation (for example scaled rotation of a few vertices) plus float bit patterns in RAM; a value that differs between RN and RZ so a rounding bug fails.
- A 1-ulp-wrong expected value and an unsupported FIPR guest as negative controls.

</specifics>

<deferred>
## Deferred Ideas

- TestFloat/SoftFloat/QEMU reference fetch (Phase 20); remaining forms and FD exception (Phase 20); public-domain float program hunt, debt triage and closeout (Phase 21).

</deferred>
