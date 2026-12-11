# v0.9 Visible Result — Verification and CI Lens

**Milestone (working name):** v0.9 "Visible Result — PVR Test Card"
**Scope of this file:** verification design, independent oracle, negative controls, evidence lanes,
CI integration, claim rows, anti-patterns. Upstream of GSD: no discuss/plan/execute work.
**Method:** read the current tree (AGENTS.md, AUTONOMY.md, PROJECT.md, LESSONS.md, RETROSPECTIVE.md,
the adoption plan, `scripts/check.sh`, `tools/check.py`, `tools/verification.py`, `tools/check_host.py`,
`tools/encode_scene_fixture.py`, `tools/macos/SceneHost.m/.h`, `docs/verification.md`,
`.github/workflows/`, `tests/required-suites.json`, the scene and host guard suites). No source changed.

Tags: `[S]` source fact observed in the tree · `[O]` project observation · `[I]` inference/recommendation ·
`[U]` unknown · `[D]` owner decision (none made in this file).

---

## 1. Verification contract

**The milestone statement the check must falsify.** An original, rights-admitted test-card guest, loaded
into the existing deterministic scene profile, writes a declared 320×240 RGB565 pattern into VRAM and sets
the four framebuffer registers; the Core copies exactly the declared 153,600 bytes from the declared VRAM
offset; an independent generator derives the same bytes from a frozen pattern spec; and the existing native
scene host draws that frame through its production draw path. `[I]`

**Existing facts the design must respect.**

- The scene profile is `dreamcast-direct-load-scene`, VRAM base `0xA5000000`, size 8 MiB, frame
  320×240, RGB565 little-endian, stride 640 bytes, 153,600 bytes. `[S]` (`include/dreamblast/dreamblast.h`)
- `db_copy_framebuffer` matches the exact tuple `FB_CFG_1=5`, `FB_CFG_2=9`, `FB_SIZE=0x0013bc9f`,
  and uses `FB_ADDR` as the VRAM offset (alignment and bounds checked). `[S]` (`src/dreamblast.c`)
- The existing scene test checks a background fill plus two sentinel pixels per page, not a full-frame
  independent pattern. `[S]` (`tests/test_scene_framebuffer.c`, `tests/fixtures/sh4/scene_framebuffer.json`)
- The non-interactive scene host hard-codes a **484-byte** fixture and enforces that exact length and
  digest; the interactive host is parameterized by `DB_INTERACTIVE_GUEST_BYTES`. `[S]` (`tools/macos/SceneHost.m`)
- The host runs 496 instructions at creation and 1101 per 60 Hz tick, then calls `db_copy_framebuffer`
  and draws through a CGImage RGB565 provider; the selftest reads single pixels via
  `DBSceneHostReadImageProviderPixel` and the AppKit bitmap cache via `renderCanvasBitmap`. `[S]`
- The canonical check validates tier inventory, exact JUnit names/counts, no skips, control-ledger lines,
  stage order and cost, source/artifact identity, and refuses stale or missing evidence. `[S]`
  (`tools/check.py`, `tools/verification.py`)
- Current inventory is **78 = 56 portable + 22 local-toolchain**; hosted CI runs the portable tier on
  `ubuntu-24.04` and excludes `vector_contract`; the native host lane is manual, default-false and gated. `[S]`

**Contract rules this milestone should adopt.** `[I]`

1. One canonical, fast, portable check proves the frame bytes; a separate optional native lane proves the
   host draw path. The native lane is never the only proof.
2. Every observation is a semantic comparison or an explicit `unavailable`/`guest-fault`/`timeout`/
   `harness-error` outcome. Missing, skipped, unavailable or stale evidence is never a pass.
3. The expected frame comes from a frozen spec and an independent generator, not from the guest, the
   Core, a stored capture or a hash of emulator output.
4. Each negative control and mutant has a named reason and a named exit/stop code, recorded in the
   control ledger.
5. The guest has a positive path that reaches a complete, fully populated frame; a truncated or blank
   frame must fail.

---

## 2. Independent oracle

**Proposal: a frozen pattern spec plus a small Python generator.** `[I]`

- `tests/fixtures/sh4/test_card_pattern.json` — the declared pattern spec: frame geometry, palette,
  tile/bar layout, sentinel coordinates and values, and a short `literal_probes` table of hand-written
  `[x, y, rgb565]` triples. Authored and frozen **before** the guest source.
- `tools/test_card_oracle.py` — standard library only, no imports of the guest source, the Core, or any
  emulator output. Reads the spec and emits exactly 153,600 bytes, row-major, two little-endian bytes per
  pixel. Also emits a descriptor `{width:320,height:240,stride_bytes:640,format:"rgb565le",bytes:153600}`.
- The guest is written to the same spec. The spec digest, generator digest, guest source digest and
  generated-binary digest are pinned independently.

**Concrete pattern "dreamblast-test-card-v1"** (choose one and freeze it; this is a workable default). `[I]`

| Region | Rule |
|---|---|
| Frame | 320×240, stride 640, RGB565 LE, 153,600 bytes |
| Border | 1-pixel white `0xFFFF` on all four edges |
| Top half (`y=1..119`) | 8 vertical bars, 40 px wide: `0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xF81F, 0xF800, 0x001F, 0x0000` |
| Bottom half (`y=120..238`) | 16×16-pixel checkerboard, alternating `0x0000` and `0xFFFF` |
| Corner sentinels | `(4,4)=0x1234`, `(315,4)=0xABCD`, `(4,235)=0x5A5A`, `(315,235)=0x3C3C` |
| Center sentinel | `(160,120)=0xDEAD` |
| Last-pixel sentinel | `(319,239)=0x7E57` (must be the last pixel the guest writes) |

The last-pixel sentinel is deliberate: a fill that stops early leaves the tail zero, and a pattern whose
tail is black would let a truncated frame pass. A nonzero sentinel at the final write makes truncation
detectable. `[I]`

**Comparison.** The check compares the descriptor exactly and then every byte. On mismatch it reports
`offset`, `x`, `y`, expected 16-bit and actual 16-bit; it does not stop at the first hash difference. The
full-frame SHA-256 of expected and actual is recorded as a secondary identity only. `[I]`

**Independence controls (what stops the oracle from mirroring the implementation).** `[I]`

1. The generator must not read `tests/test_card_guest.c`/the word array, the Core, or any emulator output;
   a static scan asserts its imports and file reads.
2. The guest source must not contain the expected frame digest or a copy of the expected byte array.
3. The spec's `literal_probes` are hand-written and asserted against the generator, so a generator bug is
   caught by a second, manual source.
4. The spec and generator digests are pinned in the admission manifest; changing either without a new pin
   fails provenance.
5. The check must not accept a stored `.rgb565` capture as the expected frame. The expected bytes are
   regenerated each run from the spec.

**Guest form.** Prefer an original **word-array guest of exactly 484 bytes** (242 SH-4 words) on the scene
profile: it reuses the existing host fixture length unchanged, needs no cross toolchain, and stays in the
portable tier. `[I]` A compiled-C variant is a discuss-phase alternative (local-toolchain tier); it is more
maintainable for a complex pattern but cannot run in hosted CI. `[U]`/`[D]`

---

## 3. Negative controls and mutants

**A. Comparator self-controls** (the oracle is mutated; the comparison must fail at the named coordinate). `[I]`

| Control | Mutation | Required outcome |
|---|---|---|
| `wrong_pixel` | change one expected pixel | fail at that `x,y` with expected/actual |
| `wrong_stride` | generate rows with 320 or 1280 bytes | fail with a row/offset diagnostic |
| `wrong_byte_order` | emit big-endian pixels | fail at the first pixel |
| `truncated_expected` | emit 153,344 bytes | refuse the short oracle, never pass |
| `blank_expected` | all zero | fail at the first nonzero pattern pixel |

**B. Guest/Core mutants** (each must be killed by the same check, with a named reason). `[I]`

| Mutant | Expected detection |
|---|---|
| one pixel value changed | full-frame mismatch at that coordinate |
| one bar/tile colour changed | mismatch across that region |
| row advance 320 instead of 640 | shifted rows, mismatch |
| `FB_ADDR` set to `0x40000` (or 4) | descriptor `vram_offset` differs and bytes differ |
| `FB_CFG_1`, `FB_CFG_2` or `FB_SIZE` wrong | `db_copy_framebuffer` returns `DB_UNSUPPORTED`/`DB_NO_OUTPUT`, not a frame |
| loop bound off by one | last row or last pixel sentinel fails |
| sentinel moved/removed | sentinel coordinate fails |
| guest stops before fill | tail is zero, last-pixel sentinel fails |
| store to the wrong VRAM base | frame bytes differ or store fault |

**C. Harness/evidence controls** (must be refused, never counted as pass). `[I]`

| Control | Required classification |
|---|---|
| guest never sets framebuffer registers | `missing-output` / `DB_NO_OUTPUT` |
| guest executes an unsupported opcode | `guest-fault` with the stop code |
| guest exceeds its budget mid-fill | `truncated-frame` (or budget stop plus frame mismatch), never pass |
| bounded child times out | `timeout` |
| malformed native JSON / wrong build identity | `harness-error` |
| capture unavailable (ScreenCaptureKit denied) | `unavailable` with a reason and no pixels/hash |
| duplicate observation / deleted stage | report validator refuses |
| hash-only comparison with no byte compare | guard test refuses the check |
| native lane only, headless suite absent | canonical inventory refuses |

**D. Tooling mutants** (portable guard suite, modelled on `tests/test_scene_qualification.py`). `[S]`/`[I]`
A portable suite should mutate synthetic report records and assert refusal: remove the frame-compare stage,
turn `unavailable` into `executed_pass`, replace the byte compare with a hash-only compare, point the oracle
at the guest source, and delete the portable suite from the inventory. Each must fail with a named reason.

---

## 4. Evidence and lanes

| Evidence | Producer | Lane | Where | Retention |
|---|---|---|---|---|
| Full-frame comparison result, first mismatch, expected/actual SHA-256 | `test_card_contract` | Canonical portable, recurring | JUnit `system-out` + control line | Pass: digests and counts only. Fail: bounded actual frame in build evidence |
| Descriptor fields (`width/height/stride/format/bytes/vram_offset/valid`) | `test_card_contract` | Canonical portable | JUnit output | Per run |
| Spec/generator/guest/binary digests and independence scans | `test_card_provenance` | Canonical portable | JUnit output + admission manifest | Per run |
| Negative-control and mutant results | `test_card_contract` | Canonical portable | Control ledger exact lines | Per run |
| Stage/suite seconds, identity, artifacts | `tools/check.py` | Canonical | `build/evidence/check.json` | Per run |
| Native provider/AppKit pixels, full-frame provider digest, workpoint, PID, bundle identity | `tools/check_test_card_host.py` (new) or `check_host.py` extension | One-off qualification, background-only, macOS | `build/.../runs/<id>/native-result.json` + scene record | Milestone qualification |
| Optional PNG of the provider image | Native lane | One-off | Evidence folder | One-off; labelled software-rendered |
| Physical screenshot | Optional capture | One-off | Evidence folder or `unavailable` | One-off; never a pass if unavailable |

**Canonical vs one-off.** The portable suites are recurring and must stay fast (target well under the 20 s
suite timeout): a ~150k–300k-instruction headless fill and a 153,600-byte compare are sub-second. The native
lane is the slow part (the host advances 1101 instructions per 60 Hz tick, so a full fill is seconds of wall
time) and must not enter the canonical check. `[I]`

**Do not store** a committed expected `.rgb565` capture, a committed actual frame, or a committed PNG as the
oracle. Those are captures, not independent expectations. `[I]`

**Host read seam.** `DBSceneHostReadImageProviderPixel` reads one pixel. A full-frame host compare needs a
host-only bounded read (e.g., copy the CGImage provider bytes into caller storage) or a set of probe pixels
plus a provider digest. This is a host change, not a Core/public-API change. `[I]`/`[U]`

---

## 5. CI integration

**Tier split.** The test-card suites are portable if the guest is a word-array fixture: C17 + Python stdlib,
no cross toolchain, no retained compiler. Add them to `tests/required-suites.json` `required` and `portable`.
The inventory becomes 79 = 57 + 22 for one suite, or 80 = 58 + 22 for the provenance+contract pair. `[I]`

**Files that move with the count (one commit):** `tests/required-suites.json`, the inventory sentence in
`docs/verification.md` and `README.md`, the tier-contract counts, and a new `LEDGER_PINS` element in
`tools/verification.py` with the required control lines. The evidence contract scans public text for the
inventory sentence and forbids requirement IDs, `.planning` paths and frame-rate figures in public files;
the new docs must follow that style. `[S]`

**Hosted CI.** The portable tier runs on `ubuntu-24.04` (gcc Release and clang sanitizers). A pure portable
test-card suite will run there; that is a real Linux portable result, not native arm64 Linux and not the
native host. `vector_contract` stays excluded for its retained-history/corpus dependency. `[S]`/`[I]`

**Native lane.** AppKit/CoreGraphics is macOS-only. The native test-card lane stays manual, default-false,
gated behind the existing `run_native_host` / `DREAMBLAST_NATIVE_CI_ENABLED` pattern, background-only, and is
not part of the 78/79/80-suite canonical check. `[S]`/`[I]`

**Honest Linux story.** On Linux the portable test-card suite can prove the Core's frame bytes and the
independent oracle. It cannot prove the AppKit draw path, provider pixels, physical pixels or the window.
If the test card is a compiled-C guest, it becomes local-toolchain and hosted CI cannot run it; then the
Linux story is "portable tier only, no test-card frame". `[I]`

**Check speed.** Keep the canonical suite headless. Do not launch the host from the canonical check. Record
the native lane separately with its own bound and background wait. `[I]`

---

## 6. Claim table rows

Proposed rows for `docs/verification.md` (public text; no requirement IDs, no `.planning` paths, no frame-rate
figures). `[I]`

| Claim | Status | Evidence | Limits |
|---|---|---|---|
| An original test-card guest writes a declared 320×240 RGB565 pattern into the scene profile's VRAM and sets `FB_CFG_1`, `FB_CFG_2`, `FB_ADDR` and `FB_SIZE` to the declared tuple. | Proved (portable) | `test_card_contract`; `test_card_provenance` | Declared direct-load guest, not retail software, not a PVR/TA pipeline. |
| The Core copies exactly the declared 153,600-byte frame from the declared VRAM offset with stride 640, RGB565 little-endian, and the declared source revision. | Proved (portable) | descriptor check plus full-frame compare | The scene profile's declared snapshot, not a timed frame, VBlank or display clock. |
| The expected bytes are derived by an independent generator from a frozen pattern spec, not from the guest, the Core or a stored capture. | Proved (portable) | provenance/independence controls; spec and generator digests; hand-written literal probes | The spec and generator are project-authored; no third-party or hardware oracle. |
| Wrong pixel, wrong stride, wrong `FB_ADDR`, truncated frame, missing frame, guest fault and unavailable capture are rejected with named reasons. | Proved (portable + native) | negative controls and guest mutant lane | These are harness and guest controls, not hardware faults. |
| The existing native scene host draws the guest frame through its production draw path and its provider/bitmap pixels agree with the same oracle, when the native lane is run on macOS. | Proved at the recorded qualification | native lane `native-result.json` and scene record | Software-rendered window pixels; macOS only; one-off; not physical screen output. |
| A screenshot, if captured, shows the host's own window at that instant. | Recorded only if captured | optional capture record | A denied capture is `unavailable`, never a pass; a screenshot is not physical-pixel proof. |
| Physical display output, frame rate, VBlank timing, PVR/TA rasterization, hardware accuracy, game compatibility, BIOS/disc/KOS, audibility. | Not proved | — | Out of scope for this milestone. |

Also add a short "what this does not show" paragraph: the test card writes VRAM directly; it does not exercise
PVR/TA rendering, textures, depth, clipping, scan-out timing or a real Dreamcast display. `[I]`

---

## 7. Anti-patterns

| Trap | Why it is wrong | Guard |
|---|---|---|
| Fixture mirrors the implementation | A pattern generated by the same routine, or a capture of emulator output, proves only self-consistency | Frozen spec authored first; independent generator; hand-written literal probes; static scan that the generator does not read the guest/Core/output |
| Deleted stage still prints PASS | A check that stops running the compare but keeps a PASS line is a false green | Report validator checks the exact stage/observation set; a guard test removes the stage and asserts refusal; control ledger requires the exact compare line |
| Capture check passes when unavailable | Denied ScreenCaptureKit becomes a pass | `unavailable` is a distinct outcome with a reason and no pixels/hash; validator refuses `executed_pass` without pixels; guard test flips the outcome |
| Hash-only proof | A hash can match a wrong or self-generated frame; it explains nothing on failure | Compare every byte; report first mismatch coordinate/value; hash is secondary identity only; guard test replaces the compare with a hash-only compare and asserts refusal |
| Test only proves the host path | The native window can draw while the Core frame is wrong | Portable headless suite proves the Core frame; the native lane is additional; canonical inventory refuses a native-only evidence set |
| Truncated fill passes because the tail is black | A short fill leaves zeros that match a black expected region | Nonzero last-pixel sentinel; fill-bound mutant; budget-stop control |
| Wrong `FB_ADDR` passes because the oracle is shifted too | The descriptor still looks valid | Oracle is fixed to the declared offset; assert `vram_offset`; guest mutant |
| Missing/skipped evidence counted as pass | The existing check explicitly refuses skips | Reuse `validate_junit`, tier evidence and control-ledger rules; no new "optional" bypass |
| Native lane treated as canonical | It is slow, macOS-only and gated | Keep it out of the 78/79/80-suite check; record it as one-off qualification |
| Screenshot treated as physical pixels | It is the host's own window, not the display | Label it software-rendered; provider/bitmap pixels are the host proof; physical output stays unqualified |

---

## 8. Open questions for discuss-phase

1. **Guest form.** Word-array 484-byte guest (portable, reuses the existing host length) or original compiled-C
   guest (local-toolchain, maintainable, not hosted CI)? Recommendation: word-array primary; compiled C only
   if the pattern needs more logic. `[I]`/`[D]`
2. **Pattern.** Freeze the exact spec (bars/checkerboard/border/sentinels, last-pixel sentinel). Confirm the
   spec is authored before the guest and its digest is pinned. `[D]`
3. **Host reuse.** Use the existing scene host with a `--fixture` override (fixture must be exactly 484 bytes),
   or parameterize the host guest length? Recommendation: keep 484 bytes and reuse. `[I]`/`[D]`
4. **Native lane scope.** Is the native host lane in v0.9 (visible result, one-off background qualification)
   or deferred? Recommendation: in scope, not canonical. `[D]`
5. **Full-frame host read.** Add a host-only bounded provider read (or a probe set + provider digest)? This is a
   host change, not a public-API change. `[I]`/`[D]`
6. **Workpoint and pacing.** The host advances 1101 instructions per 60 Hz tick; a full fill is seconds. Decide
   the declared workpoint, smoke duration and whether to add a bounded "run until workpoint" mode. `[D]`
7. **Suite count.** One combined `test_card_contract` (79 = 57 + 22) or provenance+contract pair
   (80 = 58 + 22)? Recommendation: follow the scene pattern (pair) if the provenance checks are substantial. `[I]`/`[D]`
8. **Screenshot.** Is a human-viewable PNG required, and from the provider image (software-rendered) or a
   screen capture (may be unavailable)? Recommendation: provider-image PNG as a one-off, labelled. `[D]`
9. **Default fixture.** Keep the existing 484-byte scene guest as the host default and add the test card as an
   additional admitted fixture? Recommendation: yes; replacing the default would stale the existing scene evidence. `[I]`/`[D]`
10. **API revision.** No Core change means no public API revision bump. Confirm that a host-only observation
    addition is not a public-API change. `[I]`/`[D]`
11. **Rights.** The test-card source, pattern spec and generated binary are original; local use authorized,
    redistribution pending the owner decision (same as the scene fixture). Confirm. `[D]`
12. **Linux result.** Will the milestone record a fresh Linux portable run including the new suite? If the
    guest is compiled C, record that the test-card frame is not covered on Linux. `[D]`

---

## Confidence

| Area | Confidence | Reason |
|---|---|---|
| Scene profile/frame contract | HIGH | Read from the public header and Core source; existing tests and fixtures agree |
| Host draw and pixel-read path | HIGH | Read from `SceneHost.m/.h` and `check_host.py`; existing selftest evidence |
| Oracle independence design | MEDIUM | A project-authored spec + generator is independent of the C code but not of the project; literal probes are the main cross-check |
| CI/tier integration | HIGH | Read from `required-suites.json`, `check.py`, workflows and the evidence contract |
| Claim rows | MEDIUM | Wording is a proposal; discuss-phase must freeze it against the actual evidence |
| Native-lane pacing/workpoint | MEDIUM | The 1101-per-tick model is read from the host; the actual fill duration depends on the final guest |
