# Current native archive relationship

The native SDK Core build identity equals current canonical Release. A direct
archive hash equality assertion failed because the current macOS generated
cmake_install.cmake invokes `/usr/bin/ranlib` after copying the static library.
The exact built and installed archive hashes are both retained in
`build-phase10/archive-link.json` and their respective check/native records.

Independent byte comparison confirms both files are12416bytes, have the expected
AR magic and first BSD `#1/20` extended-name header for `__.SYMDEF SORTED`, and
have valid decimal/space date fields. Only offsets30,31,33 differ, all within the
first index member's12-byte timestamp at[24,36). Every other byte matches. The
archives were not rewritten/normalized and no code or symbol content was ignored.

This observed packaging relation establishes current code-payload agreement;
it is not a claim of literal archive SHA equality or a general archive parser.
The installed SDK's own exact hash still binds the actually tested native run.
Phase11's independent decision is in11-ARCHIVE-DECISION.md; final qualification
must allow only the strictly validated observed date difference and reject any
other header/object/content mutation, while preserving both per-run hashes.
