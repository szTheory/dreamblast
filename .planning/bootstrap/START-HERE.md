# Dreamblast startup

Prepared 2026-11-09 for the owner-selected Sega Dreamcast emulator **Dreamblast**.
This is the established pre-GSD setup: instructions, research seed and routine
autonomous workflow settings. Formal GSD project/requirements/roadmap/state
records and implementation remain for the target's own workflow.

Read root AGENTS.md, `.planning/AUTONOMY.md`, PROJECT-SEED.md and
EMULATOR-DNA.md in this directory, then the actual `.planning/config.json`.
Preserve existing files and settings; inspect current state before kickoff.

In a fresh session opened in this project directory, run:

    $gsd-new-project --auto @.planning/bootstrap/PROJECT-SEED.md

Use installed GSD syntax if it differs. If PROJECT.md or other formal records
have appeared since setup, inspect them and use `$gsd-progress` to resume the
existing flow instead of restarting initialization. The seed is dated input:
independently verify material hardware/API/fixture claims, versions, release
status, qualified routes and active stops against current project-owned or
public evidence. Flag stale, unsupported or conflicting details before planning.

Once GSD has created and validated the initial roadmap, continue with:

    $gsd-autonomous

Routine reversible work proceeds under AUTONOMY.md; its material decisions and
explicit stops remain in force. Later milestones use `$gsd-new-milestone` and
then `$gsd-autonomous` after scope is selected. The next actor after this setup
is the owner in a fresh Dreamblast session. No emulator, firmware, media,
source implementation, build, test, CI, release or publication was run here.
