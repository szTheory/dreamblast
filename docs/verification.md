# Diagnostic, scene and interactive guest verification

Dreamblast's local evidence covers an original SH-4 direct-load diagnostic, an
original guest-written two-page framebuffer, a bounded Maple-to-VRAM/PCM
interactive guest, and a native embedding proof. It does not establish playable
software, console reset, a complete Dreamcast memory map, cycle accuracy or
hardware qualification.

## Current compiler, portability and measurement status

The pinned GCC 16.2.0 `gcc.c-torture/execute` run is program-level compiler
integration evidence, not a per-instruction judgment. It classified 1,692
sources at each of `-Os` and `-O0`, with pass floors of 1,265 and 1,224. The
[compiled-guest guide](compiled-guest.md#gcc-c-torture-integration-lane)
records the skips, failures, source pins and reproduction commands. The separate
[vector lane](#third-party-instruction-vectors) compares individual instruction
results with the admitted corpus subset; neither lane establishes hardware
accuracy.

The first Ubuntu 24.04 portable run used the translated `linux/amd64` target on
an arm64 Mac with GCC 13.3.0, CMake 3.28.3 and Python 3.12.3. It executed all 36
tests in the [portable inventory](../tests/required-suites.json): 34 passed,
two failed and none were skipped. Both failures came from
bytewise comparison of padding in
[`db_serial_snapshot`](../include/dreamblast/dreamblast.h), in
[`serial_capture.c`](../tests/serial_capture.c) and its
[`serial_mutation_lane`](../tests/test_serial_metadata.py) control, not a Core
execution failure.
C leaves structure padding bytes unspecified when a value is stored
([WG14 C23 draft, §6.2.6.1](https://www.open-std.org/JTC1/SC22/WG14/www/docs/n3096.pdf#page=60)).
The test now compares the defined fields, and a fresh portable run on the
frozen final source executed all 36 tests and passed in the same translated,
network-disabled container. The first run's failed result stays on record and
must not be described as unavailable or passing. Neither result says anything
about native arm64 Linux or hosted CI.

A later portable run on a source that already carried the single-precision float
state executed all 45 tests of the portable inventory at that time (it lists 58 now)
in the same translated, network-disabled container (181 seconds): 44 passed,
one failed and none were skipped. The failing test was the float mutation lane.
GCC 13 reports three of its mutant replacement texts as misleadingly indented, and
the lane refuses any mutant that compiles with a warning; the unmutated Core
compiled without a warning and no Core file was at fault. The replacement texts
were corrected and a control now rejects that shape. A separate offline compile in
the same container (GCC 13.3, `-std=c17 -O1 -Wall -Wextra -Wpedantic
-Wmisleading-indentation`) of the unmutated Core and all 29 mutated Core copies of the
current lane produced no diagnostic; that checks each copy's compile only, not the
lane's suite run on Linux.

A second portable run, on an earlier source of this milestone and not on the
final source, did not complete. The check's fixed 180-second test-stage bound was
reached in the translated container before the test report was written, so that
run recorded no suite result, passing or failing. The check now takes an explicit,
recorded test-stage bound (240 seconds by default, at most 900) and the Linux route
raises it to 600 seconds. The Linux result for the final source of this milestone,
passing or not, is not part of this statement. A Linux run covers the portable
tier only and is not native arm64 Linux.

The older 216-byte interactive and 484-byte scene/audio native lanes and
operating-system key delivery to their own window were not run against the final
artifact and remain unqualified. The paced-native observation passed on the final artifact as
a separate background lane. It checks the host's software-rendered pixels; it
does not establish physical display output, audible sound or console timing.

The closing interpreter comparison keeps `diagnostic-branch`,
`interactive-neutral` and `system-forms` as separate paired workloads. It
requires at least ten alternating pairs per workload and at least 500 million
retired instructions per sample, using matching Release compiler options with
sanitizers off. A difference below 5% is within the measurement band; there is
no performance pass threshold. The final raw samples and workload ratios are
in [`measurement.json`](measurement.json), a schema 2 record with ten alternating
pairs per workload; the
[runner](../tools/throughput.py) validates each arm against its own API revision
and build identity. The earlier API-revision-3 report was kept as pre-run evidence and
is not the closing A/B result.

A second record, [`measurement-v3.json`](measurement-v3.json), is a schema 3
single-arm record at the current header revision. It carries the 200,000,000 Hz
guest clock and, for each sample, a `real_time_factor`, a
`cpu_seconds_per_guest_second` and a sixteen-hex `final_state_hash`, with a
summary for every workload. The validator recomputes those values and refuses an
absent, zero or non-finite value and an absent, malformed or all-zero hash. Wall
seconds are process elapsed around each sample subprocess, so the ratio includes
process startup and JSON output and is not pure core time. There is no
performance pass threshold. Reproduce the record with a dedicated Release build
that emits a compile database (the arm check reads it), then the record command:

```sh
cmake -S . -B build-record -DCMAKE_BUILD_TYPE=Release -DDREAMBLAST_SANITIZERS=OFF -DDREAMBLAST_PLAYER=OFF -DDREAMBLAST_LIBRETRO=OFF -DBUILD_TESTING=OFF -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build-record --target dreamblast-throughput --parallel 4
python3 -I tools/throughput.py --build-dir build-record --record --instructions 500000000 --samples 3 --output docs/measurement-v3.json
```

and validate it with `python3 -I tools/throughput.py --validate-record docs/measurement-v3.json`.
The `throughput_contract` suite validates the committed schema-3 record and the
committed host-budget record on every run, so either record cannot drift silently.
Hosted CI compares the guest retired count and the final-state hash with the
merge base; wall seconds are reported in the step summary and artifact and are
never gated.

The `disc_sweep` suite exercises the sweep driver, which runs one process per
disc with a timeout and reports a refused, booted and marker ladder grouped by
reason. Zero inputs are an error, not an empty pass. Its private-corpus mode
writes index-only rows under the git-ignored local directory and refuses to run
in CI; nothing it writes is uploaded.

[`host-budget.json`](host-budget.json) records the disc stage's three-sample
CPU-time median and the four adapter pacing constants, with the derived 393,216
guest instructions per call. `python3 -I tools/host_budget.py --check
docs/host-budget.json` compares the record with the source defines and requires
the record to state `unchanged`.

## Direct-load program and transmit capture

The `dreamcast-direct-load-program` profile uses the scene-sized 16 MiB RAM and
accepts an image of at most 64 KiB. It provides no VRAM, sound RAM, input, media,
or general device model. The exit sentinel `0xFFFFFFF0`, boot values (R0–R14
zero, R15 `0x8CFFFFFC`, PR `0xFFFFFFF0`, SR `0x400000F0`, T/M/Q clear and
zeroed RAM), and immediate transmit are project declarations, not claims about
hardware behavior. Only the following register effects and the alias view are
accepted:

| Address or range | Width and accepted effect | Manual reference |
|---|---|---|
| CCR `0xFF00001C` | 4-byte write `0x0000090D` only while PC is in the uncached alias; no read | Hardware §§4.1.2, 4.2, pp.113–116 |
| SCSMR2 `0xFFE80000` | 2-byte write `0x0000` | §16.2.5, pp.731–733 |
| SCBRR2 `0xFFE80004` | 1-byte write exactly `0x1A`; it is stored and reported, never timed | §16.2.8, pp.744–745 |
| SCSCR2 `0xFFE80008` | 2-byte write `0x0000` or `0x0030` | §16.2.6, pp.734–736 |
| SCFTDR2 `0xFFE8000C` | 1-byte write; capture occurs only with TE set and TFRST clear | §§16.2.4, 16.2.6, 16.2.9, pp.731, 735, 745–748 |
| SCFSR2 `0xFFE80010` | 2-byte read returns `0x0060`; writes `0x0060`, `0x0000` or `0x0020` change nothing | §16.2.7, pp.737–744 |
| SCFCR2 `0xFFE80018` | 2-byte write `0x000C` or `0x0008`; there is no FIFO and CTS is treated ready | §16.2.9, pp.745–748 |
| SCSPTR2 `0xFFE80020` | 2-byte write `0x0000` | §16.2.11, pp.750–752 |
| SCLSR2 `0xFFE80024` | 2-byte read returns `0x0000`; write `0x0000` | §16.2.12, p.756 |
| `0xAC000000–0xACFFFFFF` | Uncached RAM alias (view of `0x8C000000–0x8CFFFFFF`) for instruction fetch, PC-relative reads and the data accesses of the later load and store forms (post-increment, displacement, indexed, GBR-relative, system-register, FPU-register and TAS); the older MOV.B/W/L `@Rm,Rn` and `Rm,@Rn`, MOV.L `Rm,@(disp,Rn)` and MOV.L `Rm,@-Rn` forms do not use it; register loads and stores are refused | §§3.3.1–3.3.2, pp.79–82 |

The exact-value rules and instant effects are project declarations. Every other
address, width or value, plus an alias access by one of the older forms, stops with the
applicable fault before changing state. The API returns
`DB_STOP_PROGRAM_RETURN` when PC reaches the declared sentinel, but that stop
alone says nothing about useful output. The public API's
`db_drain_serial` (unchanged since revision 6) copies transmit capture from a 4,096-byte buffer and reports
byte offsets and the bit-rate register. A write needing a full buffer stops as
`DB_STOP_SERIAL_FULL`. The outside-program consumer checks the greeting, bytes,
bit rate, retired count, exposed final registers and the return stop across all
split budgets, reset and two separate instances. This is transmit capture for
one program, not a general peripheral model.

The sample is the author's [simple serial example](https://mc.pp.se/dc/sw.html)
([source file](https://mc.pp.se/dc/files/serial.s)). The author describes the
examples section as public domain and says it carries no copyright claim or
usage-restricting license. That statement is the recorded rights basis, not a
legal conclusion; its legal effect in every jurisdiction is unknown. No
downloaded source or assembled image is committed. With the already qualified
SH-4 tools, the local steps are:

```sh
python3 -I tools/outside_program.py fetch --dest build-outside-program
python3 -I tools/outside_program.py build --dest build-outside-program --toolchain build-phase9
python3 -I tools/outside_program.py admit --dest build-outside-program --toolchain build-phase9
```

The full local tier fails rather than skips when the fetched image, toolchain
output or installed package is missing. The portable tier runs against the
original guests and never reports that this outside program passed. Unsupported
areas include BIOS and loader state, syscalls, interrupts, timers, caches, P2
stores and register loads, serial receive, timing, FIFO behavior and flow
control, FPU, MMU, video, audio, input, media and cycle accounting. Register
references are to the [Renesas SH7750/SH7750S/SH7750R hardware manual, Rev. 7.02](https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware?r=1055166).

The current program-profile result-judged vector lane covers 151 files and
75,500 records: 57,897 admitted and 17,603 excluded. Another 16 files (8,000
records) are census-only for manual or explicitly unsupported forms; their
4,006 admitted and 3,994 excluded records are not Core result comparisons. The
complete pinned scope and per-form accounting appear in the
[vector evidence section](#third-party-instruction-vectors).

## Reproduce correctness

```sh
sh scripts/check.sh
DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON
python3 tools/encode_fixture.py tests/fixtures/sh4/mailbox.words build/mailbox.bin
python3 -I tools/diagnostic_harness.py --runner build/dreamblast-headless --fixture build/mailbox.bin --identity-file build/identity-Release.txt --expect 42 --budget 6
python3 -I tools/encode_scene_fixture.py --source tests/test_scene_framebuffer.c --case case_two_page_guest_words --output build/scene-framebuffer.bin
./build/db-scene-framebuffer --fixture build/scene-framebuffer.bin
python3 -I tools/encode_interactive_fixture.py --source tests/test_interactive_devices.c --case case_interactive_guest_words --output build/interactive.bin
./build/db-interactive-devices --fixture build/interactive.bin
```

The canonical command requires every suite in tests/required-suites.json to be
registered, enabled and present in fresh successful executed JUnit evidence.
The inventory retains the nine diagnostic, scene, package, harness and
measurement suites, and adds `interactive_devices`, `interactive_provenance`
and `audio_counter_boundary`.
The native suite checks guest/device boundaries and replay. The provenance suite
checks strict exact admission, encodes the original word list, and runs the
generated binary through the same public API with packet, whole-frame and PCM
oracles plus named causal mutation controls.
The private same-source counter probe reaches UINT64_MAX without a public test
hook, checking atomic overflow refusal, the last valid sample, zero work and reset.
The API suite also preserves generic diagnostic-profile load/store faults for
addresses mapped only by the scene profile.
Old JUnit is removed before execution. Empty, missing, disabled, skipped, failed,
malformed and duplicate evidence is rejected even if a tool returns zero.
Build-local evidence/check.json records stage and per-suite time, outcome,
selected configuration and source/configuration identity; failure keeps its stage.
Set DREAMBLAST_CI_REPORT=1 to include this report in console logs.

The host harness corroborates versioned native reports with independently
supplied expectation, work budget, profile, API and selected identity. It distinguishes
semantic mismatch, missing required mailbox output, a declared bounded no-progress
loop, explicit guest fault, refused request, host deadline and harness/protocol error.
The loop predicate is fixture-specific, not a general termination detector.
The current host collector is qualified on POSIX. It caps combined output at
65536 bytes and kills/reaps its owned process group on overflow or deadline.
Controlled host children test empty/malformed/inconsistent output, foreign identity,
timeout, internal failure and overflow. They are not emulation/hardware evidence.
The diagnostic and scene guest controls use original content with recorded
source/encoding rights. The scene fixture policy grants local use for its source,
word data and generated binary; redistribution remains pending an owner decision.
The scene manifest records two pages of literal RGB565 expectations, explicit
little-endian sentinel bytes, source-write revisions and retired-work boundaries.
The expected pixels and counts are derived from the original word listing and
pinned SH-4/KallistiOS references, not captured from emulator output. The
KallistiOS register recipe is software evidence only; no PVR hardware/timing
qualification is claimed. The output is a copied framebuffer snapshot, not a
frame clock or VBlank event.

## Phase 6 interactive guest evidence

The public experimental source API is revision 12. Revision 12 adds the boot profile's named BL=1 exception stop. Revision 11 added, append-only, the all-or-nothing firmware attach call, the boot profile id and its BIOS and flash constants, and the read-only probe counter call. Revision 10 added, append-only, the sector-reader attach call, the disc layout type that call takes and the BIOS-vector stop. Revision 9 added the sector read callback type with its form and status enums, the disc boot profile id and its boot address, boot size and image limit constants. Revision 7 added three symbols to revision 6: the
`DB_PIXEL_FORMAT_RGB555_LE` format value, the `DB_FRAME_MAX_BYTES` constant and the public
`DB_VIDEO_PROFILE_ID`; existing public layouts and
the original 256-byte diagnostic profile remain unchanged. `db_submit_input`
copies a logical input state with active-high button mask `0x06fe`, unsigned
0–255 right/left triggers and unsigned 0–255 stick X/Y centered at 128. Unknown
button bits refuse unchanged. Submission changes no guest RAM or work by itself.
The guest observes that state only when its supported Maple GETCOND request runs.

The fixture uses one final port-A/unit-0 descriptor:
`0x80000001`, physical receive address, `0x01002009`, `0x01000000`. Only the
selected MDSTAR/MDTSEL/MDEN/MDST registers and this 16-byte GETCOND response are
implemented. The MDST software trigger completes a fully preflighted request
atomically and immediately. This is a profile approximation without DMA latency,
interrupts, chains or hardware timing. Other packets, ports, flags and ranges
stop before partial guest/device mutation. The packet values are pinned to the
[KallistiOS Maple header](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/maple.h),
[Maple queue code](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/maple/maple_queue.c),
[Maple helper code](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/maple/maple_utils.c) and
[controller driver](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/maple/controller.c) with its
[header](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/maple/controller.h), and the two unused stick axes to
[Flycast](https://github.com/flyinghead/flycast/blob/12a7f18b81c0c7dc2e52c29b6615c7fe0d496ee5/core/hw/maple/maple_devs.cpp). These are community and emulator sources,
lower grade than the manufacturer documents, which are no longer cited here.
The neutral packet is `08 00 20 03 00 00 00 01 ff ff 00 00 80 80 80 80`; A
changes the active-low button byte to `fb`. The copied input layout preserves
the public field order: button mask, right/left triggers, stick X/Y.

Reproduce the API order with `db_load` → neutral `db_submit_input` → bounded
`db_run` to the next poll → `db_copy_framebuffer` → `db_advance_audio` for 4
frames → submit A → run to the next poll → copy the framebuffer → advance 204
audio frames. Each operation changes only its documented unit. Successful image
replacement starts from clean scene state; a refused replacement preserves the
active machine.

The guest draws all 256 RGB565 tile pixels into VRAM. The literal full-frame
oracle checks the zero background, tile coordinates/colors and little-endian
bytes; work and source-write boundaries come from the SH-4 word listing and
PVR-write sequence. It is a copied memory snapshot with no VBlank, scanout or
display clock qualification. The tile is 16×16 at (64,64): neutral green is
`0x07e0` (`e0 07` little-endian), and pressed red is `0xf800` (`00 f8`).

`db_advance_audio` copies at most 4096 PCM16 little-endian stereo sample frames
at 44100 Hz from scene sound RAM. It retires no SH-4 work. The selected AICA
surface is only slot 0 with signed PCM16, unity pitch, centered stereo, direct
send 0/F and the project's fixed tuple: `SA=0x100`, `LSA=0`, `LEA=100`, forward loop,
`OCT/FNS=0`, `AR=31`, `D1R/D2R=0`, `KRS=15`, `DL=0`, `RR=31`, `Q=4`,
`FLV0..4=0x1fff`, both candidate TL locations zero, `DISDL=15`, `DIPAN=0`, and
`MVOL=15`. The guest keys on the voice once and only changes direct send. It
writes a 100-sample ±2048 waveform; loop playback uses the explicit half-open
interval `[LSA, LEA)`, wrapping to LSA for forward loops, while one-shot mode
stops at LEA. The neutral four-frame operation returns silence at sample
position 0; the pressed operation returns 204 frames over positions 4 through
208. Zero-frame calls do not advance. Invalid capacity, arguments,
voice configuration and sample-position limits preserve caller output and
machine state. Reset clears scene RAM, VRAM, Maple/AICA registers and device RAM,
restores the copied guest, returns input to neutral and resets audio position.
The guest and tests cover ordered replay and independent instances.

The selected fields rest on pinned community and emulator sources, lower grade
than the manufacturer documents and not fully independent of them or of each
other (the Flycast sound code credits a third-party library for part of its
filter code, so it may rest on the official specification indirectly). The [KallistiOS AICA driver](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/sound/arm/aica.c) covers key-on,
loop addresses, pitch, attack and release rates, send, pan, a quality value of 4
and master volume. The [Flycast sound code](https://github.com/flyinghead/flycast/blob/12a7f18b81c0c7dc2e52c29b6615c7fe0d496ee5/core/hw/aica/sgc_if.cpp) covers the
filter-through values (quality 4, all five filter levels at or above 0x1ff8), the
even start address and the loop end as a half-open bound. The key-rate-scaling
value 15, which disables rate scaling, is checked in Flycast and in
[MAME](https://github.com/mamedev/mame/blob/7fda042a7c8424fcbce57d070d0c844e65e0635e/src/devices/sound/aica.cpp). Gap: the location of the total-level register at
offset 0x20 rested on a manufacturer manual that is no longer cited, so the zero
requirement there is a second must-be-zero refusal that now has no cited source;
nonzero total level remains refused and both candidate locations must be zero.
The zero decay level is a choice made by the guest. Software
implementations are cross-checks, not hardware accuracy oracles. Key-off/retrigger, alternate slots,
formats, pitch, envelopes, filters, LFO and DSP effects remain unsupported.
These literal tests establish deterministic behavior for this software profile,
not hardware-bit-exact audio, interpolation edges or real-time scheduling.

The separate [interactive fixture manifest](../tests/fixtures/sh4/interactive.json)
pins source, encoder, recipe, binary, rights and independently derived oracles.
The provenance suite mutates the supported guest's A-button mask, red tile word,
and both signed sample literals in the regenerated binary. Each mutation fails
at its expected semantic comparison and a matching expectation passes. A
separate MDST-store removal control demonstrates that submitting host input
without a guest poll does not alter the guest output. Original source, word,
sample, generated-binary and expectation items are admitted for local use only;
redistribution remains pending an owner decision.

Phase 7 adds a copied installed-package scene consumer and an opt-in native
macOS host. Broader E2E, hosted CI and measurement work remains in Phase 8. The
host adds no physical input, host image capture, device clock, or
firmware/media support.

## Installed scene consumer and local macOS host

The standalone consumer in `tests/host-consumer` uses only the installed public
revision-12 C declarations. It independently checks the original admitted guest
at neutral work 1597 and pressed cumulative work 2698, full-frame RGB565 output,
the four initial silent samples, the literal loop waveform over sample
positions 4–207, copied-buffer ownership, and reset postconditions. Its normal
expectations are independent of emulator output. Separate compiled controls
deliberately change the expected neutral pixel or PCM amplitude; each must
configure and link, then fail at the named guest oracle. Exact stale metadata
must fail at package identity during configure. A same-size runtime identity
mutation in a copied static archive must still configure and link, then exit 73
with the exact runtime mismatch before any PASS output.

The opt-in native app is built from copied `tools/macos` sources against a fresh
installed SDK. The driver copies that SDK, hides the original prefix, and then
configures, links, and runs the consumer and host against only the relocated
package. It clears Dreamblast/CMake search fallbacks, checks imported paths,
metadata and Core link interfaces, and records separate core, installed,
relocated, host-source, guest, app and per-file source identities. Reports
include a fresh run ID, child PID, child-reported executable digest, complete
executed observation inventory and measured stage times. The AppKit host test
uses LaunchServices with a fresh atomic startup handshake written before
AppKit initialization. The driver binds its run ID, PID and executable digest,
then checks the live PID's process image against the exact copied app bundle.
Combined child output is capped at 256 KiB and each process is bounded. On a
LaunchServices timeout, cleanup targets only the handshake-verified app PID and
the launcher process group created for that invocation; direct children use
their own process groups.

Build and open the bundled local app with:

```sh
python3 -I tools/encode_interactive_fixture.py --source tests/test_interactive_devices.c --case case_interactive_guest_words --output build/interactive.bin
cmake --install build --prefix "$PWD/build/dreamblast-sdk" --config Release
cmake -S tools/macos -B build/macos-host \
  -DDreamblast_DIR="$PWD/build/dreamblast-sdk/lib/cmake/Dreamblast" \
  -DDreamblast_EXPECTED_PREFIX="$PWD/build/dreamblast-sdk" \
  -DDreamblast_EXPECTED_BUILD_ID="$(cat build/identity-Release.txt)" \
  -DDreamblast_GUEST_FILE="$PWD/build/interactive.bin" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build/macos-host --config Release
open "$PWD/build/macos-host/dreamblast-scene-host.app"
```

The app bundle supplies its own default guest. `--fixture PATH` is optional and
accepts only the admitted image's exact size and digest. Initialization errors
are visible. Hold Space for A; press R or the Reset button to restart. Focus
loss clears held buttons and returns input to neutral. The 60 Hz main-thread
timer advances at most 1101 instructions per update; elapsed host time is capped
at 100 ms, which produces at most 2048 guest PCM frames at 44100 Hz. Production
requests at most 512 frames per guest snapshot into a 2048-frame SPSC ring.
Three real queue buffers hold 512 frames each. Ring overflow drops only new
presentation frames; callback underrun is silent. Machine production stays on
the main thread. The callback uses preallocated lock-free state and does not
allocate, wait, lock or log. Reset/close synchronously stops and disposes the
queue before ring or callback memory is released.

Use `python3 -I tests/test_host_check.py` for focused false-green and bounded
process controls, then `python3 -I tools/check_host.py --stage all --build-dir build`
for the fresh installed/relocated native package journey. The final
report is build-local and records focus availability separately: the production
smoke can prove a visible window and real callbacks without qualifying active
or key-window focus. The full self-test separately requires a real key-window
become/resign/recovery sequence and ordinary responder dispatch through the
AppKit queue. Its drawing result is from the actual production
`drawRect` path in a compatible AppKit bitmap cache. It is not an actual-window
screenshot. Real callback consumption does not prove loopback, audibility or
device output; hardware synchronization and redistribution rights remain
unqualified. Generated binaries, app bundles, reports and PNG cache images are
local-only.

## Scene qualification evidence

The canonical macOS qualification journey is:

```sh
python3 -I tools/check_host.py --stage all --build-dir build
```

`--stage all` runs `sh scripts/check.sh` once, binds that fresh report and JUnit,
then reuses the checked Core identity through installed, relocated and native
host stages. It does not build or install the Core a second time. The exact
record is `build/host-check/runs/<run-id>/scene-qualification.json`; its sibling
`report.json` and raw output files identify the complete run. A failed, missing,
stale or semantically wrong artifact prevents the qualification record from
being written as passed.

Native-host evidence that hashes the macOS host source or the host check tools is stale after the revision 8 change and the test-card host addition (`SceneHost.m`, `SceneHost.h`, `tools/macos/CMakeLists.txt`, `testcard_selftest.m` and `tools/check_test_card_host.py` moved the host-source manifest and the Core build identity) and was deliberately not refreshed: the committed native record is dated, is not presented as current, and is re-run once at the final milestone qualification (FINAL REF) after the host tree freezes.

The fixed public-API replay uses API revision 12 and the
`dreamcast-direct-load-scene` profile. It requests and retires 1,597 SH-4
instructions for the neutral checkpoint, then 1,101 more for the pressed
checkpoint (2,698 cumulative). Each copied image is a 320×240 RGB565 little-
endian snapshot with 640-byte stride and 153,600 bytes. Audio advances separately:
4 silent PCM16 stereo frames (16 bytes, sample positions 0–3), followed by 204
pressed frames (816 bytes, positions 4–207). Raw files and SHA-256 values bind
those literal outputs; snapshot count, sample-frame count and retired work are
separate measures, not ratios or clocks.

The real native app reports its own PID/executable identity, native monotonic
start/end and duration, requested/completed work, produced PCM bytes, successful
snapshots, Audio Queue callback ring copies, callback zero-fill, resets and
`getrusage(RUSAGE_SELF).ru_maxrss`. The RSS sample belongs to the launched
self-test app process bound by that PID and executable digest; it includes the
self-test lifecycle and any optional-capture preflight. It is not a portable
Core footprint or a production-main memory budget. On macOS the reported native
RSS unit is bytes. Callback-copied frames cannot exceed producer output;
zero-fill is kept separate and is not guest PCM consumption. The monotonic
interval is meaningful only within that app process. The full command wall
interval and named check stage spans are separate; stage spans can nest or
overlap and must not be added as if they were one serial critical path. Local
measurements do not stand in for hosted cost.

Own-window capture is optional. The self-test calls nonprompting
[`CGPreflightScreenCaptureAccess`](https://developer.apple.com/documentation/coregraphics/cgpreflightscreencaptureaccess%28%29),
then, only when already authorized on macOS 14 or later, asks
[ScreenCaptureKit](https://developer.apple.com/documentation/screencapturekit)
to capture the exact visible Dreamblast window whose window ID and owner PID
match the current app. It records only method, result, geometry, independently
sampled neutral/pressed canvas pixels and a digest, then discards the captured
bitmap. Denial, unsupported OS/API or no eligible own window is `unavailable`
with a reason and is never a pass. After capture starts, callback errors, bad
pixels, invalid geometry or the two-second deadline are `executed_fail` and fail
the native journey. No permission is requested, no other window/desktop is
captured, and the UI has no capture control or status text. System loopback is
`not_attempted`; guest PCM and callback consumption do not establish audibility
or device output.

The final Release aggregate and isolated Debug sanitizer aggregate are run only
after all source, workflow and documentation edits:

```sh
python3 -I tools/check_host.py --stage all --build-dir build
DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON
python3 -I tools/check_host.py --stage package --build-dir build-sanitize --config Debug
```

The last Debug command consumes the fresh sanitizer check and package journey
without reconfiguring that build cache. The reports of both profiles stay in
their build-local per-run directories and are not committed. The closing
[`measurement.json`](measurement.json) remains the schema 2 interpreter A/B
record described above, and [`measurement-v3.json`](measurement-v3.json) is the
schema 3 single-arm record; neither is a scene measurement.

The delivered scene interface is not currently a qualified LibFuturo fit. The
Dreamblast API exposes a direct-load Dreamcast scene profile, active-high logical
controller fields, separate retired-instruction work, framebuffer snapshots,
PCM sample advancement, reset and copied-image ownership. The inspected
LibFuturo contract has no Dreamcast profile, uses a button mask, accepts a single
contiguous load span and bundles work with video/audio output under synthetic
step/frame/half-master-tick time units. It supplies no general disc source or
replacement operation. Mapping these surfaces would invent timing or lose
observable operation units, so no adapter or adoption is selected. The current
scene also lacks retail boot/media, most SH-4/FPU/MMU/exception behavior, general
Holly/3D, AICA/ARM/DSP, Maple/VMU, persistence and hardware timing. A passing
software profile is not playable retail support or hardware accuracy.

Sanitizer instrumentation uses compiler-provided address/undefined runtimes,
non-recovering undefined checks and frame pointers. Both compilation and link
requirements propagate to the installed consumer. See [Clang ASan](https://clang.llvm.org/docs/AddressSanitizer.html)
and [UBSan](https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html).
CTest inventory and JUnit semantics follow its [primary manual](https://cmake.org/cmake/help/latest/manual/ctest.1.html).

## CI definition and authority

.github/workflows/check.yml runs the portable `required-fast` matrix on every
push to `main` and every pull request to `main`, and on manual
`workflow_dispatch` when `run_checks` is true. It contains exactly GCC Release
and Clang Debug ASan+UBSan cells on `ubuntu-24.04`, each bounded to ten minutes.
Distinct compiler and instrumentation coverage justify those cells; no redundant
Clang baseline, cache or setup action was added.

The hosted fast lane is a smoke and feedback lane, not the exact-artifact
qualification. Both cells configure the portable tier with
`DREAMBLAST_LIBRETRO=ON`, build with an explicit `--parallel 4` (GCC) or
`--parallel 2` (sanitizer), and run the portable CTest inventory with
`--no-tests=error`, the matching CTest level, and `--output-junit`. The only
excluded suite is `vector_contract`, which depends on the retained v0.5
historical baseline commit and fetched corpus that are not in the public
repository. The local canonical check still runs the full portable inventory.

The first step after the checkout runs the six contract scripts that need no build (the evidence contract, the
Core and loader size bounds, the Linux portability check, the tier contract and the scene qualification
checks), so a text or contract fault fails the job before any configure. The evidence contract runs twice
there: its public-text group and its release group, the controls for the release content scan. After the portable
build and before the full suites, a boot lane step runs only the five disc suites (`ctest -R '^disc_'`, an empty
test list is an error). It adds no configure and no build, and the same five suites run again in the full
portable run, which stays the single source of truth. Hosted timings of the lane are pending.

The GCC cell installs `libsdl2-dev` once, before configure, and is the only cell
that configures the SDL2 player. Both cells build the libretro core: it has no
SDL2 dependency, so the sanitizer cell keeps its libretro build coverage, while
the motion smoke run stays in the GCC cell because loading an ASan-instrumented
shared object through Python `ctypes` is unreliable. The GCC cell runs the
player `--self-test` against the reviewed test card and its independent oracle,
and runs the libretro harness in the `motion` stage against the committed
248-byte motion fixture; both are headless and need no display or audio device.

An always-on step converts each cell's JUnit file into a Markdown step summary
with the counts, the total seconds and the five slowest suites. That step never
changes the suite step's exit status. The measured local before/after
critical-path record and the no-cache decision are in
[`docs/ci-efficiency.md`](ci-efficiency.md).

The separate `native-host` job requires both the default-false
`run_native_host` input and `DREAMBLAST_NATIVE_CI_ENABLED == 'true'`. It uses
the explicit `macos-15` runner label, a 15-minute timeout, job-scoped
`contents: read`, the pinned checkout action with credential persistence
disabled, and exactly one `python3 -I tools/check_host.py --stage all --build-dir
build` command. The command itself supplies the fresh canonical report and
reuses the tested Core identity; the job does not add another configure, Core
build, install or upload. [GitHub currently lists `macos-15` as a standard
hosted macOS runner label](https://docs.github.com/en/actions/reference/runners/github-hosted-runners),
but the label does not guarantee CMake/Python availability, foreground
AppKit/LaunchServices behavior or a real Audio Queue callback. Missing required
native evidence is a failure. Optional capture follows the local unavailable
rules above.

The fast lane has an automatic trigger; the native lane remains manual and
default-false. The check workflow uploads one run-scoped throughput comparison
artifact and has read-only contents permission. Hosted runtime behavior and cost
are measured from the runs themselves; a green run is a smoke result, not a
compatibility or exact-artifact claim.

A separate `.github/workflows/release.yml` runs on a `v*` tag push or as a manual
`workflow_dispatch` rehearsal and has four jobs. `checks` calls the check workflow
(`check.yml` through `workflow_call`), so both `required-fast` cells, the
`clang-sanitizers` cell among them, must pass; `platforms` calls the platform
workflow; `build` and `publish` follow. `publish` needs `build`, `platforms` and
`checks`. Each of `build` and `publish` first resolves one release tag: the pushed
tag, or on a branch the project tag from `tools/release/version.sh`. Only a tag
push reaches the single publishing step; a rehearsal runs the same graph, skips that
step and creates or updates no release. The rehearsal's hosted behavior (job names
and the called workflow's concurrency) is confirmed only by its first dispatch, and
`tools/ci/check_rehearsal.py` asserts the result of that run from
`gh run view --json jobs`. The check workflow's concurrency group is
`dreamblast-check-<event>-<ref>` so a called copy cannot cancel the release run.

The `build` job holds `contents: read`, checks out with `fetch-depth: 0`, and
runs one configure/build inside the pinned `ubuntu:22.04` image:
`tools/release/build-release.sh --tests` builds with `BUILD_TESTING=ON`,
`DREAMBLAST_TIER=portable`, `DREAMBLAST_PLAYER=ON`, `DREAMBLAST_LIBRETRO=ON` and
Release at `--parallel 4`, runs the portable CTest inventory once with
`--no-tests=error` and a JUnit report, installs the library and stages the
player and libretro bundles from that same build directory. The only excluded
suite is `vector_contract`, which needs the retained v0.5 corpus and stays in
the local canonical check. The job verifies `sha256sum -c SHA256SUMS`, runs the
shipped player `--self-test` from the extracted player tarball inside the same
pinned image, and boots a disc with the SDK unpacked from the library tarball
(`tools/release/check_library.py`), both before upload. It then uploads the three tarballs, `SHA256SUMS` and
`BOOT-SCOPE.md` as the `release-assets` artifact. It creates no release and
holds no write permission.

The `publish` job alone holds `contents: write`. It downloads the artifact,
re-verifies `SHA256SUMS`, runs `tools/release/check_assets.py` on the downloaded
directory, and runs `tools/release/release-notes.sh` to append the
exact checksums to the reviewed notes named by the pushed tag,
`docs/releases/v0.13.md` for `v0.13`. The set check compares the directory and
`SHA256SUMS` in both directions, refusing an unlisted file, a missing file, a
duplicate or malformed line, an unsafe name and a digest mismatch. The upload
names are read from `SHA256SUMS` and `SHA256SUMS` itself is added, so the
uploaded set is the checked set. The generator
refuses notes that omit a required scope token and never edits an
asset. Publication is idempotent and happens in one step: when the release
already exists all five assets are uploaded with `gh release upload --clobber`,
otherwise `gh release create --verify-tag` creates it with the reviewed notes.
The workflow keeps the per-ref concurrency guard with `cancel-in-progress:
false`, full-SHA action pins, `persist-credentials: false` and job timeouts, and
adds no cache. It is triggered only by an owner-chosen tag, never by a push to
`main`, and no release is created by the preparation itself.

The definition was checked against live [GitHub workflow syntax](https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax).
The official [checkout v7.0.1 release](https://github.com/actions/checkout/releases/tag/v7.0.1)
resolved to commit 3d3c42e5aac5ba805825da76410c181273ba90b1; its pinned action
uses Node24 and requires Actions Runner2.327.1 or newer. The skill-referenced
ci_monitor helper was absent from installed locations; official live documentation,
release/ref metadata and local YAML checks supplied static validation instead.
No helper was installed and no CI operation was dispatched.

## Historical fixed-work measurement: v0.1 diagnostic baseline

The measurement below is retained as historical evidence from the v0.1
diagnostic-only implementation. It is not a benchmark of the current scene
profile or a current Dreamcast performance claim. `tools/measure.py` can create a
new report after a passing check of the exact current artifacts.

Run after a passing canonical check of the exact artifacts:

```sh
python3 -I tools/measure.py --build-dir build --config Release --output build/measurement.json
```

The report this command writes contains all raw samples and exact
SHA-256 identities of the benchmark, runner, core archive and measurement sources,
plus compiler/configuration/profile/fixture identity. The workload is the original
BRA -2/NOP loop: exactly one million retired instructions, with initial registers,
PC, pending branch and untouched RAM independently checked before timing qualifies.
Wrong state/work/calls/identity and missing measurement fields reject in CTest.
A stale passing check, changed verifier/test/inventory source or artifacts changing
during measurement also refuse. The check hashes its verification inputs before
and after execution; measurement compares the same source set. An actual CLI
control changed a test source after check, observed refusal without an output
report; a separate control changed the independent consumer CMake recipe and
also refused. Both exact inputs were restored before final measurement.

Observed on local macOS arm64, AppleClang Release, three fresh processes per shape:

| Public calls | Median process elapsed | Retired instructions / host second | Process elapsed / call |
|---|---:|---:|---:|
| 1 × 1000000 | 5.458 ms | 183.21 million | 5.458 ms |
| 1000 × 1000 | 5.713 ms | 175.03 million | 5.713 µs |

Observed peak resident memory was 1474560 bytes per native process.
Each fresh measurement worker owns exactly one child; getrusage reports that
terminated child. Linux specifies KiB in its [current primary manual](https://man7.org/linux/man-pages/man2/getrusage.2.html).
On Darwin the current [XNU implementation](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/kern/kern_resource.c)
assigns resident_size_max directly; its [public structure](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/mach/task_info.h)
defines bytes. The older archived Apple man page says kilobytes and is not used
for Darwin conversion. Other platforms explicitly report unavailable memory.
This is process RSS, including runtime overhead, not the core's allocation size.

Elapsed includes process startup/teardown and scheduling. Dividing it by calls
is not isolated API latency. The batch difference estimates 0.255 µs per extra
call in these samples. The estimate includes process/scheduling noise, can change
sign, and is not a stable performance advantage or isolated API cost. Retirements are not guest cycles; this tiny loop says nothing
about real-time Dreamcast/game performance.

The captured canonical Release check took 3.255 s: tests were the slowest stage
(2.710 s), and installed_consumer the slowest suite (2.162 s). The final Release and sanitizer checks ran sequentially. These remain
scheduling-sensitive local observations, not hosted CI measurements. Fresh install/relocation builds prove distinct package
boundaries and remain required. No speculative cache, dependency or extra matrix
cell was added. The generated identity header already preserves timestamps when
unchanged, eliminating observed duplicate compilation on repeated configure.

## Remaining qualification and next promotion

Most SH-4/FPU/MMU/cache/exception behavior, full memory/device maps, clock scheduling,
Holly/PowerVR, AICA/ARM/DSP, Maple/analog devices/VMU, firmware/disc boot, media,
persistence, raw A/V and real presentation are unimplemented or unqualified.
Only local tested target/configuration results are evidence; hosted, Windows,
browser and hardware routes remain unqualified. Repeatable hashes prove identity
or repeatability; differential emulator agreement alone is not hardware truth.

Two original compiled C guests now exercise the narrow direct-load scene route,
including a continuing input/pixel journey through an installed/relocated SDK
and native AppKit drawing. This does not establish general homebrew, game or
hardware compatibility. Further CPU/device/clock, firmware/media and VMU work
needs a separately selected milestone. Publication/license/visibility remain
owner decisions. The full goal remains accurate, useful, performant Dreamcast play.

## Compiled milestone qualification

The current required inventory contains 103 suites: 81 portable and 22 local-toolchain.
The libretro contract suite checks the two ES-DE system files, the adapter disc entry points and the bundle member set.
It runs on macOS and Linux and writes nothing inside the repository.
The `split_report` suite checks the milestone-close churn report, with ordered first-match classes, paired renames,
separated binary rows, deletes counted as removed lines, and a nonzero exit for an unclassified path or an empty
range; the report itself is produced at milestone close and is not a gate.
The portable GD-ROM syscall suite exercises the declared BIOS vector through
the interpreter with an in-memory sector reader. The largest PIO request stages
16 raw sectors in a 37,632-byte stack buffer before writing guest RAM; the
GD-DMA engine streams past that bound into a validated guest destination.

The retail probe lane runs on generated firmware and generated discs only. `tools/bios_image.py`
writes a deterministic, hand-encoded 2 MiB BIOS and a 128 KiB flash from a seed. Its default
`terminal` program loads SR with BL clear, loads VBR, reads SR back, takes TRAPA #0x15, returns
through the RTE handler at ROM offset 0x100 and stops on an explicit unsupported `0xFFFF` word; the
generated lane drives `dreamblast-disc-boot` to one `schema:2` observation at the `BIOS-entry` stage
with the named `unsupported_opcode` stop, a retired count greater than zero and two identical
repeats. That program covers the SH-4 system instructions (LDC, STC, RTE and TRAPA) and general
exception entry at `VBR + 0x100` on generated firmware; it does not claim that a real BIOS or a retail
title has booted. The boot profile's declared reset state is SR `0x700000F0` with BL set, VBR 0 and
FPSCR `0x00040001` (`DB_FPSCR_INITIAL`). The retail handoff constants (PC `0xAC010000`, SR
`0x700000F0`, VBR `0x8C00F400`, FPSCR `0x00040000` and CCR 0) are the Phase 44/45 target and are not
claimed in this phase.

A second generated program, `g1`, drives the G1 path end to end. It loads every constant from its
literal pool before arming `SB_SECUR_EADR` with `0x1FFFFF`, reads the whole 2 MiB ROM as guest data
in address order with a register-arithmetic pointer, and confirms `SB_SECUR_STATE` reads 3. It then
sets `SB_GDAPRO`/`SB_GDSTAR`/`SB_GDLEN`/`SB_GDDIR`/`SB_GDEN`, sends a seven-sector IP-area `CD_READ`
at LBA 45000, polls `G1_STATUS` until the drive reports the packet processed, starts `SB_GDST`, and
compares the delivered 16-byte `SEGA SEGAKATANA ` header. On a match it repeats the setup for the
nine-sector bootstrap at LBA 45007, reads `SB_GDLEND` and stops; on a header mismatch it stops at a
distinct declared terminal word before any bootstrap read. The probe projects stage `disc-read` from
the first completed GD-DMA transfer and stage `IP.BIN` from the bootstrap read or a second
completion, each cross-checked with the per-process reader log; a plain read anywhere in 45000-45015
does not reach `IP.BIN`. The exact IP-area read length is unresolved (seven sectors is the research
reading; a single 16-sector read would also cover the area), and the predicate does not depend on
it. A stage reached is never a boot: only `status: returned` is success. The report carries a
top-level `security` object `{state, computed, expected}` and the `firmware` object
`{present, size_ok, flash, source, region, state}`; the driver recomputes the byte-wise 0x1104-fold
sum over the BIOS bytes it holds and records the little-endian trailer at `0x1FFFFE`. A checksum
mismatch is named `security_mismatch` (registry code 25) and never reported as a boot; the generated
corrupt-trailer control asserts state 2, zero DMA completions and no `disc-read`, while the
bad-`SEGA SEGAKATANA` synthetic disc stops at the declared mismatch terminal, earlier and at a
different PC than the good disc's later terminal, proving the predicate is not constant.

The security path is the exact G1 checksum, not a recorded unlock: the core computes HOLLY's
documented byte-wise sum over the BIOS bytes the guest reads and sets `SB_SECUR_STATE` to 3 only on
a match, leaving the ATA window blocked and reading `0xFFFFFFFF` once the checksum has completed a mismatch (state 2). The corrupt-ROM
negative control proves the blocked state and no disc read. This choice is costly to reverse: the
unlock path is public boot behavior recorded in the probe report and release notes, and changing it
later changes the evidence and its negative control. Switching to a recorded trusted-BIOS unlock is
an explicit owner sign-off, never an automatic fallback. The boot-file read is proven by the
generated >16-sector DMA control (`tests/test_gd_g1.c`, the DMA transfer case) plus the owner-local
genuine-GDI lane; the PIO path keeps its 16-sector cap.

The real-BIOS lane is owner-local: it needs the build gate and the private flag. In a probe-enabled
build the owner runs `dreamblast-disc-boot --bios <owner-bios> --flash <owner-flash>`; the expected
evidence is one `schema:2` observation at `IP.BIN` or beyond with a named stop, a retired count
greater than zero and identical repeats. CI records this lane as `unavailable` and unobserved, never
as a pass. A wall-clock timeout is an error class and is excluded from any ranking. The reason
registry in `docs/probe-reasons.json` is append-only and pinned, so every published code keeps its
number.

The boot profile's accepted-but-unmodelled register windows are published in the tracked
`docs/boot-stub-ledger.json`. The ledger is append-only evidence that an access was accepted and
recorded: it is one-to-one with the runtime stub table in `src/db_boot.c`, pinned by
`tests/test_boot_ledger.py`, and it is not a claim of cache, device or timing accuracy. The declared
open bus reads 0 and records unmapped writes; that constant is a project declaration, not a hardware
measurement. The boot cache arrays at `0xF0000000`, `0xF1000000`, `0xF4000000` and `0xF5000000`
accept and record writes only: no cache-hit, invalidation or write-back accuracy is claimed.

**Boot-profile port B and SPG timing (2026-12-21, owner-local evidence).** Three model corrections
came from the retail BIOS run, and each is pinned by a regression rather than claimed as hardware
accuracy. `PCTRA` is one 32-bit control register at `0xFF80002C` (two bits per pin: bit 2n = PBnIO,
bit 2n+1 = PBnPUP) and `PDTRA` is 16-bit at `0xFF800030`; the boot profile's PDTRA now samples pins
by direction instead of echoing the latch — an output pin reads its own latch, an input reads the
external level, PB8/PB9 return the declared composite cable on bits 9:8, and PB0/PB1 are a tied
loopback pair (`tests/test_boot_intc.c` pins the ROM's 3→3→0→3→3→0 self-test). The boot profile also
accepts the interlaced SPG timing the BIOS programs (PAL 625 lines × 864 columns, `SPG_LOAD`
`0x0270035F`) while the video profile keeps its pinned progressive 524-line class, and it decodes the
indexed load/store family (`0x0nmC/D/E` loads, `0x0nm4/5/6` stores) plus `STC Rm_BANK,Rn`
(`0x0nm2`, bank number in bits 6-4 with bit 7 set). Those three additions are evidence-driven CPU and
device coverage, not a general compatibility claim: the Core stays at its 3,500-line stop, and the
owner-local run is never a pass.

**GD-ROM ATA window and access width (2026-12-21, owner-local evidence).** The GD-ROM block at
`0xA05F7000` is a 1/2-byte window: the task-file registers (`0x18` alternate status / device
control, `0x84`–`0x9C`) now accept a 16-bit access with the register byte in the low lane, and a
longword access is the refused width. The boot-profile checksum gate no longer closes the ATA window
while the checksum is unarmed or in progress — the retail BIOS arms at the G1 bus reset and then
brings the drive up, so the earlier "closed until state 3" rule deadlocked it at the alternate-status
poll. The gate now closes only on a completed mismatch (state 2): a corrupt BIOS reads
`0xFFFFFFFF` from the task file and its task-file writes are dropped without moving a counter or the
drive. This is a project security model for the probe, not a hardware claim; the hardware has no such
gate. `tests/test_boot_cpu.c` and `tests/test_gd_g1.c` pin the open and closed arms.


```sh
python3 -I tools/check_host.py --stage all --build-dir build-phase9-core
DREAMBLAST_BUILD_DIR=build-phase9-sanitized sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON
python3 -I tools/check_interactive_host.py verify-controls --scratch build-phase10 --toolchain build-phase9 --timeout 60
python3 -I tools/qualify_compiled.py --release-build build-phase9-core --sanitizer-build build-phase9-sanitized --toolchain build-phase9 --scratch build-phase10 --old-native-dir build-phase9-core/host-check --output build-phase11/qualification.json
```

The qualifier reads current admissions, each configuration's executed JUnit and
retained raw SDK controls, and both native lanes. It checks current source,
Core, guest, executable, run and PID identities and exact semantic rejection
reasons. Missing, skipped, stale or unavailable required evidence refuses.
It writes only its owned local summary and never reruns semantic children.
Original and installed macOS archives are bound by separate exact hashes:
installation's `ranlib` may change only the known first BSD symbol-index date
field. Every other byte and total length must match; unknown headers refuse.

Automation stays in the background. Real keyboard/focus checks briefly activate
only Dreamblast's own window after availability and responder preflight; announce
those finite intervals on a shared Mac. The old focus-transition selftest also
records availability at each transition and stops if foreground availability is
lost; it never reactivates in response to a failed check. The qualified environment requires a
LaunchServices route outside its command sandbox. This changes no privacy or
capture settings. The compiled driver independently encodes the old 484-byte
resource from checked source; it needs no historical native run directory.

Keep retired guest work, copied framebuffer pixels, guest PCM frames, host elapsed
seconds and process RSS bytes distinct. Bitmap-cache drawing is not physical
screen capture; audio callback consumption is not audibility. Optional capture
may remain unavailable. The hosted fast lane runs automatically on push and
pull request; the native lane remains manual, default-false and gated. Neither
provisions the compiled toolchain/manifests, so the full compiled qualification
is local until those prerequisites and authority are separately resolved. No
hosted compatibility, timing or exact-artifact claim is inferred.

## Check costs

The check measures itself. Its report holds, per tier, the suite count and the sum of the suites' JUnit
times, the five slowest suites, and the stage seconds. A `delivery_wait_seconds` field appears only when
someone measured a wait and supplied it in `DREAMBLAST_DELIVERY_WAIT_SECONDS`; it is never defaulted and
a malformed value fails the check. Costs are measured per run and describe that run only. The two full-check
figures below were measured on an earlier tree of this milestone, before the review fixes to tests, tools and
documents; they are historical measurements, not figures for the final tree.

Full tier, Release, AppleClang 21 on an arm64 macOS host with 18 logical processors, one CTest
invocation after another (portable suites first, then the local-toolchain suites), on a warm build
directory: 73 suites. The 52 portable suites summed 84.632 seconds and the 21 local-toolchain suites
summed 15.854 seconds. The five slowest portable suites were `holly_mutation_lane` (14.899 s),
`measurement_contract` (9.178 s), `float_mutation_lane` (7.543 s), `installed_consumer` (7.079 s) and
`serial_mutation_lane` (5.819 s). The five slowest local-toolchain suites were `video_guest_contract`
(4.281 s), `outside_program_consumers` (3.742 s), `integer_vectors` (1.334 s), `video_guest_admission`
(0.833 s) and `interactive_guest_admission` (0.678 s). The stages took 0.357 seconds to configure,
0.631 seconds to build (warm), 0.014 seconds to take inventory, 84.670 seconds (portable tests),
15.875 seconds (local-toolchain tests) and 0.284 seconds (evidence); the whole run took 102.258 seconds.
The host was shared with another project's builds, so the load was high during the run.

Full tier, Clang with AddressSanitizer and UndefinedBehaviorSanitizer, Debug, same host, run serially
after the Release run: 73 suites. The 52 portable suites summed 165.710 seconds and the 21
local-toolchain suites summed 114.415 seconds; the whole run, including configure, build, inventory and evidence,
took 283.374 seconds. The five slowest portable
suites were `holly_state` (43.530 s), `installed_consumer` (42.181 s), `holly_mutation_lane` (11.928 s),
`measurement_contract` (8.170 s) and `holly_state_probe` (5.473 s). The five slowest local-toolchain
suites were `video_guest_contract` (83.733 s), `integer_vectors` (11.724 s), `float_vectors` (4.149 s),
`outside_program_consumers` (3.328 s) and `outside_program_run` (3.049 s). The portable tests stage
took 165.735 seconds against its 180-second bound, a margin of about 8 percent. Two earlier attempts
at this check on a heavily loaded host exceeded that bound, and one test bound (the compiled video
guest contract, 30 to 150 seconds) was raised; the stage bound was not widened. The thin margin and
the effect of load are measured; the cause of the slowdown under instrumentation is inferred, not
measured.

The two runs were serial, and the Holly mutation lane runs its mutants concurrently inside its own
suite (four workers). Costs describe those runs only and vary with host load. No delivery wait was
measured for either run.

## Phase 12 system state and exception entry evidence

This section records what the v0.4 system-state work proves and what it does not. The
scene profile `dreamcast-direct-load-scene` gained these forms; the diagnostic profile is
unchanged and refuses every one of them, and the public API revision stays 5.

**Supported forms and the SR model.** `LDC Rm,{SR,SSR,SPC,VBR}`, `LDC.L @Rm+,{SR,SSR,SPC,VBR}`,
`STC {SR,SSR,SPC,VBR,SGR},Rn`, `STC.L {SR,SSR,SPC,VBR,SGR},@-Rn`, `RTE`, `TRAPA #imm` and
`MOV.L @Rm+,Rn`, each taken from the SH7750 Hardware Manual (Renesas R01UH0456EJ0702 Rev. 7.02)
Table 7.8 or Table 7.3. SGR is readable through STC and STC.L only. SR keeps the nine modelled
bits (mask 0x700083F3: MD, RB, BL, FD, M, Q, IMASK, S, T). T is held in one place, a value written
to SR is masked, SSR, SPC and VBR keep every bit written (the manual operation lines for the SSR loads carry
no mask; what SSR reserved bits read back as on hardware is not documented there), and writing RB exchanges R0-R7 with the
inactive bank. `LDC.L @Rm+,SR` increments Rm in the bank that was active before the write.
`MOV.L @Rm+,Rn` with m equal to n keeps the loaded value and does not increment. A faulting
`LDC.L`, `STC.L` or `MOV.L @Rm+,Rn` commits nothing.

**Entry rule A and the slot stop.** An exception is taken only at an instruction boundary with no
pending branch, so a branch and its slot behave as one instruction and SPC receives the branch
destination plus two for a TRAPA that is a branch target. `TRAPA` saves SPC, SSR and SGR, loads TRA
and EXPEVT (0x160), sets MD, RB and BL, exchanges the bank and continues at VBR+0x100. It retires
and counts one instruction and uses no extra budget, so `run(a)+run(b)` equals `run(a+b)`. In the
boot profile a TRAPA accepted while SR.BL is set instead stops `DB_STOP_BL1_EXCEPTION` with
`fault_address` 0x160 and the faulting PC and opcode, and retires nothing; every older profile
keeps its generic unsupported stop. A
VBR+0x100 that wraps, is odd or lies outside RAM commits the entry and then stops `FETCH_FAULT`,
repeatably. `RTE` restores SR and the bank before its delay slot runs, so a faulting slot stops
with the branch to SPC still pending. `TRAPA`, `RTE`, `LDC Rm,SR` and `LDC.L @Rm+,SR` in the delay
slot of `BRA`, `JMP`, `BF/S` or `RTE` stop `ILLEGAL_SLOT` in the scene profile (and
`UNSUPPORTED_OPCODE` in the diagnostic profile). The architectural slot-illegal exception (0x1A0)
is not generated.

**The P4 window.** As of Phase 12, a guest 32-bit aligned access reaches only TRA (0xFF000020),
EXPEVT (0xFF000024) and INTEVT (0xFF000028); values are stored as written. Every other address in the
window, byte or word access to those registers, unaligned access, the 0x1F0000xx area-7 alias and
every diagnostic-profile access keep the `LOAD_FAULT` or `STORE_FAULT` they had before Phase 12.
`db_read_memory` still refuses the whole window and `db_snapshot` carries no system register.
`tests/fixtures/sh4/system_p4_baseline.json` holds the 76 refusal lines printed by the unmodified
Core (commit f7c0729); the current Core prints the identical lines and the provenance suite
requires the committed table to render to them. This is regression evidence, not an oracle. Phase 13
later added the TMU0 registers and IPRA to the scene window (see the Phase 13 section below), so
"only" no longer holds there.

**Declared simplifications.** These are declared model choices, not hardware claims: the initial
SR is MD=1 RB=0 BL=0 IMASK=0xF (not the 0x700000F0 reset value) and EXPEVT, INTEVT, TRA, SSR, SPC,
SGR, VBR and the inactive bank start at zero; EXPEVT, INTEVT and TRA keep reserved bits as
written; `LDC`/`LDC.L` SR with MD=0 and `RTE` with SSR.MD=0 are refused; and `TRAPA` with BL=1 is
refused with "manual reset transition not modelled".

**Scene unsupported tokens.** As of Phase 12, the scene profile `unsupported` string gained
`interrupts`, `TMU`, `other-P4`, `SLEEP`, `user-mode`, `slot-illegal-exception`,
`exception-reset-state` and `GBR-DBR-BANK`; Phase 13 later removed `interrupts` and `TMU` from it
(see the Phase 13 section below). Stops: the MD=0 and SSR.MD=0 refusals (token `user-mode`),
`TRAPA` with BL=1 (`exception-reset-state`), the SGR loads, GBR, DBR, Rn_BANK, SLEEP and every other
undecoded neighbour encoding (`GBR-DBR-BANK`, `SLEEP`) all stop `UNSUPPORTED_OPCODE` with nothing
retired and `fault_address` 0; a slot violation stops `ILLEGAL_SLOT` (`slot-illegal-exception`); an
access outside the three registers stops `LOAD_FAULT` or `STORE_FAULT` at the access address
(`other-P4`); since Phase 13 the scene window holds eight private registers, not three.

**Independence limit.** Every expected value is author-derived from the manual (the SH7750 manual is
primary and the ST/Hitachi SH-4 core architecture document is a second reader) and written before
the Core change; no hardware or third-party emulator result was consulted. The literals are
therefore not an independent oracle. `tests/fixtures/sh4/system_literals.json` records the
citation, kind and second reader per literal and the red run against the unmodified Core.

**Not qualified by Phase 12.** Hardware timing, SH7091 equivalence, interrupt acceptance and any
timer, FPU, MMU, cache, Holly or ASIC behaviour, and requalification of the new Core on the native
host (a separate later step). The TMU0 timer and its interrupt were qualified afterwards, in
Phase 13 below.

**Reproduce.**

```sh
DREAMBLAST_BUILD_DIR=build-v04 sh scripts/check.sh
DREAMBLAST_BUILD_DIR=build-v04-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON
build-v04/db-system-state --group p4-neighbours
python3 -I tests/test_system_metadata.py --group provenance
python3 -I tests/test_system_metadata.py --group crosscheck --toolchain build-phase9
python3 -I tools/measure.py --build-dir build-v04 --config Release --samples 10 --output build-v04/measurement-after.json
```

The five Phase 12 controls (wrong vector, wrong literal, missing output, delay slot and
unsupported form) each print `CONTROL NAME reason=...` with a distinct observed reason from
`system_state`; the installed and relocated consumer reproduces the first three.

**Measured cost (this host, AppleClang 21.0.0.21000101, arm64 Darwin, Release).** The canonical
Release check took 15.9 s in total (15.1 s of CTest) for 28 suites, against 13.0 s of CTest for
the 22 suites before Phase 12, and the Debug ASan/UBSan check took 24.3 s (22.0 s of CTest). `system_state` takes 0.19 s, `system_state_probe` 0.03 s,
`system_provenance` 0.09 s and the local-tier `system_encoding_crosscheck` 0.05 s. The fixed-work
benchmark medians (10 samples) were 7.197 ms and 7.032 ms for chunks of 1,000,000 and 1,000 on the
f7c0729 Core and 7.051 ms and 6.765 ms after, a change of -2.0% and -3.8% that is inside the
observed run-to-run noise; no improvement is claimed. The Core grew by 183 inserted lines over
`src/` and the header since f7c0729, against the 1,200-line v0.4 bound.

## Phase 13 TMU0 timer interrupt evidence

This section records what the v0.4 timer work proves and what it does not. The scene profile
`dreamcast-direct-load-scene` gained TMU0 and the TMU0 field of IPRA; the diagnostic profile is
unchanged and refuses every timer access, the public header is byte-identical to commit f7c0729 and
the API revision stays 5. Sources are the SH7750 Hardware Manual (Renesas R01UH0456EJ0702
Rev. 7.02): Table 12.2 (p.339), sections 12.2.2 to 12.2.6 (pp.342-349), 12.4 and 12.5 (pp.355-356),
Table 5.2 (p.153), sections 5.6.3 and 5.7 (pp.180-182) and sections 19.3 and 19.4 (pp.835-844).

**Registers.** TSTR (8 bits, 0xFFD80004, reset 0x00), TCOR0 and TCNT0 (32 bits, 0xFFD80008 and
0xFFD8000C, reset 0xFFFFFFFF), TCR0 (16 bits, 0xFFD80010, reset 0x0000 with UNF bit 8, UNIE bit 5
and TPSC bits 2:0) and IPRA (16 bits, 0xFFD00004, reset 0x0000, TMU0 level in bits 15:12). They
exist in the scene profile only, at exactly these widths and addresses. An 8-bit or 16-bit store is
masked to its width and narrow loads sign-extend, so IPRA 0xF000 read through `MOV.W` gives
0xFFFFF000. `db_read_memory` still refuses the whole window and `db_snapshot` carries no timer
field.

**Time model (declared, not hardware timing).** TCNT0 decrements once per 16, 64 and 256 retired
instructions at TPSC 0, 1 and 2 (`/4`, `/16` and `/64`), and a period is TCOR0 + 1 ticks.
Counting starts when the store that sets STR0 retires, so the anchor is the retired index of that
store plus one, and a TCNT0 read returns the count as of the instruction before the reading one. A
TCNT0 write, a TPSC change and an STR0 0-to-1 transition restart the tick phase at the write; a
TCOR0 write only changes the reload value used at the next underflow, and a TSTR write that keeps
STR0 or a TCR0 write that only clears UNF moves no phase, so the period between entries does not
drift with handler latency. UNF is set by an underflow, coalesces while set, is cleared by writing 0
and is unchanged by writing 1. The model is one retired instruction per Iclk with Pck = Iclk/4; it
is separate from the call budget, the snapshot and the audio sample count.

**Acceptance.** The entry is taken only at an instruction boundary after the unchanged fetch check,
with no pending branch, UNF and UNIE set, the IPRA level greater than SR.IMASK and SR.BL clear. A
request held by BL, a low IPRA level or a high IMASK stays asserted and is taken at the first
boundary after the guest clears BL, raises IPRA or lowers IMASK. Entry saves SPC, SSR and SGR,
loads INTEVT 0x400, sets MD, RB and BL with the R0-R7 bank exchange (no exchange when RB was
already set), leaves IMASK and T unchanged, continues at VBR+0x600 and consumes no budget and no
tick. A due boundary on a delay slot enters after the slot with SPC equal to the branch target. A
call whose budget ends at a due boundary leaves the entry to the next call, so `run(a)+run(b)`
equals `run(a+b)`. A VBR+0x600 that wraps or leaves RAM commits the entry and then stops
`FETCH_FAULT`, repeatably.

**Refusals.** A TCR0 write with CKEG bits, reserved bits or TPSC above 2 and a TSTR write with any
of bits 7:1 stop `UNSUPPORTED_OPCODE` with nothing changed, the register address as
`fault_address`, the store word as `opcode` and retired unchanged (tokens `TMU0-time-synthetic` and
`TMU1-2`). TOCR, TCOR1, TCNT1, TCR1, TSTR2, ICR, IPRB, IPRC, every other width of the five
registers, unaligned and area-7 accesses and every diagnostic-profile access keep the
`LOAD_FAULT` or `STORE_FAULT` they had before the timer. `tests/fixtures/sh4/timer.json` holds the
77 lines printed by the pre-timer Core for 76 such accesses; the current Core prints the identical
lines and the provenance suite requires the committed table to render to them. This is regression
evidence, not an oracle.

**Simplifications.** No interrupt response latency and no flag-update race are modelled, the
request is level-sensitive (UNF and UNIE), UNF write-1 is a no-op, and while a request is asserted
but masked or blocked the slow path runs at every instruction. The scene `unsupported` string lost
`interrupts` and `TMU` and gained `interrupts-other-than-TMU0`, `TMU1-2`, `TOCR`, `input-capture`,
`Holly-INTC`, `VBlank`, `retail-timing`, `cycle-accurate`, `interrupt-latency` and
`TMU0-time-synthetic`; the diagnostic string is unchanged. Every expected value is author-derived
from one manual (no second reader of the timer or interrupt chapters, no hardware or third-party
emulator result), so the literals in `tests/fixtures/sh4/timer_literals.json` are not an
independent oracle.

**Boundary behaviour pinned.** A timer with STR0 clear neither counts, arms nor underflows: a masked
request left asserted across a stop, a TPSC change and a TCNT0 write of 0 are each idled past the span
an underflow would need and TCNT0 and UNF do not move, and a TCOR0 write with STR0 clear leaves TCNT0
alone. A STR0 stop and a TPSC change freeze TCNT0 at the write's own retired index, checked on a tick
edge and one instruction before it. A count of zero is one tick for the first underflow and for every
period. IPRA keeps all 16 bits and a write replaces it. The probe also checks after every single step
that an armed event needs STR0 and is not in the past and that the cached wake-up equals its
definition.

**Not qualified by Phase 13.** Hardware timing, SH7091 equivalence, Holly or ASIC interrupt
routing, VBlank, TMU1, TMU2, TOCR and input capture, SLEEP, a general event scheduler, and
the separate requalification of the new Core on the native host.

**Reproduce and measured cost.** At the end of Phase 13 the required inventory held 33 suites; the timer ones are
`timer_state`, `timer_state_probe`, `timer_mutation_lane`, `timer_provenance` (portable) and
`timer_encoding_crosscheck` (local toolchain).

```sh
DREAMBLAST_BUILD_DIR=build-v04 sh scripts/check.sh
DREAMBLAST_BUILD_DIR=build-v04-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON
build-v04/db-timer-state --group controls
build-v04/db-timer-state --group p4-neighbours
python3 -I tests/test_timer_metadata.py --group mutation --cc cc --include include --generated build-v04/generated/Release --suite tests/test_timer_state.c --probe tests/test_timer_probe.c --core src/db_cpu.c src/dreamblast.c
python3 -I tests/test_timer_metadata.py --group provenance
python3 -I tests/test_timer_metadata.py --group crosscheck --toolchain build-phase9
python3 -I tools/measure.py --build-dir build-v04 --config Release --samples 10 --output build-v04/measurement-after.json
```

**Measured cost (this host, AppleClang 21.0.0.21000101, arm64 Darwin, Release, load average about 7).**
The canonical Release check took 19.1 s in total (18.2 s of CTest) for 33 suites, against 15.3 s of CTest
for the 28 suites before Phase 13, and the Debug ASan/UBSan check took 29.1 s (26.8 s of CTest) and passed
with no sanitizer finding. `timer_state` takes 0.22 s (0.65 s under the sanitizers), `timer_state_probe`
0.06 s, `timer_mutation_lane` 1.7 s for its baseline and ten mutants, `timer_provenance` 0.25 s and the
local-tier `timer_encoding_crosscheck` 0.12 s. The fixed-work benchmark medians (10 samples) were 7.144 ms
and 6.936 ms for chunks of 1,000,000 and 1,000 on the Phase 12 Core and 7.172 ms and 7.071 ms after, a
change of +0.4% and +1.9% that is inside the observed run-to-run noise; no regression or improvement is
claimed. The Core grew by 311 inserted lines over `src/` and the header since f7c0729, against the
1,200-line v0.4 bound; `src/dreamblast.c` plus the header total 1,305 lines.

## Phase 14 compiled paced journey evidence

This section records what the v0.4 paced journey proves and what it does not. The guest, the
consumers and the native lane are described in [compiled guest reproduction](compiled-guest.md#paced-guest).

- **Paced guest.** An original compiled C guest draws one 16 by 16 tile per completed TMU0 underflow,
  only inside its interrupt handler. TCOR0 is 0x100 at divide-by-4, so the period is 4,112 retired
  instructions, against a measured handler of 1,151 retired instructions with A released and 1,153
  with A pressed.
- **Time model.** TCNT0 decrements once per 16, 64 and 256 retired instructions at TPSC 0, 1 and 2.
  This is a declared synthetic model, not cycle-accurate, and no hardware timing is claimed.
- **Oracle independence limit.** Every expected value is author-derived from manual-cited literals
  (the Renesas SH7750 hardware manual, with a second reading of the same tables); the same author read
  the documents, wrote the expectations and wrote the decode, so there is no second independent author,
  hardware or third-party result.
- **Unqualified claims.** Hardware timing, Holly, ASIC and VBlank routing, KOS, retail software, FPU,
  physical output, SH7091 equivalence and hosted CI.
- **Tiers.** The portable tier needs CMake 3.26 or newer, Python 3.9 or newer run with assertions, a C17
  compiler, POSIX process groups, and a git checkout that contains the full history of the test-card
  pattern spec and guest (the provenance suite's freeze-order control refuses when ancestry cannot be
  established), with no network, no SH-4 toolchain and no retained build directory;
  select it with `-DDREAMBLAST_TIER=portable`. The local-toolchain tier is the default and also needs the
  pinned SH-4 toolchain and the admitted guest build directories. The hosted workflow's fast job passes
  the portable tier flag, but the workflow has never run.
  The tier called `portable` is the `portable` array of `tests/required-suites.json`; the tier called
  `full` is the whole `required` list, which is the portable array plus the `local_toolchain` array (the
  corpus lane, the toolchain-built guests and the checks that need the native host). Select a tier with
  `-DDREAMBLAST_TIER=portable` or `-DDREAMBLAST_TIER=full`; the names are kept for compatibility. In the
  full tier the check runs the portable suites first, in their own CTest invocation, then the
  local-toolchain suites, and records that order in its report.
- **Paced host rate.** The native animation rate follows the host's instruction budget per frame (each
  update runs until the next completed tick), not wall time.
- **Paced app launch.** The current paced qualification starts the AppKit self-test executable directly
  from its bundle and attributes the exact process image and process group. This exercises AppKit guest
  behavior; macOS LaunchServices delivery remains unqualified.
- **Own-window evidence.** Operating-system key delivery needs the app active with its window key, so it
  is unavailable unless the owner authorises one bounded foreground run, and unavailable evidence is never
  counted as passed. The authorisation is the driver's `--own-window authorised` argument, accepted only by
  `verify-own-window`; nothing else records the owner's decision, so that argument must be passed only on
  that authority.
- **Control evidence.** `tests/required-controls.json` lists the required control lines of the suites it
  names, each with its suite and tiers; a suite that prints counted control lines but is not named there
  asserts its own counts. The canonical check requires each entry for the selected tier exactly once, as a
  whole line, in its suite's JUnit output, refuses a truncated or empty output and a suite absent from the
  run, and records the ledger digest and entry count in `check.json`; CMake writes `CTestCustom.cmake` so
  passed-test output keeps its control lines. The paced lane has three controls, wrong pixel, unsupported
  instruction and no tick, each for the installed and the relocated consumer, and the paced decode suite's
  counted check lines are pinned too, so a deleted check changes a pinned line. The wrong divisor, wrong
  vector offset, masked, blocked, uncleared UNF, delay slot, split budget, wrong expected value and missing
  output controls are checked in the Release and sanitizer configurations; the timeout and harness-error
  controls belong to the compiled lane.
- **Measured cost.** On 2026-11-25 on an Apple Silicon Mac (AppleClang, one-minute load average 8 to 9
  at the start of each run, so these are indicative local elapsed times and nothing inside roughly twenty
  percent is a claim), after the review fixes the canonical Release check took 27.2 seconds in total
  (26.0 of CTest) for 42 suites and the Debug sanitizer check 36.7 seconds (35.5 of CTest). The same
  42 suites took 26.2 and 41.1 seconds before those fixes at a load average of 11 to 12, and the
  37-suite checks of the previous plan 24.1 and 34.1 seconds at 9.5. In the Release configuration the
  suites that carry the paced evidence took 1.8 seconds (`paced_mutation_lane`, a baseline and 25
  mutants), 0.06 seconds (`paced_provenance`), 0.09 seconds (`evidence_contract`) and 1.7 seconds
  (`paced_host_driver_contract`) and, in the local tier, 0.5 seconds (`paced_guest_admission`) and
  0.09 seconds (`paced_encoding_crosscheck`). These are not a performance guarantee.
- **Reproduce.**

```sh
DREAMBLAST_BUILD_DIR=build-v04 sh scripts/check.sh
DREAMBLAST_BUILD_DIR=build-v04-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON
DREAMBLAST_BUILD_DIR=build-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable
python3 -I tools/check_paced_host.py verify-positive --build-dir build-v04 --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60
python3 -I tools/qualify_paced.py --release build-v04 --sanitizer build-v04-san --scratch build-phase14 --toolchain build-phase9 --output build-phase14/qualification.json
python3 -I tests/test_paced_metadata.py --group provenance
python3 -I tests/test_paced_metadata.py --group mutation --cc cc --include include --generated build-v04/generated/Release --suite tests/test_paced_state.c --core src/db_cpu.c src/dreamblast.c
```

## Third-party instruction vectors

A separate local lane judges the Core's integer instructions against a third-party
corpus of single-step vectors generated by an emulator, the
[SingleStepTests SH-4 set](https://github.com/SingleStepTests/sh4/tree/48975cb1a9569abb5a0cba587013ea54edf79100),
pinned to one commit. The corpus is used fetch-only under the project's own
decision: the user fetches each file from the pinned commit, every file is
checked by size and SHA-256 against a manifest kept in this repository, and no
corpus data is stored in or redistributed by this repository. The upstream
notice can be read at the pinned link as information only; rights are not
inferred from a top-level licence, which does not settle every file.

```sh
python3 -I tools/vectors.py fetch
python3 -I tools/vectors.py verify
python3 -I tools/vectors.py judge --harness build/db-vector-judge
sh scripts/check-vectors.sh
```

The first command is the only one that uses the network and writes the corpus
under `build-vectors/`, which is ignored by version control. The second checks every
file against the manifest. The third runs the judge harness over the admitted
files and prints one line per file and a total; the last command runs all three,
with `DREAMBLAST_BUILD_DIR` naming the build directory that holds the harness.

The portable suites make no judgement: they check only that the lane's own
files, ledger and refusal paths are consistent, so a check without the corpus
passes without having judged a vector. Vectors that the ledger excludes are
counted under named rules, each with a cited fact: TRAPA (the corpus does not
record exception entry), privileged instructions decoded in user mode (an
exception the Core does not model), writes that switch to user mode (a declared
model choice), an RTE delay slot whose restore changes the register bank (the
corpus runs the slot on the old bank), unaligned fetches, unaligned data accesses
and a delayed branch to itself. A pass means agreement with an admitted subset of an
emulator-generated corpus. It is not hardware accuracy, and it does not qualify
timing, floating point or any unadmitted instruction.

Phase 17's final program-profile result judgment covers 151 files and 75,500
records from the [SingleStepTests SH-4 corpus at revision
`48975cb1a9569abb5a0cba587013ea54edf79100`](https://github.com/SingleStepTests/sh4/tree/48975cb1a9569abb5a0cba587013ea54edf79100).
It admitted 57,897 records and excluded 17,603 under the named rules above.
Sixteen additional files (8,000 records) were classified for manual or
explicitly unsupported forms only; their 4,006 admitted and 3,994 excluded
records are not Core result comparisons. PREF is the result ledger's one
no-file form, covered by a separate manual oracle and direct runtime check.
These counts describe agreement with the admitted emulator-generated subset;
they do not establish Dreamcast hardware accuracy. The complete per-form and
per-file accounting is retained in the Phase 17 evidence report.

## Single-precision float state and vector lane

The scene and program profiles execute a single-precision subset (the status register's
precision bit clear): register moves, the floating-point communication and status-register
transfers, the register-bank change and size change forms, pair moves, add, subtract and
multiply, and thirteen further forms: FDIV, FSQRT, FMAC, FLOAT, FTRC, FCMP/EQ, FCMP/GT,
FABS, FNEG, FLDI0, FLDI1, FLDS and FSTS. The diagnostic profile refuses every float form.
The public API change to revision 7 adds only the RGB555 format value, the maximum frame byte count and the video profile id; the float forms and results are read from guest RAM through it as before.
Every refused form stops explicitly, with the machine unchanged.

**Arithmetic rules.** Results use round to nearest even or round toward zero, as the
status register selects. The status register must have the denormal-flush bit set (a write
that clears it is refused), so a denormal operand is treated as a signed zero and a
denormal result is flushed to a signed zero. An invalid operation gives the canonical NaN
H'7FBFFFFF, never a host NaN pattern. FTRC saturates (positive overflow gives H'7FFFFFFF,
negative overflow H'80000000) and gives H'80000000 for a NaN, as the manual's table states.
FMAC is rounded once: a literal whose product and sum differ between one rounding and two
proves it. The model was written from the manual before the code, and the code was checked
against literals derived from the manual, not from the Core. Arithmetic never sets or
clears the cause and flag bits of the status register.

**FPU-disable exception.** In the scene and program profiles, while the status register's
FPU-disable bit is set, every word whose first four bits are F (except the undefined word
H'FFFD) and every load or store of the FPU communication or status register takes the
general exception, decoded or not, before any register, memory or status-register access.
The entry is at the vector base plus H'100 with event code H'800 (H'820 in a delay slot);
the saved program counter is the faulting instruction (the preceding delayed branch in a
slot, whose pending branch is dropped), the saved status register and stack pointer are the
values before entry, and the mode, register-bank and block bits are set while the disable
bit and the interrupt mask are unchanged. The faulting instruction retires nothing and the
entry consumes no budget, so a handler's first instruction runs in the same run call. A
handler must clear or restore the disable bit before returning to the faulting instruction.
An exception with the block bit already set stops as unsupported with the machine
unchanged in the scene and program profiles, while the boot profile names it
`DB_STOP_BL1_EXCEPTION` with event code H'800 (H'820 in a slot), the faulting PC and its
opcode; the diagnostic profile keeps refusing every float form. This entry state is
taken from the manual's exception tables; it is agreement with those literals, not hardware
accuracy.

**Refusals.** Double precision (the precision bit set, or the size and precision bits
both set), FIPR, FTRV, FSCA, FSRRA, FCNVSD and FCNVDS, any enable bit, a reserved
rounding mode and a status-register write without the denormal-flush bit are refused by
name and leave the machine unchanged. Pair moves require an 8-byte aligned address and
single moves a 4-byte aligned address. A pair store takes only memory whose writes cannot
refuse (RAM, sound RAM, bus memory, and video memory with room for both writes); a pair
store to a device register (PVR, Maple or AICA) stops with a store fault and changes
nothing, so the second write never refuses after the first lands. This is a Core policy,
not a statement about hardware.

**Vector lane.** A local lane judges the float forms against the same pinned corpus of
emulator-generated single-step vectors as the integer lane. It judges all 49 single-precision
files (24,500 records) and no file is refused by design. It compared 1,922 records bit for
bit, all agreeing, and excluded 22,578 under named rules written before the code:
SR.FD set 12,047, reserved rounding mode 6,173, denormal flush bit clear 3,099, refused
status-register writes 125, unaligned data accesses 1,105, FTRC positive saturation where
the corpus disagrees with the manual's table 6, and NaN results other than the canonical
pattern 23 (22 FSQRT records and 1 FMAC record). Four rules matched nothing and are
declared absent: enable bits, the precision bit, size and precision bits together, and a NaN
operand or result. Six further files for reserved single-precision encodings are
hash-checked and never judged, and 11 double-precision files are excluded by name; nothing
unjudged is counted as passed. The six FTRC disagreements and the 23 NaN-pattern records
are listed by file and record index in the lane's evidence record and are excluded, never
rewritten. A synthetic contract of 30 controls and nine lane controls show that the judge
rejects each seeded defect for its own reason. No downloaded data is committed.

**Own literals, mutants and determinism.** Where the corpus is thin or wrong, 8,306
literals in 17 groups (written from the manual before the code) check the reset and write
mask of the status register, the exception entry, NaN and denormal handling, FTRC and
FLOAT, FMAC double rounding, pair moves, and a flush example taken from the manual. A
retained mutation lane holds 29 named float mutants (round to nearest for round toward
zero, ignored denormal flush, ignored FPU-disable, a host NaN pattern, FMAC rounded twice,
both flush orders, an exception entry that consumes budget, and others), each killed by its
named group (the eight added last, which cover the saved address and pending branch of a
fault in a delay slot, the block-bit stop, the status register forms, the word H'FFFD,
FCMP/EQ, divide overflow and the FMAC sticky unit, are also held to a named case), plus eight self-controls that show a one-unit-wrong expected value failing.
A determinism group shows identical state across split run budgets, reset and two
interleaved instances, and a source scan shows the Core holds no host float token and no
mutable file-scope or static object. These figures are agreement with an emulator-generated
subset, never hardware accuracy.

**Compiled guest.** The [float guest](compiled-guest.md#single-precision-float-guest) runs
through the installed and relocated SDK consumers with eight failing controls per lane, each
failing for its own exit code and reason.

### Float guest controls

The float guest contract prints one line per failing control and a total:

```
CONTROL float installed-wrong-ulp reason=semantic_mismatch exit=77
CONTROL float installed-wrong-rounding reason=semantic_mismatch exit=77
CONTROL float installed-diagnostic-load reason=profile_refused exit=76
CONTROL float installed-diagnostic-float reason=unsupported_instruction exit=75
CONTROL float installed-unsupported reason=unsupported_instruction exit=75
CONTROL float installed-contract-fast reason=semantic_mismatch exit=77
CONTROL float installed-nearest-only reason=semantic_mismatch exit=77
CONTROL float installed-phase-swapped reason=semantic_mismatch exit=77
PASS: float_guest_contract installed relocated controls=16/16
```

The same eight lines print for the relocated lane (sixteen in all). The contraction, nearest-only and swapped-phase
mutants are compiled into the controls directory only; each must differ from the admitted image, and the contraction
mutant must hold more fused multiply-add words than the admitted image (4 against 2). The admitted image's fused
multiply-add word count equals the number of fused calls in its source. The split, reset and two-instance determinism
cases are recorded as passed cases (24 cases in all with the two positive runs) next to the failing controls. The
provenance suite prints `PASS: float_guest provenance controls=35`. A pass shows agreement with the author-derived
model; it is not hardware accuracy.

**Outside float program.** One search for a public-domain single-precision float program written by someone else was made, and it was bounded and not exhaustive. No program that fit was found: a fit would run on the scene or program profile without the Dreamcast runtime library, graphics hardware registers, boot ROM or disc, and carry a quoted public-domain or permissive grant. This is not a statement that no such program exists. No outside float program is admitted, so the float evidence rests on the original compiled guest, the author-derived literals, the mutation lane and the third-party vector lane. A candidate would need a quoted grant, a hash set committed before any download, and a profile that needs none of those components.

**Open items.**

- *Flush rule.* The manual's one worked example (FMUL H'00FFF000 by H'3F000800, round to
  nearest, flush bit set, result H'00800000) fixes the rule used: round on the denormal
  grid first, then flush a result that is still denormal. The other two orders (flush
  before rounding, flush after rounding) exist as mutants. The manual text and the
  corpus do not separate the variants: all 404 comparable corpus records agree with every
  variant. The choice rests on that one example, and agreement with hardware is unproven.
- *Cause and flag bits.* The manual clears the cause bits at the start of each arithmetic
  operation and sets cause and flag bits for inexact, underflow, overflow, invalid and
  divide-by-zero results. This project never sets or clears them in arithmetic; a program
  can write and read them as plain bits. This is a known deviation that the corpus cannot
  separate. Float exception traps and enable bits are not modelled.
- *Pair alignment.* The 8-byte alignment rule for pair moves rests on the vector lane's
  exclusion rule. The manual text that could be extracted states 4-byte longword
  alignment for these accesses and does not tie a pair move to a quadword access, so the
  8-byte rule is not confirmed by manual text.
- *Status-register loads.* Loads of the status register (LDS and LDS.L) have no admitted
  corpus record, because every record of those two files is excluded; they rest on
  hand-derived literals.
- *Not-taken BT/S.* The integer instruction contract models a not-taken BT/S as an ordinary
  instruction without a delay slot. The manual's slot wording for the FPU-disable exception
  therefore applies in this Core to taken delayed branches; a float word
  after a not-taken BT/S is not a slot case. This is a known divergence from the manual's
  wording and the integer behaviour is unchanged.
- *Return-from-exception delay slot.* RTE restores the status register at the branch, so a
  float word in the delay slot of an RTE is checked against the restored FPU-disable bit,
  not the value in force while the slot runs. A handler that clears the bit in the saved
  status register and returns with a float word in the RTE slot would fault again. This is
  a known divergence from the manual's ordering. Handlers in this project use a non-float
  slot word.

None of these items blocks the delivered claim: each is stated with its default, and the
checks above pass under it.

**Unqualified claims.** Not claimed: double precision, FIPR, FTRV, FSCA, FSRRA, FCNVSD,
FCNVDS, float exception traps and enable bits, the precision bit set in any form, and
hardware accuracy. The scene profile's unsupported-features text still names the FPU
although the profile executes the single-precision forms. That text is a documented limit
of the profile description, not a statement of what the profile supports, and it is left
unchanged.

**Core size.** The Core holds 3,500 lines in src and include against a stop of 3,500 and a
warning at 3,150; the public API revision is 12.

The conditional PVR target budget of 3,000 lines with a stop of 3,300 is not active because
TA capture has not started. The boot unit `src/db_boot.c` has its own stop of 2,000 lines and a
warning at 1,700.

The GD-ROM syscall and drive sources `src/db_gd*.c` have their own stop of 1,200 lines and a
warning at 1,050, and the host disc unit under `disc/` has a stop of 900 lines.

## Holly vblank interrupt and SPG schedule evidence

This section records what the video profile shows and where the evidence ends. The profile is
reachable through the video profile id that the public header lists as of revision 7; revision 7
adds that id, the RGB555 format value and the maximum frame byte count, and changes no function, struct
or existing value.

**Claim.** The video profile shows guest-visible Holly status, the three interrupt masks, vblank-in
and vblank-out events from a declared progressive schedule, and interrupt delivery to a counting
guest, on a declared synthetic time model. The model is a pixel clock of 27 MHz against an Iclk of
200 MHz, one retired instruction taking one Iclk, a frame that wraps at the programmed count plus
one, an anchor at the retired count of the schedule-load store plus one, and an event time that is
the ceiling of pixels times 200 over 27 in unsigned 64-bit integer arithmetic. This is not hardware
timing. The behaviour agrees with community-grade sources sharing a reverse-engineering lineage plus
the Renesas manual; no hardware measurement exists.

**What is checked.** A literal table of 68 rows from 10 cited sources carries each row's source keys,
grade and derived tag: 22 rows are graded community-2+, 4 vendor, 4 community-1 and 38 declared.
The C suite reads the table, an independent integer-only Python model re-derives the schedule, and a
provenance record pins the guest words, the control names and the declared tokens. The suite prints
these groups with their check counts: tracer 106, bits 1,239,430, ack 145, negatives 102, stops 1,108,
profiles 136, scanout 5,529,802, video-timer 518, latch 121, levels 45, accept-matrix 201, entry-state 72,
slot 32, reenter 32, priority 66, schedule 516, status 322, split 81, determinism 2,084, guest 176,
controls 140 and outside 879. The counting guest is an original program that
counts 0, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4 over twelve calls of one million retired instructions,
and a masked twin counts 0 after every call. Six named controls each fail with their own recorded
reason. The exact event-count sweep in the bits group is what separates a frame ceiling one count
longer or shorter; the guest groups sit too far from a call boundary to catch it.

**SPG_STATUS coverage.** The status word is read by a guest at 18 recorded line and column positions
for both 858 and 859 columns: the anchor, lines 0 and 1, 20 and 21, 25 and 26, 259 and 260, 260 and
261, 523 and 524 and the wrap from 524 to 0. Each expected value is derived by hand in its comment and
recomputed by the independent model. The line field is checked; the flag bits other than the line
field are zero by declaration, not sourced.

**Refusal table.** Forty-nine rows record every access outside the modelled Holly and schedule slice
together with the stop the Core produces: 43 rows for the video profile and two each for the scene,
program and diagnostic profiles. Each row names the function that decides the refusal, and each is
exercised by a case the suite prints by name on failure. The rows fall into two stop families. A
refused value or mode at a modelled word (a mask with a reserved bit, a schedule outside the declared
progressive class, a clock bit that is clear or that changes while the schedule runs, a write to the
status word, stray bits in the load and vblank words) stops at the store with the unsupported-opcode
reason; 17 rows. A word the slice does not model, or an access of a width or alignment it does not
accept, stops with the store-fault reason (18 rows) or the load-fault reason (9 rows); five rows are
accepted accesses recorded beside them. A refusal leaves the snapshot and memory unchanged. The nine
Holly words are visible only to the guest; the host observer cannot read the device window.

**Determinism.** Results do not depend on how a run is split into budgets, on a second instance or on
interleaving two instances; a same-source probe covers refusals, hidden state, reset values and
file-scope state. The reset postcondition is a declared simplification, not a sourced behaviour: a
reset returns the Holly and schedule state to its power-on values, and a planted removal of that rule
is refused by the check.

**Order at a shared boundary.** At a boundary shared by TMU0 and the schedule, TMU0 is handled first
and the Holly level wins a tie. The order is tested from observed entry instants at all three level
relations, not computed from the clock relation.

**Frame copy.** `db_copy_framebuffer` selects a row from a static table of named rows by the display
control word with the clock bit masked, the write control word and the size word: a 320 by 240 RGB565
row and a 640 by 480 RGB555 row. The format is reported and capacity, offset and bounds come from the
selected row. An independent decoder in the test reads pixels and compares hand-written channel
literals for the reported format, with controls that cross the two sizes and formats, an unaligned and
an out-of-range offset, a short buffer and an exact fit, and a scene profile that refuses the
640 by 480 tuple. The copy is a memory observation of VRAM, not a timed frame. The write control word
of the 640 by 480 row and the copy of the K bit are declared, not sourced.

**Compiled video guest.** An original freestanding C guest runs in the video profile under a
hand-built level-6 handler and draws an eight-tile bar over three frames. A public-API consumer checks
the frame pixel by pixel against a C model and a Python frame digest, installed and relocated, with
identical frames in both lanes. Beyond the frame, the consumer observes the TMU0 counter at three
interrupt entries and requires exact agreement with the declared divisor relation, and requires the
per-frame difference to sit inside a community-nominal band of retired instructions. The timer claim
is coherence with the declared model plus that nominal band, not a measurement. Four controls (a
wrong pixel, the scene profile, a missing tick and a band scaled to another line count) each fail with
their own exit code and reason in both lanes. The guard on the pinned distances is sensitive to the
start side; one distance, from the counter load to its store, cannot be seen by three samples at a
divisor of 16 and is pinned by admission from the disassembly instead. See the
[compiled guest record](compiled-guest.md) for the build and admission steps.

**Evidence for the two interrupt bits.** The stop rule asked for two source lineages for vblank-in
(status bit 3) and vblank-out (status bit 4). It is read as the KallistiOS header plus at least one
emulator source naming the same bit. Independence between them is unproven; among non-emulator
sources only the KallistiOS header names the two bits. The table's gate verdict is passed on that
reading, with no unresolved conflict in the slice and no third-party corpus admitted, and the claim
is labelled community-grade shared lineage, no hardware measurement. Four sampled rows were
re-derived by a fresh-context reviewer and matched.

**Independence limit.** The table, the suite and the model share an author and the declared clock,
so their agreement is consistency, not correctness against hardware. Five agreeing sources of one
lineage are not five measurements. The clock, the wrap length and the schedule phase are declared
choices, not sourced values.

**Declared tokens.** The video profile's unsupported text names eight declared limits:
SPG-time-synthetic, SPG-wrap-declared, Holly-sources-other-than-vblank, interlace-PAL, HBlank,
SPG-STATUS-bits-10-31, SPG-reset-values and spurious-INTEVT-0. The scene, program and diagnostic
profile texts are unchanged and their digests are pinned.

**Known divergence and declared simplifications.** There is no read-back latency. At a boundary
shared by TMU0 and the schedule, TMU0 is handled first and the Holly level wins a tie. Only one
progressive 640 by 480 pair class is covered, and only status bits 3 and 4; the bit 3 and bit 4
evidence and the latch-while-masked evidence are limited to the sources named above. The guest words are
checked against decode rows and digests, and a local-tier assembler crosscheck covers 29 guests and
1,180 words with three rejected controls.

**Mutation lane.** The `holly_mutation_lane` suite applies each retained, named defect of the
Holly and schedule code to a private copy of the Core and builds the Holly state suite against it.
A defect counts as killed only when the suite fails in the group and the case that the mutant table
names for it, so a failure from an unrelated cause is a lane error rather than a kill. The table
holds 45 runnable defects, all killed, including a flipped frame format, a scene profile that accepts
the 640 by 480 row and thirteen defects of the outside-example rules (the admitted rows, the program
alias view, the cache-control value, the cable port and the register sequence), and no pending rows. Eight self-controls show that the lane refuses a mutation anchor
that matches zero or two times, an edit that changes nothing, a comment-only edit, a wrong expected
literal, a wrong group, a wrong case and a command that names a network tool. A 859-column
case separates the ceiling rounding of event times from a rounding that is one count short; the
status line field is also checked at every line and frame boundary for 858 and 859 columns against an
independent model. The status flag bits other than the line field are zero by declaration, not
sourced. The agreement is with community-grade sources that share a reverse-engineering lineage plus
the Renesas manual; there is no hardware measurement.

**Not claimed.** Hardware accuracy, console timing, a measured pixel clock, other Holly interrupt
sources, HBlank, interlace or PAL, timed scan-out or presentation, rendering, NAOMI, Atomiswave and 3D.
The scene and program profiles are not video-capable. Native-host evidence that hashes the host source
is stale after the revision 8 change and is re-run at the final milestone qualification.

## Phase 28 PVR test-card evidence

**Claim.** An original SH-4 word listing in [`tests/test_pvr_test_card.c`](../tests/test_pvr_test_card.c)
writes an eight-bar 320x240 RGB565 little-endian card plus a `(319,239)` sentinel through the
unchanged direct-load scene profile. The frozen case `case_pvr_test_card_words` encodes to 284 bytes
(SHA-256 `50580e90…d07fc1`). The two portable suites admit and run it:

- `pvr_test_card_provenance` admits the exact source, encoder, recipe, case, pattern spec and rights
  record, then refuses altered digests, expectations, recipes, case lists and rights, and refuses
  malformed or oversized inputs.
- `pvr_test_card_contract` generates the oracle from
  [`test_card_pattern.json`](../tests/fixtures/sh4/test_card_pattern.json) with
  [`test_card_oracle.py`](../tools/test_card_oracle.py), runs the built C harness to the frozen
  workpoint, and compares all 153,600 frame bytes against the oracle. Its named negative controls
  cover a wrong stride, a wrong pixel, a wrong framebuffer offset, a truncated fill, a refused
  register tuple, a missing output, a guest fault, a malformed fixture and a mutated oracle.

The native lane [`tools/check_test_card_host.py`](../tools/check_test_card_host.py) builds the
strict-descriptor test-card host and self-test, launches the positive and both negative modes with
owned-process attribution, and validates each bounded JSON report. A positive requires a visible own
window, the full provider-frame digest equal to the oracle, the admitted snapshot source revision,
and a completed reset (a reset generation that only `db_reset` plus the full re-run produces).

**Independence and freeze order.** The oracle is author-derived from the frozen pattern spec and
never reads the guest source, the admission manifest or an emulator output; a scan refuses those
references and any 64-hex literal in the oracle. The provenance suite requires the spec's first
commit to precede the guest's first commit and fails when git history is unavailable, so the
freeze-order control cannot be silently skipped. The expected `work` (153,641) and
`source_revision` (38,405) are derived from the word listing and the source-write sequence, not from
the emulator; the contract suite's truncated-fill control pins
`source_revision=38404 expected=38405`.

**Limits.** Window capture is unavailable on this host and is recorded as such, never as a pass. The
lane proves a direct-load scene snapshot only: it does not establish scan-out, PVR/TA rendering,
physical display output, hardware accuracy or console reset. Native evidence that hashes the host
source is stale after later host edits and is re-run at the final milestone qualification.

**Reproduce.**

```sh
python3 -I tests/test_pvr_test_card_fixture.py build/db-pvr-testcard
python3 -I tests/test_pvr_test_card_contract.py build/db-pvr-testcard
python3 -I tools/check_test_card_host.py --stage all --build-dir build-p28-testcard
```

## Disc boot (HLE) profile

The profile id is `dreamcast-hle-disc-boot`. A host unit in `disc/` reads a GDI description and its
track files, or a plain ISO or raw image at an explicit base, checks the boot sector and the ISO9660 root
directory, and loads one span into the machine. Only generated synthetic discs are qualified here and no
retail disc or image is expected to run. The disc unit uses POSIX file calls, so it is built and its suites
are required on POSIX hosts only. It is installed as `Dreamblast::disc` with the header
`dreamblast/dreamblast_disc.h` and the `dreamblast-disc-boot` command. The libretro core boots a generated synthetic .gdi disc to a host-drawn status frame with no guest video and runs no retail game; the standalone player refuses disc images.

**Installed consumer.** `installed_consumer` builds `tests/consumer/disc.c` against the installed package and
against a relocated copy, and boots a freshly generated disc with that program and with the installed command:

```sh
ctest --test-dir build -R '^installed_consumer$' --output-on-failure
```

**Release content scan.** `python3 -I tools/release_scan.py --tree . --source-tree` checks the tracked public
files, and `python3 -I tools/release_scan.py --artifacts DIR` checks a directory of release assets. The rules
are listed in [release-process.md](release-process.md).

**Command.** `dreamblast-disc-boot` takes exactly one source and an optional budget:
`--disc PATH`, or `--iso PATH --base-lba N`, or `--raw PATH --base-lba N`, and `--budget N`. `--base-lba` is
decimal digits only and is required with `--iso` or `--raw`; it is refused with `--disc`. The program boots the
disc, runs the guest once and prints one JSON line with the status, stage, profile, API revision, build identity
and, on a return, the retired count and the serial bytes as hex. The path is never printed. Exit codes follow the
outside-program runner: 0 returned, 3 refusal (the line names the stage and a stable reason), 4 guest stop
including budget exhaustion, 5 harness failure.

The disc unit's API is at revision 2 and exports `dbdisc_attach`, which opens nothing, boots the disc and
installs the sector reader and the track layout in one call; the command and the installed consumer both use it.

**ISO and raw input.** These forms are test input only. The image is one data track at the explicit base.
An ISO image has 2048-byte sectors; a raw image stores 2352-byte sectors, of which mode 1 is required for the
user form (sync, EDC and ECC are not checked). Directory extents are absolute addresses, so a boot needs an
image that covers address 45,000 and up. A read below the base or past the end of the image fails and is never
zero-filled. The named image file is followed if it is a link; the track files named by a GDI are not.

**What boots.** The hardware id and the 16-character boot name in the boot sector are required, and the
named file must be a plain file in the root directory of the volume that starts 45,000 blocks in. The
boot-sector region, table of contents, area slots and checksum are ignored. The boot sector (32 KiB) and
the boot file are loaded as one span at 0x8C008000; the largest loaded span is 4 MiB, so the largest
boot file is 4,161,536 bytes (4 MiB minus the 32 KiB boot sector). **Entry deviation:** execution starts at
0x8C010000, the start of the boot file, although hardware enters the bootstrap in the boot sector first.
The values the machine holds after the boot are listed one by one, each with its source, in
`tests/fixtures/disc/handoff.json`.

**Sector interface.** The host sector callback takes a logical block address; a front end that holds
a frame address converts it as block plus 150. A 2352-byte data sector must be mode 1; its sync, EDC and
ECC bytes are not checked.

**Refusal reasons.** The report names one of 28 stable reasons, in this order, and the list is append only:
`gdi_unreadable`, `gdi_too_large`, `gdi_syntax`, `track_count`, `track_number`, `track_type`, `sector_size`,
`file_name`, `track_file_unreadable`, `track_file_not_regular`, `track_file_size`, `track_overlap`,
`disc_range`, `no_boot_sector`, `bad_hardware_id`, `bad_boot_name`, `bad_volume_descriptor`, `bad_directory`,
`unsupported_record`, `boot_file_missing`, `boot_file_empty`, `boot_file_too_large`, `sector_read`,
`out_of_memory`, `load_refused`, `file_offset`, `arguments` and `base_lba_missing`. The last two were added
with the image options. No new reason was needed for a corrupt volume descriptor, an out-of-range extent, a
multi-extent file or a missing file: they use `bad_volume_descriptor`, `disc_range`, `unsupported_record` and
`boot_file_missing`.

**Precedence, as implemented.** A refusal reports the first failing check only, in this order:

1. arguments (an unknown, repeated or valueless flag, a bad number, then the source selection, then `base_lba_missing`);
2. the `.gdi` file (path, directory, open, regular file, `gdi_too_large`, read);
3. the GDI text, line by line (`gdi_syntax`, `track_count`, then per track `track_number`, `track_type`,
   `sector_size`, `file_name`, `file_offset` and the parser form of `track_overlap`); the text is read and parsed
   before any track file is opened;
4. the track files in track order (`track_file_unreadable`, `track_file_not_regular`);
5. the table (`track_file_size`, `disc_range`, the table form of `track_overlap`);
6. the boot sector (`no_boot_sector`, `bad_hardware_id`, `bad_boot_name`);
7. the volume descriptor and the root walk (`sector_read`, `bad_volume_descriptor`, `disc_range` for the root,
   `bad_directory`, `unsupported_record`, `disc_range` for the file, `boot_file_missing`);
8. the boot file (`boot_file_empty`, `boot_file_too_large`, `out_of_memory`, `sector_read` on file sectors,
   `load_refused`).

Eight two-fault pairs pin this order: each is launched with both faults and again with the second fault alone,
so the winner is measured, not assumed.

**Refusal postcondition.** A refused boot loads no disc and leaves the machine struct and RAM byte for byte
unchanged. This is checked for every reason that can occur at boot time, on a fresh machine and on a machine
that has run to the program return. `out_of_memory` and `load_refused` cannot be provoked from the command, so
they are proven at unit level through an internal allocator seam that is not part of the public API.

**Equivalence with a direct load.** A disc boot and a direct load of the same boot file are compared with the
same profile on both sides, after the load, after the run and after a reset. The only differences are the ones
declared in `direct_load_delta` of `tests/fixtures/disc/handoff.json`: the retained 32 KiB boot sector at
0x8C008000 to 0x8C00FFFF (zero in a direct load), the retained span address, length and bytes, and, after the
run, the first 8 serial bytes, which the generated guest reads from 0x8C008100 inside that region. The comparison
runs in both directions, any difference outside the list fails the comparison, and the retired counts are equal.

**Lifecycle.** A reset replays the last loaded span and does not call the sector callback. Disc replacement is
the host closing the old disc, opening a new one and booting afresh on the same machine; the result equals a
fresh machine booted from the new disc, in both directions. A refused replacement leaves the previous machine
and the open disc untouched. Two instances, run in interleaved slices with a third created and one destroyed
midway, share no state and each equals its solo run; a source scan confirms the disc unit holds no mutable
file-scope state.

**Evidence.** Four suites are required in both tiers: `disc_oracle` (an independent Python comparison of the
track table and every sector on two layouts, the rights record per generated disc and a scan that the Core
imports no file call), `disc_boot` (one launch of the reason matrix with a coverage check that fails when a
reason has no case, the two-fault pairs and the command outcome matrix: a marker or a named refusal per fault),
`disc_boot_state` (the 94 declared handoff values, the direct-load comparison, the lifecycle cases, a callback-only
boot and refusal atomicity) and `disc_fuzz` (a seeded mutator over the GDI, root directory, boot and plain ISO
and raw image parsers: 20,000, 20,000, 200 and 400 cases for the GDI, root directory, boot and image targets,
run twice with equal outcome hashes, clean under the address and undefined-behavior sanitizers). Every disc and
image comes from the generator at test time and none is committed.
This is project-authored generator agreement; one layer of it, the fuzz, shows repeatability and
absence of crashes only. Where the host has its own disc-image tool, `disc_oracle` also cross-checks one
image made by that tool; the line is not part of the control ledger and is absent on other hosts. None of
this is hardware accuracy. Native-host evidence is stale after API revision 10 and was not rerun, and hosted
timings of the boot lane are pending.

**GDI quirk outcomes.** The disc unit treats the `.gdi` and every track file as untrusted input. Each row below is
a named outcome asserted by `disc_oracle` (through the dump program) or `disc_boot` (through the command line).
The folders are generated at test time and never committed. The outcomes are the unit's tested behavior, not a
claim about any real disc.

| Quirk | Construction | Outcome |
|---|---|---|
| byte-order mark | EF BB BF before the track count | refused, `gdi_syntax`; the mark is not stripped |
| CRLF | CRLF line endings | accepted |
| quoted name with a space | `"track 03.bin"` | accepted |
| case mismatch | the `.gdi` names `TRACK03.BIN`, the file is `track03.bin` | accepted where the filesystem folds case, otherwise refused, `track_file_unreadable`; the test probes the scratch filesystem instead of assuming one |
| symlinked track file | track file is a symbolic link | refused, `track_file_unreadable` (track files open without following links) |
| symlinked `.gdi` | `disc.gdi` is a symbolic link | accepted; only track files refuse links, the `.gdi` is opened without that check |
| 256-character track name | name longer than 255 | refused, `file_name` |
| 255-character track name | name of exactly 255 | accepted; the boot disc returns its marker |
| deep directory | disc 30 directories deep, about 750 characters | the boot disc returns its marker |
| 4,100-character path | `--disc` path of 4,100 characters | refused at open, `gdi_unreadable`; the path is not echoed |
| `.gdi` over 65,536 bytes | oversized description | refused, `gdi_too_large` |

A planted wrong expectation (a byte-order mark expected to boot) fails by quirk name, so the table cannot pass vacuously.

## GD-ROM call surface

The disc profile handles vector 0xBC, super-function 0. The guest passes its
arguments in r4 and r5, the super-function in r6, and the function in r7.
The handler returns in r0, preserves r1–r14, PR and T, and retires one
instruction per handled call.

| Function | Arguments and result |
| --- | --- |
| 0 — Send command | r4 is the command and r5 points to its parameters. Returns one request ID, starting at 1. Returns 0 if the drive is uninitialized, the parameter block is invalid, or the prior request remains outstanding. |
| 1 — Check command | r4 is the request ID and r5 is the optional status address. Returns 0 for an unknown ID, 1 while queued, 2 for completion, or -1 for failure. A completed request is reported once. |
| 2 — Run server | Processes a queued request once and returns 0. |
| 3 — Initialize | Resets the request slot, ID counter and sector mode, then makes the drive ready. |
| 4 — Drive status | r4 points to two words. Returns standby and GD-ROM `{2, 0x80}` with an attached reader or no disc `{7, 0}` with none. |
| 10 — Sector mode | r4 points to four words: get/set, part, track type and size. Set uses 0, get uses 1. The accepted pairs are data (0x2000) with 2048 bytes and whole sector (0x1000) with 2352 bytes, each with track type 0 or 1024. The default is data, track type 0, 2048 bytes. |

Command 16 reads sectors using four little-endian words for FAD, count,
destination and test flag. The count is 1–16 and the flag is zero. The Core
converts FAD to LBA once by subtracting 150 and uses a wider integer to check
track bounds. The full destination and track span must be valid before the
first host read. The largest request stages 37,632 bytes on the stack.
The guest receives the data only when all sectors succeed. Command 19 reads
the second form of the TOC using two words for area and destination. Command
24 completes an initialization request with no data. The four-word extended
status contains error, secondary error (zero), byte count and ATA status
(zero). A nonzero invalid status pointer returns -1 and leaves the pending
result available. The declared errors are 1 (command parameter), 2 (range),
3 (non-data track), 4 (raw form unavailable), 5 (reader failure) and 6 (no disc).
An unknown reader status maps to reader failure.

The 102-word TOC indexes tracks 1–99 at words 0–98. Each entry holds the
control nibble, an address nibble of 1, and the start FAD. Area 0 uses tracks
starting below LBA 45000 and area 1 uses the rest. Unused words are
`0xFFFFFFFF`. Words 99 and 100 encode the first and last track numbers
and their control and address nibbles. Word 101 encodes lead-out FAD using
the last track's control nibble, chosen by the project. The RAM pointer
forms `0x0Cxxxxxx`, `0x8Cxxxxxx` and `0xACxxxxxx` are accepted when the
entire span fits guest RAM.

The other five installed vectors, a different super-function or function,
and unsupported commands such as the first TOC form stop with `bios_vector`.
The fault address is the sentinel and the opcode field is the low sixteen
bits of r7. A sentinel entered with a pending branch, or from another
profile, follows the ordinary fetch-fault path. The portable suite exercises
six vectors, sixteen function values and three super-function values through
the interpreter. It also checks higher function values and the command set.

The host owns the reader and its context. `db_set_sector_reader` copies
the layout and uses the callback during guest reads. Attach, replace and
detach discard the outstanding request and clear drive readiness without
writing guest RAM or registers. A failed setter call preserves the current
connection. Reset and load restore all six vector words and clear the drive
and request state while preserving the attached reader and layout. A callback
must avoid reentering the API on the same machine. A nested setter returns
`DB_INVALID_ARGUMENT` and changes nothing. Other nested calls have undefined
behavior.

The generated guest reads a second file and reports a marker. The test
compares every serial byte and each reader-log entry against the Python model
for two seeds. Controls cover a wrong result, missing guest output, malformed
traces, a budget stop and failed reads. A skipped or unavailable case cannot
satisfy the verdict. Expected values are project-authored agreement, not
hardware evidence. The Core has 3,500 lines (warning 3,150, stop 3,500).
The GD-ROM unit and the disc layer have 1,067 and 678 lines respectively
(stops of 1,200 and 900). API revision 10 made the earlier native-host
evidence stale. The native-host check has not been repeated, and hosted
boot-lane timing remains pending. The Deck Flatpak observation recorded in the
libretro core's runbook is a separate, partial observation of a local-package
build: it is not the stale native-host record, and it does not cover the
published bytes or the popup's visibility; the local-package Gaming Mode frame
and the notification delivery are recorded.

A second generated guest (variant d) drives the G1 packet interface instead
of the BIOS vector. A Python model of the register facts, which uses only the
generator's own sector function, states the expected serial trace; the test
compares every serial byte and the reader log with it. Journey one writes 0 to
COUNT_LO and COUNT_HI, writes 0xA0 to the status register, then writes six
16-bit packet words, low byte first: 0x2030 (CD_READ 0x30, flags 0x20), 0xB100
and 0x008A (the big-endian 24-bit frame address of the second file's first
sector, 45300 plus 150), 0, 0 and 0x0001 (a count of one sector). After polling
the alternate status until the busy bit clears, the trace carries the settled
status 0x58 (data ready), REASON 2, COUNT 0x0800, the first four and last two of
the 1024 data words, and the final idle status 0x50. The reader log holds one
user-form read at the second file's first sector. Journey two requests the
sector before that file, which no track covers: the settled status is 0x51
(failed), ERROR is 0x54 and REASON is 3. REQ_ERROR (0x13, allocation length
10) then settles at 0x58, REASON 2, and returns five words whose bytes 2, 8 and
9 are the sense key 5, the additional sense code 0x21 and the qualifier 0; the
final status is 0x50, and the failed read causes no reader call. Poll counts
and the transient busy status (0xD0) depend on retired-instruction timing and
are not part of the trace. Controls refuse a trace from the BIOS-vector guest
(tag mismatch), one changed status byte (naming the record), a trace cut before
the error journey (truncated), and a budget stop (a trace prefix). Expected
values are project-authored agreement, not hardware evidence.

### References and declared ABI

The command and parameter vocabulary comes from the pinned KallistiOS
sources. Comstedt describes the calling convention and GD-ROM areas. The
public Linux GD-ROM driver provides drive-command context for the SPI
protocol. [KallistiOS source tree](https://github.com/KallistiOS/KallistiOS/tree/52ef0ef08486ea31753a35ec04c9794b021a154e),
[Dreamcast syscall notes](https://mc.pp.se/dc/syscalls.html),
[GD-ROM notes](https://mc.pp.se/dc/gdrom.html),
[Linux GD-ROM driver](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/8934827db5403eae57d4537114a9ff88b0a8460f/drivers/cdrom/gdrom.c).

The fixture records source digests and the new-BSD-style KallistiOS license
and credits Andy Barajas, Megan Potter, Lawrence Sebald, Donald Haase and
Ruslan Rostovtsev. Dreamblast uses the documented constants in original
implementation code. [KallistiOS license](https://github.com/KallistiOS/KallistiOS/blob/52ef0ef08486ea31753a35ec04c9794b021a154e/doc/license/LICENSE.KOS).

| Pinned source | SHA-256 |
| --- | --- |
| `kernel/arch/dreamcast/hardware/cdrom.c` | `960e17f6e02c8790d1af528e1e53d893fa2148f85416bbc9f079fe3119e5bfd9` |
| `kernel/arch/dreamcast/hardware/syscalls.c` | `23d04411b38a0cfb6b1a2b5b0d42b02e21d7015926e8955a1e4a7b8391f858b3` |
| `kernel/arch/dreamcast/include/dc/cdrom.h` | `f5644c983c1536079ea051404b0845a476d96f1b891b9179b28cadf5aab10c38` |
| `kernel/arch/dreamcast/include/dc/syscalls.h` | `392031cdd59e3ddf758d9f5cf66497437e14fecef17081023f77b57bf6a43ebd` |
| `doc/license/LICENSE.KOS` | `2a347a831429e50b3c9712242fa514d568f4072ea2191ff4c554f587f778364f` |

| Constant | Value | Kind | Source |
| --- | ---: | --- | --- |
| CHECK | 1 | fact | GDROM_CHECK_COMMAND |
| CHECK_COMPLETED | 2 | fact | `syscalls.h` · `CD_CMD_COMPLETED` |
| CHECK_FAILED | 4294967295 | fact | `syscalls.h` · `CD_CMD_FAILED` |
| CHECK_NOT_FOUND | 0 | fact | `syscalls.h` · `CD_CMD_NOT_FOUND` |
| CHECK_PROCESSING | 1 | fact | `syscalls.h` · `CD_CMD_PROCESSING` |
| DISC_TYPE | 128 | fact | `syscalls.h` · `CD_GDROM` |
| DRIVE_STATUS | 4 | fact | GDROM_CHECK_DRIVE |
| ERROR_COMMAND | 1 | project_declared | Unsupported command parameter |
| ERROR_NOT_DATA | 3 | project_declared | Request addressed an audio track |
| ERROR_NO_DISC | 6 | project_declared | Host reader is detached |
| ERROR_NO_RAW | 4 | project_declared | Track does not store raw sectors |
| ERROR_RANGE | 2 | project_declared | Request outside guest or disc range |
| ERROR_READER | 5 | project_declared | Host reader failed |
| FAD_OFFSET | 150 | fact | [ISO sector reads and session base](https://github.com/KallistiOS/KallistiOS/blob/52ef0ef08486ea31753a35ec04c9794b021a154e/kernel/arch/dreamcast/fs/fs_iso9660.c) |
| GETTOC2 | 19 | fact | `syscalls.h` · `CD_CMD_GETTOC2` |
| HIGH_AREA_START | 45000 | project_declared | Disc layout split |
| INIT | 3 | fact | GDROM_INIT |
| INIT_COMMAND | 24 | fact | `syscalls.h` · `CD_CMD_INIT` |
| MAX_SECTORS | 16 | project_declared | Bound for one atomic PIO request; GD-DMA streams beyond it |
| MODE_DATA | 8192 | fact | `syscalls.h` · `CDROM_READ_DATA_AREA` |
| MODE_GET | 1 | fact | GDROM_SECTOR_MODE |
| MODE_SET | 0 | fact | GDROM_SECTOR_MODE |
| MODE_WHOLE | 4096 | fact | `syscalls.h` · `CDROM_READ_WHOLE_SECTOR` |
| NO_DISC | 7 | fact | `syscalls.h` · `CD_STATUS_NO_DISC` |
| PIO_READ | 16 | fact | `syscalls.h` · `CD_CMD_PIOREAD` |
| SECTOR_MODE | 10 | fact | GDROM_SECTOR_MODE |
| SEND | 0 | fact | GDROM_SEND_COMMAND |
| SENTINEL_BASE | 4294967040 | project_declared | HLE sentinel prefix |
| SERVER | 2 | fact | GDROM_MAINLOOP |
| STANDBY | 2 | fact | `syscalls.h` · `CD_STATUS_STANDBY` |
| SUPER | 0 | fact | Function call list |
| TOC_ADDRESS | 1 | project_declared | Track position address nibble |
| TOC_ADDRESS_SHIFT | 24 | fact | `cdrom.h` · `TOC_ADR` |
| TOC_CONTROL_SHIFT | 28 | fact | `cdrom.h` · `TOC_CTRL` |
| TOC_DATA_CONTROL | 4 | project_declared | Data track control nibble |
| TOC_FIRST | 99 | fact | `syscalls.h` · `cd_toc_t.first` |
| TOC_LAST | 100 | fact | `syscalls.h` · `cd_toc_t.last` |
| TOC_LEADOUT | 101 | fact | `syscalls.h` · `cd_toc_t.leadout_sector` |
| TOC_NUMBER_SHIFT | 16 | fact | `cdrom.h` · `TOC_TRACK` |
| TOC_WORDS | 102 | fact | `syscalls.h` · `cd_toc_t` |
| TRACK_DEFAULT | 0 | fact | GDROM_SECTOR_MODE |
| TRACK_MODE1 | 1024 | fact | GDROM_SECTOR_MODE |
| VECTOR | 188 | fact | Vector 8C0000BC |

## G1 packet drive

The disc profile exposes the polled G1 task file at `0xA05F7018` and
`0xA05F7080`–`0xA05F709C`. The data port is 16-bit, and the command, status,
reason, count and control registers are byte-wide. ATA PACKET requests six
little-endian halfwords. The request becomes ready eight retired instructions
after the final packet store begins. The fixture checks busy and ready status
on either side of that boundary with continuous and split budgets. Host
memory inspection cannot consume the FIFO. [Linux Dreamcast GD-ROM driver](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/+/8934827db5403eae57d4537114a9ff88b0a8460f/drivers/cdrom/gdrom.c).

The implemented packets query readiness, drive status, sense information,
mode, TOC and session data, update the ten-byte mode settings, and read data
with CD_READ. Track and lead-out addresses use big-endian frame addresses in
the packet replies. Mode identification fields are blank. TEST_UNIT completes
even after detach. The status command reports no media in that state.
The packet layout follows the SPI reference within this scope. [Sega SPI packet reference](https://segaxtreme.net/resources/gd-rom-protocol-spi-sega-packet-interface-specifications.189/).

PIO accepts FAD addresses and returns either 2,048 user bytes or all 2,352
stored raw bytes per sector. A PIO command admits at most sixteen sectors from
one data track and stages the whole response before raising the data request;
the GD-DMA engine streams past that bound, sector by sector, into a guest
destination bounded by `SB_GDLEN` and `SB_GDAPRO`.
The host byte-count register limits each chunk and reports its remaining bytes
during transfer. Zero allows the full response, and an odd final byte uses a
zero-padded halfword. Range errors,
unsupported forms, no media, audio tracks and reader I/O failures produce
CHECK status and a sense code. Unsupported security commands use the
unsupported-command sense. The drive serves polled PIO and GD-DMA; the Holly
INTC window, masks and interrupt delivery are plan 03, and audio commands and
MSF addressing remain future scope.

A successful media change, guest device reset or machine reset clears
pending packet work. A rejected reader attachment leaves the live transfer
intact. BIOS syscall requests and G1 packets maintain independent state and
use the shared guarded host reader. Synthetic fixtures validate exact
register responses, payload bytes, reader calls, error replies and timing.
These tests verify the project-authored model under Release and
ASan/UBSan. Packet timing and media status remain hardware qualification
work.

## Phase 45 disc code and first light evidence

This section records what the v0.13 disc-code work proves and what it does not. The generated lane
is the CI proof; the real-BIOS lane is owner-local evidence, recorded `unavailable in CI` and never
a pass. The claim is exactly "the disc drew a non-uniform frame". It is not a correctness claim, not
a game frame, not playability, not hardware timing and not a presentation claim.

**Handoff.** The generated boot profile records the BIOS handoff to `IP.BIN` at `0x8C008300` and to
`1ST_READ.BIN` at `0x8C010000`. The probe report carries both addresses, the `SEGA SEGAKATANA `
magic read from the IP area, and the per-process reader log. The handoff predicate is the recorded
stage ladder plus the reader-log flags: the `IP.BIN` stage requires a successful IP-area read in
45000-45015 plus the bootstrap read at 45007 or a second DMA completion, and the `1ST_READ` stage
requires the same successful reader evidence plus a completed DMA whose destination is in the
`1ST_READ` range. The ladder is a corroborated proxy, not a proof of which read fed which DMA (the
DMA registers carry no source LBA), and it does not depend on the exact IP-area read length. That
length stays unresolved: seven sectors is the research reading, and a single 16-sector read would
also cover the area.

**PVR, store-queue and TA acceptance.** A boot-only PVR window latches `FB_R_CTRL`, `FB_R_SOF1`,
`FB_R_SIZE`, `SPG_CONTROL`, `FB_R_SOF2` and `FB_W_SOF1`, records `FB_R_CFG2`, and counts every write
in `pvr_writes`; an unknown PVR offset is accepted and recorded in `counters.last_device_write`
rather than silently dropped. A 4-byte, 2-byte or 1-byte store merges the addressed byte lane into
the latched register, as the BSC block does, because the SH-4 bus accepts narrower stores to these
32-bit registers and a 16-bit half must not be discarded. A Holly SPG word still reaches the Holly
model. Store-queue and TA
FIFO writes are accepted and counted in `ta_writes` with no byte written and no TA command parsed;
a PREF drain to ROM or flash still store-faults. This is an accept-and-record model, not PVR or TA
rendering accuracy.

**Scan-out decode.** The pure decoder turns the display registers into a frame: `FB_R_CTRL` bits 3:2
select 32 or 16 bpp, `FB_R_SIZE` bits 9:0 hold pixels minus one in 32-bit words and bits 19:10 hold
lines minus one, `FB_R_SOF1` bits 23:2 are the VRAM byte address, and bit 1 of `FB_R_CTRL` is the
line-double bit. The license-screen tuple is 640x480 at 32 bpp (`x8r8g8b8`), a 2,560-byte line and a
1,228,800-byte frame. The frame object carries the raw display words (`FB_R_CTRL` 13, `FB_R_SOF1`
`0x00200000`, `FB_R_SIZE` `0x00077E7F`, `FB_R_CFG2` 0, `SPG_CONTROL` 0) and a one-field statement;
the decoder reports one field, or two fields when the line-double bit is set, and names a
second-field address that differs from the first `two-fields` and an equal address
`two-fields-interleaved`. An empty frame, an address at
or past VRAM and a frame that overruns VRAM are refused by name, so a bad tuple cannot be hashed as
a frame.

**Frame record and the generated oracle.** The tracked record (`docs/frame-record.json`) is
pre-registered from the frozen pattern spec and the generated media: schema 1, version 1, kind
`generated`, profile `dreamcast-bios-disc-boot`, build identity `runtime` with source `observation`,
BIOS identity `5edcd6232d6a8eea`, media hash `1f8b475f9572df1c`, frame index 0, retired 2,495,408,
native hash `fd9c30aac4f44725`, stop `unsupported_opcode`, 640x480 32-bit `x8r8g8b8`, non-uniform,
and the raw display words with the one-field statement. The independent oracle derives the native
hash, geometry and display registers from the frozen spec alone and regenerates the BIOS identity
and media hash from the generators; only the retired count, stop reason and remaining raw words are
observation-sourced. The lane must match every evidence field, and a mutated record fails by name.
The generated record carries build provenance, while an owner-shaped record pins a concrete build
identity; a generated-record build change is therefore reported as provenance and is not a frame
mismatch. A record whose kind is `owner` must declare the pinned source (an observed build identity
is refused), and a record whose `profile` is not `dreamcast-bios-disc-boot` is refused before any
comparison.

**Uniform failures.** Black (`0x00000000`), white (`0xffffffff`), gray (`0x00c0c0c0`), display-only
and wrong-address frames all report uniform with the value recorded, so a uniform framebuffer cannot
pass as the positive. The append-only registry names a uniform frame `uniform_frame` (code 26) and a
non-uniform record mismatch `frame_record_mismatch` (code 27); the classifier checks the frame bar
before the guest stop, so a uniform frame wins over a simultaneous record mismatch. The driver
report carries no record comparison, so the lane runner merges `frame_record.annotate` into the
frame object before classification; without that merge a raw non-uniform frame is code 20 `frame`.

**Owner-local evidence through the initial trace.** The real-BIOS lane runs the owner BIOS, the project-generated EU flash and
the lead-title GDI from the private planning repository. The `0x8C0018EE` loop is a normal 24-word
context save at both its first and last observed entry: the high-water mark `0x8CFFFFB0`, entry R15
`0x8CFFFF50` and count 24, so it terminates and is not a count underflow; no emulator fix was
warranted, and `context-save-count` plus `context-save-underflow` pin the traced count and the
negative control. The run reaches PVR-init (IP.BIN PC `0x8C00B6BA` in the handoff object) and then
stops in the license code's BIOS-call poll at `0x8C00B676`, whose result is 1 (busy) on every pass;
the poll waits on the TMU counter at `0xFFD8000C` against the timeout at `0x8C00B67A` and first
executes at retired 11,495,391. The ATA alternate-status source-clear is now modelled (the drive
interrupt clears only on the status register), but the owner run measured after that fix still
returns 1: a budget-1 trace records the poll target's work state at `0x8C0012FC` as 1. A GD-owned
probe accessor measures the INIT handler's first `G1_ALT` status read at `0x8C001FCA` (retired
11,493,539): the drive holds no packet (`packet_size` 0), sits in `G1_IDLE`, and presents status
`0x50`, with no G1 command issued yet. The handler therefore takes the DRQ-clear branch and never
reaches the conditional Holly ISTEXT completion read at `0x8C001FEA`; a later 500-million-retired
acceptance run issues 17 G1 commands and 18 task-file reads and still never reaches it. That run
left the post-write `G1_ALT` status unmeasured. The ordered trace below resolves this question.

At the owner stop the counters are `g1_commands` 17, `g1_reads` 18 (the task-file reads),
`dma_starts` 0, `dma_completions` 0, `pvr_writes` 12, `ta_writes` 0, `flash_reads` 6, `interrupts`
[0,0,0] and security state 0 (armed, not completed). No new G1 command is issued and no GD-DMA
starts, so the drive path is still PIO and the boot has not issued a GD-DMA read. The display was
not enabled (`FB_R_CTRL` bit 0 clear), so no frame object was captured, no owner frame record was
written, and the exact license-screen register values remain unmeasured: the owner run stopped below
the stage that programs them. These are measured-at-execution unknowns, recorded at the scope the
owner run reached. The acceptance run was blocked. No owner frame record was written or compared because no frame was
captured. The owner record, when the next acceptance run pre-registers it, lives under the
git-ignored local directory and pins the build identity; the write mode refuses an existing record,
so it is never rewritten after the acceptance run.

**Ordered G1 trace and retest.** The probe's optional `--trace-events` mode records ordered
task-file accesses with one-instruction steps, a single run and a bounded event list. Generated
fixtures check packet order, selector handling, word-read counts and a guest loop without G1
accesses. The owner trace shows TEST UNIT followed by REQUEST MODE. The BIOS acknowledges
data readiness through `G1_STATUS`, reads four words and sees idle status on `G1_ALT`. It then
waits for Holly ISTEXT bit 0. The status read cleared that bit and the final word did not set it
again. This is the first observed stall.

A trial completion interrupt let the handler return. The BIOS then rejected the version field
in the mode response. A second trial that populated the field also stopped at PVR-init. Both
trials were reverted under the stage-progress rule. The rebuilt driver reproduced the PVR-init
budget stop twice. The next investigation is the exact REQUEST MODE revision layout and the
BIOS comparison. The retail handoff and license-screen frame remain unverified. No owner record
was created. The protocol reference is the [ATAPI packet timing description](https://cygnus.speccy.cz/download/datasheety/atapi.pdf#page=33).

**Measured tree.** The required inventory holds 103 suites: 81 portable and 22 local-toolchain; the
four Phase 45 portable suites are `boot_pvr`, `boot_frame`, `probe_frame` and `frame_record`. The
measured tree keeps the Core at its 3,500-line stop (warning 3,150) and the public API at revision
12; the boot unit `src/db_boot.c` has 1,089 lines against a stop of 2,000 (warning 1,700), the
GD-ROM sources `src/db_gd*.c` have 1,067 lines against a stop of 1,200 (warning 1,050), and the host
disc unit under `disc/` has 678 lines against a stop of 900.

## Phase 46 breadth, release and closeout evidence

This section records what the v0.13 breadth and release work proves and what it does not. The
generated lane is the CI proof; the real-BIOS lane is owner-local evidence, recorded `unavailable in
CI` and never a pass. No title, serial, path or media hash appears here: the per-image detail stays in
the private planning workspace, and this page carries counts and stage names only.

**Ranking rule.** The probe emits an index-only per-image report and a corpus histogram, and ranks
gaps by first-stop frequency at the earliest blocking stage under a rule that is recorded rather than
implied. The earliest blocking stage comes first, the remaining stages follow by row count descending
with ladder order as the tiebreak, and reasons within a stage follow by count descending then numeric
code ascending. The ranker emits stable sorted compact JSON, so the same rows in any input order
serialize to identical bytes. A one-title arm is operative this milestone because one retail image is
staged; the two-title arm is recorded for when a second disc is staged. The ranker refuses a rule that
is not schema 1, an arm that is missing, or a two-title rule marked operative.

**Baseline and re-run.** One staged retail image is the whole corpus, so the recorded one-title arm is
the operative rule. The recorded baseline is PVR-init as the furthest stage, a budget stop at
509,000,000 retired, the license poll returning busy and the work state 1; two repeats were identical.
The ranked gap at the earliest blocking stage was PVR-init with the budget reason. A breadth model for
that gap was implemented, measured and reverted: the INIT handler still never returned, the drive read
count rose from 18 to 3,835, and no stage moved. The reverted tree was rebuilt and the lane re-run
once; the furthest stage was again PVR-init with no handoff, no read and no frame, and two repeats were
identical. The one-title arm is therefore not satisfied: the staged image did not move a stage, so no
fix that moved no title was kept.

**Measured next blocker.** The GD server INIT handler's post-REQUEST-MODE send/wait loop is the
measured next first stop for the next milestone. After sending TEST UNIT and REQUEST MODE the handler
blocks in the BIOS scheduler at `0x8C00193E` and never returns to the server at `0x8C003742`, so the
work state at `0x8C0012FC` stays 1 and the poll at `0x8C00B676` keeps returning 1. The INIT
status/phase handshake was investigated and is not the lever: both status-read outcomes converge at
`0x8C002014` and the first status read precedes the handler's packets. The license-screen bar is
therefore not reached, and no retail frame, game frame, playability or correctness is claimed.

**Update 2026-12-28, before publication.** The blocker above is superseded. The boot profile now
reads TRA, EXPEVT and INTEVT from the machine (the on-chip stub had returned zero, so a guest
interrupt handler saw no event), names the drive identifier and revision in the mode reply, raises a
second completion after a PIO data-in transfer, reports the PVR ID and revision, and sets VSYNC in
`SPG_STATUS`. Each has a generated regression; identity values and the VSYNC interval are model
values from public references, not hardware measurements. On the staged image two identical
owner-local repeats stop at PVR-init on the unimplemented SH-4 `FSCA` instruction (opcode `0xF0FD`)
at 138,122,415 retired, instead of looping to the 509,000,000 budget. No stage moved.

**Generated-media frame.** The generated lane still proves exactly that the disc drew a non-uniform
frame from generated media, matching a pre-registered record. It is not a frame from a retail disc and
not a game frame.

**Release prepared.** Version 0.13.0 is written once on the CMake project line and derived to tag
`v0.13` by the package, player, libretro core and every lane. The reviewed notes state the visible
change and every limit, including the reverted no-move breadth fix and the unmet license-screen bar,
and the observation half is machine-checked before any tag: the notes generator refuses each dropped
observation phrase and names the missing token, and the evidence contract's public group passes. The
three v0.13 archives, `BOOT-SCOPE.md` and `SHA256SUMS` were built in the pinned `ubuntu:22.04` image.
The directory and `SHA256SUMS` match in both directions, the content scan passes, and the shipped
player self-test, SDK disc boot and libretro run, input, admission and disc stages pass on the exact
asset bytes before any upload. The content scan now also refuses a firmware identity beside a digest
and a game identity key with a quoted value. Nothing was pushed, tagged, uploaded or published: the
tag push is the owner's approval, not a publication by this phase and not a CI pass.

## What is and is not qualified

This section restates the float evidence and then the video evidence in one place. Every count is
the one printed by the check that produced it.

### Claim table

| Proves | Does not prove | Proving test |
|---|---|---|
| The copied scene framebuffer is exactly the declared 320x240 RGB565 little-endian 153,600-byte eight-bar pattern plus the (319,239) sentinel. The descriptor reports the admitted stride, offset, format and source revision before any byte is compared, and the exact retired workpoint after the byte comparison. | Does not prove that any display shows it, nor scan-out, PVR/TA rendering, textures, frame rate, hardware accuracy or game compatibility. The separate background native lane corroborates only that a visible own window holds the admitted image; it captures no display pixels and is never a canonical or pixel proof. | `pvr_test_card_contract` and `pvr_test_card_provenance` |
| The guest identity, source revision 38,405 and the four-register tuple `FB_CFG_1=5`, `FB_CFG_2=9`, `FB_SIZE=0x0013bc9f` and `FB_ADDR=0` are the admitted ones, at the frozen workpoint of 153,641 retired instructions. | Does not prove a manufacturer PVR register specification; the tuple is a project declaration resting on community software evidence. Nor PVR/TA rendering or hardware accuracy. | `pvr_test_card_provenance` and `pvr_test_card_contract` |
| The eight bars appear in the locked order with their exact colours and the last-pixel sentinel is written last. | Does not prove textures, translucency, depth or fog, or any format or resolution beyond the one 320x240 RGB565 tuple; nor PVR/TA rendering or scan-out. | `pvr_test_card_provenance` and `pvr_test_card_contract` |
| No file under `src/`, `include/` or `loader/` changed; the Core and the ELF loader stay within their checked bounds and the public API revision stays 8. | Does not prove frame rate, hardware accuracy or game compatibility; no Core change means no new rendering path. | `core_bound`, `elf_loader_bound` and the empty `src/`, `include/`, `loader/` diff at FINAL REF |

### Float part

**What the evidence shows.** The Core executes the single-precision subset above and agrees
with the author-derived literals: 8,306 literals in 17 groups and 498 model literals. It agrees bit for bit with 1,922 records of the emulator-generated vector
corpus (49 files, 22,578 excluded under named rules, none pending or refused, 9 of 9 lane
controls rejected). The retained mutation lane kills 29 of 29 named mutants with 8 of 8
self-controls. The compiled guest holds 21 results from sixteen forms and passes in the
installed and the relocated consumer with 16 failing controls. At the close of the previous milestone, the single-precision work left the Core at 2,767 lines
against a stop of 3,150 (the live bound is stated in the Core size paragraph above), and the public API revision was 6. This is agreement with an
emulator-generated subset and an author-derived model, not hardware accuracy.

**What is not claimed.**

- Hardware accuracy, physical hardware of any kind, and console timing.
- Double precision, FIPR, FTRV, FSCA, FSRRA, FCNVSD and FCNVDS.
- Float exception traps and enable bits.
- The open rules listed above: the flush order (one worked example), cause and flag bits
  (never set by arithmetic), 8-byte pair alignment (not confirmed by manual text), and
  status-register loads (hand-derived literals only).
- Any float program written by someone else: the one bounded search found none that fit.
- Hosted CI, native arm64 Linux, LaunchServices delivery of the app, and signing or
  notarization. No Linux run is claimed for this state; a Linux run, when recorded, covers the portable
  tier only.

**Delivery wait.** A delivery wait is reported only when someone measured it and supplied the
value to the check; none is claimed otherwise.

### Video part

**What the evidence shows.** The video profile, reachable through the id that public API revision 7
adds (revision 7 is additive: the profile id, the RGB555 format value and the maximum frame byte
count; no function, struct or existing value changed), agrees with community-grade sources sharing a
reverse-engineering lineage plus the Renesas manual; no hardware measurement. The Holly state suite
prints 22 groups, among them the outside group at 1337 checks, and every group passes. The retained
mutation lane kills 45 of 45 named defects of the Holly and schedule code with 8 of 8 self-controls.
The independent outside-example model suite prints 6 groups with 6 of 6 controls rejected. The compiled
video guest passes in the installed and the relocated consumer with 10 of 10 controls, and its
admission check rejects 12 of 12 controls. Every figure is the one printed by the check that produced
it. This is agreement with a declared model and with community-grade sources, not hardware accuracy.

**Outside example.** The public-domain video example from the same author as the serial example ran
under the video profile. It ran with a declared original stand-in font that the host image supplies at
the font vector, and with declared cable-port, cache-control, PREF and register-sequence rules. Its
output agrees with the declared model for this program's mode: the whole video memory image matches an
independent model, a run after reset matches again, and wrong-table-pointer and scene-profile controls
are rejected. It is not the Sega ROM font, not a retail title, not VGA or BIOS fidelity, and it is not
counted as Holly or SPG coverage; the hardware meaning of its register writes is a research observation, and
only the declared acceptance rules below are tested. The Core grew by 47 lines for it and stays under the
checked bound stated above.

**Declared video-profile rules.** These are project declarations for the example's mode, not hardware
behaviour. The independent record of them is `tests/fixtures/sh4/outside_video_literals.json`; the Holly
state suite's outside group tests each rule, and a refused access stops with the machine unchanged.

| Rule | Declared acceptance |
|---|---|
| Cable port `0xFF80002C` | 32-bit load returns the last 32-bit value stored there, `0` after reset; any 32-bit store is accepted |
| Cable port `0xFF800030` | 16-bit load returns `0`; every store is refused |
| Other widths at those two addresses, and a load at the neighbour `0xFF800034` | refused |
| Cache control `0xFF00001C` | 32-bit store of `0x0000090D` only while the program counter is in the uncached alias; no load |
| Register sequence (store only, 32-bit, in this order, each once, never a load) | `0xA05F8008` = `0`; `0xA05F8040` = `0`; `0xA05F8054` = `0x500`; `0xA05F80D0` = `0x100`; `0xA05F80F0` = `0x240024`; `0xA05F80DC` = `0x240204`; `0xA05F80EC` = `0xA4`; `0xA0702C00` = `0` |
| Sequence conditions | `0xA05F8054` only when the display control word, with its clock bit masked, equals `1`; the last five words, from `0xA05F80D0` on, only after the size word holds `0x00177D3F`; the cursor is cleared by reset |
| PREF | a no-op outside `0xE0000000–0xE3FFFFFF`; a store-queue address stops as unsupported |
| Admitted program forms | the scene forms plus 22 program forms: OR and AND Rm,Rn; STS PR,Rn; LDS Rm,PR; BSR; JSR @Rm; RTS; MOVA @(disp,PC),R0; BT/S; CMP/GT; CMP/GE; SHLL, SHLL2, SHLL8, SHLR8, SHLL16; ROTL; ROTR; MOV.B @Rm+,Rn; MOV.B @(R0,Rm),Rn; MOV.W @(disp,Rm),R0; PREF @Rn. Every other program-only word stops as unsupported |
| Uncached alias `0xAC000000–0xACFFFFFF` | RAM view of `0x8C000000–0x8CFFFFFF` for instruction fetch, PC-relative reads and the data accesses of the admitted forms that share the later load and store path (MOV.L and MOV.B `@Rm+,Rn`, MOV.B `@(R0,Rm),Rn`, MOV.W `@(disp,Rm),R0`, LDC.L, STC.L and the FMOV loads and stores); the older MOV.B/W/L `@Rm,Rn` and `Rm,@Rn` forms stop at an alias address. The split is pinned as declared behaviour; making the forms consistent is a Core decision for the project owner |
| Exit | RTS with PR equal to `0`, its value after reset in the video profile, ends the run with a fetch fault at address `0` |

Of the 22 admitted forms only MOV.B @Rm+,Rn, MOV.B @(R0,Rm),Rn and MOV.W @(disp,Rm),R0 read memory. The
register-sequence, cable-port, cache-control and PREF rules have no hardware measurement behind them.

**What is not claimed.**

- Hardware accuracy, physical hardware of any kind, and console timing: the 27 MHz to 200 MHz clock
  ratio is declared, not measured.
- HBlank, interlace and PAL.
- The ISTEXT and ISTERR sources and every other Holly event.
- PVR and TA rendering, timed scan-out and presentation.
- Maple vblank.
- NAOMI-class systems, Atomiswave and 3D.
- Any real frame rate.
- hosted CI, native arm64 Linux, LaunchServices delivery, signing, notarization and the older native
  lanes (the interactive and scene lanes) stay unqualified.
- No Linux run is claimed for this state. A Linux run, when recorded, covers the portable tier only, and it
  is no claim once a later product edit makes it stale.
