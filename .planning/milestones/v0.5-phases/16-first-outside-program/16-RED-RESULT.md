# Phase 16 red result: the unchanged Core on the outside program

Recorded by plan 16-02 before any Core edit. The Core is unchanged: `git diff --quiet HEAD -- src include` holds, and the
last commit that touched `src` or `include` is `135786ec97cb403bc2abfa741753a28a93b195eb` (refactor(15-06): decode through
one row table and a per-instance index). The runner is the public-API tool `db-outside-run` built in `build-p16-portable`
by the portable check; the bytes are the pinned 448-byte text (SHA-256 `1c91915d...c2d9`), passed as data to `db_load`
and never run natively. Values are copied from the printed JSON line; hex is my conversion of the printed decimals.

## Runs

Image argument for every run: `--image build-outside-program/work/text.bin`.

| Run | Command arguments | status | stop | pc | retired | fault address | opcode | exit |
|---|---|---|---|---|---|---|---|---|
| (a) scene, entry at the program's linked address | `--profile dreamcast-direct-load-scene --size 448 --load 0x8c010000 --entry 0x8c010000 --budget 400` | stopped | 1 (UNSUPPORTED_OPCODE) | 0x8C010004 (2348875780) | 2 | 0 | 0x201B (8219) | 4 |
| (b) diagnostic, same arguments | `--profile dreamcast-direct-load-diagnostic --size 448 --load 0x8c010000 --entry 0x8c010000 --budget 400` | refused, stage load | not run | not run | not run | not run | not run | 3 |
| (c) scene, loaded and entered at 0x8c020000 | `--profile dreamcast-direct-load-scene --size 448 --load 0x8c020000 --entry 0x8c020000 --budget 400` | stopped | 1 (UNSUPPORTED_OPCODE) | 0x8C020004 (2348941316) | 2 | 0 | 0x201B (8219) | 4 |

Registers at the stop in (a) and (c): R0 0x8C01000A, R1 0xA0000000, R15 0x8CFFFFFC, every other register 0, T 0, no
pending branch.

An extra argument check (not one of the three runs): `--size 447` on the 448-byte file prints status refused, stage file,
exit 3, so the bounded reader rejects a size that does not match the file.

## Comparison with the research's static prediction

- **(a)** The research predicted the scene profile stops at 0x8C010004 after 2 retired with no serial path. Observed
  exactly that: the two retired instructions are the two literal loads, and the stop is the third instruction (opcode
  0x201B, OR Rm,Rn), which the Core does not decode. No difference.
- **(b)** The load is refused because the image (448 bytes) exceeds the 256-byte image cap of the diagnostic profile, as
  the plan expected. No difference.
- **(c)** The research recorded for a load at 0x8C020000 an expected UNSUPPORTED_OPCODE at 0xAC01000A after 5 retired. That
  prediction assumed the run reaches the alias. Observed: the stop is at 0x8C020004 after 2 retired, on the same OR form,
  so the run never reaches the alias (the OR is what builds the alias address). This is a finding about the research's
  prediction, not an error in the run: the program's literal pool holds absolute addresses, so loading at 0x8C020000
  changes nothing about which instruction stops first. The prediction of 0xAC01000A after 5 retired would apply only to a
  Core that decodes OR and the jump; it is not a statement about the unchanged Core.

## Statement

The unchanged Core stops at the first form it does not decode (OR Rm,Rn, the third instruction of the program) in both
scene-profile runs and refuses the load in the diagnostic profile. No value in this file feeds any expected value; the
first reader's values in 16-FIRST-READER.md were derived from the survey alone and are committed separately.
