# Phase 17 Core line budget after B9

## Measured work

The frozen baseline is 1,770 lines across the four tracked Core files, with 63 decoder rows and 38 distinct Core dispatch handler cases. B1 added 17 program-only forms and 113 net lines. B2 added 12 program-only forms and 62 net lines. B3 added 17 program-only forms and 103 net lines. B4 added 12 program-only forms and 76 net lines. B5 added 7 program-only forms and 44 net lines, including private MACH/MACL storage and initialization. B6 added 8 program-only forms and 39 net lines. B7 added 14 program-only forms and 61 net lines, including private GBR storage and reset. B8 added 3 program-only forms and 19 net lines. B9 added PREF as one program-only form in 7 net lines; the other eight B9 forms remain explicit tested-unsupported stops. The live Core is 2,294 lines, a net increase of 524 lines, with 154 rows and 74 distinct dispatch handler cases. B3 through B9 each group their family semantics in one dispatch case. The public API is unchanged.

B1 measured 113 lines for 17 forms (6.65 lines per form). B2 measured 62 lines for 12 forms (5.17 lines per form). B3 measured 103 lines for 17 forms (6.06 lines per form). B4 measured 76 lines for 12 forms (6.33 lines per form). B5 measured 44 lines for 7 forms (6.29 lines per form). B6 measured 39 lines for 8 forms (4.88 lines per form). B7 measured 61 lines for 14 forms (4.36 lines per form). B8 measured 19 lines for 3 forms (6.33 lines per form). B9 measured 7 lines for PREF; all other B9 forms were stopped without a Core row.

| Core file | Baseline lines | Current lines | Change |
|---|---:|---:|---:|
| `include/dreamblast/dreamblast.h` | 172 | 172 | 0 |
| `src/db_cpu.c` | 612 | 1,134 | +522 |
| `src/db_internal.h` | 160 | 160 | 0 |
| `src/dreamblast.c` | 826 | 828 | +2 |
| **Total** | **1,770** | **2,294** | **+524** |

## Projection and continuation gate

B9 completes the frozen 109-form census. PREF is admitted in the program profile from the prewritten Renesas manual route: RAM hints advance PC and retirement once without state or data-bus changes, while store-queue addresses stop before mutation. All eight other B9 candidates retain tested-unsupported routes. Across the six B9 vector files, all 3,000 records were input-censused: 1,753 admitted and 1,247 excluded (494 privileged-in-user, 486 address-in-user and 267 unaligned-data). Those six files are census-only. PREF has no file and remains the one unjudged no-file form; the two MAC forms also have no files. The full offline result judge passes 151 registered files with 57,897 admitted and 17,603 excluded records.

The live Core is 2,294 lines, with no remaining Phase 17 implementation projection. Adding the reserved 50 Phase 18 lines gives 2,344, leaving 123 lines under the 2,467 Phase 17 tripwire and 173 under the 2,517 hard stop. B5's two unreliable STS result files remain manual-routed and covered by direct guest checks. All B6 candidates use offline vectors, with 2,523 admitted and 1,477 input-only alignment exclusions across eight files. All B7 candidates use offline vectors, with 4,965 admitted and 2,035 input-only alignment exclusions across fourteen files.

The Phase 17 line gate passes. No further Phase 17 Core family remains; stop before Phase 18. The 50-line reserve remains intact.

```budget-json
{
  "schema": 1,
  "measured_stage": "B9",
  "baseline_core_lines": 1770,
  "baseline_row_count": 63,
  "baseline_handler_cases": 38,
  "current_core_lines": 2294,
  "current_row_count": 154,
  "current_handler_cases": 74,
  "new_program_forms": 91,
  "new_decode_rows": 91,
  "new_handler_cases": 36,
  "public_api_lines_delta": 0,
  "per_file_lines": [
    {
      "path": "include/dreamblast/dreamblast.h",
      "baseline": 172,
      "current": 172,
      "delta": 0
    },
    {
      "path": "src/db_cpu.c",
      "baseline": 612,
      "current": 1134,
      "delta": 522
    },
    {
      "path": "src/db_internal.h",
      "baseline": 160,
      "current": 160,
      "delta": 0
    },
    {
      "path": "src/dreamblast.c",
      "baseline": 826,
      "current": 828,
      "delta": 2
    }
  ],
  "projection": {
    "density": {
      "mode": "uniform-b1-density-ceil",
      "growth_lines": 113,
      "forms": 17,
      "basis_revision": "a36a03d92655a557f5a1c1fda30b8ff09cef58cf",
      "basis_sha256": "cc40ee7d74b095788fe2318641f86074e78ef378acd6f6185a4a41ce9fe18eab"
    },
    "early_remaining_forms": 0,
    "early_remaining_upper_lines": 0,
    "early_phase_total": 2294,
    "early_with_reserve": 2344,
    "raw_tail_forms": 0,
    "raw_tail_upper_lines": 0,
    "raw_phase_total": 2294,
    "raw_with_reserve": 2344,
    "authorized_stops": [
      "mac-l",
      "mac-w",
      "sleep",
      "ldc-sgr",
      "ldc-l-sgr"
    ],
    "post_stop_tail_forms": 0,
    "post_stop_tail_upper_lines": 0,
    "post_stop_phase_total": 2294,
    "post_stop_with_reserve": 2344,
    "phase17_tripwire": 2467,
    "hard_stop": 2517,
    "phase18_reserve": 50
  }
}
```
