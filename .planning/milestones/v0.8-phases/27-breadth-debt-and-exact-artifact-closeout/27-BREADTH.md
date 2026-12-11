# Phase 27 Breadth Evidence (VER-04)

This record qualifies the canonical check at the current tree and records the
inventory, the five loader suites, the mechanical derivations and the evidence
hashes. It is a planning record only; no product file is changed.

## Canonical full check

Run: `DREAMBLAST_BUILD_DIR=build-p27-breadth sh scripts/check.sh`
(default 180 s tests-stage bound; no timeout override).

```
PASS: fresh executed evidence validated; timings in build-local evidence/check.json
```

`build-p27-breadth/evidence/check.json` records outcome `passed`, tier `full`
and configuration `Release`. Its `executed` list is exactly the 78-name
`required` array of `tests/required-suites.json`, so the executed set equals the
required set (78 names, no extras, no omissions).

## Inventory

Re-derived from `tests/required-suites.json` and asserted by `tier_contract`:

- required: 78
- portable: 56
- local-toolchain: 22

```
PASS: tier_contract portable=56 local_toolchain=22 controls=31/31 rejected configure=portable:56 full:78
```

## Five loader suites

| Suite | Tier |
|-------|------|
| `elf_loader_state` | portable |
| `elf_loader_provenance` | portable |
| `elf_loader_bound` | portable |
| `elf_mutation_lane` | portable |
| `elf_consumer_contract` | local-toolchain |

All five appear in the check's `executed` list.

## Mechanical derivations

Provenance, derived from the final `dbelf_reason` enum and the case tables:

```
PASS: elf_loader_provenance reasons=25 refusal_rows=26 positive_rows=10 mutants=14 stub_rows=17 stub_sha=4df74e79f0d8 stub_controls=7 scans=clean
```

Loader mutation lane:

```
PASS: elf_mutation_lane baseline=pass killed=14/14 self-controls=8/8
```

Loader and live Core line totals:

```
PASS: loader_bound lines=314 stop=350 warn=315 core=3047 core_stop=3500
```

Sweeps (header-byte, program-header-byte, and truncation refusal/valid-prefix):

```
GROUP sweep pass checks=1409
```

## Ledger pin

`validate_ledger_pin` over the raw bytes of `tests/required-controls.json`
returns `8db5dfb7d8281abdcb53de24f1b41b53de55b2cc035213296dc87e20c2d9c5a3` for
636 entries.

## Evidence hashes

CHECK.JSON SHA256: 121193f1a94e9b2958735930b2164ceb168d438e4a04597df06586c3eea7afd6
JUNIT SHA256: 1b086d6ae6083a11fbfcdc7e657309aab639a3bbf96a31067839c5b31fb47d29

## Inventory registration provenance

The four portable loader suites were registered by
`379fc648c1c1d0f7295c1480461311d26742e062`
(`feat(25-03): register the four loader suites and settle the canonical inventory`,
the 77-suite commit). The local `elf_consumer_contract` was registered by
`fd6059a57d447b45923824b0bdc0aa1af9344e05`
(`test(26-03): register elf_consumer_contract and complete the 78-suite inventory`,
the 78-suite commit).

Each registration commit contains all six coordinated files:

- `CMakeLists.txt`
- `docs/verification.md`
- `tests/required-controls.json`
- `tests/required-suites.json`
- `tests/test_scene_qualification.py`
- `tools/verification.py`

Ledger-pin confirmation: `validate_ledger_pin` over the raw bytes of
`tests/required-controls.json` returns
`8db5dfb7d8281abdcb53de24f1b41b53de55b2cc035213296dc87e20c2d9c5a3` for 636
entries. The inventory was completed by coordinated one-commit edits, not ad hoc
suite additions.
