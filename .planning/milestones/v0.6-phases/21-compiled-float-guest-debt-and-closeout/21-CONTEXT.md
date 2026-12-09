# Phase 21: Compiled Float Guest, Debt and Closeout - Context

**Gathered:** 2026-12-05
**Status:** Ready for planning

<domain>
## Phase Boundary

GUEST-02, GUEST-03, QUAL-13, QUAL-14, QUAL-15, QUAL-16: widen the original compiled float guest to the full Phase 20 form set with controls it cannot pass by accident; record one time-boxed search for a public-domain float outside program; report the Core bound (2,767 of the 3,150 stop; API revision 6); triage the 16 deferred verification-tooling findings and cover or record unavailable the two untested Linux/throughput suites and a Linux portable run at HEAD; run exact-artifact qualification, independent review, verification, integration audit and local archive for v0.6.
Out of scope: new Core forms (PR=1, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, enable bits), Holly, disc, ELF, BIOS, hosted CI, native arm64 Linux, publication, physical hardware, any edit to tools/sh4-toolchain.json.

Sources: ROADMAP Phase 21, REQUIREMENTS, AUTONOMY.md, Phase 19 and 20 closure records, v0.5 audit and Phase 18/16/14 contexts, and three specialist reports (guest widening, debt and Linux, closeout and outside-program search) gathered 2026-12-05. Labels: [OBS] observed, [INF] inferred, [UNK] unknown.
</domain>

<decisions>
## Implementation Decisions

### Plan shape and gates
- Six plans in this order: (1) gate plan: Linux portable run at HEAD plus QUAL-15 triage and the cheap tool fixes, no Core edit before it finishes; (2) source freeze record: Core line count, API revision, public wording; (3) guest widening (GUEST-02); (4) GUEST-03 time-boxed record, independent of plan 3; (5) QUAL-14 tooling: tier names documented, cheap-first stages, cost table, float-guest block in full-tier evidence, the two suites required; (6) exact-artifact qualification and closeout. Any Core fix found anywhere returns to plan 1's rules: counts against 3,150, forces a vector-lane rerun and invalidates exact-artifact evidence. — **Reversibility:** reversible — plan files regenerate before execution.
- The Core is frozen after plan 2. A Core defect found later is a stop-and-report finding, not a quiet fix; a line-bound overrun means ship the admitted subset and rescope, which is an owner decision. — **Reversibility:** one-way — a post-freeze Core change invalidates the vector lane and exact-artifact evidence and the native lane rerun is the costliest.

### Compiled float guest (GUEST-02) [OBS from specialist compile probe with the pinned compiler]
- Keep the pinned flags `-m4-single-only -Os -fno-builtin -fno-math-errno -ffp-contract=off` and add explicit pins for rounding and fast-math behavior only after a compile probe shows the added flag changes nothing unexpected. Per-guest flag constant `FLOAT_FLAGS` is the pin; tools/sh4-toolchain.json is never edited. — **Reversibility:** costly — flags feed recipe hashes, the fixture, the manifest and admission.
- Every operand comes from `static const volatile` image data or runtime input so GCC cannot fold; FLDI0/FLDI1 are compared against volatile-loaded 0 and 1. The guest sets FPSCR explicitly with inline asm before each phase: main computation H'00040001 (round toward zero, DN=1) and a second phase under round-to-nearest H'00040000, with a compiler barrier at each change.
- Form coverage by construction: `+ - *`, `/`, `__builtin_sqrtf`, `(float)int`, `(int)float`, comparisons, unary minus, `__builtin_fabsf`, constants 0.0f and 1.0f, `__builtin_fmaf` for FMAC (the only reliable FMAC under contract=off), memcpy bit-casts or inline asm for FLDS and FSTS. The source scan that forbids `__builtin_`, `/`, `sqrt` and int/float casts is rewritten to the new allowed set; `double` stays forbidden because `-m4-single-only` silently makes it float.
- Proof that each form executes comes from the linked image: disassembly asserts all 15 forms appear, the image still has no `jsr`/`bsr`, no libgcc helper (`nm -u` empty), and the `LATER_FLOAT` refusal narrows to the genuinely refused set (FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, PR=1). Expected result words come from tools/float_model.py (exact-rational), never from Core output; operands are chosen so each rounding op differs between nearest and toward-zero. No NaN or denormal operands unless a documented open item is deliberately avoided.
- Controls (cheap first): 1-ulp wrong expected value, flipped tile colour, flag edit, source edit, constant-foldable-literal scan, missing-form disassembly assertion, FMAC-contraction mutant (a copy compiled with `-ffp-contract=fast` must fail identity), wrong-rounding (swap the FPSCR phase constant), round-to-nearest mutant, refused FIPR word, diagnostic-profile run, plus split-budget, reset and two-instance determinism reusing the Phase 20 pattern. The full contract=fast rebuild runs once in the verify step.
- Result-word layout and completion address stay as Phase 19 unless a consumer-visible reason forces a change; installed and relocated consumers carry independently hard-coded literals for the new result table. docs/compiled-guest.md text saying the guest uses only add, subtract and multiply is updated with the stale scene-profile unsupported string. — **Reversibility:** costly — result layout, completion address and consumer literals are a published contract once consumers exist.

### Debt and Linux (QUAL-15) [OBS: 16 findings are WR-01..10 and IN-01..06, all in tools, tests or docs]
- Fix the cheap Linux-tool, throughput and docs findings (WR-01, WR-02, WR-03, WR-05, WR-10, IN-03, IN-04, IN-05, the docs half of IN-06); accept with reasons WR-06, WR-07, IN-02; defer with an owner and a trigger WR-04 (stale 2,517 Core limit constant, to be updated to 3,150 if it blocks the HEAD run, otherwise carried), WR-08, WR-09 (need a new measured corpus run), IN-01. Every disposition is recorded in a phase disposition file.
- Add the two untested suites (linux portable and throughput) to tests/required-suites.json with a control for the Linux image-build path; the ledger pin is append-only and is updated in the same commit.
- Run the Linux portable route at HEAD through the existing container route, in the background, using the already-local ubuntu:24.04 image with no pull and no network at run time. If the recorded image is missing and a rebuild would need network, record the run as unavailable with its reason code and name the owner as next actor; do not widen the earlier network grant. A missing run keeps QUAL-15 open.
- Carry in from Phase 20 as test-only work: IN-01 (FD mutants for SPC pc-2, slot pending-branch clear, BL stop, fd_row clause, FFFD exclusion, plus FCMP/EQ, FDIV overflow and FMAC sticky), IN-04 (weak ssr check) and IN-05 (unbounded read in float_sweep --check). Run the Phase 20 validation and security audits early in this phase and fix the two stale SUMMARY file references. — **Reversibility:** reversible — test, tool and doc edits; the required-suites append is costly because tier contract, ledger pins and same-commit inventory pins read it.

### Public-domain outside program (GUEST-03)
- One time box: eight standard web searches plus the Phase 16 pattern check, already run on 2026-12-05; result recorded as "none found, search bounded and not exhaustive" with rejected candidates (a C++ template, an FPU-approximation header, two libraries, a KOS example, a GPL KOS demo, an ARM7 test) and why each fails the scope. Nothing is admitted without a quoted public-domain or permissive grant, a hash set committed before fetch, and a profile that runs it without Holly, KOS, BIOS or disc. Exceeding the time box is recorded, not extended. — **Reversibility:** reversible — a record only.

### Qualification and closeout (QUAL-13, QUAL-14, QUAL-16)
- QUAL-13 reports the total Core line count (2,767 now, warn 2,835, stop 3,150) and API revision 6 through the existing core_bound suite and at the freeze and final qualification.
- QUAL-14: keep the tier names in code (`portable`, `full`) and the JSON key `local_toolchain`, documenting the mapping rather than renaming; add cheap-first stage ordering and a per-tier cost table to the check output, a float-guest observation block (controls ledger, artifact-unchanged check) to the full-tier evidence, and a delivery-wait cost field recorded only when measured.
- QUAL-16 order: after the freeze run clean-clone portable, then Release and sanitizer serially, the vector lane and float guest on the same final artifact, existing guests, then the native paced lane last, in the background only, copying its records immediately; then independent review, phase verification, security, integration audit, local archive and local annotated tag, public-docs scrub (no requirement, decision or planning identifiers in public files), recorded costs and a statement of what remains unqualified. No release or publication. — **Reversibility:** one-way for the freeze and the local tag; the rest is documentation.

### Decided autonomously
- [Plans] Q: "How is the Linux image network question handled?" → Selected: "Use the local ubuntu:24.04 image with no pull; record unavailable with a reason if a rebuild would need network" — a run choice, undone by re-running.
- [Tooling] Q: "Rename the local_toolchain/full tier names?" → Selected: "Document the mapping, no rename" — a rename would touch check.py, verification.py, the CMake cache and the tier contract test.
- [Tests] Q: "Where do new controls and fixtures live?" → Selected: "New files and appended ledger entries following the Phase 19 and 20 patterns" — files are renamable with one inventory edit.
- [Docs] Q: "Where is the evidence documented?" → Selected: "A float guest and qualification section in docs/verification.md plus docs/compiled-guest.md and README limit strings" — prose is editable.
- [Delivery] Q: "How are agents sequenced?" → Selected: "One executor at a time, sequential waves, branch continued, native and container runs in the background" — execution policy.

### Research addenda (2026-12-05, from 21-RESEARCH.md; decided autonomously unless noted)
- [Research] Q: "Scene-profile unsupported string: docs-only or Core edit?" -> Selected: "Docs-only; the freeze carries zero Core change" - a Core edit would invalidate the vector lane and every later artifact (costly if reversed later).
- [Research] Q: "How many forms must the guest cover?" -> Selected: "16: the 13 Phase 20 forms plus FADD, FSUB and FMUL; the coverage assertion checks these 16" - a constant in one table.
- [Research] Q: "Plan breakdown?" -> Selected: "Seven bounded sequential plans: 21-01 gate (Linux run, tool fixes, disposition, Phase 20 audits), 21-02 Phase 20 carry-ins plus freeze record, 21-03 guest with literals first, 21-04 guest controls and docs, 21-05 outside-program record, 21-06 tooling and the two suites, 21-07 qualification and closeout evidence" - plan files regenerate before execution.
- [Research] Q: "Linux run details?" -> Selected: "Retarget the PREFLIGHT constant first; copy image.json into a new scratch so nothing is pulled; run in the background at a committed 40-hex ref; a second run on the final ref covers the two new suites and is taken if cheap" - run choices; no network.
- [Research] Q: "Finding ids?" -> Selected: "The disposition file keys findings as P18- and P20- to avoid collisions" - naming.
- [Research] Q: "tools/gcc_torture.py?" -> Selected: "Not edited: it is a hash-pinned corpus input, so WR-06, WR-07 and its part of IN-04 stay accepted or deferred" - editing drifts the pinned corpus identity.
- [Research] Q: "Guest constraints?" -> Selected: "scene_words() also reads the breadth pins; LATER_FLOAT keeps the six refused words and the old 0xF005/0xF03D controls are replaced; compare results are stored branch-free (FCMP then MOVT); FSTS comes from inline asm; no FPSCR readback after arithmetic; a register barrier on the FPSCR write is probed first; the refused-profile control adds a probe image whose first word is a float form" - guest internals.
- [Research] Q: "Cheap-first mechanism?" -> Selected: "Decided by a probe in plan 21-06 between two ctest invocations and the COST property" - tooling.

### Claude's Discretion
Exact wording of pins, operand values, plan-internal task splitting and cost-table layout are at Claude's discretion within the rules above.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- tools/float_guest.py with recipe, admission and `unsupported_image` refusal; tests/consumer/float.c installed and relocated consumer; tools/float_model.py exact-rational model with all Phase 20 operations; tests/mutation_lane.py shared lane helper; the Phase 20 determinism group and source scan; tools/linux_portable.py and tools/throughput.py; tools/check.py with tier option.

### Established Patterns
- Literals and controls before code with recorded red runs; hash-pinned recipe inputs regenerated together; append-only ledger pin in tools/verification.py; tier arrays in tests/required-suites.json; background-only native checks; serial Release and sanitizer runs.

### Integration Points
- RECIPES and SOURCES hash sets, fixture compiled_float.json, CMake registrations for the float guest suites, tests/test_package.py using `float_guest.admit`, docs/compiled-guest.md, scripts/check.sh.

</code_context>

<specifics>
## Specific Ideas

Round-toward-zero main phase with a nearest phase, constants only from volatile image data, disassembly-proven form coverage, and a contract=fast mutant that must fail identity.

</specifics>

<deferred>
## Deferred Ideas

- Deeper public-domain program hunt beyond the time box (owner decision).
- WR-08 and WR-09 GCC-corpus classification fixes (need a new measured corpus run).
- Hosted CI, native arm64 Linux, double precision, FIPR/FTRV/FSCA/FSRRA, Holly (v0.7 candidate).

</deferred>
