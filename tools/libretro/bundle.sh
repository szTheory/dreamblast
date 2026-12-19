#!/bin/sh
# Build the deterministic Linux x86_64 libretro prerelease tarball.
#
# The archive is reproducible within the recorded build image: fixed staging
# names, a fixed member order, normalized member modes, GNU tar with sorted
# names, a fixed mtime, numeric root ownership and no ACL, xattr or SELinux
# records, then gzip with no name and no timestamp. BUILD-INFO.txt carries only
# deterministic fields. Run this inside the pinned Linux container; the host
# archive tool does not implement the deterministic flags.
set -eu

MTIME='UTC 2026-01-01'
MEMBERS='BUILD-INFO.txt LICENSE RUNBOOK.md SHA256SUMS THIRD-PARTY-NOTICES.md dreamblast_libretro.info dreamblast_libretro.so es_systems.xml es_systems_disc.xml test-motion.bin'

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
. "$SCRIPT_DIR/../release/version.sh"
TAG=$DB_TAG

OUTPUT=
CORE=
MOTION=
INFO=
BUILD_DIR=
BASE_IMAGE_ID=${DREAMBLAST_BASE_IMAGE_ID:-}

usage() {
  cat >&2 <<'EOF'
usage: bundle.sh --output DIR --core PATH --motion PATH --info PATH
                 [--build-dir DIR] [--base-image-id ID] [--tag TAG]
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --output) OUTPUT=$2; shift 2 ;;
    --core) CORE=$2; shift 2 ;;
    --motion) MOTION=$2; shift 2 ;;
    --info) INFO=$2; shift 2 ;;
    --build-dir) BUILD_DIR=$2; shift 2 ;;
    --base-image-id) BASE_IMAGE_ID=$2; shift 2 ;;
    --tag) TAG=$2; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "bundle: unknown argument: $1" >&2; usage; exit 2 ;;
  esac
done

[ -n "$OUTPUT" ] || { echo "bundle: --output is required" >&2; exit 2; }
[ -n "$CORE" ] || { echo "bundle: --core is required" >&2; exit 2; }
[ -n "$MOTION" ] || { echo "bundle: --motion is required" >&2; exit 2; }
[ -n "$INFO" ] || { echo "bundle: --info is required" >&2; exit 2; }
[ -n "$BASE_IMAGE_ID" ] || {
  echo "bundle: --base-image-id or DREAMBLAST_BASE_IMAGE_ID is required" >&2
  exit 2
}
[ -n "$TAG" ] || { echo "bundle: --tag must not be empty" >&2; exit 2; }
# The bundled documents are filled from the project version, so no other tag can
# name the files they describe.
[ "$TAG" = "$DB_TAG" ] || {
  echo "bundle: --tag $TAG is not supported: this tree builds $DB_TAG" >&2
  exit 2
}
ARTIFACT="dreamblast-libretro-$TAG-prerelease-linux-x86_64.tar.gz"
[ -d "$OUTPUT" ] || mkdir -p -- "$OUTPUT"
# Resolve the output directory before any subshell changes directory.
OUTPUT=$(CDPATH= cd -- "$OUTPUT" && pwd)

for input in "$CORE" "$MOTION" "$INFO"; do
  [ -f "$input" ] || { echo "bundle: missing input: $input" >&2; exit 1; }
done
for document in es_systems.xml es_systems_disc.xml RUNBOOK.md THIRD-PARTY-NOTICES.md; do
  [ -f "$SCRIPT_DIR/$document" ] || {
    echo "bundle: missing bundle document: $document" >&2
    exit 1
  }
done
[ -f "$REPO_ROOT/LICENSE" ] || { echo "bundle: missing LICENSE" >&2; exit 1; }

if [ -z "$BUILD_DIR" ]; then
  # The core is <build>/libretro/dreamblast_libretro.so.
  BUILD_DIR=$(dirname -- "$(dirname -- "$CORE")")
fi

BUILD_IDENTITY=
if [ -f "$BUILD_DIR/identity-Release.txt" ]; then
  BUILD_IDENTITY=$(cat -- "$BUILD_DIR/identity-Release.txt")
elif [ -f "$BUILD_DIR/generated/Release/dreamblast_build.h" ]; then
  BUILD_IDENTITY=$(sed -n 's/^#define DB_COMPILED_BUILD_ID "\(.*\)"$/\1/p' \
    "$BUILD_DIR/generated/Release/dreamblast_build.h")
fi
[ -n "$BUILD_IDENTITY" ] || {
  echo "bundle: build identity not found under $BUILD_DIR" >&2
  exit 1
}

STAGE="$OUTPUT/staging"
if [ -e "$STAGE" ]; then
  echo "bundle: output already contains a staging directory" >&2
  exit 1
fi
mkdir -p -- "$STAGE"

cp -- "$CORE" "$STAGE/dreamblast_libretro.so"
cp -- "$INFO" "$STAGE/dreamblast_libretro.info"
db_filled "$STAGE/dreamblast_libretro.info"
cp -- "$MOTION" "$STAGE/test-motion.bin"
cp -- "$SCRIPT_DIR/es_systems.xml" "$STAGE/es_systems.xml"
cp -- "$SCRIPT_DIR/es_systems_disc.xml" "$STAGE/es_systems_disc.xml"
db_fill "$SCRIPT_DIR/RUNBOOK.md" "$STAGE/RUNBOOK.md"
cp -- "$SCRIPT_DIR/THIRD-PARTY-NOTICES.md" "$STAGE/THIRD-PARTY-NOTICES.md"
cp -- "$REPO_ROOT/LICENSE" "$STAGE/LICENSE"

CORE_SHA_LINE=$(sha256sum -- "$CORE") || exit 1
CORE_SHA=${CORE_SHA_LINE%% *}
[ -n "$CORE_SHA" ] || { echo "bundle: could not hash the core" >&2; exit 1; }
MOTION_SHA_LINE=$(sha256sum -- "$MOTION") || exit 1
MOTION_SHA=${MOTION_SHA_LINE%% *}
[ -n "$MOTION_SHA" ] || { echo "bundle: could not hash the motion image" >&2; exit 1; }
CC_VERSION=$(cc --version | head -n 1)
CMAKE_VERSION=$(cmake --version | head -n 1)

{
  printf 'artifact = %s\n' "$ARTIFACT"
  printf 'profile = dreamcast-direct-load-scene\n'
  printf 'core = dreamblast_libretro\n'
  printf 'build_identity = %s\n' "$BUILD_IDENTITY"
  printf 'base_image = ubuntu:22.04\n'
  printf 'base_image_id = %s\n' "$BASE_IMAGE_ID"
  printf 'reproducibility = byte-identical only within the recorded base_image_id and package set\n'
  printf 'compiler = %s\n' "$CC_VERSION"
  printf 'cmake = %s\n' "$CMAKE_VERSION"
  printf 'c_standard = C17\n'
  printf 'c_flags = -ffile-prefix-map=<repo-root>=. -Wall -Wextra -Wpedantic -Werror\n'
  printf 'core_sha256 = %s\n' "$CORE_SHA"
  printf 'motion_sha256 = %s\n' "$MOTION_SHA"
} > "$STAGE/BUILD-INFO.txt"

if grep -Eq '^[[:space:]]*(timestamp|date|built_at|build_time)[[:space:]]*=' \
    "$STAGE/BUILD-INFO.txt"; then
  echo "bundle: BUILD-INFO contains a timestamp field" >&2
  exit 1
fi

(
  cd -- "$STAGE"
  sha256sum BUILD-INFO.txt LICENSE RUNBOOK.md THIRD-PARTY-NOTICES.md \
    dreamblast_libretro.info dreamblast_libretro.so es_systems.xml es_systems_disc.xml test-motion.bin \
    > SHA256SUMS
)

# Normalize member modes so the archive does not inherit the build
# environment's umask or the toolchain's executable bit on the content image.
# SHA256SUMS hashes content only, so it is unaffected by this.
chmod 0644 -- "$STAGE/BUILD-INFO.txt" "$STAGE/LICENSE" "$STAGE/RUNBOOK.md" \
  "$STAGE/SHA256SUMS" "$STAGE/THIRD-PARTY-NOTICES.md" \
  "$STAGE/dreamblast_libretro.info" "$STAGE/es_systems.xml" \
  "$STAGE/es_systems_disc.xml" \
  "$STAGE/test-motion.bin"
chmod 0755 -- "$STAGE/dreamblast_libretro.so"

for member in $MEMBERS; do
  case "$member" in
    /*|..|../*|*/..|*/../*)
      echo "bundle: unsafe member path: $member" >&2
      exit 1
      ;;
  esac
  [ -f "$STAGE/$member" ] || {
    echo "bundle: missing member: $member" >&2
    exit 1
  }
done

TAR_TMP="$OUTPUT/.$ARTIFACT.tar.tmp"
GZ_TMP="$OUTPUT/.$ARTIFACT.tmp"
(
  cd -- "$STAGE"
  tar --format=gnu --sort=name --mtime="$MTIME" \
      --owner=0 --group=0 --numeric-owner \
      --no-acls --no-xattrs --no-selinux \
      -cf "$TAR_TMP" $MEMBERS
)
gzip -n -9 -c "$TAR_TMP" > "$GZ_TMP"
rm -f -- "$TAR_TMP"
mv -f -- "$GZ_TMP" "$OUTPUT/$ARTIFACT"

LIST=$(tar -tzf "$OUTPUT/$ARTIFACT")
EXPECTED=$(printf '%s\n' $MEMBERS | LC_ALL=C sort)
ACTUAL=$(printf '%s\n' "$LIST" | LC_ALL=C sort)
if [ "$ACTUAL" != "$EXPECTED" ]; then
  echo "bundle: archive member set differs" >&2
  exit 1
fi
for member in $LIST; do
  case "$member" in
    /*|..|../*|*/..|*/../*)
      echo "bundle: unsafe archive member path: $member" >&2
      exit 1
      ;;
  esac
done

echo "PASS: deterministic prerelease bundle $OUTPUT/$ARTIFACT"
