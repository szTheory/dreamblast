# Phase 29 Plan 01: Canonical Inventory and Control-Ledger Pin

**POINT-IN-TIME:** This record states the canonical inventory and the control-ledger pin as
of plan 29-01. Plan 29-02's IN-11 re-pin changes the control ledger, so the digest and entry
count below are superseded. The enforced pin is the last `LEDGER_PINS` element in
`tools/verification.py` after that re-pin, not the value recorded here.

## Canonical inventory

The live `tests/required-suites.json` holds:

| Tier | Count |
|---|---:|
| required (total) | 80 |
| portable | 58 |
| local-toolchain | 22 |

The two tiers partition the required list: the union of the 58 portable and 22
local-toolchain names equals the 80 required names, and the two arrays are disjoint.

Both Phase 28 test-card suites are in `required` and in `portable`:

- `pvr_test_card_provenance`
- `pvr_test_card_contract`

## Control-ledger pin (point-in-time)

| Field | Value |
|---|---|
| ledger | `tests/required-controls.json` |
| raw SHA-256 | `cb5e4b747ae44a2a69e01cec3327fd373078fc9ee04b8010a02e38b3eef9c074` |
| entries | 659 |
| enforced by | the last `LEDGER_PINS` element in `tools/verification.py` |

The last `LEDGER_PINS` element matches the raw ledger bytes and the entry count, so
`validate_ledger_pin` accepts the committed ledger.

## Pin sites verified

| Site | Live value |
|---|---|
| `tests/required-suites.json` | `required` 80, `portable` 58, `local_toolchain` 22; both test-card suites in `required` and `portable` |
| `tools/verification.py` `LEDGER_PINS` | last element `cb5e4b74…c074` with 659 entries |
| `docs/verification.md` | `The current required inventory contains 80 suites: 58 portable and 22 local-toolchain.` |
| `tests/test_scene_qualification.py` | asserts 80 required, 58 portable, 22 local-toolchain and the tier partition |
| `CMakeLists.txt` | registers `pvr_test_card_provenance` and `pvr_test_card_contract`; both are in the 60-second `TIMEOUT` property |

No pin site disagreed, so no pinned file changed in this plan and no implementation/test
commit is needed.

## Commands used

```sh
python3 -I -c 'import json; p=json.load(open("tests/required-suites.json")); print(len(p["required"]), len(p["portable"]), len(p["local_toolchain"]))'
python3 -I -c 'import json,hashlib,runpy; b=open("tests/required-controls.json","rb").read(); v=runpy.run_path("tools/verification.py"); print(hashlib.sha256(b).hexdigest(), len(json.loads(b)["entries"]), v["LEDGER_PINS"][-1])'
grep -n "pvr_test_card" CMakeLists.txt
python3 -I tests/test_scene_qualification.py
```
