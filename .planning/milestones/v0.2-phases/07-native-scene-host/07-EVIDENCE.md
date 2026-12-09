# Phase 7 Plan 02: retained package and host evidence

All artifact paths below are relative to the repository. Build products, native
reports and generated fixtures remain local and are not committed.

## Portable profiles

The following sequential commands each completed with the exact twelve suites
in `tests/required-suites.json` enabled and passing:

```sh
sh scripts/check.sh
DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON
python3 -I tests/test_host_check.py
```

The Release CTest run took 6.33 seconds; the Debug ASan/UBSan CTest run took
9.10 seconds. The focused native-driver suite passed all ten tests, including
missing, duplicate, skipped, stale, wrong-reason, wrong-PID, and artifact-drift
reports; bounded output and timeout cleanup; real key-loss/recovery and reset
requirements; bare compiler lookup through `PATH`; and safe reuse of a
Debug/ASan/UBSan build from a fresh matching canonical check report. Stale or
missing Debug evidence refuses to reconfigure the existing instrumented cache.

## Final Release package run

Command:

```sh
python3 -I tools/check_host.py --stage all --build-dir build
```

The final run passed in 16.983 seconds of measured suite time (19.9 seconds
wall time). It recorded seventeen unique executed observations. The native
self-test took 1.157 seconds; production default and explicit-override quiet
smokes took 2.374 and 1.408 seconds. Installed and relocated host builds took
2.160 and 2.191 seconds.

Report: `build/host-check/runs/f58fd60808334730843c3b756235c904/report.json`.

| Identity | Value |
| --- | --- |
| Core build ID | `dreamblast-a11be3cb33e71fd0b0e5ff1f1ffd12962a90e62c7f15958f9d7364558232d21d` |
| Core archive SHA-256 | `d6f16472fac0ae3bbd98be5351bd3020aaa2a003eb16540c5627edbb7c1d6a2f` |
| Installed and relocated archive SHA-256 | `2fb7c345a766fdf6f1a89c881d16fb58070cc7d0d29dfe8c63f414441de0b4b0` |
| Host source tree SHA-256 | `3f484d3776836602588367b106b14cb65c053e4a70545a3628e84201c2688de7` |
| Production app bundle SHA-256 | `021e242ed2cdccd3d9ffb11d018fb6cbb29d16af58fc65f70ee78630c1e006e3` |
| Admitted guest SHA-256 | `0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007` |

The self-test app was visible, active and key. It observed two become-key
notifications and one resign-key notification while an ordinary queued Space
event reached the canvas. The tested path included neutral and pressed raw
RGB565 output, the real production `drawRect` path through AppKit's compatible
bitmap cache, a real system Audio Queue callback consuming the pinned guest
PCM, both R and Reset button transactions, and synchronous queue disposal.
The run retained `appkit-neutral.png` and `appkit-pressed.png` beside the native
result; the independent raw/provider pixel expectations were unchanged.
Stale metadata failed at package identity validation. A modified but linkable
archive failed at the exact runtime identity guard. Independent wrong-pixel and
wrong-PCM consumers failed at their named semantic oracles. The copied consumer
and host also passed with the original SDK prefix hidden.

The production-main default-fixture smoke ran without `--fixture`; the separate
override smoke used the exact admitted file, and an altered fixture was refused
before writing a success report. Both production smokes recorded a visible
window and real callback. Their final active/key values were zero, so those
smokes do not establish foreground activation of the normal product window.
The self-test does establish real same-app focus loss and recovery behavior.

## Instrumented Debug native run

Command:

```sh
python3 -I tools/check_host.py --stage package --build-dir build-sanitize --config Debug
```

This passed in 18.754 seconds of measured suite time (22.2 seconds wall time),
with the same seventeen observations and the same host focus transition counts.
The driver reused the existing core only after a fresh Debug canonical report
matched the current source manifest, build ID, archive digest and twelve-suite
inventory. It did not reconfigure the Debug core. The copied installed and
relocated host builds used these observed compiler flags:

```text
Compile: -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
Link:    -fsanitize=address,undefined -fno-sanitize-recover=undefined
```

Report: `build-sanitize/host-check/runs/48cdcc25d32a49af88fd900fa09f3675/report.json`.

| Identity | Value |
| --- | --- |
| Core build ID | `dreamblast-963e7a0b204010e3c94d6d1974ab0df00e19cc25d6699f9380c41f7e7fbed36a` |
| Core archive SHA-256 | `907b94c408e430b69c50c5bbfca6bbf8ff61fb7adcf633c5a10e4a5966a37ee0` |
| Installed and relocated archive SHA-256 | `e98a3787f767fe5ad581a204626ed8d906f6c9ba88ee0670aca1dd4c7a40f4ad` |
| Host source tree SHA-256 | `3f484d3776836602588367b106b14cb65c053e4a70545a3628e84201c2688de7` |
| Production app bundle SHA-256 | `64788e19b6197f08636103b36b9528e5fbdcfb2584904464620111953c59bab8` |
| Admitted guest SHA-256 | `0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007` |

## Evidence limits and rights

The drawing oracle invokes the real AppKit view cache path and checks the
flipped-view placement. It is not a screenshot of the actual window. Callback
consumption proves that guest PCM reached the real callback buffer; it does not
prove loopback, audibility or device output. The production quiet smokes and
self-test use zero queue volume. Hardware timing and synchronization remain
unqualified. Fixture admission covers local testing only; redistribution and
publication rights remain unresolved. No user firmware or game content was
used.


## Final independent-review regression evidence

These reports supersede the earlier seventeen-observation reports for the review
corrections. Both canonical portable profiles executed their complete twelve-suite
inventory after the last source edit. The focused host-driver suite executed all
its strict JSON, deadline, identity, artifact and observation refusal controls.
Both native reports passed all eighteen required observations, including production
host and independent consumer refusal of FIFO fixtures without a writer.

### Release final review run

Report: `build/host-check/runs/59f742c7fed4423597e0748c1c1cd3a4/report.json`.

Canonical outcome: passed; canonical wall time 10.025394292 seconds. Native measured stage total: 18.396 seconds.

- core_build_id: `dreamblast-a11be3cb33e71fd0b0e5ff1f1ffd12962a90e62c7f15958f9d7364558232d21d`
- core_archive_sha256: `fab3124994472259ae3eec206d37b888b2d501b9225b4649e179d80c33189272`
- installed_archive_sha256_before: `7b9174e69d2520354ca5d217f8943181c8da29d6661194b61b038b336a9b28c1`
- host_source_sha256: `74f90f119a7ab236158a1b576276c551012b731b57dfdf8954ca19e33ca7fa9a`
- app_bundle_sha256: `1241de802e4c0d51cd6002e187833b9f3d0f737c782964600fce765b9ff55b5a`

Focus notifications: became key 2, resigned key 1. Keyboard Reset: `{"space_reset": true, "tab_focus": true}`. PCM diagnostics: `{"available": true, "captured_frames": 512, "expected_sample": 0, "first_mismatch_frame": 4294967295, "first_mismatch_sample": 18446744073709551615, "first_nonzero_offset": 0, "guest_frames_checked": 512, "observed_left": 0, "observed_right": 0, "producer_end_sample": 5159, "ring_copied_frames": 512, "silent_frames_checked": 0, "start_sample": 3527}`.

Both production quiet smokes measured queue volume zero with successful native volume query. Actual-window pixels, loopback and audible delivery remain unqualified.
### Debug final review run

Report: `build-sanitize/host-check/runs/9fcbe113554046ddb948ecfcebede736/report.json`.

Canonical outcome: passed; canonical wall time 9.597031458 seconds. Native measured stage total: 20.717 seconds.

- core_build_id: `dreamblast-963e7a0b204010e3c94d6d1974ab0df00e19cc25d6699f9380c41f7e7fbed36a`
- core_archive_sha256: `907b94c408e430b69c50c5bbfca6bbf8ff61fb7adcf633c5a10e4a5966a37ee0`
- installed_archive_sha256_before: `c05d98ff1af1d7914af15650120fd538d5b8cc4c0cf0ec6a046ab964b1a1be15`
- host_source_sha256: `74f90f119a7ab236158a1b576276c551012b731b57dfdf8954ca19e33ca7fa9a`
- app_bundle_sha256: `b53f80c2d3f062ac656149c071b0e843c533903fc38229935de1b7ee9747d971`

Focus notifications: became key 2, resigned key 1. Keyboard Reset: `{"space_reset": true, "tab_focus": true}`. PCM diagnostics: `{"available": true, "captured_frames": 512, "expected_sample": 0, "first_mismatch_frame": 4294967295, "first_mismatch_sample": 18446744073709551615, "first_nonzero_offset": 0, "guest_frames_checked": 512, "observed_left": 0, "observed_right": 0, "producer_end_sample": 5161, "ring_copied_frames": 512, "silent_frames_checked": 0, "start_sample": 3534}`.

Both production quiet smokes measured queue volume zero with successful native volume query. Actual-window pixels, loopback and audible delivery remain unqualified.
