# Phase 11 Delivery Decision

**Scope:** where the exact compiled journey is qualified, and which measured
duplicate work is safe to remove. This is a recommendation for Phase 11 after
Phase 10 closes; it does not authorize another bootstrap or publication.

## Evidence

- [Phase 9 bootstrap record](../09-compiled-c-feasibility-tracer/09-BOOTSTRAP.md):
  one Apple Silicon macOS GNU Binutils/GCC bootstrap completed in 1,940.11 s,
  under its original 5,400 s, two-job, 12 GiB caps. No renewal was authorized.
  Docs say other bootstrap hosts are unqualified; source archives stay local.
- [Phase 9 canonical reports](../../../build-phase9-core/evidence/check.json)
  and `build-phase9-sanitized/evidence/check.json` are historical 18-suite passes
  at 23.755 s (Release) and 32.223 s (Debug ASan/UBSan). They predate Phase 10.
- [Phase 10 build measurements](../../../build-phase10/guest-build-measurements.json)
  use the already qualified toolchain and a missing guest-output directory for
  “clean”: 0.281 s total / 0.106 s compiler stage. Repeated output: 0.297 s /
  0.115 s. Both produce the same admitted 216-byte image SHA; `guest.map` differs.
  These are two local observations, not a toolchain rebuild or stable benchmark.
- The current workflow is manual-dispatch only, gated by repository variables,
  and its two fast lanes run on `ubuntu-24.04` with 10-minute limits. A fresh
  checkout lacks the local `build-phase9` and `build-phase10` manifests/tools.
  Hosted workflows are disabled/unrun, so there is no hosted pass to report.
- Guest source and generated binaries are authorized for local use;
  redistribution/publication is not. The exact Phase 10 journey is still being
  implemented, so these measurements do not qualify its native-host behavior.

## Alternatives

| Placement | Benefit | Cost / failure mode |
| --- | --- | --- |
| Enable current Ubuntu canonical matrix | Existing GCC Release and Clang sanitizer lanes | Fresh runners lack the admitted SH-4 toolchain/manifests; checks fail at admission. Rebuilding tools is not part of this workflow or authorized bootstrap. |
| Rebuild the toolchain in hosted CI | Self-contained fresh runner | Repeats a 32-minute local bootstrap within a 90-minute bound; current job timeout is 10 minutes. It reopens the one-time bootstrap budget and still needs a qualified host/prerequisite route. |
| Keep exact-guest qualification local for this milestone | Uses the admitted workspace tools and exact local artifacts in both required configs | No hosted CI claim; preserve hosted workflows as gated/unrun. Requires fresh local Release and sanitizer evidence before closeout. |

## Recommendation

Use the third placement for this milestone: after Phase 10 finishes, run the
canonical `scripts/check.sh` locally in Release and Debug ASan/UBSan against
the exact admitted Phase 9 and Phase 10 artifacts, plus the authorized native
host checks. Keep the current hosted workflow gates closed and mark hosted CI
unrun. Do not enable the Ubuntu canonical matrix until its missing toolchain
prerequisite has an authorized, reproducible provision path. Do not commit or
publish guest/toolchain binaries. A later CI service or new bootstrap budget is
a separate owner decision.

For the measured duplicate-work remedy, change `attest_tools()` only if Phase 11
confirms the current cost. It checks Binutils metadata and immediately hashes
that full source tree before checking GCC metadata. Use two passes: validate the
cheap locked pins, extraction records, paths and bounds for both components;
only after both pass, hash both source trees and perform retained-build-product
checks. This makes a malformed GCC record fail before scanning the Binutils
tree while retaining full content verification on valid records. Keep all
positive attestation and content-substitution controls mandatory.

## Phase 11 evidence plan and failure modes

1. Once Phase 10 is complete, record fresh elapsed time and exact identities for
   multiple absent-output guest builds and repeated-output builds. Do not call
   these “clean bootstrap” runs. Keep the current original bootstrap deadline.
2. Measure the two-pass attestation before and after on the same qualified local
   tree. Include malformed second-component metadata and actual source-content
   changes; require the same refusal classes and full hashes on valid inputs.
   Keep the change only if measured cost improves and controls still pass.
3. Run fresh canonical Release and sanitizer checks. Retain stage and total
   times, executed-suite inventory, exact manifests/images, positive semantics,
   and expected rejection controls. Historical Phase 9 numbers are comparison
   data only; Phase 10 native results are separate evidence.
4. Report only local runs actually performed. Missing toolchain, missing or
   skipped observations, changed identity, or failed negative controls block
   qualification; a successful compiler command alone is not a pass.

**Decision status:** recommended; implementation and Phase 11 execution remain
after the Phase 10 boundary.
