# 21 Linux run 3 test-defect fix

**Defect:** `tests/test_harness.py` ran `check.main` in-process and inherited `DREAMBLAST_TESTS_TIMEOUT_SECONDS=600`
(exported by `tools/linux_portable.py` in the container). The default-bound assertion (`tests_timeout_seconds==180`,
all recorded bounds 180) saw `('tests', 600)` and failed: harness_contract, 1 of 47 portable suites on Linux.

**Fix (commit f91768a):** `controlled_check` removes the variable from the process environment for the run unless the
case passes `tests_timeout=`. The explicit 600 case and the malformed-value refusals (`90`, `901`, `6e2`, empty) now
pass the value through that parameter. Added an inheritance control: with 600 exported in the caller, a full-tier
controlled run must record 180 and every recorded bound must be 180.

**Red run:** the pre-fix file (from HEAD before the fix) run with `DREAMBLAST_TESTS_TIMEOUT_SECONDS=600` fails at line 257
with `[('configure', 180), ('build', 180), ('inventory', 180), ('tests', 600), ('tests', 600)]`. The fixed file passes
with the variable at 600 and unset.

**Audit:** `grep` of tests/, tools/, scripts/ for `TESTS_TIMEOUT`, `tests_timeout`, `stage_timeout`. `test_tier_contract.py`
passes explicit dictionaries to the pure helpers and its one in-process `check.main` call refuses on a stale build
directory before any test stage. `test_linux_portable.py` reads constants and builds its own records. No other suite
inherits the variable; nothing else changed.

**Counts:** no printed control line changed, so the ledger, `LEDGER_PINS` and public figures are unchanged
(tier_contract portable=47 local_toolchain=17, full 64).

**Verification (host, background, headless, no network):**
- `DREAMBLAST_TESTS_TIMEOUT_SECONDS=600 sh scripts/check.sh`: 47/47 portable, 17/17 local, exit 0.
- `sh scripts/check.sh` (default): 47/47 portable, 17/17 local = 64/64, exit 0.
- `python3 -I tests/test_evidence_contract.py --group public`: pass.
