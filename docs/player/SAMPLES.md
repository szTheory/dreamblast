# Sample images and rights

The player tarball ships two original, project-authored assets. Neither
contains third-party, Sega or retail content.

## Test card

| Field | Value |
|---|---|
| File | `samples/testcard.bin` |
| Size | 284 bytes |
| SHA-256 | `50580e9066287ee5f337f7392f0bb1ebd2a8b333280030c7a221590161d07fc1` |
| What it is | Original eight-bar SH-4 flat scene image |
| Source | `tests/test_pvr_test_card.c` |
| Encoder | `tools/encode_pvr_test_card.py` |
| Expected frame | `samples/testcard-frame.bin` |
| Expected frame size | 153,600 bytes |
| Expected frame SHA-256 | `2b74b7d8c318ca7fef8a4692e9df1e56de7086ea8db0cff2f06fab55a4433c7e` |
| Expected frame generator | `tools/test_card_oracle.py` |
| License | Apache-2.0 |
| Redistribution | `owner-authorized-2026-12-10`, reaffirmed 2026-12-11 |

The test card is a bounded flat image for the scene profile. The expected frame
is the independent RGB565 frame the player must copy; the player's `--self-test`
compares the two.

## Motion card

| Field | Value |
|---|---|
| File | `test-motion.bin` (libretro bundle) |
| Size | 248 bytes |
| SHA-256 | `042d6e6420a592b3c7e532127fa14dd52117d185fdb097a94213b527af605df2` |
| What it is | Original motion card for the libretro path |
| Source | `tests/consumer/motion.c` |
| Manifest | `tests/fixtures/sh4/compiled_motion.json` |
| License | Apache-2.0 |
| Redistribution | `owner-authorized-2026-12-11` |

The motion card steps a bar left to right and is used by the libretro runbook to
check the whole path. It is not shipped in the player tarball.

## Rights statement

Both assets are original Dreamblast project content. They are not derived from
Sega firmware, BIOS, game, SDK, font or art. Redistribution is authorized under
the project's Apache-2.0 license for the dates recorded above.
