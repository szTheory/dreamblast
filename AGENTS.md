# Dreamblast project instructions

The owner selected **Dreamblast** as the name for a Sega Dreamcast emulator.
Keep this spelling. Name selection is not trademark clearance.

Planning notes are kept privately, mounted at `.planning/`, which this repository
ignores. A clone without them builds and tests; the steps below need them. Never
track them, or owner-specific data, in this repository.

Before first GSD kickoff, read `.planning/bootstrap/START-HERE.md`,
`PROJECT-SEED.md`, `EMULATOR-DNA.md`, `.planning/AUTONOMY.md` and the actual
`.planning/config.json`. Let the installed GSD workflow create PROJECT.md,
REQUIREMENTS.md, ROADMAP.md and STATE.md. Once those exist, read current
project-owned state before using dated bootstrap advice or restarting work.

## Engineering direction

- Aim for accurate, useful, performant Dreamcast emulation. Keep an ambitious
  system goal and sequence independently verifiable delivery slices.
- Prefer portable C for core implementation; choose the C edition/toolchain
  through project evidence. Reopen Rust or C++ only for a concrete requirement.
- Design one deterministic machine and a clear native API. Define instance,
  profile/firmware/media ownership, logical inputs and sampling, bounded guest
  time, raw A/V, reset/media replacement, persistence and error postconditions.
  The host owns wall clocks, filesystem access, physical input, presentation
  and durable writes. Keep dependencies small and justified; track copied code.
- Evaluate LibFuturo early against actual Dreamcast needs. Its current API is
  experimental and lacks a Dreamcast profile, analog input and a general disc
  source interface. Verify current evidence before adopting it or proposing
  extensions. A successful adapter build is not route qualification.
- Treat retail Dreamcast as the baseline. NAOMI, NAOMI 2 and Atomiswave are
  separate potential systems, not implied requirements. Separate machine,
  firmware/boot, region, TV/cable mode, disc and peripheral profiles.
- Model SH-4 floating point, memory/exception behavior and device scheduling
  from evidence. Other projects' integer-only policies do not transfer here.
  VMU persistent media, VMU display and standalone VMU execution are distinct.
- Treat disc/container metadata, executable loaders, firmware and save/state
  imports as bounded untrusted input. Require documented permission for any
  committed or redistributed test binary, asset, firmware or disc content.
- Keep local development and qualification builds unsigned unless a concrete
  host requirement proves otherwise. Defer signing and notarization work until
  the emulator is ready for a distribution milestone.
- Do not present administrator access to the Mac as a prerequisite for building
  or testing the emulator core. Explain when a privileged action only repairs
  or diagnoses the native host, and treat it as a separate host decision.

For project initialization, milestone discussions, execution, review and
closeout, follow `.planning/AUTONOMY.md`. For Dreamcast research, API gaps,
fixture leads and verification design, consult `EMULATOR-DNA.md` in bootstrap.
Keep owner decisions, recommendations, measured results, source observations,
historical reports and unknowns distinct. Speak plainly; ask only for material
scope/authority/risk/cost decisions or required workflow boundaries. Continue
routine authorized work and name the blocker and next actor at every handoff.

At every GSD phase discussion, apply AUTONOMY.md's specialist fan-out and
recommendation policy. At planning, verification, CI and release steps, apply its
automation and efficiency policy early. These are persistent owner preferences;
use the recorded evidence and decisions without requesting repeated confirmation.

Launch automated apps and tests in the background by default so the owner can
keep working on the shared computer. Use foreground only when the specific check
genuinely requires it, explain that need before activation, and bound the interval.
Diagnose background failures within existing limits; a timeout alone is not a
reason to take focus. Carry this preference into future workflow sessions.

Keep public artifacts self-contained, citing public evidence directly. Exclude
private workspace locators/history, personal paths, credentials, protected SDK
material, user firmware/game/save inventories and identifying business data.
