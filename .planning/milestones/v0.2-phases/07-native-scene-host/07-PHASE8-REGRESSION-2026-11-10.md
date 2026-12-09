# Phase 7 retained regression check — 2026-11-10

Phase 8's final current-source profiles retain the installed/relocated package,
real AppKit responder and production drawing, Audio Queue callback, reset and
lifecycle criteria. Both fresh canonical profiles executed the exact 14-suite
required inventory with zero failed or skipped JUnit cases. Both native
self-test reports passed: the window was visible and key, focus transitions
were observed, production drawing ran, and the real audio callback consumed
bounded PCM. Callback counters and peak RSS remain scoped to the actual native
self-test process.

The two optional actual-window capture checkpoints were
`unavailable/screen_capture_access_denied`; no capture pass is claimed. Audio
loopback was not attempted, so no audibility or device-output claim is made.

Evidence records:

- Release native aggregate: `build/host-check/runs/255c6447a60f43b48eda542ac37c5626/report.json`
  and `scene-qualification.json`; source manifest `93d66dbb0f1754dd9ee30fcd6cace9f2106ea87c3b365459e789bc246b370a42`.
- Debug ASan/UBSan native package: `build-sanitize/host-check/runs/c4f8cf36866340e2afdaa5e6494df577/report.json`
  and `scene-qualification.json`; source manifest `93d66dbb0f1754dd9ee30fcd6cace9f2106ea87c3b365459e789bc246b370a42`.

Both outer reports bind passing fresh canonical check/JUnit records. Their
46-entry recursive source manifests are stable before/after execution and all
46 hashes match the current tree. This is retained regression evidence; no
suite or native app was rerun for this note.
