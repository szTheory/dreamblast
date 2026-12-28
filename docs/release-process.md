# Public release process

This runbook covers the scrubbed public source snapshot and the history-clean
procedure. It names public commands and file names only; it does not include a
host path, an owner identity, a machine name, a private planning locator or a
game/ROM/BIOS/save inventory.

## Two artifacts

The public source snapshot and the release tarball are different artifacts.

- The **public source snapshot** is the scrubbed git lineage that the release
  workflow checks out and builds. It is produced from `git archive` of a named
  source revision.
- The **release tarball** is the downloadable asset built by the release
  workflow from that snapshot and published with `SHA256SUMS` and
  `BOOT-SCOPE.md`.

The snapshot excludes the private planning workspace and `local/` entirely. It
carries no owner home path, no inventory, no credential and no private planning
locator.

## Public snapshot builder

The builder is:

```sh
sh tools/release/public-snapshot.sh --output DIR --source REV --tag v0.13
```

`--source` defaults to `HEAD`. `--tag` defaults to the tag of the project
version written in the source revision, and any other value is refused. The
builder refuses
an output directory that already exists and refuses a report path inside the
snapshot. It writes a JSON report outside the snapshot directory recording the
source revision, source commit time, tag, the two snapshot commits, the file
count, the excluded paths, the scrub count, the scan results and a sorted tree
digest. It exits nonzero on any failed step and never records an absolute host
path.

## Exclusions and scrub

The builder removes the private planning workspace, `local`, tracked editor and
assistant settings, environment and credential files,
archives, `SHA256SUMS`, object/library/binary build products, logs, caches and
editor state. Generated build output is removed only at the snapshot root, so
tracked build sources such as `scripts/build-guest.sh`,
`tools/release/build-player.sh`, `tools/release/build-release.sh` and
`tools/release/build-info.sh` survive; the builder asserts those files exist
and fails if any is missing. The reviewed motion fixture
`tests/fixtures/sh4/compiled_motion.bin` is kept.

It also leaves out the files that only serve the development workspace. The
list is held in `tools/release_scan.py` and printed by
`python3 -I tools/release_scan.py --list-excluded`:

- the two agent instruction files at the root and the assistant settings
  directory;
- the two workspace scripts (mounting and committing the planning workspace)
  and the `scripts/hooks/` directory;
- the v0.10 release notes, `docs/releases/v0.10.md`.

One file is rewritten: the line that ignores the planning workspace is removed
from `.gitignore`.

The builder scrubs personal home paths and macOS temporary paths from text
files and counts the replacements. It does not modify a hash-pinned source or
fixture: the snapshot build and the provenance suites detect any such change
and fail the build.

## Content scan

`tools/release_scan.py` refuses the license-screen sentence, a boot sector
signature, firmware dump names and sizes, a firmware hash key beside a
hexadecimal digest or a firmware image name beside a digest, a game identity key
with a quoted value, disc image suffixes, binaries that
`tools/release/binary-allowlist.json` does not list or that differ from their
listed digest, private workspace names, home and temporary directory paths,
access tokens and private keys, unexpected or missing assets, checksum
mismatches and unsafe archive members. It names the rule and the path, never
the matched content.

```sh
python3 -I tools/release_scan.py --tree . --source-tree
python3 -I tools/release_scan.py --tree SNAPSHOT_DIR
python3 -I tools/release_scan.py --artifacts ASSET_DIR
```

The first form checks a development checkout and skips the excluded files. The
snapshot builder runs the second and `tools/release/build-release.sh` runs the
third on its finished assets. The scan covers the files it is given, not any
published history.

## Two-commit freeze order

The snapshot repository has exactly two commits in this order:

1. The frozen test-card pattern spec (`tests/fixtures/sh4/test_card_pattern.json`)
   and its oracle inputs.
2. The release tree, including `tests/test_pvr_test_card.c`.

The `pvr_test_card_provenance` control requires the spec commit to precede the
guest commit. A single-commit snapshot fails it, so the builder asserts exactly
two commits, one adding commit per path, and the spec-before-guest ancestry.
It then builds the snapshot and runs the portable CTest tier.

## Secret and personal-path scan

The builder scans the staged tree for full credential token shapes, not bare
prefixes, and fails on any match. If `gitleaks` is available it runs
`gitleaks dir` and fails on findings; if it is not, the report records
`gitleaks: unavailable` and the tool is never installed. The report records
`credential_scan: passed` only when the full-shape scan exits clean.

A personal path that remains in the snapshot, or any credential pattern, fails
the build rather than shipping. The build-and-test step is also the detector
for a scrub that would change a hash-pinned file.

## History-clean procedure

The history-clean script is dry-run by default:

```sh
sh tools/release/history-clean.sh --repo DIR
```

A dry run prints, in order, the annotated backup tag command, the backup bundle
create and verify commands, the `git filter-repo` command that inverts the
private planning workspace and `local`, the post-rewrite verify command and the
owner push command. Every printed destructive command is prefixed `NOT
EXECUTED:` and nothing is run.

`--execute` requires `--backup-tag` and `git-filter-repo` on `PATH` before it
changes anything. It creates the annotated backup tag, then writes and verifies
a bundle of every ref under `.git/` before rewriting history, then runs
`--verify`; it never pushes. The bundle is the recoverable backup: `git
filter-repo` rewrites refs, so a tag alone would be rewritten to the clean
history. If `git-filter-repo` is missing it prints `UNAVAILABLE:
git-filter-repo is not installed` and exits 77 without creating the tag or
changing the repository. The script never installs the tool.

`--verify` reads only and never rewrites. It fails unless the private planning
workspace and `local` are absent from all history and the tracked tree has no
personal path, and it prints the exact build and test command to run on the
rewritten tree.

## Owner gates

- The public history rewrite and force-push require explicit owner approval at
  that moment. The rewrite is owner-authorized 2026-12-10 with a pre-rewrite
  backup tag; any other force-push of public `main` or re-pointing of a
  published tag still requires owner approval.
- The GitHub release and the public branch push require explicit owner approval
  at that moment.
- Preparing a release produces the snapshot, the candidate assets and the
  release workflow, and stops there.
- There is no force-push, no GitHub release creation and no public branch push
  performed by the automated phase.

## Publication sequence

v0.13 is the release being prepared. v0.12 and v0.11 are published. v0.10 has no release
of its own; its status is unchanged and remains an owner decision.

Preparing a release produces the snapshot, the candidate assets and the release
workflow, and stops there. The release publishes only after the owner approves
at that moment.

**Never push the local `v0.10` tag.** Any `v*` tag triggers the release
workflow. Push the `v0.13` tag by name and do not use `git push --tags`.

Owner actions, in order. This runbook does not record which of them have been
performed.

1. Run the full Debug sanitizer check
   (`sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON`)
   on a quiet host against the exact release candidate. Publication stays
   blocked until it passes.
2. Verify the snapshot report and the snapshot tree digest. The report must
   state `"gitleaks": "passed"`; `unavailable` does not qualify.
3. Check the already published public history for private
   paths, with `tools/release/history-clean.sh --verify` on a clone. A rewrite
   is a separate owner gate.
4. Push the scrubbed snapshot branch to the public repository.
5. Create the annotated `v0.13` tag on the pushed snapshot
   commit and push that tag; this triggers the release workflow.
6. Confirm the five release assets, `SHA256SUMS` and the
   release body.
7. After publication, record the Deck observation at the exact published artifact hash.
   Until then the published bytes are not observed. The only
   observation so far is a local-package build in Flatpak RetroArch 1.22.2 on a
   Steam Deck with the disc folder granted: a generated five-track `.gdi`
   returned its marker, an empty `.gdi` refused with `disc_gdi_syntax`, and the
   disc oracle passed in the same sandbox including the returned frame and the
   `unsupported_opcode` stopped frame. In Gaming Mode the returned frame and
   footer were observed on that local package, and the log records
   `SET_MESSAGE_EXT` with the same serial; the popup's visibility is not
   observed.
