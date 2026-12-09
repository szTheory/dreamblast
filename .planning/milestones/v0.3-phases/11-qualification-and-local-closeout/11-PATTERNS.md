# Phase 11 Existing Patterns

| New/changed responsibility | Closest existing source |
|---|---|
| Exact evidence aggregator/stdlib CLI | tools/check_host.py::validate_scene_qualification; tools/check.py |
| Bounded strict metadata/digests | tools/compiled_artifact.py; tools/interactive_guest.py |
| Executed CTest/JUnit inventory | tools/verification.py; tests/test_harness.py |
| Native child identity/semantic validation | tools/check_interactive_host.py::validate_native_report |
| Corruption/no-false-pass controls | tests/test_scene_qualification.py; tests/test_interactive_host.py |
| Attestation ordering | tools/compiled_artifact.py::attest_tools; tests/test_compiled_guest.py |

Reuse these paths and APIs after reading final Phase 10 code; no new framework.
