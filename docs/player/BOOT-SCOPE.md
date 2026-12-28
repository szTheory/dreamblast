# Dreamblast boot scope for @TAG@

This scope describes release @TAG@; a copy read in the source tree shows a
placeholder there.

Retail games do not boot. Nothing in this release is a Dreamcast console
frontend or uses a BIOS.

Sections 1 to 8 describe the direct-load test player, @TAG@, Linux x86_64. It is a
bounded test player built from the Dreamblast emulator core. It does not boot Dreamcast software,
open disc images or use a BIOS. It is not a Dreamcast console frontend. The
libretro core runs the same scene profile and, in addition, boots a generated
synthetic `.gdi` disc to a host-drawn status frame with no guest video; it runs
no retail game. The one retail-shaped disc boot in this release is in the
installed SDK, described in section 9.

The libretro core boots a generated synthetic .gdi disc to a host-drawn status frame with no guest video and runs no retail game; the standalone player refuses disc images.


## 1. What this is

The player loads one original, bounded SH-4 flat scene image, runs it under the
direct-load scene profile and presents a single 320x240 RGB565 frame. It is a
local test host for direct-load images, not a retail emulator and not a
Dreamcast console frontend.

## 2. Supported inputs

The only supported input is a flat `.bin` scene image within the 65,536-byte
bound:

- 2 to 65,536 bytes.
- Even byte length.
- Little-endian SH-4 instructions and data.
- Loaded at `0x8c010000` with entry `0x8c010000` under the scene profile.

The scene profile is 16 MiB RAM at `0x8c000000`, 8 MiB VRAM at `0xa5000000`,
stack `0x8cfffffc`, 320x240 RGB565 with a 640-byte stride and a 153,600-byte
frame. The admitted PVR framebuffer registers are FB_CFG_1 `0xa05f8044`,
FB_CFG_2 `0xa05f8048`, FB_ADDR `0xa05f8050` and FB_SIZE `0xa05f805c`.

A malformed ELF is refused with an `elf_<reason>` token (for example
`elf_too_small`, `elf_bad_magic` or `elf_capacity`) and a file offset. A
well-formed ELF is refused with `elf_profile_unsupported`: the ELF profile has
no framebuffer in this player, so this player is flat-only. The standalone ES-DE
registration lists only `.bin .BIN`, so a disc image is never offered to the
player.

Disc containers are refused by extension before the file is opened: `.gdi`,
`.cdi`, `.iso`, `.chd` and `.cue` are not supported. The player also refuses a
file that is missing, unreadable, not a regular file, empty, odd-length, larger
than the bound, or that grows while it is being read.

## 3. Explicitly unsupported

The player does not support:

- BIOS, firmware and boot ROMs.
- Disc containers: GDI, CDI, ISO, CHD and CUE.
- GD-ROM access.
- The KOS runtime.
- PVR, TA and 3D rendering.
- Scan-out and VBlank behavior.
- Retail Dreamcast games.
- NAOMI, NAOMI 2 and Atomiswave.

The libretro core runs the same scene profile and adds the synthetic-disc boot
described above; it supports nothing else in this list.
- VMU persistent media and saves.
- A general controller bus.
- Audio output.
- Hardware accuracy, performance and frame-rate claims.

## 4. What was tested

- The player and core build in a pinned `ubuntu:22.04` amd64 container with
  CMake 3.28.3 and a source-built SDL2 2.30.11.
- The maximum required glibc symbol is at or below `GLIBC_2.35`; the player
  links only `libSDL2-2.0.so.0` and `libc.so.6` and carries no RPATH.
- The headless `--self-test` frame proof passes against the shipped 284-byte
  test card and the independent 153,600-byte expected frame.
- The package check, run locally, compares the tarballs of two clean builds
  byte for byte. The
  release-level `SHA256SUMS` verifies each downloaded tarball with
  `sha256sum --ignore-missing -c SHA256SUMS`, and the player bundle carries its
  own `SHA256SUMS` over the extracted members.

## 5. What is not qualified

For the player, Steam Deck hardware is not qualified unless the release records
an observation at the exact artifact hash. The core's observation below is not a
player observation.

The libretro core has a partial local-package observation only: Flatpak RetroArch 1.22.2
on a Steam Deck, with the disc folder granted, read a generated
five-track `.gdi` and its sibling track files and returned marker
`f8df6776680d2bf4a5891e355ff27636`; an empty `.gdi` refused with
`disc_gdi_syntax`; and the disc oracle passed in the same sandbox against the
exact staged core, including the returned frame and the `unsupported_opcode`
stopped frame. The v0.12 local-package observation above is the only Deck
observation; the published v0.13 bytes were not observed on Deck. In Gaming Mode the
returned frame and the footer were observed on that local package, and the log
records `SET_MESSAGE_EXT` with the same serial, so delivery is confirmed while
the popup's visibility is not observed. The published route is the unchanged
non-Flatpak path.

Other than that partial observation, other distributions, gamepad models,
physical display output, audio, performance, hardware accuracy and retail
compatibility are not qualified.

## 6. Exit codes

| Code | Meaning |
|---:|---|
| 0 | Success, including a passing self-test. |
| 1 | Self-test frame mismatch. |
| 2 | Usage error (bad arguments, unknown option). |
| 3 | Input refused (extension, size, malformed image, unsupported profile). |
| 4 | I/O error while opening or reading the image. |
| 5 | SDL, initialization or internal failure. |
| 70 | Evidence or report problem. |
| 77 | Display unavailable. |

Codes 0, 2, 3, 4, 5 and 77 are the user-facing outcomes. Codes 1 and 70 are
self-test and evidence outcomes.

## 7. Rights and provenance

- The player code is Apache-2.0; `LICENSE` carries the full text with
  "Copyright 2026 Dreamblast contributors".
- SDL2 is zlib-licensed and is not bundled; `THIRD-PARTY-NOTICES.md` reproduces
  its notice.
- The 284-byte test card and its expected frame are original project assets,
  authorized for redistribution under Apache-2.0 on 2026-12-10; see
  `SAMPLES.md`.
- The artifact contains no Sega firmware, BIOS, game, SDK, font or art content.
  Dreamcast is a trademark of Sega Corporation; this project is not affiliated
  with or endorsed by Sega.

## 8. Security and privacy

The player reads one user-supplied file with a fixed size bound. It has no
network access, no shell, no child processes, no plugins and no durable writes
of its own; it writes a file only when you explicitly name one with `--report`
or `--frame-out`. It prints no absolute host paths and no environment variables.
It is not a sandbox:
the Core runs in the player's process, so do not run images from untrusted sources.

## 9. Installed SDK disc boot (experimental)

The SDK tarball installs a host disc unit: the CMake target `Dreamblast::disc`
(component `disc`), the header `dreamblast/dreamblast_disc.h` and the command
`dreamblast-disc-boot`. The guest runs under the `dreamcast-hle-disc-boot`
profile. The player loads no discs; the libretro core boots generated
synthetic discs as described in section 1.

**Supported inputs.** A GDI (`--disc PATH`), or a plain ISO or raw image at an
explicit base address (`--iso PATH` or `--raw PATH`, each with `--base-lba N`).
Only synthetic discs generated by this project are qualified. The guest reaches
the drive through the GD-ROM BIOS vectors (vector 0x8C0000BC) and polled G1
PIO.

**What is not there.** CDI and CHD images, a real BIOS, DMA, CD audio, security
commands, other BIOS vectors, and disc loading in the player. Execution starts at the boot file (0x8C010000), not at the bootstrap in
the boot sector as hardware does. The largest boot file is 4,161,536 bytes.

Retail games do not boot, and no retail disc or image is expected to run.

**What was tested.** The release workflow boots a generated disc with the
command taken from the SDK tarball it publishes and with a consumer program
built against the unpacked SDK.

**Real-BIOS probe profile (experimental, build-gated).** A separate profile runs
a retail-shaped disc with a real BIOS image and a flash image. It is compiled
only when the build sets `DREAMBLAST_ENABLE_RETAIL_PROBE`; a default build
refuses `--bios`. The profile runs the BIOS from `0xA0000000` with a 2 MiB boot
ROM and a 128 KiB flash, records a fixed stage ladder and the first failure, and
writes an index-only private report and a ranked backlog. It needs an owner BIOS,
flash and disc, so the lane is owner-local: it is unavailable in CI and is never
a CI pass. The profile adds the build-gated real-BIOS boot path and the ranked
probe harness; on the staged retail title it reaches PVR-init and stops there,
so the license-screen bar is not reached, and the measured next first stop is
the unimplemented SH-4 FSCA instruction. Generated
synthetic firmware and discs are the CI proof.

**Command exit codes.** 0 the guest returned, 3 the disc or arguments were
refused, 4 the guest stopped, including budget exhaustion, 5 harness failure.

**Untrusted images.** Disc bytes are parsed with fixed bounds. The unit is not a sandbox:
it runs in the host process and follows the file names in a GDI within its
directory, so do not open images from untrusted sources. The SDK has no stable
ABI and may change between 0.x minor versions.
