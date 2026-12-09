# Phase 11 Output Safety Decision

**Status update:** This finding was remedied during Phase 10 before qualification.
Both guest builders now use `staged_output`, workspace JSON uses an atomic
writer, and old/new outside-file sentinel controls pass. The independent SDK
re-review is clean. The original recommendation below is retained as the
decision record; Phase 11 must verify this fix, not implement it again.

**Original finding: yes.** The Phase 9 `compiled_artifact.py::build` retains the output
link-write risk. It checks only whether `root/guest` itself is a symlink. It
does not check its output files before writing:

- GCC writes `guest.elf` and linker `guest.map`; `objcopy` writes `guest.bin`.
- `write_text` writes `guest.dis`, `guest.sections`, and `guest.symbols`.
- `write()` writes `guest/manifest.json` through `Path.write_text`.

A planted leaf symlink can therefore redirect writes outside the owned guest
directory before the later bounded/hash checks refuse it. A hard link can also
redirect in-place writes. This is a live defect; Phase 9 verification history or
fingerprints do not justify preserving it.

## Recommendation

In Phase 11, share the small staged-output helper with the Phase 10 lane: build
all seven guest outputs in a new private temporary directory inside the verified
workspace, validate the exact image and manifest there, then publish the
completed directory safely. Failed builds leave the existing `build-phase9`
guest and the exact admitted 172-byte image untouched. Thread the validated
`--timeout` into every old-lane child command as well; the CLI currently parses
it but calls `build(root)` without it, so the builder falls back to each
`checked()` helper's 30-second default.

`common.write` also has three other real workspace outputs: the toolchain
attestation and the positive/control reports. Publish these with the same
contained atomic writer (or reject pre-existing links before any write); do not
broaden this into a rewrite of unrelated test fixtures or bootstrap logs.

Add old-lane sentinel controls for each of the seven guest output names plus a
hard-link case. Plant the link to an outside sentinel, invoke the old build
against a safe owned test workspace, and require refusal before a child runs,
with sentinel bytes and the existing qualified image unchanged. Keep the
already-passing Phase 10 symlink/hard-link controls. Re-run both fresh canonical
configurations and update the affected Phase 9 regression fingerprint after
review. Reuse the existing qualified toolchain; do not bootstrap or change the
guest image identity.
