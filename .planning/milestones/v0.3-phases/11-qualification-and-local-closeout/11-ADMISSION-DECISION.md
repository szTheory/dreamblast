# Phase 11 Exact-Artifact Admission Decision

**Lens:** adopter, security and rights evidence. Recommendation only; Phase 10
is still running, so no current-guest/native pass is claimed here.

## Existing contracts

- QUAL-01..04 require bounded exact identity/rights admission, positive and
  negative guest semantics in Release and sanitizer, fresh installed/relocated
  plus native evidence, measured delivery cost, and local closeout.
- `tools/compiled_artifact.py::admit` and `tools/interactive_guest.py::admit`
  independently check each fixture/source/recipe/tool/flags/image/profile,
  rights, runtime inventory, artifacts and bounds. Both fixtures authorize
  original code and generated images for local use only; redistribution is not
  approved; both record no linked runtime and no assets.
- `tools/check.py` already checks exact admitted guest identities and named
  positive/rejection inventories per canonical run, then retains raw
  `compiled-controls.json` and `interactive-controls.json` under that run's
  `evidence/` directory. Its report ties positive consumers to that Core build.
- `tools/check_host.py::validate_scene_qualification` strictly validates the
  existing native/audio regression, raw replay outputs, units, run/PID/executable
  identity and its linked canonical check. It labels the older native/audio
  scene as a separate lane; it does not qualify the compiled interactive guest.

## Recommendation

Add one small **read-only final evidence aggregator** after Phase 10's canonical
Release and sanitizer runs, old native/audio regression, and new compiled-native
run. It should validate and cross-link retained reports only; do not rerun guest
or native children. Reuse both guest `admit` functions and
`validate_scene_qualification`; use the new native worker's strict report
validator when that file lands. Emit one bounded summary with exact input paths,
digests, configurations, Core identities, image identities, outcomes, and
explicit unavailable limits. This is a consistency/admission report, not a
replacement for semantic execution evidence.

Required links: both current guest manifests and fixture records; each
configuration's `check.json`, JUnit, and raw controls; the Phase 9 tracer and
Phase 10 interactive image hashes; the old audio scene qualification/native
report; and the new native report bound to the Phase 10 image, current Core and
launched executable. Compare source/recipe/tool/rights inventories to live files
at aggregation time and require local-only rights, `runtime_objects: []`, and
the declared empty asset inventory. Keep Release and sanitizer evidence distinct.

Adversarial acceptance must reject a stale Phase 9-only check as Phase 10 proof,
an omitted/duplicate/unknown config or observation, missing raw control file,
changed digest, skipped/malformed result, wrong semantic rejection reason,
cross-run/Core/image/native executable mix-up, and redistribution marked
approved. Preserve native `unavailable` capture/audio observations as unavailable;
never turn them into passes or imply hardware, retail, cycle, physical-pixel or
audibility qualification.

**Decision:** local milestone closeout can be valid while hosted CI stays
gated/unrun. Require complete fresh local Release/sanitizer and both native
lanes plus review/verification/integration audit and archive cleanup. State
hosted CI was not run and publication remains unauthorized. QUAL-04 asks that
measured evidence inform recurring CI placement; it does not require pretending
that a fresh Ubuntu runner can use private local toolchain artifacts.
