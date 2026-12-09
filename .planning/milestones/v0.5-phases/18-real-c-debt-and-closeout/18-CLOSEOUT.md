# Phase 18 closeout handoff

## Candidate and result

The frozen candidate remains commit
`3f78d9a92a18fffa48fac13b880e6f82b8144294`, Core identity
`dreamblast-0b91b37b72c4af65c475a7ce71a14637ba7a5a1b9ecd8e5f0aaf8cc8f1f1aa43`.
Plan 18-06 is complete. Its portable, Release, sanitizer, GCC, Linux and A/B
results are in `18-HEADLESS-EVIDENCE.md`; the validated schema 2 A/B record is
retained at `docs/measurement.json` and has no performance pass threshold.

Plan 18-07 was halted at its native acceptance gate and later passed it; see Resolution below. Historical account of the halt: The original approved
background positive and controls actions each returned `NATIVE_LAUNCH` before
native observations. LaunchServices reported `kLSNoExecutableErr` for the
generated self-test application. The owner-approved direct executable launch
then started the exact bundle executable, but AppKit aborted in
`RegisterApplication` before guest observations. Controls remain gated on a
passing positive. The run records are preserved in `18-EVIDENCE/` with their
actual results. The driver's latest pointer did not advance, so it still names
the archived v0.4 native runs; neither old run is accepted as evidence for this
frozen candidate. No own-window, foreground or older native lane was used.

Both generated app bundles declared `dreamblast-paced-selftest` and contained
an executable arm64 Mach-O at that bundle path with executable permission and
SHA-256 `d925014c33f59899feef1a3c754e6e053cded722473731a5ba9830d790e4a17b`.
Read-only `codesign --verify --deep --strict` inspection returned
`code has no resources but signature indicates they must be present`. This
signature result is an observed diagnostic; it has not been proven to cause
the LaunchServices refusal.

The qualifier refused with `identity_mismatch` because the latest
pointer still referred to the old Core, host inputs and guest image. It removed
the stale working `build-phase14/qualification.json` on refusal. The prior file
was verified byte-for-byte against `.planning/v0.4-EVIDENCE/qualification.json`
and its digest is recorded in `18-EVIDENCE/pre-run-phase14.json` and
`18-EVIDENCE/qualification-refusal.json`; no prior archived evidence was lost.
No current `paced-qualification.json` was produced.

## Measured costs

| Work | Result | Duration |
|---|---|---:|
| Background positive launch | `NATIVE_LAUNCH` refusal before observations | 2.393 s |
| Background controls launch | `NATIVE_LAUNCH` refusal before observations | 1.920 s |
| Read-only paced qualifier | `identity_mismatch` refusal | 0.371 s |
| Signed-bundle background positive retry | `NATIVE_LAUNCH` refusal before observations; includes a 1.851 s build | 2.045 s |
| Bundle-metadata background positive retry | `NATIVE_LAUNCH` refusal before observations; includes a 1.914 s build | 2.101 s |
| Explicit-target background positive retry | `NATIVE_LAUNCH` refusal before observations; includes a 1.631 s build | 2.101 s |
| NSWorkspace background positive retries | helper failed at 3.245 s; corrected helper returned no app (error 259) at 2.584 s | 5.829 s |

## Verification state (historical, before the resolution below)

The pre-run record proves the previous owner marker, qualification, native
positive/control records and native outputs were preserved or matched to the
v0.4 archive before shared scratch was written. Two unarchived root-level paced
reports were copied into ignored task scratch before the native actions. Their
hashes and archive-match results are recorded in `18-EVIDENCE/pre-run-phase14.json`.

The failed current run records and qualifier refusal are checksummed by
`18-EVIDENCE/SHA256SUMS`. The earlier Release and sanitizer checks and the
validated throughput record remain available. They do not close the native
acceptance criteria, so Phase 18 and milestone v0.5 remain incomplete.

## Owner-authorized repair follow-up

The owner authorized repair and requalification. The emulator core does not use
Spotlight; only the macOS native app-launch qualification uses LaunchServices.
Calling this a Spotlight or system-policy problem was too broad. Apple defines
the `LSRegisterURL` result `-10822` as a communication problem with the server
that maintains the LaunchServices database. The LaunchServices daemon is running,
but the registration call still fails. Spotlight indexing is disabled on this
host as a separate observation; the evidence does not establish a causal link.
No system setting was changed, and no Spotlight change is requested.

Signing and notarization are deferred until distribution work. A historical
ad hoc-signed positive also returned `kLSNoExecutableErr`; signing is not
required or used by the current local qualification lane. The paced bundles
retain valid names and version metadata, and their executable is present and
valid.

The explicit-bundle `open` attempt returned the same error. `LSRegisterURL`
returned `-10822` without registering the bundle. A modern
`NSWorkspace.openApplication(at:configuration:)` helper was also tested through
the paced driver. Its first run exposed a helper error-formatting bug; after
fixing that bug, NSWorkspace returned no launched app (error code 259) and no
native report. The helper experiment was removed. The records are checksummed in
`18-EVIDENCE/`.

## Resolution (2026-12-04)

The AppKit startup abort recorded above came from the Codex harness launch
context, not from this Mac. A bare AppKit probe and the exact bundle executable
both start normally from a Claude Code session, so no LaunchServices restart,
administrator access, signing or Spotlight change was needed.

Rerun on the frozen Release and sanitizer artifacts, after refreshing both
checks for the 48-control driver ledger (pin history entry added in
`tools/verification.py`):

| Step | Result |
| --- | --- |
| Native positive (direct executable, background) | PASS: 19 ticks, 40 draws, 3 responder, 1 reset; own-window unavailable; 2.9 s including a 2.0 s build |
| Native controls | PASS 3/3 (wrong pixel, missing output, suppressed input); 3.2 s |
| Release check / sanitizer check | 50 of 50 suites each; 48.5 s and 80.5 s of test time (per the retained final reports) |
| Read-only paced qualifier | PASS on the exact frozen artifacts |

Retained in `18-EVIDENCE/`: `native-positive.json`, `native-controls.json`,
`paced-qualification.json`. The Release and sanitizer reports they bind stay in
build-local evidence directories (not committed); their hashes are recorded in
`paced-qualification.json`. The earlier abort is kept as
`native-positive-codex-appkit-refusal.json`. All are checksummed in
`SHA256SUMS`. macOS LaunchServices delivery of the app bundle stays
unqualified; the direct launch qualifies AppKit host and guest behavior only.
Signing and notarization stay deferred to distribution.

## Next action

Plan 18-07 is complete. Run the Phase 18 verification gates (code review,
verifier, security, milestone audit and local archive) with this evidence.
