# Original compiled-C guest

The three original source-built C guests are distinct: the 172-byte freestanding
integer tracer, the 216-byte interactive scene guest and the 1,552-byte
timer-paced guest. The 484-byte image used by the older native scene/audio lane
is a separate resource. These are bounded direct-load examples, not general
C/KallistiOS/ELF compatibility. They need no firmware, game, artwork, font,
sound asset or linked target runtime.

## Reproduce locally

The Core remains C17 with no new runtime dependency. Guest development uses
workspace-local GNU Binutils 2.47 and GCC 16.2.0 targeting `sh-elf`. The initial
bootstrap currently requires an Apple Silicon macOS host with existing Clang,
GNU Make, GMP, MPFR and MPC; its checked Homebrew prerequisite locations are
read-only. It does not install host packages. Other bootstrap hosts are not yet
qualified. GNU source archives remain ignored local build inputs, not vendored
or redistributed project assets.

```sh
# Explicit, substantial one-time prerequisite; never invoked by fast checks.
python3 -I tools/compiled_guest.py bootstrap --scratch build-phase9
# Current source/configuration and retained-build-product attestation.
python3 -I tools/compiled_guest.py attest-tools --scratch build-phase9
# Rebuild original guest using the already qualified local tools.
sh scripts/build-guest.sh --scratch build-phase9
```

Bootstrap is bounded to two make jobs, 12 GiB scratch and 5,400 cumulative
seconds including investigation/fixes. Its persisted first deadline cannot be
renewed by rerunning the command. It retains successful source/build stages
only when their identities match. A material failure or exhausted limit stops
the selected route; it does not authorize an assembly fallback, system install,
third-party compiler binary or another milestone. Keep terminal evidence.

The [lock](../tools/sh4-toolchain.json) records exact archive filenames,
official HTTPS metadata/checksums, target configuration and limits. Archive
identity is verified before bounded extraction. Host prerequisites, source tree
identities, stage commands, logs and terminal results are retained locally in
`build-phase9/bootstrap.json`. The build compiles only GCC's C compiler; it links
no libgcc, Newlib or KOS object into the guest.

## What the guest proves

The [original C source](../tests/fixtures/sh4/compiled.c) configures the existing
320×240 RGB565 observation, submits the supported single Maple GETCOND command,
branches on its active-low A response, and fills a 16×16 top-left rectangle.
Neutral is green (`0x07e0`); A-pressed is red (`0xf800`); the background remains
black. It writes a completion mailbox only after the C loops finish. Host code
never supplies the expected pixels. The fixed direct-load profile supplies
initial stack and zeroed RAM; this is not firmware or console reset.

The [linker script](../tests/fixtures/sh4/compiled.ld) places `_guest_entry` at
the existing entry address and asserts bounded image/BSS spans. ELF is retained
for audit; the bounded loader module now flattens the project guest. The runtime image is a
172-byte flat binary; the [reviewed fixture record](../tests/fixtures/sh4/compiled.json)
pins its source and binary identity, explicit local rights and independent
expectations. `guest.map`, `guest.dis`, section/symbol records and `manifest.json`
bind the actual compiler output, flags, executable identities (including cc1),
source/recipe hashes, entry/BSS and empty runtime-object inventory.

Before any tool executes, admission checks its hashes against the current
toolchain attestation. Attestation verifies active tools against retained
successful build products and freshly checks the retained source/configuration
identity and locked versions. Build checks tools again after compilation. The
first bootstrap report predates binary hashes: this is an honest current
attestation, not retrospective proof of which executable bytes ran then.

The actual compiler output required five scene-only integer forms: displacement
MOV.L store, PC-relative MOV.W, immediate TST, BT and BF/S. Their implementation
uses the [Renesas SH-4 Software Manual Rev. 6](https://www.renesas.com/en/document/mas/sh-4-software-manual)
and [independent original literal tests](../tests/test_compiled_cpu.c). Tests
cover sign extension, branch displacement/condition, split delayed execution,
slot refusal, stable faults and retained diagnostic-profile refusal. No general
ABI, FPU, exception, cache, timing or device claim follows from these additions.

## Bounded ELF32 loader

A separate bounded loader module under `loader/` turns an untrusted ELF32 project
image into one contiguous flat image or one stable refusal, written only after
every check passes. The loader holds 333 lines in the loader tree against a stop of 350,
a warning at 315, and a loader API revision of 1. Its counted total is
recorded beside the Core total and is never subtracted from it.

### Direct-load ELF boot profile

The `dreamcast-direct-load-elf` profile boots a flattened image with PC equal to the ELF entry,
SR `0x400000F0`, VBR 0, FPSCR `0x00040000`, SP (GPR15) `0x8CFFFFFC`, every other GPR zero,
PR `0xFFFFFFF0` and T 0. The loader bounds the flattened span to the 128 KiB `image_max` and
`db_load` enforces the same 128 KiB capacity, inside a 16 MiB RAM at base `0x8C000000`; there
is no enforced `0x8C010000`-`0x8C030000` window. The only address region the Core refuses is
the loader-owned `[0x8C000000, 0x8C004000)`, for every segment and for a direct load. A
top-level `rts` stops as program return, and reset and a new load restore this same state.

Two boot fields deviate from the SH-4 reset value and are declared, not measured. FPSCR is
`0x00040000`, which selects round-to-nearest with the denormal mode bit DN=1, rather than the
round-to-zero used by the project's other profiles. PR carries `0xFFFFFFF0` as its program-exit sentinel, rather than a reset value. The remaining boot fields match the existing project declaration.

### Disposition

The flat-binary equality claim compares two loads of the same admitted `guest.bin`: the
flattened `guest.elf` is loaded under the ELF profile and the flat image is loaded with
`db_load` under the same profile, then the machine state and the loaded RAM span are compared.
It is not a comparison with the scene or program profile, whose status register rounding and
device map differ. The outside serial example keeps its tool-produced flat path in v0.8, so no
admitted measurement is re-qualified.

| Path | Disposition |
|---|---|
| Project guest | flattened by the bounded loader and loaded under the ELF profile |
| Outside serial example | keeps its `objcopy`-produced flat binary in v0.8; admitted evidence is not re-qualified |
| Flat-versus-ELF equality | both sides load the same admitted `guest.bin` under the ELF profile, never across profiles |

## SDK and failure evidence

The independent [consumer](../tests/consumer/compiled.c) uses installed public
headers/library only. It checks actual Maple response bytes, bounded guest
completion and every copied pixel against literals. The package journey runs
fresh neutral/A machines both before and after SDK relocation with the original
prefix hidden, and retains stale-metadata and foreign-linked-library controls.
The compiled positive observation completed within 1,280 retired instructions
for each input. Retired work is not Dreamcast cycles or frame time.

`verify-positive` and `verify-controls` reuse exact admitted output and retained
consumer executables; they never bootstrap tools. Admission rejects malformed,
oversized, ambiguous or stale metadata, wrong source/tool/artifact identities,
unsupported rights/runtime inventories and invalid bounds. Controls execute
wrong expected pixels and an unsupported instruction through the real consumer;
neither can satisfy a positive compiled-C claim. Required observations may not
be empty, missing, skipped or substituted with printed expected labels.

## Measurements and limits

The initial toolchain run took 1,940.11 seconds including extraction, monitor
fixes and resumed stages. Successful configure/build/install stages have their
own elapsed records; the total includes more than compilation. A retained final
scratch observation was 2,689,176,410 bytes. Periodic observations bound the
attempt, but this is not a proof of an instantaneous storage peak. Both available
process RSS measurement methods were sandbox-denied; RSS is unavailable, not
zero. Guest compilation and SDK checks are measured separately in local reports.

Measured delivery problems included an oversized executor handoff that produced
only a lock file and a scratch scanner that repeatedly rescanned a large source
tree, rejected an internal build symlink and raced with disappearing probe files.
Recovery split execution into bounded artifacts, retained successful stages and
tested actual temporary-file/descendant behavior. Do not repeat completed source
builds or add speculative caches/concurrency to hide these costs.

Source/guest/runtime rights are recorded separately. Original code and generated
test output are admitted for local use; project licensing and redistribution
remain owner decisions. Native foreground behavior, physical pixels, audibility,
hardware timing, KOS, firmware/disc boot and general software compatibility are
not qualified by this headless tracer. Existing audio is regression scope.

## GCC C torture integration lane

The local compiler lane reads the pinned GCC 16.2.0 source archive as data and
runs all 1,692 top-level `gcc.c-torture/execute` C sources at both `-Os` and
`-O0`. The exact source/include hashes, runner and tool identities, declared
compile options, and first-run outcomes are pinned in the
[outcome manifest](../tests/fixtures/sh4/gcc_torture_outcomes.json). The
[bounded driver](../tools/gcc_torture.py) and
[public-API runner](../tools/gcc_torture_run.c) do not invoke GCC's testsuite
machinery, fetch source, or retain upstream source and generated guest images
outside ignored scratch. The cross compiler uses the retained `sh-elf` GCC
16.2.0 and Binutils 2.47 toolchain from
[the toolchain lock](../tools/sh4-toolchain.json); project-written startup,
linker setup is in [`torture_start.S`](../tests/fixtures/sh4/torture_start.S)
and [`torture.ld`](../tests/fixtures/sh4/torture.ld); the narrow C stubs are in
[`torture_stubs.c`](../tests/fixtures/sh4/torture_stubs.c). No libgcc,
Newlib or KOS object is linked into a guest.

| Optimization | Attempted | Pass floor | Skipped | Failed |
|---|---:|---:|---:|---:|
| `-Os` | 1,692 | 1,265 | 348 | 79 |
| `-O0` | 1,692 | 1,224 | 372 | 96 |

A pass requires the declared program-return stop, exit tag and zero result.
Passing cases were repeated with a different guest-instruction chunk size and
had matching retired work and exposed state. The floors exclude five cases
whose repeat work exceeded the authorized run bound; four other `-O0` cases
reached the guest budget, and two named cases faulted on memory access. Their
outcomes stay visible and unqualified in the manifest. These counts show
compiler integration in this bounded environment; they do not establish
general GCC compatibility, libc/libgcc coverage, hardware accuracy or
performance.

With the retained archive and toolchain present, reproduce the lane after the
Release check as follows:

```sh
sh scripts/check.sh
cmake --build build --target db-gcc-torture-run --config Release
python3 -I tools/gcc_torture.py run \
  --archive build-phase9/archives/gcc-16.2.0.tar.xz \
  --toolchain build-phase9 --scratch build/gcc-torture \
  --runner build/db-gcc-torture-run --level both --jobs 8 \
  --manifest tests/fixtures/sh4/gcc_torture_outcomes.json \
  --record build/gcc-torture/final.json
python3 -I tools/gcc_torture.py check-record \
  --record build/gcc-torture/final.json \
  --manifest tests/fixtures/sh4/gcc_torture_outcomes.json
```

This program-level integration lane complements the separate
[per-instruction vector lane](verification.md#third-party-instruction-vectors).
That lane compares individual integer instructions with an admitted subset of
an emulator-generated corpus; neither lane is a Dreamcast hardware oracle.

## Continuing compiled interaction

A second [original C scene](../tests/fixtures/sh4/compiled_interactive.c) keeps
polling Maple and draws a 16×16 tile at (64,64). Neutral, A and release produce
green, red and green. Its separate [reviewed record](../tests/fixtures/sh4/compiled_interactive.json)
pins the 216-byte image; the original 172-byte tracer remains a separate test.
Both reuse the fixed linker and qualified tools above. No runtime is linked.

```sh
python3 -I tools/interactive_guest.py build --scratch build-phase10 --toolchain build-phase9 --timeout 60
python3 -I tools/interactive_guest.py verify-controls --scratch build-phase10 --toolchain build-phase9 --core-build build --timeout 60
sh scripts/check.sh
DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON
```

The existing Core build must be configured first. The explicit `--core-build`
refreshes the installed/relocated consumers; later verification can reuse those
executables only while their current Core/source identities still match. The
canonical check builds both consumers in the same fresh package journey and
retains each configuration's raw controls under its own `evidence` directory.
Missing guest prerequisites fail; checks never bootstrap the compiler implicitly.

The independent [SDK consumer](../tests/consumer/interactive.c) advances one
retired instruction at a time until the guest reports a newer completed poll
matching the requested input. A busy flag prevents observing a partial tile.
It checks every framebuffer pixel, including black outside the tile. An input
change deliberately made mid-iteration yields completed polls 1,3,4 at retired
workpoints 1,173/3,443/4,577. Each transition is capped at 16,384 retired
instructions. These counts describe deterministic work, not cycles or latency.
Reset matches the equivalent fresh machine's architectural trace; two machines
interleave independently. Refused loads preserve full RAM, architectural state
and framebuffer before the session continues. Refused output calls preserve
their promised output/metadata canaries. Wrong pixels and unsupported execution
fail through the real installed and relocated executables.

Ordinary compiler prologues additionally require scene-only `MOV.L Rm,@-Rn`
([Renesas manual](https://www.renesas.com/en/document/mas/sh-4-software-manual),
§9.56). Independent literal tests include storing the old register value when
source and address registers coincide, failed-store preservation and refusal in
the diagnostic profile. This adds one integer form; it does not qualify a
broader ABI, floating point, exceptions, devices or timing.

## Native compiled lane

The older 216-byte interactive native lane and 484-byte scene/audio lane were
not run against the final artifact and remain unqualified on it. Operating-
system delivery of Space/R to the app's own window was also not run and remains
unqualified. The required final background paced-native observation is a
separate lane below; it checks software-rendered output, not physical display
pixels, audible output or console timing.

The installed AppKit targets `dreamblast-interactive-host` and
`dreamblast-interactive-selftest` use that same admitted 216-byte image. They
are separate from the original 484-byte scene/audio targets. Build-time checks
compare the descriptor with actual bytes and both bundled copies; production
loading checks exact size and digest again. The production app uses its bundled
`guest.bin` by default.

```sh
python3 -I tools/check_interactive_host.py verify-positive --scratch build-phase10 --toolchain build-phase9 --timeout 60
python3 -I tools/check_interactive_host.py verify-controls --scratch build-phase10 --toolchain build-phase9 --timeout 60
```

The runner uses the current Release SDK from `build-phase9-core`. It needs a
macOS login session and local permission to use LaunchServices; a command
sandbox may deny this even when the bundle is valid. Direct executable startup
aborted during AppKit registration under the earlier Codex harness launch context;
from a normal login session it starts, and the paced lane below uses it. The retained
LaunchServices route binds startup/final reports to the actual application PID,
run and executable rather than treating the `open` launcher as the app. Its
launcher exit status and the app's declared test result are recorded separately.
A failed or unavailable required observation is never a pass.

Automation stays in the background by default. Production smoke, wrong-pixel
and missing-output checks show their own window without activating it. Real
keyboard cases briefly activate only the test's own window, with visible,
active, key-window and canvas-responder checks before queued Space/R events;
each child has a finite timeout. Announce these cases before running them on a
shared Mac. A timeout alone does not justify taking focus. No accessibility,
screen-capture or privacy-setting change is required.

The native oracle checks newer completed polls, literal tile corners/center and
adjacent black background through raw RGB565, the image provider and actual
production AppKit bitmap-cache drawing. Reset repeats the initial completed
poll and retired work. The suppressed-key control must retain a fresh neutral
guest response while the independent expectation demands pressed red; wrong
expectation changes no pixels; missing output must make stale pixels unreadable.
These are software drawing and input observations, not physical display pixels
or console timing. The guest has no PCM oracle; the older native/audio lane
remains a separate regression, and callback consumption does not prove audibility.


## Paced guest

A second original freestanding C17 guest shows interrupt-paced animation. The
[source](../tests/fixtures/sh4/compiled_paced.c) sets VBR to its own image start,
programs TMU0 (reload and count 0x100, divisor 4, underflow interrupt enabled at level 8)
and then only polls the Maple controller into a mailbox. Its `interrupt_handler` is a
leaf function: it sets a busy word, clears the underflow flag, draws one 16×16 tile of
a 16-tile row at y = 64 (green `0x07e0` when A is released, red `0xf800` when pressed),
stores the incremented tick count and clears busy last. Pixels therefore change only
inside the handler. A three-instruction trampoline sits at the image start plus 0x600
under [linker assertions](../tests/fixtures/sh4/compiled_paced.ld). The period is
16 × (0x100 + 1) = 4,112 retired instructions against a measured handler of 1,151 to
1,153 (the whole handler path; the reviewed record's `handler_max` of 1,145 is the longest run
of single steps with the busy word set, a smaller measure of the same handler), so one tick
completes before the next is due and the pair stays inside the 16,384-instruction wait window
every consumer and the native host use. The runtime
image is 1,552 bytes; the [reviewed record](../tests/fixtures/sh4/compiled_paced.json)
pins its source, binary and a measured work trace (a regression record, not an oracle).

```sh
python3 -I tools/paced_guest.py build --scratch build-phase14 --toolchain build-phase9 --timeout 60
python3 -I tools/paced_guest.py admit --scratch build-phase14 --toolchain build-phase9
```

The installed and relocated SDK consumers run the whole journey with their own tile
model: ticks while A is released, a press, a release, an input change inside one period,
the wrap that redraws tile 0 at tick 17, one full period single-stepped with every frame
compared, a reset that replays the initial trace, two-instance isolation and refused
loads. Every pixel of every compared frame is checked, and a source-revision proof shows
that every change happens while the busy word is set in the one period that is single-stepped
(tick 17 to tick 18); the other periods are checked through frame comparisons at completed ticks. Six controls fail with named
reasons, installed and relocated: wrong pixel (exit 77), unsupported instruction (75)
and no tick (74).

```sh
python3 -I tools/paced_guest.py verify-positive --scratch build-phase14 --toolchain build-phase9 --identity-file build-p14/identity-Release.txt --timeout 60
python3 -I tools/paced_guest.py verify-controls --scratch build-phase14 --toolchain build-phase9 --identity-file build-p14/identity-Release.txt --timeout 60
```

The canonical full-tier check binds the paced manifest and image digest, requires the
eight cases with the current Core identity, re-admits the guest unchanged after the run
and keeps a per-configuration copy of the evidence.

### Native paced lane

This background observation passed on the final artifact: the positive run, its
three controls and the read-only qualifier all succeeded on the exact frozen
builds. Its frame and image checks observe
software pixels only; they do not establish physical display output, sound or
hardware timing.

`dreamblast-paced-host` and `dreamblast-paced-selftest` compile the unmodified shared
host source with the strictly admitted image as their descriptor and recheck the bundled
bytes after every link. They are separate from the other native lanes, which are
untouched. The self-test runs in the background without a key window and without
activation: it sets background smoke, calls the host update once per step and checks each
completed tick through the raw frame, the image provider and the production cached-bitmap
draw. Keyboard input is delivered by calling the production canvas responder directly,
so no operating-system event is queued; a reset replays the initial trace. Three
controls fail with their own reasons: `WRONG_EXPECTED_PIXEL`, `MISSING_OUTPUT` and
`SUPPRESSED_INPUT`.

The qualification starts `dreamblast-paced-selftest` directly from its bundle and
records the exact running executable, PID and process group. It tests the AppKit
host and guest behavior; it does not qualify macOS LaunchServices delivery of
the app bundle.

```sh
python3 -I tools/check_paced_host.py verify-positive --build-dir build-p14 --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60
python3 -I tools/check_paced_host.py verify-controls --build-dir build-p14 --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60
```

The native animation rate follows the host's instruction budget per frame, not wall
time or audio: each update runs until the next completed tick, at most 16,384
instructions. The production app calls its update from a 60 Hz timer and so shows
one tick per callback; the self-test shows one tick per call.

Operating-system key delivery needs the app active with its window key, which takes
focus on a shared computer. That observation is therefore unavailable unless the owner
authorises one bounded foreground run (`verify-own-window --own-window authorised`);
unavailable evidence is recorded with its reason and never counts as passed.

### Qualification

```sh
python3 -I tools/qualify_paced.py --release build-p14 --sanitizer build-p14-san --scratch build-phase14 --toolchain build-phase9 --output build-phase14/qualification.json
```

The qualifier binds the Release and sanitizer checks (full tier, distinct build
identities, current artifacts, JUnit with nothing skipped), their paced evidence and the
native records, and refuses a portable, stale, mismatched or unavailable-as-passed input
with a named code (`tier_not_full`, `stale_check`, `configuration_mismatch`,
`identity_mismatch`, `missing_evidence` or `unavailable_counted`). It claims only what
passed and lists as unqualified hardware timing, Holly, ASIC and VBlank routing, KOS,
retail software, floating point, physical output, SH7091 equivalence, LaunchServices
delivery and hosted CI.

### Measured cost of one run

On 2026-11-25, on an Apple Silicon Mac with a one-minute load average of 9.5
(five and fifteen minutes: 8.2 and 8.8), so these are indicative local elapsed times
and nothing inside roughly twenty percent is a claim: the Release canonical check took
24.1 seconds (tests 22.9), the sanitizer check 34.1 seconds (tests 33.0), the native
build and SDK install 1.7 to 1.9 seconds, the background positive run 0.9 seconds, the
three native controls 1.1 seconds and the qualifier 0.22 seconds. The paced SDK controls
add 0.19 seconds to the Release check and the driver contract 2.0 seconds. These are not
a performance guarantee.

## Single-precision float guest

A fourth original compiled guest exercises the single-precision subset through the
installed and the relocated SDK consumers. Its [C source](../tests/fixtures/sh4/compiled_float.c)
and [reviewed fixture record](../tests/fixtures/sh4/compiled_float.json) pin an 804-byte
flat image.

**Build.** The guest is compiled with `-m4-single-only`, `-fno-math-errno`,
`-ffreestanding`, `-ffp-contract=off`, `-frounding-math` and the other flags of the earlier guests, and is
linked without libgcc. The freestanding profile has no libm and no library call: the linked image has no undefined
symbol, and no call, link-register save or sleep word is reachable.

**Status phases.** The guest sets the floating-point status register three times with an inline
register load whose value is a constant: round to nearest, then round toward zero, then round
to nearest again. Operands are read from volatile image data, so the compiler cannot fold a result.
The only float literals in the source are zero and one: FLDI0 and FLDI1 are shown by comparing
the loaded values with them. FSTS is written as inline assembly because the compiler never emits it.

**Sixteen forms.** The guest uses add, subtract, multiply, divide, the two compares, fused multiply-add,
FSTS, FLDS, integer to float, float to integer, negate, absolute value, square root and the two constant loads.
Each is proven present by a check on the linked image: every reachable instruction word is classified, and a missing
form is refused by name. The check also requires that the number of fused multiply-add words equals the number of fused
multiply-add calls in the source, so a contracted multiply and add cannot stand in for the fused form. The compare
results are accumulated through conditional branches because the scene profile decodes no flag-to-register move. The
Core also executes further single-precision forms (see the
[verification guide](verification.md#single-precision-float-state-and-vector-lane)) that this guest does not use.

**What it shows.** The guest computes 21 result words from operands read from image data and stores each as a
32-bit word in guest RAM: add, subtract and multiply under round to nearest; the same three under round toward zero, then
divide, square root, fused multiply-add, integer to float and an unfused multiply then add (the canary a contracting compiler
would fuse); the same five under round to nearest again; then float to integer, negate, absolute value, the compare word and
the bit round trip. It draws four 16 by 16 tiles whose colour is a 16-bit halfword of a stored result, so no conversion is
needed to see a result, and writes a completion word last. The public consumer reads results from guest RAM through the
public API unchanged for this consumer, which runs unchanged on revision 10, and compares each result bit pattern and every pixel of the 320 by 240 frame with literals
derived from an independent exact-rational model, not taken from the Core.

A pass is agreement with that model and the emulator-generated vector subset, not hardware accuracy; the [verification guide](verification.md#what-is-and-is-not-qualified) lists what stays unqualified.

**What the runs prove.** The installed and the relocated consumers each accept the exact image and report matching
results and tiles. Eight controls fail in each lane, each with its own exit code and reason:

| Control | What it runs | Exit | Reason |
|---|---|---|---|
| wrong-ulp | one expected word one unit off | 77 | semantic_mismatch |
| wrong-rounding | the toward-zero value expected where round to nearest is correct | 77 | semantic_mismatch |
| diagnostic-load | the admitted image loaded into the diagnostic profile | 76 | profile_refused |
| diagnostic-float | an eight-byte probe whose first word is a float form: it retires in the scene profile and stops in the diagnostic profile | 75 | unsupported_instruction |
| unsupported | a copy of the image whose first word is a refused form | 75 | unsupported_instruction |
| contract-fast | a copy compiled with `-ffp-contract=fast` | 77 | semantic_mismatch |
| nearest-only | a copy whose round-toward-zero status value is the nearest value | 77 | semantic_mismatch |
| phase-swapped | a copy with the two status values exchanged | 77 | semantic_mismatch |

Each mutant is built under the controls directory of the scratch workspace, never in the admitted image directory, and is
required to differ from the admitted image; the contraction mutant is also required to hold more fused multiply-add words.
Three determinism modes run on the public API in both lanes and compare the snapshot, the result region and the whole frame
with a baseline that itself equals the literals: split (183 splits of the retired-instruction budget, including one either
side of every status register load), reset (after a complete run and in the middle of a run) and two instances created at
different times and advanced in interleaved slices of 17 and 5 instructions. The counts are exact: 183 split
comparisons, 3 reset comparisons and 3 two-instance comparisons, and a report with one more or one fewer is refused. The
consumer requires exactly the guest's three status register loads (distinct and ascending), compares snapshots field by
field because structure padding is unspecified, and pins the retired count from reset to the completion word at 4,710 in
the consumer, the oracle and the report check. The printed lines are listed in the
[verification guide](verification.md#float-guest-controls).

**Limits.** These runs show agreement with the author-derived exact-rational model only. They are not hardware accuracy and
do not show float exception behaviour: cause and flag bits are never set by arithmetic (a known deviation), so the guest never
reads the status register back after arithmetic. The guest has no NaN, infinity, denormal or double-precision operand and no
FIPR, FTRV, FSCA, FSRRA, FCNVSD or FCNVDS form. The scene profile's unsupported-features text still names the FPU although
the profile executes these forms; that is a documented limit, not a claim. Redistribution of the image remains unselected.

**By-design stops.** Guests built with the default floating-point-switching code model
stop by design: with the status register's FPU-disable bit set a float instruction takes
the FPU-disable general exception (a guest without a handler at the vector base plus
H'100 then stops on the handler fetch). Double precision, FIPR, FTRV, FSCA, FSRRA,
FCNVSD, FCNVDS, float exception traps and enable bits are not supported and stop
explicitly.

## Video frame-count guest

A third original freestanding C17 guest runs in the video profile. The
[source](../tests/fixtures/sh4/compiled_video.c) programs the display control word, the declared display schedule, the
level-6 mask, the vector base and timer 0 (reload and counter all ones, no underflow interrupt, a divisor of 16), writes a
marker word straight after the timer start store and spins. Each level-6 interrupt, taken from the declared vertical
blank, runs a handler that reads the timer counter and the event code, stores both in a per-frame slot, clears the
status bit, draws an eight-tile binary bar of the new frame count (green for a set bit, red for a clear bit) and
publishes the count last. The image is 1,552 bytes, uses the same
[linker script](../tests/fixtures/sh4/compiled_video.ld) as the paced guest, and links no runtime object. The
[reviewed record](../tests/fixtures/sh4/compiled_video.json) pins the image digest, the oracle constants, the
straight-line instruction distances of the entry and the handler, and the digest of frame 3.

```sh
python3 -I tools/video_guest.py build --scratch build-phase23 --toolchain build-phase9 --timeout 60
python3 -I tools/video_guest.py admit --scratch build-phase23 --toolchain build-phase9
python3 -I tools/video_guest.py verify-positive --scratch build-phase23 --toolchain build-phase9 --core-build build-p23 --timeout 60
python3 -I tools/video_guest.py verify-controls --scratch build-phase23 --toolchain build-phase9 --identity-file build-p23/identity-Release.txt --timeout 60
```

**Three oracles, none read from the guest.** The public consumer compares every pixel of frame 3 with a C model of the bar
written in the consumer. A pure-Python frame model, built from the tile constants alone, produces the SHA-256 recorded in
the reviewed record, and `verify-positive` hashes the frame the consumer wrote in each lane against it. The third oracle
is a timer relation at exact instants. On fresh instances the consumer bisects the run budget at which the marker word and
each frame's timer slot are first written, subtracts the admitted straight-line distances to get the retired instant of the
start store and of each counter load, and requires each stored counter to equal the all-ones value less
floor((load instant - start instant) / divisor), with no tolerance. The divisor comes from the timer literal file through
the video literal file; the cross-check uses no frame constant. On this Core the three load instants are 1,652,476,
4,989,144 and 8,325,810 retired, successive differences 3,336,668 and 3,336,666 (an average of 3,336,667 per frame; the
entry follows its event by one or two spin-loop instructions), and the stored counters match exactly.

**Band.** The [literal file](../tests/fixtures/sh4/video_literals.json) also holds a band of retired instructions per
frame, 3,303,300 to 3,370,034. It is a window of one percent either side of the model frame length (858 by 525 pixel
clocks at the declared clock ratio, 3,336,667 retired), tagged a declared simplification and labelled community-nominal, not measured; the consumer requires each observed
difference inside it. It is a plausibility band for the declared model, not a statement about any real machine.

**Controls.** Five controls run in the installed and in the relocated lane, each with its own exit code and reason prefix,
both asserted. A passing control would stop the evidence.

| Control | What it runs | Exit | Reason |
|---|---|---|---|
| wrong-value | one expected pixel literal changed | 81 | semantic_mismatch |
| unsupported-profile | the same image under the scene profile; stops with a store fault at the first store of the entry that profile refuses, the level-6 mask register | 82 | guest_failure |
| no-tick | a copy whose named status word masks every interrupt, so no frame is counted | 83 | missing_output |
| wrong-band | a band scaled for a longer frame of 625 lines instead of 525, which excludes the observed differences | 84 | band_mismatch |
| wrong-divisor | the divisor 4 in place of the admitted 16, so the exact counter relation is refused | 85 | timer_mismatch |

The timer failure is exit 85 (timer_mismatch); a wrong divisor or a pinned distance changed by one instruction in the start side fails it. The
distances of the handler side are pinned by admission from the disassembly.

**Limits.** The guest agrees with the declared model, with community-grade sources that share a reverse-engineering
lineage, and with the Renesas manual; there is no hardware measurement, and the pass is coherence with the declared model,
not accuracy. Redistribution of the image remains unselected.

## Final local qualification and delivery cost

The final sequence and evidence semantics are in [verification](verification.md#compiled-milestone-qualification).
`tools/qualify_compiled.py` reuses the real admission, JUnit, SDK-control and native
validators without launching guest/native execution. Its portable required suite
uses independent complete fixtures and targeted corruptions; only actual fresh
executed records establish positive local qualification. Both exact macOS archive
hashes are retained; a strictly recognized BSD index-date-only install change is
permitted, while all other byte differences refuse. The compiled-native driver
encodes and digest-admits its old 484-byte companion resource from checked source,
removing dependence on a historical native report directory.

A measured metadata-order change rejects malformed second-component extraction
metadata before scanning either complete tool source tree. In the local retained
experiment this reduced rejection from 9.095 seconds to 0.003152 seconds. Valid
attestation still checks both full trees, retained products, installed tool bytes
and versions; actual source-content substitution still refuses. These are local
elapsed observations, not a performance guarantee or a compiler-bootstrap renewal.
Absent-output guest measurements mean only guest output is absent: the existing
qualified tools remain intact. Repeated builds prove pinned image repeatability,
not Dreamcast accuracy. Source/recipe/tool/image identities and individual build
costs stay in the generated local evidence. Full qualification remains local;
manual gated CI is unrun and does not provision these prerequisites. No runtime,
assets, publication or redistribution authority was added.
