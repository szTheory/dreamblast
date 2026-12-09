# Pre-freeze source and security review

**Reviewed:** 2026-12-04
**Candidate:** `3f78d9a92a18fffa48fac13b880e6f82b8144294`
**Review base:** `9a6851b6997532e3de5d4e0ae3711d0f748ccffb`
**Diff reviewed:** `tests/serial_capture.c`, `README.md`,
`docs/compiled-guest.md`, `docs/verification.md`.

The independent review used separate standards and specification readers. The
specification sources were Plan 18-05, the Phase 18 decisions and the recorded
Linux preflight. The repository standards source was `AGENTS.md`; no separate
contribution or coding-standards document exists.

## Standards

- **Hard violations:** none.
- **Judgement call:** the first candidate repeated the five field comparisons
  already present in `snap_is`. Follow-up `7ef0798` now delegates equality to
  that existing matcher; behavior is unchanged and the duplication is removed.
- **Source/security:** comparing the defined fields is correct and avoids
  depending on unspecified struct padding. No security concern was found.
- Public claims distinguish compiler integration from per-instruction evidence,
  preserve the observed Linux failure and unqualified native lanes, and contain
  no private workspace locators.
- Later documentation-only commits add direct links to the C padding rule,
  portable inventory, affected test and throughput validator. They change
  neither the reviewed test behavior nor the measured claims.

## Specification

- **Accepted:** replace bytewise equality of `db_serial_snapshot` with equality
  of its five defined fields. This is the narrow test-only correction justified
  by the two first-run failures. No Core source, ABI behavior or emulator scope
  changed.
- The docs reconcile the guest images, compiler lane, current vector counts,
  translated Ubuntu result, inactive native lanes and paired-throughput
  contract. They identify the final measurement record destination without
  promoting the one-pair smoke trial to a performance result.
- The exact-artifact portable pass, full Release/sanitizer checks, final GCC and
  Linux runs, A/B result and paced-native observation remain later evidence
  gates; none is claimed as complete here.
- **Source/security concerns:** none.

## Focused retests

- `serial_capture` and `serial_mutation_lane` passed in the fresh Release
  scratch build; CTest reported 2/2 passing in 4.03 seconds.
- `python3 -I tests/test_evidence_contract.py --group public` passed all three
  public-text controls.
- `git diff --check` passed.

The first Linux run remains a recorded failure on its earlier candidate. The
corrected final-source result is still required before qualification; the
review does not convert that attempt into a pass or an unavailable result.
