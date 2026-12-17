# Register Dreamblast in ES-DE

This guide registers the standalone Dreamblast direct-load player as an ES-DE
custom system. ES-DE is a frontend: it does not install the player and does not
provide emulation. Install the player first (see the player runbook), then
follow the steps here.

These are direct-load test images, not retail games. Register a new system
identity and do not reuse or override the frontend's bundled systems.

## 1. Install the player

Extract the player tarball and install the binary under `$HOME`:

```sh
mkdir -p ~/Applications
install -m 0755 dreamblast-player-v0.11-linux-x86_64/dreamblast-player ~/Applications/dreamblast-player
```

The ES-DE command assumes that path. If you install the player elsewhere,
change the one path in the command, not the variable syntax.

## 2. Put images in a dedicated folder

Create a `dreamblast` folder inside your ES-DE ROM directory and place flat
`.bin` images there. ES-DE resolves `%ROMPATH%` to its configured ROM
directory, so the bundled entry points at `%ROMPATH%/dreamblast`. On an EmuDeck
install this is `~/Emulation/roms/dreamblast/`.

Only `.bin` and `.BIN` files are listed. Disc-image extensions are not
advertised, so a disc container is never offered to the player.

## 3. Add the custom system

ES-DE reads one custom file at `~/ES-DE/custom_systems/es_systems.xml`. Create
the directory if it does not exist. If the file already exists, do not replace
it: merge the single `<system>` block inside its existing `<systemList>`.

Back up the file before editing:

```sh
mkdir -p ~/ES-DE/custom_systems
if [ -f ~/ES-DE/custom_systems/es_systems.xml ]; then
  cp ~/ES-DE/custom_systems/es_systems.xml \
     ~/ES-DE/custom_systems/es_systems.xml.backup
fi
```

The `if` guard keeps the command quiet on a first-time setup, where there is no
file to back up yet.

Copy-paste standalone entry:

```xml
<?xml version="1.0"?>
<systemList>
  <system>
    <name>dreamblast</name>
    <fullname>Dreamblast Direct-Load</fullname>
    <path>%ROMPATH%/dreamblast</path>
    <extension>.bin .BIN</extension>
    <command>~/Applications/dreamblast-player --image %ROM% --fullscreen</command>
    <theme>dreamblast</theme>
  </system>
</systemList>
```

If the file already contains a `<systemList>`, add only the `<system>` block
inside it. Do not add a second root element and do not add a duplicate
`<name>`. There is no `<platform>` tag: these test images are not scraped.

Leave `%ROM%` unquoted and as the last argument. ES-DE escapes it for the
shell; adding quotes makes the escapes literal. Do not wrap the command in a
shell script.

## 4. EmuDeck and manual AppImage installs

- **EmuDeck:** EmuDeck installs the Steam Deck ES-DE AppImage and manages the
  custom-systems folder. Merge the block into its existing file as above.
- **Manual AppImage:** download the ES-DE AppImage, make it executable, run it
  once, and add it to Steam as a non-Steam game for Game Mode. The custom file
  lives in the same `~/ES-DE/custom_systems/` directory.

EmuDeck update and reset paths can replace `custom_systems/es_systems.xml`
(usually leaving a `.bak`). Keep a copy of the `<system>` block so you can
re-merge it after an update. Prefer merging over overwriting so other custom
systems survive.

Flatpak ES-DE is not targeted. There is no supported official ES-DE Flatpak,
and a sandboxed frontend cannot simply launch a host binary. Use the EmuDeck or
manual AppImage install.

## 5. Libretro alternative

If you prefer RetroArch, register the libretro core instead:

```xml
<system>
  <name>dreamblast-libretro</name>
  <fullname>Dreamblast Direct-Load (RetroArch)</fullname>
  <path>%ROMPATH%/dreamblast</path>
  <extension>.bin .BIN</extension>
  <command>%EMULATOR_RETROARCH% -L %CORE_RETROARCH%/dreamblast_libretro.so %ROM%</command>
</system>
```

Install the core and its `.info` file using the libretro runbook, and use the
same dedicated ROM folder. If the find rule does not resolve your RetroArch
install, replace `%CORE_RETROARCH%/dreamblast_libretro.so` with the absolute
core path.

## 6. One-line shell test

Before debugging ES-DE, run the player directly:

```sh
~/Applications/dreamblast-player --image "$HOME/Emulation/roms/dreamblast/testcard.bin" --fullscreen
```

If this fails, the problem is the player, the image or the display, not ES-DE.

## 7. Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| The system does not appear | File missing or misnamed, malformed XML, or not in `~/ES-DE/custom_systems/` | Validate the XML, confirm the path, restart ES-DE, check `~/ES-DE/logs/es_log.txt` |
| The system appears but no games | ROM folder missing, `%ROMPATH%` points elsewhere, or extension case mismatch | Create the `dreamblast` folder and use `.bin` or `.BIN` |
| A game is listed but the launch fails | Player path wrong or the binary is not executable | Run the shell test and `chmod +x ~/Applications/dreamblast-player` |
| Black screen or immediate return | The image was refused or is not a flat scene image | Run the player directly and read its refusal token |
| The custom system disappears after an EmuDeck update | EmuDeck replaced the custom file | Restore the `.bak` or re-merge the kept `<system>` block |

## 8. Scope

This system launches a bounded direct-load test player. It does not boot retail
software, open disc images, use a BIOS or render PVR/TA content. Do not point
this system at a general games folder; use the dedicated `dreamblast` folder.
