# Phase 15 link audit

Audit of the Sega developer documents and the Yamaha audio manual that public files linked. Reading of the replacement sources was done as agent research of the cited public pages at their pinned commits: no project tool made a network request, no request carried project, user or contact details, and no text or code from a replacement source was copied into the repository.

## Universe

The universe is every distinct URL on the hosts segaretro.org (with or without www) or manuals.plus found by `git grep` over the tracked files at the base commit, outside `.planning/phases/15-third-party-judge/` (that directory only quotes host names), normalised to scheme https, no www, no trailing full stop and percent-encoding kept, plus every distinct URL under `github.com/mamedev/mame/blob/master/`. It held 10 URLs at the base commit: 9 vendor-host URLs (2 with a public location, 7 only in planning files) and 1 unpinned MAME URL. Planning-only links stay in history; only public files changed.

universe-base=1aeb4e40e1729b61a2a2198b8880bcab906832eb

## Replacement sources (pinned)

| Source | Commit | Files read |
|---|---|---|
| KallistiOS (community) | 38aeee7e9b4e9ad764c4f82a287edee8d228b355 | `kernel/arch/dreamcast/include/dc/maple.h`, `hardware/maple/maple_queue.c`, `hardware/maple/maple_utils.c`, `hardware/maple/controller.c`, `include/dc/maple/controller.h`, `sound/arm/aica.c` |
| Flycast (emulator) | 12a7f18b81c0c7dc2e52c29b6615c7fe0d496ee5 | `core/hw/maple/maple_devs.cpp`, `core/hw/aica/sgc_if.cpp` |
| MAME (emulator) | 7fda042a7c8424fcbce57d070d0c844e65e0635e | `src/devices/sound/aica.cpp` |

Grade: all three are community or emulator sources, lower than the manufacturer documents. They are not hardware evidence. They are also not fully independent of the vendor documents: the Flycast sound code credits a third-party library for part of its filter code, so it may rest on the official specification indirectly. A pass on a value in these sources shows agreement between sources, not hardware behavior.

## Values read in the replacement sources

| Value | Source and observation |
|---|---|
| Maple request words and response header | KallistiOS `maple_queue.c` composes the length and port word, the receive address word and the command, address and length word; `maple.h` defines the data-transfer response code 8 and the condition request code 9 |
| Function bytes | KallistiOS `maple.h` defines the controller function code `0x01000000` |
| Button bits and mask | KallistiOS `controller.h` defines the button bits (C at bit 0, B bit 1, A bit 2, start bit 3, up, down, left, right, Z, Y, X, D, then the second pad) |
| Active-low | KallistiOS `controller.c` inverts the raw button word and masks it to 16 bits |
| Trigger order | KallistiOS `controller.c` raw record holds the right trigger before the left trigger; Flycast `maple_devs.cpp` returns the right trigger for axis index 0 and the left for index 1 |
| Centre value 128 | KallistiOS `controller.c` subtracts 128 from the raw stick bytes |
| Unused axes `80 80` | Flycast `maple_devs.cpp` returns 0x80 for an unused axis |
| Key-rate-scaling value 15 | Flycast `sgc_if.cpp` applies rate scaling only when the value is below 15; MAME `aica.cpp` skips it when the value is 15 |
| Filter-through values (quality 4, all five filter levels at or above 0x1ff8) | Flycast `sgc_if.cpp` activates the filter only when a level is below 0x1ff8 or the quality differs from 4; KallistiOS `aica.c` writes quality 4 |
| Even start address | Flycast `sgc_if.cpp` clears the lowest bit of the start address for 16-bit samples |
| Half-open end | Flycast `sgc_if.cpp` wraps or stops when the sample position reaches the end address; MAME `aica.cpp` wraps at the same condition (read at its loop handling) |
| Key-on, loop addresses, pitch, attack and release rates, send, pan, master volume | KallistiOS `aica.c` |
| Zero decay level | A guest choice; no source needed |

## Rows

One row per URL of the universe, sorted.

| URL | Locations | Values resting on it | Disposition | Gap label |
|---|---|---|---|---|
| https://github.com/mamedev/mame/blob/master/src/devices/sound/aica.cpp | public: `docs/verification.md`; planning: three research notes | Key-rate-scaling value, loop end agreement | Pinned to commit 7fda042a7c8424fcbce57d070d0c844e65e0635e in public text; labelled emulator grade; planning links stay in history | none |
| https://manuals.plus/m/d260f79355dbff7664bdab58c9b8c9bc4b04fa272fdfc7c933ea28a47a167836.pdf | public: `README.md`, `docs/verification.md`, `tests/fixtures/sh4/interactive.json`, `tests/test_interactive_fixture.py`; planning: five research notes | Filter-through values, loop addresses, total-level location | Replaced publicly by KallistiOS `aica.c`, Flycast `sgc_if.cpp` and MAME `aica.cpp` at their pinned commits; planning links stay in history | The total-level location at offset 0x20 rested on this manual alone: the zero requirement there is labelled in `README.md` and `docs/verification.md` as a second must-be-zero refusal with no cited source. No code and no check changed for it. |
| https://segaretro.org/Dreamcast_official_documentation | planning only: one research note | none | planning only, kept in history | none |
| https://segaretro.org/images/0/0e/01_sdhwr100e.pdf | public: `docs/verification.md`; planning: five research notes | Maple request words, response header, function bytes, button bits and mask, active-low, trigger order, centre value | Replaced publicly by the KallistiOS Maple sources and, for the unused axes, Flycast `maple_devs.cpp`, at their pinned commits; planning links stay in history | none |
| https://segaretro.org/images/6/62/Holly_int990310_e.pdf | planning only: two research notes | none | planning only, kept in history | none |
| https://segaretro.org/images/7/78/DreamcastDevBoxSystemArchitecture.pdf | planning only: five research notes | none (guest buffer addresses are free RAM choices) | planning only, kept in history | none |
| https://segaretro.org/images/8/82/Holly_TA%26CORE_e.pdf | planning only: one research note | none | planning only, kept in history | none |
| https://segaretro.org/images/8/8b/Dreamcast_Hardware_Specification_Outline.pdf | planning only: three planning and research notes | none | planning only, kept in history | none |
| https://segaretro.org/images/d/dc/SH4_limit990311_e.pdf | planning only: one research note | none (the timer ratio is declared synthetic) | planning only, kept in history | none |
| https://segaretro.org/images/d/de/AICA_E.pdf | planning only: two research notes | none | planning only, kept in history | none |

## Interactive manifest digest

`interactive_provenance` was run once after the reference list and the expected record were edited and before the digest was changed; it failed with `reviewed interactive manifest changed`. The reviewed canonical digest was then set to the new value, and the suite passes.

- Old reviewed digest: a70b67dcc715fdc874bb595c9180074e7f6ff017df497b79d698c1d9562261e3
- New reviewed digest: 98838e178e7353dad512f5b19503a2f0a07bed6bd5efc96bbe3207e9652bc1ae
- The manifest reference list now names Flycast `maple_devs.cpp` and `sgc_if.cpp` and the pinned MAME file in place of the audio manual link.
