---
phase: 18-real-c-debt-and-closeout
review: 18-REVIEW.md
recorded: 2026-12-04
---

# Phase 18 review disposition

Review: 17 findings (1 critical, 10 warning, 6 info), standard depth, no exploitable security problem found.
Rule applied: after the frozen qualification, only a defect with an obvious, narrow fix is changed. Anything that alters classification, pinned GCC outcomes or lane contracts is recorded as debt, because it would need a new frozen run.

| Finding | Severity | Disposition | Note |
| --- | --- | --- | --- |
| CR-01 | critical | fixed | `tools/linux_portable.py` cleanup used an undefined name; it now removes `build_environment['BUILDX_CONFIG']`. Release and sanitizer checks, native positive and controls and the qualifier were rerun after the change. |
| WR-01 | warning | deferred | Timeout and missing-docker errors are recorded as `image_build_failed`; the `TimeoutError` branch is dead. |
| WR-02 | warning | deferred | A pruned recorded image has no rebuild fallback; delete `image.json` by hand. |
| WR-03 | warning | deferred | Failed and unavailable Linux results exit 0; a broad preflight `except` reports tool bugs as `preflight_blocked`. |
| WR-04 | warning | deferred | The Linux portable lane needs retained full-tier artifacts, exactly 167 vector entries, the Core line limit and an arm64 host. |
| WR-05 | warning | deferred | The portable JUnit check counts test cases only; `verification.validate_junit` is stricter. |
| WR-06 | warning | deferred | A fatal refusal inside the GCC worker pool does not cancel pending cases. |
| WR-07 | warning | deferred | GCC child processes inherit the host environment; `CPATH` can alter the closed header set. |
| WR-08 | warning | deferred | Harness timeouts under load can pin as failures and cause spurious manifest drift. |
| WR-09 | warning | deferred | Selector `!`/`not` binds looser than `&&`/`\|\|`. Fixing it can change pinned outcomes, so it needs a new measured corpus run. |
| WR-10 | warning | deferred | `validate_comparison_record` does not pin the baseline commit or identity (checked only at record production). |
| IN-01 to IN-06 | info | deferred | Final-arm identity not tied to current sources, repeated archive opens, unlocked `latest.json` update, dead code, non-atomic A/A output, stale README Linux wording, Linux ASan stub question. |

Deferred items carry to the next milestone's debt list.
