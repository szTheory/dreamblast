# Phase 9 Research: Compiled C Feasibility

**Date:** 2026-11-10  
**Status:** Implementation-ready with explicit feasibility unknowns.

## Findings and sources

This synthesis reuses the independent discussion research rather than repeating
the milestone survey: [toolchain](09-TOOLCHAIN-DECISION.md),
[guest/API](09-GUEST-API-DECISION.md), [verification/rights](09-VERIFY-RIGHTS-DECISION.md).
Their candidate toolchain is GNU Binutils 2.47 and GCC 16.2.0, `sh-elf`, C only.
[GCC releases](https://gcc.gnu.org/releases.html) confirms GCC 16.2;
[prerequisites](https://gcc.gnu.org/install/prerequisites.html) and
[configuration](https://gcc.gnu.org/install/configure.html) define host requirements.
Required GMP/MPFR/MPC are present according to the read-only inventory. GCC archive
checksum is not yet established: verify the official archive metadata before any
extract/build. Binutils' reported checksum must also be independently checked.

## Architecture and build order

1. Implement a small locked workspace-local build recipe with archive identity,
   checked containment, explicit limits and retained result/logs; source-build
   Binutils then only GCC `all-gcc`/`install-gcc`, without target libraries.
2. Compile one original non-returning integer-only C entry. Use a linker script
   for the existing load/entry address, flat image <=64 KiB and declared BSS.
   Guest initializes the selected PVR mode, executes Maple GETCOND and writes
   input-dependent pixels through volatile memory. No hosted runtime/ELF loading.
3. Inspect actual output. Gate unresolved symbols/runtime/sections/disassembly;
   do not predict that flags guarantee supported opcodes. Implement only narrow
   sourced integer behavior if the real guest requires it; stop at broad expansion.
4. Exercise exact image and Core identities through installed and relocated
   independent consumers, with semantic expectations and distinct negative controls.

Suggested flags are scope controls, not compatibility proof: `-m4-nofpu -ml`,
freestanding/no builtins/no stack protector/no PIC or PIE/no unwind tables,
integer-only source, no division/helpers. Use a measured optimization choice
after inspecting the emitted result; do not silently mutate the source into an
assembly array to make the gate pass. The public
[GCC SH options](https://gcc.gnu.org/onlinedocs/gcc/SH-Options.html) define the
target/endianness choices; Renesas' public SH-4 software manual remains the
instruction semantic reference for any additions.

## Adversarial synthesis and pitfalls

- A real compiler does not prove a usable guest: require actual compiled-C
  control/data flow, guest Maple input and independent full-frame pixel semantics.
- A printed version string is not exact compiler provenance. Pin archives/recipe,
  actual executable identity, prerequisite/configuration and generated artifact.
- Missing host documentation tools may be avoidable for compiler-only targets;
  investigate before retrying inside the original limits, without system installs.
- Keep source-built toolchain cost out of every fast check. Measure once; reuse
  qualified exact tools and guest artifacts when identity matches. Final CI
  placement follows measured cost, not a speculative cache or unrun hosted claim.
- Existing v0.2 host evidence is historical baseline. It neither qualifies this
  compiled guest nor justifies foreground/audio work in a phase that changes no
  native seam. Preserve unavailable observations and the CUA stop.

## Validation Architecture

Use the existing CMake/CTest C17 and isolated Python standard-library checks.
The first plan must supply the source-to-installed-consumer vertical tracer,
including useful verification before expansion. Plan commands must be concrete
and bounded; scripts named in the discussion are proposals, not existing tools.

Verify build lock/schema/containment/archive mismatch and limits with small
controlled inputs; verify the real positive toolchain/guest path separately.
For the compiled image, check independent neutral/A color-region/background
expectations after real guest Maple transactions, supported bounded stop/progress,
same artifact in relocated SDK with original prefix hidden, explicit wrong result,
missing artifact/output, wrong identity, unsupported executed opcode and timeout/
harness controls. Ordinary helper-only tests cannot substitute for actual failing
children or positive compiled execution. Keep expected pixels/source arithmetic
independent from emulator output; hashes prove identity/repeatability only.

Run `sh scripts/check.sh` for portable regression and its configured sanitizer
variant where affected. Retain fresh check/artifact results and useful per-task
checks; avoid duplicating unchanged full suites after documentation-only edits.
No human-only validation is required for this phase.

## Unresolved facts

Exact official GCC checksum/signing-key evidence, macOS compiler build behavior,
actual generated ISA and real build cost await execution. They are explicit hard
gate observations, never inferred passes. The current two-job/12-GiB/90-minute
limits bound the attempt; material changes require a scope/resource decision.
