# Dreamblast

Dreamblast is a portable-C Sega Dreamcast emulator project. Its bounded
direct-load profiles are the diagnostic, scene, program, video and direct-load ELF profiles.
A separate bounded ELF32 loader flattens a built ELF32 image into the flat-image
contract. Three
original compiled-C guest images cover a 172-byte tracer, a 216-byte interactive
scene and a 1,552-byte timer-paced guest. The separate 484-byte image belongs to
an older native scene/audio lane. The program profile also runs one externally
authored serial example. None of these runs games or boots firmware or media;
Dreamblast does not implement a full console, general controller bus, timed
video or general sound hardware. A separate experimental disc profile boots only
synthetic discs made by this project; retail games do not boot.

## Build and check

Requires CMake 3.26+, a C17 compiler, and Python 3.9+ (standard library only).
The full check also requires the locally qualified GNU SH-4 tools and admitted
172-, 216- and 1,552-byte guest manifests described in [compiled guest reproduction](docs/compiled-guest.md).
Missing prerequisites fail; checks never download or bootstrap tools implicitly.
To build only the portable library without the qualification suites, configure
with `-DBUILD_TESTING=OFF`. No external packages are downloaded.

```sh
sh scripts/check.sh
python3 tools/encode_fixture.py tests/fixtures/sh4/mailbox.words build/mailbox.bin
./build/dreamblast-headless --fixture build/mailbox.bin --expect 42 --budget 6
python3 -I tools/encode_scene_fixture.py --source tests/test_scene_framebuffer.c --case case_two_page_guest_words --output build/scene-framebuffer.bin
./build/db-scene-framebuffer --fixture build/scene-framebuffer.bin
python3 -I tools/encode_interactive_fixture.py --source tests/test_interactive_devices.c --case case_interactive_guest_words --output build/interactive.bin
./build/db-interactive-devices --fixture build/interactive.bin
```

All C targets require C17 without extensions and strict warnings treated as
errors. Clang/GCC warning policy is `-Wall -Wextra -Wpedantic -Werror`; MSVC's
configured policy is `/W4 /WX` but it has not been qualified. The local check
builds and runs CTest, requires fresh executed no-skip JUnit evidence for every
required enabled suite, and records stage/test timings and exact artifact hashes. `DREAMBLAST_BUILD_DIR` selects a separate build directory;
additional check arguments are forwarded to CMake. The hosted fast lane is a
smoke and feedback check; local evidence does not establish a hosted
compatibility claim or untested-platform support.

The guest itself writes `42` after loading 20 and 22, copying 20, adding 22 and
storing the sum. The expected value is independent of the emulator. Required
controls expect a wrong value, alter the guest and stop before its store; each
must produce the specific semantic mismatch rather than an unrelated crash.

## Native scene qualification

On macOS, run the installed-package and real AppKit/Audio Queue journey with:

```sh
python3 -I tools/check_host.py --stage all --build-dir build
```

This runs the canonical check once, reuses its checked Core identity, verifies
the relocated package and records the fixed scene replay, raw output, native
process measurements and named negative controls under
`build/host-check/runs/<run-id>/`. Optional ScreenCaptureKit observation checks
only Dreamblast's own visible window after a nonprompting permission preflight;
denial is recorded as unavailable, never as a pass. Audio callback consumption
does not prove audibility, and system loopback is not attempted. The workflow's
native job has a separate default-false manual input and repository-variable
gate; no hosted result is implied. See [verification details](docs/verification.md)
for the Debug sanitizer sequence, measurement units and remaining limits.

## Diagnostic profile

`dreamcast-direct-load-diagnostic` initializes **256 zero bytes** at
`0x8c010000..0x8c0100ff`, little endian. It maps only that diagnostic RAM window;
there are no aliases, devices or full retail RAM mapping. PC/entry defaults to
`0x8c010000`, R0 points to a test mailbox at `0x8c010014`, R15 is
`0x8c0100fc`, and R1–R14 start zero. A successful load reinitializes the window,
copies the image and sets the validated entry address. The mailbox is ordinary
RAM with a test protocol, not invented Dreamcast MMIO. The stack is unused by the
fixture. Other architectural state is unsupported.

This address placement follows ordinary RAM context in
[KallistiOS arch.h](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/arch/arch.h).
KOS's [Dreamcast environment](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/environ_dreamcast.sh)
selects little-endian output. These are guest SDK observations, not hardware
qualification. This initialization is **not console reset** or exact retail
silicon/errata qualification.

Supported encodings: MOV immediate/register; ADD register/immediate; MOV.B/W/L
register to memory and memory to register; EXTU.B/W; BRA; JMP; NOP. Their formats and operation rules come from the
[Renesas SH-4 Software Manual Rev. 6](https://www.renesas.com/ja/document/mas/sh-4),
MOV section 9.57, ADD section 9.1 (also summarized in 7.4), NOP section 9.68;
BRA section 9.7, JMP section 9.48 and EXTU section 9.24. Arithmetic wraps in 32 bits;
MOV immediate sign-extends its eight-bit value. Fetch is aligned to two bytes,
word accesses to two and long accesses to four; accesses must fit the mapped
window. Byte/word loads sign-extend; EXTU.B/W selects the low byte/word with zero
extension. Narrow stores preserve adjacent bytes. Every unknown opcode,
including unimplemented device accesses and float forms outside the supported
subset, stops explicitly. The scene and program profiles execute a single-precision
subset: float register moves, pair moves, the communication and status register
transfers, the bank and size changes, add, subtract and multiply, and the forms FDIV,
FSQRT, FMAC, FLOAT, FTRC, FCMP/EQ, FCMP/GT, FABS, FNEG, FLDI0, FLDI1, FLDS and FSTS, with
rounding to nearest even or toward zero and denormals flushed. The diagnostic profile
refuses every float form. Double precision, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS,
float exception traps and enable bits are not supported and stop explicitly. A float
form with the FPU-disable bit set takes the FPU-disable general exception at the vector
base plus H'100 (event code H'800, or H'820 in a delay slot) in the scene and program
profiles; the diagnostic profile refuses it. A local lane judges 49 single-precision
files: 1,922 records agree bit for bit and 22,578 are excluded under named rules, with
none failing. A compiled guest uses sixteen of these forms and its 21 results equal an independent exact-rational model, in the installed and the relocated consumer, with controls for wrong results, wrong rounding, contraction and refused forms. That is agreement with an emulator-generated subset and an author-derived model, never hardware
accuracy; the open rules are listed in the verification guide. The float consumer runs unchanged on API revision 12
and results are read from guest RAM. The verification guide's "What is and is not qualified" section lists what remains unclaimed.

## Scene framebuffer profile

The separate `dreamcast-direct-load-scene` profile has 16 MiB RAM starting at
`0x8c000000`, 8 MiB raw VRAM at `0xa5000000`, a 64 KiB image cap, entry
`0x8c010000`, stack `0x8cfffffc`, little-endian bytes and initial T=0. Creation,
load and reset clear RAM, VRAM and the four modeled PVR registers. Loading copies
the accepted image; a successful replacement starts from fresh profile state,
and a refused load preserves the active machine. Reset restores the last copied
image and its accepted load/entry. This is a direct-load profile with no firmware
or console reset path.

The scene executes the original fixture's MOV.L PC-relative literal loads, MOV.W
stores, DT and non-delayed BF control flow. It also retains the small shared
integer subset: MOV immediate/register, ADD immediate/register, MOV.B/W/L memory
transfers, EXTU.B/W, BRA, JMP and NOP. Delayed BRA/JMP branches retain their
pending target across budget calls; a delay slot containing another delayed
branch, BF/BT/BF/S or PC-relative MOV.L/MOV.W stops as `DB_STOP_ILLEGAL_SLOT`.
Compiled output adds scene-profile MOV.L displacement stores, MOV.W PC-relative
loads, TST immediate, BT, BF/S and MOV.L pre-decrement stores. System registers are
reachable through LDC and STC (SR, SSR, SPC, VBR and SGR), and TRAPA and RTE enter and
return from a handler. The P4 window holds the exception registers TRA, EXPEVT and
INTEVT, the TMU0 timer registers and IPRA, and a TMU0 underflow takes an interrupt at a
declared instruction boundary. The paced guest adds two encodings, AND #imm,R0 and
SHLD Rm,Rn. Every added form has literal checks derived from the manual and not from the Core source. Floating point, other P4
registers and unknown instructions remain unsupported, and this does not qualify a
general compiler ABI.

The guest writes RGB565 pixels into VRAM and configures only
`FB_CFG_1=0x5`, `FB_CFG_2=0x9`, `FB_SIZE=0x0013bc9f`, and `FB_ADDR` offsets
`0` or `0x40000`. The public `db_copy_framebuffer` copies a selected 320×240,
640-byte-stride, 153600-byte image into caller storage. Its descriptor reports
format, dimensions, VRAM offset, `source_revision` and cumulative retired work.
The source revision advances on each VRAM or modeled PVR write, including equal
value writes; retired work counts guest instructions. Neither value is a display
clock. Refusal for an invalid/unsupported mode, missing output or short buffer
leaves caller output and machine state unchanged.

This is a raw framebuffer snapshot, not VBlank, timed scanout or a presentation
API. The selected values follow a pinned KallistiOS software path; they have not
been qualified against a manufacturer PVR specification or Dreamcast hardware.

## Direct-load program profile and transmit capture

`dreamcast-direct-load-program` uses the scene profile's 16 MiB RAM, with a
64 KiB image limit. It has no VRAM, sound RAM, input, media, or general device
models. Its bounded register effects are the project declarations below; they
are not hardware behavior. The declared exit sentinel is `0xFFFFFFF0`. Boot
starts with R0–R14 at zero, R15 at `0x8CFFFFFC`, PR at the sentinel, SR at
`0x400000F0`, T/M/Q clear and zeroed RAM. Transmit is immediate in this profile.

| Register or range | Accepted effect | Reference |
|---|---|---|
| CCR `0xFF00001C` | 32-bit write `0x0000090D` only while PC is in the `0xAC000000` alias; no read | Renesas hardware manual §§4.1.2, 4.2, pp.113–116 |
| SCSMR2 `0xFFE80000` | 16-bit write `0x0000` | §16.2.5, pp.731–733 |
| SCBRR2 `0xFFE80004` | 8-bit write `0x1A` only; stored and reported without timing | §16.2.8, pp.744–745 |
| SCSCR2 `0xFFE80008` | 16-bit write `0x0000` or `0x0030` | §16.2.6, pp.734–736 |
| SCFTDR2 `0xFFE8000C` | 8-bit write; captured only with TE set and TFRST clear | §§16.2.4, 16.2.6, 16.2.9, pp.731, 735, 745–748 |
| SCFSR2 `0xFFE80010` | 16-bit read `0x0060`; writes `0x0060`, `0x0000` or `0x0020` change nothing | §16.2.7, pp.737–744 |
| SCFCR2 `0xFFE80018` | 16-bit write `0x000C` or `0x0008`; no FIFO, CTS is ready | §16.2.9, pp.745–748 |
| SCSPTR2 `0xFFE80020` | 16-bit write `0x0000` | §16.2.11, pp.750–752 |
| SCLSR2 `0xFFE80024` | 16-bit read `0x0000`; write `0x0000` | §16.2.12, p.756 |
| Uncached alias `0xAC000000–0xACFFFFFF` | RAM view (`0x8C000000–0x8CFFFFFF`) for instruction fetch, PC-relative reads and the data accesses of the later load and store forms (post-increment, displacement, indexed, GBR-relative, system-register, FPU-register and TAS); the older MOV.B/W/L `@Rm,Rn` and `Rm,@Rn`, MOV.L `Rm,@(disp,Rn)` and MOV.L `Rm,@-Rn` forms do not use it; register loads and stores are refused | §§3.3.1–3.3.2, pp.79–82 |

The exact-value rules and instant effects are project declarations. Other
addresses, widths, values and alias accesses by the older forms stop with a
fault before changing machine state. `DB_STOP_PROGRAM_RETURN` reports the
sentinel; that stop alone does not show that a program produced useful output.
The public API `db_drain_serial` (unchanged since revision 6) returns captured bytes and offsets
from a 4,096-byte buffer. A write that needs a full buffer stops with
`DB_STOP_SERIAL_FULL`. The demonstrated feature is transmit capture: one
unmodified program is checked for its bytes, bit rate, retired count, exposed
registers, split-budget replay, reset and two independent instances.

The example is the author's [simple serial program](https://mc.pp.se/dc/sw.html)
([source](https://mc.pp.se/dc/files/serial.s)). The author describes the examples
section as public domain, without a copyright claim or a usage-restricting
license. That is the project's recorded basis, not a legal conclusion; its legal
effect in every jurisdiction is unknown. Downloaded source and assembled bytes
are not committed. Fetch, build and admit it locally with the previously
qualified tools:

```sh
python3 -I tools/outside_program.py fetch --dest build-outside-program
python3 -I tools/outside_program.py build --dest build-outside-program --toolchain build-phase9
python3 -I tools/outside_program.py admit --dest build-outside-program --toolchain build-phase9
```

The full local tier requires the example and toolchain outputs and fails if they
are missing; it never skips the consumer suite. Portable checks retain the
original guests and do not report that the outside program passed. The profile
does not provide BIOS or loader state, syscalls, interrupts, timers, caches, P2
stores or register loads, serial receive, timing, FIFO or flow control, FPU,
MMU, video, audio, input, media or cycle accounting. Register acceptance follows
the [Renesas SH7750 hardware manual, Rev. 7.02](https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware?r=1055166).

A second public-domain example from the same author, a [video program](https://mc.pp.se/dc/files/video.s)
that prints text into video memory, also runs under the video profile. The author's
[examples page](https://mc.pp.se/dc/sw.html) places the section in the public domain with the same
statement as above; that is the project's recorded basis, not a legal conclusion, and its legal effect in
every jurisdiction is unknown. Downloaded source and assembled bytes are not committed. Install or fetch
it, build the host image from the pinned source and run it with the pinned toolchain scratch:

```sh
python3 -I tools/outside_video.py fetch --dest build-outside-video
python3 -I tools/outside_video.py build --dest build-outside-video --toolchain build-phase9
python3 -I tools/outside_video.py run --dest build-outside-video --toolchain build-phase9 --runner build/db-outside-video-run
```

Use `install --from <directory>` instead of `fetch` when you already hold the two pinned files. The host
image supplies an original stand-in font, not the Sega ROM font, together with declared cable-port,
cache-control, PREF and register-sequence rules, listed with their exact values under "Declared video-profile rules"
in [docs/verification.md](docs/verification.md); the program's return to address 0 ends the run. The full
local tier fails when the source or toolchain outputs are missing and never skips the run; portable checks
run only the independent model. The output agrees with the declared model for this program's mode and is
no VGA or BIOS fidelity, no retail title and no hardware measurement. See the guide section
"What is and is not qualified" in [docs/verification.md](docs/verification.md).

## Current compiler and closeout evidence

The pinned GCC 16.2.0 `gcc.c-torture/execute` lane is compiler-integration
evidence from the program profile and its project-written freestanding stubs.
Its first classified run attempted 1,692 source cases at each of `-Os` and
`-O0`, with pass floors of 1,265 and 1,224. It does not establish broad GCC,
libc/libgcc or hardware compatibility; the separate [instruction-vector
lane](docs/verification.md#third-party-instruction-vectors) judges individual
integer instructions. Outcomes, source pins and reproduction steps are in
[compiled-guest documentation](docs/compiled-guest.md#gcc-c-torture-integration-lane).

The first Ubuntu 24.04 x86-64 portable run under translation on an arm64 Mac
executed 36 tests: 34 passed and two serial-capture assertions failed because
they compared struct padding bytes, which C leaves unspecified on a struct
store ([WG14 C23 draft, §6.2.6.1](https://www.open-std.org/JTC1/SC22/WG14/www/docs/n3096.pdf#page=60)).
A reviewed test-only field comparison correction was applied, and the final
portable run on the frozen source then executed all 36 tests and passed in the
same translated, network-disabled container. A later portable run on a source
with the float state executed all 45 tests of the portable inventory at that time
(it lists 56 now): 44 passed and the float mutation lane failed on a GCC warning in
the text of its mutant replacements, not in the Core. The text was corrected, and an
offline GCC 13.3 compile of the unmutated Core and all 29 mutated Core copies of the
current lane produced no diagnostic (a compile check, not a Linux suite run). A
second portable run, on an earlier source of this milestone and not on the final
source, did not complete: the check's fixed 180-second test-stage bound was reached
in the translated container, so it recorded no suite result. The check now takes an
explicit, recorded test-stage bound (the Linux route uses 600 seconds). The Linux
result for the final source of this milestone, passing or not, is not part of this
statement. A Linux run covers the portable tier only and is not
native arm64 Linux. The older 216-byte interactive and 484-byte
scene/audio native lanes and operating-system key delivery to their own window
were not run on the final artifact and remain unqualified. The background
paced-native observation is separate: it passed on the final artifact by
starting the app executable directly, and it
checks software-rendered pixels, not physical display output, audible sound or
console timing.

The closing throughput evidence keeps `diagnostic-branch`, `interactive-neutral`
and `system-forms` separate. The earlier A/B record in
[`docs/measurement.json`](docs/measurement.json) is the historical ten-pair
comparison: a difference below 5% is inside the measurement band and there is
no performance pass threshold. The current
[`docs/measurement-v3.json`](docs/measurement-v3.json) is a schema 3 single-arm
record carrying the real-time factor, wall seconds per guest second and a
final-state hash for each sample. Hosted CI compares the retired count and hash
with the merge base; time is reported, never gated. The earlier fixed-work API-3
record is historical and is not the closing result.

## Interactive guest input and PCM

The original [interactive guest listing](tests/test_interactive_devices.c) polls
one port-A/unit-0 Maple GETCOND request, draws a 16×16 RGB565 tile at (64,64),
and gates a short PCM cue on the active-low A button. The separate
[fixture manifest](tests/fixtures/sh4/interactive.json),
[bounded encoder](tools/encode_interactive_fixture.py) and
[admission test](tests/test_interactive_fixture.py) pin the original word array,
recipe, generated binary, literal packet/full-frame/sample expectations and
local-use rights. Redistribution remains pending an owner decision; no external
assets are used.

Reproduce the generated binary journey with the commands above. The guest receives
the copied logical input only when its Maple request runs. The supported request
is one final descriptor with the selected GETCOND function and a 16-byte
response. Its `MDST` software trigger completes that transaction atomically and
immediately as a profile approximation; chained requests, other ports, IRQs and
hardware completion timing remain unsupported. The [pinned KallistiOS Maple
source](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/maple.h)
documents the guest-side request fields; this software path is not hardware
qualification.

The guest also writes a 100-sample ±2048 PCM16 waveform into scene AICA sound
RAM and configures only slot 0. The selected path uses unity pitch, centered
stereo, direct-send 0/F and a fixed filter/envelope tuple chosen by this project. A
caller-owned audio call copies at most 4096 interleaved stereo sample frames at
44100 Hz. Work remains retired SH-4 instructions; framebuffer reads remain
snapshots; PCM advancement is an independent sample-frame operation. The host
owns physical input, clocks, display and playback. Unsupported slots, formats,
pitch, envelopes, filters, effects, key-off/retrigger and nonzero total-level
attenuation stop explicitly. The location of the total-level register is not
settled by the sources cited here, so only zero total level is admitted. The
pinned community and emulator sources
[KallistiOS `aica.c`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/sound/arm/aica.c),
[Flycast `sgc_if.cpp`](https://github.com/flyinghead/flycast/blob/12a7f18b81c0c7dc2e52c29b6615c7fe0d496ee5/core/hw/aica/sgc_if.cpp) and
[MAME `aica.cpp`](https://github.com/mamedev/mame/blob/7fda042a7c8424fcbce57d070d0c844e65e0635e/src/devices/sound/aica.cpp) cross-check the selected fields; they are
lower grade than a manufacturer document and are not fully independent of one
another. The zero requirement at offset 0x20 is a second must-be-zero refusal
that now has no cited source. No hardware-bit-exact audio or timing claim is made.

## Compiled paced guest and suite tiers

A third original compiled C guest shows interrupt-paced animation. Its program sets up
the TMU0 timer (reload 0x100, divisor 4, underflow interrupt at level 8) and only polls
controller A, while its interrupt handler draws one 16 by 16 tile per tick, green when A
is released and red when it is pressed. It runs through the installed and relocated SDK
consumers and, on macOS, in a separate native host lane that runs in the background
without taking focus. The paced host rate is the host's instruction budget per frame (each
update runs until the next completed tick), not wall time. Operating-system key delivery
to the native window is own-window evidence: it is unavailable unless the owner
authorises one bounded foreground run, and it is never counted as passed. The timer uses
a declared synthetic time model (16, 64 or 256 retired instructions per tick), not
cycle accuracy. See [compiled guest reproduction](docs/compiled-guest.md#paced-guest) and
[verification](docs/verification.md#phase-14-compiled-paced-journey-evidence).

The suites split into two tiers. The portable tier needs only CMake 3.26+, Python 3.9+
run with assertions, a C17 compiler and POSIX process groups: no network, no SH-4
toolchain and no retained guest build. The local-toolchain tier is the default and also
needs the pinned SH-4 toolchain and the admitted guest builds. A portable result is never
accepted as compiled-guest evidence.

```sh
DREAMBLAST_BUILD_DIR=build-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable
sh scripts/check.sh
```

The check also requires every control line listed in `tests/required-controls.json` to
appear exactly once in its suite's recorded output, so a suite that quietly loses a
negative control fails.

## Experimental native API

The public [header](include/dreamblast/dreamblast.h) defines an opaque instance,
profile metadata, copied loads, bounded execution, state inspection, memory
copies and the scene framebuffer snapshot operation. The experimental API
revision is 11. No stable source, binary or plugin ABI is promised. The original
diagnostic profile remains exactly 256 bytes at `0x8c010000`.

| Operation | Ownership and postcondition |
|-----------|----------------------------|
| `db_create` / `db_destroy` | Host owns and serializes one handle; create clears valid output on failure. Destroy accepts NULL; stale aliases are invalid. |
| `db_get_profile` | Caller owns the metadata copy; its immutable strings remain valid for the linked library lifetime. Refusal leaves output unchanged. |
| `db_load` | Borrows image only for the call and copies it on success. Nonempty even images, aligned entry/load and complete range/entry containment are required. Every refused load preserves active state. |
| `db_reset` | Restores the last successfully copied image, its accepted load/entry and initialized profile state. Scene RAM, VRAM, PVR, Maple and AICA state are cleared; input returns to neutral and the audio position resets. No allocation occurs. NULL/unloaded calls refuse unchanged. This is not console reset. |
| `db_build_identity` | Immutable library-lifetime source/configuration identity; it is not an archive digest, authentication or ABI compatibility promise. |
| `db_run` | At most one million retired instructions per call. Zero does no work after load; no overshoot. Returned guest stops are distinct from API refusal. A faulting instruction neither retires nor partially mutates state. Refusal preserves state/output. |
| `db_inspect` / `db_read_memory` | Copies to caller-owned storage. Refusal leaves destination unchanged; a zero-length read at the window end is allowed. |
| `db_copy_framebuffer` | Copies one valid selected scene framebuffer to caller-owned storage. The descriptor distinguishes page offset, source-write revision and retired work. Unsupported/missing output and capacity failures preserve outputs and machine state. |
| `db_submit_input` | Copies a standard logical port-A state: active-high button mask `0x06fe`, unsigned 0–255 triggers and unsigned stick axes centered at 128. Unknown button bits refuse unchanged. Submission alone writes no guest RAM and retires no work; the guest sees it only at a supported GETCOND poll. |
| `db_advance_audio` | Copies guest-programmed PCM16 little-endian stereo at 44100 Hz into caller storage, up to 4096 sample frames. Zero frames advance nothing; invalid configuration, output capacity and counter-limit refusals preserve output and machine state. Audio calls retire no guest instructions. |

The inspectable state includes `pending_branch` and `branch_target`. A BRA or
JMP retires before its delay slot, so a budget may stop between them. The captured
target survives zero-work calls and refused operations; JMP captures its source
before a slot can change that register. A successful slot transfers to the target
and clears both pending fields. There is zero work-budget overshoot. Supported
branches in a slot stop as `DB_STOP_ILLEGAL_SLOT`; unknown instructions remain
unsupported. Data reads, writes and instruction fetches have distinct fault stops.
The faulting instruction, including pending continuation, remains unchanged.
These stops do **not** implement full architectural exception entry/handler state.

The host owns filesystem access, wall clocks, presentation, physical input and
durable writes. Native pointers must refer to valid, aligned storage; argument
and output spans must be disjoint from each other and instance storage. This is
an in-process API, not a sandbox for hostile native pointers. Instructions count
retirements, **not cycles or elapsed guest time**. Guest faults may be inspected
and repeated without advancing the faulting instruction.

The headless runner reads at most 257 bytes to enforce the 256-byte image bound.
It returns 0 for matching budget-completed output, 2 for semantic mismatch, 3 for
argument/load/API refusal, 4 for a guest execution stop, and 5 for internal harness failure. Its structured report
includes profile, fixture path, expected source, mailbox, PC, registers used by
the fixture, stop and retired-work counts.

## Fixture provenance and limits

The [original word listing](tests/fixtures/sh4/mailbox.words),
[deterministic encoder](tools/encode_fixture.py), and
[manifest](tests/fixtures/sh4/mailbox.json) record exact content digests, recipe,
profile prerequisites, independent expectations and separate rights statuses.
The [original CPU cases](tests/test_cpu.c) and [CPU admission record](tests/fixtures/sh4/cpu.json)
add independent register/memory literals, budget-split branch/JMP checks, access
edges and stable fault cases. Their source and each encoded case are pinned.
The [original scene guest](tests/test_scene_framebuffer.c),
[bounded scene encoder](tools/encode_scene_fixture.py),
[scene admission record](tests/fixtures/sh4/scene_framebuffer.json) and
[scene provenance test](tests/test_scene_fixture.py) pin both original word
arrays, the exact no-cross-toolchain recipe, independent two-page pixel and work
expectations, and separate local-use/redistribution status for source, data and
generated binary. Reproduce the actual public snapshot journey with:

```sh
python3 -I tools/encode_scene_fixture.py --source tests/test_scene_framebuffer.c --case case_two_page_guest_words --output build/scene-framebuffer.bin
./build/db-scene-framebuffer --fixture build/scene-framebuffer.bin
```

`sh scripts/check.sh` requires both `scene_framebuffer` and `scene_provenance`
alongside the original suites. Hash agreement records exact source identity and
repeatability; it does not establish authorship, authentication or redistribution
permission. Redistribution remains pending an owner decision.

The [interactive guest](tests/test_interactive_devices.c),
[interactive encoder](tools/encode_interactive_fixture.py),
[interactive admission record](tests/fixtures/sh4/interactive.json) and
[interactive provenance test](tests/test_interactive_fixture.py) pin a separate
484-byte original guest image, exact local recipe, rights and independently
derived input, whole-frame and PCM expectations. The provenance test executes the
actual regenerated binary and proves that input-branch, tile-color and
sound-RAM-sample mutations fail at their named semantic checks, then pass with
matching literal expectation controls. A poll-removal control confirms that
submitting host input alone cannot change guest output. `interactive_devices`
and `interactive_provenance` are required by the canonical check alongside the
nine retained suites. A private `audio_counter_boundary` probe also verifies
overflow refusal, the last valid sample position, zero work and reset without
adding a public test hook.

No third-party binary, art, sound, font, firmware, disc or protected SDK content
is included. The original interactive word and sample data are admitted for local
use only, with redistribution pending an owner decision. The project code is
licensed under Apache-2.0; see [LICENSE](LICENSE).

Current limitations include most SH-4 instructions, FPU/MMU/cache/exception
machinery, full memory map, most Holly/PowerVR behavior including 3D, AICA/ARM/DSP,
general Maple/VMU, GD-ROM, firmware boot, host input/presentation/playback and
persistence. The selected Maple GETCOND and slot-0 PCM paths are narrow software
profiles, not general devices. Passing these local tests proves neither playable
Dreamcast support nor hardware accuracy. Emulator differential agreement alone
is not a hardware oracle.

The video profile models only the vblank-in and vblank-out status, the three interrupt masks
and a declared progressive schedule, with no timed pixel output, other interrupt sources, HBlank,
interlace or PAL; its timing is declared and synthetic. `db_copy_framebuffer` copies either a 320x240
RGB565 or a 640x480 RGB555 framebuffer, selected from named rows of the display words, as a memory
observation of VRAM and not a timed frame; the format is reported and no frame rate is claimed.
Hosted CI, native arm64 Linux, LaunchServices delivery, signing, notarization and the older native lanes
stay unqualified; no Linux run is claimed for this state, and a Linux run, when recorded, covers the portable
tier only. See "What is and is not qualified" in
[docs/verification.md](docs/verification.md).

LibFuturo was evaluated early: the inspected experimental source contract has
useful instance/buffer/bounded-work concepts, but no Dreamcast profile, analog
input fields, general disc source/replacement operations or Dreamcast finer clock.
No dependency or adapter is selected. No Dreamcast route is qualified through it.

The full goal remains a useful Dreamcast emulator. The delivered local slices cover original input-driven video/audio and two
admitted source-built C guests, plus an original video-profile C guest whose frame and
timer relation are checked through the public API in an installed and a relocated consumer. The rolling path continues toward selected
media/boot and VMU journeys, broader accuracy and measured performance. Those future
milestones require scope selection.

## Install and embed locally

```sh
cmake --install build --prefix "$PWD/build/sdk" --config Release
```

The SDK contains the static libraries, public headers, the `dreamblast-disc-boot`
command and a relocatable CMake package.
An independent consumer uses `find_package(Dreamblast CONFIG REQUIRED)` and links
`Dreamblast::Core`. See the [consumer](tests/consumer/CMakeLists.txt) and
[its native journey](tests/consumer/main.c). Supply the selected build's
`identity-Release.txt` value as `Dreamblast_EXPECTED_BUILD_ID` when pinning it;
the qualified consumer also requires its expected install prefix. Choose the
identity file matching the actual build configuration.

On POSIX hosts the package also installs the disc unit: the `Dreamblast::disc`
target (component `disc`), the header `dreamblast/dreamblast_disc.h` and the
command. A host that boots discs asks for it and links it:

```cmake
find_package(Dreamblast 0.13.0 CONFIG REQUIRED COMPONENTS disc)
target_link_libraries(my_host PRIVATE Dreamblast::disc)
```

The package version is 0.13.0 and only an exact version match is accepted. This
surface is experimental: it has no stable ABI and may change between 0.x minor
versions.

`installed_consumer` copies only the consumer C/CMake sources into fresh temporary
source/build directories and tests both the installed package and a relocated
copy with the original prefix hidden. Imported headers/archive must resolve
inside the selected prefix; package registries are disabled. Two instances run
interleaved original guests with literal results 42 and 43, copied buffer checks,
refused-load continuation, reset and both destruction orders. A stale expected
ID must reject at configure; a same-size identity mutation in a disposable archive
must still link and then reject at runtime before guest work. An unrelated build
error, crash or missing test cannot count as that identity rejection.

The immutable native/package identity fingerprints source, compiler/target,
effective strict-C17 flags and build configuration. It is not authentication,
an archive hash, a stable ABI, or a published SDK promise. Native reset restores
the accepted diagnostic image, not retail firmware/console power-on state.
This is version 0.13.0; the repository's Releases page shows what is published. The
project code is licensed under Apache-2.0; see [LICENSE](LICENSE).

## Local macOS scene host

The opt-in AppKit host runs the pinned interactive guest from the installed
revision-12 C package. Build the portable core and stage the admitted guest, then
install the package and build the separate native app:

```sh
sh scripts/check.sh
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

The app bundle contains the default fixture. To supply it explicitly, launch
the same app with `--fixture PATH`; the host accepts only the exact 484-byte
admitted image and its pinned SHA256. A missing, malformed, or different image
shows an initialization error. Hold Space to press controller A. Press R or
click Reset to restart the in-memory scene. Losing key-window focus clears held
input and submits neutral input; regaining focus stays neutral until another
key-down. Audio and guest errors display a short status and keep Reset available.

The host advances up to 1101 guest instructions on a 60 Hz main-thread timer.
It admits at most 100 ms of elapsed time per update, samples guest PCM at the
guest's 44100 Hz rate, and caps each update at 2048 frames. Producer copies are
made in chunks of up to 512 stereo frames into a 2048-frame single-producer,
single-consumer ring. Three real Audio Queue buffers each hold 512 frames. A
full ring drops new presentation frames; an empty callback buffer is silence.
The callback uses preallocated lock-free storage and does not call the machine,
allocate, wait, lock, or log. Reset and close stop and synchronously dispose the
queue before clearing or freeing callback state. These are host presentation
limits, not Dreamcast hardware timing.

The local checks distinguish the public raw framebuffer/PCM API, ordinary
AppKit responder dispatch, production `drawRect` through a compatible bitmap
cache, and guest PCM consumed by actual system callbacks. The bitmap cache is
not an actual-window screenshot, callback consumption does not establish
audibility or device output, and hardware synchronization is unqualified. The
generated fixture, app bundle, reports, and view-cache PNGs stay local; their
admission grants no redistribution or publication rights.

Run the installed/relocated package, native host, and exact negative controls
with:

```sh
python3 -I tests/test_host_check.py
python3 -I tools/check_host.py --stage all --build-dir build
```

See [native verification details](docs/verification.md) for report identities,
coverage boundaries, and the retained evidence.

See [verification and measured limits](docs/verification.md) for the bounded host
harness, sanitizer command, fixed-work measurements and hosted CI definition.
The [LibFuturo fit comparison](docs/libfuturo-fit.md) records the inspected local
contract and delivered API gaps; no adoption or adapter is selected.

## Release assets (v0.13)

Retail games do not boot. The v0.13 notes are
[docs/releases/v0.13.md](docs/releases/v0.13.md), and the repository's Releases
page shows what is published. The release ships the
SDK, a direct-load test player and a libretro core for Linux
x86_64. Both load one bounded, original SH-4 flat scene image and present the
same 320x240 RGB565 scene: the player shows one frame, and the libretro core
animates the shipped motion card at 60 Hz. They are direct-load test hosts, not
retail Dreamcast emulators: neither boots firmware, and the libretro core can
also boot a generated synthetic `.gdi` disc, which the player does not.

v0.13 adds a build-gated real-BIOS retail boot profile, a probe harness with a
fixed stage ladder and a ranked backlog, a GD-ROM path that reaches the disc's
own `IP.BIN` on generated media, and a non-uniform frame on generated media that
matches a pre-registered record (generated-media test evidence only, not a frame
from a retail disc and not a game frame), but the license-screen bar is not reached:
the one staged retail title stops at PVR-init, and the measured next
first stop is the unimplemented SH-4 FSCA instruction. The real-BIOS lane is
owner-local and unavailable in CI, never a pass; the published bytes are not
observed on Deck.

The libretro core boots a generated synthetic .gdi disc to a host-drawn status frame with no guest video and runs no retail game; the standalone player refuses disc images.


- [Player runbook](docs/player/RUNBOOK.md) - install, controls and troubleshooting.
- [Boot scope](docs/player/BOOT-SCOPE.md) - supported profile, unsupported scope, exit codes, rights and security.
- [ES-DE guide](docs/player/ES-DE.md) - standalone and libretro custom-system registration.
- [Samples and rights](docs/player/SAMPLES.md) - test-card and motion-card sizes, digests and authorization.

The release ships five files:

- `dreamblast-player-v0.13-linux-x86_64.tar.gz` - the standalone test player.
- `dreamblast-libretro-v0.13-prerelease-linux-x86_64.tar.gz` - the libretro core.
- `dreamblast-v0.13-linux-x86_64.tar.gz` - public headers, static libraries, CMake package and `dreamblast-disc-boot`.
- `SHA256SUMS` - checksums of the three tarballs and `BOOT-SCOPE.md`.
- `BOOT-SCOPE.md` - the supported profile, unsupported scope and exit codes.

Download `SHA256SUMS` alongside any asset and verify with
`sha256sum --ignore-missing -c SHA256SUMS`; the player bundle also carries an
internal `SHA256SUMS` over its extracted members. The player links the system
SDL2 runtime and bundles no SDL2; the libretro core needs only libc. The player
is a direct-load test player, not a retail Dreamcast emulator and not a
Dreamcast console frontend.

## Disc boot profile (experimental)

`dreamblast-disc-boot` boots a generated disc under the `dreamcast-hle-disc-boot` profile from a GDI
(`--disc PATH`) or from a plain ISO or raw image (`--iso PATH` or `--raw PATH`, each with a required decimal
`--base-lba N`), with an optional `--budget N`. It checks the boot sector and the ISO9660 root directory, loads
the boot file at 0x8C010000 and runs the guest once. A refusal prints one of 28 stable reason names and leaves
the machine unchanged. Only synthetic discs made by `tools/disc_image.py` are qualified; no retail disc is
expected to run. The standalone player refuses disc images; the libretro core boots only generated
synthetic discs to a host-drawn status frame. The hosted fast lane runs the
five disc suites right after the build. See "Disc boot (HLE) profile" in `docs/verification.md` for the
reason list, the order of checks, the declared difference from a direct load, the lifecycle results, what
boots, what is ignored, the 4,161,536-byte boot-file limit and the entry deviation. Native-host evidence is
stale after API revision 10 and hosted timings are pending.

A generated guest reads a second file through the GD-ROM vectors and reports a marker. The test
compares its serial trace and sector reads across two generated discs. See the
[GD-ROM call surface](docs/verification.md#gd-rom-call-surface).

## License

Apache License 2.0. See [LICENSE](LICENSE).
