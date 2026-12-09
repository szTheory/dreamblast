# Next Homebrew Adopter Journey: Source-Built Guest

**Checked:** 2026-11-10  
**Question:** What is the smallest meaningful rights-cleared guest journey through the existing portable-C SDK and native host?  
**Verdict:** A small original, freestanding C program compiled for SH-4 and direct-loaded through the existing scene API is the narrowest meaningful step. The local machine currently lacks the cross toolchain, so feasibility is conditional on a separately selected, source-pinned toolchain setup succeeding. Do not start a KOS-runtime compatibility effort or present this as general Dreamcast software support.

## Evidence-backed starting point

The existing `dreamcast-direct-load-scene` profile accepts a bounded flat image (maximum 64 KiB) at a fixed RAM entry, with a 16 MiB RAM map, stack, VRAM, PVR framebuffer observation, logical controller input and independent PCM advancement. Revision 5 remains experimental. The native AppKit/Audio Queue host and installed package consumer already exercise that API. The current original interactive fixture is 484 bytes, but its encoder extracts explicitly listed `uint16_t` SH-4 words from C test source; it does not compile guest C. Its manifest says the guest/toolchain use is local-only and redistribution is pending the owner’s publication decision.

## Local toolchain check (read-only)

On the available Apple Silicon Mac (macOS 26.6.2), `sh-elf-gcc`, `sh4-elf-gcc`, `sh-elf-as`, `kos-cc`, `kos-cmake`, and the checked Dreamcast toolchain wrapper names were absent from PATH. A read-only scan of common local toolchain prefixes found none. Native Clang, CMake 4.4.3, Ninja 1.13.2, and Python 3.14.4 are present; Clang reports no SH/SuperH target. No packages, source trees, or binaries were installed or fetched.

KOS’s current toolchain-builder documentation describes a supported `sh-elf` GCC/Binutils/Newlib build and lists macOS Intel/Apple Silicon testing through Sequoia. It requires a host compiler, GNU Make and build prerequisites (including tools/libraries such as wget, gettext, texinfo, GMP, MPFR and MPC); the project warns that a build can take minutes to several hours. This machine’s newer macOS is beyond the documented test range, so treat toolchain installation as a first-phase feasibility gate, not an assumed prerequisite already satisfied. A prebuilt toolchain is not a drop-in answer until its provenance, exact versions, included libraries and redistribution terms are reviewed.

## Options

| Path | Adopter value | Fit / cost | Recommendation |
|---|---|---|---|
| **Original freestanding C/SH-4** | First guest authored in C, compiled to SH-4 code, converted to the existing flat-image contract, then run by the installed API/native host. A C loop, branch, stack/local data and guest-written framebuffer change demonstrate execution of compiler output, not just new packaging. | Best match for the current direct-load and scene APIs; requires a real cross compiler, a small linker/flat-image recipe and an instruction audit. Avoid KOS, libc and asset dependencies initially. Limit the sample’s output and instruction footprint to already documented scene-profile behavior. | **Recommend, conditional on toolchain qualification.** This verifies a real build/run path without claiming a general C runtime or KOS support. |
| **Upstream KallistiOS `hello` example** | Uses actual KOS C source and standard output, and offers a well-known source-built entry point. | The pinned `hello.c` calls `printf`; its Makefile builds `hello.elf` via `KOS_BASE/Makefile.rules` and `kos-cc`. The KOS README says the example relies on KOS initialization before `main`; console/stdout, startup, linked KOS runtime, ELF/section loading and likely a substantially larger image are outside the current direct-load API. Emulating this sample therefore means a KOS execution/console compatibility slice, not a fixture swap. | Keep as an ecosystem comparison and later adoption candidate. Do not select it for the smallest next journey. |
| **Timing/device-scheduler first** | Improves machine-time foundations that interactive software will eventually need, particularly device ordering and synchronization. | No immediate source-built adopter path; current API deliberately keeps retired instruction work, framebuffer snapshots and PCM sample advancement in separate units. A broad SH-4-to-device timing claim lacks a sourced clock relation and would widen accuracy risk. A narrow device event could be separately scoped if new evidence identifies a specific blocker. | Defer unless independent milestone research shows timing is the necessary next blocker. Never map retired instructions to Dreamcast cycles as a shortcut. |

## Smallest meaningful guest

Build one new, original integer-only C scene guest with a pinned SH-4 toolchain and a minimal linker recipe. Have compiled C perform a bounded loop/function path and write a clearly visible guest-owned change (for example, fill a small RGB565 region from an input-selected color) through the existing scene memory/PVR path. Drive it through the installed Dreamblast package and current host, using existing logical input and framebuffer-copy APIs. Keep PCM as an optional unchanged regression; do not add new sound/timing claims. The guest must be C that the compiler translates into executed instructions. Re-encoding the existing hand-listed opcodes, wrapping those opcodes in a C array, or compiling a C harness that copies the old machine code is cosmetic and does not meet the goal.

Prefer a freestanding, direct-entry artifact over KOS for this slice: no `printf`, libc, KOS startup, BIOS, disc image, firmware, third-party artwork, generated font, or outside game content. GCC documents `-ffreestanding` as disabling hosted assumptions and notes that startup need not begin at `main`; linking without standard libraries can still expose compiler helper references. Therefore the build must fail on unresolved symbols and record whether any compiler runtime was linked. Use an explicit SH-4 ABI/endianness/FPU policy; an integer-only fixture may deliberately avoid FPU instructions, but that is only a fixture constraint and says nothing about Dreamcast FPU compatibility.

## Artifact rights and provenance

Use original guest C, linker script and expected-value logic. Admit source, recipe, toolchain identity, raw artifact and expected result as separate manifest items with exact source revision, compiler/binutils versions, target flags, command, output digest/size, direct-load profile/entry, and per-item local-use/redistribution status. Audit any linked compiler runtime or support library separately; do not infer generated binary rights from “the code was compiled locally.” Keep the guest and binary local-only until the project’s publication/license decision authorizes redistribution. No protected firmware, retail media, owner-held content or borrowed assets are needed.

For the upstream comparison, KallistiOS at the observed master ref `38aeee7e9b4e9ad764c4f82a287edee8d228b355` contains `examples/dreamcast/hello/hello.c` (copyright notices for Megan Potter and Falco Girgis) and a Makefile depending on the KOS build rules. KOS’s licensing guide describes its KOS License as BSD-like and requires attribution in source and in binary distributions; it also warns that included components and ports can have other licenses. If a future KOS artifact is selected, pin the source, retain the file’s notices, inspect its exact license and every linked component (KOS, Newlib, GCC/libgcc, ports/assets), and record binary attribution before fixture admission. Repository-level license statements alone are insufficient.

## Verification and bounded acceptance criteria

The source-build journey is useful only if all of these hold:

1. A clean, pinned toolchain recipe builds the guest to an exact flat image at or below the existing 64 KiB scene limit. Record compiler and linker versions/flags, map/entry, artifact hash, and unresolved/linked helper audit.
2. The public installed/relocated package loads that exact artifact with the existing profile and native host. No private emulator symbols, source-tree fallback, new guest loader, or host-side rendering of expected pixels.
3. The C-written guest path uses compiler-produced loop/branch/memory instructions. Retain a disassembly/opcode inventory and demonstrate at least one meaningful instruction/path not present in the current hand-encoded fixture; reject unsupported instructions explicitly.
4. Check independent literal expectations for input-neutral and input-changed guest output (including a background/control region), bounded guest work and exact artifact identity. Add negative controls for changed guest digest, unsupported opcode, missing artifact and wrong expected output. Keep work count distinct from cycles/time.
5. Manifest admits only original source and required toolchain outputs with auditable provenance/rights. No external assets or protected content. Do not redistribute the binary while the owner’s publication authority is open.

This proves a source-to-binary-to-installed-API guest path and selected compiler-generated instruction support. It does not prove KOS execution, firmware boot, retail disc loading, complete C or SH-4 support, accurate cycle timing, hardware compatibility, stable ABI, or public release readiness.

## Confidence and gaps

| Area | Confidence | Reason |
|---|---|---|
| Current API/fixture fit | High | Read current public header, package/host projects and fixture manifest/encoder. |
| Toolchain absent locally | High | Checked executable lookup plus common install-prefix scan; no installation or external binary. |
| KOS example mismatch | High | Pinned source and Makefile explicitly use `printf`, KOS build rules and loader/runtime conventions; Dreamblast’s published API is bounded direct-load. |
| KOS binary rights detail | Medium | KOS licensing guide is clear at repository/file-family level, but exact linked artifact component notices must be inspected if that option is ever selected. |
| First-party C compiler route | Medium | GCC/KOS docs confirm a supported SH-4 source/toolchain route, but this host has no cross compiler and the project’s opcode subset has not been checked against real compiler output. |

## Primary sources

- Current Dreamblast API and manifest: [`dreamblast.h`](../../include/dreamblast/dreamblast.h), [`interactive.json`](../../tests/fixtures/sh4/interactive.json), [`encode_interactive_fixture.py`](../../tools/encode_interactive_fixture.py), [`SceneHost`](../../tools/macos/CMakeLists.txt).
- KallistiOS current repository README, examples index, and toolchain builder: [README](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/README.md), [examples index](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/examples/dreamcast/readme.md), [toolchain builder README](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/utils/kos-chain/README.md).
- KOS sample and license: [hello.c](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/examples/dreamcast/hello/hello.c), [hello Makefile](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/examples/dreamcast/hello/Makefile), [license guide](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/doc/LICENSE.md), [KOS license](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/doc/license/LICENSE.KOS).
- GCC primary docs: [SH options](https://gcc.gnu.org/onlinedocs/gcc/SH-Options.html), [`-ffreestanding`](https://gcc.gnu.org/onlinedocs/gcc/C-Dialect-Options.html), [freestanding and hosted standards](https://gcc.gnu.org/onlinedocs/gcc/Standards.html), [link options](https://gcc.gnu.org/onlinedocs/gcc/Link-Options.html).
