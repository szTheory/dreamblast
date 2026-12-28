#!/bin/sh
# Build the pinned Linux x86_64 libretro build image once, then run a command in
# it as the invoking user. The repository is bind-mounted at /work. Usable from
# the repository root or any other working directory.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
DOCKERFILE="$SCRIPT_DIR/ubuntu22-libretro.Dockerfile"
# Key the image tag on the Dockerfile content so editing it forces a rebuild
# instead of silently reusing an image built from an older definition.
IMAGE_TAG="dreamblast-libretro-ubuntu22-$(git hash-object -- "$DOCKERFILE" | cut -c1-12)"

IMAGE_ID=$(docker image inspect --format '{{.Id}}' "$IMAGE_TAG" 2>/dev/null || true)
if [ -z "$IMAGE_ID" ]; then
  docker build --platform linux/amd64 -f "$DOCKERFILE" -t "$IMAGE_TAG" "$SCRIPT_DIR"
  IMAGE_ID=$(docker image inspect --format '{{.Id}}' "$IMAGE_TAG")
fi

exec docker run --rm --platform linux/amd64 \
  --user "$(id -u):$(id -g)" \
  -e HOME=/tmp \
  -e DREAMBLAST_BASE_IMAGE_ID="$IMAGE_ID" \
  -v "$REPO_ROOT:/work" \
  -w /work \
  "$IMAGE_TAG" "$@"
