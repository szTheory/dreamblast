# Phase 6 review fixes and final evidence

2026-11-10. WR-01 reproduced through an original diagnostic-profile program
using only the existing instruction set. It loads each Maple, AICA-register and
sound-RAM address through its mailbox, then attempts a load and store. Before
the fix, api_contract fails because device-specific fault classification leaks
into this profile. The fix gates both classification paths on the scene flag.
All six accesses now return the prior generic load/store fault, retire no
faulting instruction and preserve the CPU/RAM snapshot. Existing scene device
fault tests still pass. No admitted fixture bytes, sources or pins changed.

The previously disclosed sample-counter branch is now exercised by a small
same-source private test. It checks atomic overflow refusal at UINT64_MAX-1,
the last valid sample, refusal at UINT64_MAX, valid zero work and reset. No
public test hook or ABI addition was introduced. This meaningful boundary suite
is required in canonical evidence, increasing the final inventory from eleven
to twelve; earlier plan summaries accurately describe their earlier runs.

After the last source edit, sh scripts/check.sh passed all twelve suites, then
DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug
-DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON passed the same inventory.
Both fresh reports retain JUnit, source/configuration identity, exact tested
artifact digests and instrumented installed-consumer evidence. No skipped or
missing suite was accepted. The independent reviewer/verifier acts next;
there is no owner verification task.
