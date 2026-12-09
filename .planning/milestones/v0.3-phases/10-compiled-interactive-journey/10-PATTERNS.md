# Phase 10 Pattern Map

Reuse Phase 9's verified map and the existing native implementation; no new
framework or repeated source survey is needed.

| New/changed area | Closest existing analog | Required reuse |
|---|---|---|
| Continuing C guest/linker/oracle | tests/fixtures/sh4/compiled.c, compiled.ld, compiled.json | Original freestanding source, exact flat-image pin, explicit linker/ranges/runtime inventory; keep original fixture intact |
| Guest artifact driver | tools/compiled_artifact.py | Bounded strict IO/JSON, attested tools, command arrays/stream/time bounds, source/recipe/image identity; no mutable-global trick or copied framework |
| Lifecycle SDK consumer | tests/consumer/compiled.c, tests/test_package.py | Installed/relocated public API, independently literal semantics, exact Core identity and same admitted image |
| Compiled native lane | tools/macos/SceneHost.m/.h and CMakeLists.txt | Existing system frameworks, public SDK, production responder/canvas/reset, distinct admitted fixture constants |
| Native semantic test/driver | host_selftest.m, tools/check_host.py | Own-window preflight, attributable bounded process, actual draw/event evidence, explicit unavailable state |
| Portable required guard | CMakeLists.txt, tests/required-suites.json, tools/check.py | Enabled tests, explicit timeouts and fresh required executed evidence; expensive bootstrap remains explicit |

Source references were identified independently by Phase 10's three decision
reviews. Plan tasks must name the actual analogs they use; no separate mapping
handoff adds evidence for these already verified seams.
