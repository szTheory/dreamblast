#!/bin/sh
# Build a deterministic tar.gz from an explicit staging directory.
#
# The archive is reproducible for the same staged bytes: fixed member modes,
# GNU tar with sorted names, a fixed mtime, numeric root ownership and no ACL,
# xattr or SELinux records, then gzip with no name and no timestamp. The caller
# supplies the exact expected member set; the script fails when the archive
# member set differs from it or when any member path is absolute or
# parent-relative.
#
# With --top the archive contains that single directory (recursively). Without
# --top the archive contains the top-level components of the expected members,
# so a library stage keeps lib/, include/ and lib/cmake at the archive root.
set -eu

MTIME='UTC 2026-01-01'

STAGE=
TOP=
OUTPUT=
MEMBERS_FILE=
EXECUTABLES=

usage() {
  cat >&2 <<'EOF'
usage: deterministic-archive.sh --stage DIR --output PATH --members-file FILE
                                [--top DIRNAME] [--executable RELPATH]...
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --stage) STAGE=$2; shift 2 ;;
    --top) TOP=$2; shift 2 ;;
    --output) OUTPUT=$2; shift 2 ;;
    --members-file) MEMBERS_FILE=$2; shift 2 ;;
    --executable) EXECUTABLES="$EXECUTABLES $2"; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "deterministic-archive: unknown argument: $1" >&2; usage; exit 2 ;;
  esac
done

[ -n "$STAGE" ] || { echo "deterministic-archive: --stage is required" >&2; exit 2; }
[ -n "$OUTPUT" ] || { echo "deterministic-archive: --output is required" >&2; exit 2; }
[ -n "$MEMBERS_FILE" ] || { echo "deterministic-archive: --members-file is required" >&2; exit 2; }
[ -d "$STAGE" ] || { echo "deterministic-archive: no such stage: $STAGE" >&2; exit 1; }
[ -f "$MEMBERS_FILE" ] || { echo "deterministic-archive: no such members file: $MEMBERS_FILE" >&2; exit 1; }

unsafe_member() {
  case "$1" in
    /*|..|../*|*/..|*/../*)
      echo "deterministic-archive: unsafe member path: $1" >&2
      exit 1
      ;;
  esac
}

# Validate every expected member path before touching the filesystem.
while IFS= read -r member || [ -n "$member" ]; do
  [ -n "$member" ] || continue
  unsafe_member "$member"
done < "$MEMBERS_FILE"

# Reject anything that is not a regular file or directory. A symlink, fifo,
# socket or device node would be archived as-is; a link can point outside the
# extraction root and a special file has no deterministic content.
BAD_MEMBERS=$(find "$STAGE" ! \( -type f -o -type d \) -print)
if [ -n "$BAD_MEMBERS" ]; then
  echo "deterministic-archive: non-regular member in the stage:" >&2
  printf '%s\n' "$BAD_MEMBERS" >&2
  exit 1
fi

# Normalize member modes so the archive does not inherit the build
# environment's umask. Directories are 0755, files are 0644 and the explicitly
# named executables are 0755.
find "$STAGE" -type d -exec chmod 0755 {} +
find "$STAGE" -type f -exec chmod 0644 {} +
for exe in $EXECUTABLES; do
  unsafe_member "$exe"
  [ -f "$STAGE/$exe" ] || {
    echo "deterministic-archive: no such executable: $exe" >&2
    exit 1
  }
  chmod 0755 "$STAGE/$exe"
done

if [ -n "$TOP" ]; then
  unsafe_member "$TOP"
  [ -d "$STAGE/$TOP" ] || {
    echo "deterministic-archive: no such top-level directory: $TOP" >&2
    exit 1
  }
  TAR_INPUTS=$TOP
else
  # Archive the top-level components of the expected members. The recursive
  # walk then captures exactly the staged tree under each component.
  TAR_INPUTS=$(sed 's#/.*##' "$MEMBERS_FILE" | LC_ALL=C sort -u | tr '\n' ' ')
  [ -n "$TAR_INPUTS" ] || {
    echo "deterministic-archive: the members file is empty" >&2
    exit 1
  }
fi

OUTPUT_DIR=$(dirname -- "$OUTPUT")
mkdir -p -- "$OUTPUT_DIR"
BASE=$(basename -- "$OUTPUT")
TAR_TMP="$OUTPUT_DIR/.$BASE.tar.tmp"
GZ_TMP="$OUTPUT_DIR/.$BASE.gz.tmp"
trap 'rm -f -- "$TAR_TMP" "$GZ_TMP"' EXIT HUP INT TERM

(
  cd -- "$STAGE"
  # shellcheck disable=SC2086
  tar --format=gnu --sort=name --mtime="$MTIME" \
      --owner=0 --group=0 --numeric-owner \
      --no-acls --no-xattrs --no-selinux \
      -cf "$TAR_TMP" $TAR_INPUTS
)
gzip -n -9 -c "$TAR_TMP" > "$GZ_TMP"
mv -f -- "$GZ_TMP" "$OUTPUT"
rm -f -- "$TAR_TMP"
trap - EXIT HUP INT TERM

EXPECTED=$(sed 's#/*$##' "$MEMBERS_FILE" | LC_ALL=C sort)
ACTUAL=$(tar -tzf "$OUTPUT" | sed 's#/*$##' | LC_ALL=C sort)
if [ "$ACTUAL" != "$EXPECTED" ]; then
  echo "deterministic-archive: archive member set differs" >&2
  echo "--- expected ---" >&2
  printf '%s\n' "$EXPECTED" >&2
  echo "--- actual ---" >&2
  printf '%s\n' "$ACTUAL" >&2
  exit 1
fi

while IFS= read -r member || [ -n "$member" ]; do
  [ -n "$member" ] || continue
  unsafe_member "$member"
done <<EOF
$ACTUAL
EOF

echo "PASS: deterministic archive $OUTPUT"
printf '%s\n' "$ACTUAL"
