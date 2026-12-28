# Dreamblast libretro prerelease runbook

This bundle is a **prerelease** core for direct-load scene images and for
synthetic generated `.gdi` discs that boot to a host status frame, published
with release @TAG@ (a copy read in the source tree shows a placeholder there).
A disc session has no guest video, audio or input. No retail Dreamcast game
runs and nothing is rendered beyond the host status frame or the scene frame.
A scene image presents one 320x240 RGB565 frame at a fixed 60 Hz.

## What is in the bundle

- `dreamblast_libretro.so` - the Linux x86_64 libretro core.
- `dreamblast_libretro.info` - RetroArch metadata; the file name is exact.
- `test-motion.bin` - the original motion card used to check the whole path.
- `es_systems.xml` - the ES-DE custom system entry for scene images.
- `es_systems_disc.xml` - the ES-DE custom system entry for `.gdi` discs.
- `BUILD-INFO.txt` - deterministic build identity and member digests.
- `LICENSE` and `THIRD-PARTY-NOTICES.md` - project and third-party notices.
- `SHA256SUMS` - checksums generated last.

## 1. Verify the bundle

Compare the tarball digest with the published value first:

```sh
sha256sum dreamblast-libretro-@TAG@-prerelease-linux-x86_64.tar.gz
```

The tarball is byte-identical only when rebuilt in the same recorded build
image. `BUILD-INFO.txt` records `base_image_id`; the committed Dockerfile pins
the base image digest, but the apt package set can still change. A third-party
rebuild may therefore differ: verify the published digest rather than expecting
a rebuild to match it.

This prerelease supersedes earlier prerelease bytes. The `prerelease` label is
unchanged.

Then extract into an empty directory and verify every member:

```sh
mkdir -p ~/dreamblast-prerelease
tar -xzf dreamblast-libretro-@TAG@-prerelease-linux-x86_64.tar.gz -C ~/dreamblast-prerelease
cd ~/dreamblast-prerelease
sha256sum -c SHA256SUMS
```

Every line must report `OK`. Do not launch a core from an unverified archive.

## 2. Place the core and the info file

RetroArch looks up a core's metadata in its configured core-info directory
(usually `<retroarch>/info`), not next to the core. The info file name must be
exactly `dreamblast_libretro.info`: RetroArch derives the id by stripping the
extension and keeping the `_libretro` suffix.

Non-Flatpak RetroArch:

```sh
mkdir -p ~/.config/retroarch/cores ~/.config/retroarch/info
cp dreamblast_libretro.so ~/.config/retroarch/cores/dreamblast_libretro.so
cp dreamblast_libretro.info ~/.config/retroarch/info/dreamblast_libretro.info
```

Flatpak RetroArch:

```sh
mkdir -p ~/.var/app/org.libretro.RetroArch/config/retroarch/cores \
         ~/.var/app/org.libretro.RetroArch/config/retroarch/info
cp dreamblast_libretro.so \
   ~/.var/app/org.libretro.RetroArch/config/retroarch/cores/dreamblast_libretro.so
cp dreamblast_libretro.info \
   ~/.var/app/org.libretro.RetroArch/config/retroarch/info/dreamblast_libretro.info
```

`retroarch -L <path>` still loads a core without any info file; the info file
only supplies the menu metadata.

## 3. Launch directly

Non-Flatpak RetroArch:

```sh
retroarch -L ~/.config/retroarch/cores/dreamblast_libretro.so \
  ~/dreamblast-prerelease/test-motion.bin
```

Flatpak RetroArch:

```sh
flatpak run org.libretro.RetroArch -L \
  ~/.var/app/org.libretro.RetroArch/config/retroarch/cores/dreamblast_libretro.so \
  ~/dreamblast-prerelease/test-motion.bin
```

A disc launches the same way, with the `.gdi` descriptor as the content path:

```sh
retroarch -L ~/.config/retroarch/cores/dreamblast_libretro.so \
  /path/to/disc.gdi
```

This prerelease ships no disc. A generated test disc comes from the project
source: `tools/disc_image.py` writes one, and seed 7, variant a produces the
marker `f8df6776680d2bf4a5891e355ff27636` (verify it with the generator or the
command-line boot tool before relying on it). Keep the `.gdi` and its track
files in one directory.

The core advertises the extensions `bin|BIN|gdi|GDI`.

The regular published route is the non-Flatpak `retroarch -L` command. A
local-package build was also tested on a Deck with Flatpak RetroArch 1.22.2 and
the disc folder granted: a generated five-track `.gdi` opened its sibling track
files and returned the marker, and an empty `.gdi` refused with
`disc_gdi_syntax`. In Gaming Mode the green returned frame and the footer were
observed on that local package, and the log records `SET_MESSAGE_EXT` with the
same serial; the popup's visibility is not observed.

Expected observations for a scene image:

- the bar steps left to right in two-pixel increments, reaching x=318 and then
  wrapping back to the left edge, without any input;
- holding A turns the bar red and releasing it returns the bar to green;
- Back/Select returns the bar to the start of its sequence;
- the log contains `DREAMBLAST libretro: loaded <bytes> bytes (scene)`.

Expected observations for a generated disc:

- the frame is a host status frame, never guest video: dark green while the
  guest runs, dark blue-green when it returns, dark red when it stops, with the
  footer `HOST STATUS - NO GUEST VIDEO` in every state;
- the returned frame shows the word RETURNED and up to 32 hex digits of the
  first sixteen serial bytes;
- the frontend notification reads `Dreamblast disc returned: serial <hex>` or
  `Dreamblast disc stopped: <name>`;
- a refusal shows `Dreamblast refused: disc_<reason>`;
- the log contains `DREAMBLAST libretro: loaded <bytes> bytes (disc)`.

## 4. Register the ES-DE custom system

ES-DE reads one custom file at `~/ES-DE/custom_systems/es_systems.xml`. It is
loaded before the bundled system file, and a later duplicate `<name>` is
skipped. ES-DE does not back this file up automatically.

Back it up before editing:

```sh
mkdir -p ~/ES-DE/custom_systems
if [ -f ~/ES-DE/custom_systems/es_systems.xml ]; then
  cp ~/ES-DE/custom_systems/es_systems.xml \
     ~/ES-DE/custom_systems/es_systems.xml.backup
fi
```

If the file does not exist, create it with the `<systemList>` wrapper. Merge the
single `<system>` block from the bundled `es_systems.xml` into the existing
file. Do not overwrite the bundled ES-DE file and do not add a second entry with
the same `<name>`. Never copy `es_systems_disc.xml` over an existing
`~/ES-DE/custom_systems/es_systems.xml`: it is a fragment, and replacing the file
would remove every other route. Merge only the one block.

The scene system lists only `.bin .BIN` and reads `%ROMPATH%/dreamblast`. The
disc system is a second single block from the bundled `es_systems_disc.xml`:
name `dreamblast-disc-libretro`, folder `%ROMPATH%/dreamblast-disc`, and only
`.gdi .GDI`. Put each disc in its own folder under that ROM path, with the
`.gdi` descriptor and its track files together, and point ES-DE at the `.gdi`.
Merge it as a second block and do not reuse a name.

A RetroArch Import Content scan may list the track `.bin` files as well,
because the core advertises `bin`. Launch the `.gdi`; the track files are read
through it.

The bundled command is:

```xml
<command>%EMULATOR_RETROARCH% -L %CORE_RETROARCH%/dreamblast_libretro.so %ROM%</command>
```

`%ROM%` is already escaped by ES-DE for most special characters. Use it
unquoted and as the last argument. Do not wrap the command in a shell and do not
add quotes around `%ROM%`.

Neither system scrapes and neither is a Dreamcast platform. The `<platform>`
hint is deliberately absent: these are direct-load scene images and synthetic
discs, not Dreamcast games, so no metadata provider is queried for them.

Absolute-path fallback: if the find rule points at a different RetroArch
installation, replace `%CORE_RETROARCH%/dreamblast_libretro.so` with the
absolute core path on the Deck, for example:

```xml
<command>/usr/bin/retroarch -L ~/.config/retroarch/cores/dreamblast_libretro.so %ROM%</command>
```

Keep `%ROM%` unquoted and last. Place scene `.bin` files under the ROM
directory named `dreamblast`, which is `%ROMPATH%/dreamblast` in the bundled
entry, and disc folders under `%ROMPATH%/dreamblast-disc`.

## 5. Controller

RetroArch's default RetroPad mapping handles a normal Xbox controller with no
remap. A is `RETRO_DEVICE_ID_JOYPAD_A`; B, X, Y, Start and the D-pad are the
standard RetroPad buttons. L and R are not submitted to the scene. Back/Select
resets the scene or the disc session.

## 6. Troubleshooting

- **No menu entry:** confirm the info file is exactly
  `dreamblast_libretro.info` in the core-info directory, not in the cores
  directory.
- **The image is refused:** the core prints
  `DREAMBLAST libretro: refused <token>` and returns no partial machine. The
  full token list is in section 7. A scene image must be 2 to 65,536 bytes with
  an even length.
- **Nothing appears:** a scene image shows the scene frame, and a generated disc
  shows the host status frame described in section 3. Nothing renders guest
  graphics (no PVR/TA rendering) and no retail game runs.
- **Audio underruns:** the core is intentionally silent. It reports the scene's
  sample rate but produces no PCM, so a frontend may report audio underruns for
  the whole session; this is expected.
- **ES-DE ignores the system:** confirm the custom file path, the unique
  `<name>`, and that the file is valid XML. Restore the backup if other custom
  systems disappeared.
- **The wrong core loads:** launch with an explicit `-L` path to the verified
  `dreamblast_libretro.so`; do not rely on a library search path.

## 7. Refusal tokens

A refusal returns no machine and prints one of these stable tokens:

- `image_missing`
- `image_not_regular`
- `image_empty`
- `image_odd_length`
- `image_too_large`
- `image_unreadable`
- `image_grew`
- `image_read_failed`
- `elf_profile_unsupported`
- `disc_container_unsupported`
- `load_failed`
- `pixel_format_unsupported`
- `disc_gdi_unreadable`
- `disc_gdi_too_large`
- `disc_gdi_syntax`
- `disc_track_count`
- `disc_track_number`
- `disc_track_type`
- `disc_sector_size`
- `disc_file_name`
- `disc_track_file_unreadable`
- `disc_track_file_not_regular`
- `disc_track_file_size`
- `disc_track_overlap`
- `disc_disc_range`
- `disc_no_boot_sector`
- `disc_bad_hardware_id`
- `disc_bad_boot_name`
- `disc_bad_volume_descriptor`
- `disc_bad_directory`
- `disc_unsupported_record`
- `disc_boot_file_missing`
- `disc_boot_file_empty`
- `disc_boot_file_too_large`
- `disc_sector_read`
- `disc_out_of_memory`
- `disc_load_refused`
- `disc_file_offset`
- `disc_arguments`
- `disc_base_lba_missing`

The last four are declared by the disc unit but cannot be produced by the core:
two are argument-level reasons that only the command-line tools reach, and two
are unit-level resource or load failures the core reports as `load_failed`.

The frontend receives three message forms: `Dreamblast disc returned: serial
<hex>` with the lowercase hex of at most the first sixteen serial bytes,
`Dreamblast disc stopped: <name>` with the stop name, and `Dreamblast refused:
<token>` for a refused load. The status frame uses the state colours described
in section 3, the footer `HOST STATUS - NO GUEST VIDEO` and at most 32 hex
digits. A disc session stops after the guest budget of 1,000,000 retired
instructions and reports the stop name budget.

## 8. Limits

- Prerelease: direct-load scene images plus synthetic generated `.gdi` discs
  that boot to a host status frame. A disc session has no guest video, audio or
  input, and no retail game runs.
- No PCM audio, save states, cheats, multiple controller ports or netplay.
- The guest samples input once per emulated slice. A press that starts and ends
  between two slices is held until the next slice, so it is delivered once and
  is not lost.
- Flatpak RetroArch 1.22.2 read the track files next to a granted `.gdi` on a
  Deck in a local-package test: the generated five-track disc returned its
  marker and an empty `.gdi` refused with `disc_gdi_syntax`. The published
  release route was not the artifact used for that test.
- The disc oracle passed inside the Flatpak sandbox against the exact staged
  core, including the returned frame and the `unsupported_opcode` stopped frame.
- The frontend notification's delivery is confirmed in the local-package Gaming
  Mode log (`SET_MESSAGE_EXT` with the returned serial); whether the popup is
  visible is not observed.
- The regular published route is the non-Flatpak `retroarch -L` path. The
  Flatpak launch was tested only with a granted disc folder, as above.
- A container or hosted run is a smoke check, not a physical Deck observation.
