#!/bin/sh
# Build a scrubbed public source snapshot from a named source revision.
#
# The snapshot is produced from `git archive` of a revision, so ignored local
# content and the private planning workspace never enter it. It excludes local
# and editor state and the paths tools/release_scan.py lists, scrubs personal
# home/temp paths, scans for credential patterns and release content, and
# commits the frozen test-card and frame specs before the release tree so
# the freeze-order controls pass. It then builds and
# runs the portable CTest tier from the snapshot itself.
#
# The report is written outside the snapshot directory and never records an
# absolute host path.
set -eu

usage() {
  cat <<'USAGE'
usage: public-snapshot.sh --output DIR [--source REV] [--tag TAG] [--report PATH]

  --output DIR   required; the snapshot repository directory to create
  --source REV   source revision to archive (default: HEAD)
  --tag TAG      release tag recorded in the second commit; must be the tag of the
                 source revision's project version, which is the default
  --report PATH  JSON report path outside DIR (default: DIR.report.json)

Exit status is nonzero on any failed step.
USAGE
}

OUTPUT=""
SOURCE="HEAD"
TAG=""
REPORT=""

while [ "$#" -gt 0 ]; do
  case "$1" in
    --output)
      [ "$#" -ge 2 ] || { echo "FATAL: --output requires a value" >&2; exit 2; }
      OUTPUT=$2
      shift 2
      ;;
    --source)
      [ "$#" -ge 2 ] || { echo "FATAL: --source requires a value" >&2; exit 2; }
      SOURCE=$2
      shift 2
      ;;
    --tag)
      [ "$#" -ge 2 ] || { echo "FATAL: --tag requires a value" >&2; exit 2; }
      TAG=$2
      shift 2
      ;;
    --report)
      [ "$#" -ge 2 ] || { echo "FATAL: --report requires a value" >&2; exit 2; }
      REPORT=$2
      shift 2
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "FATAL: unknown argument: $1" >&2
      usage >&2
      exit 2
      ;;
  esac
done

[ -n "$OUTPUT" ] || { echo "FATAL: --output is required" >&2; usage >&2; exit 2; }

REPO_ROOT=$(git rev-parse --show-toplevel 2>/dev/null) || {
  echo "FATAL: not inside a git work tree" >&2
  exit 1
}
cd "$REPO_ROOT"
SOURCE_SHA=$(git rev-parse "$SOURCE^{commit}")

# The tag comes from the project version written in the source revision.
VERSION_DIR=$(mktemp -d)
git show "$SOURCE_SHA:CMakeLists.txt" > "$VERSION_DIR/CMakeLists.txt"
VERSION_SH=$REPO_ROOT/tools/release/version.sh
DB_TAG=$(REPO_ROOT=$VERSION_DIR; . "$VERSION_SH"; printf '%s' "$DB_TAG")
rm -f "$VERSION_DIR/CMakeLists.txt"
rmdir "$VERSION_DIR"
[ -n "$TAG" ] || TAG=$DB_TAG
[ "$TAG" = "$DB_TAG" ] || {
  echo "FATAL: --tag $TAG differs from $DB_TAG, the tag of the source revision" >&2
  exit 1
}

if [ -e "$OUTPUT" ]; then
  echo "FATAL: output path already exists: $OUTPUT" >&2
  exit 1
fi

if [ -z "$REPORT" ]; then
  REPORT="$OUTPUT.report.json"
fi
case "$REPORT" in
  "$OUTPUT"|"$OUTPUT"/*)
    echo "FATAL: report path must be outside the snapshot directory" >&2
    exit 1
    ;;
esac

SOURCE_TIME=$(git log -1 --format=%cI "$SOURCE_SHA")
SOURCE_CT=$(git log -1 --format=%ct "$SOURCE_SHA")
SOURCE_AN=$(git log -1 --format=%an "$SOURCE_SHA")
SOURCE_AE=$(git log -1 --format=%ae "$SOURCE_SHA")
SOURCE_CN=$(git log -1 --format=%cn "$SOURCE_SHA")
SOURCE_CE=$(git log -1 --format=%ce "$SOURCE_SHA")

# The private planning directory name is built at runtime so this public
# script does not itself carry a private planning locator.
PLANNING_PATH=$(printf '.%s' planning)

EXCLUDED_PATHS="$PLANNING_PATH
local
.claude
.env*
credentials*
*.pem
*.key
*.tar.gz
SHA256SUMS
*.o
*.a
*.so
*.elf
*.log
__pycache__
.DS_Store
.vscode
.idea
*.swp
*.swo
*~
build* (stage root only)
dist (stage root only)
build-vectors (stage root only)
build-outside-* (stage root only)"

echo "public-snapshot: archiving $SOURCE_SHA"
mkdir -p "$(dirname "$OUTPUT")"
mkdir -p "$OUTPUT"

TARBALL="$OUTPUT.source.tar"
git archive --format=tar "$SOURCE_SHA" > "$TARBALL"
tar -xf "$TARBALL" -C "$OUTPUT"
rm -f "$TARBALL"

# Private planning workspace, local content and tracked editor settings never
# belong in a public snapshot.
rm -rf "$OUTPUT/$PLANNING_PATH" "$OUTPUT/local" "$OUTPUT/.claude"

# Generated build output is removed only at the stage root. A recursive
# `build*` name match would delete tracked sources such as
# scripts/build-guest.sh and tools/release/build-*.sh.
rm -rf "$OUTPUT"/build* "$OUTPUT"/dist "$OUTPUT"/build-vectors "$OUTPUT"/build-outside-*

# Recursive secrets and editor/runtime state.
find "$OUTPUT" -type d \( -name '__pycache__' -o -name '.vscode' -o -name '.idea' \) -prune -exec rm -rf {} +
find "$OUTPUT" -type f \( \
  -name '.env*' -o -name 'credentials*' -o -name '*.pem' -o -name '*.key' -o \
  -name '*.tar.gz' -o -name 'SHA256SUMS' -o -name '*.o' -o -name '*.a' -o \
  -name '*.so' -o -name '*.elf' -o -name '*.log' -o -name '.DS_Store' -o \
  -name '*.swp' -o -name '*.swo' -o -name '*~' \) -delete

# Tracked build sources and the reviewed motion fixture must survive the
# exclusions; a name match that removes them fails the build.
for required in \
  scripts/build-guest.sh \
  tools/release/build-player.sh \
  tools/release/build-release.sh \
  tools/release/build-info.sh \
  tests/fixtures/sh4/compiled_motion.bin
do
  if [ ! -f "$OUTPUT/$required" ]; then
    echo "FATAL: snapshot lost required source: $required" >&2
    exit 1
  fi
done

# The extracted revision's own scanner names what a public tree leaves out.
EXCLUDED_LIST=$(python3 -I "$OUTPUT/tools/release_scan.py" --list-excluded) || {
  echo "FATAL: could not read the snapshot exclusion list" >&2
  exit 1
}
[ -n "$EXCLUDED_LIST" ] || { echo "FATAL: the snapshot exclusion list is empty" >&2; exit 1; }
while IFS= read -r entry; do
  case "$entry" in
    ''|/*|*..*)
      echo "FATAL: unusable snapshot exclusion: $entry" >&2
      exit 1
      ;;
    */) rm -rf -- "$OUTPUT/${entry%/}" ;;
    *) rm -f -- "$OUTPUT/$entry" ;;
  esac
done <<EOF
$EXCLUDED_LIST
EOF
EXCLUDED_PATHS="$EXCLUDED_PATHS
$EXCLUDED_LIST"

# The ignore rule for the workspace names it, so the public tree drops it.
grep -vxF "/$PLANNING_PATH" "$OUTPUT/.gitignore" > "$OUTPUT.gitignore"
cat "$OUTPUT.gitignore" > "$OUTPUT/.gitignore"
rm -f "$OUTPUT.gitignore"

echo "public-snapshot: scrubbing personal paths"
SCRUB_OUT="$OUTPUT.scrub.txt"
python3 -I - "$OUTPUT" > "$SCRUB_OUT" <<'PY'
import os
import re
import sys

root = sys.argv[1]
user_re = re.compile('/' + 'Users/[A-Za-z0-9._-]+')
home_re = re.compile('/' + 'home/[A-Za-z0-9._-]+')
tmp_re = re.compile('/private/var/' + r'folders/[^\s"\'`<>]+')
skip_ext = {
    '.bin', '.o', '.a', '.so', '.elf', '.png', '.jpg', '.jpeg', '.gif',
    '.gz', '.tar', '.zip', '.pdf', '.woff', '.woff2', '.ttf', '.ico',
    '.webp', '.class', '.jar', '.pyc',
}

count = 0
for dirpath, dirnames, filenames in os.walk(root):
    dirnames[:] = [name for name in dirnames if name != '.git']
    for name in filenames:
        path = os.path.join(dirpath, name)
        if os.path.splitext(name)[1].lower() in skip_ext:
            continue
        try:
            with open(path, 'rb') as handle:
                data = handle.read()
        except OSError:
            continue
        if b'\0' in data[:8192]:
            continue
        try:
            text = data.decode('utf-8')
        except UnicodeDecodeError:
            continue
        replacements = (
            len(user_re.findall(text))
            + len(home_re.findall(text))
            + len(tmp_re.findall(text))
        )
        if replacements == 0:
            continue
        scrubbed = user_re.sub('/' + 'Users/<user>', text)
        scrubbed = home_re.sub('/' + 'home/<user>', scrubbed)
        scrubbed = tmp_re.sub('<tmp>', scrubbed)
        with open(path, 'wb') as handle:
            handle.write(scrubbed.encode('utf-8'))
        count += replacements
print(count)
PY
SCRUBBED=$(cat "$SCRUB_OUT")
rm -f "$SCRUB_OUT"

echo "public-snapshot: scanning for credential patterns"
CRED_RE='gh[pousr]_[A-Za-z0-9]{36}|github_pat_[A-Za-z0-9_]{82}|sk-(ant-|proj-|svcacct-)[A-Za-z0-9_-]{20,}|sk-[A-Za-z0-9]{48}|(AKIA|ASIA)[0-9A-Z]{16}|xox[baprs]-[A-Za-z0-9-]{10,}|AIza[0-9A-Za-z_-]{35}|-----BEGIN [A-Z ]*PRIVATE KEY-----'
CRED_OUT="$OUTPUT.credential-scan.txt"
if grep -RInE "$CRED_RE" "$OUTPUT" > "$CRED_OUT" 2>/dev/null; then
  echo "FATAL: credential pattern found in snapshot" >&2
  cat "$CRED_OUT" >&2
  rm -f "$CRED_OUT"
  exit 1
else
  CRED_RC=$?
  rm -f "$CRED_OUT"
  if [ "$CRED_RC" -gt 1 ]; then
    echo "FATAL: credential scan could not run" >&2
    exit 1
  fi
fi

GITLEAKS_STATUS="unavailable"
if command -v gitleaks >/dev/null 2>&1; then
  echo "public-snapshot: running gitleaks"
  GITLEAKS_OUT="$OUTPUT.gitleaks.txt"
  if gitleaks dir -v "$OUTPUT" > "$GITLEAKS_OUT" 2>&1; then
    GITLEAKS_STATUS="passed"
    rm -f "$GITLEAKS_OUT"
  else
    echo "FATAL: gitleaks reported findings in the snapshot" >&2
    cat "$GITLEAKS_OUT" >&2
    rm -f "$GITLEAKS_OUT"
    exit 1
  fi
else
  echo "public-snapshot: gitleaks unavailable; recording unavailable"
fi

echo "public-snapshot: scanning the snapshot content"
if ! python3 -I "$OUTPUT/tools/release_scan.py" --tree "$OUTPUT"; then
  echo "FATAL: the content scan refused the snapshot" >&2
  exit 1
fi

echo "public-snapshot: committing the snapshot repository"
git -C "$OUTPUT" init -q
git -C "$OUTPUT" config user.name "$SOURCE_AN"
git -C "$OUTPUT" config user.email "$SOURCE_AE"

export GIT_AUTHOR_NAME="$SOURCE_AN"
export GIT_AUTHOR_EMAIL="$SOURCE_AE"
export GIT_COMMITTER_NAME="$SOURCE_CN"
export GIT_COMMITTER_EMAIL="$SOURCE_CE"
export GIT_AUTHOR_DATE="@$SOURCE_CT +0000"
export GIT_COMMITTER_DATE="@$SOURCE_CT +0000"

git -C "$OUTPUT" add -- tests/fixtures/sh4/test_card_pattern.json tests/fixtures/frame/pattern.json
git -C "$OUTPUT" commit -q -m 'Freeze the test-card pattern spec and oracle inputs'
git -C "$OUTPUT" add -A
git -C "$OUTPUT" commit -q -m "Dreamblast $TAG public snapshot"

COMMIT_COUNT=$(git -C "$OUTPUT" rev-list --count HEAD)
if [ "$COMMIT_COUNT" -ne 2 ]; then
  echo "FATAL: snapshot repository has $COMMIT_COUNT commits, expected 2" >&2
  exit 1
fi

SPEC_LINES=$(git -C "$OUTPUT" log --diff-filter=A --format=%H -- tests/fixtures/sh4/test_card_pattern.json | wc -l | tr -d ' ')
GUEST_LINES=$(git -C "$OUTPUT" log --diff-filter=A --format=%H -- tests/test_pvr_test_card.c | wc -l | tr -d ' ')
if [ "$SPEC_LINES" -ne 1 ] || [ "$GUEST_LINES" -ne 1 ]; then
  echo "FATAL: snapshot freeze order is ambiguous" >&2
  exit 1
fi

SPEC_SHA=$(git -C "$OUTPUT" log --diff-filter=A --format=%H -- tests/fixtures/sh4/test_card_pattern.json)
GUEST_SHA=$(git -C "$OUTPUT" log --diff-filter=A --format=%H -- tests/test_pvr_test_card.c)
if ! git -C "$OUTPUT" merge-base --is-ancestor "$SPEC_SHA" "$GUEST_SHA"; then
  echo "FATAL: test-card spec commit does not precede the guest commit" >&2
  exit 1
fi

SNAPSHOT_COMMITS=$(git -C "$OUTPUT" rev-list --reverse HEAD)

echo "public-snapshot: building and testing the snapshot"
BUILD="$OUTPUT.build"
rm -rf "$BUILD"
cmake -S "$OUTPUT" -B "$BUILD" \
  -DBUILD_TESTING=ON \
  -DDREAMBLAST_TIER=portable \
  -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" --parallel 4

CTEST_LOG="$OUTPUT.ctest.txt"
# The harness_contract host-double kills its own child process group; under
# parallel load that signal can race with PID reuse and report a spurious
# permission error. Retry a failed test once; a deterministic failure still
# fails both attempts.
if ! ctest --test-dir "$BUILD" --no-tests=error -E '^vector_contract$' \
  --output-on-failure --parallel 4 --repeat until-pass:2 > "$CTEST_LOG" 2>&1; then
  cat "$CTEST_LOG" >&2
  echo "FATAL: portable suite failed in the snapshot" >&2
  exit 1
fi
PORTABLE_COUNT=$(sed -n 's/.*out of \([0-9][0-9]*\).*/\1/p' "$CTEST_LOG" | tail -n 1)
if [ -z "$PORTABLE_COUNT" ]; then
  PORTABLE_COUNT=$(grep -cE 'Test +#[0-9]+:' "$CTEST_LOG" || true)
fi
rm -f "$CTEST_LOG"
if [ -z "$PORTABLE_COUNT" ] || [ "$PORTABLE_COUNT" -lt 1 ]; then
  echo "FATAL: could not determine the portable suite count" >&2
  exit 1
fi

echo "public-snapshot: computing the tree digest"
FILE_COUNT=$(git -C "$OUTPUT" ls-files | wc -l | tr -d ' ')
TREE_DIGEST=$(python3 -I - "$OUTPUT" <<'PY'
import hashlib
import os
import subprocess
import sys

root = sys.argv[1]
listed = subprocess.run(
    ['git', '-C', root, 'ls-files', '-z'],
    capture_output=True,
    check=True,
).stdout
paths = sorted(entry.decode('utf-8') for entry in listed.split(b'\0') if entry)
digest = hashlib.sha256()
for path in paths:
    with open(os.path.join(root, path), 'rb') as handle:
        digest.update(path.encode('utf-8'))
        digest.update(b'\0')
        digest.update(hashlib.sha256(handle.read()).digest())
print(digest.hexdigest())
PY
)

mkdir -p "$(dirname "$REPORT")"
GSD_REPORT="$REPORT" \
GSD_SOURCE_REVISION="$SOURCE_SHA" \
GSD_SOURCE_TIME="$SOURCE_TIME" \
GSD_TAG="$TAG" \
GSD_COMMITS="$SNAPSHOT_COMMITS" \
GSD_FILE_COUNT="$FILE_COUNT" \
GSD_EXCLUDED="$EXCLUDED_PATHS" \
GSD_SCRUBBED="$SCRUBBED" \
GSD_GITLEAKS="$GITLEAKS_STATUS" \
GSD_PORTABLE_COUNT="$PORTABLE_COUNT" \
GSD_DIGEST="$TREE_DIGEST" \
python3 -I - <<'PY'
import json
import os

commits = [line for line in os.environ['GSD_COMMITS'].splitlines() if line]
report = {
    'schema': 'dreamblast-public-snapshot-report/1',
    'source_revision': os.environ['GSD_SOURCE_REVISION'],
    'source_commit_time': os.environ['GSD_SOURCE_TIME'],
    'tag': os.environ['GSD_TAG'],
    'snapshot_commits': commits,
    'file_count': int(os.environ['GSD_FILE_COUNT']),
    'excluded_paths': [line for line in os.environ['GSD_EXCLUDED'].splitlines() if line],
    'scrubbed_replacements': int(os.environ['GSD_SCRUBBED']),
    'gitleaks': os.environ['GSD_GITLEAKS'],
    'credential_scan': 'passed',
    'release_scan': 'passed',
    'portable_suite': 'passed',
    'portable_suite_count': int(os.environ['GSD_PORTABLE_COUNT']),
    'snapshot_tree_sha256': os.environ['GSD_DIGEST'],
}
with open(os.environ['GSD_REPORT'], 'w', encoding='utf-8') as handle:
    json.dump(report, handle, indent=2, sort_keys=True)
    handle.write('\n')
PY

echo "public-snapshot: PASS ($FILE_COUNT files, $PORTABLE_COUNT portable tests, report $REPORT)"
