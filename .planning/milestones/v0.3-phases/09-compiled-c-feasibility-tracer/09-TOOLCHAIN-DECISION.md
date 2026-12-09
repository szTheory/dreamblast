# Phase 9 Toolchain Decision

**Checked:** 2026-11-10  
**Decision:** Use a workspace-local source build of GNU Binutils 2.47 and GCC 16.2.0 for `sh-elf`, C only. Do not fetch or build during phase discussion.  
**Confidence:** Medium. Release versions, local prerequisites and target flags are checked; GCC archive checksum and macOS 26 build compatibility remain unverified.

## Recommendation

Use upstream GNU release sources, with a small pinned recipe and all extracted sources, build trees and installed tools under one ignored project-local scratch root. This is the smallest trustworthy route found: it avoids adding KOS, Newlib, an ARM toolchain, or a third-party prebuilt package to a C-only freestanding tracer. Build Binutils first, then only GCC's C compiler (`all-gcc`); do not build target libraries. This does not promise the build will succeed on the current macOS release.

Pin **Binutils 2.47** and **GCC 16.2.0**, the current GNU releases checked. Use GNU Make already present; its 3.81 version exceeds GCC's documented 3.80 minimum. Run configure/build under `/bin/bash` (or set `CONFIG_SHELL=/bin/bash`): GCC explicitly warns that zsh is not a compliant configure shell. Configure GCC for `--target=sh-elf --enable-languages=c --without-headers --disable-multilib --disable-nls`, with a separate out-of-tree build directory and a workspace-local prefix. Configure Binutils with `--target=sh-elf --disable-nls` and the same prefix. Do not set `--host`; the build host should be detected as the installed arm64 Darwin environment.

Compile the guest with `-std=c17 -m4-nofpu -ml -ffreestanding -fno-builtin -fno-common -fno-stack-protector -ffunction-sections -fdata-sections -Os`. Link the minimal startup assembly and C output with `-nostdlib -nostartfiles -nodefaultlibs`, an explicit linker script and map output, then use target `objcopy -O binary`. Keep the image and its declared load/BSS ranges below the existing 64 KiB limit. Do not add libgcc or a C library to rescue generated helper calls: unresolved helpers fail the Phase 9 route gate. Retain disassembly, link map, symbol table and archive identities for review.

## Read-only host inventory

| Check | Observation | Effect |
|---|---|---|
| Host | macOS 26.6.2, arm64, Xcode Apple Clang 21.0.1 | Host C/C++ compiler and SDK exist. The `gcc`/`g++` commands are Apple Clang drivers, not GNU GCC. |
| Native Make | GNU Make 3.81 | Meets GCC's documented minimum; no Make bootstrap needed. |
| SH-4 tools | No `sh-elf-gcc`, assembler, linker, objcopy, objdump or `sh4-elf-gcc` found on PATH | Actual missing prerequisite; phase must build the cross tools from pinned source. |
| GCC host libraries | Homebrew GMP 6.3.0, MPFR 4.2.2 and MPC 1.4.1 have headers and libraries; GCC requires GMP 4.3.2+, MPFR 3.1.0+ and MPC 1.0.1+ | Required library versions are already present. Configure should point at these read-only installs. |
| Optional host libraries/tools | ISL 0.28 and zstd 1.5.7 are present; flex, bison, Perl, Python, curl, xz, GPG, GNU Make and Bash are available. `makeinfo`/Texinfo was not found. | ISL/zstd can be disabled or used as host optimizations; they are not needed for this C-only build. Missing Texinfo affects documentation generation, not the compiler target; confirm configure/build behavior without installing it. |
| Disk | 369 GiB available in the workspace filesystem | Ample for a bounded local source/build/prefix tree. CPU count and RAM were not captured; use conservative parallelism and monitor actual peak memory. |

The macOS 26 host is newer than the KallistiOS toolchain guide's documented macOS test range, but GNU's current pages reviewed here do not declare macOS 26 unsupported. Treat it as an untested host combination, not a proven blocker. No official prebuilt `sh-elf` binary for arm64 macOS was verified. Avoid third-party binaries. KallistiOS' `kos-chain` is a source-build alternative, but it produces a broader SDK toolchain, including Newlib and optional AICA ARM tooling, which this freestanding phase does not need.

## Provenance and resource bounds

- Download only the official release archives. Verify the Binutils 2.47 `tar.bz2` SHA-256 (`3068128c75cda9f898ccb4211d360246e8e195ffcc9dfb655b23ae23a54800e8`) and detached signature against the official release announcement. The announcement also lists the signature-file digest `133e31f4eedfe16cd47fa30a15ceef7a953cb8027766028d0a00d5b5a9e14a28`.
- Pin GCC 16.2.0 from the official GCC release directory and verify its detached signature plus a published archive digest before downloading/extracting. **The exact GCC archive filename and SHA-256/SHA-512 were not retrieved in this bounded check; add them to the recipe manifest before any fetch.** Do not substitute a guessed digest.
- Cap the feasibility run at **2 build jobs**, **12 GiB scratch usage**, and **90 minutes wall time** across Binutils and GCC compiler build. Record elapsed time and peak observed RSS. Stop at any cap; no Homebrew installs, system writes, KOS/Newlib build, or compiler retry with altered flags inside the same measurement.
- Keep work under a single ignored workspace-local directory with separate `archives/`, `src/`, `build-binutils/`, `build-gcc/` and `prefix/`. Before execution, verify this root is ignored and has no user data. The repository itself remains the only committed recipe/output owner; generated toolchain files are not committed.

## Alternatives and decision boundary

| Option | Decision |
|---|---|
| GNU Binutils 2.47 + GCC 16.2.0 from official source | **Recommended.** Current releases, direct source provenance, supports `sh-elf`/SH-4 flags, no target C library required for `all-gcc`. Actual compiler output still must pass the Phase 9 opcode/unresolved-symbol gates. |
| KallistiOS `kos-chain` | Do not use for this phase. Its documented output includes the KOS development environment and Newlib; optional AICA ARM compilation adds a separate target. It is useful when selecting the complete KOS SDK, not the selected freestanding C tracer. |
| Upstream portable prebuilt | Not selected. No official, verifiable arm64-macOS `sh-elf` package was established in this focused check. |
| Homebrew GNU GCC or Binutils | Not present in the read-only inventory, and installing formulae would violate the workspace-local/no-system-install constraint. A native host compiler is not a replacement for the cross target. |

The first phase build remains the hard feasibility gate. If GNU source configuration/build fails on this host, the archive cannot be verified, or the emitted guest requires a broad CPU/runtime expansion, preserve the evidence and stop for rescoping. Do not silently switch to KOS, an assembly-only guest, a third-party compiler binary or a timing milestone.

## Primary sources

- [GCC releases](https://gcc.gnu.org/releases.html) and [GCC 16.2 source directory](https://gcc.gnu.org/pub/gcc/releases/gcc-16.2.0/)
- [GCC build prerequisites](https://gcc.gnu.org/install/prerequisites.html), [configure options](https://gcc.gnu.org/install/configure.html), and [GCC 16.2 SH options](https://gcc.gnu.org/onlinedocs/gcc-16.2.0/gcc/SH-Options.html)
- [GNU Binutils current release](https://sourceware.org/binutils/) and [2.47 release announcement with checksums](https://sourceware.org/pipermail/binutils/2026-July/150520.html)
- [KallistiOS toolchain builder](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/utils/kos-chain/README.md)

No source archive was fetched; no toolchain, dependency or system component was installed or built.
