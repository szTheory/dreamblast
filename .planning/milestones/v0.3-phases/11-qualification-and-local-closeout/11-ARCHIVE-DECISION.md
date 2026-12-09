# Phase 11 SDK Archive Qualification Decision

**Finding:** require a narrow, byte-verified equivalence relation between the
canonical Release archive and the archive installed into the native SDK. Do not
rewrite the CMake install flow just to remove this generated metadata difference.

## Local evidence checked

- The canonical Release check reports archive SHA-256
  `3007ee8a…3e369e87`; its Release CoreBuildID matches the current native run.
- [archive-link.json](../../../build-phase10/archive-link.json) records both
  exact archive paths/hashes, 12,416-byte length, allowed interval `[24,36)`,
  actual differing offsets `[30,31,33]`, and that every other byte matches.
  I recomputed the hashes and byte comparison: exactly those three bytes differ.
- Both archives have `!<arch>\n`, first header `#1/20`, and extended index name
  `__.SYMDEF SORTED`. Bytes 24–35 are the ar member date field: both values are
  ASCII decimal followed by spaces. All other 12,404 bytes match.
- Generated install rules call `/usr/bin/ranlib` on the installed static
  library after copying it. The SDK archive SHA is the separately recorded
  `41a6e367…a7aa4ddc5`, matching the current native report. No semantic or
  object-code change is indicated by the byte evidence.

## Qualification rule

For each fresh run, bind the canonical bare archive to the SHA in that same
Release check's `artifacts.archive`, and the SDK archive to its own exact SHA
and path. Read both bounded regular files, require equal expected length and
archive prefix, and compare every byte. Permit differences only within bytes
24–35 of the first BSD symbol-index member when both full fields are valid
decimal-plus-space dates; require every byte outside that field identical.
Recompute this relation from the files; never trust only the recorded `status`
or relationship label. Do not normalize or rewrite either archive.

Adversarial validation must reject changes to length/magic, member name or any
other header field, the symbol-index contents, object member bytes, or linked
runtime data; malformed date fields also fail. This is a tiny exact pairwise
check, not a general archive parser or a policy to ignore archive differences.

**Alternatives:** raw-hash equality falsely rejects the observed installed SDK;
skipping `ranlib` or redesigning CMake/install solely for this date field adds
build-system risk without strengthening semantic evidence. The narrow checked
relation keeps exact artifact identity while documenting what the host tool
changed. Keep Phase 10 source frozen and both current hashes intact.
