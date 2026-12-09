# Phase 6 retained regression check — 2026-11-10

Phase 8's final current-source portable profiles retain the Phase 6 input,
guest-causality, PCM, separate-operation-unit and reset criteria. Both fresh
canonical profiles executed the exact 14-suite required inventory with zero
failed or skipped JUnit cases; `interactive_devices`, `audio_counter_boundary`,
and `interactive_provenance` were present in both. The artifact-bound replay
also records separate retired-work and sample advancement, neutral/pressed
guest pixels and PCM spans, copied snapshots, and reset observations.

Evidence records:

- Release native aggregate: `build/host-check/runs/255c6447a60f43b48eda542ac37c5626/report.json`
  and `scene-qualification.json`; source manifest `93d66dbb0f1754dd9ee30fcd6cace9f2106ea87c3b365459e789bc246b370a42`.
- Debug ASan/UBSan native package: `build-sanitize/host-check/runs/c4f8cf36866340e2afdaa5e6494df577/report.json`
  and `scene-qualification.json`; source manifest `93d66dbb0f1754dd9ee30fcd6cace9f2106ea87c3b365459e789bc246b370a42`.

Both outer reports bind passing fresh canonical check/JUnit records. Their
46-entry recursive source manifests are stable before/after execution and all
46 hashes match the current tree. This is retained regression evidence; no
suite or native app was rerun for this note.
