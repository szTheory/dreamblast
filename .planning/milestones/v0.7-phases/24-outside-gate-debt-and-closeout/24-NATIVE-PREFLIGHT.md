# Phase 24 native paced-lane preflight (plan 24-06)

A preflight on the current tree, not qualification evidence. FINAL REF (plan 24-08) reruns the lane. Everything ran in the background, own window unavailable, with no focus taken, no foreground launch and no administrator action. No other check, build, lane or container of this project was running (`ps` showed none; one `ctest` of another project's own build directory was present and untouched).

Tree: HEAD fe34cb41cfa472af8a6ca55c638ae80b584ae0f5 (product tree equal to the 24-05 close).

## Attempt 1: unavailable on the retained Release build (diagnosed)

Command: `python3 -I tools/check_paced_host.py --build-dir build-p24-check-release --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60 verify-positive`

FAIL: IDENTITY_MISMATCH: a Core input differs from the canonical check that built the identity

Diagnosis (measured): the driver compares the SHA-256 of its Core input list with the hashes in the canonical Release check report. Eight inputs were compared; seven matched and `CMakeLists.txt` did not. The cause is commit f405593 (plan 24-05), which moved only the CMake TIMEOUT of `video_guest_contract` after the Release check c62cd030... had run. This is a stale canonical check for this tree, not a Core change and not a host fault. No driver, Core or limit was edited.

Resolution within the existing limits: one more serial full Release check in the background into a separate build directory (`build-p24-pre`, so the cost record's report in `build-p24-check-release` stays as measured):

`DREAMBLAST_BUILD_DIR=build-p24-pre CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DDREAMBLAST_SANITIZERS=OFF`

Result (printed): `COST tier=portable suites=52 seconds=68.411`, `COST tier=local_toolchain suites=21 seconds=12.098`, `PASS: fresh executed evidence validated`, exit 0. This was a cold build on a loaded shared host; its figures are not the recorded costs (those stay the 24-05 figures).

## Attempt 2: positive

Command: `python3 -I tools/check_paced_host.py --build-dir build-p24-pre --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60 verify-positive`

PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable
INFO: paced native run=ac1b2efad6d643ba92a964eb0bcc109e build=2.3s native=0.7s total=3.2s

## Attempt 2: controls

Command: the same arguments with `verify-controls`.

CONTROL paced-native wrong-pixel reason=WRONG_EXPECTED_PIXEL
CONTROL paced-native missing-output reason=MISSING_OUTPUT
CONTROL paced-native suppress-input reason=SUPPRESSED_INPUT
PASS: paced native controls 3/3
INFO: paced native run=284a81ae378045ffad3008d38d84dbef build=1.9s native=1.0s total=3.0s

## Scope and limits

The lane checks the host's software-rendered pixels from a directly started bundle executable; it is not LaunchServices delivery, physical display output or console timing. `tools/qualify_paced.py` was not run (not part of the preflight). Not evidence for the final artifact: FINAL REF needs a fresh canonical Release check on the final tree, because any later change to a hashed input (such as `CMakeLists.txt`) makes a retained check stale for this lane. Unknown: whether a later product-tree edit before FINAL REF will occur.

NATIVE PREFLIGHT: AVAILABLE
