# Frozen qualification candidate

**Frozen commit:** 3f78d9a92a18fffa48fac13b880e6f82b8144294
**Pre-freeze review:** [18-PREFREEZE-REVIEW.md](18-PREFREEZE-REVIEW.md)
**Input decision and complete source pin list:** [18-FREEZE-INPUTS.md](18-FREEZE-INPUTS.md)
**Date:** 2026-12-04

The reviewed code and public wording are frozen at this commit. The later commits
that closed Plan 18-05 contain only planning records and do not change the
frozen source or wording. The worktree source and public files were checked
against this commit before qualification; no difference was found. The Core is
2,294 tracked lines, below the 2,517-line stop.

## Source identity

| Input | SHA-256 |
|---|---|
| include/dreamblast/dreamblast.h | 0d1af195cf2fd8c757d532c2ebbda74a915c46efdce4273e7ca1edc49eb62db8 |
| src/db_cpu.c | c232fd3599fa910e3eaedf919ff5db77b68f2319d534aa36ef3aa3c5e0fb47c4 |
| src/db_internal.h | 6f8221900762a26b83a59e44c313253c23e18d748cf84eba3a29190c56849cc9 |
| src/dreamblast.c | 396fcb14e6ea9c2d0bd89993add87ef3d5987f070f010969e49302b48a115f54 |
| tests/serial_capture.c | 6a94bed33b6fcc9bdbda60756050dd7139ceee8850eb61ce5a040f7d87169da7 |
| tests/required-suites.json | 8a4762965cd48317b2ef41cffb8e6dd911cd6b956c1f3e7f31b312af2cdf8c95 |
| tests/required-controls.json | 4a7c2b671caa618df2b52f5c3972af7ed0db873c52d757c56be61503d21b5807 |
| tools/vectors.py | b57f3e0dd7c4d5908d9a0edb23711a4f75f0e9484f540b100b010d091abedc3f |
| tools/verification.py | f610f813711bda36feab3979ddc9797e10b13bf66bb59c0cc32871e15e70d192 |
| tests/vector_judge.c | 0423014d07444cdc429ee00061c6337fa428734ebb677065df009325b95c415a |
| tests/test_vectors.py | a30f1bc10a7b4e0184c077c454b43ab92e19ed86e0607dd21700e32c41ec534e |
| GCC torture outcomes | d8f478fc6ca38211165c3dafcac44db7847a8e1bfeadabd7470d5040c41301d4 |
| outside-program manifest | a1e7712f4440f3c853d37a59ed207bf6e1aeb99cf33e1df8ffb4ff457217cccc |
| vector manifest | 011a6fda1733827456598bc0b70bdebe4e656dc5abc9eb659bb3cd3bd0871adc |
| vector ledger | eff06f83488ec9868290edc8078a2d0742cc975203d0ef2aef9fd426bdf1fd8b |

The canonical Release and Clang/Debug sanitizer reports each contain the same
140 verification-source entries. The SHA-256 of the sorted records formatted as
path, one space, digest and newline is
f7c4628169a3886fd33a6c206ee4fc08513f70140f49a801aed493c9268800bd. Their
Core identity is the same; each configuration has a distinct build identity and
archive digest. Full per-run reports are retained under
build-p18/plan18-06/evidence/.

## Public wording identity

Updated 2026-12-04 after verification: the three public documents now record the passed final Linux run and the passed native paced run instead of calling them pending (docs only; no code or evidence change). Hashes below are the current files.

| Public file | SHA-256 |
|---|---|
| README.md | 6e36fc65dcbc4c4ecbded17861be7408ddd7a82952d237b9678bbaf786370b58 |
| docs/compiled-guest.md | c015342e8effa2a81c90434a0813ed4e922e8650746483b3cc0ac5166e1d09d4 |
| docs/verification.md | 4565738ce70ff197c35b4c8316f96af54a1d70d170b0567419e028c013bff1d9 |
| docs/measurement.json before closing comparison | cc82b7eb53aeff487d2e1ec76d3f8f457f4c3e8fa7a65cc7847aeb3ebb904f6f |

The three documentation hashes passed the public-text controls before
qualification. The existing API-revision-3 measurement record is preserved as
pre-run evidence; Plan 18-06 may replace it only with a validated closing
comparison.

## Clean portable clone

The detached clone checked out this exact commit and contained no retained
build-p18 or build-phase9 directory. Its serial portable check passed all 36
required cases. The fresh report has build identity
dreamblast-0b91b37b72c4af65c475a7ce71a14637ba7a5a1b9ecd8e5f0aaf8cc8f1f1aa43,
run ID e125f23c37944adfba70f3d7d167f2a3, 43.050 seconds total and 38.335
seconds in tests. Copied report SHA-256 values: check.json
e2973e8cee1020655af310f6834f253b2e5cb4cea7aec670d2c6e960fd71fd99;
ctest.xml 385319af75e139671ed2798534f85a1d802adc3d4c11d3a64f2a10c93046ef3d.

## Post-freeze identities (2026-12-04)

The frozen candidate above stays the source of truth for the Core (`src/` and `include/` are unchanged). After the freeze, the paced direct-launch tooling, the control ledger pin (41 to 48 driver controls), the Linux image cleanup line and public wording changed. Superseding identities:

- Control ledger: `eb0e2ab46af1ab3cf2e054636f26d48bbc827d9b3a8ded703035940c8b16892a`, 344 entries (replaces `4a7c2b67…`).
- `tools/verification.py`: `82c1e5b9db6a06b851d50278e5b0c1936b1f5ac02c8a97322442fd6291c88747`.
- Verification source digest of the refreshed Release and sanitizer reports: `07f672ba…`, with 140 source hashes matching HEAD.
- The refreshed Release and sanitizer archives differ from the frozen ones only in the archive symbol-index timestamp; the Core inputs are identical (recorded as `identical-except-BSD-symbol-index-timestamp` in the native records).
- The portable clean-clone and Linux runs remain at the frozen ref; the post-freeze changes were exercised by the full Release and sanitizer checks.
