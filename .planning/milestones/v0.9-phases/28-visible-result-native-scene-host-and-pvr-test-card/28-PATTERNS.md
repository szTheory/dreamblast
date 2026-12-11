# Phase 28: Visible Result: Native Scene Host and PVR Test Card - Pattern Map

**Mapped:** 2026-12-10
**Files analyzed:** 19 (12 new, 7 modified)
**Analogs found:** 17 / 19 (2 partial: the spec-driven frame oracle and the full-frame provider copy)

All analog paths below were checked with `git ls-files -- <path>` and are tracked source, not install/runtime mirrors.

## File Classification

| New/Modified File | Role | Data Flow | Closest Analog | Match Quality |
|-------------------|------|-----------|----------------|---------------|
| `tests/test_pvr_test_card.c` (new) | test (C harness + guest word listing) | batch / transform | `tests/test_scene_framebuffer.c` | exact |
| `tests/test_pvr_test_card_fixture.py` (new) | test (admission/provenance) | batch / transform | `tests/test_scene_fixture.py` | exact |
| `tests/test_pvr_test_card_contract.py` (new) | test (portable behavior + negatives) | batch | `tests/test_scene_fixture.py` (execution half) + `tests/test_scene_framebuffer.c` | role-match |
| `tests/fixtures/sh4/test_card_pattern.json` (new) | config (frozen pattern spec) | data | `tests/fixtures/sh4/outside_video_glyphs.json` + `scene_framebuffer.json` `expectation` block | partial |
| `tests/fixtures/sh4/pvr_test_card.json` (new) | config (admission manifest) | data | `tests/fixtures/sh4/scene_framebuffer.json` | exact |
| `tools/encode_pvr_test_card.py` (new) | utility (encoder) | file-I/O / transform | `tools/encode_scene_fixture.py` | exact |
| `tools/test_card_oracle.py` (new) | utility (oracle generator) | file-I/O / transform | `tools/encode_scene_fixture.py` (CLI + bounded write only) | partial |
| `tools/check_test_card_host.py` (new) | utility (native driver) | event-driven / file-I/O | `tools/check_interactive_host.py` | exact |
| `tools/macos/testcard_selftest.m` (new) | test (native selftest) | event-driven | `tools/macos/interactive_selftest.m` | exact |
| `tools/macos/SceneHost.m` (modified) | component (host) | event-driven | itself — `DB_INTERACTIVE_HOST` branches | exact (self) |
| `tools/macos/SceneHost.h` (modified) | API/header | n/a | itself — observation structs + provider read | exact (self) |
| `tools/macos/CMakeLists.txt` (modified) | config (build) | n/a | itself — interactive descriptor trio block | exact (self) |
| `CMakeLists.txt` (modified) | config (build/test registration) | n/a | itself — `add_test` / `set_tests_properties` blocks | exact (self) |
| `tests/required-suites.json` (modified) | config (inventory) | data | itself | exact (self) |
| `tests/required-controls.json` (modified) | config (control ledger) | data | itself — `tier_contract` line | exact (self) |
| `tools/verification.py` (modified) | utility (policy/ledger) | batch | itself — `LEDGER_PINS` | exact (self) |
| `tests/test_scene_qualification.py` (modified) | test (inventory contract) | batch | itself — hard-coded sets | exact (self) |
| `docs/verification.md` (modified) | docs | n/a | itself — lines 375, 574 | exact (self) |
| `README.md` (verify only; likely unchanged) | docs | n/a | itself | exact (self) |

Planning bookkeeping (no code pattern needed): `.planning/STATE.md`, `.planning/REQUIREMENTS.md`, `.planning/ROADMAP.md`, and the phase-local owner-observation record.

## Pattern Assignments

### `tests/test_pvr_test_card.c` (test, batch/transform)

**Analog:** `tests/test_scene_framebuffer.c`

**Header + assertion macro** (lines 1-12):
```c
#include "dreamblast/dreamblast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)
```

**Word-listing declaration and derivation comment** (lines 14-28) — the guest is a `static const uint16_t case_*[]` array of explicit `UINT16_C(0xNNNN)` words, with the workpoint and `source_revision` arithmetic written in the comment and re-asserted independently below:
```c
/* Original source-built guest: 16-bit little-endian SH-4 words, followed by
 * byte-addressed 32-bit literals (low word first). ... The first framebuffer
 * boundary is exactly 614433 retired instructions; ... */
static const uint16_t case_two_page_guest_words[] = {
    UINT16_C(0xd016), UINT16_C(0xd117), ...
};
```

**Encoding words to bytes** (lines 61-70) — reuse verbatim for the new card:
```c
static int guest_to_bytes(const uint16_t *words, size_t count, uint8_t *bytes,
                          size_t capacity, size_t *length) {
    if (count > capacity / 2U || count > SIZE_MAX / 2U) return 0;
    for (size_t i = 0U; i < count; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0x00ff));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    *length = count * 2U;
    return 1;
}
```

**Descriptor assertion** (lines 95-102) — the new harness adds `vram_offset` and the derived `source_revision` in this exact shape:
```c
static int check_descriptor(const db_framebuffer_snapshot *snapshot,
                            uint32_t offset, uint64_t revision, uint64_t retired) {
    return snapshot->width == DB_FRAME_WIDTH && snapshot->height == DB_FRAME_HEIGHT &&
        snapshot->stride_bytes == DB_FRAME_STRIDE_BYTES &&
        snapshot->format == DB_PIXEL_FORMAT_RGB565_LE && snapshot->valid == 1U &&
        snapshot->length_bytes == DB_FRAME_BYTES && snapshot->vram_offset == offset &&
        snapshot->source_revision == revision && snapshot->retired == retired;
}
```

**First-mismatch diagnostic** (lines 83-88) — keep the exact wording; the contract suite greps it:
```c
(void)snprintf(diagnostic, diagnostic_capacity,
    "pixel-mismatch offset=0x%08x row=%u column=%u expected=0x%04x actual=0x%04x",
    vram_offset, row, column, expected, actual);
```

**Independent guest-memory checks before consulting snapshots** (lines 676-693) — the card harness must read raw VRAM/PVR first, then copy:
```c
/* Independent guest-memory checks prove stores reached raw P2 VRAM before
 * snapshots are consulted; neither expected pixels nor pixels come from host drawing. */
CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE, samples, sizeof(samples)) == DB_OK && ...);
```

**Run + copy + repeat with zero budget** (lines 667-744) — the "one-shot card, then `db_run(machine, 0U)`" rule from RESEARCH Pitfall 8:
```c
CHECK(db_run(machine, CASE_PAGE0_WORK, &result) == DB_OK &&
    result.stop == DB_STOP_BUDGET && result.requested == CASE_PAGE0_WORK && ...);
...
CHECK(db_run(machine, 0U, &result) == DB_OK && result.retired == 0U && ...);
CHECK(db_copy_framebuffer(machine, repeated_frame, sizeof(repeated_frame),
    &repeated_snapshot) == DB_OK && ... memcmp(repeated_frame, frame1, DB_FRAME_BYTES) == 0);
```

**Negative-mode CLI parsing** (lines 821-839) — mirror for `--fixture`, `--wrong-expectation` and the new named control flags:
```c
for (int i = 1; i < argc; ++i) {
    if (strcmp(argv[i], "--fixture") == 0 && i + 1 < argc && fixture_path == NULL) {
        fixture_path = argv[++i];
    } else if (strcmp(argv[i], "--wrong-expectation") == 0 && wrong_expectation == 0) {
        wrong_expectation = 1;
    } else { ... return 2; }
}
```

**Bounded fixture read** (lines 800-819): `fopen`/`fread` into a `DB_SCENE_IMAGE_MAX`-sized buffer, reject oversize with `fixture-too-large`.

**Divergence from analog (required):** the card must compare every byte against the Python oracle, not against an in-C background/sentinel formula. Read the oracle file (or a raw dump) via `--fixture`, and keep `check_pixels` only as a fallback literal probe. Add `source_revision` assertion *before* the byte compare (RESEARCH Pitfall 1).

---

### `tests/test_pvr_test_card_fixture.py` (test, admission/provenance)

**Analog:** `tests/test_scene_fixture.py`

**Module preamble and pinned paths** (lines 1-21):
```python
"""Admit the exact original scene guest and execute its public snapshot journey."""
import copy, hashlib, io, json
from pathlib import Path
import re, runpy, subprocess, sys, tempfile
from unittest import mock

if not __debug__:
    raise RuntimeError('Assertions must be enabled')

root = Path(__file__).resolve().parent.parent
source_path = root / 'tests/test_scene_framebuffer.c'
encoder_path = root / 'tools/encode_scene_fixture.py'
manifest_path = root / 'tests/fixtures/sh4/scene_framebuffer.json'
REVIEWED_MANIFEST_SHA256 = '334d0fac...'
```

**Source case parser** (lines 24-38) — reuse the `UINT16_C(0xNNNN)` grammar and bounds:
```python
def source_cases(source_text):
    cases = {}
    pattern = r'static const uint16_t (case_[A-Za-z0-9_]+)\[\] = \{([^}]+)\};'
    for name, body in re.findall(pattern, source_text):
        tokens = [token.strip() for token in body.split(',')]
        words = []
        for token in tokens:
            match = re.fullmatch(r'UINT16_C\(0x([0-9a-fA-F]{4})\)', token)
            assert match is not None, 'malformed original word in ' + name
            words.append(int(match.group(1), 16))
        ...
    return cases
```

**Canonical manifest digest** (lines 41-43):
```python
def canonical_digest(record):
    encoded = json.dumps(record, sort_keys=True, separators=(',', ':')).encode()
    return hashlib.sha256(encoded).hexdigest()
```

**Admission body** (lines 46-130): assert `source.path/sha256/revision`, `encoder.path/sha256`, exact `recipe` dict, exact `rights` dict (per-item `local_use` / `redistribution`, `external_assets: none`), exact `profile` dict, per-case `size`/`sha256`, `binary` identity, exact `expectation` dict, then:
```python
assert canonical_digest(record) == REVIEWED_MANIFEST_SHA256, 'reviewed admission record changed'
```

**Negative mutation table** (lines 196-211) — mirror with card-specific labels:
```python
for label, mutate in (
    ('missing permission', lambda record: record['rights']['items'].pop()),
    ('source digest', lambda record: record['source'].__setitem__('sha256', '0' * 64)),
    ('case inventory', lambda record: record['cases'].pop()),
    ('independent expectation', lambda record: record['expectation']['frames'][0].__setitem__('sentinel', '0x7777')),
):
    changed = copy.deepcopy(manifest)
    mutate(changed)
    reject(changed, source_bytes, encoder_bytes, label)
```

**Strict JSON parsing** (lines 141-166) — bounded read, duplicate-key refusal, non-finite refusal:
```python
def read_bounded(path, maximum=1024 * 1024):
    with Path(path).open('rb') as stream:
        payload = stream.read(maximum + 1)
    if len(payload) > maximum:
        raise ValueError('Input exceeds the byte bound')
    return payload

def unique_pairs(pairs):
    record = {}
    for key, value in pairs:
        if key in record:
            raise ValueError('Duplicate manifest key: ' + key)
        record[key] = value
    return record

def bad_constant(value):
    raise ValueError('Non-finite manifest number: ' + value)
```

**Bounded-read probe** (lines 213-247): a `ReadProbe(io.BytesIO)` that asserts the reader requests exactly `MAX_SOURCE_BYTES + 1`, patched over `Path.open`; then the encoder CLI must exit 2 and write nothing.

**Independence guards (new; no direct analog):** add
- oracle source scan for guest/manifest/binary references (fragment-built patterns — see `tests/test_evidence_contract.py:41-48`),
- guest-source scan for any 64-hex digest literal,
- literal palette/sentinel probe agreement both ways,
- spec-freeze ancestry via the pattern in `tools/vectors.py:1398-1406`:
```python
def is_ancestor(older, newer):
    """Require pre-Core manual evidence commits to precede their implementation commits."""
    try:
        result = subprocess.run(['git', 'merge-base', '--is-ancestor', older, newer], cwd=ROOT,
                                stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, check=False)
    except OSError as error:
        raise VectorRefusal('breadth_git_unavailable: ' + type(error).__name__) from error
    if result.returncode != 0:
        raise VectorRefusal('breadth_manual_order: oracle commit does not precede Core commit')
```

**Pass line:** end with one `print('PASS: pvr_test_card_provenance; ...')` in the same style as line 324.

---

### `tests/test_pvr_test_card_contract.py` (test, batch)

**Analog:** `tests/test_scene_fixture.py` (execution half, lines 285-323) + `tests/test_scene_framebuffer.c` (diagnostics).

**Driver shape** (lines 285-322):
```python
with tempfile.TemporaryDirectory(prefix='dreamblast-scene-') as temporary:
    output = Path(temporary) / 'scene-framebuffer.bin'
    command = [sys.executable, '-I', str(encoder_path), '--source', 'tests/test_scene_framebuffer.c',
               '--case', manifest['binary']['case'], '--output', str(output)]
    generated = subprocess.run(command, cwd=root, capture_output=True, text=True, timeout=10)
    assert generated.returncode == 0, generated.stdout + generated.stderr
    ...
    executable = Path(sys.argv[1]).resolve()
    semantic = subprocess.run([str(executable), '--fixture', str(output)], cwd=root,
                              capture_output=True, text=True, timeout=20)
    assert semantic.returncode == 0, semantic.stdout + semantic.stderr
    wrong = subprocess.run([str(executable), '--fixture', str(output), '--wrong-expectation'], ...)
    assert 'pixel-mismatch offset=0x00000000 row=12 column=37 expected=0x7777 actual=0xbeef' in wrong.stderr
```

**Mutant construction** (lines 308-317): copy the encoded bytes, patch two bytes, assert the digest differs and the exact first-mismatch line appears.

**New for this suite (from RESEARCH "Named negative controls"):**
1. run `tools/test_card_oracle.py --spec ... --output <oracle>` and assert exactly 153,600 bytes;
2. pass the oracle to the C harness (`--fixture`) for a full-frame compare;
3. assert the descriptor tuple (`width=320`, `height=240`, `stride_bytes=640`, `format=DB_PIXEL_FORMAT_RGB565_LE`, `valid=1`, `length_bytes=153600`, `vram_offset=0`, `source_revision=<derived>`);
4. re-compare the raw dump to the oracle independently;
5. one-byte oracle mutant must report `pixel-mismatch offset=... row=... column=...`;
6. the seven guest/expectation mutants and their distinct reasons (`descriptor-stride-mismatch`, `descriptor-offset-mismatch`, `fill-truncated`, `register-tuple-refused`, `no-output`, `guest-fault`, `pixel-mismatch`) in the documented order: shape → stride → `vram_offset` → `source_revision` → bytes → `retired`.

---

### `tests/fixtures/sh4/test_card_pattern.json` (config, data)

**Analog:** `tests/fixtures/sh4/outside_video_glyphs.json` (data-only fixture with schema + rights + dimensions) and the `expectation` block of `tests/fixtures/sh4/scene_framebuffer.json`.

**Header shape** (`outside_video_glyphs.json:1-5`):
```json
{
  "schema": 1,
  "rights": "Original 12 by 24 bitmaps drawn for this project; not traced, copied or reconstructed from any console ROM font.",
  "width": 12,
  "height": 24,
```

**Expectation shape to mirror** (`scene_framebuffer.json:81-121`): `mode` (`width`/`height`/`stride_bytes`/`format`/`frame_bytes`), `pvr_registers` with addresses and hex values, `derivation` prose, and a `frames` list with `work`, `source_revision`, `vram_offset`, pixel words and byte offsets.

**New fields for the frozen spec (from CONTEXT "Card appearance"):** eight bar rows of 30 with palette words, `sentinel: {x: 319, y: 239, word: "0x7e57", written_last: true}`, `vram_offset: 0`, and the register tuple. Keep it strict JSON (no comments, no floats) because the oracle and admission suite both parse it with the strict parser.

---

### `tests/fixtures/sh4/pvr_test_card.json` (config, data)

**Analog:** `tests/fixtures/sh4/scene_framebuffer.json` — copy the top-level key order and types exactly: `schema`, `fixture_id`, `source` (path/sha256/revision), `encoder` (path/sha256/revision), `recipe` (encoding/runtime/command/cross_toolchain), `profile` (scene profile fields incl. `image_max: 65536`), `rights` (items + `external_assets`), `cases`, `binary`, `expectation`. The provenance suite compares the whole object against a pinned `canonical_digest`, so any extra key is a test failure.

Reference for the exact `profile` values (`scene_framebuffer.json:20-34`):
```json
"profile": {
  "id": "dreamcast-direct-load-scene",
  "ram_base": 2348810240, "ram_size": 16777216,
  "vram_base": 2768240640, "vram_size": 8388608,
  "image_max": 65536,
  "load": 2348875776, "entry": 2348875776, "stack": 2365587452,
  "prerequisites": ["direct load; no firmware or boot sequence", "initial PVR registers are zero"]
}
```

---

### `tools/encode_pvr_test_card.py` (utility, file-I/O/transform)

**Analog:** `tools/encode_scene_fixture.py` (78 lines; copy the structure almost verbatim).

**Constants + regexes** (lines 6-14):
```python
MAX_WORDS = 32768
MAX_SOURCE_BYTES = 1024 * 1024
SOURCE_PATH = 'tests/test_pvr_test_card.c'
KNOWN_CASES = {'case_pvr_test_card_words'}
ARRAY_HEAD = re.compile(r'static\s+const\s+uint16_t\s+(case_[A-Za-z0-9_]+)\s*\[\]\s*=')
ARRAY = re.compile(
    r'static\s+const\s+uint16_t\s+(case_[A-Za-z0-9_]+)\s*\[\]\s*=\s*\{([^}]*)\}\s*;',
    re.DOTALL)
WORD = re.compile(r'UINT16_C\(0x([0-9a-fA-F]{4})\)')
```

**Bounded read** (lines 17-22) and **`encode_source`** (lines 25-53): validates text/size, `case_` name grammar, declaration/array count parity, duplicate names, token grammar, 32,768-word bound, exact `KNOWN_CASES` set, and returns little-endian bytes.

**CLI** (lines 56-78): `argparse` with `--source`/`--case`/`--output`; `parser.error` on `options.source != SOURCE_PATH`; `output.parent.mkdir(parents=True, exist_ok=True)`; `output.write_bytes(payload)`; one-line `print`.

---

### `tools/test_card_oracle.py` (utility, file-I/O/transform) — PARTIAL ANALOG

**Analog:** `tools/encode_scene_fixture.py` for the CLI/bounded-read/write shape only. There is no in-tree spec-driven frame generator; the frame math comes from `28-RESEARCH.md` ("Card design") and the frozen spec.

Copy the outer shape:
```python
def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--spec', required=True)
    parser.add_argument('--output', required=True)
    options = parser.parse_args(arguments)
    ...
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(payload)
```

Constraints from RESEARCH: stdlib imports only (`argparse`, `json`, `hashlib`, `pathlib`, `struct`/`int.to_bytes`); open only the spec and output; read the spec with the same strict duplicate-key/non-finite parser used by the admission suite; emit exactly 153,600 bytes with 640-byte rows; the file must contain no reference to the guest source, guest binary or manifest.

---

### `tools/check_test_card_host.py` (utility, event-driven/file-I/O)

**Analog:** `tools/check_interactive_host.py`

**Module loading of shared helpers** (lines 23-74) — import, do not re-implement:
```python
ROOT = Path(__file__).resolve().parent.parent
_VERIFICATION = runpy.run_path(str(ROOT / "tools/verification.py"))
CORE_INPUTS = tuple(_VERIFICATION["core_source_paths"](ROOT))
API_REVISION = _VERIFICATION["header_api_revision"]()

def _load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    ...
common = _load_module("interactive_host_compiled_artifact", ROOT / "tools/compiled_artifact.py")
launch_services = _load_module("interactive_host_launch_services", ROOT / "tools/check_host.py")
```

**Report key inventories + named negative reasons** (lines 33-53) — the new driver declares its own `REPORT_KEYS`, `OBSERVATION_KEYS`, `PIXEL_SAMPLE_KEYS`, `NEGATIVE_REASONS` and validates `set(value) == REPORT_KEYS` strictly.

**Strict report validation entry point** (lines 164-193): reject unknown/missing keys, exact `schema`, `run_id`/`pid`/`mode` identity, `build_id`, `api_revision`, image/executable digests, declared exit code mapping, and — critically — `unavailable` is returned as a non-pass:
```python
if value["status"] == "unavailable":
    errors.extend(_validate_unavailable_preflight(value, mode))
    errors.append("unavailable native evidence cannot qualify the compiled host")
    return errors
```

**Build/admit/configure stage** (lines 400-470): hash `CORE_INPUTS` and `HOST_INPUTS`, build Core, install SDK, configure `tools/macos` with the descriptor trio, build only the needed targets, verify the bundled guest size + digest before and after.

**Bounded owned-process launch** (lines 473-573 and `_run_app_bundle` 576-628): `subprocess.Popen(..., start_new_session=True)`, `os.killpg`, output cap 262144, `owned_executable_observed` attribution, then `common.strict(native_report)`.

**Top-level report** (lines 725-795): `{"schema": 1, "run_id", "action", "status", "stages", "native_results", "durations_seconds", "limits"}` and a final `common.write(run_dir / "report.json", report)`.

**Reuse from `tools/check_host.py`** (do not copy): `read_json_object` (71-109), `sha256` (112-124), `manifest_digest` (683-695), `tree_files_manifest` (693), `run_launch_services` (279-369), `_validate_window_capture` (726-780), `_window_capture_observation` (783-791). Keep `EXPECTED_GUEST_SIZE`/`EXPECTED_GUEST_SHA256` in `check_host.py` untouched.

**Card-specific capture policy** (from CONTEXT): bounded full provider-frame read when available; otherwise probe pixels + provider digest with a recorded reason; `unavailable` with a reason is never a pass; no committed screenshot.

---

### `tools/macos/testcard_selftest.m` (test, event-driven)

**Analog:** `tools/macos/interactive_selftest.m`

**Class + report skeleton** (lines 10-25, 185-222): `@property` host/reportPath/runID/mode/observations/failures/exitCode/deadline/unavailable; `- (void)finish` writes `NSJSONSerialization` sorted keys atomically and sets the exit code.

**Handshake before host creation** (lines 392-400):
```objc
NSDictionary *handshake = @{@"status": @"running", @"run_id": runID, @"pid": @(getpid()),
    @"build_id": @EXPECTED_BUILD_ID, @"image_sha256": @DB_INTERACTIVE_GUEST_SHA256,
    @"executable_sha256": executablePath != nil ? db_file_sha256(executablePath) : @""};
```

**Focus observation + background smoke** (lines 44-61, 408-421):
```objc
(void)DBSceneHostGetFocusObservation(self.host, &focus);
const BOOL ownForeground = focus.window_visible != 0U && focus.window_can_be_key != 0U && ...
if (!ownForeground) { self.unavailable = YES; self.exitCode = 77; return NO; }
...
(void)DBSceneHostStart(host, NO, YES);
if ([mode isEqualToString:@"wrong-pixel"]) DBSceneHostSetBackgroundSmoke(host, YES);
```

**CLI grammar** (lines 359-391): `--report`, `--run-id` (32 lowercase hex), `--mode`; reject duplicates and unknown flags with exit 64.

**Pixel sampling** (lines 143-158): read both `DBSceneHostReadRawPixel` and `DBSceneHostReadImageProviderPixel`, record `raw_pixel`/`provider_pixel`/`expected_pixel`/availability.

**Card-specific:** probe the eight bar colours + the `(319,239)` sentinel; reset clears and replays the same card; do **not** require `callback_entries != 0` (RESEARCH Pitfall 9); use `DBSceneHostUpdate` once, not the 1101-per-tick interactive path.

---

### `tools/macos/SceneHost.m` (component, event-driven) — MODIFIED

**Analog:** its own `DB_INTERACTIVE_HOST` branches.

**Compile-time identity branch** (lines 16-29) — add a `DB_TESTCARD_HOST` arm, leaving the interactive and default arms byte-identical:
```c
#ifdef DB_INTERACTIVE_HOST
#if !defined(DB_INTERACTIVE_GUEST_BYTES) || DB_INTERACTIVE_GUEST_BYTES < 2 || DB_INTERACTIVE_GUEST_BYTES > 65536
#error "The compiled interactive host requires an admitted bounded guest size"
#endif
#define DB_HOST_GUEST_BYTES DB_INTERACTIVE_GUEST_BYTES
#define DB_INTERACTIVE_RUN_BUDGET UINT32_C(1)
#define DB_INTERACTIVE_RUN_ATTEMPTS 16384U
#else
#define DB_HOST_GUEST_BYTES 484U
#endif

_Static_assert(DB_API_REVISION == 8U, "The native host requires public API revision 8");
```

**Bounded load + digest compare** (lines 310-346): `O_NONBLOCK|O_CLOEXEC`, `fstat`+`S_ISREG`, exact length, extra-byte rejection, `CC_SHA256`; the interactive branch compares a lowercase hex string (`strcmp(actual, DB_INTERACTIVE_GUEST_SHA256)`). The testcard branch should use that hex-string form with its own `DB_TESTCARD_GUEST_BYTES` / `DB_TESTCARD_GUEST_SHA256`.

**One-shot run, then idle** (lines 1037-1050 and 769-800): the default branch runs 496 setup instructions once; the interactive branch runs 1 per tick and requires 1101 in the default branch. A testcard branch must skip the 496 run, run its declared `DB_TESTCARD_WORK` once, and then call `db_run(machine, 0U)` on idle ticks.

**Frame image creation** (lines 394-411): unchanged — `NSData` of exactly `DB_FRAME_BYTES`, `kCGBitmapByteOrder16Little | kCGImageAlphaNone | kCGImagePixelFormatRGB565`, stride `DB_FRAME_STRIDE_BYTES`.

**Smoke validity** (lines 1554-1564): the shared validity requires `life.callback_entries != 0U`; add a `DB_TESTCARD_HOST` arm that omits that clause and records callbacks as an observation only.

**Window title/identifier** (lines 1068-1077, 50-51 of `tools/macos/CMakeLists.txt`): add a testcard title and `org.dreamblast.local.testcard` GUI identifier.

---

### `tools/macos/SceneHost.h` (API/header) — MODIFIED

**Analog:** its own observation structs and provider-read declaration.

Add a bounded full-frame provider copy next to the existing single-pixel helper (declaration at line 139, implementation at `SceneHost.m:1217-1232`):
```c
BOOL DBSceneHostReadImageProviderPixel(CGImageRef image, uint32_t x, uint32_t y, uint16_t *pixel);
```
Implementation shape to extend (lines 1217-1232):
```objc
CGDataProviderRef provider = CGImageGetDataProvider(image);
CFDataRef data = provider != NULL ? CGDataProviderCopyData(provider) : NULL;
if (data == NULL) return NO;
size_t offset = (size_t)y * CGImageGetBytesPerRow(image) + (size_t)x * 2U;
BOOL valid = offset + 2U <= (size_t)CFDataGetLength(data);
```
The full-frame variant returns the copied `CFData` only when `CFDataGetLength(data) == DB_FRAME_BYTES` (the same length test already used at `SceneHost.m:1256`); otherwise it reports unavailable with a reason (RESEARCH Assumption A7). Declare it under `#ifdef DB_TESTCARD_HOST` to keep the interactive target's ABI text untouched.

---

### `tools/macos/CMakeLists.txt` (config/build) — MODIFIED

**Analog:** the interactive descriptor trio block, lines 54-129.

**Trio counting and partial refusal** (lines 54-66):
```cmake
set(_interactive_inputs
  Dreamblast_INTERACTIVE_GUEST_FILE
  Dreamblast_INTERACTIVE_GUEST_BYTES
  Dreamblast_INTERACTIVE_GUEST_SHA256)
set(_interactive_supplied 0)
foreach(_input IN LISTS _interactive_inputs)
  if(DEFINED ${_input} AND NOT "${${_input}}" STREQUAL "")
    math(EXPR _interactive_supplied "${_interactive_supplied} + 1")
  endif()
endforeach()
if(NOT _interactive_supplied EQUAL 0 AND NOT _interactive_supplied EQUAL 3)
  message(FATAL_ERROR "The interactive guest file, exact byte count and SHA-256 are one descriptor")
endif()
```

**Validation sequence to duplicate** (lines 67-90): `EXISTS` + `IS_SYMLINK` refusal; integer byte count; range `[2, 65536]`; even count; 64-char lowercase hex; `file(SIZE)`/`file(SHA256)` re-check.

**Targets + definitions + post-build verification** (lines 92-128): `add_executable(... MACOSX_BUNDLE SceneHost.m "${..._GUEST_FILE}")`, `target_compile_definitions(... DB_TESTCARD_HOST=1 DB_TESTCARD_GUEST_BYTES=... DB_TESTCARD_GUEST_SHA256="...")`, `target_link_libraries(... Dreamblast::Core "-framework AppKit" "-framework CoreGraphics" "-framework AudioToolbox")`, C17/OBJC17 strict properties, and the generated `verify-<name>-guest.cmake` post-build re-hash of the bundled `Contents/Resources/guest.bin`.

---

### `CMakeLists.txt` (config/test registration) — MODIFIED

**Analog:** its own `add_executable` + `add_test` + `set_tests_properties` blocks (lines 113-120 and 192-197).

**C test target pattern** (lines 113-120):
```cmake
add_executable(db-scene-framebuffer tests/test_scene_framebuffer.c)
target_link_libraries(db-scene-framebuffer PRIVATE dreamblast_core)
db_strict(db-scene-framebuffer)
add_test(NAME scene_framebuffer COMMAND db-scene-framebuffer)
```

**Python suite registration with a target argument** (lines 193-197):
```cmake
add_test(NAME scene_provenance COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_scene_fixture.py $<TARGET_FILE:db-scene-framebuffer>)
set_tests_properties(scene_provenance interactive_provenance PROPERTIES TIMEOUT 60)
```

Register both new suites unconditionally (portable tier): `pvr_test_card_provenance` and `pvr_test_card_contract`, plus `db-pvr-testcard`. Do not add a `DEPENDS` on a retained toolchain — these are portable.

---

### Inventory, ledger and docs pins — MODIFIED (coordinated, one commit)

| File | Exact edit site | Current text |
|------|-----------------|--------------|
| `tests/required-suites.json` | `required` (line 2), `portable` (line 3) | 78 entries / 56 portable |
| `tests/test_scene_qualification.py` | `expected` set (280-300), `expected_portable` (309-320), asserts `len(expected) == 78` (323) and `len(expected_portable) == 56` (324) | add two names; 80 / 58 |
| `tests/required-controls.json` | line 626 | `"PASS: tier_contract portable=56 local_toolchain=22 controls=31/31 rejected configure=portable:56 full:78"` |
| `tools/verification.py` | `LEDGER_PINS` tail (729-730) | last pin `('8db5dfb7…', 636, 'registered the elf_consumer_contract local suite and moved the tier contract counts to 56 portable and 78 total')` — append a new element after re-pinning the ledger bytes |
| `docs/verification.md` | line 574 | `The current required inventory contains 78 suites: 56 portable and 22 local-toolchain.` |
| `docs/verification.md` | line 375 | stale-native paragraph — extend it to name the test-card host-source change |
| `README.md` | grep shows no inventory count sentence; verify only | likely unchanged |

**Ledger pin mechanics** (`tools/verification.py:733-752`): `validate_ledger_pin` compares the raw ledger digest and the entry count against the last element; a new element is `(sha256_hex, entry_count, reason_string)`.

## Shared Patterns

### Bounded, non-following reads
**Source:** `tools/compiled_artifact.py:38-50`, `tools/check_host.py:71-109,794-810`, `tests/test_scene_fixture.py:141-146`
**Apply to:** the oracle, encoder, admission suite, contract suite, and native driver.
```python
def bounded(path, maximum):
    path = Path(path)
    try:
        fd = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    except OSError as error:
        raise Refusal('missing_artifact: ' + path.name) from error
    with os.fdopen(fd, 'rb') as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise Refusal('invalid_metadata: non-regular input')
        data = stream.read(maximum + 1)
    if len(data) > maximum:
        raise Refusal('invalid_metadata: byte bound')
    return data
```

### Strict JSON (duplicate keys, non-finite, bounded)
**Source:** `tests/test_scene_fixture.py:149-166`
**Apply to:** every JSON read in the new suites and the oracle.
```python
def unique_pairs(pairs):
    record = {}
    for key, value in pairs:
        if key in record:
            raise ValueError('Duplicate manifest key: ' + key)
        record[key] = value
    return record

def bad_constant(value):
    raise ValueError('Non-finite manifest number: ' + value)
```

### SHA-256 identity
**Source:** `tools/check_host.py:112-124`, `tools/macos/SceneHost.m:332-333`
**Apply to:** all new hashing. Python: `hashlib.sha256`. ObjC: `CC_SHA256` — never hand-rolled.

### Strict C target + warning policy
**Source:** `CMakeLists.txt:16-39` (`db_strict`)
**Apply to:** `db-pvr-testcard`. `db_strict` sets C17, extensions off, and `-Wall -Wextra -Wpedantic -Werror`; every new C executable must call it.

### Named failure reasons
**Source:** `tests/test_scene_framebuffer.c:83-88`, `tools/check_interactive_host.py:49-53`, `tools/check_host.py:732`
**Apply to:** the C harness diagnostics, the contract suite assertions and the native driver. One stable, greppable string per failure; `unavailable` always carries a reason and is never a pass.

### Public-text scan constraint
**Source:** `tests/test_evidence_contract.py:41-48`
**Apply to:** every new file under `tests/`, `tools/`, `docs/`. Keep requirement IDs (`VIS-0x`), `.planning` paths and `/Users/` out of public roots; build forbidden-pattern strings from fragments so the scanner does not match itself.

## No Analog Found

| File | Role | Data Flow | Reason |
|------|------|-----------|--------|
| `tools/test_card_oracle.py` | utility | file-I/O / transform | No in-tree spec-driven frame oracle. Only the CLI/bounded-write shell is analogous; the 153,600-byte pattern generation is new logic from the frozen spec and RESEARCH "Card design". |
| full-frame provider copy in `tools/macos/SceneHost.h/.m` | API | file-I/O | Only single-pixel provider reads exist (`DBSceneHostReadImageProviderPixel`). The bounded full-frame variant is new; reuse its `CGDataProviderCopyData` + `CFDataGetLength == DB_FRAME_BYTES` shape. |

## Metadata

**Analog search scope:** `tests/`, `tests/fixtures/sh4/`, `tools/`, `tools/macos/`, root `CMakeLists.txt`, `docs/`
**Files read:** 17 analog/source files plus the two phase documents
**Pattern extraction date:** 2026-12-10
**Tracked-source gate:** every analog path above passed `git ls-files -- <path>`
