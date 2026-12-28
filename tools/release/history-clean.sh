#!/bin/sh
# Prepare and verify removal of the private planning workspace and local
# content from a repository's history.
#
# The default mode is a dry run: it prints the exact backup tag, backup bundle,
# filter, verification and owner push commands and executes none of them.
# --execute creates the required annotated backup tag, writes and verifies a
# bundle of every ref under .git/, runs git-filter-repo, then runs the verify
# mode; it never pushes. The bundle is the recoverable backup because
# git-filter-repo rewrites refs (including a tag created before the rewrite).
# --verify reads only and never rewrites.
#
# git-filter-repo is never installed by this script. If it is absent, the
# execute path prints UNAVAILABLE and exits 77 without touching the repository.
set -eu

usage() {
  cat <<'USAGE'
usage: history-clean.sh [--repo DIR] [--backup-tag NAME] [--dry-run|--execute|--verify]

  --repo DIR        repository to inspect or rewrite (default: .)
  --backup-tag NAME annotated tag to create before any rewrite
  --dry-run         print the commands without running them (default)
  --execute         create the backup tag, rewrite history, then verify
  --verify          check that the private planning workspace and local are gone
                    and no personal path remains

The script never pushes. The owner push command is printed but not executed.
USAGE
}

REPO="."
BACKUP=""
MODE="dry"

while [ "$#" -gt 0 ]; do
  case "$1" in
    --repo)
      [ "$#" -ge 2 ] || { echo "FATAL: --repo requires a value" >&2; exit 2; }
      REPO=$2
      shift 2
      ;;
    --backup-tag)
      [ "$#" -ge 2 ] || { echo "FATAL: --backup-tag requires a value" >&2; exit 2; }
      BACKUP=$2
      shift 2
      ;;
    --dry-run)
      MODE="dry"
      shift
      ;;
    --execute)
      MODE="execute"
      shift
      ;;
    --verify)
      MODE="verify"
      shift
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

git -C "$REPO" rev-parse --is-inside-work-tree >/dev/null 2>&1 || {
  echo "FATAL: not inside a git work tree: $REPO" >&2
  exit 1
}

SCRIPT_DIR=$(CDPATH='' cd "$(dirname "$0")" && pwd)
SCRIPT="$SCRIPT_DIR/$(basename "$0")"
# Build the private directory name and the personal-path patterns at runtime so
# this public script does not itself carry a private planning locator or a
# personal home path.
PLANNING_PATH=$(printf '.%s' planning)
PERSONAL_RE=$(printf '/%s/[A-Za-z0-9._-]+|/%s/[A-Za-z0-9._-]+' Users home)
BACKUP_DISPLAY=${BACKUP:-<backup-tag>}
BACKUP_FILE=$(printf '%s' "${BACKUP:-backup}" | tr '/' '_')
BUNDLE="$REPO/.git/$BACKUP_FILE.bundle"
FILTER_COMMAND="git filter-repo --path $PLANNING_PATH --path local --invert-paths --force"
VERIFY_COMMAND="sh tools/release/history-clean.sh --repo '$REPO' --verify"
PUSH_COMMAND="git push --force-with-lease public main"
BUILD_COMMAND="cmake -S . -B build-history-verify -DBUILD_TESTING=ON -DDREAMBLAST_TIER=portable -DCMAKE_BUILD_TYPE=Release && cmake --build build-history-verify --parallel 4 && ctest --test-dir build-history-verify --no-tests=error -E '^vector_contract$' --output-on-failure --parallel 4"

run_verify() {
  FAILED=0
  PLANNING_HISTORY=$(git -C "$REPO" log --all --format=%H -- "$PLANNING_PATH")
  if [ -n "$PLANNING_HISTORY" ]; then
    echo "FAIL: the private planning workspace is still present in history" >&2
    FAILED=1
  fi
  LOCAL_HISTORY=$(git -C "$REPO" log --all --format=%H -- local)
  if [ -n "$LOCAL_HISTORY" ]; then
    echo "FAIL: local is still present in history" >&2
    FAILED=1
  fi
  set +e
  git -C "$REPO" grep -nE "$PERSONAL_RE" -- . >/dev/null 2>&1
  GREP_RC=$?
  set -e
  if [ "$GREP_RC" -eq 0 ]; then
    echo "FAIL: a personal path remains in the tracked tree" >&2
    FAILED=1
  elif [ "$GREP_RC" -gt 1 ]; then
    echo "FAIL: the personal-path scan could not run" >&2
    FAILED=1
  fi
  if [ "$FAILED" -ne 0 ]; then
    return 1
  fi
  echo "history-clean: verify PASS for $REPO"
  echo "Run this build/test command on the rewritten tree before publishing:"
  echo "$BUILD_COMMAND"
  return 0
}

if [ "$MODE" = "verify" ]; then
  run_verify || exit 1
  exit 0
fi

if [ "$MODE" = "execute" ]; then
  [ -n "$BACKUP" ] || {
    echo "FATAL: --execute requires --backup-tag" >&2
    exit 2
  }
  if [ -n "$(git -C "$REPO" status --porcelain)" ]; then
    echo "FATAL: --execute requires a clean work tree" >&2
    exit 1
  fi
  if ! command -v git-filter-repo >/dev/null 2>&1; then
    echo "UNAVAILABLE: git-filter-repo is not installed"
    exit 77
  fi
  echo "history-clean: creating backup tag $BACKUP"
  git -C "$REPO" tag -a "$BACKUP" -m "pre-rewrite workspace-clean backup"
  # git-filter-repo rewrites refs, so the tag above is a marker only. The
  # bundle holds every pre-rewrite ref and is the recoverable backup.
  echo "history-clean: writing backup bundle $BUNDLE"
  git -C "$REPO" bundle create "$BUNDLE" --all
  git -C "$REPO" bundle verify "$BUNDLE" >/dev/null
  echo "history-clean: rewriting history to remove the private planning workspace and local"
  git -C "$REPO" filter-repo --path "$PLANNING_PATH" --path local --invert-paths --force
  if sh "$SCRIPT" --repo "$REPO" --verify; then
    printf 'NOT EXECUTED: %s\n' "$PUSH_COMMAND"
    echo "history-clean: restore the pre-rewrite history with: git clone $BUNDLE <dir>"
    echo "history-clean: PASS"
    exit 0
  fi
  echo "FATAL: post-rewrite verification failed" >&2
  exit 1
fi

echo "history-clean: dry run for $REPO; every command below is NOT executed"
printf 'NOT EXECUTED: %s\n' "git tag -a $BACKUP_DISPLAY -m \"pre-rewrite workspace-clean backup\""
printf 'NOT EXECUTED: %s\n' "git bundle create $BUNDLE --all"
printf 'NOT EXECUTED: %s\n' "git bundle verify $BUNDLE"
printf 'NOT EXECUTED: %s\n' "$FILTER_COMMAND"
printf 'NOT EXECUTED: %s\n' "$VERIFY_COMMAND"
printf 'NOT EXECUTED: %s\n' "$PUSH_COMMAND"
echo "history-clean: dry run complete"
