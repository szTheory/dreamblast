#!/bin/sh
# List (default) or remove (--apply) stale Dreamblast Docker images.
#
# The release and libretro container scripts tag their images with a hash of
# the Dockerfile, so editing a Dockerfile leaves the previous image behind.
# This helper keeps the image set identifiable and small: it keeps the tags the
# current Dockerfiles resolve to, and never removes anything a container uses.
#
# Usage:
#   tools/release/docker-clean.sh            # list stale dreamblast-* images
#   tools/release/docker-clean.sh --apply    # remove them by exact image ID
#
# Only images whose repository starts with "dreamblast-" are considered.
# Nothing is removed without --apply, and never by glob or wildcard.
set -eu

APPLY=0
if [ "${1:-}" = "--apply" ]; then
  APPLY=1
elif [ "$#" -gt 0 ]; then
  echo "usage: $0 [--apply]" >&2
  exit 2
fi

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

current_tag() {
  dockerfile=$1
  prefix=$2
  printf '%s-%s\n' "$prefix" "$(git hash-object -- "$dockerfile" | cut -c1-12)"
}

KEEP_RELEASE=$(current_tag "$SCRIPT_DIR/ubuntu22-release.Dockerfile" dreamblast-release-ubuntu22)
KEEP_LIBRETRO=$(current_tag "$SCRIPT_DIR/../libretro/ubuntu22-libretro.Dockerfile" dreamblast-libretro-ubuntu22)

stale=""
for ref in $(docker images --format '{{.Repository}}:{{.Tag}}' | grep '^dreamblast-' || true); do
  case "$ref" in
    "$KEEP_RELEASE":*|"$KEEP_LIBRETRO":*) continue ;;
  esac
  stale="$stale $ref"
done

if [ -z "$stale" ]; then
  echo "no stale dreamblast images"
  exit 0
fi

echo "keeping: $KEEP_RELEASE, $KEEP_LIBRETRO"
echo "stale:"
for ref in $stale; do
  echo "  $ref"
done

if [ "$APPLY" -eq 0 ]; then
  echo "re-run with --apply to remove these images"
  exit 0
fi

for ref in $stale; do
  if docker ps -a --format '{{.Image}}' | grep -qx "$ref"; then
    echo "skip (in use by a container): $ref" >&2
    continue
  fi
  image_id=$(docker image inspect --format '{{.Id}}' "$ref")
  docker rmi "$image_id"
done
