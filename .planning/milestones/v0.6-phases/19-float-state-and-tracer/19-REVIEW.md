---
phase: 19-float-state-and-tracer
reviewed: 2026-12-05T00:00:00Z
depth: standard
files_reviewed: 28
files_reviewed_list:
  - src/db_fpu.c
  - src/db_cpu.c
  - src/db_internal.h
  - src/dreamblast.c
  - tests/vector_judge.c
  - tests/test_fpu_state.c
  - tests/serial_capture.c
  - tests/test_system_probe.c
  - tests/consumer/float.c
  - tests/consumer/CMakeLists.txt
  - tools/float_model.py
  - tools/float_guest.py
  - tools/float_census.py
  - tools/vectors.py
  - tools/verification.py
  - tools/linux_portable.py
  - scripts/check-vectors.sh
  - CMakeLists.txt
  - tests/test_float_guest.py
  - tests/test_float_model.py
  - tests/test_float_pins.py
  - tests/test_float_vectors.py
  - tests/test_core_bound.py
  - tests/test_package.py
  - tests/fixtures/sh4/compiled_float.c
  - README.md
  - docs/compiled-guest.md
  - docs/verification.md
findings:
  critical: 0
  warning: 5
  info: 4
  total: 9
  necessity: 0
status: issues_found
---

# Phase 19: Code Review Report

**Reviewed:** 2026-12-05
**Depth:** standard
**Files Reviewed:** 28
**Status:** issues_found

## Summary

No blocker was found. Arithmetic, decode rows, FPSCR guards, bank and pair handling and the judge's bounds checks hold up under direct checking.

What I checked and confirmed:

- **Arithmetic:** I compiled `src/db_fpu.c` with a private driver and compared `fpu_add` and `fpu_mul` with `tools/float_model.py`. The run covered 400,000 random operand pairs in both rounding modes, biased toward near-1, tiny, huge and sticky-bit cases. Results: 800,000 comparisons, 0 differences. NaN, infinity and denormal operands are screened in the wrapper and were not part of the random run.
- **Decode rows:** All 20 float rows match the SH-4 encodings: FADD, FSUB and FMUL are `f000`, `f001`, `f002`. The FMOV forms are `f006` to `f00c`, FRCHG is `fbfd`, FSCHG is `f3fd`, and the LDS/STS forms are right too. The row mask arithmetic is consistent (+2690 words, matching the pinned counts).
- **FMOV and registers:** Register-bank and pair-field mapping in `fpr()`, address formation and base-register commit order are correct. Faults commit nothing.
- **Python precedence:** `fpscr & 3 >= 2` in `tools/float_census.py` is correct, because `&` binds tighter than `>=` in Python.
- **Judge bounds:** The vector judge reads a file of exactly 394,000 bytes and checks every size before indexing. The expected-access array overflow is guarded.

The remaining issues are tooling robustness, test controls that cannot fail, a pair-store gap that disagrees with the docs, and public text that names private planning vocabulary.

I did not read `necessity-review.md`, so no necessity findings were assessed.

## Warnings

### WR-01: Pair stores to PVR registers fault, although PVR writes can be checked for room exactly like VRAM

**File:** `src/db_cpu.c:245-248` (use at `src/db_cpu.c:274`)
**Issue:** `pair_store_ok` admits RAM, bus, AICA sound memory, and VRAM once it has checked the revision counter. It refuses every other kind, including `DB_MEMORY_PVR`. In `write_bus` (`src/dreamblast.c:785-829`), PVR and VRAM have the same single refusal condition, `source_revision == UINT64_MAX`, and the same `++source_revision` side effect. `set_pvr_value` returns void, so a PVR write cannot fail any other way.

A guest `FMOV DRn,@Rm` (or `@-Rn`, `@(R0,Rm)`) to a PVR register therefore stops with STORE_FAULT, although two checked 4-byte writes would be safe. `docs/verification.md` says "A pair store to the device window is simplified to two checked 4-byte accesses", which does not describe a fault. The test suite pins pair faults only for the AICA-register straddle, so this behavior is neither documented nor exercised.

**Fix:** Treat PVR like VRAM in the room check, or document the refusal precisely.
```c
return kind == DB_MEMORY_RAM || kind == DB_MEMORY_BUS || kind == DB_MEMORY_AICA_SOUND ||
    ((kind == DB_MEMORY_VRAM || kind == DB_MEMORY_PVR) && machine->source_revision < UINT64_MAX - 1U);
```
Add tests for a pair store to a PVR register, to VRAM, and to VRAM with `source_revision == UINT64_MAX - 1`. Currently nothing in `tests/test_fpu_state.c` mentions VRAM, PVR or sound RAM.

### WR-02: A float arithmetic FPSCR re-check and the pair-store room check are unreachable or untested

**File:** `src/db_cpu.c:332`
**Issue:** `if (!fpscr_supported(machine->fpscr)) return 0;` in the FADD/FSUB/FMUL arm cannot trigger from guest execution. FPSCR changes only through reset (supported), LDS and LDS.L (which refuse unsupported values), and FRCHG and FSCHG (which touch bits `fpscr_supported` ignores). No test pokes a private `fpscr` with RM 2 or 3, DN clear or an enable bit and then runs an arithmetic word. The sweeps poke only PR (`test_pr_sweep`) and SR.FD, and the judge excludes those states before running. The guard is the only thing that stops `fpu_add` from treating a rounding argument of 2 or 3 as round toward zero (`rounding == 0U` is the only nearest path), so a regression would pass the whole suite.

**Fix:** Add a case to `tests/test_fpu_state.c` that sets the private `fpscr` to `0x00040002`, `0x00040003`, `0x00000001` and `0x00040080`, runs FADD, FSUB and FMUL, and expects `DB_STOP_UNSUPPORTED_OPCODE` with the machine unchanged. Or drop the guard and state the invariant in a comment.

### WR-03: Four of the eight "controls" in the float guest provenance test cannot fail

**File:** `tests/test_float_guest.py:97-121`
**Issue:** Each of the four edit controls (a literal one ulp off, a flipped tile colour, a source hash edit, a removed flag) builds a mutated dictionary or text and asserts only that it differs from the unmutated value. It never calls the check that is supposed to reject it. The edited `source_sha256` is compared with a fresh hash and the edited flags with `FLOAT_FLAGS`, but `fg.fixture()` is never called with the mutation, so `fixture()` could stop checking hashes or flags and these controls would still pass. Each still increments `controls`, so the printed `controls=N` overstates the verified rejections. The consumer-literal and word controls below them do exercise real checks.

**Fix:** Run the mutation through the real validator, for example by factoring the comparisons in `fixture()` into functions that take the data:
```python
controls += expect_refusal('source hash edit', 'identity_mismatch: float source',
                           lambda: fg.check_fixture_data(edited))
```
Do the same for the flags, literal and oracle cases, and drop the increment for any case that cannot be made to reject.

### WR-04: `check-vectors.sh` silently re-downloads and rewrites the tracked float manifest on any float verify failure

**File:** `scripts/check-vectors.sh:15-18`
**Issue:** `verify --lane float` runs with stdout and stderr discarded. On any failure, including an altered or truncated corpus file or a locally edited manifest, the script runs `fetch --bootstrap --lane float`. That re-downloads the whole listing and calls `common.write(absolute(arguments.manifest), manifest)` (`tools/vectors.py` `bootstrap_float`), overwriting the tracked fixture `tests/fixtures/sh4/vector_float_manifest.json`. A later verify then passes against the pinned constants. The comment says "a float fetch runs only when a float file is missing", but the code does not test for a missing file. The result is that corruption is hidden, the repository fixture is rewritten without notice, and the reason for the failure is never shown.

**Fix:** Run the repair only when the corpus directory lacks the expected float files, and show the original failure.
```sh
if ! python3 -I "$root/tools/vectors.py" verify --lane float; then
  echo "float corpus failed verification; refetching" >&2
  ...
fi
```
Better, split the bootstrap's manifest write out of the repair path so the script never overwrites the tracked fixture. Check the downloaded entries against the existing manifest instead.

### WR-05: `vectors.py fetch --lane float` is accepted by the parser but can never succeed

**File:** `tools/vectors.py:272-290` (parser at `main`)
**Issue:** `main` allows `fetch` with `--lane float` and substitutes the float manifest as the default `--manifest`. Without `--bootstrap`, `action_fetch` calls the integer `load_manifest`, which has a different key inventory. I ran `python3 -I tools/vectors.py fetch --lane float` and it fails with `FAIL: invalid_manifest: key inventory` every time. The incremental, verified fetch path exists only for the integer lane. The only way to obtain float files is the full-listing bootstrap, which downloads all ~220 files (`fetch_all`) even to repair one.

**Fix:** Either implement a float branch in `action_fetch` that loads `load_float_manifest` and fetches `files` plus `refused_files` by name, or make `main` reject `fetch --lane float` without `--bootstrap` with a clear message.

## Info

### IN-01: Public files carry private planning vocabulary and dangling references

**File:** `src/db_cpu.c:306`, `tests/test_fpu_state.c:355`, `tests/test_fpu_state.c:1177`, `tests/test_system_probe.c:75`, `docs/compiled-guest.md:404`, `docs/compiled-guest.md` (float guest "Build" paragraph), `tests/test_core_bound.py:7`
**Issue:** Committed files say "Phase 19 policy", "recorded in the phase notes", "the next float phase", "the later phase's recorded fallback" and "reserved lines for the next milestone". The "phase notes" are not in the public tree. This conflicts with the project rule that public artifacts stay self-contained. No requirement ID or planning path appears.
**Fix:** Replace with self-contained wording, for example "SR.FD=1 stops as an unsupported instruction until the FPU-disable exception is implemented", and put the open flush-order question in `docs/verification.md`, which already describes it.

### IN-02: Core line limit is duplicated in two places

**File:** `tools/linux_portable.py:35`, `tests/test_core_bound.py:17`
**Issue:** `CORE_LIMIT = 3150` and `STOP = 3150` are separate literals. The test reads the measurement from `linux_portable.py` but compares against its own constant, so one can change without the other.
**Fix:** Import `CORE_LIMIT` from `linux_portable` in `test_core_bound.py`, or add an assert that the two are equal.

### IN-03: Census reads a corpus file twice after hashing it

**File:** `tools/float_census.py:164-171`
**Issue:** `vectors.check_file` hashes the file, then `(corpus / name).read_bytes()` reads it again. A swap between the two reads would feed unverified bytes to the census. Local-tool risk only; the size is rechecked.
**Fix:** Read the bytes once, hash those bytes, and parse them.

### IN-04: The float judging corpus exercises no NaN, enable-bit or PR=1 record

**File:** `tests/fixtures/sh4/vector_float_predictions.json` (`unmatched_rules`), `docs/verification.md` (float lane section)
**Issue:** `enable-bits`, `pr-set`, `sz-pr-set` and `nan-operand-or-result` match zero records. Of 18,000 judged records, 1,121 are admitted, and about 8,900 are excluded because SR.FD is set. The Core's NaN canonicalisation, infinity and overflow handling, and the FPSCR load paths therefore rest on hand-written literals and the model. The docs already say loads of the status register have no admitted corpus evidence. The risk is real but disclosed. My 800,000-pair comparison with the model found no disagreement, which supports the arithmetic.
**Fix:** No code change required. Keep the open-rule wording in `docs/verification.md`, and consider adding a randomized Core-versus-model comparison, including NaN, infinity and denormal operands, as a permanent test.

---

_Reviewed: 2026-12-05_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
