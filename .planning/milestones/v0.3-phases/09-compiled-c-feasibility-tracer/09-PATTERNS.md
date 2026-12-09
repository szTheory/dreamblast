# Phase 9: Compiled C Feasibility Tracer - Pattern Map

**Mapped:** 2026-11-10  
**Files analyzed:** 6 implementation areas  
**Analogs found:** 5 / 6

## File Classification

| New/Modified File | Role | Data Flow | Closest Analog | Match Quality |
|---|---|---|---|---|
| Toolchain lock/build driver (path not settled) | script/config | batch, file I/O | `tools/check.py`, `scripts/check.sh` | partial |
| Original SH-4 guest C and linker script (paths not settled) | fixture/config | transform/build | None | none |
| `scripts/build-guest.sh` (proposed in research) | build driver | transform, file I/O | `tools/encode_scene_fixture.py` | role-match |
| Compiled-image manifest/admission and check driver (proposed `scripts/check-compiled-guest.sh`) | utility/test harness | file I/O, request-response | `tests/test_interactive_fixture.py` | role-match |
| `tests/consumer/main.c`, `tests/test_package.py` | installed consumer/test harness | request-response, file I/O | `tests/host-consumer/scene_contract.c`, `tests/test_package.py` | exact flow |
| `CMakeLists.txt` | build/test config | batch | existing CTest registrations | exact |

The guest/build/lock filenames remain implementation choices; only the two guest script command names above are explicitly proposed upstream. Keep generated archives, toolchain trees, ELF/map/disassembly, flat image, manifest, and logs under the authorized ignored build scratch root.

## Pattern Assignments

### Toolchain lock/build driver (new; path TBD)

**Analogs:** `tools/check.py` and `scripts/check.sh`.

`tools/check.py` (lines 22-42) initializes persistent evidence and makes each subprocess a named, timed stage; the shell entry point stays a thin isolated-Python launcher (`scripts/check.sh`, lines 1-4):

```python
def stage(name, command, capture=False, timeout=180):
    before=time.perf_counter()
    try:
        result=subprocess.run(command,cwd=root,capture_output=capture,text=True,timeout=timeout)
    except (OSError,subprocess.TimeoutExpired):
        report['stages'].append({'name':name,'seconds':time.perf_counter()-before,'exit_code':None})
        report['failure_stage']=name
        raise
```

Use argument arrays, explicit cwd, stage-level failure records, and retained logs/evidence. The 180-second default is not suitable for this toolchain: enforce D-09-02's two-job, 12-GiB and 90-minute bounds, plus the exact archive identity and workspace containment. No tracked source-build/toolchain bootstrap analog exists.

### Original SH-4 guest C and linker script (new; paths TBD)

**Analog:** none. Existing guest programs are reviewed SH-4 word arrays; host C consumers do not establish a freestanding target ABI or linker layout. Keep the guest and linker script original and minimal. Derive `.text`/`.rodata`/`.data`, entry, BSS and image bounds from the actual map; retain ELF/map/disassembly and reject unresolved symbols. Do not use host-side drawing or hand-authored words as a substitute for compiled C behavior.

### Guest builder and compiled-image manifest/admission

**Analog:** `tools/encode_scene_fixture.py` (lines 17-49, 56-72) for bounded source-to-artifact generation; `tests/test_interactive_fixture.py` (lines 46, 56, 173-217, 245-265) for source-bound manifest admission, strict UTF-8, rights and tamper rejection.

```python
def read_bounded(path, maximum=MAX_SOURCE_BYTES):
    with Path(path).open('rb') as stream:
        payload = stream.read(maximum + 1)
    if len(payload) > maximum:
        raise ValueError('Input exceeds the byte bound')
    return payload
```

The encoder uses an explicit source path and allowlisted case names before writing output (`tools/encode_scene_fixture.py`, lines 9, 56-72). The interactive admission test binds source/encoder hashes, reviewed rights, expected values and exact case inventory; adapt this strict allowlist-and-digest model to the compiled artifact and build recipe. Do not copy its word-array encoding as the guest build path.

### Installed compiled consumer

**Analog:** `tests/test_package.py` (lines 18-63, 66-85), `tests/consumer/CMakeLists.txt` (package identity/path containment), and `tests/host-consumer/scene_contract.c` (lines 130-172, 187-202).

`tests/test_package.py` installs to a temporary prefix, builds an independent consumer, relocates the SDK, hides the original prefix, then runs the relocated consumer. Preserve this single canonical package journey and its existing stale/foreign Core identity controls. The scene contract already has the useful guest-side sequence: verify `db_build_identity`, `db_load`, submit neutral input, bounded `db_run`, copy the framebuffer, submit A input, then compare full frames against literal RGB565 expectations. Adapt those calls to the compiled image manifest; do not inherit the hand-authored image/workpoint or unrelated audio/reset assumptions.

### CMake/test registration

**Analog:** `CMakeLists.txt` (lines 74-77) registers `installed_consumer` and `harness_contract` as isolated Python tests and assigns explicit timeouts. Register the compiled admission/consumer check in the existing required-suites path with a concrete timeout; keep expensive pinned toolchain bootstrap separate from fast checks unless measured cost and identity policy justify otherwise.

## Shared Patterns

### Bounded admission and independent expectations

Use bounded binary reads before decode/hash/parse; reject ambiguous or duplicate JSON keys, unknown schema/case inventory, stale source or image digests, and rights changes. Keep literal pixel expectations independent of emulator output. `tests/test_interactive_fixture.py` already exercises these admission failure classes for its existing word fixture.

### Package identity and relocation

Use the installed `Dreamblast::Core` package, exact build identity and prefix-contained imported paths. Reuse the installed/relocated/hide-original path in `tests/test_package.py` and the runtime identity refusal contract in the consumers.

### Fail-closed stages and distinct results

Use the stage/failure evidence pattern from `tools/check.py` and the test harness contract (`tests/test_harness.py`, registered at `CMakeLists.txt:76`). Missing image/output, invalid manifest, wrong digest, semantic pixel mismatch, unsupported guest instruction, timeout and harness failure must remain distinguishable failing outcomes; skipped observations cannot pass.

## No Analog Found

| File area | Reason |
|---|---|
| Workspace-local GNU Binutils/GCC lock and source-build recipe | No tracked toolchain bootstrap or source-build script exists. |
| Freestanding compiled SH-4 C guest and linker script | Existing guest fixtures are hand-encoded; no compiled SH-4 guest/link layout exists. |

## Metadata

**Analog search scope:** tracked `scripts/`, `tools/`, `tests/`, root `CMakeLists.txt`.  
**Tracked-source gate:** every analog path named above was confirmed by `git ls-files`; untracked lookalikes were not used.  
**Pattern extraction date:** 2026-11-10
