# Phase 21: Compiled Float Guest, Debt and Closeout - Research

**Researched:** 2026-12-05
**Domain:** Verification tooling and one original compiled SH-4 single-precision guest (portable C Core, Python tools, pinned sh-elf GCC 16.2.0), local qualification and milestone closeout
**Confidence:** HIGH for repo mechanics (files read this session), MEDIUM for time and risk estimates

Labels: [OBS] observed this session (file and line, or a command run), [INF] inferred, [UNK] unknown. Provenance tags follow the agent rules: `[VERIFIED: path:lines]` only where the file was opened this session and the value is quoted; `[ASSUMED]` otherwise. No external package is installed or recommended, so the Package Legitimacy Audit is "none".

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions

#### Plan shape and gates
- Six plans in this order: (1) gate plan: Linux portable run at HEAD plus QUAL-15 triage and the cheap tool fixes, no Core edit before it finishes; (2) source freeze record: Core line count, API revision, public wording; (3) guest widening (GUEST-02); (4) GUEST-03 time-boxed record, independent of plan 3; (5) QUAL-14 tooling: tier names documented, cheap-first stages, cost table, float-guest block in full-tier evidence, the two suites required; (6) exact-artifact qualification and closeout. Any Core fix found anywhere returns to plan 1's rules: counts against 3,150, forces a vector-lane rerun and invalidates exact-artifact evidence. — **Reversibility:** reversible — plan files regenerate before execution.
- The Core is frozen after plan 2. A Core defect found later is a stop-and-report finding, not a quiet fix; a line-bound overrun means ship the admitted subset and rescope, which is an owner decision. — **Reversibility:** one-way — a post-freeze Core change invalidates the vector lane and exact-artifact evidence and the native lane rerun is the costliest.

#### Compiled float guest (GUEST-02) [OBS from specialist compile probe with the pinned compiler]
- Keep the pinned flags `-m4-single-only -Os -fno-builtin -fno-math-errno -ffp-contract=off` and add explicit pins for rounding and fast-math behavior only after a compile probe shows the added flag changes nothing unexpected. Per-guest flag constant `FLOAT_FLAGS` is the pin; tools/sh4-toolchain.json is never edited. — **Reversibility:** costly — flags feed recipe hashes, the fixture, the manifest and admission.
- Every operand comes from `static const volatile` image data or runtime input so GCC cannot fold; FLDI0/FLDI1 are compared against volatile-loaded 0 and 1. The guest sets FPSCR explicitly with inline asm before each phase: main computation H'00040001 (round toward zero, DN=1) and a second phase under round-to-nearest H'00040000, with a compiler barrier at each change.
- Form coverage by construction: `+ - *`, `/`, `__builtin_sqrtf`, `(float)int`, `(int)float`, comparisons, unary minus, `__builtin_fabsf`, constants 0.0f and 1.0f, `__builtin_fmaf` for FMAC (the only reliable FMAC under contract=off), memcpy bit-casts or inline asm for FLDS and FSTS. The source scan that forbids `__builtin_`, `/`, `sqrt` and int/float casts is rewritten to the new allowed set; `double` stays forbidden because `-m4-single-only` silently makes it float.
- Proof that each form executes comes from the linked image: disassembly asserts all 15 forms appear, the image still has no `jsr`/`bsr`, no libgcc helper (`nm -u` empty), and the `LATER_FLOAT` refusal narrows to the genuinely refused set (FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, PR=1). Expected result words come from tools/float_model.py (exact-rational), never from Core output; operands are chosen so each rounding op differs between nearest and toward-zero. No NaN or denormal operands unless a documented open item is deliberately avoided.
- Controls (cheap first): 1-ulp wrong expected value, flipped tile colour, flag edit, source edit, constant-foldable-literal scan, missing-form disassembly assertion, FMAC-contraction mutant (a copy compiled with `-ffp-contract=fast` must fail identity), wrong-rounding (swap the FPSCR phase constant), round-to-nearest mutant, refused FIPR word, diagnostic-profile run, plus split-budget, reset and two-instance determinism reusing the Phase 20 pattern. The full contract=fast rebuild runs once in the verify step.
- Result-word layout and completion address stay as Phase 19 unless a consumer-visible reason forces a change; installed and relocated consumers carry independently hard-coded literals for the new result table. docs/compiled-guest.md text saying the guest uses only add, subtract and multiply is updated with the stale scene-profile unsupported string. — **Reversibility:** costly — result layout, completion address and consumer literals are a published contract once consumers exist.

#### Debt and Linux (QUAL-15) [OBS: 16 findings are WR-01..10 and IN-01..06, all in tools, tests or docs]
- Fix the cheap Linux-tool, throughput and docs findings (WR-01, WR-02, WR-03, WR-05, WR-10, IN-03, IN-04, IN-05, the docs half of IN-06); accept with reasons WR-06, WR-07, IN-02; defer with an owner and a trigger WR-04 (stale 2,517 Core limit constant, to be updated to 3,150 if it blocks the HEAD run, otherwise carried), WR-08, WR-09 (need a new measured corpus run), IN-01. Every disposition is recorded in a phase disposition file.
- Add the two untested suites (linux portable and throughput) to tests/required-suites.json with a control for the Linux image-build path; the ledger pin is append-only and is updated in the same commit.
- Run the Linux portable route at HEAD through the existing container route, in the background, using the already-local ubuntu:24.04 image with no pull and no network at run time. If the recorded image is missing and a rebuild would need network, record the run as unavailable with its reason code and name the owner as next actor; do not widen the earlier network grant. A missing run keeps QUAL-15 open.
- Carry in from Phase 20 as test-only work: IN-01 (FD mutants for SPC pc-2, slot pending-branch clear, BL stop, fd_row clause, FFFD exclusion, plus FCMP/EQ, FDIV overflow and FMAC sticky), IN-04 (weak ssr check) and IN-05 (unbounded read in float_sweep --check). Run the Phase 20 validation and security audits early in this phase and fix the two stale SUMMARY file references. — **Reversibility:** reversible — test, tool and doc edits; the required-suites append is costly because tier contract, ledger pins and same-commit inventory pins read it.

#### Public-domain outside program (GUEST-03)
- One time box: eight standard web searches plus the Phase 16 pattern check, already run on 2026-12-05; result recorded as "none found, search bounded and not exhaustive" with rejected candidates (a C++ template, an FPU-approximation header, two libraries, a KOS example, a GPL KOS demo, an ARM7 test) and why each fails the scope. Nothing is admitted without a quoted public-domain or permissive grant, a hash set committed before fetch, and a profile that runs it without Holly, KOS, BIOS or disc. Exceeding the time box is recorded, not extended. — **Reversibility:** reversible — a record only.

#### Qualification and closeout (QUAL-13, QUAL-14, QUAL-16)
- QUAL-13 reports the total Core line count (2,767 now, warn 2,835, stop 3,150) and API revision 6 through the existing core_bound suite and at the freeze and final qualification.
- QUAL-14: keep the tier names in code (`portable`, `full`) and the JSON key `local_toolchain`, documenting the mapping rather than renaming; add cheap-first stage ordering and a per-tier cost table to the check output, a float-guest observation block (controls ledger, artifact-unchanged check) to the full-tier evidence, and a delivery-wait cost field recorded only when measured.
- QUAL-16 order: after the freeze run clean-clone portable, then Release and sanitizer serially, the vector lane and float guest on the same final artifact, existing guests, then the native paced lane last, in the background only, copying its records immediately; then independent review, phase verification, security, integration audit, local archive and local annotated tag, public-docs scrub (no requirement, decision or planning identifiers in public files), recorded costs and a statement of what remains unqualified. No release or publication. — **Reversibility:** one-way for the freeze and the local tag; the rest is documentation.

#### Decided autonomously
- [Plans] Q: "How is the Linux image network question handled?" → Selected: "Use the local ubuntu:24.04 image with no pull; record unavailable with a reason if a rebuild would need network" — a run choice, undone by re-running.
- [Tooling] Q: "Rename the local_toolchain/full tier names?" → Selected: "Document the mapping, no rename" — a rename would touch check.py, verification.py, the CMake cache and the tier contract test.
- [Tests] Q: "Where do new controls and fixtures live?" → Selected: "New files and appended ledger entries following the Phase 19 and 20 patterns" — files are renamable with one inventory edit.
- [Docs] Q: "Where is the evidence documented?" → Selected: "A float guest and qualification section in docs/verification.md plus docs/compiled-guest.md and README limit strings" — prose is editable.
- [Delivery] Q: "How are agents sequenced?" → Selected: "One executor at a time, sequential waves, branch continued, native and container runs in the background" — execution policy.

### Claude's Discretion
Exact wording of pins, operand values, plan-internal task splitting and cost-table layout are at Claude's discretion within the rules above.

### Deferred Ideas (OUT OF SCOPE)
- Deeper public-domain program hunt beyond the time box (owner decision).
- WR-08 and WR-09 GCC-corpus classification fixes (need a new measured corpus run).
- Hosted CI, native arm64 Linux, double precision, FIPR/FTRV/FSCA/FSRRA, Holly (v0.7 candidate).

Out of scope (domain section): new Core forms (PR=1, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, enable bits), Holly, disc, ELF, BIOS, hosted CI, native arm64 Linux, publication, physical hardware, any edit to tools/sh4-toolchain.json.
</user_constraints>

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|------------------|
| GUEST-02 | Widened guest holds across split budgets, reset, two instances; wrong-expected, wrong-rounding, refused-profile controls fail; folding and contraction cannot pass it wrongly | Guest mechanics (section "Guest widening"), compile probes, consumer control patterns from tests/consumer/outside.c, contraction mutant probe |
| GUEST-03 | Bounded public-domain outside-program search recorded | Record-only plan; nothing in the repo to read except Phase 16 pattern |
| QUAL-13 | Core within 3,150, measured and reported; API revision 6 | tests/test_core_bound.py stage table, tools/linux_portable.py `tracked_core_lines`, live total 2,767 |
| QUAL-14 | Float tests in portable tier, corpus lane and guest in local tier, cheap first, costs recorded | tests/required-suites.json partition already holds; tools/check.py has stage seconds only; JUnit has per-suite time |
| QUAL-15 | 16 findings triaged; two suites covered; one Linux portable run at HEAD | 18-REVIEW.md findings re-checked at HEAD, docker image present, preflight passes |
| QUAL-16 | Exact-artifact qualification, review, verification, audit, archive | Phase 18 sequence and commands, qualify_paced.py, check_paced_host.py |
</phase_requirements>

## Summary

The phase is mostly mechanical and the mechanics are well pinned. The widened guest is feasible with the pinned compiler: a prototype in scratch with all sixteen single-precision forms compiled in 0.04 s, links with no undefined symbol and no `jsr`/`bsr`, and emitted FLDS, FLDI0, FLDI1, FCMP/EQ, FCMP/GT, FMAC, FLOAT, FTRC, FNEG, FABS, FSQRT, FDIV, FADD, FSUB, FMUL. FSTS was not emitted by GCC and needs inline asm. [OBS: probe in the session scratch directory, not committed.] Three things in the plan as written will not work as stated and need a decision or a correction before planning: (1) `scene_words()` in tools/float_guest.py only unions the Phase 19 pinned rows, so every Phase 20 form is reported as "not decoded in the scene profile" until it also reads float_breadth_pins.json; (2) adding `-fno-fast-math` breaks the build (it resets `-fno-math-errno`, `sqrtf` becomes a libm call), while `-frounding-math` leaves the probe image byte-identical; (3) the form count is sixteen, not fifteen (CONTEXT says 15; the Core's thirteen added forms plus FADD, FSUB, FMUL).

The Linux route is in better shape than CONTEXT assumes: `CORE_LIMIT` is already 3150 (line 35), preflight passes read-only at HEAD (Core 2,767 lines, 222 retained vector files), Docker is running, `ubuntu:24.04` and the recorded task image `dreamblast-phase18-portable` (ID prefix 77aa10b83dc0, equal to image.json) are local, and the Dockerfile hash equals the recorded `dockerfile_sha256`. One real blocker: `PREFLIGHT` points at a path inside the archived Phase 18 directory name under `.planning/phases/`, which no longer exists, so a run would re-create a stale phase directory. Retarget it before the run.

Three CONTEXT assumptions to correct: `tools/gcc_torture.py` is a hash-pinned input in tests/fixtures/sh4/gcc_torture_outcomes.json (line 65021), so IN-04's dead-code removal in that file and WR-06/WR-07 are not cheap; "IN-01/IN-04/IN-05" names collide between Phase 18's review (tooling) and Phase 20's review (float tests); and the two Phase 20 SUMMARY "missing files" are false positives of a backtick heuristic, fixable by rewording.

**Primary recommendation:** Keep the six-plan order but split plan 3 into 3a (guest, literals, admission) and 3b (determinism, diagnostic and mutant controls, docs), and move the Phase 20 carry-ins (IN-01/04/05) into plan 2 ahead of the freeze record. Fix the cheap tooling findings only in files that are not hash-pinned inputs of a frozen manifest. Keep the Core untouched; the stale scene unsupported string is a docs statement, not a Core edit.

## Architectural Responsibility Map

| Capability | Primary Tier | Secondary Tier | Rationale |
|------------|-------------|----------------|-----------|
| Float semantics and rounding | Core (src/db_fpu.c, db_cpu.c) | Model (tools/float_model.py, independent) | Frozen after plan 2; expected values never come from the Core |
| Guest image build and admission | Python tool (tools/float_guest.py) | Pinned sh-elf toolchain (build-phase9) | Recipe hashes, flags, scene decode check |
| Guest-level oracle and determinism | Public-API consumer C (tests/consumer/float.c) | Installed and relocated package journeys (tests/test_package.py) | Independent hard-coded literals; no Core internals |
| Control orchestration | tools/float_guest.py `verify` | float-controls.json record | Reads the consumers' exit codes and stderr reasons |
| Tier policy, cost and evidence | tools/check.py, tools/verification.py | tests/required-suites.json, required-controls.json | Same-commit pins |
| Linux portable route | tools/linux_portable.py (host) | Docker image, container script | Offline, network none |
| Native paced lane | tools/check_paced_host.py, qualify_paced.py | macOS host (background) | Last in order; copy records immediately |

## Standard Stack

No new dependency. Everything is stdlib Python 3, portable C17, CMake, the pinned `sh-elf-gcc` 16.2.0 under build-phase9, and the local Docker daemon.

### Core
| Component | Version | Purpose | Why Standard |
|-----------|---------|---------|--------------|
| sh-elf-gcc / binutils | GCC 16.2.0, Binutils 2.47 [VERIFIED: tools/sh4-toolchain.json "version": "16.2.0", "version": "2.47"] | Build the guest | Locked, never edited this phase |
| tools/float_model.py | in repo | Exact-rational expected values | Independent of the Core |
| tests/mutation_lane.py | in repo | Textual mutants of the Core copy | Phase 20 lane, 21 mutants |
| Docker (daemon running) | not versioned here [UNK] | Linux portable route | Existing tools/linux_portable.py |

### Alternatives Considered
| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| Adding `-fno-fast-math` | Nothing (default already off) | It resets `-fno-math-errno` and forces a `sqrtf` call [OBS probe] |
| Two ctest invocations for cheap-first | Rely on registration order | See QUAL-14 section; order is not a CTest guarantee |

**Installation:** none. **Version verification:** compiler present at build-phase9/prefix/bin (only build-phase9 has `prefix/bin`) [OBS: `ls -d build-phase*/prefix/bin`]. The guest manifest records `build_seconds` 0.10 [OBS: build-phase19/guest/manifest.json]; a rebuild is well under a second plus tool-identity reads.

## Package Legitimacy Audit

No external packages are installed or recommended. **Packages removed due to [SLOP] verdict:** none. **Packages flagged [SUS]:** none.

## Architecture Patterns

### System Architecture Diagram

```
 model (exact rational) --derives--> literals file (float_literals.json) --pins--> fixture oracle
        |                                                                          |
        | expected words, colours                                                  | image sha, source sha, flags
        v                                                                          v
 consumer float.c (hard-coded literals) <--- admitted guest.bin <--- build (FLOAT_FLAGS, sh-elf-gcc) --- scene decode check
        |   (installed + relocated)                                     ^                (check_image: no jsr/bsr, nm -u empty,
        |                                                               |                 forms present, refused set absent)
        +-- modes: positive | wrong-ulp | wrong-rounding | split | reset | two-instance | diagnostic
        +-- separately built images: FIPR word swap | -ffp-contract=fast copy | nearest-phase copy
        v
 float_guest verify -> exit code + first stderr word per control -> float-controls.json -> check.py float block
```

### Recommended Project Structure
No new directories. Edits land in: tools/float_guest.py, tests/fixtures/sh4/compiled_float.{c,json}, tests/fixtures/sh4/float_literals.json, tests/consumer/float.c, tests/test_float_guest.py, tests/test_package.py (float part), docs/compiled-guest.md, docs/verification.md.

### Pattern 1: Controls cheap first, literals before code
Write the expected literals and the consumer first, record a red run, then change the guest (project convention [CITED: 21-CONTEXT.md Established Patterns]).

### Anti-Patterns to Avoid
- **Reading FPSCR back after arithmetic.** The Core never sets cause or flag bits (documented known deviation, CAUSE-CLEAR) [CITED: docs/verification.md "Arithmetic never sets or clears the cause and flag bits"]. A consumer literal for FPSCR after a FADD would pin that deviation as expected behaviour. Read FPSCR back at most immediately after `lds`, before any arithmetic, or not at all.
- **Letting GCC move a float op across the FPSCR `asm volatile`.** A `memory` clobber orders memory accesses, not register-only FP operations; a FADD between two volatile loads can be scheduled either side of the `lds`. Make the operands depend on the asm (for example pass each loaded value through `__asm__ volatile("" : "+f"(x))` after the `lds`) or keep load, op and store inside one expression the scheduler cannot split. The existing six-result guest works by observation only (the nearest and zero results differ by design, so a mis-schedule would fail the consumer). [INF: the "+f" constraint on sh is untested here; probe it first.]
- **Branchy comparison results.** The probe's `(z==0.0f)?one:0.0f` produced BT/S (0x8de6) and a displacement MOV.L (0x5211), neither decoded by the scene profile [OBS: check against `scene_words()`]. Store comparison results branch-free, for example `WORD(x) = (u32)(a < b)` (FCMP then MOVT) and re-check admission.

## Q1. Guest widening mechanics

### Hash-pinned inputs and what must regenerate together
[OBS: tools/float_guest.py, tests/fixtures/sh4/compiled_float.json, tests/test_float_guest.py read this session]

| Input | Where pinned | Regenerate when |
|-------|--------------|-----------------|
| tests/fixtures/sh4/compiled_float.c, .ld, tests/consumer/float.c | fixture `source_sha256` (3 hashes), tuple `SOURCES` in float_guest.py | any edit of those files |
| image bytes, `image.sha256`, `load`, `entry`, `bss_*` | fixture `image` | any change of source, flags or compiler |
| `oracle` (rounding phases, FPSCR values, tiles, results table, completion, `max_retired`) | fixture must equal `json.loads(literals_text())['oracle']` (fixture() check) | any change of operands, result table, tile table or constants in float_guest.py |
| float_literals.json | `float_guest.py literals` writes it; `provenance` group asserts text equality | same as above |
| `FLOAT_FLAGS` | fixture `flags`, manifest `flags`, recipe hash | any flag change |
| RECIPES: tools/float_guest.py, paced_guest.py, compiled_artifact.py, compiled_guest.py, sh4-toolchain.json | manifest `recipes` (admit refuses a mismatch) | any edit of float_guest.py (it is itself a recipe) means rebuild the manifest |
| consumer literals (RESULTS, TILES, RESULT_COUNT, BOUND, rounding alternative) | independent C literals; `test_float_guest.py::consumer_literals` parses them by regex | change both in the same commit; the parser must follow any structural change |
| `OBSERVATIONS` list | float_guest.py `validate_report`, consumer JSON line, tests/test_package.py | adding observations (for example `forms`, `determinism`) |
| `CONTROLS` tuple and the printed `controls=N/6` | float_guest.py `verify`; ledger lines `CONTROL float <lane>-<mode> reason=... exit=...` and `PASS: float_guest_contract ... controls=6/6` | every added control changes ledger lines and the pin |
| ledger | tests/required-controls.json (423 entries) and `LEDGER_PINS` last element `('e8a299cf...', 423, ...)` [VERIFIED: tools/verification.py:462-465] | append a new pin element in the same commit |

Scratch directory name `build-phase19` is fixed in `SCRATCH` and in CMake `DREAMBLAST_FLOAT_MANIFEST` (CMakeLists.txt:79) [OBS]; keep it.

### Invariants and what must change
Invariant by CONTEXT: result base and completion address. [VERIFIED: tools/float_guest.py:56-59] quote: `COMPLETION = 0x8c030000`, `COMPLETION_VALUE = 0xc0170001`, `RESULT_BASE = 0x8c030010`; LOAD `0x8c010000`, BSS `0x8c020000`, `FRAME_BASE = 0xa5000000`, `ROW_PIXELS = 320`, `TILE = 16`, `FPSCR_NEAREST = 0x00040000`, `FPSCR_ZERO = 0x00040001`.
Keep the first six result words at 0x8c030010..0x8c030024 in the existing order (nearest add, sub, mul, then toward-zero add, sub, mul) and append new words after 0x8c030028. Consumer `RESULT_COUNT 6U` grows; `read stored[RESULT_COUNT*4U]` is the only size dependency.
Must change: guest source operands table (`operands[4]` is parsed by `source_operands()` and by the provenance test), `build_literals()`, `RESULT_NAMES`, `OBSERVATIONS`, `CONTROLS`, `LATER_FLOAT`, the forbidden-source scan in tests/test_float_guest.py (`FORBIDDEN_SOURCE` forbids `/`, `sqrt`, casts, `__builtin_`, `memcpy`, so the new allowed set must be explicit and `double` stays forbidden), docs/compiled-guest.md lines 373-410.
`RETIRED_BOUND = 16384` is "static count doubled to a power of two"; the 4-tile loops dominate, so it probably still holds. Re-derive it from the new listing [INF] and keep consumer `BOUND`, fixture `max_retired` and float_guest.py equal.

### Admission and report checks (what exists)
- `fixture()` checks: schema, id, profile `dreamcast-direct-load-scene`, rights, source hashes, flags equal `FLOAT_FLAGS`, image bounds and sha, oracle equals model literals.
- `admit()` checks: manifest keys, symbols, recipes and tool identity, flags, artifact hashes, then `check_image` = reachable words call-free and sleep-free, no later-float form, every word in `scene_words()`.
- `build_stage()` additionally refuses `nm -u` output and wrong link symbols.
- `validate_report()` checks schema 1, status passed, `image_bytes`, `core_identity`, `observations == OBSERVATIONS`, `0 < retired <= RETIRED_BOUND`.

### Corrections the planner must carry
1. **`scene_words()` must union the Phase 20 rows.** [VERIFIED: tools/float_guest.py:158-176] it skips every `DB_OP_FPU` row and adds only `pinned_float_words()`, which reads float_pins.json. A prototype with all forms reported these as not decoded: `0xf004 0xf01d 0xf105 0xf19d 0xf21e 0xf22d 0xf24d 0xf25d 0xf28d 0xf33d 0xf48d 0xf56d 0xf624 0xf753` (FCMP/EQ, FLDS, FCMP/GT, FLDI1, FMAC, FLOAT, FNEG, FABS, FLDI0, FTRC, FSQRT, FDIV). Fix: also read tests/fixtures/sh4/float_breadth_pins.json (keys `schema, baseline, batches, rows, words`; rows carry `mask`, `match`) through the same `vectors.decode_row_words`. Keep a control that a refused word (FIPR 0xF1ED) is still rejected.
2. **`LATER_FLOAT` narrows to six refused forms.** Keep (mask, match): FSRRA `(0xF0FF, 0xF07D)`, FSCA `(0xF1FF, 0xF0FD)`, FIPR `(0xF0FF, 0xF0ED)`, FTRV `(0xF3FF, 0xF1FD)`, FCNVSD `(0xF0FF, 0xF0AD)`, FCNVDS `(0xF0FF, 0xF0BD)` (taken from the existing tuple at float_guest.py:68-71). Delete the other eleven. The provenance controls `later float compare 0xF005` and `later float truncate 0xF03D` must be replaced (those words are now legal); use FIPR 0xF1ED, FSRRA 0xF07D, FTRV 0xF1FD.
3. **Form count is 16.** FADD, FSUB, FMUL, FDIV, FCMP/EQ, FCMP/GT, FMAC, FSTS, FLDS, FLOAT, FTRC, FNEG, FABS, FSQRT, FLDI0, FLDI1 [VERIFIED: docs/verification.md:884-885 "thirteen further forms: FDIV, FSQRT, FMAC, FLOAT, FTRC, FCMP/EQ, FCMP/GT, FABS, FNEG, FLDI0, FLDI1, FLDS and FSTS" plus add, subtract, multiply]. The disassembly-coverage assertion should check the 16 `(mask, match)` rows by word, not by mnemonic text, and also keep `FMOV.S` forms and `LDS FPSCR`.
4. **Flags.** `-frounding-math` alone produced a byte-identical image on the prototype (sha 863f39c1... both) [OBS]; `-fno-unsafe-math-optimizations`, `-fno-associative-math`, `-fno-finite-math-only`, `-fsignaling-nans` likewise. `-fno-fast-math` failed to link (`undefined reference to sqrtf`). Recommendation: add `-frounding-math` only if the final image is unchanged or its change is understood; never add `-fno-fast-math`. Because flags feed the fixture, manifest and recipe hash, decide this in the first task of plan 3a. Note the existing flag list already has `-ffp-contract=off` and `-fno-math-errno` [VERIFIED: tools/float_guest.py:50-52] `FLOAT_FLAGS = ['-std=c17', '-m4-single-only', '-ml', '-ffreestanding', '-fno-builtin', '-fno-math-errno', '-ffp-contract=off', ...'-Os']`.
5. **FSTS needs inline asm** (`fsts fpul,%0`); GCC emitted FLDS via `__builtin_memcpy` but never FSTS. FTRC/FLOAT use FPUL via `sts`/`lds` which are already in the pinned float rows (LDS/STS FPUL are in the scene set).
6. **Operand choice.** float_guest.py says operands were "chosen by a search over the model" but the search code is not in the repo; the new search must be a deterministic function (kept in float_guest.py, a recipe file) that asserts: nearest and toward-zero results differ for every rounding-sensitive form (FADD, FSUB, FMUL, FDIV, FSQRT of a non-square, FMAC, FLOAT of an integer above 2^24 such as 0x01000003 [INF: ties differently under the two modes; confirm with the model]), no denormal or NaN operand or result, all three flush variants (`'after'`, `'before'`, `'grid'`) agree (model default `flush='after'`; the Core literals use the grid reading, see 20 notes), and the FTRC input stays inside int32 range. Model entry points [VERIFIED: tools/float_model.py:135-300]: `add, sub, mul, div, sqrt(a, mode), fmac(a0, am, an, mode), from_int(bits, mode), ftrc(bits), fneg, fabs, fcmp_eq, fcmp_gt` with `mode` 0 nearest, 1 toward zero.
7. **FMAC contraction canary.** Add one `p*q + r` expression to the main source with operands where fused and unfused results differ; expected value is `model.add(model.mul(p,q), r)` (two roundings). Probe: `a*b+c` compiles with 0 `fmac` under `-ffp-contract=off` and 1 `fmac` under `-ffp-contract=fast` [OBS]. The mutant is "same source, flag replaced"; compile it into the controls directory (never into build-phase19/guest), run it through both consumers, expect exit 77 `semantic_mismatch`. A compile is about 0.04 s.
8. **Refused-profile (diagnostic) control.** [VERIFIED: include/dreamblast/dreamblast.h:11-12] `#define DB_RAM_BASE UINT32_C(0x8c010000)` and `#define DB_RAM_SIZE UINT32_C(256)` for the diagnostic profile, and [VERIFIED: src/dreamblast.c:325-331] `db_load` returns `DB_INVALID_ARGUMENT` when `length > image_capacity(machine)` or the span leaves RAM. So the admitted image (368+ bytes) cannot be loaded into the diagnostic profile at all: that is the cheapest profile-refusal control (expect `DB_INVALID_ARGUMENT`; stderr reason e.g. `profile_refused`). It does not prove float refusal. For that, add a consumer mode that loads a tiny (<=256 byte) probe image whose first word is a float form (for example FADD 0xF000) into the diagnostic profile and expects `DB_STOP_UNSUPPORTED_OPCODE` with 0 retired, while the same word executes in the scene profile. [INF: the second part is a design suggestion; Phase 19/20 Core suites already cover diagnostic refusal at instruction level.] Allocate distinct exit codes and stderr first words and add them to `CONTROLS` and the ledger.
9. **Reuse of Phase 20 machinery.** The Phase 20 determinism group lives in the C literals suite (tests/test_float_literals.c `run_determinism`, line 1312 on) and operates on internal state; it cannot run a guest. tests/mutation_lane.py judges textual Core mutants through that suite only. What transfers is the pattern: [VERIFIED: tests/consumer/outside.c:152-186] `split_sweep` (reset, load, run `split`, then the rest; compare with a baseline including `db_inspect` state and bytes) and `interleave` (two machines advanced in 17- and 5-instruction slices; compare). Port both to tests/consumer/float.c as modes using only the public API (`db_create, db_load, db_reset, db_run, db_inspect, db_read_memory, db_copy_framebuffer`, all declared in dreamblast.h:116-142). Compare: db_snapshot fields, the result region 0x8c030000.., and the full 320x240 frame. There is no public FPSCR/FR snapshot (API revision 6) [VERIFIED: include/dreamblast/dreamblast.h:36 `#define DB_API_REVISION UINT32_C(6)`]; guest-visible float state is observed only through RAM.
10. **Docs.** docs/compiled-guest.md 373-410 says "uses only add, subtract and multiply" and "368-byte flat image" and names two wrong-result controls; update all three. The scene-profile unsupported string is [VERIFIED: src/dreamblast.c:250] `profile.unsupported = "retail-reset,full-exceptions,cycles,FPU,MMU,..."`, and docs/verification.md:995-997 already states it "still names the FPU because those areas remain unsupported". Recommended: leave the Core string and state the limit in docs (a string edit is a Core change that lands before the freeze but touches tests that read it: tests/test_api.c:46 `strstr(p.unsupported, "FPU")`; the scene string is not asserted verbatim anywhere I found). See Open Question 1.

### Rebuild and run cost
Compile 0.04 s, whole build 0.10 s in the manifest; installed+relocated verify of the existing guest is part of the 59-62 suite run (float_guest_contract is in the local tier; whole local tier measured 6.6 s of 50.4 s on the Phase 20 Release run) [OBS: build/evidence/ctest.xml].

## Q2. Debt, Linux and the two untested suites

### Current state of the 16 findings (all still open at HEAD)
Re-checked by grep at HEAD. Findings keep their Phase 18 ids. Size = changed lines estimate [INF].

| Id | Disposition (CONTEXT) | Concrete fix | Size | Covered by |
|----|----------------------|--------------|------|------------|
| WR-01 | fix | `command_text` raises a Refusal subclass carrying `reason_code`; catch `subprocess.TimeoutExpired`; set code at each docker call; remove or produce the unused `x86_translation_unavailable`, `container_start_failed` | 25 | new controls in tests/test_linux_portable.py |
| WR-02 | fix | In `_prepare_image`, a recorded `image_id` whose `docker image inspect` fails becomes a rebuild; keep hard refusal only for identity mismatch of an image that exists. A rebuild runs `docker pull` (network), so under the no-pull rule it must record `unavailable`, reason `base_image_unavailable` or `image_build_failed`, not succeed | 15 | control with monkeypatched `command_text` |
| WR-03 | fix | `run()` returns nonzero for `unavailable` and for `executed` with nonzero `exit_status`; narrow `except Exception` around `preflight()` to `(Refusal, OSError)`. Check callers: `main` prints JSON then returns `status` | 10 | control on both |
| WR-04 | defer (CONTEXT) | Observed: `CORE_LIMIT = 3150` already [VERIFIED: tools/linux_portable.py:35 `CORE_LIMIT = 3150`]; the remaining parts (retained-input inventory mandatory, 167 entries, arm64-only) stay. Disposition: partially resolved, rest deferred to v0.7 or the first hosted-CI work | 0 | n/a |
| WR-05 | fix | `_junit_summary` call `verification.validate_junit(path, _portable_names())` (loaded via runpy like check.py) or replicate | 10 | control with duplicate/renamed testcase |
| WR-06 | accept | Cancel futures on a fatal refusal. tools/gcc_torture.py is hash-pinned (see below) | 0 | n/a |
| WR-07 | accept | Minimal child environment. Same pin problem | 0 | n/a |
| WR-08, WR-09 | defer | Change pinned outcomes, need a new measured corpus run | 0 | n/a |
| WR-10 | fix | In `_validate_arm_pair` require `arms['baseline']['git_commit'] == BASELINE_COMMIT` and `build_identity == BASELINE_BUILD_IDENTITY` (constants at tools/throughput.py:44-45); update tests/test_throughput.py `valid_record()` (uses `"a"*64` style placeholders) to the pinned values and add a refusal test | 15 | tests/test_throughput.py |
| IN-01 (P18) | defer | Final-arm identity not tied to sources; needs recompute of identity inputs | 0 | n/a |
| IN-02 | accept | GCC archive reopened; local paths only | 0 | n/a |
| IN-03 (P18) | fix | `fcntl.flock` around the read-modify-write in `write_latest` (tools/check_paced_host.py:651) | 10 | tests/test_paced_host.py (add a lock control) |
| IN-04 (P18) | fix, narrowed | Dead code: remove in linux_portable.py (unused `REASON_CODES`, resolved by WR-01) and throughput.py (duplicate `'generator'` key at lines 519/524). **Do not edit tools/gcc_torture.py** (see pin note) | 8 | existing suites |
| IN-05 (P18) | fix | `LEDGER_PINS` has two tuples on one source line [VERIFIED: tools/verification.py line "c2eb42cb... 113, 'added the Core source list control lines'),    ('6e33f41c..."]; split lines (whitespace only); A/A `run()` atomic write and `git()` returncode check | 10 | test_tier_contract / throughput tests |
| IN-06 (P18) | docs half | Observed: docs/verification.md lines 20-34 already say a fresh portable run passed on the frozen source; README.md 198-206 is the current wording (no stale "pending" text found by grep). Verify README line by line against the new run; the Linux ASan stub question stays deferred | 5 | tests/test_evidence_contract.py public group |

**Hash-pin warning [OBS].** [VERIFIED: tests/fixtures/sh4/gcc_torture_outcomes.json:65021-65024] `"tools/gcc_torture.py": { "bytes": 76093, "sha256": "91497b21f0e9..." }` is in `project_inputs`, and tools/gcc_torture.py:1330 lists `project_inputs` in `identity_fields` compared on record check. Any edit of gcc_torture.py drifts that identity; re-pinning needs a corpus run. Therefore WR-06, WR-07 and the gcc_torture.py part of IN-04 stay accepted/deferred, with that reason written down. [INF: whether the lane check at HEAD fails on drift without a retained corpus is unknown; do not test by editing.]

**Name collision.** Phase 20's REVIEW has its own IN-01 (FD mutants), IN-04 (weak ssr), IN-05 (unbounded read). The disposition file must key findings as `P18-WR-01`, `P18-IN-04`, `P20-IN-04` to avoid confusing the two sets.

### Linux route at HEAD (read-only facts)
- Preflight passes at HEAD: `PREFLIGHT OK lines 2767 limit 3150`, 222 retained vector files [OBS: ran `preflight()` read-only].
- Docker: `docker ps` works; images present: `ubuntu:24.04` (c847a562cd51, equals image.json `base_id` prefix) and `dreamblast-phase18-portable:a32559f9bb614da49ca7bca6d583dcf7` (77aa10b83dc0, equals image.json `image_id`) [OBS: `docker images`, build-p18/linux/image.json]. Dockerfile sha256 14536c85... equals recorded `dockerfile_sha256` [OBS].
- Host is arm64 (`uname -m`), so the container is translated `linux/amd64`.
- `_prepare_image(scratch)` reuses `scratch/image.json` and never pulls when it exists. A fresh scratch with no image.json would `docker pull` (network). So copy the recorded image.json (for example from build-p18/plan18-06/linux-final/image.json) into the new scratch before running.
- `safe_scratch` requires the scratch inside `build-p18`.
- **Blocker:** [VERIFIED: tools/linux_portable.py:25] `PREFLIGHT = ROOT / ('.plan' + 'ning') / 'phases/18-real-c-debt-and-closeout/18-PREFLIGHT.md'`. That file does not exist (`PREFLIGHT.exists()` False) so `run()` writes a new one under `.planning/phases/18-...`, recreating an archived phase directory. Retarget `PREFLIGHT` to a file inside the scratch (or drop the markdown) before running. The `first.json` guard (line 722) is irrelevant for a new record name.
- Exact command shape from the Phase 18 evidence [CITED: 18-HEADLESS-EVIDENCE.md "python3 -I tools/linux_portable.py run --ref <sha> --scratch build-p18/plan18-06/linux-final --record build-p18/plan18-06/linux-final/final.json"], adapted:
  `python3 -I tools/linux_portable.py run --ref <40-hex HEAD> --scratch build-p18/plan21/linux --record build-p18/plan21/linux/final.json` in the background, then `python3 -I tools/linux_portable.py check-record --record ... --ref <sha>`. Run only after the plan-1 fixes are committed, because the ref must be a committed 40-hex commit; the Core does not change in plan 1 so the result speaks for the Phase 20 Core.
- Time: previous run 140.7 s check time for 36 suites [CITED: 18-HEADLESS-EVIDENCE.md]; the tier now has 45 suites including float_literals and float_mutation_lane (3.4 s native). [INF] 4 to 8 minutes under translation; the driver's container limit is 1200 s (`bounded_process(run_argv, 1200, ...)`).
- Risk [INF]: GCC 13.3 `-Wall -Wextra -Wpedantic -Werror` on the new float C suites, `float_mutation_lane` (ctest TIMEOUT 180) under translation, and test timeouts generally. A failure there is a finding to classify (test-only fix, or a Core defect that is a stop-and-report). A second Linux run on the final ref in plan 6 (background, about the same cost, adds the two new suites) is recommended but is not required by QUAL-15.

### The two untested suites (portable tier)
- Both run in about 1.4 s and 0.8 s with stdlib only [OBS: ran both; test_linux_portable prints `PASS linux portable controls: 12`, test_throughput `Ran 25 tests ... OK`]. Both belong in the portable tier (no toolchain, no corpus). Suggested names: `linux_portable_contract`, `throughput_contract` (any consistent names).
- Sites to change in the same commit (names appear in each) [OBS]:
  1. tests/required-suites.json `required` and `portable` arrays (62/45/17 becomes 64/47/17).
  2. CMakeLists.txt: `add_test(NAME ... COMMAND ${Python3_EXECUTABLE} -I .../tests/test_linux_portable.py)` in the portable section (near line 200) plus `set_tests_properties(... TIMEOUT 60)`.
  3. tests/test_scene_qualification.py: the `expected` set, the `expected_portable` set, and `assertEqual(len(expected_portable), 45)` at line 302 [VERIFIED: `self.assertEqual(len(expected_portable), 45)`].
  4. docs/verification.md:535 sentence [VERIFIED: "The current required inventory contains 62 suites: 45 portable and 17 local-toolchain."]; tests/test_evidence_contract.py:34 regex compares it with the JSON.
  5. tests/required-controls.json: add `CONTROL` lines for suites that print them (test_linux_portable prints 12 `CONTROL ... passed` lines; add the new image-build control lines). test_throughput is unittest and prints no CONTROL lines; either leave it without ledger entries or add a final stable `PASS` line and one entry. [UNK] whether any test requires every suite to have a ledger entry; run the portable check to see. Append the new pin element to `LEDGER_PINS` (tools/verification.py, after `('e8a299cf...', 423, ...)`).
  6. The portable tier also runs inside the Linux container, so both suites must pass there (they need `git`, which the image has; no docker call).
- Control for the image-build path (the CR-01 recommendation): monkeypatch `linux.command_text` and `linux.sha256_file`/Dockerfile path to run `_prepare_image` through a success path and a failure path in a temporary scratch; assert `image.json` is written on success and that a build failure surfaces as `Refusal`, never `NameError`. It must not touch the real daemon.

## Q3. QUAL-14 tooling

What exists [OBS: tools/check.py, tools/verification.py read]:
- check.py stages recorded in `report['stages']`: configure, build, inventory, tests, evidence, each with `seconds` (Phase 20 Release run: 0.29, 0.47, 0.01, 50.39, 0.16); `test_seconds` from `validate_junit`; no per-suite or per-tier cost.
- JUnit `ctest.xml` carries per-testcase `time`. From the last full Release run: 62 suites, 50.4 s total, portable 43.8 s, local 6.6 s; slowest: measurement_contract 6.7, installed_consumer 4.1, host_driver_contract 3.8, serial_mutation_lane 3.5, float_mutation_lane 3.4 [OBS: build/evidence/ctest.xml and tests/required-suites.json].
- Tier partition already satisfies the QUAL-14 text: portable holds `float_vector_contract, float_model, float_pins, float_breadth_pins, float_guest_provenance, fpu_state, float_literals, core_bound, float_mutation_lane`; local holds `float_vectors, float_guest_admission, float_guest_contract` [VERIFIED: tests/required-suites.json arrays]. The remaining QUAL-14 work is documentation, ordering, the cost table and the float observation block.
- Full-tier guest evidence blocks are `compiled_guest`, `interactive_guest`, `paced_guest`: [VERIFIED: tools/verification.py:220] `GUEST_EVIDENCE_KEYS = ('compiled_guest', 'interactive_guest', 'paced_guest')`; `validate_tier_evidence` forbids them in portable and requires them in full.

Recommended design (smallest change that is checkable):
1. **Cost table** (no execution change): after `validate_junit`, build `report['costs'] = {tier: {'suites': n, 'seconds': s}}` plus the five slowest suites, using the policy arrays and JUnit `time`. Print it and keep it in check.json. Add a validator in verification.py and controls in tests/test_tier_contract.py (portable report with a cost table that omits a suite, wrong tier assignment).
2. **Cheap-first stages.** [UNK] CTest runs tests in definition order unless COST data or the `COST` property reorders them; do not rely on registration order. Two options: (a) run `ctest` twice (`-R` with the portable names, then the local names), two JUnit files merged for `validate_junit`, which means generalising `prepare_junit` and `validate_ctest_custom`; (b) keep one run and order by setting the `COST` test property so cheap suites run first and verify with a probe. Choose (a) only if (b) cannot be shown by a probe to order tests. Either way, put the stage names in the report (`tests-portable`, `tests-local`) so order is visible, and add a control that fails if a local suite starts before a portable one. Unit of work 40 to 80 lines in check.py plus tier_contract controls.
3. **Float-guest block.** Add `'float_guest'` to `GUEST_EVIDENCE_KEYS`; in check.py full branch: unlink `float-controls.json` before the tests (like the other three), admit before and after, require the case set exactly, check `core_identity` equals the build identity, compare manifest and image hashes before and after, store `{manifest_sha256, image_sha256, observations, controls_sha256}` and copy the controls file to `evidence/float-controls.json`. Touch points [OBS by grep]: tools/verification.py:220, tools/check.py (new block near line 225), tools/linux_portable.py:626 (key list `('compiled_guest', 'interactive_guest', 'paced_guest')`), tests/test_harness.py:214-219, tests/test_tier_contract.py:83. tools/qualify_paced.py reads only `check['paced_guest']`, so it needs no change.
4. **Same-commit pins.** Any change to controls output lines (new CONTROL lines from plan 3b, check.py evidence) requires a new `LEDGER_PINS` element in the same commit as the ledger edit; last element must hold the ledger SHA-256 and entry count [VERIFIED: tools/verification.py `validate_ledger_pin`: "digest differs from the last pin element" / "entry count differs from the last pin element"].
5. **Delivery-wait field.** check.py cannot measure workflow or review wait. Record it only in the closeout cost record as `delivery_wait_seconds` when someone measured it; never invent a value. [ASSUMED] A hand-entered field in a planning record, not in check.json.

Tier-name documentation: add a short mapping sentence in docs/verification.md: `portable` = JSON array `portable`; `full` = the whole `required` list = `portable` plus the JSON array `local_toolchain`; configure flag `-DDREAMBLAST_TIER=portable|full` [VERIFIED: CMakeLists.txt:11 `set(DREAMBLAST_TIER "full" CACHE STRING ...)`].

## Q4. Closeout (what Phase 18 and Phase 14 did, what is reusable)

[CITED: 18-HEADLESS-EVIDENCE.md, 18-CLOSEOUT.md, 18-FROZEN.md, docs/compiled-guest.md:318-355]
- Freeze: a frozen-record file lists source SHA-256s of Core, tools, ledger, manifests and public wording, plus the exact commit; later commits may only touch planning records.
- Clean portable clone: detached clone at the frozen commit, `DREAMBLAST_BUILD_DIR=build-p18-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` (36/36 at the time).
- Release: `DREAMBLAST_BUILD_DIR=<dir> sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DDREAMBLAST_SANITIZERS=OFF`; sanitizer: `... -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON`; each with `CTEST_PARALLEL_LEVEL=1`, serially.
- Native paced lane (background only): `python3 -I tools/check_paced_host.py verify-positive --build-dir <release dir> --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60`, then `verify-controls` with the same arguments, then `python3 -I tools/qualify_paced.py --release <release dir> --sanitizer <san dir> --scratch build-phase14 --toolchain build-phase9 --output build-phase14/qualification.json`. Direct bundle executable only; own-window stays unavailable; LaunchServices delivery unqualified; no signing. Observed costs at Phase 18: positive 2.9 s including a 2.0 s build, controls 3.2 s. Copy `native-positive.json`, `native-controls.json`, `paced-qualification.json` out of scratch immediately.
- The vector lane and float guest on the same final artifact: `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build/db-vector-judge` [CITED: 20-CLOSURE.md] plus the integer lane (its judge-output hash must equal the baseline file); float guest runs inside the full-tier check (`float_guest_contract`).
- Throughput A/B (tools/throughput.py) was a v0.5 item; QUAL-16 does not require it. Skip unless the owner wants it.
- Review, verification, security, audit, archive: independent code review, phase verification, security, milestone audit (`.planning/milestones/v0.5-MILESTONE-AUDIT.md` exists as a template, plus `v0.4-INTEGRATION.md`-style integration record), local archive, local annotated tag (existing tags v0.1..v0.5 are annotated one-line messages [OBS: `git tag -n1`]). These are orchestrator workflow steps (`gsd-code-review`, `gsd-verify-work`, `gsd-secure-phase`, `gsd-audit-milestone`, `gsd-complete-milestone`), not executor plan work.
- Where the Core bound is reported [OBS]: `tests/test_core_bound.py` prints `PASS: core_bound lines=2767 stop=3150 warn=2835` in default mode; record mode takes `--record FILE --stage NAME [--live]` and a per-stage limit table (`LIMITS`). No public document states the line count today (grep of README.md and docs/*.md for 3,150, 2,767 found nothing). Add stages `p21-freeze` and `p21-final` (limit 3150, the Core being frozen so both WITHIN at the same total) to `LIMITS` and its self-controls, and one public sentence in docs/verification.md giving the bound, the measured total and API revision 6. API revision is `DB_API_REVISION 6` and tools/verification.py has `API_REVISION = 6` [VERIFIED: tools/verification.py:17].

## Q5. Phase 20 carry-ins

- **IN-01 (float tests, not the Phase 18 one).** The lane judges a mutant killed when the first stderr line starts `FAIL group=<g>` and exit is 1 [VERIFIED: tests/mutation_lane.py `judge`: `first.startswith('FAIL group=' + expected_group)`]. The C suite prints `FAIL group=%s case=%s profile=%s line=%d: ...` [VERIFIED: tests/test_float_literals.c:41], so the case id is available. Recommended: add an optional fifth table element `case` and assert `' case=' + case + ' '` in the first line, applied to the new mutants first. Candidate anchors in src/db_cpu.c (each must match exactly once across the Core copy; the lane's `apply_mutation` enforces that):
  - SPC `pc - 2U`: `had_pending != 0U ? pc - 2U : pc`
  - slot pending-branch clear: `machine->state.pending_branch = 0U;` inside the FD entry (needs a multi-line anchor with the following `branch_target` line, or a nearby unique text)
  - BL stop: the `if ((machine->sr & DB_SR_BL) != 0U) {` followed by `result.stop = DB_STOP_UNSUPPORTED_OPCODE;` (a different `DB_SR_BL` check exists at line 196, so anchor with the next line)
  - `fd_row` clause: `(fd_row != 0U && db_rows[fd_row - 1U].op == DB_OP_FPU)`
  - FFFD exclusion: `opcode != UINT16_C(0xfffd)`
  - FCMP/EQ, FDIV overflow, FMAC sticky: anchors in src/db_fpu.c [UNK: not read this session; find exact-once text first]. Expected group for each FD mutant: `fd-exception` (or `determinism` for budget effects), as already used by `fd-ignored`, `fd-slot-expevt`, `fd-entry-consumes-budget`.
  Every new mutant that survives is a literal gap (add a literal, test-only) or a Core defect (stop and report). `EXPECTED_MUTANTS = 21` and the printed `killed=21/21`, the ledger lines, `docs/verification.md` (line 946: "21 named float mutants") and 20-CLOSURE-style records all move together; ledger pin appended. Lane runtime today 3.4 s.
- **IN-04 (float tests).** [VERIFIED: tests/test_float_literals.c:1332] `CHECK(reference[v]->ssr != 0U);` Replace with the exact SSR value (the SR before the fault per profile) as the exception cases do at line 229 (`CHECK(machine->ssr == c->ssr);`). No literal count change.
- **IN-05 (float tests).** [VERIFIED: tools/float_sweep.py:211-214] `committed = Path(options.check).read_bytes()` is unbounded; read at most `MAX_BYTES + 1` (use the module's existing constant) and fail on overflow; add a control.
- **Phase 20 validation and security audits.** There is no 20-VALIDATION.md or 20-SECURITY.md [OBS: directory listing]; Phase 19 has 19-VALIDATION.md only. Run `gsd-validate-phase 20` and `gsd-secure-phase 20` early (agents, plan-1 background work).
- **Stale SUMMARY references.** The advisory comes from [CITED: gsd-core verify.cjs `verifySummaryCore`]: any backticked token matching `/`([^`]+\.[a-zA-Z]+)`/` that contains a dot-extension and does not exist as a file is reported as missing. The two tokens are the backticked commands `python3 -I tests/test_float_model.py` (20-01-SUMMARY.md, command table) and `git diff --quiet HEAD -- src include tests/fixtures/sh4/float_pins.json tests/test_float_pins.py` (20-03-SUMMARY.md). They are commands, not files. Fix by rewording to plain text or a fenced block (for example "run of tests/test_float_model.py under python3 -I" is still a path token that exists, which is fine). Wording-only, no evidence change. [INF] confirm by re-running the SUMMARY verifier after the edit.

## Q6. Risks, ordering, validation and plan breakdown

### What can break in the six-plan order
1. **Plan 1 order trap.** The Linux run needs a committed ref and the `PREFLIGHT` retarget, so the first commit of plan 1 is a tool fix, then the run starts in the background, and the other fixes continue. Do not wait idle.
2. **Plan 2 freeze and the carry-ins.** IN-01 mutants may reveal a literal gap or a Core defect; if a Core defect appears after the freeze record it is stop-and-report. Do the carry-ins before writing the freeze record, so the freeze holds the final test state.
3. **Plan 3 is the schedule risk.** Compiler output shaping (branches, displacement loads) can take several source iterations; admission and fixture/oracle/literals/consumer must all move together; ledger lines change. A red-first order is mandatory.
4. **Hash and pin cascade.** float_guest.py is a recipe: every edit invalidates build-phase19's manifest until rebuilt (cheap). The consumers' retained records (`consumer-installed.json`) bind Core source hashes and the executable hash; regenerate by running the package test.
5. **Plan 5 before plan 3b completes.** Adding the float block to check.py needs plan 3's final `CONTROLS` set; keep plan 5 after 3b (CONTEXT order already does).
6. **Plan 6 serial runs.** Release and sanitizer serially; the sanitizer run is 87 s and Release 51 s at Phase 19. Native lane last, background. Any Core or tool edit afterwards invalidates exact-artifact evidence; stop on the first edit and restart the sequence.
7. **Public-file scrub.** Public files (README.md, docs/*.md, tests/, tools/, CMake) must not name requirement ids, decision ids or planning paths. tools/linux_portable.py builds the planning path as `('.plan' + 'ning')` precisely to dodge the scan; keep that trick or remove the path.
8. **Docs counts.** "21 named float mutants", "62 suites: 45 portable and 17 local-toolchain", "368-byte", "controls=6/6", "two wrong-result controls" all appear in prose; grep for each when its number changes.

### Validation Architecture

Test framework: CTest driving stdlib Python tests and C suites; canonical entry `sh scripts/check.sh` (wraps `python3 -I tools/check.py`).

| Property | Value |
|----------|-------|
| Framework | CTest + Python 3 `-I` scripts + C17 suites |
| Config | CMakeLists.txt, tests/required-suites.json, tests/required-controls.json |
| Quick run | `python3 -I tests/test_float_guest.py --group provenance`; `python3 -I tests/test_core_bound.py` |
| Full suite | `DREAMBLAST_BUILD_DIR=<dir> sh scripts/check.sh` (full tier), `-DDREAMBLAST_TIER=portable` for portable |

| Req | Behavior | Test type | Automated command | File exists |
|-----|----------|-----------|-------------------|-------------|
| GUEST-02 | provenance, literals, flags, forbidden source set, refused words | portable | `python3 -I tests/test_float_guest.py --group provenance` | yes (edit) |
| GUEST-02 | admission and disassembly form coverage, no `jsr/bsr`, `nm -u` empty | local | `python3 -I tests/test_float_guest.py --group admission --manifest build-phase19/guest/manifest.json` | yes |
| GUEST-02 | split, reset, two-instance, wrong-ulp, wrong-rounding, diagnostic, FIPR, contraction mutant, nearest mutant, installed + relocated | local | ctest `float_guest_contract` (`python3 -I tools/float_guest.py verify-controls ...`) | yes (edit) |
| GUEST-02 | consumer journeys | local | ctest `installed_consumer` | yes (edit) |
| GUEST-03 | search record exists, wording says none found and bounded | doc check | `python3 -I tests/test_evidence_contract.py --group public` | yes |
| QUAL-13 | total within stop, stage records valid, live | portable | `python3 -I tests/test_core_bound.py` and `--record <file> --stage p21-final --live` | yes (add stages) |
| QUAL-14 | cost table, order, float block, tier mapping | portable | ctest `tier_contract`, `harness_contract`, `evidence_contract` | yes (edit) |
| QUAL-15 | tool fixes and two suites | portable | ctest `linux_portable_contract`, `throughput_contract` (new) | tests exist, registration new |
| QUAL-15 | one Linux run at HEAD | evidence | `python3 -I tools/linux_portable.py check-record --record ... --ref <sha>` | yes |
| QUAL-16 | exact-artifact | evidence | the sequence in Q4 | n/a |

Sampling: per task commit run the quick commands; per plan end run `ctest --test-dir build -j1` in a background build dir; phase gate is full Release and sanitizer checks, serial, background.

Wave 0 gaps: none for infrastructure; new files are test edits only. The only genuinely new test content is the consumer modes, the form-coverage assertion and the cost-table validator.

### Recommended plan and wave breakdown (each plan bounded to roughly 95k tokens; sequential)

| Plan | Scope | Estimated size | Notes |
|------|-------|----------------|-------|
| 21-01 | Gate: PREFLIGHT retarget and WR-01/02/03 minimal commit, start Linux run in background; then WR-05, WR-10, IN-03, narrowed IN-04, IN-05, docs half of IN-06, CR-01-style image-build control; dispositions file keyed P18/P20; run Phase 20 validation and security audits in background; SUMMARY wording fixes | 70 to 90k | If it passes 85k mid-plan, move WR-10/IN-03/IN-05 to plan 21-02 |
| 21-02 | Phase 20 carry-ins (P20 IN-01 mutants with case assertion, IN-04, IN-05) then the source freeze record (line count, API revision, public wording, `p21-freeze` stage and its controls) | 60 to 80k | Freeze comes last in the plan |
| 21-03a | Guest: flag probe, operand search, literals, fixture, source, `scene_words` union, narrowed refused set, disassembly coverage, consumer literals and positive journey | 80 to 95k | Red run first |
| 21-03b | Controls: split, reset, two-instance, diagnostic, contraction and nearest mutants, FIPR; ledger pin; docs/compiled-guest.md; docs/verification.md | 70 to 90k | Sequential after 3a |
| 21-04 | GUEST-03 record plus one public sentence; independent of 3 | 15 to 25k | Can run any time after plan 2 |
| 21-05 | QUAL-14: cost table, ordering, float block, two suites registered, tier mapping docs, pins | 70 to 90k | After 3b |
| 21-06 | Exact-artifact qualification record: clean-clone portable, Release, sanitizer, vector lane, existing guests, native lane last, optional second Linux run, QUAL-13 final line record, docs scrub, costs table | 50 to 70k | Executor runs commands in the background; review, verification, security, audit, archive and tag are workflow steps after it |

## Don't Hand-Roll

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Expected float words | A second arithmetic implementation in the consumer or tool | tools/float_model.py | Exact rational, independent of Core |
| Split/reset/interleave checks | A new harness | Patterns in tests/consumer/outside.c (`split_sweep`, `interleave`) on the public API | Already reviewed and bounded |
| Textual mutants | A new lane | tests/mutation_lane.py `apply_mutation`/`judge` | Exact-once anchors and isolation controls exist |
| JUnit validation in the Linux tool | Another parser | `verification.validate_junit` | One definition of "ran, not skipped" |
| Ledger pins | Edits to old pin elements | Append a new element | Append-only history, enforced |
| Cost table timing | Wall-clock sampling | JUnit `time` plus stage seconds | Already produced by ctest and check.py |

## Common Pitfalls

### Pitfall 1: `-fno-fast-math` after `-fno-math-errno`
**What goes wrong:** `sqrtf` becomes a libm call; link fails with `undefined reference to sqrtf`. **Why:** the umbrella flag resets `-fno-math-errno`. **Avoid:** do not add it; add only after a probe, `-frounding-math` is the one candidate. **Warning sign:** `nm -u` not empty.

### Pitfall 2: Operand-less drift after editing float_guest.py
Editing a RECIPES file invalidates the manifest silently until `build` is re-run; admission reports `identity_mismatch: float recipe/tool/flags`.

### Pitfall 3: Pinning the known FPSCR cause/flag deviation
See anti-patterns; no FPSCR readback after arithmetic.

### Pitfall 4: Guest-level determinism that only compares the frame
Compare results words, the frame and `db_inspect` state after every split; compare both instances; reset must restore the same bytes.

### Pitfall 5: Ledger drift
Any printed CONTROL line change without the same-commit pin append fails every full check (`control ledger pin: digest differs from the last pin element`).

### Pitfall 6: Docker image rebuild needs network
WR-02's rebuild fallback triggers `docker pull`; under the no-pull decision it must record unavailable, not pull.

### Pitfall 7: Editing tools/gcc_torture.py
Drifts a hash-pinned project input; defer.

## Code Examples

### Disassembly-derived coverage assertion (sketch, not committed)
```python
# Source: derived from tools/float_guest.py words = paced.reachable_words(data, image['load'], (image['entry'],))
FORMS = {'FADD': (0xF00F, 0xF000), 'FSUB': (0xF00F, 0xF001), 'FMUL': (0xF00F, 0xF002),
         'FDIV': (0xF00F, 0xF003), 'FCMP/EQ': (0xF00F, 0xF004), 'FCMP/GT': (0xF00F, 0xF005),
         'FMAC': (0xF00F, 0xF00E), 'FSTS': (0xF0FF, 0xF00D), 'FLDS': (0xF0FF, 0xF01D),
         'FLOAT': (0xF0FF, 0xF02D), 'FTRC': (0xF0FF, 0xF03D), 'FNEG': (0xF0FF, 0xF04D),
         'FABS': (0xF0FF, 0xF05D), 'FSQRT': (0xF0FF, 0xF06D), 'FLDI0': (0xF0FF, 0xF08D),
         'FLDI1': (0xF0FF, 0xF09D)}
missing = [n for n, (mask, match) in FORMS.items() if not any((w & mask) == match for w in words)]
```
The masks and matches are from the existing LATER_FLOAT tuple and the observed probe words (FLDS 0xf01d, FCMP/EQ 0xf004, FMAC 0xf21e, FNEG 0xf24d, FABS 0xf25d, FSQRT 0xf56d, FLDI0 0xf28d, FLDI1 0xf19d, FLOAT 0xf22d, FTRC 0xf33d) [OBS]. FSTS (0xF00D) mask is [INF]; confirm against float_breadth_pins.json (`fsts-flds` row mask 0xF0EF match 0xF00D).

### Contraction canary (guest source sketch)
```c
/* operands p,q,r from the volatile table chosen so fused and unfused results differ */
FLOATWORD(0x8c030060U) = p * q + r;   /* two roundings under -ffp-contract=off; FMAC under fast */
```

## State of the Art

| Old | Current | Impact |
|-----|---------|--------|
| Guest uses add, sub, mul | Full 16-form single-precision set | Admission, literals, consumer widen |
| Scene decode set excludes all FPU rows except Phase 19 pins | Must include Phase 20 breadth pins | Admission change in float_guest.py |

## Assumptions Log

| # | Claim | Section | Risk if Wrong |
|---|-------|---------|---------------|
| A1 | `"+f"` constraint barrier orders FP ops after `lds` on sh-elf-gcc | Anti-Patterns | Guest could pass or fail by scheduling; probe first |
| A2 | Linux run takes 4 to 8 minutes and float_mutation_lane survives translation | Q2 | Timeout would be a recorded finding |
| A3 | CTest default order is definition order; `COST` can invert it | Q3 | Cheap-first design option changes |
| A4 | 16-form disassembly mask for FSTS is F0FF/F00D | Code Examples | Coverage assertion misses FSTS; check pins file |
| A5 | FLOAT of 0x01000003 differs between nearest and toward-zero | Q1.6 | Pick another operand via the model search |
| A6 | `delivery_wait_seconds` belongs in a planning cost record | Q3 | Different place needed |
| A7 | Whether gcc_torture.py drift fails a check without a corpus | Q2 | Only matters if someone edits it |
| A8 | FCMP/EQ, FDIV overflow, FMAC sticky anchors exist exactly once in src/db_fpu.c | Q5 | Mutant needs a different anchor |

## Open Questions

1. **Stale scene unsupported string: docs only or Core edit?**
   - Known: [VERIFIED: src/dreamblast.c:250] it lists `FPU` for the scene profile; Phase 19 deferred revising it; docs/verification.md already explains it; tests/test_api.c:46 asserts the substring `FPU`.
   - Unclear: owner preference.
   - Recommendation: docs-only (no Core edit, so plan 2 can freeze with zero Core change). A Core edit would be a zero-line-count string change but invalidates the vector lane and everything after; if chosen, do it in plan 2 as the only sanctioned Core edit.
2. **Is 15 or 16 the number of forms?** CONTEXT says 15; the repo says 16 by the pinned forms. Recommendation: 16 and fix wording.
3. **Cheap-first mechanism** (two ctest runs versus `COST`). Decide by a probe in plan 5.
4. **Whether to run a second Linux portable run on the final ref.** Recommended, not required.
5. **IN-04 narrowing** (skip gcc_torture.py). Recommend recording it as accepted with the hash-pin reason.

## Environment Availability

| Dependency | Required By | Available | Version | Fallback |
|------------|------------|-----------|---------|----------|
| sh-elf-gcc and binutils | guest build, probes | yes | GCC 16.2.0 (build-phase9/prefix/bin) | none |
| Docker daemon | Linux run | yes (`docker ps` ran) | not read | record unavailable |
| ubuntu:24.04 and task image | Linux run | yes (IDs match image.json) | digest recorded | record unavailable with reason, owner next actor |
| build-vectors/sh4 corpus | vector lane | yes (222 files by preflight) | | none |
| macOS host for native lane | QUAL-16 | arm64 Darwin | | record unavailable |
| CMake, Clang (sanitizer) | Release and sanitizer | assumed present (used earlier today by build dirs) | [UNK] versions | none |

**Missing dependencies with no fallback:** none found.

## Security Domain

`security_enforcement` is not set to false in the config, so this section applies. Applicable ASVS categories are limited; the phase is local tooling and a freestanding test guest.

| ASVS Category | Applies | Standard Control |
|---------------|---------|-----------------|
| V5 Input Validation | yes | Bounded reads (`common.bounded`, `Path.read_bytes` replaced by bounded reads, strict JSON), exact-key manifests; guest image and manifests are untrusted input to admit |
| V12 Files and Resources | yes | Scratch containment (`workspace()`, `safe_scratch`), no symlink following, atomic writes |
| V14 Configuration | yes | Container: `--network none`, `--cap-drop ALL`, non-root user, `--pull=never` [VERIFIED: tools/linux_portable.py docker_run_argv] |
| V2, V3, V4, V6 | no | No authentication, sessions, access control or cryptography beyond SHA-256 identity hashing |

| Pattern | STRIDE | Standard Mitigation |
|---------|--------|---------------------|
| Tampered guest or manifest | Tampering | Hash-pinned recipe, image and artifacts, admission before every run |
| Control mutants written into the admitted directory | Tampering | Mutant images live under `controls/`, never `guest/` |
| Docker rebuild fetching from network | Elevation/Info | No pull, unavailable record instead |
| Unbounded file read in a dev tool (P20 IN-05) | DoS | Bounded read plus control |
| Public files leaking planning ids or paths | Information disclosure | Public text scan (`tests/test_evidence_contract.py --group public`) |

## Project Constraints (from CLAUDE.md and AGENTS.md)

- Portable C core; native API deterministic; host owns clocks and files. No Rust/C++ change.
- Treat guest, firmware, loader and media inputs as bounded untrusted input; no committed or redistributed third-party binary without documented permission (the guest here is original; redistribution "not-authorized-pending-owner-decision").
- Local builds unsigned; do not present administrator access as a prerequisite.
- Launch automated apps and tests in the background by default; foreground only when a specific check requires it and after explaining; do not take focus on timeout.
- Public artifacts are self-contained: no private workspace locators, personal paths, credentials, firmware/game/save inventories; no requirement, decision or planning identifiers in public files.
- Keep owner decisions, recommendations, measured results, source observations and unknowns distinct; name the blocker and next actor at every handoff.
- At planning, verification, CI and release steps apply the automation and efficiency policy in AUTONOMY.md (measure critical path, avoid speculative caches).
- Core remains frozen after plan 2; line bound 3,150 stop, 2,835 warn.

## Sources

### Primary (HIGH confidence, read this session)
- tools/float_guest.py, tests/fixtures/sh4/compiled_float.{c,ld,json}, tests/consumer/float.c, tests/test_float_guest.py, tests/test_package.py (float part), CMakeLists.txt (float registrations), docs/compiled-guest.md (373-410)
- tools/check.py, tools/verification.py, tests/required-suites.json, tests/test_tier_contract.py (head), tests/test_scene_qualification.py (271-310), tests/test_core_bound.py
- tools/linux_portable.py, tests/test_linux_portable.py, tests/test_throughput.py (head), .planning/milestones/v0.5-phases/18-real-c-debt-and-closeout/{18-REVIEW,18-REVIEW-DISPOSITION,18-HEADLESS-EVIDENCE,18-CLOSEOUT,18-FROZEN}.md
- tests/mutation_lane.py, tests/test_float_mutation_lane.py, tests/consumer/outside.c, src/db_cpu.c (668-700), src/dreamblast.c (250, 325-343), include/dreamblast/dreamblast.h, 19-GUEST-RESULT.md, 20-CLOSURE.md, 20-REVIEW.md, 20-REVIEW-FIX.md, 20-01/20-03 SUMMARY
- Probes (scratch only): GCC form coverage, flag matrix, contraction canary; read-only `preflight()`; `docker images`, `docker ps`
- gsd-core verify.cjs (`verifySummaryCore` heuristic)

### Secondary / Tertiary
- None; no web research was needed (no external API or package).

## Metadata

**Confidence breakdown:**
- Guest mechanics: HIGH for pins and probes, MEDIUM for GCC scheduling behaviour under the final source
- Debt and Linux: HIGH on current state, MEDIUM on run time and Linux-specific test behaviour
- QUAL-14 design: MEDIUM (CTest ordering unverified)
- Closeout: HIGH on commands, MEDIUM on costs

**Research date:** 2026-12-05
**Valid until:** the first Core or float_guest.py change in this phase (the pin facts are commit-specific)
