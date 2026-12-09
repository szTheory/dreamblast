# Revision audit (API revision 7)

Command: `git grep -n -i -E "api.?revision|revision.?6|0d1af195" -- tools tests docs README.md include src CMakeLists.txt` (return code 0 or 1 only; any other code refuses the audit). One row per hit: `path:line | class | action`.

Classes: static-pin (a literal the header commit updated), live-run-check (follows the header through the helper added in plan 23-07), historical-record (kept at its recorded revision).

## RGB565 format users (format value 1)

The RGB555 value is additive and no scene-profile path changes, so every user below is scene-profile-unchanged and needs no update:

- tests/consumer/compiled.c, tests/consumer/float.c, tests/consumer/interactive.c, tests/consumer/paced.c: assert RGB565_LE for the scene-profile 320x240 tuple. scene-profile-unchanged.
- tests/host-consumer/scene_contract.c: asserts RGB565_LE and writes `rgb565le` raw files for the scene profile. scene-profile-unchanged.
- tests/test_scene_framebuffer.c, tests/test_holly_state.c: assert the scene-profile and video-profile 320x240 snapshot format. scene-profile-unchanged.
- tools/macos/SceneHost.m: draws only the 320x240 RGB565 scene canvas (format check at the snapshot gate). scene-profile-unchanged; the file's static asserts changed (see below).
- tools/check_host.py (output names and sizes `neutral.rgb565le` / `pressed.rgb565le`, tuple 320 240 640 153600 rgb565le): scene-profile-unchanged.
- src/dreamblast.c: the framebuffer copy still emits RGB565_LE for the one existing tuple; the next plan adds the second row.

## Native evidence and host-input hashes

tools/macos/SceneHost.m changed (static asserts say 7), so the host-input hashes read by tools/check_paced_host.py and tools/qualify_compiled.py (and the Core build identity) moved. Committed native evidence that hashes the macOS host source or the host check tools is stale. It was not refreshed here and no native host was launched; its re-run is assigned to the final milestone qualification. The docs stale-evidence passage says so.

tools/throughput.py's closing comparison (the rows near line 696) is historical and kept.

## Rows

CMakeLists.txt:312 | live-run-check | kept: the package version reads the revision from the header at configure time
CMakeLists.txt:314 | live-run-check | kept: the package version reads the revision from the header at configure time
CMakeLists.txt:315 | live-run-check | kept: the package version reads the revision from the header at configure time
CMakeLists.txt:316 | live-run-check | kept: the package version reads the revision from the header at configure time
README.md:103 | static-pin | present-tense statement updated to revision 7
README.md:173 | static-pin | present-tense statement updated to revision 7
docs/measurement.json:29 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:77 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:165 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:175 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:194 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:204 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:223 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:233 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:252 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:262 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:281 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:291 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:310 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:320 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:339 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:349 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:368 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:378 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:397 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:407 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:426 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:436 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:488 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:498 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:517 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:527 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:546 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:556 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:575 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:585 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:604 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:614 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:633 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:643 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:662 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:672 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:691 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:701 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:720 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:730 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:749 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:759 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:809 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:819 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:838 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:848 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:867 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:877 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:896 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:906 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:925 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:935 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:954 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:964 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:983 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:993 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:1012 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:1022 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:1041 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:1051 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:1070 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/measurement.json:1080 | historical-record | kept: a measured report of the run at that revision (5 or 6); rewriting it would falsify the record
docs/verification.md:73 | historical-record | kept: reads as history (revision 6 or earlier)
docs/verification.md:74 | historical-record | kept: states the revision at an earlier milestone
docs/verification.md:105 | static-pin | present-tense statement updated to revision 7
docs/verification.md:195 | static-pin | present-tense statement updated to revision 7
docs/verification.md:377 | static-pin | present-tense statement updated to revision 7
docs/verification.md:621 | historical-record | kept: states the revision at an earlier milestone
docs/verification.md:713 | historical-record | kept: states the revision at an earlier milestone
docs/verification.md:1077 | static-pin | present-tense statement updated to revision 7
docs/verification.md:1166 | historical-record | kept: reads as history of the previous milestone
include/dreamblast/dreamblast.h:38 | static-pin | updated to 7 in the header commit (the definition itself)
tests/consumer/main.c:5 | static-pin | updated to 7 in the header commit; the host source change also moves the host-input hashes (native evidence stale, see below)
tests/host-consumer/CMakeLists.txt:13 | static-pin | updated to 7 in the header commit; the host source change also moves the host-input hashes (native evidence stale, see below)
tests/host-consumer/CMakeLists.txt:14 | static-pin | updated to 7 in the header commit; the host source change also moves the host-input hashes (native evidence stale, see below)
tests/host-consumer/scene_contract.c:12 | static-pin | updated to 7 in the header commit; the host source change also moves the host-input hashes (native evidence stale, see below)
tests/host-consumer/scene_contract.c:116 | static-pin | updated to 7 in the header commit; the host source change also moves the host-input hashes (native evidence stale, see below)
tests/test_api.c:135 | static-pin | updated to 7 in the header commit; the host source change also moves the host-input hashes (native evidence stale, see below)
tests/test_compiled_qualification.py:198 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_core_bound.py:16 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_core_bound.py:59 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_core_bound.py:60 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_core_bound.py:94 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_core_bound.py:100 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_core_bound.py:107 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_core_bound.py:248 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_core_bound.py:249 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_core_bound.py:254 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_core_bound.py:255 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_core_bound.py:258 | live-run-check | kept: reads the header and the public bound sentence; its own controls use synthetic text independent of the live revision
tests/test_float_pins.py:362 | static-pin | reads the pinned revision; the planted revision control now plants 8
tests/test_float_pins.py:363 | static-pin | reads the pinned revision; the planted revision control now plants 8
tests/test_float_pins.py:370 | static-pin | reads the pinned revision; the planted revision control now plants 8
tests/test_float_pins.py:439 | static-pin | reads the pinned revision; the planted revision control now plants 8
tests/test_float_pins.py:441 | static-pin | reads the pinned revision; the planted revision control now plants 8
tests/test_harness.py:44 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_harness.py:52 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_harness.py:53 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_harness.py:54 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_harness.py:56 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_harness.py:61 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_harness.py:64 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_harness.py:68 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_host_check.py:21 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_host_check.py:23 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_host_check.py:130 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_host_check.py:173 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_host_check.py:175 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_host_check.py:176 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_interactive_host.py:17 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_interactive_host.py:18 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_interactive_host.py:37 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_interactive_host.py:76 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_interactive_host.py:77 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_interactive_host.py:78 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_interactive_host.py:80 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_interactive_host.py:84 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_measure.py:14 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_measure.py:16 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_measure.py:17 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_measure.py:22 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_measure.py:24 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_measure.py:25 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_measure.py:30 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_measure.py:31 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_measure.py:32 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_measure.py:35 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_paced_host.py:69 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_paced_host.py:726 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_paced_host.py:730 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_paced_host.py:731 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_paced_host.py:734 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_paced_host.py:736 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_paced_host.py:737 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_paced_host.py:738 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_paced_host.py:740 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_scene_qualification.py:94 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_scene_qualification.py:134 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_scene_qualification.py:136 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_scene_qualification.py:137 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_scene_qualification.py:141 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_scene_qualification.py:143 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tests/test_throughput.py:49 | historical-record | kept: the closing comparison pairs the recorded revision-5 baseline and revision-6 final runs; a revision-7 rewrite would falsify it
tests/test_throughput.py:72 | historical-record | kept: the closing comparison pairs the recorded revision-5 baseline and revision-6 final runs; a revision-7 rewrite would falsify it
tests/test_throughput.py:146 | historical-record | kept: the closing comparison pairs the recorded revision-5 baseline and revision-6 final runs; a revision-7 rewrite would falsify it
tests/test_throughput.py:148 | historical-record | kept: the closing comparison pairs the recorded revision-5 baseline and revision-6 final runs; a revision-7 rewrite would falsify it
tests/test_throughput.py:149 | historical-record | kept: the closing comparison pairs the recorded revision-5 baseline and revision-6 final runs; a revision-7 rewrite would falsify it
tools/check_host.py:56 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_host.py:668 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_host.py:885 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_host.py:1107 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_host.py:1430 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_host.py:1473 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_host.py:1510 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_host.py:1715 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_interactive_host.py:28 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_interactive_host.py:34 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_interactive_host.py:176 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_interactive_host.py:177 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_interactive_host.py:184 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_interactive_host.py:663 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_interactive_host.py:669 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_paced_host.py:51 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_paced_host.py:85 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_paced_host.py:261 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/check_paced_host.py:262 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/dreamblast-benchmark.c:35 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/dreamblast-headless.c:25 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/dreamblast-headless.c:60 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/macos/SceneHost.m:27 | static-pin | updated to 7 in the header commit; the host source change also moves the host-input hashes (native evidence stale, see below)
tools/macos/SceneHost.m:1525 | static-pin | updated to 7 in the header commit; the host source change also moves the host-input hashes (native evidence stale, see below)
tools/macos/interactive_selftest.m:194 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/macos/paced/paced_selftest.m:334 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/measure.py:20 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/measure.py:98 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/qualify_compiled.py:216 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.c:119 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.c:121 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:114 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:123 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:124 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:267 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:278 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:279 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:469 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:471 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:485 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:521 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:573 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:584 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:585 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:586 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:689 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:696 | historical-record | kept: the closing comparison pairs the recorded revision-5 baseline and revision-6 final runs; a revision-7 rewrite would falsify it
tools/throughput.py:699 | historical-record | kept: the closing comparison pairs the recorded revision-5 baseline and revision-6 final runs; a revision-7 rewrite would falsify it
tools/throughput.py:722 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/throughput.py:738 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/verification.py:18 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/verification.py:20 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/verification.py:21 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/verification.py:26 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/verification.py:29 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
tools/verification.py:95 | live-run-check | kept: follows header_api_revision from tools/verification.py (the 23-07 helper); controls plant header revision + 1
