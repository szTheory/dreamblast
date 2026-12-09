---
phase: 11-qualification-and-local-closeout
status: discussed
created: 2026-11-10
---

# Phase 11 decisions

Preparation during Phase 10 execution; no Phase 11 implementation or completion
is claimed. Phase 10 must independently verify before execution proceeds.

## Authorized direction

The selected v0.3 scope includes exact-artifact qualification, measured delivery,
independent integration audit, local milestone archive and cleanup. No further
milestone, publication, license selection, remote/hosted spending or toolchain
bootstrap is authorized. The original bootstrap completed inside its existing
limits; reuse the qualified tools and retain its terminal evidence.

## Decisions

- D-11-01: Use one small read-only qualification aggregator over the existing
  admission/semantic validators and retained raw executed evidence. Bind both
  guest manifests/images, Release and sanitizer Core identities and JUnit/raw
  controls, the old native/audio regression and new compiled-native evidence.
  Reject missing/stale/mixed/skipped/unknown evidence; never rerun semantic
  children merely to aggregate. Artifact consistency does not replace execution.
- D-11-02: Keep exact-guest qualification local. Current hosted workflows are
  gated/unrun; a fresh Ubuntu runner lacks the qualified local tools/manifests.
  Make that prerequisite explicit and fail closed. No binary redistribution,
  new bootstrap window, CI service or invented hosted pass.
- D-11-03: Measure clean-output and repeated-output guest builds separately from
  the completed compiler bootstrap. Compare actual canonical stage costs and
  remove only demonstrated duplicate work: cheap metadata checks for both GNU
  components before source-tree hashing, preserving full positive/content checks.
  Apply only after a before/after measurement demonstrates benefit.
- D-11-04: Preserve original/local-only rights and separate unsupported claims:
  no KOS/general ELF/runtime/retail/cycle/hardware/physical-pixel/audibility claim.
  Capture unavailable remains unavailable. Finish reviews, independent phase
  verification and cross-phase audit before local archive/tag/cleanup on green
  main. Publication remains an owner decision; stop at unselected next milestone.
- D-11-05: All automation starts in the background. Only an explained, bounded
  own-window responder test may activate; timeout alone does not justify focus.

- D-11-06: The output-link safety issue found by the adversarial pass was
  corrected during Phase 10 in a shared private-stage/atomic-write helper,
  with outside-file sentinel tests for both guest lanes and report writes.
  Reuse its clean independent review; qualify regressions without redoing fixes.

- D-11-07: Preserve the exact per-run built and installed SDK archive hashes.
  Current macOS install invokes ranlib and changes only the first BSD symbol-index
  date field; qualify a strict pairwise relation (validated exact header/date,
  identical length and every other byte), never blanket hash equality or broad
  metadata normalization. Any other difference refuses. See11-ARCHIVE-DECISION.md.

## Specialist evidence and alternatives

See 11-DELIVERY-DECISION.md (delivery/performance) and
11-ADMISSION-DECISION.md (adopter/security/rights). The adversarial comparison
rejects enabling the existing Ubuntu workflow without a provisioning route or
rebuilding a 32-minute compiler inside a ten-minute recurring job. Local closeout
is valid only with complete fresh local evidence and explicit hosted limits.

## Deferred

General emulation expansion, alternate toolchains/platform qualification, new
runtime/audio/device support, publication and the next milestone remain out of
scope. Existing CUA no-retry/privacy stops and original resource limits persist.
