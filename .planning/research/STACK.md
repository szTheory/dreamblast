# Stack Research

**Domain:** Portable Dreamcast emulator
**Researched:** 2026-11-09
**Confidence:** Medium; recommendations have not been selected or built.

## Recommended Stack

| Technology | Proposed baseline | Purpose and evidence |
|------------|-------------------|----------------------|
| Portable C | C17 candidate, extensions disabled | Small reference interpreter and native API; matches the owner's preference. Exact-width unsigned arithmetic and explicit endian accesses avoid host-language accidents. Edition remains a phase-level reversible decision. |
| CMake + CTest | Choose minimum from features actually used | Library, runner, tests, install/export and separate consumer. Available locally: CMake 4.4.3; this is an environment observation, not a minimum version or qualification. |
| Clang and GCC | Start with installed Apple Clang 21.0.0; add Linux GCC/Clang checks when executable | Distinct compiler/platform evidence for portability. No toolchain installation or remote CI run has occurred. |
| Original authored guest | Narrow SH-4 instruction source with explicit encoding/build recipe | Avoid firmware and third-party asset prerequisites for the first diagnostic. Store independent expected semantics and exact fixture provenance. |
| Small host-side scripts | Shell/CMake; Python only if its verification benefit is demonstrated | One canonical check and evidence generation. No runtime dependency in the core. |

The core should initially require only the C runtime. No graphics, audio, media
compression, frontend toolkit, or third-party CPU implementation is selected.
No packages were installed during this research.

## Alternatives Considered

| Alternative | When it becomes justified | Current recommendation |
|-------------|--------------------------|------------------------|
| C23 | A required feature and supported compiler matrix demonstrate value | C17 is a candidate sufficient for a small interpreter; compare during implementation. |
| Rust or C++ core | Concrete requirement portable C cannot reasonably serve | Preserve portable-C preference. |
| JIT/dynarec | Profiled workload proves interpreter throughput insufficient | Retain a reference execution path and differential semantics first. |
| GPU backend | Selected playable scene, correctness model and target hardware justify it | Compare against a software reference before adoption. |
| KallistiOS guest toolchain | A selected source-built homebrew outcome requires it | Pin toolchain/source and audit fixture components before admission. |
| LibFuturo dependency | A real consumer can preserve the native Dreamcast semantics | Current gaps recorded in [ARCHITECTURE.md](ARCHITECTURE.md); no dependency selected. |

## Version and compatibility limits

Local version output establishes availability only. No compiler feature probe,
library build, SH-4 cross-build or portable build matrix has run. A future
canonical check should build with strict warnings and sanitizer coverage where
supported, run semantic guests, and exercise a relocated installed consumer.
Do not claim Windows, browser or cross-architecture support from portable syntax.

## Sources

[Primary source checks](SOURCES.md) provide pinned CPU, SDK and API evidence.
The local `cc --version` and `cmake --version` commands supplied environment
versions. These proposals arise from the task's constraints, not a claim that a
particular emulator stack is universally standard.
