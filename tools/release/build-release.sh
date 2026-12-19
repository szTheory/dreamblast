#!/bin/sh
# One deterministic recipe for the Linux x86_64 release assets.
#
# Run inside tools/release/container.sh. This script builds the player and the
# libretro core in one configure/build, stages the player bundle, then (in the
# full recipe) stages the libretro and library assets and writes the
# release-level SHA256SUMS last.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
. "$SCRIPT_DIR/version.sh"

OUTPUT=
BUILD_DIR=build-release
BASE_IMAGE_ID=${DREAMBLAST_BASE_IMAGE_ID:-}
TAG=$DB_TAG
MOTION=
TESTS=
TEST_REGEX=
JUNIT=

usage() {
  cat >&2 <<'EOF'
usage: build-release.sh --output DIR [--build-dir DIR] [--base-image-id ID]
                        [--tag TAG] --motion PATH
                        [--tests] [--test-regex PATTERN] [--junit PATH]
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --output) OUTPUT=$2; shift 2 ;;
    --build-dir) BUILD_DIR=$2; shift 2 ;;
    --base-image-id) BASE_IMAGE_ID=$2; shift 2 ;;
    --tag) TAG=$2; shift 2 ;;
    --motion) MOTION=$2; shift 2 ;;
    --tests) TESTS=--tests; shift ;;
    --test-regex) TEST_REGEX=$2; shift 2 ;;
    --junit) JUNIT=$2; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "build-release: unknown argument: $1" >&2; usage; exit 2 ;;
  esac
done

[ -n "$OUTPUT" ] || { echo "build-release: --output is required" >&2; exit 2; }
[ -n "$BASE_IMAGE_ID" ] || {
  echo "build-release: --base-image-id or DREAMBLAST_BASE_IMAGE_ID is required" >&2
  exit 2
}
[ -n "$MOTION" ] || { echo "build-release: --motion is required" >&2; exit 2; }

# Only the tag of the project version is accepted, so the assets, the filled
# documents and BUILD-INFO agree and no other ref name reaches a file path.
[ "$TAG" = "$DB_TAG" ] || {
  echo "build-release: --tag $TAG is not supported: this tree builds $DB_TAG" >&2
  exit 2
}

cd -- "$REPO_ROOT"
# BUILD-INFO records commit=HEAD, so the packaged paths must be clean for the
# recorded commit to reproduce the artifact bytes. Root CMakeLists.txt and cmake/
# are configure inputs installed into the library asset, so they belong to the
# same identity set as the Core, loader and docs.
if [ -n "$(git status --porcelain --untracked-files=no -- \
    CMakeLists.txt cmake docs tools src include loader disc tests LICENSE README.md)" ]; then
  echo "build-release: the worktree has uncommitted changes in packaged paths" >&2
  echo "  commit or stash them so BUILD-INFO commit=HEAD reproduces the bytes" >&2
  exit 1
fi
[ -f "$MOTION" ] || { echo "build-release: missing motion image: $MOTION" >&2; exit 1; }

# The motion image is an input to the libretro bundle. Verify its digest
# against the committed manifest before any bundle uses it.
MOTION_SHA=$(python3 -I -c 'import json, sys; print(json.load(open(sys.argv[1]))["image"]["sha256"])' \
  tests/fixtures/sh4/compiled_motion.json)
ACTUAL_SHA=$(sha256sum -- "$MOTION" | cut -d' ' -f1)
[ "$ACTUAL_SHA" = "$MOTION_SHA" ] || {
  echo "build-release: motion image digest mismatch" >&2
  echo "  expected $MOTION_SHA" >&2
  echo "  actual   $ACTUAL_SHA" >&2
  exit 1
}

[ -d "$OUTPUT" ] || mkdir -p -- "$OUTPUT"
OUTPUT=$(CDPATH= cd -- "$OUTPUT" && pwd)

# One configure/build produces the stripped player, the libretro core, the
# self-test report and the BUILD-INFO files. With --tests it also produces the
# portable test inventory from the same build directory that installs the
# library and stages the player; the options pass through verbatim.
set -- --build-dir "$BUILD_DIR"
[ -n "$TESTS" ] && set -- "$@" "$TESTS"
[ -n "$TEST_REGEX" ] && set -- "$@" --test-regex "$TEST_REGEX"
[ -n "$JUNIT" ] && set -- "$@" --junit "$JUNIT"
sh "$SCRIPT_DIR/build-player.sh" "$@"

sh "$SCRIPT_DIR/bundle-player.sh" \
  --output "$OUTPUT" \
  --build-dir "$BUILD_DIR" \
  --base-image-id "$BASE_IMAGE_ID" \
  --tag "$TAG"

# The libretro bundle reuses the existing deterministic recipe from phase 30.1.
sh "$SCRIPT_DIR/../libretro/bundle.sh" \
  --output "$OUTPUT" \
  --core "$BUILD_DIR/libretro/dreamblast_libretro.so" \
  --motion "$MOTION" \
  --info "$BUILD_DIR/libretro/dreamblast_libretro.info" \
  --build-dir "$BUILD_DIR" \
  --base-image-id "$BASE_IMAGE_ID" \
  --tag "$TAG"
rm -rf -- "$OUTPUT/staging"

sh "$SCRIPT_DIR/bundle-library.sh" \
  --output "$OUTPUT" \
  --build-dir "$BUILD_DIR" \
  --base-image-id "$BASE_IMAGE_ID" \
  --tag "$TAG"

db_fill "$REPO_ROOT/docs/player/BOOT-SCOPE.md" "$OUTPUT/BOOT-SCOPE.md"

# The release-level checksum is written last, over the exact uploaded bytes.
# Do not re-tar any asset after this point.
LIBRARY="dreamblast-$TAG-linux-x86_64.tar.gz"
PLAYER="dreamblast-player-$TAG-linux-x86_64.tar.gz"
LIBRETRO="dreamblast-libretro-$TAG-prerelease-linux-x86_64.tar.gz"
(
  cd -- "$OUTPUT"
  sha256sum -- "$LIBRARY" "$PLAYER" "$LIBRETRO" BOOT-SCOPE.md > SHA256SUMS
  sha256sum -c SHA256SUMS
)

# The directory and its SHA256SUMS must name the same set, in both directions, so
# an unlisted or missing file cannot reach the upload.
python3 -I "$REPO_ROOT/tools/release/check_assets.py" --assets "$OUTPUT"

# Content check of the finished assets. It only reads: nothing is re-archived or
# rewritten after checksumming.
python3 -I "$REPO_ROOT/tools/release_scan.py" --artifacts "$OUTPUT"

echo "PASS: release assets in $OUTPUT"
