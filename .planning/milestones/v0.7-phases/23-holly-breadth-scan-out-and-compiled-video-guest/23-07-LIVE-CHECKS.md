# 23-07 live checks that compare an API revision with a literal

Gate command (case-insensitive, over tools and tests):

    git grep -n -i -E 'api.?revision.*(!=|==) *6' -- 'tools/*.py' 'tests/*.py'

Gate rule: every hit must have a line `ALLOW <path>:<line> historical <reason>` below; a git grep return code other
than 0 or 1 refuses.

Result at the end of plan 23-07: git grep returned 1 (no hits), so there is no ALLOW line.

## Live checks that now follow the header (`header_api_revision` in tools/verification.py)

- tools/verification.py classify (fresh diagnostic record), API_REVISION
- tools/measure.py validate_benchmark and validate_sample (fresh benchmark record), report writer
- tools/check_host.py API_REVISION: scene replay summary, success report, replay metadata, replay record, run record,
  production smoke, installed-revision observation label
- tools/check_interactive_host.py: native report and bundle smoke record
- tools/check_paced_host.py: native report
- tools/qualify_compiled.py: production smoke record (via check_host.API_REVISION)
- tools/throughput.py sample: already took the helper value; it now reads the header

## Historical comparisons that keep a literal revision, outside the gate pattern

- tools/throughput.py run_comparison: the closing comparison of the two recorded milestone runs (baseline revision 5,
  final revision 6). The comparison is a historical pairing of recorded runs, not a check of a fresh run against the
  current build, so it does not follow the header. It does not match the gate pattern (the compared names are
  baseline_revision and final_revision), so it needs no ALLOW line; the code comment records the reason.
- tests/test_throughput.py: revisions 5 and 6 stated by the recorded comparison fixtures.
- tests/test_core_bound.py, tests/test_float_pins.py: they parse the header themselves and compare with the revision
  a record states; they do not hard-code 6 in a comparison matching the gate pattern.
