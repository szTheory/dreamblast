#!/bin/sh
# Write deterministic BUILD-INFO provenance for a release artifact.
#
# Only fields that are stable for the same inputs are recorded. There is no
# timestamp, date, built_at or build_time field: the commit time is the
# reproducible SOURCE_DATE_EPOCH-style value from git, and byte-identical
# rebuilds require the recorded base_image_id and package set.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
. "$SCRIPT_DIR/version.sh"

KIND=
BUILD_DIR=
ARTIFACT=
OUTPUT=
BINARY=
BASE_IMAGE_ID=${DREAMBLAST_BASE_IMAGE_ID:-}
TAG=$DB_TAG
COMMIT=
MOTION=
ELF_ARCHIVE=
DISC_ARCHIVE=
DISC_COMMAND=

usage() {
  cat >&2 <<'EOF'
usage: build-info.sh --kind player|core|library --artifact NAME --output PATH
                     --base-image-id ID [--build-dir DIR] [--binary PATH]
                     [--tag TAG] [--commit SHA] [--motion PATH]
                     [--elf-archive PATH] [--disc-archive PATH]
                     [--disc-command PATH]
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --kind) KIND=$2; shift 2 ;;
    --build-dir) BUILD_DIR=$2; shift 2 ;;
    --artifact) ARTIFACT=$2; shift 2 ;;
    --output) OUTPUT=$2; shift 2 ;;
    --binary) BINARY=$2; shift 2 ;;
    --base-image-id) BASE_IMAGE_ID=$2; shift 2 ;;
    --tag) TAG=$2; shift 2 ;;
    --commit) COMMIT=$2; shift 2 ;;
    --motion) MOTION=$2; shift 2 ;;
    --elf-archive) ELF_ARCHIVE=$2; shift 2 ;;
    --disc-archive) DISC_ARCHIVE=$2; shift 2 ;;
    --disc-command) DISC_COMMAND=$2; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "build-info: unknown argument: $1" >&2; usage; exit 2 ;;
  esac
done

[ -n "$KIND" ] || { echo "build-info: --kind is required" >&2; exit 2; }
case "$KIND" in
  player|core|library) ;;
  *) echo "build-info: --kind must be player, core or library" >&2; exit 2 ;;
esac
[ -n "$ARTIFACT" ] || { echo "build-info: --artifact is required" >&2; exit 2; }
[ -n "$OUTPUT" ] || { echo "build-info: --output is required" >&2; exit 2; }
[ -n "$BASE_IMAGE_ID" ] || {
  echo "build-info: --base-image-id or DREAMBLAST_BASE_IMAGE_ID is required" >&2
  exit 2
}

cd "$REPO_ROOT"

if [ -z "$COMMIT" ]; then
  COMMIT=$(git rev-parse HEAD)
fi
COMMIT_TIME=$(git log -1 --format=%ct "$COMMIT")

# A recorded commit only reproduces the artifact when the packaged paths are
# clean. Record the marker so a non-release caller can see it; the release
# recipe refuses to build a dirty tree.
PACKAGED_PATHS='CMakeLists.txt cmake docs tools src include loader disc tests LICENSE README.md'
WORKTREE_DIRTY=no
if [ -n "$(git status --porcelain --untracked-files=no -- $PACKAGED_PATHS)" ]; then
  WORKTREE_DIRTY=yes
fi

CC_VERSION=$(cc --version | head -n 1)
CMAKE_VERSION=$(cmake --version | head -n 1)
C_FLAGS='-ffile-prefix-map=<repo-root>=. -Wall -Wextra -Wpedantic -Werror'
PROFILE=dreamcast-direct-load-scene

digest() {
  line=$(sha256sum -- "$1") || exit 1
  printf '%s' "${line%% *}"
}

require_binary() {
  [ -n "$BINARY" ] || { echo "build-info: --binary is required for $KIND" >&2; exit 2; }
  [ -f "$BINARY" ] || { echo "build-info: no such binary: $BINARY" >&2; exit 1; }
}

gate_max() {
  output=$(sh "$SCRIPT_DIR/glibc-gate.sh" "$1") || {
    echo "build-info: the glibc gate failed for $1" >&2
    exit 1
  }
  value=$(printf '%s\n' "$output" | sed -n 's/^max_glibc_symbol = //p')
  [ -n "$value" ] || {
    echo "build-info: the glibc gate reported no maximum for $1" >&2
    exit 1
  }
  printf '%s' "$value"
}

OUTPUT_TMP="$OUTPUT.tmp.$$"
trap 'rm -f -- "$OUTPUT_TMP"' EXIT HUP INT TERM

{
  printf 'artifact = %s\n' "$ARTIFACT"
  printf 'kind = %s\n' "$KIND"
  printf 'tag = %s\n' "$TAG"
  printf 'commit = %s\n' "$COMMIT"
  printf 'commit_time_epoch = %s\n' "$COMMIT_TIME"
  printf 'worktree_dirty = %s\n' "$WORKTREE_DIRTY"
  printf 'built_on = ubuntu:22.04 (glibc 2.35)\n'
  printf 'base_image_id = %s\n' "$BASE_IMAGE_ID"
  printf 'compiler = %s\n' "$CC_VERSION"
  printf 'cmake = %s\n' "$CMAKE_VERSION"
  printf 'c_standard = C17\n'
  printf 'c_flags = %s\n' "$C_FLAGS"
  # The library asset serves every public profile and names none.
  [ "$KIND" = library ] || printf 'profile = %s\n' "$PROFILE"

  case "$KIND" in
    player)
      require_binary
      SDL_BUILD=$(sdl2-config --version)
      printf 'sdl2_build_version = %s\n' "$SDL_BUILD"
      REPORT="$BUILD_DIR/selftest-report.json"
      [ -f "$REPORT" ] || {
        echo "build-info: missing self-test report: $REPORT" >&2
        exit 1
      }
      SDL_RUNTIME=$(sed -n 's/.*"sdl2_version":"\([0-9.]*\)".*/\1/p' "$REPORT")
      [ -n "$SDL_RUNTIME" ] || {
        echo "build-info: the self-test report has no sdl2_version" >&2
        exit 1
      }
      printf 'sdl2_runtime_version = %s\n' "$SDL_RUNTIME"
      printf 'linker_flags = %s\n' '-Wl,-z,relro,-z,now'
      printf 'max_glibc_symbol = %s\n' "$(gate_max "$BINARY")"
      printf 'binary_sha256 = %s\n' "$(digest "$BINARY")"
      ;;
    core)
      require_binary
      printf 'core_sha256 = %s\n' "$(digest "$BINARY")"
      if [ -n "$MOTION" ]; then
        [ -f "$MOTION" ] || { echo "build-info: no such motion image: $MOTION" >&2; exit 1; }
        printf 'motion_sha256 = %s\n' "$(digest "$MOTION")"
      fi
      printf 'max_glibc_symbol = %s\n' "$(gate_max "$BINARY")"
      ;;
    library)
      require_binary
      printf 'core_archive_sha256 = %s\n' "$(digest "$BINARY")"
      [ -n "$ELF_ARCHIVE" ] || {
        echo "build-info: --elf-archive is required for the library kind" >&2
        exit 2
      }
      [ -f "$ELF_ARCHIVE" ] || {
        echo "build-info: no such ELF archive: $ELF_ARCHIVE" >&2
        exit 1
      }
      printf 'elf_archive_sha256 = %s\n' "$(digest "$ELF_ARCHIVE")"
      [ -f "$DISC_ARCHIVE" ] || {
        echo "build-info: --disc-archive is required for the library kind" >&2
        exit 2
      }
      [ -f "$DISC_COMMAND" ] || {
        echo "build-info: --disc-command is required for the library kind" >&2
        exit 2
      }
      printf 'disc_archive_sha256 = %s\n' "$(digest "$DISC_ARCHIVE")"
      printf 'disc_command_sha256 = %s\n' "$(digest "$DISC_COMMAND")"
      ;;
  esac

  if [ "$KIND" = player ]; then
    printf 'sdl2_note = %s\n' \
      'the tarball does not bundle SDL2; the runtime resolves the system libSDL2-2.0.so.0'
  fi
  printf 'reproducibility = %s\n' \
    'byte-identical rebuilds require the recorded base_image_id and package set'
} > "$OUTPUT_TMP"

if grep -Eq '^[[:space:]]*(timestamp|date|built_at|build_time)[[:space:]]*=' "$OUTPUT_TMP"; then
  echo "build-info: BUILD-INFO contains a timestamp field" >&2
  exit 1
fi

mv -f -- "$OUTPUT_TMP" "$OUTPUT"
trap - EXIT HUP INT TERM
echo "PASS: wrote $OUTPUT"
