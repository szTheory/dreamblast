# Phase 18 preflight

This local record binds the first Linux attempt to the phase-entry source and retained inputs.

| Input | Observation |
|---|---|
| Phase entry commit | `e88b12157325c44a5e630d39d24752d17652fba3` |
| Tracked `src/` + `include/` lines | 2294 / 2517 |
| Tracked Core files | 4; manifest SHA-256 `df3431f4e532dd93dcc46fab3d6595863dae6e4f20333467aa1a2f57559c42f7` |
| GCC archive | `gcc-16.2.0.tar.xz`, 107200820 bytes, SHA-512 `c51c30ca7422d0cbecf504b2e0f33c3aca31e0f90a76b65217f465163fa6fa17b3f5de39e145c47e5bab90ac0ce7fff3b03c8d553ae36e01faaea5a50f8648d1` |
| Retained SH-4 tools | 7 version and binary identities recorded |
| Reviewed prerequisites | 13 file identities; 167 vector entries and 167 retained vector files |
| Cheap preflight elapsed | {"core_inventory": 0.004, "reviewed_input_inventory": 0.001, "toolchain_and_archive": 0.083} |
| First container attempt | `image_build_failed`: Buildx could not update its default per-user activity metadata under the workspace sandbox. Ubuntu 24.04 was pulled; no image build or tests ran. |

The initial preflight helper was also corrected before this attempt: it now checks the GCC archive using the lock's SHA-512 algorithm. That earlier stop is preserved in ignored `build-p18/linux/preflight-blocked.json`. The archive now matches the pinned digest.

The follow-up attempt used a task-owned Buildx state directory and successfully built the approved image. It then stopped before container start because `git bundle create` requires a named ref. That result is preserved in ignored `build-p18/linux/retry-buildx.json`. The bundle driver now creates a temporary ref in an isolated scratch repository, using the workspace object database read-only; the source commit bundle control passes. Docker Buildx's task-owned state setting follows the [official `BUILDX_CONFIG` reference](https://docs.docker.com/build/building/variables/#buildx_config).

The first offline container start then exposed a bundle checkout issue: the bundle had a selected branch but no default remote `HEAD`. It exited before `scripts/check.sh`; that attempt is retained in ignored `build-p18/linux/linux-run.json`. A checkout-only container diagnostic now passes using `git clone --no-checkout` followed by a detached checkout of the requested commit. At this point, no portable tests had run in Linux.

The next portable run executed all 36 tests: 34 passed and two failed in `serial_capture` and its mutation-lane baseline. Both failures stop at the same bytewise comparison of `db_serial_snapshot` after a successful query. WG14's C draft says structure padding bytes take unspecified values when a structure value is stored, so this comparison can reject equal field values. A field-by-field test correction is proposed and held for independent review before the source freeze. No Core source changed; QUAL-09 remains open until the portable tier passes.

Evidence: [WG14 C23 draft, §6.2.6.1](https://www.open-std.org/JTC1/SC22/WG14/www/docs/n3096.pdf#page=60).

## Core inputs

| Relative path | Bytes | SHA-256 |
|---|---:|---|
| `include/dreamblast/dreamblast.h` | 8514 | `0d1af195cf2fd8c757d532c2ebbda74a915c46efdce4273e7ca1edc49eb62db8` |
| `src/db_cpu.c` | 61368 | `c232fd3599fa910e3eaedf919ff5db77b68f2319d534aa36ef3aa3c5e0fb47c4` |
| `src/db_internal.h` | 6631 | `6f8221900762a26b83a59e44c313253c23e18d748cf84eba3a29190c56849cc9` |
| `src/dreamblast.c` | 38833 | `396fcb14e6ea9c2d0bd89993add87ef3d5987f070f010969e49302b48a115f54` |

## Retained SH-4 tools

| Tool | Version | SHA-256 |
|---|---|---|
| `as` | GNU assembler (GNU Binutils) 2.47.20260726 | `98c6f42b026e386526e10b528cd932e510052e6747a20c788bd48edaf15ad3d0` |
| `gcc` | sh-elf-gcc (GCC) 16.2.0 | `6c5aac103ecbff8012a10721dd26d16ff90d11aa186cc236b0241cfdfe9a1f8e` |
| `ld` | GNU ld (GNU Binutils) 2.47.20260726 | `0f83f58c07dc87aa52057167c4434dd338c73543d63aa15ad71f03b45329d6a6` |
| `nm` | GNU nm (GNU Binutils) 2.47.20260726 | `08cb1192736401afbf71b4a5db05a04cfee36113c54553f325f699bdfaf8c9a8` |
| `objcopy` | GNU objcopy (GNU Binutils) 2.47.20260726 | `2e4f5755ebcef645e7e8cbf56109faa6788da06a65b6cbe032b67b3af6cd514c` |
| `objdump` | GNU objdump (GNU Binutils) 2.47.20260726 | `52f21025d3a8519ad1d07e6f0e47fe62347205afd7c3f55848cbf409ba58d3fc` |
| `readelf` | GNU readelf (GNU Binutils) 2.47.20260726 | `7f1e66c5ce2ee82cfaeee29625c0a6f53fb5257fea4612d12a21277d35013213` |

## Reviewed prerequisites

| Relative path | Bytes | SHA-256 |
|---|---:|---|
| `tests/fixtures/sh4/vector_manifest.json` | 28755 | `011a6fda1733827456598bc0b70bdebe4e656dc5abc9eb659bb3cd3bd0871adc` |
| `tests/fixtures/sh4/vector_ledger.json` | 31850 | `eff06f83488ec9868290edc8078a2d0742cc975203d0ef2aef9fd426bdf1fd8b` |
| `tests/fixtures/sh4/outside_program.json` | 1867 | `a1e7712f4440f3c853d37a59ed207bf6e1aeb99cf33e1df8ffb4ff457217cccc` |
| `tests/fixtures/sh4/outside_program_literals.json` | 6510 | `18ae606126b680aa1b76ff22510525bec22ab06bafa8f789516eb92f2682a2f9` |
| `build-outside-program/serial.s` | 3365 | `268dc470ce9b9c0d6eb87001c354159d84fb74d1af86def7afc0d2415ac872f6` |
| `build-phase9/guest/manifest.json` | 3624 | `ae61109faa7a177ad4ec6c265232327c35ce90fd081da26eb27e532f3cbed022` |
| `build-phase9/guest/guest.bin` | 172 | `4af23063b51d23b4c88049e29d4a226460f814550990cdb2cd7f532fad998b87` |
| `build-phase10/guest/manifest.json` | 3657 | `741b4296ccdfa1b1721bd48f1c93f8bb68e4d4e357bfb0211b69de54810d7bda` |
| `build-phase10/interactive-positive.json` | 2278 | `b46d75f05b321d04b305b276a4961f90506a1cfd342fa17f82170392577937d9` |
| `build-phase14/guest/manifest.json` | 3825 | `36b8fe9eea5da17055a400eadf24e57cde817f967a7852061affe94e389cd197` |
| `build-phase14/qualification.json` | 4016 | `6edabe9dd370041d5cf51391446ade8eddb81500ece9ea1dd07a344a1bc62eff` |
| `build-phase14/paced-positive.json` | 2942 | `ea0e5485fd503a3ce7b49a8b7584e496d668870209a96eeb1366ad28e511f48f` |
| `build-phase14/.paced-owner.json` | 53 | `7e729aa25c38817373195c8d6a3c6a66a05e2584fd112c4fdce96878180d780e` |

Only relative repository paths and content identities are recorded; host-specific absolute paths are omitted.
