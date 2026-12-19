# Dreamblast Direct-Load Test Player

Release names in this runbook are those of release @TAG@; a copy read in the
source tree shows a placeholder there.

This is the **direct-load test player**, not a retail Dreamcast emulator. It
loads one bounded, original SH-4 flat scene image and presents a single
320x240 RGB565 frame. It does not boot Dreamcast software, open disc images,
use a BIOS or reach retail content.

It is also not a sandbox. The Core runs in the player's process, so do not feed
it images from untrusted sources.

## Requirements

- x86_64 Linux with glibc 2.35 or newer.
- SDL2 2.0.22 or newer at runtime. Install `libsdl2-2.0-0` on Debian/Ubuntu or
  `sdl2` on Arch/Fedora. The tarball does not bundle SDL2.
- A working Wayland or X11 display for the windowed path. `--self-test` needs
  no display.

SteamOS 3.x satisfies both the glibc and SDL2 requirements.

## Install and launch

Download the player tarball and the release-level `SHA256SUMS` into one
directory. `SHA256SUMS` covers every release asset, so `--ignore-missing` checks
only the files you actually downloaded:

```sh
sha256sum --ignore-missing -c SHA256SUMS
mkdir -p ~/Applications
tar -xzf dreamblast-player-@TAG@-linux-x86_64.tar.gz
(cd dreamblast-player-@TAG@-linux-x86_64 && sha256sum -c SHA256SUMS)
install -m 0755 dreamblast-player-@TAG@-linux-x86_64/dreamblast-player ~/Applications/dreamblast-player
~/Applications/dreamblast-player --self-test --image dreamblast-player-@TAG@-linux-x86_64/samples/testcard.bin --oracle dreamblast-player-@TAG@-linux-x86_64/samples/testcard-frame.bin
~/Applications/dreamblast-player --image dreamblast-player-@TAG@-linux-x86_64/samples/testcard.bin --fullscreen
```

Every `sha256sum -c` line must report `OK`. The first check verifies the
tarball; the fourth verifies the extracted members with the bundle-internal
`SHA256SUMS`. Do not launch a binary from an unverified archive. The
second-to-last command is a headless frame proof and exits 0 when the copied
frame matches the shipped expected frame; the last opens the player fullscreen
on the same image.

## What is in the tarball

- `dreamblast-player` - the stripped Linux x86_64 binary.
- `README.md` - this runbook.
- `BOOT-SCOPE.md` - the supported profile, the unsupported scope and the exit
  codes.
- `LICENSE` - the Apache-2.0 text.
- `THIRD-PARTY-NOTICES.md` - the SDL2 zlib notice and the sample rights.
- `BUILD-INFO.txt` - deterministic build identity and the binary digest.
- `es_systems.xml` - the ES-DE custom-system entry.
- `SHA256SUMS` - checksums of every member except itself.
- `SAMPLES.md` - the sample sizes, digests and expected frame digest.
- `samples/testcard.bin` - the authorized 284-byte test card.
- `samples/testcard-frame.bin` - the expected 153,600-byte RGB565 frame.

## Controls

Keyboard:

| Key | Action |
|---|---|
| Arrow keys | D-pad up/down/left/right |
| Space or Z | A |
| X | B |
| A | X |
| S | Y |
| Return | Start |
| R | Reset the guest |
| Escape | Quit |
| F11 or Alt+Return | Toggle fullscreen |

Gamepad, mapped by button label so a remapped pad keeps its logical face
buttons:

| Button | Action |
|---|---|
| A / B / X / Y | A / B / X / Y |
| Start | Start |
| D-pad | D-pad |
| Back | Reset the guest |

## Accepted and refused input

The only accepted input is a flat `.bin` scene image from 2 to 65,536 bytes
with an even length. A malformed ELF is refused with an `elf_<reason>` token
(for example `elf_too_small` or `elf_bad_magic`) and a file offset; a
well-formed ELF is refused with `elf_profile_unsupported`. Disc containers are
refused by extension: `.gdi`, `.cdi`, `.iso`, `.chd` and `.cue` are not opened.

ES-DE only lists `.bin` and `.BIN` files for this system, so a disc image with a
disc extension is never offered to the player.

## Register it in ES-DE

The bundle includes a standalone ES-DE custom-system entry. Back up
`~/ES-DE/custom_systems/es_systems.xml` first, then merge the single `<system>`
block from the bundled `es_systems.xml` into its existing `<systemList>`; do
not replace the file. The command is:

```xml
<command>~/Applications/dreamblast-player --image %ROM% --fullscreen</command>
```

Leave `%ROM%` unquoted and last. Put images in the ES-DE ROM directory under a
`dreamblast` folder. Both the EmuDeck AppImage and a manual AppImage install
use the same custom file; keep a copy of the block because an EmuDeck update or
reset can replace the file. Flatpak ES-DE is not targeted. The full guide is
`docs/player/ES-DE.md` in the source tree.

## One-line shell test

Before debugging ES-DE, confirm the player works on its own:

```sh
~/Applications/dreamblast-player --image "$HOME/Emulation/roms/dreamblast/testcard.bin" --fullscreen
```

If this fails, the problem is the player or the image, not the frontend.

## Troubleshooting

- **`error while loading shared libraries: libSDL2-2.0.so.0`** - install the
  SDL2 runtime package (`libsdl2-2.0-0` or `sdl2`). The player does not bundle
  SDL2.
- **`GLIBC_2.xx not found`** - the host glibc is older than 2.35. Run on a
  newer distribution or SteamOS 3.x.
- **`video_unavailable` or a missing display** - the windowed path needs
  Wayland or X11. Run under a desktop session, or use `--self-test` for a
  headless proof.
- **The image is refused** - use a flat `.bin` scene image from 2 to 65,536
  bytes with an even length. ELF and disc containers are refused by design.
- **The window is black** - the image may not select an admitted framebuffer
  tuple. Re-run `--self-test` against the shipped sample to separate a player
  problem from an image problem.

## Security and privacy

The player reads one user-supplied flat image with a fixed 65,536-byte bound. It
refuses a missing, unreadable, non-regular, empty, odd-length or oversized file,
a disc container (`.gdi`, `.cdi`, `.iso`, `.chd`, `.cue`), a malformed ELF image
and a profile-format mismatch, each with the documented refusal token and exit
code. In normal play it performs no shell, network or write operation, starts no
child process, loads no plugin and prints no absolute host path or environment
variable. It is not a sandbox: the Core runs in the player's process, so do not
run images from untrusted sources. The `--self-test` report or `--frame-out`
frame is written only when you explicitly name that path.

## Verify and limits

`BUILD-INFO.txt` records the commit, the base image ID, the compiler, CMake,
the SDL2 build and runtime versions, the maximum glibc symbol and the binary
SHA-256. The release-level `sha256sum --ignore-missing -c SHA256SUMS` verifies
each downloaded tarball; the bundle-internal `SHA256SUMS` verifies the extracted
members.

The player is a bounded direct-load test host. It is not a Dreamcast console
frontend, and it makes no retail, disc, BIOS, GD-ROM, KOS, PVR/TA, scan-out or
audio claim. A container or hosted self-test is a smoke check, not a physical
Steam Deck observation.
