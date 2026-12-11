# Feature Research — v0.9 Visible Result (PVR Test Card)

**Domain:** visible-result / hardware-test-card journeys in emulator projects
**Milestone:** v0.9 "Visible Result — PVR Test Card" (Phases 28–29), Dreamblast
**Researched:** 2026-12-10
**Confidence:** HIGH for the feature set and acceptance shape; MEDIUM for the
cross-project pattern transfer and the fill-duration estimate.

**Scope:** only the new visible-result capability. The existing CPU, scene,
interactive, vblank, float and ELF features are validated and out of research
scope. This file is upstream of GSD; it does not replace discuss/plan/execute.

**Tags:** `[S]` source fact read from this repo or a cited public source ·
`[O]` project observation/measurement · `[I]` inference/recommendation ·
`[U]` unknown · `[D]` owner decision.

**Bottom line:** a visible result is honest only when the thing the owner sees is
the same artifact the automated check proves, the expected frame comes from a
spec authored before the guest, and the claim table says what the window does
not prove. The card itself is cheap. The feature set that matters is the
identity + oracle + full-frame compare + negative controls + explicit non-claims,
not the pattern's decoration.

---

## 1. The honest visible-result contract

A visible-result journey in an emulator project has four separable parts. Most
projects that get this wrong collapse them into one ("I ran it and it looked
right"). Keep them separate. `[I]`

| Part | What it is | v0.9 form | Failure if collapsed |
|---|---|---|---|
| **What the owner sees** | A window at the current artifact showing guest-written pixels | Existing scene host (green tile), then the new test-card host (8 bars) | A stale build or a screenshot is mistaken for a current-artifact run |
| **What is independently checked** | An expectation not derived from the emulator | Frozen pattern spec + Python generator + full-frame byte compare | The check mirrors the implementation; a wrong frame passes |
| **What is recorded** | Identity, descriptor, digests, first mismatch, run identity, owner observation | Source/encoder/spec/oracle/binary digests; descriptor; expected/actual SHA-256; run ID; owner seen/not-seen | "It worked once" is unrepeatable and unauditable |
| **What is explicitly not claimed** | The boundary in public text | Claim table: four FB registers and raw VRAM only; no PVR/TA, textures, scan-out, VBlank, frame rate, hardware accuracy, BIOS/disc/KOS, game compatibility, audibility, physical pixels | A window with a pattern is read as PVR or game support |

`[O]` The repo already separates the first two: the owner-observed run is an
owner observation, while `tools/check_host.py` supplies the automated
observations (`window_visible`, exact RGB565 pixels, PCM callback consumption,
reset, synchronous close). `[S]` `docs/verification.md:375` says the native-host
evidence is stale after revision 8 and was deliberately not refreshed. The
milestone's first deliverable should therefore both show the owner and refresh
that record at the same artifact. `[I]`

`[I]` The single most important design rule: **the visible run is not the
proof.** The proof is the portable full-frame comparison; the window is a
corroborating observation. This is the same split the Game Boy test-ROM
ecosystem uses between a ROM's on-screen PASS/FAIL and a harness that checks the
actual result registers/memory, and the same split `av-test-roms` states when it
says it is about the video path, "not about emulation accuracy."

---

## 2. Feature Landscape

### Table Stakes

Features the owner and future contributors assume exist. Missing any one makes
the visible result feel like a demo rather than evidence.

| Feature | Why Expected | Complexity | Notes |
|---|---|---|---|
| Owner-visible window at the current artifact | The milestone is named "Visible Result"; a headless snapshot or a stale bundle is not it | LOW | Production scene host via `open` or direct executable; bounded 60–120 s; record the owner report separately |
| Exact guest-image identity | "What you saw is what was tested"; the host's main guest control | LOW | Exact size + SHA-256, regular file, no symlink, extra-byte rejection; new strict descriptor for the card; never relax to "any size/hash" |
| Deterministic known-answer pattern | A blank field or a decorative tile is not a test card; the oracle needs known values | LOW | 8 horizontal bars, 30 rows each, full 320-pixel width; declared RGB565 values |
| Frozen pattern spec authored before the guest | The oracle must not be derived from the guest or the emulator | LOW | JSON: geometry, palette, bar layout, sentinel, literal probes; digest pinned |
| Independent oracle generator | Self-consistency is not evidence | MEDIUM | Python stdlib only; reads only the spec; emits 153,600 bytes + descriptor; static scan of imports/file reads |
| Full-frame byte compare + descriptor assertion | One probe can pass while the frame is wrong; the descriptor proves stride/format/offset | LOW | Compare every byte; report first mismatch; hash is secondary identity only |
| Nonzero last-pixel sentinel | A truncated fill leaves a zero tail that can match a black expected region | LOW | `(319,239)=0x7E57`, written last; assert it |
| Named negative controls that can fail | A check that cannot fail is not evidence | MEDIUM | Wrong pixel, stride, byte order, truncated/blank expected, wrong `FB_ADDR`, wrong register tuple, guest fault, missing output, timeout, capture unavailable |
| Recorded evidence with exact identity | Repeatability and audit | LOW | Source/encoder/spec/oracle/binary digests; descriptor; expected/actual SHA-256; first mismatch; run ID; host observations; owner report |
| Explicit non-claims (claim table) | Four registers and raw VRAM invite a "PVR emulation" overread | LOW | One page in `docs/verification.md`: proved / not proved / evidence |
| Repeatable runbook | The next person must rebuild and launch from a clean tree | LOW | Extend the README host section; commands, expected sight, controls, stop, fallback, capture-unavailable |
| Additive boundary: no Core change, no regression | The existing interactive guest, digest and native evidence must stay valid | LOW | `src/`, `include/`, `loader/` untouched; API revision 8; Core 3,047/3,500; loader 333/350; existing `check_host.py` observations still pass |

### Differentiators

Features that separate a useful test card from a decorative demo. Each is cheap
in this slice; none requires Core work.

| Feature | Value Proposition | Complexity | Notes |
|---|---|---|---|
| 1-pixel true-edge border | Cropping, stride and geometry faults become visible; matches the test-card convention of drawing a border at the active raster's true edge | LOW | Write after the bars; the oracle defines border precedence over bar colour |
| Hand-written literal probe table | A second, manual source catches a generator bug; turns "independent" into a checkable property | LOW | A few `[x, y, rgb565]` triples asserted against the generator |
| Independence scan | Proves the oracle does not read the guest/Core/output and the guest does not embed the expected frame | LOW | Static scan of imports and file reads; scan the guest source for the expected digest/array |
| First-mismatch diagnostics | Failures explain themselves; hash-only hides the cause | LOW | Report `offset`, `x`, `y`, expected 16-bit, actual 16-bit |
| Descriptor assertion including `vram_offset` | Proves the copy follows `FB_ADDR`, not merely that bytes match | LOW | Assert `{320,240,640,rgb565le,153600,offset,valid}` |
| Enable-last register sequence | The host shows "No guest frame" until the card is complete; a half-filled frame is never presented | LOW | Write `FB_ADDR`, `FB_SIZE`, `FB_CFG_2`, then `FB_CFG_1` |
| Visible observation separated from automated proof | The owner's eyes are recorded as an observation, not promoted to a qualification claim | LOW | Owner report (seen / not seen, card appears, reset, close) is separate from the harness result |
| Portable word-listing guest | No SH-4 toolchain; runs in hosted CI; reviewable line by line | LOW | ~100–140 words; uses only scene rows; `MOV.W`/`MOV.L` stores, `DT`/`BF`, `BRA`/`NOP` |
| New strict-descriptor host target with its own title/default fixture | Identity isolation; the existing host, guest and evidence stay byte-identical | MEDIUM | Reuse `SceneHost.m` with new compile-time macros; new CMake target; no shared-code rewrite |
| Second `FB_ADDR` control run at `0x25800` | Proves the host/copy honours the register; a control, not a second demo mode | LOW | Optional; keep it out of the owner-facing default |
| Claim table with exact wording traps | Prevents "PVR emulation", "frame rate", "hardware-accurate" from entering public text | LOW | Include the "not proved" column and the evidence column |
| Provider-image PNG (one-off, labelled software-rendered) | A human-viewable artifact without claiming physical pixels | LOW | Optional; never the oracle; never committed without a privacy review |

### Anti-Features

Features that seem like natural "while we are here" additions but are wrong for
this milestone.

| Anti-Feature | Why Requested | Why Problematic | Alternative |
|---|---|---|---|
| PVR/TA rendering (polygons, tiles, textures, translucency, depth, fog) | The card is "PVR" and a triangle looks impressive | Only four FB registers and raw VRAM stores exist; rendering needs a pixel-exact renderer oracle and a Core change | Keep the card as raw VRAM + four registers; defer rendering to its own milestone |
| Scan-out, VBlank, frame rate, "60 fps", real-time | The host timer runs at 60 Hz | The copy is a memory snapshot; 60 Hz is presentation pacing; this would overclaim timing | Say "copied framebuffer snapshot, not a frame clock" |
| Hardware accuracy / cycle accuracy | A test card is associated with hardware test suites | Values are KOS/community software evidence; no hardware measurement | Declare the software-evidence grade |
| Input-driven card / Maple polling | The interactive guest already proves input; adding it feels like a fuller demo | Adds a second oracle dimension and a foreground-key question for no new visible claim | Keep the card static and silent; input stays in the existing interactive lane |
| Audio / PCM cue | The existing host has audio | The PCM path is already evidenced; audibility is unqualified; shared-Mac device use | Silent test-card target |
| Screenshot as a deliverable or oracle | "A picture proves it" | Capture may be unavailable; a PNG is a capture, not an independent expectation; privacy/rights | Provider-image PNG only as a labelled one-off; capture status/reason in evidence |
| Committed expected `.rgb565` frame or actual frame | Convenient golden file | A capture is not an oracle; it can bless a wrong frame | Regenerate the expected frame from the spec every run |
| Demo wrapper / second harness | "One command" feels polished | The existing `check_host.py` and README commands already prove the semantics; a wrapper is maintenance for no new claim | Runbook section; reuse the existing driver |
| Compiled-C guest "for symmetry" | Compiled guests exist for other milestones | Adds the local-toolchain tier, toolchain attestation and non-portable CI for a few hundred stores | Hand-written word listing |
| Cycling / multiple patterns, animated ticker, "countable motion" | Test cards usually animate | No frame clock; motion would be a false claim; each pattern adds oracle surface | Static card; defer motion until frame pacing exists |
| 640×480 RGB555 card on the scene host | More pixels looks better | The scene profile refuses the tuple; needs a video profile/host change | Stay 320×240 RGB565 |
| On-screen PASS/FAIL text, logos, Dreamcast/PowerVR marks | Test ROMs print PASS/FAIL | No font (would need original glyphs); trademark/rights risk; the oracle is external | Bars + sentinel; claim table in docs |
| Save states, disc/BIOS/KOS, VMU | General emulator features | Unrelated to the visible slice; separate identity and boot work | Defer |
| Relaxing host admission to "any size/hash" | Makes the new card easy to load | Destroys the host's main guest-identity control | New strict descriptor per target |
| Hash-only comparison | Fast and simple | Explains nothing on failure; can match a self-generated wrong frame | Byte compare with first-mismatch diagnostics; hash secondary |

---

## 3. Feature Dependencies

```
Pattern spec (frozen, authored first)
    ├──requires──> Test-card guest (word listing)
    ├──requires──> Independent Python oracle
    └──requires──> Literal probe table

Test-card guest
    ├──requires──> Encoder + admission manifest (source/encoder/digest/rights)
    └──requires──> Strict-descriptor host target

Oracle + db_copy_framebuffer
    └──requires──> Full-frame byte compare + descriptor assertion
                       └──requires──> Negative controls + mutants

Host target + compare
    └──requires──> Owner-visible run (window, pattern, reset, close)

Compare + host run
    └──requires──> Claim table + runbook
                       └──requires──> Closeout (inventory pin, debt, tag)
```

### Dependency notes

- **Spec before guest:** the oracle and the guest must be written to the same
  frozen spec; if the guest comes first, the oracle tends to mirror it. `[I]`
- **Guest before host target:** the target needs the exact binary size and
  SHA-256, so admission must land before the host descriptor is pinned. `[S]`
  `tools/macos/SceneHost.m:310-346` admits exactly one image by size and digest.
- **Compare before claim table:** every proved row must name the test that
  proves it; writing the claim table first invites aspiration. `[I]`
- **Owner run and automated run are siblings, not a chain:** the owner run uses
  the production app; the automated run uses the self-test/driver. Neither
  substitutes for the other. `[S]` `tools/check_host.py:30-52` and
  `tools/macos/host_selftest.m` separate the observations.
- **No dependency on a Core change:** the scene profile, the four registers and
  `db_copy_framebuffer` already implement the contract. `[S]`
  `src/dreamblast.c:476-500`; `[O]` the existing 172-byte two-page guest and
  484-byte interactive guest both exercise it.

---

## 4. Minimum Valuable Set (ranked)

What the owner will actually value, in dependency order. `[I]`

1. **Owner-observed run of the existing scene host at the current artifact.**
   This is the "visible" half and it closes the stale-evidence note. It is also
   the cheapest item: build, install, launch, record. Without it the milestone
   has no visible result.
2. **Original test-card guest + frozen pattern spec.** This is the new visible
   artifact. Without it the milestone only re-runs an already-evidenced guest.
3. **Independent oracle + full-frame byte compare + named negative controls.**
   This is what makes the card evidence rather than decoration. Without it the
   milestone is a screenshot with extra steps.
4. **Strict-descriptor host target that displays the card.** This is the
   "visible" of the new artifact. The existing host cannot load a new image
   without a descriptor/target change.
5. **Claim table.** Cheap, and the only thing that prevents the window from
   being read as PVR or game support.
6. **Runbook.** Cheap, and the only thing that makes the result repeatable.

**What can be cut without losing the point:**

- The 1-pixel border, literal probe table, independence scan and second
  `FB_ADDR` control run are the first cuts. The card still stands on bars +
  sentinel + oracle + compare + host display. (The probe table and scan are the
  cheapest way to defend "independent"; cut the border and second run first.)
- The runbook can be folded into the existing README host section rather than a
  new document; the claim table can be one small table in
  `docs/verification.md`.
- The 8-bar palette can shrink to 4 bars; the point is known values and a
  detectable tail, not eight colours. Eight is cheap and more legible, so keep
  it unless the fill cost matters.
- The provider-image PNG is optional and should not be a deliverable.

**What cannot be cut:**

- The owner-observed run (the milestone's name and goal).
- The independent oracle and the full-frame compare (otherwise it is a demo).
- The last-pixel sentinel (otherwise a truncated fill can pass).
- The claim table (otherwise the boundary is unstated).

**The one scope lever to settle in discuss:** reuse the existing 484-byte
interactive tile plus a documented register/VRAM trace instead of a new card.
`[D]` Recommend against: the tile is already evidenced, it is not a test card,
and `PROJECT.md` already says "original test-card guest."

---

## 5. Owner-visible behaviour contract

What the owner should expect, and what the runbook should say. `[S]` for the
existing host (read from source); `[I]` for the new target (not built yet).

### Existing scene host (the first deliverable)

| Aspect | Expected behaviour |
|---|---|
| Window | Title `Dreamblast — Interactive Scene`; content 672×592, resizable, minimum 512×472; canvas 640×480 (exactly 2× the 320×240 guest image) at offset (16,96) |
| Frame | Black 320×240 field with one 16×16 green tile (`0x07E0`) at guest (64,64), drawn 2× nearest-neighbour; roughly 32×32 points left of centre and above the middle |
| Pressed state | Hold Space → the tile turns red (`0xF800`) on the next completed Maple poll; release → green |
| Sound | While A is held, a quiet ~441 Hz square wave (about −24 dBFS); release → silence |
| Reset | R or the Reset button restarts the machine, replays 496 instructions and recreates audio |
| Close | Closing the window stops and synchronously disposes the audio queue, destroys the machine and exits cleanly |
| Timing | 60 Hz main-thread timer, at most 1101 retired instructions per update; this is host presentation pacing, not Dreamcast timing or frame rate |
| Not shown | No PVR/TA rendering, scan-out, VBlank, frame-rate proof, physical/Retina pixels, audibility proof, BIOS/disc/KOS or game content |

### Test-card host (the new deliverable)

| Aspect | Expected behaviour |
|---|---|
| Window | New title, e.g. `Dreamblast — PVR Test Card`; same 672×592 window and 640×480 canvas |
| Reveal | For roughly 2–4 s the status reads `No guest frame · Waiting for the first guest frame.` (because `FB_CFG_1` enable is written last), then the 8-bar card appears |
| Pattern | Eight horizontal bars, 30 rows each, full width, plus the last-pixel sentinel; static thereafter |
| Controls | R or Reset refills the card (another ~2–4 s); Space does nothing (no input path in this target) |
| Sound | Silent; no audio setup in the test-card target |
| Close | Clean synchronous teardown, same as the existing host |
| Timing | Fill duration is host pacing, not guest performance: 7 bars × 320 × 30 = 67,200 pixels; `MOV.W` ≈ 4.1 s, `MOV.L` ≈ 2.0 s at 1101 instructions per 60 Hz tick |
| Not shown | No animation, text, interactivity, PVR effects, boot sequence, frame rate, hardware timing or physical-pixel proof |

### Launch and failure behaviour

- **Preferred:** the owner runs `open "$PWD/build/macos-host/dreamblast-testcard-host.app"`
  from their own Terminal. Announce the focus-taking window first and bound it
  to 60–120 s.
- **Fallback:** launch the executable directly with a captured PID; stop only
  that PID. Do not pattern-kill.
- **Wrong image / stale identity:** a visible initialization error, not a blank
  window. The host admits only the exact size and digest.
- **Guest stop or fault:** the status line reports it; Reset remains available.
  A stopping guest is an error, not a frame.
- **Capture denied:** the run is unaffected; record `unavailable` with a reason
  and no pixels/hash. Never request Screen Recording on the owner's behalf.
- **What not to expect:** smooth motion, sound, text, input response, PVR
  effects, a Dreamcast boot screen, or a claim that the window is the physical
  display.

---

## 6. Falsifiable acceptance criteria

Each criterion names an observable, a producer and a failure mode. None is
"looks right." `[I]`

### A. Visible run

- **A1.** At FINAL REF, the production scene host builds from the
  installed/relocated SDK, launches, and reports `window_visible=1`; the
  existing observation set passes; the owner's seen/not-seen report is recorded
  separately. Failure: no window, stale identity, missing observation, or the
  owner report treated as a test.
- **A2.** The test-card target launches with its admitted image,
  `window_visible=1`, and the host's frame observation (a bounded provider
  digest or probe pixels) agrees with the same oracle. Failure: wrong image,
  blank canvas, host error.

### B. Frame

- **B1.** `db_copy_framebuffer` returns exactly
  `{width:320, height:240, stride_bytes:640, format:RGB565_LE, length_bytes:153600, vram_offset:0, valid:1}`.
  Failure: any field differs, or the call returns `DB_NO_OUTPUT`/`DB_UNSUPPORTED`.
- **B2.** All 153,600 bytes equal the oracle output; on failure the check reports
  `offset`, `x`, `y`, expected and actual; expected/actual SHA-256 are recorded
  as secondary identity. Failure: any byte differs without a diagnostic, or a
  hash-only comparison is accepted.

### C. Independence

- **C1.** The oracle is regenerated from the frozen spec every run; spec, oracle,
  guest source and binary digests are pinned. Failure: a stored expected frame,
  an unpinned digest, or an oracle that reads emulator output.
- **C2.** A static scan proves the oracle does not import/read the guest source,
  the Core or any emulator output, and the guest source does not contain the
  expected frame digest or byte array. Failure: scan missing or ignored.
- **C3.** Hand-written literal probes agree with the generator. Failure: any
  probe disagrees, which indicates a generator bug.

### D. Negative controls (each must fail with a named reason)

- **D1.** One wrong expected pixel → mismatch at that `x,y`.
- **D2.** Wrong stride (320 or 1280) → row/offset diagnostic.
- **D3.** Wrong byte order → first-pixel mismatch.
- **D4.** Truncated expected or truncated fill → refused short oracle, or the
  last-pixel sentinel fails.
- **D5.** Wrong `FB_ADDR` → descriptor `vram_offset` mismatch and different bytes.
- **D6.** Wrong `FB_CFG_1`, `FB_CFG_2` or `FB_SIZE` → `DB_UNSUPPORTED`/
  `DB_NO_OUTPUT` with output and machine state unchanged.
- **D7.** Guest fault or unsupported opcode → named stop code; no pass.
- **D8.** Missing output → `DB_NO_OUTPUT`; no pass.
- **D9.** Timeout or malformed native JSON → `timeout`/`harness-error`; no pass.
- **D10.** Capture denied → `unavailable` with a reason and no pixels/hash;
  never a pass.

### E. Boundary

- **E1.** No `src/`, `include/` or `loader/` diff; Core 3,047 lines (stop 3,500);
  loader 333 (stop 350); `DB_API_REVISION` 8.
- **E2.** The existing 484-byte interactive guest source, digest and native
  observations are unchanged.
- **E3.** The canonical check is green; the new suite is in the portable tier;
  the inventory count and ledger pin move in the same commit; the sanitizer
  addition is measured and the existing bound is kept only if it fits.
- **E4.** The claim table is present; public text contains no forbidden
  overclaim phrases (`PVR emulation`, `renders Dreamcast graphics`, `frame rate`,
  `hardware-accurate`, `cycle-accurate`).
- **E5.** Local tag `v0.9`; nothing pushed or published.

**Why this is falsifiable:** every criterion has a producer (`db_copy_framebuffer`,
the Python oracle, `check_host.py`, the host self-test, a static scan), a named
failure, and no escape hatch for "unavailable" or "skipped." A missing, skipped
or unavailable observation is never a pass. `[S]` the existing check already
refuses stale or missing evidence (`tools/check.py`, `tools/verification.py`).

---

## 7. Feature Prioritization Matrix

| Feature | User Value | Implementation Cost | Priority |
|---|---|---|---|
| Owner-observed existing host run | HIGH | LOW | P1 |
| Test-card guest + frozen spec | HIGH | LOW | P1 |
| Independent oracle + full-frame compare | HIGH | MEDIUM | P1 |
| Last-pixel sentinel | HIGH | LOW | P1 |
| Named negative controls | HIGH | MEDIUM | P1 |
| Strict-descriptor host target | HIGH | MEDIUM | P1 |
| Claim table | HIGH | LOW | P1 |
| Runbook | HIGH | LOW | P1 |
| No Core change / no regression proof | HIGH | LOW | P1 |
| 1-pixel true-edge border | MEDIUM | LOW | P2 |
| Literal probe table | MEDIUM | LOW | P2 |
| Independence scan | MEDIUM | LOW | P2 |
| First-mismatch diagnostics | MEDIUM | LOW | P2 |
| Descriptor `vram_offset` assertion | MEDIUM | LOW | P2 |
| Enable-last register sequence | MEDIUM | LOW | P2 |
| Separate visible/automated observation | MEDIUM | LOW | P2 |
| Second `FB_ADDR` control run | LOW | LOW | P3 |
| Provider-image PNG | LOW | LOW | P3 |

**Priority key:** P1 = must have for the milestone to mean anything; P2 = cheap
strengthening, add when possible; P3 = optional, do not let it expand scope.

---

## 8. Cross-project pattern analysis

How visible-result and test-card journeys work elsewhere, and what transfers to
a direct-load, four-register, no-Core-change slice. `[S]` for fetched sources;
`[S] (secondary survey)` for search-summarized sources not re-fetched.

| Pattern | Concrete example | Mechanism | What transfers | What does not |
|---|---|---|---|---|
| On-screen PASS/FAIL test ROM | Mooneye / blargg / c-sp Game Boy test ROMs `[S] (secondary survey)` | ROM runs a check, then either prints PASS/FAIL or loads Fibonacci values into registers (`B=3,C=5,D=8,E=13,H=21,L=34`) as a result protocol; harnesses read registers/memory/serial, some compare screenshots | Visible terminal state; a result protocol; expected-image discipline; the distinction between emulator-only and manual-only tests | No font; no serial/register protocol here; the oracle is external to the guest |
| Border-colour signalling | ZX Spectrum / CPC test ROMs `[I]` | Border colour encodes pass/fail without text | Cheap visible state; a border at the true edge is a strong geometry sentinel | No CPU-driven border in this profile; not the mechanism here |
| Human-read calibration card | 240p Test Suite `[S] (secondary survey)` | Colour bars, PLUGE, colour-bleed check, overscan; a human adjusts the display | Legible bars; true-edge border; the distinction between "signal path" and "emulation accuracy"; the habit of stating what the pattern cannot show | No display chain to calibrate; no scaling/filtering/blending in the host path |
| Countable motion | `av-test-roms` `testcard` `[S]` | Ticker advances one cell per frame, bar one pixel per frame, corner square inverts every frame; "a dropped or repeated frame is invisible in a static pattern" | The principle that a static card has limits; the true-edge border; explicit non-claims | No frame clock; motion would be a false claim. Defer until pacing exists |
| Hardware-vs-emulator differential | `fpgadc/dreamcast-tests` `[S]` | Same KOS program on a real Dreamcast and an emulator; region-exact framebuffer compare; `compare.py` writes `hardware \| emulator \| difference`; explicit partial-model claims | Region/byte-exact compare; diff artifact; explicit "bounds from outcomes, not a complete model"; register-level tests that bypass the driver | No hardware and no refsw reference renderer; cannot claim differential agreement |
| Golden-frame regression | RustyN64, CHIP-8, `luna` `[S] (secondary survey)` | Hash the raw framebuffer before encoding; compare to a committed hash; re-bless only with external justification; never auto-regenerate | Hash is secondary; manual re-bless; no auto-regeneration in CI; raw-frame comparison before encoding | A hash is not the oracle; a wrong frame can hash consistently. Compare bytes |
| Demo / benchmark | KOS `pvrmark`, `pvrmark_strips`, `pvrline`, `plasma` `[S] (secondary survey)` | Runs and looks plausible; measures throughput | Useful contrast: a demo has no known-answer expectation | Not a test card; no independent oracle |
| Own-window capture | This project's host self-test `[S]` | ScreenCaptureKit exact window + owning PID; digest + sampled pixels; denial is `unavailable` | Capture is corroboration, not proof; keep the bitmap discard and reason codes | Not an oracle; not physical pixels |

### What transfers to this slice

1. **A frozen spec authored before the guest** (golden-frame discipline).
2. **A nonzero last-pixel sentinel** (test-card design; catches truncation).
3. **A true-edge border** (240p/av-test-roms; catches geometry/stride).
4. **Region/byte-exact compare with first-mismatch diagnostics** (fpgadc).
5. **A claim table with a "not proved" column** (av-test-roms, fpgadc).
6. **Separate visible observation from automated proof** (Game Boy test-ROM
   ecosystems vs 240p human-read cards).
7. **No committed screenshot or capture as the oracle** (golden-frame practice).
8. **Exact image identity by size + digest** (this repo's host admission).

### What does not transfer

- **Countable motion / frame ticker:** no frame clock; would overclaim pacing.
- **Hardware-vs-emulator differential:** no hardware and no reference renderer.
- **On-screen PASS/FAIL text:** no font; the oracle is external; text would be
  decorative.
- **Cycling patterns:** each adds oracle surface without a new claim.
- **Display calibration (PLUGE, chroma subsampling):** the host path has no
  analogue signal chain to calibrate.

### The decorative-demo test

A useful test card answers "what would fail if this were wrong?" A decorative
demo answers "does it look plausible?" Concretely, this card is useful because:
a wrong pixel fails at a coordinate; a wrong stride fails with a row diagnostic;
a truncated fill fails at the sentinel; a wrong `FB_ADDR` fails at the
descriptor; a wrong register tuple is refused; a generator bug is caught by the
literal probes; and a self-generated frame cannot pass because the oracle never
reads the guest or the Core. `[I]`

---

## 9. Gaps and open questions for discuss-phase

- `[D]` Border, literal probes, independence scan and second `FB_ADDR` run: in or
  out? Recommendation: probes + scan in (they defend "independent"); border and
  second run optional.
- `[D]` Pattern: 8 bars vs 4 bars; `MOV.W` (~4.1 s fill) vs `MOV.L` (~2.0 s).
  Recommendation: 8 bars, `MOV.L` if the encoder can express it cleanly.
- `[D]` Guest size: exactly 484 bytes to reuse the existing length, or a new size
  with a new descriptor. Feature-wise irrelevant; a new descriptor is needed
  either way because the digest differs.
- `[D]` Host full-frame observation: add a host-only bounded provider read, or
  rely on probe pixels plus a provider digest? The portable full-frame compare is
  the proof; the host observation is corroboration. This is a host change, not a
  public-API change.
- `[D]` Where the claim table lives: `docs/verification.md` (recommended) or a
  new page.
- `[U]` Whether `open` reliably delivers a visible window on the current macOS
  build; the self-test's `window_visible` is the fallback evidence.
- `[U]` Whether Screen Recording is already authorized; denial must be recorded
  `unavailable`.
- `[U]` The exact fill duration on this host; the 2–4 s estimate is derived from
  the 1101-instructions-per-tick model and the store count, not measured.
- `[U]` Whether the owner wants a provider-image PNG; if yes, label it
  software-rendered and review it for personal data before any commit.

---

## 10. Sources

**Repo sources (read directly):**
`AGENTS.md`; `.planning/AUTONOMY.md`; `.planning/PROJECT.md`;
`.planning/ROADMAP.md`; `.planning/research/V09-PVR-TESTCARD.md`;
`V09-HOST-DEMO.md`; `V09-VISIBLE-VERIFICATION.md`; `V09-RIGHTS-SECURITY.md`;
`V09-SCOPE-DELIVERY.md`; `README.md`; `docs/verification.md`;
`tools/check_host.py`; `tools/macos/SceneHost.m`; `tools/macos/host_selftest.m`;
`tests/test_scene_framebuffer.c`; `tests/test_interactive_devices.c`;
`src/dreamblast.c`.

**External sources:**

- Mooneye Test Suite — <https://github.com/Gekkio/mooneye-test-suite>
  (test-ROM result protocol; secondary survey).
- c-sp Game Boy test ROMs — <https://github.com/c-sp/game-boy-test-roms>
  (screenshot/reference-image practice; secondary survey).
- c-sp blog, "Game Boy test ROMs" — <https://c-sp.blog/posts/game-boy-test-roms>
  (visual vs memory/serial result reporting; secondary survey).
- 240p Test Suite — <https://github.com/ArtemioUrbina/240pTestSuite>
  (colour bars, PLUGE, colour-bleed, overscan; secondary survey).
- `av-test-roms` — <https://github.com/stoatworks-labs/av-test-roms> and
  <https://github.com/stoatworks-labs/av-test-roms/blob/main/docs/DESIGN.md>
  (countable motion, true-edge border, explicit non-claims; fetched directly).
- `fpgadc/dreamcast-tests` — <https://github.com/fpgadc/dreamcast-tests>
  (hardware-vs-emulator framebuffer comparison, region-exact compare, explicit
  partial-model claims; fetched directly).
- KallistiOS examples index — <https://kos-docs.dreamcast.wiki>
  (`pvrmark`, `pvrline`, `plasma`; secondary survey).
- `ianmicheal/DREAMCAST-KOS-PVR-3D-EXAMPLES` —
  <https://github.com/ianmicheal/DREAMCAST-KOS-PVR-3D-EXAMPLES> (KOS PVR demos;
  secondary survey).
- `richstokes/dreamcast-homebrew` —
  <https://github.com/richstokes/dreamcast-homebrew> (KOS_Test benchmark suite;
  secondary survey).
- Golden-frame practice (RustyN64 testing strategy, CHIP-8 golden files, `luna`
  `--print-fbhash`) — secondary survey; no single canonical URL cited.

---

## Confidence

| Area | Confidence | Reason |
|---|---|---|
| Visible-result feature set | HIGH | Derived directly from the milestone goal and the four V09 lenses; every row maps to an existing seam or a named control |
| Table-stakes / anti-feature split | HIGH | The repo's own evidence contract, host admission and stale-evidence note make the boundary concrete |
| Cross-project pattern transfer | MEDIUM | Two repos fetched directly; the rest are search summaries; the transfer is an inference, not a measured result |
| Oracle independence design | MEDIUM | Project-authored spec + generator is independent of the C code but not of the project; literal probes are the main cross-check |
| Owner-visible behaviour | HIGH for the existing host (source-read); MEDIUM for the new target (not built) |
| Acceptance criteria | HIGH | Each names a producer and a failure mode; the existing check already refuses missing/stale evidence |
| Fill-duration estimate | MEDIUM | Derived from the 1101-instructions-per-tick model and store count; not measured on this host |

*Feature research for v0.9 Visible Result — PVR Test Card. Read-only upstream of
GSD; no source, test or planning-file changes were made beyond this research
file.*
