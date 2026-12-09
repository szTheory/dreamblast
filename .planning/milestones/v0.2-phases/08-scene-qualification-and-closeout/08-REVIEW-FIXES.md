# Phase8 review correction

2026-11-10. WR-01 identified that started_unix_ns described the later neutral-scene
checkpoint but was used as process launch chronology. Native main now captures
process entry before initialization. native_interval.start_unix_ns and the scene
record interval_start_unix_ns retain the later checkpoint. The validator requires
positive distinct boundaries, check completion before process entry, and scene
interval at or after entry. The regression rejects a check ending after process
entry even before scene replay, and rejects a missing/reversed scene boundary.

RED: the new chronology test failed because reversed/missing scene boundaries were
accepted. GREEN:21focused guards pass; final Release aggregate and Debug canonical
plus native package pass after the last source edit. Exact reports and measurements
are in08-EVIDENCE.md. Own-window capture remains unavailable, without a false pass.
