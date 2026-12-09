---
phase: 18-real-c-debt-and-closeout
plan: 07
subsystem: testing
tags: [Dreamcast, AppKit, LaunchServices, native-qualification]

requires:
  - phase: 18-real-c-debt-and-closeout
    provides: frozen Release and sanitizer artifacts plus validated headless evidence
provides:
  - hashed pre-run archive reconciliation and preserved native launch refusals
  - owner-approved direct-executable qualification path and AppKit startup refusal evidence
  - explicit record that LaunchServices delivery remains unqualified
affects: [phase-18-closeout, v0.5-qualification]

actuals:
  tokens: 5778
  tasks: 2
  commits: 2

tech-stack:
  added: []
  patterns:
    - preserve existing shared evidence before a writer can replace it
    - represent a failed exact-artifact lane as a refusal, never a pass

key-files:
  created:
    - .planning/phases/18-real-c-debt-and-closeout/18-CLOSEOUT.md
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/pre-run-phase14.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/native-positive.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/native-controls.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/qualification-refusal.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/native-positive-signed-refusal.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/native-positive-metadata-refusal.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/native-positive-explicit-target-refusal.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/launchservices-registration-api.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/native-positive-nsworkspace-refusal.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/native-positive-launchservices-refusal.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/native-controls-launchservices-refusal.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/launchservices-restart-refusal.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/launchservices-host-diagnostic.json
    - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/SHA256SUMS
    - .planning/phases/18-real-c-debt-and-closeout/18-07-SUMMARY.md
  modified:
    - .planning/STATE.md
    - .planning/phases/18-real-c-debt-and-closeout/18-CLOSEOUT.md
    - tools/check_paced_host.py
    - tools/qualify_paced.py
    - tests/test_paced_host.py
    - docs/compiled-guest.md
    - docs/verification.md
    - tools/macos/paced/CMakeLists.txt

requirements-in-scope: [QUAL-09, QUAL-12]
requirements-completed: []
coverage:
  - id: D1
    description: "Pre-run Phase14 qualification and native evidence were reconciled with v0.4, and two unarchived shared reports were preserved before writes."
    verification:
      - kind: other
        ref: ".planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/pre-run-phase14.json and preserved scratch digest check"
        status: pass
    human_judgment: false
  - id: D2
    description: "The current frozen-artifact positive and controls native observations are qualified."
    verification:
      - kind: integration
        ref: "tools/check_paced_host.py verify-positive and verify-controls on the frozen Release SDK"
        status: fail
    human_judgment: true
    rationale: "The owner approved direct executable launch to qualify AppKit guest behavior while leaving LaunchServices delivery unqualified. The executable reached AppKit but aborted in RegisterApplication before guest observations. LaunchServices is running and LSRegisterURL returned -10822; the evidence shows a host registration failure but does not establish that the daemon is down. A privileged restart is an optional host repair, not an emulator prerequisite."

duration: "Original LaunchServices positive/controls 4.313 s; signing/metadata/explicit-target/NSWorkspace retries 12.077 s; direct positive attempt 2.068 s (2.048 s build; 0.019 s AppKit startup); focused driver/host/evidence checks passed; privileged service restart could not be performed"
completed: 2026-12-04
status: complete
---

# Plan 18-07: Background paced evidence and closeout handoff

**The owner selected direct executable startup for the paced AppKit lane. The first attempt aborted in AppKit registration under the Codex harness; rerun from Claude Code, the background positive passed, controls passed 3/3 and the read-only qualifier accepted the exact frozen artifacts. LaunchServices delivery remains unqualified. Signing is deferred until distribution.**

## Performance

- **Native positive:** 2.393 s; stopped at `NATIVE_LAUNCH` before observations.
- **Native controls:** 1.920 s; stopped at `NATIVE_LAUNCH` before observations.
- **Signed-bundle positive retry:** 2.045 s total, including a 1.851 s build; stopped at the same `NATIVE_LAUNCH` error before observations.
- **Bundle-metadata positive retry:** 2.101 s total, including a 1.914 s build; stopped before observations.
- **Explicit-target positive retry:** 2.101 s total, including a 1.631 s build; stopped before observations.
- **NSWorkspace helper positive:** first attempt ended in a helper crash at 3.245 s; after fixing error reporting, the second returned error code 259 at 2.584 s. Neither produced a native report.
- **Owner-approved direct positive:** 2.068 s total, including a 2.048 s build; the exact executable ran for 0.019 s, then AppKit aborted in `RegisterApplication` with `SIGABRT` before guest observations.
- **Targeted LaunchServices restart:** `launchctl kickstart -k` refused with exit 150 because System Integrity Protection protects the critical service; no system setting changed.
- **Unprivileged service signal:** `launchctl kill SIGTERM` was refused with “Not privileged to signal service.” `launchctl print` showed the daemon running as PID 141 before and after. The noninteractive admin attempt reported that a password is required; no credential was available to the agent.
- **Paced qualifier:** 0.371 s; refused with `identity_mismatch` because the latest pointer still referenced the archived v0.4 native runs.
- **Host wait:** not measured.
- **Tasks attempted:** 2

## Accomplishments

- Verified the Phase14 owner marker and pointer schema; the original native run IDs, qualification, records and outputs match archived v0.4 evidence.
- Preserved both unarchived root-level paced reports before running native writers. The committed pre-run manifest contains their digests and archive-match state, without host paths.
- Preserved the two current launch refusal records, captured the exact qualifier refusal, and verified the evidence SHA256SUMS file.
- A historical ad hoc-signing experiment returned the same LaunchServices error. Signing is not used or required for local qualification and is deferred until distribution work; the paced build remains unsigned.
- The metadata and explicit bundle-target positive retries also failed. A modern NSWorkspace URL launch was tried; the first helper had an error-reporting bug, and the corrected helper received no app and code 259. That temporary helper was removed.
- Implemented direct-executable launch with exact Mach-O image, PID/process-group attribution, bounded output and cleanup. The native report remained at its startup handshake because AppKit aborted in `RegisterApplication`; no guest observations were produced.
- Tightened the driver to classify a startup-only report as `NATIVE_LAUNCH`, and added controls rejecting LaunchServices records, wrong process groups, foreground-tagged background runs and stale handshakes.

## Resolution

The AppKit abort was specific to the Codex harness launch context. From Claude Code the direct-executable positive passed (19 ticks, 40 draws, 2.9 s total), controls passed 3/3 (3.2 s), both checks passed 50 of 50 suites, and `qualify_paced.py` passed. The control ledger pin moved from 41 to 48 driver controls with a recorded history entry. Evidence is in `18-EVIDENCE/` (`native-positive.json`, `native-controls.json`, `paced-qualification.json`) with the earlier abort kept as `native-positive-codex-appkit-refusal.json`.

## Failure and limits (historical, Codex harness)

- The original positive and controls, signed positive retry, metadata positive retry and explicit-target positive retry all stopped before observations. The structurally valid app bundle contains its executable, so `kLSNoExecutableErr` is misleading as a bundle-level diagnosis.
- `LSRegisterURL` returned `-10822` (`kLSServerCommunicationErr`), which Apple defines as a communication problem with the server maintaining the LaunchServices database; the daemon is running. NSWorkspace returned no app and code 259. `mdutil -s` separately reports Spotlight disabled while `com.apple.metadata.mds` is running; the evidence does not establish that Spotlight caused the LaunchServices error. The emulator core does not use Spotlight, no setting changed, and no global Spotlight change is requested. The separate `spctl` error for Terminal does not establish that SystemPolicy is down or that signing is required.
- Direct `execve` starts the AppKit binary but AppKit itself aborts while calling `RegisterApplication` during `NSApplication` initialization. AppKit behavior for this frozen candidate remains unqualified until the startup failure is resolved. Spotlight is unrelated; code signing is not used.
- The driver did not advance its latest pointer after either refusal. The qualifier correctly refused the old pointer and removed the stale working qualification file; the original remains byte-identical in the v0.4 archive.
- No native guest observations were produced for the frozen candidate. No foreground, own-window or legacy native lane was used. Controls were not run after the direct-launch positive failed, as required by the positive-first gate.

## Next Phase Readiness

Plan 18-07 native acceptance passed on the exact frozen artifacts. Phase 18 is
ready for its verification gates: code review, verifier, security review,
milestone audit, local archive and tag. LaunchServices delivery remains
unqualified, signing and notarization are deferred to distribution, and all
release and remote gates stay intact.
