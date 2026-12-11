# Phase 28: Visible Result: Native Scene Host and PVR Test Card - Discussion Log

> **Audit trail only.** Do not use as input to planning, research, or execution agents.
> Decisions are captured in CONTEXT.md — this log preserves the alternatives considered.

**Date:** 2026-12-10
**Phase:** 28-visible-result-native-scene-host-and-pvr-test-card
**Areas discussed:** Evidence structure, Visible run and card appearance

---

## Evidence structure

| Option | Description | Selected |
|--------|-------------|----------|
| Provenance + contract pair | Two suites: admission (source, encoder, digest, rights) and behavior (frame, registers, negative controls). Inventory 80 = 58 + 22. | ✓ |
| One combined suite | A single suite covering admission and behavior. Inventory 79 = 57 + 22. | |

**User's choice:** Provenance + contract pair (Recommended).
**Notes:** Matches the scene and interactive fixture pattern; the count is pinned in several coordinated files.

---

## Visible run and card appearance

| Option | Description | Selected |
|--------|-------------|----------|
| Existing host only | Show the 484-byte interactive guest frame only; the test card is proved by the automated lane. | |
| Existing host, then test card | Show the existing host, then the new card in the test-card host. | ✓ |
| Owner-initiated open | The owner starts the app; the agent builds and prepares. | ✓ |
| Agent-launched, bounded | The agent launches in the foreground, announced and bounded, stops by PID. | |
| SMPTE-style order | White, yellow, cyan, green, magenta, red, blue, black. | ✓ |
| RGB-first order | Red, green, blue, white, cyan, magenta, yellow, black. | |

**User's choice:** "Follow your recommendations" for what to show; "You decide" for launch mode and palette.
**Notes:** Resolved to showing both targets, owner-initiated `open`, and the SMPTE-style palette. The owner observation stays separate from qualification.

---

## Decided autonomously

[auto] [Fixture] — Q: "New original guest or modify an existing one?" → Selected: "New word-listing test card; existing guests untouched" (reversible technical — new files)
[auto] [Fixture] — Q: "Word listing or compiled C?" → Selected: "Word listing with a stdlib encoder" (reversible technical — one source and one encoder)
[auto] [Fixture] — Q: "Pad the guest to 484 bytes?" → Selected: "No; descriptor carries the exact even byte count" (reversible technical — manifest field)
[auto] [Pattern] — Q: "Fill width and instruction?" → Selected: "MOV.L 32-bit stores, full-width rows, 30 rows per bar" (reversible technical — internal instruction choice)
[auto] [Pattern] — Q: "Sentinel?" → Selected: "Nonzero 0x7E57 at (319,239), written last" (reversible technical — one frozen value)
[auto] [Registers] — Q: "Register tuple?" → Selected: "FB_CFG_1=5, FB_CFG_2=9, FB_SIZE=0x0013BC9F, aligned in-VRAM FB_ADDR, enable last" (reversible technical — matches existing evidence)
[auto] [Oracle] — Q: "Proof shape?" → Selected: "Full-frame byte compare; descriptor including vram_offset; SHA-256 secondary" (reversible technical — one script and test)
[auto] [Oracle] — Q: "Independence guards?" → Selected: "No expected digest in guest source; generator reads only the spec; literal probes asserted" (reversible technical — test-only)
[auto] [Rights] — Q: "Fixture rights posture?" → Selected: "original-local-authorized / not-authorized-pending-owner-decision" (reversible technical — JSON metadata)
[auto] [Host] — Q: "Which host target?" → Selected: "New optional dreamblast-testcard-host with its own descriptor trio" (reversible technical — new target)
[auto] [Host] — Q: "Native driver shape?" → Selected: "New check_test_card_host.py importing proven validators" (reversible technical — new file)
[auto] [Host] — Q: "Audio smoke?" → Selected: "Keep the Audio Queue silent; test-card smoke does not require callback consumption" (reversible technical — one branch)
[auto] [Host] — Q: "Capture policy?" → Selected: "Bounded full-frame provider read with probe-pixel fallback; unavailable is never a pass" (reversible technical — driver policy)
[auto] [Evidence] — Q: "Refresh timing?" → Selected: "Refresh the native record once at FINAL REF after the host freeze" (reversible technical — evidence file)
[auto] [Core] — Q: "Any Core, loader or API change?" → Selected: "None; Core 3,047/3,500, loader 333/350, revision 8" (reversible technical — enforced by existing suites)

## Claude's Discretion

- Exact frozen palette words, probe coordinates beyond the sentinel, first-mismatch diagnostic wording, and which negative-control mutants are cheapest.
- Plan decomposition and ordering of host-target versus native-lane work.

## Deferred Ideas

- Second `FB_ADDR` control run, 1-pixel border, auto-exit `--run-ms` — omitted unless free.
- Any PVR/TA rendering, scan-out, frame-rate or hardware-accuracy claim.
- Publishing, pushing, merging or releasing.
