---
phase: 10-compiled-interactive-journey
reviewed: 2026-11-11T01:44:44Z
depth: standard
files_reviewed: 9
files_reviewed_list:
  - tools/macos/SceneHost.m
  - tools/macos/SceneHost.h
  - tools/macos/CMakeLists.txt
  - tools/macos/interactive_selftest.m
  - tools/check_interactive_host.py
  - tests/test_interactive_host.py
  - tools/check_host.py
  - tests/test_host_check.py
  - tools/compiled_artifact.py
findings:
  critical: 0
  warning: 0
  info: 0
  total: 0
  necessity: 0
status: clean
---

# Phase 10 Native Code Review

**Reviewed:** 2026-11-11T01:44:44Z  
**Depth:** standard  
**Files Reviewed:** 9  
**Status:** clean

## Summary

Rechecked the three prior findings and the old native foreground activation fix. The latest-run path validates the native directories and rejects linked or multiply-linked marker files before atomically replacing the marker; the added sentinels cover a parent symlink, leaf symlink, and hard link. Reset validation now requires both the guest poll counter and retired work to replay, with a control that mutates only the reset poll while keeping the final mailbox consistent. LaunchServices cleanup now publishes the self-test handshake before host initialization, scans only for the unique executable image built for this run when the handshake is absent, rechecks the process image before signaling, and waits on the attributed app after the launcher exits. The foreground path checks the actual AppKit activation policy; the background smoke returns before activation. No open source finding remains in this narrow re-review.

I inspected the added portable controls but did not execute tests or launch apps. Final frozen-source evidence is now available: the [Phase 9 full native/UI/audio run](../../../build-phase9-core/host-check/runs/075de7dbfb484ed4855eb611fdf9e29d/report.json) passed with all native stages and the [Release canonical check](../../../build/evidence/check.json) plus [JUnit results](../../../build/evidence/ctest.xml); the [sanitizer check](../../../build-sanitize/evidence/check.json) and [JUnit results](../../../build-sanitize/evidence/ctest.xml) also passed. The [Phase 10 native run](../../../build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/report.json) passed production background smoke, the foreground event/reset positive, and the suppressed-input, wrong-pixel, and missing-output controls. The LaunchServices launcher exited successfully for the negative controls while each app report recorded its expected failure code.

## Narrative Findings (AI reviewer)

No open findings.

---

_Reviewed: 2026-11-11T01:44:44Z_  
_Reviewer: gsd-code-reviewer_  
_Depth: standard_
