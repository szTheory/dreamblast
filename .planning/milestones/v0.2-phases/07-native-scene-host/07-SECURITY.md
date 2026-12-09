---
phase: 07-native-scene-host
status: secured
verdict: SECURED
threats_closed: 13
threats_open: 0
asvs_level: 1
block_on: high
---

# Native host security verification

The independent security auditor rechecked correction ae01ba9 and closed both
previous medium availability findings. The orchestrator persists this result
under the auditor's single-writer contract. No unregistered flags remain.

| Threat | Mitigation | Independently checked evidence | Status |
|---|---|---|---|
| T-07-01 | Pinned fixture admission | tools/macos/SceneHost.m; tests/host-consumer/scene_contract.c | CLOSED |
| T-07-02 | Bounded work and nonblocking regular-file admission | Production and consumer FIFO controls; explicit CPU/audio caps | CLOSED |
| T-07-03 | Copied ring ownership and synchronous disposal | Per-frame sample tags; overflow-gap and reset/close tests | CLOSED |
| T-07-04 | Finite status and relative report labels | Native status templates and normalized evidence labels | CLOSED |
| T-07-05 | Real event, draw and callback paths | Queued NSApplication events, production view cache, actual Audio Queue | CLOSED |
| T-07-06 | Installed package boundary | Imported target containment, dependency and identity guards | CLOSED |
| T-07-07 | Isolated relocation | Original prefix hidden; explicit package path and registry isolation | CLOSED |
| T-07-08 | Exact stale/foreign rejection | Configure identity refusal; linkable foreign archive exit73 | CLOSED |
| T-07-09 | Fresh evidence binding | Before/after source/artifact maps and fresh run/PID | CLOSED |
| T-07-10 | Strict evidence acceptance | Complete unique observations and exact process/artifact identity | CLOSED |
| T-07-11 | Public evidence limits and rights | Portable documentation; local-use rights only | CLOSED |
| T-07-12 | Bounded native JSON | 1MiB read cap before decode; regular files; strict syntax | CLOSED |
| T-07-SC | Dependency restraint | No new third-party dependency or package install | CLOSED |

The auditor independently validated both final Release and instrumented Debug
reports against current source, host, guest, archives and bundles. All eighteen
native observations and twelve portable suites were present; actual Debug host
compile/link files retain ASan/UBSan flags. Production/consumer FIFO refusal took
0.135/0.009 seconds in Release and 0.230/0.156 seconds in Debug. Exact retained
reports are linked in 07-EVIDENCE.md. Security verification does not qualify
whole-window capture, audibility, hardware accuracy or redistribution rights.
