#!/bin/sh
# Stage and archive the deterministic Linux x86_64 library asset.
#
# The install prefix is staged from the same configured build. The installed
# player is moved out of bin/ so the library asset cannot ship it: the library
# keeps lib/, include/, lib/cmake and bin/dreamblast-disc-boot, plus LICENSE and
# BUILD-INFO.txt. The static archives are reproducible because the release
# configure sets a deterministic ar rule.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
. "$SCRIPT_DIR/version.sh"

OUTPUT=
BUILD_DIR=
BASE_IMAGE_ID=${DREAMBLAST_BASE_IMAGE_ID:-}
TAG=$DB_TAG

usage() {
  cat >&2 <<'EOF'
usage: bundle-library.sh --output DIR --build-dir DIR [--base-image-id ID] [--tag TAG]
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --output) OUTPUT=$2; shift 2 ;;
    --build-dir) BUILD_DIR=$2; shift 2 ;;
    --base-image-id) BASE_IMAGE_ID=$2; shift 2 ;;
    --tag) TAG=$2; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "bundle-library: unknown argument: $1" >&2; usage; exit 2 ;;
  esac
done

[ -n "$OUTPUT" ] || { echo "bundle-library: --output is required" >&2; exit 2; }
[ -n "$BUILD_DIR" ] || { echo "bundle-library: --build-dir is required" >&2; exit 2; }
[ -n "$BASE_IMAGE_ID" ] || {
  echo "bundle-library: --base-image-id or DREAMBLAST_BASE_IMAGE_ID is required" >&2
  exit 2
}

[ "$TAG" = "$DB_TAG" ] || {
  echo "bundle-library: --tag $TAG is not supported: this tree builds $DB_TAG" >&2
  exit 2
}

cd -- "$REPO_ROOT"
[ -d "$BUILD_DIR" ] || { echo "bundle-library: no such build directory: $BUILD_DIR" >&2; exit 1; }
[ -d "$OUTPUT" ] || mkdir -p -- "$OUTPUT"
OUTPUT=$(CDPATH= cd -- "$OUTPUT" && pwd)

ARTIFACT="dreamblast-$TAG-linux-x86_64.tar.gz"
STAGE="$OUTPUT/.stage-library"
[ ! -e "$STAGE" ] || {
  echo "bundle-library: output already contains a library staging directory" >&2
  exit 1
}
mkdir -p -- "$STAGE"

cmake --install "$BUILD_DIR" --prefix "$STAGE"

# The install puts the player and the disc command under bin/. Assert those are
# the only entries, then move the player out of the stage so the library asset
# cannot ship it.
[ -d "$STAGE/bin" ] || { echo "bundle-library: install produced no bin/ directory" >&2; exit 1; }
BIN_ENTRIES=$(ls -A "$STAGE/bin" | LC_ALL=C sort | tr '\n' ' ')
[ "$BIN_ENTRIES" = "dreamblast-disc-boot dreamblast-player " ] || {
  echo "bundle-library: bin/ contains unexpected entries: $BIN_ENTRIES" >&2
  exit 1
}
SCRATCH="$OUTPUT/.library-player-scratch"
mv -f -- "$STAGE/bin/dreamblast-player" "$SCRATCH"
DISC_BOOT="$STAGE/bin/dreamblast-disc-boot"
strip --strip-unneeded "$DISC_BOOT"
sh "$SCRIPT_DIR/glibc-gate.sh" "$DISC_BOOT"

[ -d "$STAGE/lib" ] || { echo "bundle-library: install produced no lib/" >&2; exit 1; }
[ -d "$STAGE/include" ] || { echo "bundle-library: install produced no include/" >&2; exit 1; }
[ -d "$STAGE/lib/cmake" ] || { echo "bundle-library: install produced no lib/cmake" >&2; exit 1; }
for required in lib/libdreamblast_core.a lib/libdreamblast_elf.a \
  lib/libdreamblast_disc.a include/dreamblast/dreamblast_disc.h; do
  [ -f "$STAGE/$required" ] || {
    echo "bundle-library: install produced no $required" >&2
    exit 1
  }
done

cp -- "$REPO_ROOT/LICENSE" "$STAGE/LICENSE"

sh "$SCRIPT_DIR/build-info.sh" --kind library \
  --build-dir "$BUILD_DIR" \
  --artifact "$ARTIFACT" \
  --output "$STAGE/BUILD-INFO.txt" \
  --binary "$STAGE/lib/libdreamblast_core.a" \
  --elf-archive "$STAGE/lib/libdreamblast_elf.a" \
  --disc-archive "$STAGE/lib/libdreamblast_disc.a" \
  --disc-command "$DISC_BOOT" \
  --base-image-id "$BASE_IMAGE_ID" \
  --tag "$TAG"

# The archive root may contain only bin/, lib/, include/, LICENSE and
# BUILD-INFO.txt, and bin/ only the disc command.
for entry in $(ls -A "$STAGE"); do
  case "$entry" in
    bin|lib|include|LICENSE|BUILD-INFO.txt) ;;
    *)
      echo "bundle-library: unexpected staging entry: $entry" >&2
      exit 1
      ;;
  esac
done

MEMBERS="$OUTPUT/.library-members.txt"
(
  cd -- "$STAGE"
  find . -mindepth 1 | sed 's#^\./##' | LC_ALL=C sort
) > "$MEMBERS"
[ "$(grep '^bin/' "$MEMBERS")" = bin/dreamblast-disc-boot ] || {
  echo "bundle-library: bin/ must hold exactly the disc command" >&2
  exit 1
}

sh "$SCRIPT_DIR/deterministic-archive.sh" \
  --stage "$STAGE" \
  --output "$OUTPUT/$ARTIFACT" \
  --members-file "$MEMBERS" \
  --executable bin/dreamblast-disc-boot

rm -rf -- "$STAGE" "$MEMBERS" "$SCRATCH"
echo "PASS: deterministic library bundle $OUTPUT/$ARTIFACT"
