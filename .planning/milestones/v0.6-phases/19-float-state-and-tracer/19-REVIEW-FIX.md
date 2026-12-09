---
phase: 19-float-state-and-tracer
fixed_at: 2026-12-05T00:00:00Z
review_path: .planning/phases/19-float-state-and-tracer/19-REVIEW.md
iteration: 1
findings_in_scope: 5
fixed: 5
skipped: 0
status: all_fixed
---

# Phase 19: Code Review Fix Report

**Source review:** 19-REVIEW.md. **Iteration:** 1. Edits and commits were made in the main checkout (`workflow.use_worktrees` is false).

**Summary:** Warnings WR-01 to WR-05 are all addressed; IN-01 was also fixed as trivial wording. IN-02 to IN-04 were out of scope.

## Fixed Issues

### WR-01: Pair stores to PVR registers fault
**Disposition:** fixed as documentation and tests; no Core change. The review's premise does not hold: the four PVR registers sit at offsets 0x44, 0x48, 0x50 and 0x5c, so no 8-byte aligned pair has two valid PVR words. A pair store there faults on its invalid second word whatever `pair_store_ok` says, so admitting PVR would change nothing a guest can observe. The refusal of device registers (PVR, Maple, AICA) is the intended design of `pair_store_ok`. The Maple pair at MDTSEL/MDEN is adjacent and aligned and does refuse (as a Maple fault).
**Files:** `docs/verification.md`, `tests/test_fpu_state.c`
**Commit:** d82bc37
**Applied fix:** the sentence "simplified to two checked 4-byte accesses" now states the real rule. New `test_move_pair_devices` pins a PVR pair store (store fault, machine unchanged), a Maple pair store (Maple fault, unchanged), a VRAM pair store (succeeds, two writes counted) and a VRAM pair store with `source_revision == UINT64_MAX - 1` (store fault, unchanged). Core was not touched, so no regression sweep was needed.

### WR-02: Arithmetic FPSCR re-check untested
**Files:** `tests/test_fpu_state.c`
**Commit:** cfe8a8b
**Applied fix:** `test_arithmetic_fpscr_recheck` pokes FPSCR values 0x00040002, 0x00040003, 0x00000001 and 0x00040080 through the existing private test path and requires FADD, FSUB and FMUL to stop unsupported with the machine unchanged, in both profiles. Mutation check: with the guard temporarily removed the test fails; the guard was restored. No public header changed.

### WR-03: Four provenance controls could not fail
**Files:** `tests/test_float_guest.py`
**Commits:** 1d13980, 4ab7877
**Applied fix:** the literal one-ulp, flipped tile colour, source hash and flag controls now run through real checks and assert the expected reason (`semantic_mismatch`, `identity_mismatch: float source`, `identity_mismatch: float flags`). The fixture controls call the real `fg.fixture()` with the file read replaced for that call. The first commit refactored `tools/float_guest.py`, but that file is a recipe hashed into the built guest manifest, which made `installed_consumer` fail with `identity_mismatch: float recipe/tool/flags`. The second commit reverted the tool edit and moved the substitution into the test. The control count (10) and `tests/required-controls.json` are unchanged.

### WR-04: check-vectors.sh rewrote the tracked float manifest
**Files:** `scripts/check-vectors.sh`
**Commit:** 848fea2
**Applied fix:** the float verify output is shown. The bootstrap runs only when the failure is `missing_file` or `missing_corpus`, and it writes its manifest to a scratch file, so the tracked fixture is never rewritten. A second verify against the tracked manifest then decides the result. Any other failure prints and exits non-zero. I did not exercise the repair path itself, because it downloads the full listing.

### WR-05: `fetch --lane float` could never succeed
**Files:** `tools/vectors.py`
**Commit:** 12a1a4b
**Applied fix:** `fetch --lane float` without `--bootstrap` is rejected with a usage error (exit 2) naming `--bootstrap`.

### IN-01 (trivial wording): planning vocabulary in public files
**Files:** `src/db_cpu.c` (a two-line comment, same line count), `tests/test_fpu_state.c`, `tests/test_system_probe.c`, `tests/test_core_bound.py`, `docs/compiled-guest.md`, `docs/verification.md`
**Commit:** cc1191e
**Applied fix:** "Phase 19 policy", "phase notes", "next float phase", "later phase" and "next milestone" replaced with self-contained wording. Strings in `tools/float_census.py` and `tools/float_guest.py` were left alone (recipe hashes and pinned census reasons).

## Verification

Ran in the main checkout: `scripts/check.sh`, background and headless: 59/59 tests passed and the fresh evidence validated. An earlier run failed `installed_consumer` because of the recipe edit described under WR-03; it was fixed before this result.

Core line total is unchanged (the comment edit swapped two lines for two). `src/db_cpu.c` logic is untouched.

---

_Fixer: Claude (gsd-code-fixer)_
