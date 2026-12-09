# Phase 8 Plan 01 Evidence

This file preserves the detailed run identities and hashes for the scene qualification and the final portable suite gate. The native aggregate ran before Task 3 added the recurring test registrations; the final canonical check below ran afterward against the completed Plan 01 source tree.

## Native scene qualification

- Aggregate run: `9ac43a9d2bf84dd4afa861d49cbafcfd`
- Record: `build/host-check/runs/9ac43a9d2bf84dd4afa861d49cbafcfd/scene-qualification.json`
- Record SHA-256: `5df40ff76e34c18efd6b46cce3edfd957e37d74b44b49951388da7fe731d04b0`
- Canonical check used by that aggregate: `f6a17798487f49f68dcb3b6de105a348`
- Canonical check report SHA-256: `c4b8f1b3e69ea8e68ff8cf926c6b007d37d5c84dee174adade496c6fc1b0de03`
- Canonical JUnit SHA-256: `451f4f7ec7ab36f8b45acec2d6280f62d8415041eff1b7ec581ec809bc24f819`
- Verification source manifest SHA-256: `07a53e55b83f3f7817731a48a2ad60abf18323b037e5ab75740fb2a9eb0ab89e`
- Admitted guest SHA-256: `0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007`
- Core archive SHA-256 in this aggregate: `fab3124994472259ae3eec206d37b888b2d501b9225b4649e179d80c33189272`
- Native app PID/executable SHA-256: `78744` / `3a67e0729eb9bcc67d3bddfb9d8bc2f2ef1bb05636193fb3ca2ed62b3e43e5ad`
- Native report SHA-256: `dbd2b499e65f157c6d09e7dd5254204123562328995c0f1cb58efbb7b128c1ac`
- App bundle SHA-256: `51661298bf7cbbd4b6a2f9dca39e1d0493938dc3f27be897e90b905fe49220de`
- Native interval: 585,191,000 ns from the first scripted input through the checked output/callback observation.
- `getrusage(RUSAGE_SELF).ru_maxrss`: 199,294,976 bytes.

| Native observation | Measured value |
| --- | ---: |
| Requested / completed retired instructions | 46,520 / 46,520 |
| Requested sample frames | 23,811 |
| Produced sample frames / bytes | 23,791 / 95,164 |
| Successful snapshots / snapshot requests | 38 / 39 |
| Audio callback entries | 72 |
| Guest frames copied from the ring by callbacks | 14,872 |
| Callback zero-fill frames | 4,584 |
| Reset count | 4 |

The app’s audio-state counters span resets; run counters include setup and reset API calls. Ring-copied frames are independently bounded by produced sample frames. Zero-fill frames are recorded separately and are not treated as guest PCM consumption.

The three negative children ran the unchanged `GUEST_PRESSED` oracle and each exited 1 for its named semantic failure:

| Control | Actual independent reason |
| --- | --- |
| Missing input response | `GUEST_PRESSED: expected RGB565 0xf800 at work 2698; observed pixel=0x07e0; guest input response absent` |
| Blank output | `GUEST_PRESSED: expected RGB565 0xf800 at work 2698; observed pixel=0x0000; blank output` |
| Missing fresh output | `GUEST_PRESSED: expected RGB565 0xf800 at work 2698; observed no fresh frame at pressed checkpoint` |

The fixed public-API replay produced 320×240 RGB565 snapshots at retired work 1597 and 2698, plus 4 silent and 204 pressed stereo PCM16 frames. The exact raw files and SHA-256 values are listed in the scene record above.

## Final canonical portable gate

- Command: `sh scripts/check.sh`
- Run ID: `9cb1262959c544238bc814f7b5dddf0b`
- Report: `build/evidence/check.json`
- Report SHA-256: `806c176682b98993eb17a4671e1d12e695e00e86345b46b5d5780e1a8270b60a`
- JUnit: `build/evidence/ctest.xml`
- JUnit SHA-256: `eb5c7034cf31e9b9cc5fd4c1e5ca47d5f29f47a4c1dd4b3e6f275fd395507200`
- Outcome: passed; 14 required suites discovered and executed, with 14/14 passing.
- Elapsed canonical gate: 13.637 seconds.
- Build identity: `dreamblast-675397a64847a217285807f21e48a78bf28a86c97af6e2999f382d3d20a1a95a`
- Final Core archive SHA-256: `9182ad44b98b8b8bca8e1f62ba7f5deb753123ab2fb6af34eb8a807c419ecb8d`
- Final verification-source manifest SHA-256: `37e3cb05249074070e4ae58b43fa2de531c61325ef0041349ccd198155182a10` (46 files, including workflow, README and verification documentation).

The required inventory retains the original twelve suites and adds `host_driver_contract` and `scene_qualification_contract`. Both new suites run through Python isolated mode under 45-second CTest timeouts.

Focused GUI-free results before the canonical gate: host-driver suite 13/13; scene qualification guard suite 15/15. The scene suite includes refusal checks for missing/drifted check, JUnit, raw and native artifacts; stale run/PID/executable/archive identities; failed, unavailable, skipped or duplicate observations; malformed/oversized/nonregular records; and exact negative-child reasons. The host-driver suite checks bounded child output and timeout cleanup for the owned process group.

## Task commits

- `8bd671473aede87604d890a3f477c6b92cd54e6d` — Task 1 RED guards.
- `89480d6c1ed113675b725c11e0ee655e09f8eb71` — Task 1 tracer implementation.
- `64961b3ddbd9cd85abd2ae847be9e369914c5a7f` — Task 2 RED telemetry and semantic controls.
- `4c89eb675f626564b0ab4a9dd114f1b51a155fd1` — Task 2 telemetry and real negative children.
- `328a63d6859d09ab1cd9ea8865c4ab8f46e79290` — Task 3 RED portability/inventory guards.
- `774a5754120ec1b6d420371b31b8d1fd34328808` — Task 3 required CTest inventory.

## Plan 08-02 executor checkpoint — incomplete

Plan 08-02 Tasks 1 and 2 are implemented and committed. The focused scene,
capture, Debug-reuse, and workflow policy guards pass 20/20. The portable gate
passed all 14 suites before the final reporting fix; the fresh Debug canonical
gate below passed all 14 after that fix. Current-source native closeout remains
incomplete because the foreground availability guard failed in the latest
Release aggregate, and no further AppKit launch is authorized until the owner
confirms the Mac is available.

| Attempt | Exact result |
| --- | --- |
| Prior passing Release aggregate, before the reporting fix | `ddc9835469084acc8450adc99014c1dc`; scene record SHA-256 `2f6309c0e531b3721d0f3d74462ea9641c1ba6520f1dc665f366ff5bc954efb5`; source manifest `883490160a4ed278be34693c119c7a9969c86cdd2b9c9907428a503924580cc5`. It is historical, not current-source final evidence. |
| Current-source Release aggregate | `1d421a36692e404e861cf808949876a3`; overall failed at `installed_native`. The canonical child passed all 14 suites: run `c9d4581906f4449ba8cf16b355bbafed`, report SHA-256 `e5e3c457c9ee7de55d82c50224240ddf8bb97c8e79aad0196347c76d6ca9368b`, JUnit SHA-256 `9460c271411e71c4101eba2fc52b89e6658dc34a2ae8bbdade82da3c4450b5c5`, archive SHA-256 `4d7041e2f7ff0f1520246b0746a091f0ceca9fc9f237651dcdd480aed23071e8`, source manifest `95c7f8cdddcce05aec2deaba6c15af7c2d7a2eec47fbf29045d0f4e88b489189`. |
| Current-source Debug sanitizer canonical gate | `9643b7242b98435fa0457bd12434cc02`; passed all 14. Report SHA-256 `c448d259e674d20f727e1d1a2794e4c57b418f09331f999ffdf8fe69cbb44900`, JUnit SHA-256 `d02f2a32ca6d41307acfecf90d66b29c8abf89af1593bff5ab56c618b8e2bc6f`, archive SHA-256 `89befd9502dd43f0d4c9c06794ebfa35e48238b6c3a7fdf7622111c97f8e44c8`, source manifest `95c7f8cdddcce05aec2deaba6c15af7c2d7a2eec47fbf29045d0f4e88b489189`. |
| Current-source native launch observation | Release run `1d421a36692e404e861cf808949876a3` launched PID `15323` with executable SHA-256 `5a0b98ec86772ea6761f551d18ae7994538c8648cf87d308b1557dffbb04f97a`. Its window was visible, but `window_key=false` and `application_active=0`; it failed `NATIVE_FOREGROUND_UNAVAILABLE` before the native qualification record. No capture result or passing current-source scene record was produced. |

The preceding passing Release run's actual self-test app report was bound to PID
`93231` and executable SHA-256 `5a0b98ec86772ea6761f551d18ae7994538c8648cf87d308b1557dffbb04f97a`;
its report SHA-256 was `07fe364eb6c628a28b7809d8d214daf7684808e34bfabed6d6f6e29d94d40931`.
Its measured `getrusage(RUSAGE_SELF).ru_maxrss` was 196,886,528 bytes for that
self-test app process, including its lifecycle and capture preflight. Both
capture checkpoints were explicitly unavailable with
`screen_capture_access_denied`; no prompt was requested. These values are
historical because that run predates the final reporting fix and source manifest.

The first Debug package attempt exposed a self-referential canonical reuse
record and failed JSON serialization; it is not passing evidence. The fix copies
the reuse identity, and its regression plus all focused guards pass. Pending
owner availability, execute sequentially:

1. `python3 -I tools/check_host.py --stage all --build-dir build`
2. `python3 -I tools/check_host.py --stage package --build-dir build-sanitize --config Debug`

The first command runs the Release canonical gate once before native work. The
second consumes the fresh Debug canonical evidence already recorded above. Do
not mark Plan 08-02 or Phase 8 complete until both current-source native records
are valid and the parent completes its independent closeout work.


## Final reviewed-source qualification — 2026-11-10

The owner confirmed the Mac was available. The orchestrator corrected the review
finding that scene-interval time was mislabeled as process entry. Native main now
records process entry separately; the later measurement checkpoint remains an
explicit interval field. A meaningful chronology regression failed before the fix
and all21focused guards passed afterward. No product UI/Core/guest change occurred.

The current reports below supersede the incomplete checkpoint and historical runs.
Release --stage all executed the canonical gate exactly once; Debug package reused
the fresh isolated sanitizer canonical gate. Both canonical profiles executed all14
required suites, and both native qualification records validated. Of23observations,
21required observations passed and2capture checkpoints remained unavailable. Missing
capture is never counted as captured-pixel evidence. No loopback, audibility,
hardware accuracy, hosted CI, redistribution or publication claim is made.

### Release

- `build/host-check/runs/255c6447a60f43b48eda542ac37c5626/report.json` — SHA256 `ace7b208cf56d06dc767fda83851e3f4e886c2504e0677388ae9a40f3629dcce`
- `build/host-check/runs/255c6447a60f43b48eda542ac37c5626/scene-qualification.json` — SHA256 `1886e7ef421ccb261061c3ed76c9876c0916c0c318b3d974b15450533fad19fa`
- `build/host-check/runs/255c6447a60f43b48eda542ac37c5626/installed-native-result.json` — SHA256 `6968bcec36dc7447bc6e3abd834728efbecd7b432b1632141cfc548003d0c4dc`
- Canonical run `0e7c1494089742a0a3529588d2baef3b`; source manifest `93d66dbb0f1754dd9ee30fcd6cace9f2106ea87c3b365459e789bc246b370a42`; Core build `dreamblast-675397a64847a217285807f21e48a78bf28a86c97af6e2999f382d3d20a1a95a`.
- Build archive `4d7041e2f7ff0f1520246b0746a091f0ceca9fc9f237651dcdd480aed23071e8`; installed/relocated archive `67351445d01d443a298c4c3de3f3d2d37d196c15a68c46b1bbb80be65611b1bf`; production bundle `28a8b76360fb5360edf573bc58988adb9984896066d2195fad42b780cbec79cc`.
- Native self-test PID `64360`, executable `4333c633f92a41107b21a63eb1f7f5c5fe38e6b0fc14c8e71c5fd9584901fbe8`; own-process peak RSS `198656000` bytes; declared monotonic interval `614854000`ns. RSS includes the self-test lifecycle/preflight and is not a Core or production memory budget.
- Counters: `{"callback_consumed_frames": 16651, "callback_entries": 77, "callback_zero_fill_frames": 5365, "completed_retired": 45419, "produced_sample_bytes": 97996, "produced_sample_frames": 24499, "requested_retired": 45419, "requested_sample_frames": 24519, "reset_count": 4, "snapshot_count": 37, "snapshot_requests": 38}`.
- Canonical total `5.556691958` seconds; native aggregate recorded stage sum `21.705` seconds. Largest stages: `[["canonical_check", 5.674], ["installed_host_build", 2.371], ["relocated_host_build", 2.002], ["production_default_smoke", 1.734]]`. Local timings do not qualify hosted costs.
- Focus: `{"application_active": 1, "became_key_count": 2, "resigned_key_count": 1, "window_key": true, "window_visible": true}`. Both capture checkpoints: unavailable/screen_capture_access_denied, no prompt.

### Debug

- `build-sanitize/host-check/runs/c4f8cf36866340e2afdaa5e6494df577/report.json` — SHA256 `c29e214d96679f010b4ebb11d0fb296617db8941f56f2d5e7c7eb6cae137ff37`
- `build-sanitize/host-check/runs/c4f8cf36866340e2afdaa5e6494df577/scene-qualification.json` — SHA256 `87c6418b4663662188010abbef96a8529d11a3cc05b9ff0e52d7359b7668ecc9`
- `build-sanitize/host-check/runs/c4f8cf36866340e2afdaa5e6494df577/installed-native-result.json` — SHA256 `894843ad6815e813cd99ab1dd528ca1aeedaa40068c8d48f4f14afcd3f3afd5d`
- Canonical run `112df43acb5b4e2684be388eb20ced37`; source manifest `93d66dbb0f1754dd9ee30fcd6cace9f2106ea87c3b365459e789bc246b370a42`; Core build `dreamblast-44d3d0577b50354626dbac3c9ce1ec35e4098fbbe36dd12e94c729a74a7f0519`.
- Build archive `89befd9502dd43f0d4c9c06794ebfa35e48238b6c3a7fdf7622111c97f8e44c8`; installed/relocated archive `1e3a256149d0ed25d5ddbac9f0878a2c1552aab3c58434a529b0c774eba80ae8`; production bundle `db4bacab8722693b78d0e85462eefe6810d29471afbe2c8fa9f372b7e6fcf8eb`.
- Native self-test PID `81383`, executable `1a828c7b7da90f9cd11226ecac28bef7885489211d4a16420c9aa10557852a0b`; own-process peak RSS `557121536` bytes; declared monotonic interval `627944000`ns. RSS includes the self-test lifecycle/preflight and is not a Core or production memory budget.
- Counters: `{"callback_consumed_frames": 16170, "callback_entries": 79, "callback_zero_fill_frames": 6870, "completed_retired": 45419, "produced_sample_bytes": 97728, "produced_sample_frames": 24432, "requested_retired": 45419, "requested_sample_frames": 24452, "reset_count": 4, "snapshot_count": 37, "snapshot_requests": 38}`.
- Canonical total `9.353934916` seconds; native aggregate recorded stage sum `17.546` seconds. Largest stages: `[["relocated_host_build", 1.839], ["installed_host_build", 1.817], ["production_default_smoke", 1.806], ["fixture_admission", 1.649]]`. Local timings do not qualify hosted costs.
- Focus: `{"application_active": 1, "became_key_count": 2, "resigned_key_count": 1, "window_key": true, "window_visible": true}`. Both capture checkpoints: unavailable/screen_capture_access_denied, no prompt.

Current final checks preserve all original suites and add useful GUI-free guards.
The native aggregate reuses the proven Core after its single canonical invocation;
no cache, new dependency, speculative concurrency or hosted execution was added.
Independent code/UI correction review and verifier-owned Phase5–7 regression
fingerprints are the remaining parent-owned gates; source qualification is current.
