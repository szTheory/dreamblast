#!/bin/sh
# Stage and archive the deterministic Linux x86_64 player bundle.
#
# The staging directory contains exactly the documented member set under one
# top-level directory: the stripped player, the runbook as README.md, the boot
# scope, the license, the third-party notices, BUILD-INFO.txt, the standalone
# ES-DE entry, SAMPLES.md and the authorized test card with its expected frame.
# An internal SHA256SUMS covers the extracted members; the release-level
# checksum covers the tarball itself.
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
usage: bundle-player.sh --output DIR --build-dir DIR [--base-image-id ID] [--tag TAG]
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --output) OUTPUT=$2; shift 2 ;;
    --build-dir) BUILD_DIR=$2; shift 2 ;;
    --base-image-id) BASE_IMAGE_ID=$2; shift 2 ;;
    --tag) TAG=$2; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "bundle-player: unknown argument: $1" >&2; usage; exit 2 ;;
  esac
done

[ -n "$OUTPUT" ] || { echo "bundle-player: --output is required" >&2; exit 2; }
[ -n "$BUILD_DIR" ] || { echo "bundle-player: --build-dir is required" >&2; exit 2; }
[ -n "$BASE_IMAGE_ID" ] || {
  echo "bundle-player: --base-image-id or DREAMBLAST_BASE_IMAGE_ID is required" >&2
  exit 2
}

# The bundled documents are filled from the project version, so no other tag can
# name the files they describe.
[ "$TAG" = "$DB_TAG" ] || {
  echo "bundle-player: --tag $TAG is not supported: this tree builds $DB_TAG" >&2
  exit 2
}

cd -- "$REPO_ROOT"
[ -d "$OUTPUT" ] || mkdir -p -- "$OUTPUT"
OUTPUT=$(CDPATH= cd -- "$OUTPUT" && pwd)

PLAYER="$BUILD_DIR/stripped/dreamblast-player"
[ -f "$PLAYER" ] || { echo "bundle-player: missing stripped player: $PLAYER" >&2; exit 1; }
for document in docs/player/RUNBOOK.md docs/player/BOOT-SCOPE.md docs/player/SAMPLES.md \
                tools/release/es_systems.xml tools/release/THIRD-PARTY-NOTICES.md; do
  [ -f "$REPO_ROOT/$document" ] || {
    echo "bundle-player: missing bundle document: $document" >&2
    exit 1
  }
done
[ -f "$REPO_ROOT/LICENSE" ] || { echo "bundle-player: missing LICENSE" >&2; exit 1; }

ARTIFACT="dreamblast-player-$TAG-linux-x86_64.tar.gz"
TOP="dreamblast-player-$TAG-linux-x86_64"
STAGE="$OUTPUT/.stage-player"
[ ! -e "$STAGE" ] || {
  echo "bundle-player: output already contains a player staging directory" >&2
  exit 1
}
mkdir -p -- "$STAGE/$TOP/samples"

install -m 0755 -- "$PLAYER" "$STAGE/$TOP/dreamblast-player"
db_fill "$REPO_ROOT/docs/player/RUNBOOK.md" "$STAGE/$TOP/README.md"
db_fill "$REPO_ROOT/docs/player/BOOT-SCOPE.md" "$STAGE/$TOP/BOOT-SCOPE.md"
cp -- "$REPO_ROOT/LICENSE" "$STAGE/$TOP/LICENSE"
cp -- "$REPO_ROOT/tools/release/THIRD-PARTY-NOTICES.md" "$STAGE/$TOP/THIRD-PARTY-NOTICES.md"
cp -- "$REPO_ROOT/tools/release/es_systems.xml" "$STAGE/$TOP/es_systems.xml"
cp -- "$REPO_ROOT/docs/player/SAMPLES.md" "$STAGE/$TOP/SAMPLES.md"

python3 -I tools/encode_pvr_test_card.py --source tests/test_pvr_test_card.c \
  --case case_pvr_test_card_words --output "$STAGE/$TOP/samples/testcard.bin"
python3 -I tools/test_card_oracle.py --spec tests/fixtures/sh4/test_card_pattern.json \
  --output "$STAGE/$TOP/samples/testcard-frame.bin"

sh "$SCRIPT_DIR/build-info.sh" --kind player \
  --build-dir "$BUILD_DIR" \
  --artifact "$ARTIFACT" \
  --output "$STAGE/$TOP/BUILD-INFO.txt" \
  --binary "$PLAYER" \
  --base-image-id "$BASE_IMAGE_ID" \
  --tag "$TAG"

# Every non-binary member is 0644; deterministic-archive.sh re-normalizes the
# modes and sets the player to 0755.
chmod 0644 -- "$STAGE/$TOP/README.md" "$STAGE/$TOP/BOOT-SCOPE.md" \
  "$STAGE/$TOP/LICENSE" "$STAGE/$TOP/THIRD-PARTY-NOTICES.md" \
  "$STAGE/$TOP/BUILD-INFO.txt" "$STAGE/$TOP/es_systems.xml" \
  "$STAGE/$TOP/SAMPLES.md" "$STAGE/$TOP/samples/testcard.bin" \
  "$STAGE/$TOP/samples/testcard-frame.bin"

# The bundle-internal checksum lets a reader verify the extracted members
# without the release-level file. It covers every member except itself.
(
  cd -- "$STAGE/$TOP"
  sha256sum BOOT-SCOPE.md BUILD-INFO.txt LICENSE README.md SAMPLES.md \
    THIRD-PARTY-NOTICES.md dreamblast-player es_systems.xml \
    samples/testcard-frame.bin samples/testcard.bin > SHA256SUMS
)
chmod 0644 -- "$STAGE/$TOP/SHA256SUMS"

MEMBERS="$OUTPUT/.player-members.txt"
cat > "$MEMBERS" <<EOF
$TOP
$TOP/BOOT-SCOPE.md
$TOP/BUILD-INFO.txt
$TOP/LICENSE
$TOP/README.md
$TOP/SHA256SUMS
$TOP/SAMPLES.md
$TOP/THIRD-PARTY-NOTICES.md
$TOP/dreamblast-player
$TOP/es_systems.xml
$TOP/samples
$TOP/samples/testcard-frame.bin
$TOP/samples/testcard.bin
EOF

sh "$SCRIPT_DIR/deterministic-archive.sh" \
  --stage "$STAGE" \
  --top "$TOP" \
  --output "$OUTPUT/$ARTIFACT" \
  --members-file "$MEMBERS" \
  --executable "$TOP/dreamblast-player"

rm -rf -- "$STAGE" "$MEMBERS"
echo "PASS: deterministic player bundle $OUTPUT/$ARTIFACT"
