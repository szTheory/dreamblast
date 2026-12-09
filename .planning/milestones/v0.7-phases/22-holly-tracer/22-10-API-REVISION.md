# Phase 22 API revision decision

Date: 2026-12-05. Phase base: ff992ec.

## Evidence

- `git diff --stat ff992ec -- include` is empty. No public header changed in the phase.
- Header digest pin: `python3 -I tests/test_float_pins.py --group all --stage auto` prints
  `PASS: float_pins rows=20 anchors=45 words=6 source=6 api=2 controls=36`.
- Revision constant read from `include/dreamblast/dreamblast.h`: `DB_API_REVISION UINT32_C(6)`.
- `CORE_LIMIT` in `tools/linux_portable.py`: no change since the phase base (zero diff lines naming it).

## New private symbols

The private video profile id string and the private Holly and SPG struct fields in `src/`. None is
declared in `include/`.

## Decision

The public API revision stays 6. No public struct, function, constant or documented behaviour of an
existing profile changed; the video profile is reachable only through a private id string that the
public header does not list.

## Conditional owner path

Not triggered: the include diff is empty and the digest pin passes, so no blocking decision on
revision 7 was needed. The consumer-visible consequence is none.
