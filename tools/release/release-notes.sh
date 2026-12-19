#!/bin/sh
# Combine the human-reviewed release notes with the exact release-level
# checksums.
#
# The reviewed notes carry the product scope; the checksums are generated from
# the uploaded SHA256SUMS, never typed by hand. The script refuses notes that
# omit any required scope token so a shortened or edited body cannot drop an
# honest limitation. It never re-tars or edits an asset.
set -eu

NOTES=
SUMS=
OUTPUT=

usage() {
  cat >&2 <<'EOF'
usage: release-notes.sh --notes FILE --sums FILE --output FILE
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --notes) NOTES=$2; shift 2 ;;
    --sums) SUMS=$2; shift 2 ;;
    --output) OUTPUT=$2; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "release-notes: unknown argument: $1" >&2; usage; exit 2 ;;
  esac
done

[ -n "$NOTES" ] || { echo "release-notes: --notes is required" >&2; exit 2; }
[ -n "$SUMS" ] || { echo "release-notes: --sums is required" >&2; exit 2; }
[ -n "$OUTPUT" ] || { echo "release-notes: --output is required" >&2; exit 2; }

[ -f "$NOTES" ] || { echo "release-notes: missing reviewed notes: $NOTES" >&2; exit 1; }
[ -f "$SUMS" ] || { echo "release-notes: missing checksums: $SUMS" >&2; exit 1; }

# Every reviewed body must keep the honest direct-load scope. Fail on the first
# missing token and name it; do not emit partial notes.
for token in \
  'direct-load' \
  'not a Dreamcast console frontend' \
  'BIOS' \
  'disc' \
  'GD-ROM' \
  'KOS' \
  'PVR' \
  'Apache-2.0' \
  'Copyright 2026 Dreamblast contributors' \
  'SHA256SUMS' \
  'unqualified' \
  'Retail games do not boot' \
  'Gaming Mode' \
  'not observed'; do
  grep -qF -- "$token" "$NOTES" || {
    echo "release-notes: reviewed notes are missing required scope token: $token" >&2
    exit 1
  }
done

OUTDIR=$(dirname -- "$OUTPUT")
[ -d "$OUTDIR" ] || mkdir -p -- "$OUTDIR"
TMP="$OUTPUT.tmp.$$"
trap 'rm -f -- "$TMP"' EXIT HUP INT TERM

{
  cat -- "$NOTES"
  printf '\n## Checksums\n\n'
  printf 'The following are the exact SHA-256 digests of the uploaded release assets. Verify with `sha256sum -c SHA256SUMS`.\n\n'
  printf '```\n'
  LC_ALL=C sort -k2 -- "$SUMS"
  printf '```\n'
} > "$TMP"

mv -- "$TMP" "$OUTPUT"
trap - EXIT HUP INT TERM
echo "PASS: release notes with checksums at $OUTPUT"
