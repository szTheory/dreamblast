---
phase: 15-third-party-judge
reviewed: 2026-12-01T00:00:00Z
depth: standard
files_reviewed: 35
files_reviewed_list:
  - CMakeLists.txt
  - scripts/check-vectors.sh
  - src/db_cpu.c
  - src/db_internal.h
  - src/dreamblast.c
  - tests/vector_judge.c
  - tests/test_vectors.py
  - tests/test_measure.py
  - tests/test_evidence_contract.py
  - tests/test_harness.py
  - tests/test_timer_metadata.py
  - tests/test_paced_metadata.py
  - tests/test_package.py
  - tests/test_scene_qualification.py
  - tests/test_system_metadata.py
  - tests/test_system_probe.c
  - tests/test_system_state.c
  - tests/test_timer_probe.c
  - tests/test_audio_counter.c
  - tests/test_interactive_fixture.py
  - tests/consumer/system.c
  - tools/vectors.py
  - tools/verification.py
  - tools/check.py
  - tools/check_host.py
  - tools/check_interactive_host.py
  - tools/check_paced_host.py
  - tools/compiled_artifact.py
  - tools/interactive_guest.py
  - tools/paced_guest.py
  - tools/measure.py
  - tools/qualify_compiled.py
  - tools/qualify_paced.py
  - tools/throughput.c
  - tools/throughput.py
findings:
  critical: 0
  warning: 5
  info: 5
  total: 10
  necessity: 0
status: issues_found
---

# Phase 15: Code Review Report

**Reviewed:** 2026-12-01
**Depth:** standard
**Files Reviewed:** 35
**Status:** issues_found

## Summary

I found no blocker. I read the whole of `tests/vector_judge.c`, `tools/vectors.py`, `src/db_cpu.c`, `src/db_internal.h`, `scripts/check-vectors.sh` and `tools/throughput.c`. I read the diffs of the other files, plus the old `db_run` (from `1d1e179`) for the decode comparison. I did not build or run anything.

- **C record reader:** it is bounded. The file is checked to be exactly 394000 bytes, and the offsets sum to 788 (4+568+12+176+8+20). Every offset is a compile-time constant below `RECORD_COUNT * RECORD_BYTES`. The fixed arrays (`expected[8]`, `fetch_expected[4]`, `fetch_seen[8]`) are guarded. I found no overflow or alignment problem. `le32` is byte-wise.
- **Decode table:** the rows match the old `if/else` chain, including profile gating and the four slot-illegal system forms. Unsupported is still decided before slot-illegal, as before. `execute_system` refuses before it mutates, as before. The row-overlap probe and the index-equals-rows probe cover the table.
- **Fetch path:** names are checked by regex, so no separator or traversal is possible. The temp file is created beside the destination, then size and hash are checked, and only then does `os.replace` run. Symlinks are refused, and nothing downloaded is executed.

The warnings below are about the strength of the pin, a few gaps in the fetch path, and a few weak or vacuous checks.

## Warnings

### WR-01: The offline pin does not bind the manifest's per-file digests

**File:** `tools/vectors.py:99-122`
**Issue:** `load_manifest` compares `manifest['combined_sha256']` with the `COMBINED_SHA256` constant, but both values are claims in the same file. The combined digest covers all 233 upstream files. The manifest lists only 167 of them, so the 167 entry digests cannot be recomputed into it. A manifest with a swapped entry digest and a matching corpus file passes `verify`, `census` and `judge`. The only binding is the manifest's presence in the source-identity hash and the `stale-vector-manifest` control, which detect change but do not prove the digests are the upstream ones. The check reads as a pin but cannot fail on a doctored entry.
**Fix:** Pin the manifest itself, or pin the 167-entry subset. For example, add a `FILES_SHA256` constant computed with `combined_digest([(e['name'], e['sha256']) for e in files])` and refuse a mismatch in `load_manifest`. Alternatively, store the digests of the 66 omitted files so the full 233-line digest can be recomputed offline.

### WR-02: Bootstrap uses an unvalidated directory in the URL, and redirects are only checked after the fact

**File:** `tools/vectors.py:131-151, 238-248, 251-285`
**Issue:** There are three gaps.
- `split_listing` validates the names but not the directory. The directory comes from the API listing and is not checked against `SAFE_DIRECTORY`. `raw_url` inserts it unquoted, and every file is fetched with it before the combined digest check. `load_manifest` later applies `SAFE_DIRECTORY`, so a bootstrap can write a manifest that its own loader then rejects.
- `https_get` checks `response.geturl().startswith('https://')` only after `urlopen` has followed the redirect. A redirect from https to http has therefore already sent the request. Nothing restricts the host to `raw.githubusercontent.com` or `api.github.com`.
- `bootstrap` creates `build-vectors/bootstrap` and removes `.part-*` from it. Nothing is written there, because `install_verified` writes beside the destination in the corpus directory. This is dead code and gives false assurance about cleanup.
**Fix:** Apply `SAFE_DIRECTORY` to the directory in `split_listing`. Install a custom `HTTPRedirectHandler` that rejects any non-https scheme and any host outside an allow-list. Delete the scratch directory and its `finally` cleanup.

### WR-03: `judge_record` reads an uninitialised result when `db_run` fails before filling it

**File:** `tests/vector_judge.c:436-443`
**Issue:** `db_run_result result;` is not initialised. `db_run` returns `DB_INVALID_ARGUMENT` or `DB_LIMIT_EXCEEDED` without writing `*out`. The condition `status != DB_OK || ...` is then true, and `set_verdict(... result.stop, result.retired)` reads indeterminate values. `loaded` is set and the budget is 4, so this is unreachable today. But the verdict path for a Core refusal is exactly the one this harness exists to report, and the reason would be printed from garbage.
**Fix:** Initialise with `db_run_result result = {0};`, or branch on `status != DB_OK` first and report fixed values.

### WR-04: A vacuous assertion and a loose refusal matcher in the public-text controls

**File:** `tests/test_measure.py:133-134, 138-143`
**Issue:** `assert verify_text.__globals__ is not None` is true for every Python function, so it checks nothing. `refused_as_public_text` accepts any exception whose text contains `public_text`. That includes the `public_text: the public text check did not finish` timeout and `... is missing` refusals, so each of these would be counted as a successful control: a scanner that crashed, timed out, or was absent. `not_public_text` returns True when the call succeeds, so a gate that never runs passes the clean-text half.
**Fix:** Remove the vacuous assert. Require the specific `current public text fails its checks` message in the control, and add a control where the script is missing or times out and must be reported as a different refusal.

### WR-05: `--only` yields a PASS line and exit 0 without coverage or controls, and `check-vectors.sh` forwards arguments

**File:** `tools/vectors.py:643-649`, `scripts/check-vectors.sh:13`
**Issue:** With `--only FORM`, `judge_corpus` returns early with `PASS: vectors judge files=N`. It skips `check_coverage` and the three reject controls. The wrapper script passes `"$@"` to `judge`, so `scripts/check-vectors.sh --only nop` prints a PASS and exits 0. A partial run is indistinguishable by exit code from the full lane, and a log scraper that looks for `PASS: vectors` accepts it.
**Fix:** Print a distinct line such as `PARTIAL: vectors judge files=N coverage and controls not run`, or make the early return exit non-zero. Alternatively, reject `--only` in the wrapper.

## Info

### IN-01: The public-text gate runs the checker from the tree it is checking, and not every acceptance path has it

**File:** `tools/verification.py:33-45`, `tools/check_interactive_host.py`
**Issue:** `require_public_text(root)` executes `root/tests/test_evidence_contract.py`. A tree that edits the scanner passes its own gate. `timeout=60` equals the CTest timeout of that same suite, so a slow machine is refused as `public_text`. `check_interactive_host.py` changed only its `CORE_INPUTS` and has no gate call. If it is an acceptance path, it is outside "every acceptance path checks current public text".
**Fix:** Pin the scanner's digest alongside the ledger pin. Use a longer timeout than the CTest limit.

### IN-02: Ledger pin history is documented as immutable, but nothing enforces it

**File:** `tools/verification.py:388-398`
**Issue:** `validate_ledger_pin` enforces only the last element. The comment says never edit or reorder earlier elements, but any edit to an earlier element, or a new last element, passes as long as it matches the committed bytes. Lines 4 and 5 of the tuple also put two tuples on one line, which suggests a hand merge.
**Fix:** Add a test that checks the pin history against `git show <tag>:tests/required-controls.json` for at least the v0.4 element. Put one tuple per line.

### IN-03: Private cross-unit functions have external linkage in the shipped archive

**File:** `src/db_internal.h:83-88, 126`
**Issue:** `db_resolve_memory`, `db_load_u32`, `db_tmu_fire`, `db_tmu_request`, `db_read_bus`, `db_write_bus` and `db_decode_init` are now global symbols in `libdreamblast_core.a`. The header is private, but the symbols are linkable by any consumer, including the bus-free internal entry points. The alias macros hide the prefix in the unit text, so grepping `resolve_memory` misses the link-level name.
**Fix:** Restrict the symbols with hidden visibility (`-fvisibility=hidden` plus an explicit export of the public `db_*` API), or check them against the public header with a symbol-list test in `test_package.py`.

### IN-04: The mutation lanes mutate only the `.c` files

**File:** `tests/test_timer_metadata.py:460-466`, `CMakeLists.txt` (`_db_core_paths`)
**Issue:** `make_tree` copies `src/db_internal.h` from the repository, unmutated, regardless of `--core`. A mutation anchored in the header (`DB_SR_MASK`, `span_contains`) cannot be expressed, and the lane does not report that the header is excluded.
**Fix:** Pass `src/db_internal.h` through `--core` and `core_text` like the sources, or state the exclusion in the lane output.

### IN-05: The fetch-path tests do not exercise the size cap, redirects or the symlink refusal

**File:** `tests/test_vectors.py:272-281`
**Issue:** Of the fetch path, only the hash mismatch of `install_verified` is covered. `https_get`'s byte cap and non-HTTPS refusal, the `check_file` symlink and FIFO refusals (`O_NOFOLLOW`, `S_ISREG`), and the `destination.is_symlink()` refusal have no control, although the lane's safety claims rest on them.
**Fix:** Add counted controls: a local symlink as the destination and as the corpus file, a FIFO, and an `https_get` with a patched `urlopen` returning cap+1 bytes and one reporting an `http://` final URL.

---

_Reviewed: 2026-12-01_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
