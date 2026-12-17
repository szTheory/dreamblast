# Dreamblast libretro prerelease runbook

This bundle is a **prerelease** core for the direct-load scene profile,
published with release @TAG@ (a copy read in the source tree shows a
placeholder there). It makes no retail Dreamcast boot, disc, audio or rendering
claim. The core presents one 320x240 RGB565 scene frame at a fixed 60 Hz.

## What is in the bundle

- `dreamblast_libretro.so` - the Linux x86_64 libretro core.
- `dreamblast_libretro.info` - RetroArch metadata; the file name is exact.
- `test-motion.bin` - the original motion card used to check the whole path.
- `es_systems.xml` - the ES-DE custom system entry.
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

The tested path is the non-Flatpak `retroarch -L` command. Flatpak RetroArch
was not tested; use the Flatpak paths above and treat that launch as unverified.

Expected observations:

- the bar steps left to right in two-pixel increments, reaching x=318 and then
  wrapping back to the left edge, without any input;
- holding A turns the bar red and releasing it returns the bar to green;
- Back/Select returns the bar to the start of its sequence;
- the log contains `DREAMBLAST libretro: loaded <bytes> bytes (scene)`.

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
the same `<name>`.

The bundled command is:

```xml
<command>%EMULATOR_RETROARCH% -L %CORE_RETROARCH%/dreamblast_libretro.so %ROM%</command>
```

`%ROM%` is already escaped by ES-DE for most special characters. Use it
unquoted and as the last argument. Do not wrap the command in a shell and do not
add quotes around `%ROM%`.

The libretro system does not scrape and is not a Dreamcast platform. The
`<platform>` hint is deliberately absent: these are direct-load scene images,
not Dreamcast games, so no metadata provider is queried for them.

Absolute-path fallback: if the find rule points at a different RetroArch
installation, replace `%CORE_RETROARCH%/dreamblast_libretro.so` with the
absolute core path on the Deck, for example:

```xml
<command>/usr/bin/retroarch -L ~/.config/retroarch/cores/dreamblast_libretro.so %ROM%</command>
```

Keep `%ROM%` unquoted and last. Place `.bin` files under the ROM directory named
`dreamblast`, which is `%ROMPATH%/dreamblast` in the bundled entry.

## 5. Controller

RetroArch's default RetroPad mapping handles a normal Xbox controller with no
remap. A is `RETRO_DEVICE_ID_JOYPAD_A`; B, X, Y, Start and the D-pad are the
standard RetroPad buttons. L and R are not submitted to the scene. Back/Select
resets the scene.

## 6. Troubleshooting

- **No menu entry:** confirm the info file is exactly
  `dreamblast_libretro.info` in the core-info directory, not in the cores
  directory.
- **The image is refused:** the core prints
  `DREAMBLAST libretro: refused <token>` and returns no partial machine. Tokens:
  `image_missing`, `image_not_regular`, `image_empty`, `image_odd_length`,
  `image_too_large`, `disc_container_unsupported`, `elf_profile_unsupported`,
  `image_unreadable`, `image_grew`, `image_read_failed`, `load_failed`,
  `pixel_format_unsupported` (the frontend rejected RGB565). Use a flat scene
  image of 2 to 65,536 bytes with an even length.
- **Nothing appears:** this core presents only the direct-load scene frame.
  There is no retail boot, disc access, PVR/TA rendering or audio.
- **Audio underruns:** the core is intentionally silent. It reports the scene's
  sample rate but produces no PCM, so a frontend may report audio underruns for
  the whole session; this is expected.
- **ES-DE ignores the system:** confirm the custom file path, the unique
  `<name>`, and that the file is valid XML. Restore the backup if other custom
  systems disappeared.
- **The wrong core loads:** launch with an explicit `-L` path to the verified
  `dreamblast_libretro.so`; do not rely on a library search path.

## 7. Limits

- Prerelease, direct-load scene profile only.
- No PCM audio, save states, cheats, multiple controller ports or netplay.
- The non-Flatpak `retroarch -L` path is the tested path. Flatpak RetroArch was
  not tested.
- A container or hosted run is a smoke check, not a physical Deck observation.
