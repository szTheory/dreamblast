#!/bin/sh
# Replay the required-fast job of .github/workflows/check.yml locally with act.
#
# Usage: sh tools/ci/act-replay.sh [--cell gcc-release|clang-sanitizers] [--init]
#
# The replay uses a throwaway image derived from the stock act image (hosted runners
# preinstall cmake and clang, the stock image lacks cmake). The image tag and one
# container label carry a run id, so this run removes exactly its own image and its own
# containers and nothing else. The last line is RESULT passed, RESULT failed exit=N, or
# a line starting with UNAVAILABLE (exit 2), which is a blocker and never a pass.
set -eu

CELL=gcc-release
INIT=
while [ "$#" -gt 0 ]; do
    case "$1" in
        --cell)
            [ "$#" -ge 2 ] || { echo "UNAVAILABLE: --cell needs a value" >&2; exit 2; }
            CELL=$2
            shift 2
            ;;
        --init)
            INIT=--init
            shift
            ;;
        *)
            echo "usage: sh tools/ci/act-replay.sh [--cell gcc-release|clang-sanitizers] [--init]" >&2
            exit 64
            ;;
    esac
done
case "$CELL" in
    gcc-release | clang-sanitizers) ;;
    *)
        echo "usage: unknown cell $CELL" >&2
        exit 64
        ;;
esac

ROOT=$(cd "$(dirname "$0")/../.." && pwd)

command -v docker >/dev/null 2>&1 || { echo "UNAVAILABLE: docker is not installed"; exit 2; }
command -v act >/dev/null 2>&1 || { echo "UNAVAILABLE: act is not installed"; exit 2; }
docker info >/dev/null 2>&1 || { echo "UNAVAILABLE: the Docker daemon does not answer"; exit 2; }

RECIPE='FROM catthehacker/ubuntu:act-24.04
RUN apt-get update && apt-get install -y --no-install-recommends cmake clang libclang-rt-18-dev && rm -rf /var/lib/apt/lists/*'
HASH=$(printf '%s\n' "$RECIPE" | shasum -a 256 | cut -c1-12)
RUNID="$$-$(date +%s)"
TAG="dreamblast-act-replay:$HASH-$RUNID"
LABEL="dreamblast-act-replay-run=$RUNID"
IDS=$(mktemp "${TMPDIR:-/tmp}/dreamblast-act-ids.XXXXXX")
BUILT=

# Remove only what this run started: containers carrying the dreamblast-act-replay-run label
# with this run's id, then the image by its exact tag.
cleanup() {
    docker ps -a -q --filter "label=$LABEL" >"$IDS" 2>/dev/null || true
    while read -r id; do
        [ -n "$id" ] || continue
        docker stop "$id" >/dev/null 2>&1 || true
        docker rm "$id" >/dev/null 2>&1 || true
    done <"$IDS"
    rm -f "$IDS"
    if [ -n "$BUILT" ]; then
        docker rmi "$TAG" >/dev/null 2>&1 || true
    fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

printf '%s\n' "$RECIPE" | docker build --pull=false -t "$TAG" - || { echo "UNAVAILABLE: the replay image could not be built"; exit 2; }
BUILT=1

cd "$ROOT"
STATUS=0
act -j required-fast --matrix "name:$CELL" -P "ubuntu-24.04=$TAG" --pull=false --rm \
    --container-options "--label $LABEL${INIT:+ $INIT}" || STATUS=$?

if [ "$STATUS" -eq 0 ]; then
    echo "RESULT passed"
else
    echo "RESULT failed exit=$STATUS"
fi
exit "$STATUS"
