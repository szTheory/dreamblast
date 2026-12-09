---
phase: 16-first-outside-program
slug: first-outside-program
status: verified
threats_open: 0
asvs_level: 1
security_block_on: high
created: "2026-12-03"
---

# Phase 16 — Security

## Result

The plan-time threat register contains 45 distinct IDs. The independent security audit verified the declared mitigations; the follow-up found no remaining high or medium issue in the image handoff. All 45 entries have a resolved status and no blocking threat remains.

The POSIX runner path now reads the bounded image without following links, verifies its size and digest, and hands those exact bytes to the runner through an inherited descriptor. The SDK consumer regression replaces only a private decoy path and verifies the inherited bytes. The native Windows consumer test uses a private temporary file, but the Python runner helper relies on POSIX-oriented pipe polling and process cleanup; native Windows runner execution remains unqualified.

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Downloaded source to assembler | Hash-pinned third-party source is assembled as data by qualified local tools. | Bounded source bytes |
| Image to runner | The runner consumes a bounded image whose size and digest match the project record. | Verified program bytes |
| Runner output to verifier | Output is accepted only after comparison with committed literals and named controls. | Bounded JSON and serial output |
| SDK package to consumer | Installed and relocated consumers verify package identity and receive only the selected image bytes. | Image path or inherited image bytes |

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Source | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|--------|
| T-16-01 | Tampering | source download | high | mitigate | Cap+1 read, size and full-hash check, rename only after the check; altered, truncated and oversize controls | 16-01 | closed — mitigation verified |
| T-16-02 | Spoofing | redirect to another host | medium | mitigate | Redirect handler limited to mc.pp.se over HTTPS; control foreign_host | 16-01 | closed — mitigation verified |
| T-16-03 | Elevation of privilege | executing downloaded content | high | mitigate | Nothing downloaded or assembled is ever run; assembly only through the pinned tools under the execute helper caps | 16-01 | closed — mitigation verified |
| T-16-04 | Information disclosure | committing third-party content | high | mitigate | Ignored directory, tracked-copy scan in admit, record holds only size, hashes and a short quote | 16-01 | closed — mitigation verified |
| T-16-05 | Tampering | source pin provenance | medium | mitigate | The full hash is committed before any fetch from the earlier research record (two research files must agree); prefix, suffix, size and page hash are cross-checks; a record without the pin is refused (source_pin_missing); no first-use trust for the source; the pin is not an authentication of the author and the record says so | 16-01 | closed — mitigation verified |
| T-16-06 | Tampering | symlink or non-directory destination | medium | mitigate | O_NOFOLLOW reads and destination checks; control unsafe_directory | 16-01 | closed — mitigation verified |
| T-16-07 | Repudiation | rights basis read as a license | medium | mitigate | Record states the legal effect is unknown and the owner approval date; control rights_quote_missing | 16-01 | closed — mitigation verified |
| T-16-SC | Tampering | package installs | high | mitigate | No package is installed; a needed dependency stops the plan for an owner decision | 16-01 through 16-11 | closed — no package was installed |
| T-16-08 | Tampering | expected values derived from the Core | high | mitigate | Values come from the survey and manual, committed before Core code; the red result records the Core failing, never feeding a value | 16-02 | closed — mitigation verified |
| T-16-09 | Repudiation | one reader's miscount | medium | mitigate | This plan writes proposals only; the verdict needs plan 03's independent rows to agree; no same-reader fallback | 16-02 | closed — mitigation verified |
| T-16-10 | Tampering | misread register bit or value, or a different manual edition | medium | mitigate | Pages read in this session with page numbers in the accept table; the manual copy's SHA-256 is compared with the pin and a mismatch stops the gate; accept set limited to values the program writes | 16-02 | closed — mitigation verified |
| T-16-11 | Denial of service | hang or runaway on hostile bytes | low | mitigate | Single bounded run budget, image size cap 65,536, db_run budget cap | 16-02 | closed — mitigation verified |
| T-16-43 | Repudiation | a gate passed on one reader's miscount | high | mitigate | Dedicated plan, fresh executor, Part A committed before Part B, 25 agreeing rows needed, no same-reader fallback, verdict derivable by the counting command | 16-03 | closed — mitigation verified |
| T-16-44 | Tampering | disagreement hidden by recounting against the first reader, research or Core | high | mitigate | Any disagreed row stops the phase; the plan forbids copying a value to make a row agree; the literals file is written only from agreed rows | 16-03 | closed — mitigation verified |
| T-16-41 | Tampering | a record checker left at revision 5 after the header moves | medium | mitigate | Grep gate over the nine files here and over the rest of the tree in 16-05; synthetic records agree with the checkers in the same commit | 16-04 | closed — mitigation verified |
| T-16-42 | Repudiation | native-lane evidence read as current after the bump | medium | mitigate | 16-05 records that evidence hashing the host source or tools is stale and not refreshed | 16-04 | closed — mitigation verified |
| T-16-12 | Tampering | a stale revision pin accepted by a checker | medium | mitigate | Grep gates over tools, tests, README and include; foreign-revision lists gain 5; 16-04 and this plan together cover every pin | 16-05 | closed — mitigation verified |
| T-16-13 | Repudiation | native-lane evidence read as current after the bump | medium | mitigate | The summary and the closing record state it is stale and not refreshed | 16-05 | closed — mitigation verified |
| T-16-14 | Denial of service | stub accepted by a host that expects data | low | accept | The stub returns DB_UNSUPPORTED, which a host must already handle for other profiles; replaced in 16-08 | 16-05 | closed — superseded by the implemented capture path in 16-08 |
| T-16-15 | Elevation of privilege | scene devices reachable in the program profile | high | mitigate | The scene flag stays the only device flag and the private program flag adds only large RAM and the exit rule; controls for framebuffer, input and audio plus the boot group's VRAM refusal | 16-06 | closed — mitigation verified |
| T-16-16 | Denial of service | NULL VRAM or sound pointer dereferenced in the program profile | high | mitigate | Only scene paths touch those pointers; sanitizer run; resolve_memory still gates VRAM on the scene flag | 16-06 | closed — mitigation verified |
| T-16-17 | Repudiation | a return stop read as a program pass | medium | mitigate | Stop documented as a declaration; the suite proves the stop and counts only; greeting, retired count and R0 are checked in 16-09 | 16-06 | closed — mitigation verified |
| T-16-18 | Spoofing | a branch pending at the sentinel, or a neighbouring address, treated as a return | medium | mitigate | The stop requires no pending branch and the exact address; three separate controls force the pending branch and each neighbour through the private struct | 16-06 | closed — mitigation verified |
| T-16-19 | Tampering | refused load partially changing the machine | medium | mitigate | Whole-struct memcmp control on each of over-cap, odd length and out-of-range loads, one control per branch | 16-06 | closed — mitigation verified |
| T-16-20 | Elevation of privilege | new forms decoding in diagnostic or scene | high | mitigate | Program-only row bit; decode-sets group and the old refusal tables; probe counts 14,865 and 30,018 | 16-07 | closed — mitigation verified |
| T-16-21 | Tampering | exclusion rule or count edited to turn the lane green | medium | mitigate | Counts come from the census before the rows; any new rule needs a citation and control first; third-party counts stay pinned by the ledger digest | 16-07 | closed — mitigation verified |
| T-16-22 | Tampering | DIV1 or another arm miscomputing a rare case | medium | mitigate | 500 vectors per form judge it; written from the manual text, not from other emulators | 16-07 | closed — mitigation verified |
| T-16-23 | Repudiation | slot and PR rules judged only by the same reader | medium | accept | Values are hand-written from the manual before the rows; the vectors cannot judge slot legality and the record says so | 16-07 | closed — accepted risk, recorded below |
| T-16-24 | Denial of service | guest overrunning the 4,096-byte buffer | high | mitigate | Full-buffer store stops with SERIAL_FULL without retiring; no write past the array; sanitizer run; 4,097-byte guest | 16-08 | closed — mitigation verified |
| T-16-25 | Elevation of privilege | accept set wider than the manual-cited rows | high | mitigate | Exact address, width and value rows; neighbour, width and value refusal controls; mutation lane in 16-10 | 16-08 | closed — mitigation verified |
| T-16-26 | Information disclosure | alias or device registers readable as data or through the observer | medium | mitigate | Alias absent from resolve_memory; allow_system 0 for db_read_memory; controls observer-alias and observer-serial | 16-08 | closed — mitigation verified |
| T-16-27 | Tampering | drain with a short or NULL destination | medium | mitigate | Argument checks first, capacity bound on the copy, refusal preserves destination and out; drain-invalid control | 16-08 | closed — mitigation verified |
| T-16-28 | Tampering | partial change on a refused access | medium | mitigate | Whole-struct memcmp after every refusal, twice | 16-08 | closed — mitigation verified |
| T-16-29 | Repudiation | a pass without the greeting, count or registers | high | mitigate | The verdict needs every field; controls return_alone, wrong_retired, wrong_bit_rate and wrong_final_register | 16-09 | closed — mitigation verified |
| T-16-30 | Tampering | altered image between admission and run | medium | mitigate | read the bounded image with no-follow, verify its SHA-256, then pass the captured bytes through an inherited descriptor on POSIX | 16-09 plus implementation follow-up | closed — verified on POSIX; Windows runner remains unqualified |
| T-16-31 | Denial of service | runaway or hanging child | low | mitigate | Per-process deadline and output cap; runner budget bounded by db_run | 16-09 | closed — mitigation verified |
| T-16-32 | Spoofing | a synthetic guest presented as the outside program | medium | mitigate | Local suite only, image hash pinned, portable suites never print this PASS line | 16-09 | closed — mitigation verified |
| T-16-33 | Tampering | mutant source left in the tree or run outside a private directory | low | mitigate | Private temporary tree per mutant, removed afterwards; the lane never writes in the repository | 16-10 | closed — mitigation verified |
| T-16-34 | Tampering | anchor drift making a mutant a no-op | medium | mitigate | Exact-once anchor check and the zero- and two-match self-controls | 16-10 | closed — mitigation verified |
| T-16-35 | Information disclosure | state shared between instances | medium | mitigate | Interleaved two-instance test with different guests, resets and bit rates; sanitizer runs at the end of 16-08 and in the final plan | 16-10 | closed — mitigation verified |
| T-16-36 | Repudiation | a lane that passes because mutants are weak | medium | mitigate | Each mutant must die in its named group; a survivor or a different group fails the lane | 16-10 | closed — mitigation verified |
| T-16-37 | Tampering | image path traversal or size mismatch in the consumer | medium | mitigate | Explicit path and size, bounded read with an EOF probe, hash re-check in the driver; controls image-size and image-path | 16-11 | closed — mitigation verified |
| T-16-38 | Spoofing | relocated consumer linked against the original prefix | medium | mitigate | Original prefix hidden during the relocated run and package identity check (exit 73) | 16-11 | closed — mitigation verified |
| T-16-39 | Repudiation | documents claiming serial emulation or hardware behavior for declarations | medium | mitigate | Text names transmit capture and labels the sentinel, boot values and instant transmit as declarations; public-text scan | 16-11 | closed — mitigation verified |
| T-16-40 | Information disclosure | private paths or planning wording in public prose | low | mitigate | evidence_contract public scan in the full check | 16-11 | closed — mitigation verified |

T-16-14 was listed as accepted in 16-05, then superseded when 16-08 implemented the serial capture path. It is closed as superseded and is not a current accepted risk.

## Accepted Risks Log

| Risk ID | Threat Ref | Rationale | Accepted By | Date |
|---------|------------|-----------|-------------|------|
| AR-16-01 | T-16-23 | Slot and PR expectations are hand-derived from the manual; the vector lane does not independently judge slot legality. The record identifies this independence limit. | Owner-approved Phase 16 plan disposition | 2026-12-03 |

## Verification Evidence

- `tools/outside_program.py` uses `read_pinned()` before launching a runner and passes the returned bytes through an inherited file descriptor on POSIX.
- `tools/compiled_artifact.py` forwards only the explicitly requested descriptors to the child process.
- `tests/test_outside_program.py` launches a synthetic child that replaces the original image path before opening its image argument; it receives the pinned digest.
- `tests/test_outside_consumers.py` validates a no-follow regular file with a 65,536-byte cap, mutates a disposable decoy, and runs installed and relocated SDK consumers with the captured bytes.
- The security recheck caught and removed an earlier test draft that wrote to the retained image; the final regression changes only the task-local decoy and leaves the retained image at its pinned digest.
- Fresh phase checks: portable 36/36, Release 50/50, Clang sanitizer 50/50. The standalone integer vector lane passed 63 forms, 21,041 admitted, 10,459 excluded, zero unjudged, and 3/3 rejection controls.
- Independent security rechecks confirmed T-16-30 is closed for the qualified POSIX path and found no remaining high or medium issue in the handoff.

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-12-03 | 45 | 45 | 0 | GSD security auditor; independent rechecks |

## Sign-Off

- [x] All threats have a disposition.
- [x] Accepted risk T-16-23 is documented.
- [x] `threats_open: 0` confirmed.
- [x] `status: verified` set in frontmatter.

**Approval:** verified 2026-12-03
