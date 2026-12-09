PLAN BASE: c37e7b9f79df4d162e43cd883035a21f91f705ed

# Phase 21: Outside-program search record (single-precision float)

Record only. No search was run, no file was fetched and nothing was committed while writing it. Sources are the planning records named in each row.

## 1. Scope

Target: a public-domain or permissively licensed program, written by someone other than this project, that uses single-precision float arithmetic and runs through the existing scene or program profile with no Holly, KOS, BIOS or disc (21-CONTEXT.md, "Public-domain outside program").

Date of the search: 2026-12-05. Time box: eight standard web searches plus the Phase 16 outside-program pattern check (21-CONTEXT.md). Exceeding the time box is recorded, not extended. The box was spent in the earlier session; this plan does not repeat it.

Pattern reference: the first outside program (tests/fixtures/sh4/outside_program.json) was admitted with a quoted public-domain statement, a hash pin, and a committed record of only size, hashes, the quote and the recipe (no program bytes). That is the rights pattern a float candidate would follow.

## 2. Candidates and why each fails

Classes are those named in 21-CONTEXT.md. Names and addresses were not retained by the earlier session.

| Class | Name | Address | Why it fails the scope |
|---|---|---|---|
| C++ template | not retained | not retained | Needs a C++ language and library setup the project does not build; not an executable image; no quoted grant retained. |
| FPU-approximation header | not retained | not retained | A source header, not a program; its approximations are forms the project refuses to rely on; no quoted grant retained. |
| Library 1 | not retained | not retained | A library, not a program; no runnable entry in a bare profile. |
| Library 2 | not retained | not retained | A library, not a program; no runnable entry in a bare profile. |
| KOS example | not retained | not retained | Needs the KOS runtime, system calls and Holly; outside the profile. |
| GPL KOS demo | not retained | not retained | Needs KOS and Holly; the copyleft license blocks admission without a separate owner decision. |
| ARM7 test | not retained | not retained | Targets the sound-processor architecture, not the SH-4; not usable. |

(Six classes; the two libraries share one class and are listed as two rows.)

Alternative recorded in 21-DISCUSSION-LOG.md: "Admit a KOS or template program: rejected, needs KOS/Holly/disc outside scope."

## 3. Result

SEARCH RESULT: none found, search bounded and not exhaustive

## 4. Admission rule

A later candidate needs all three: a quoted public-domain or permissive grant, a hash set committed before any fetch, and a profile that runs the program without Holly, KOS, BIOS or disc. Nothing is admitted without all three.

Nothing was fetched or committed in this phase. Check: the tests/fixtures/sh4 listing holds the existing outside_program.json and outside_program_literals.json (the Phase 16 outside program) and no float outside-program manifest.

## 5. Limits

- Not retained by the earlier session and absent from the planning records: the eight search queries, every page address, and every candidate name. Only the candidate classes and reasons above are held in the records. Nothing was reconstructed or invented.
- The search was not exhaustive; this is not a statement that no such program exists.
- A deeper hunt is a deferred idea needing an owner decision (21-CONTEXT.md, deferred ideas). The next milestone's Holly and video candidate is a separate search.

GUEST-03 STATUS: RECORDED
