# Sourced by the release scripts; the caller sets REPO_ROOT first.
#
# DB_VERSION is the project VERSION written in CMakeLists.txt and DB_TAG is the
# release tag for it: 1.2.0 is v1.2, 1.2.3 is v1.2.3. This is the same rule as
# release_tag in tools/verification.py.

DB_VERSION=$(sed -n 's/^project(Dreamblast[[:space:]][[:space:]]*VERSION[[:space:]][[:space:]]*\([0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*\)[[:space:])].*/\1/p' \
  "$REPO_ROOT/CMakeLists.txt")
case "$DB_VERSION" in
  ''|*[!0-9.]*)
    # Empty when the line is absent; a newline when it is written twice.
    echo "release: CMakeLists.txt must state the Dreamblast project VERSION exactly once" >&2
    exit 1
    ;;
esac
DB_TAG=v${DB_VERSION%.0}

# Refuse a staged document that still holds a placeholder.
db_filled() {
  if grep -Eq '@[A-Z_]+@' "$1"; then
    echo "release: unfilled placeholder in ${1##*/}" >&2
    return 1
  fi
}

# Copy a document to its staged place with @TAG@ and @VERSION@ filled in.
db_fill() {
  sed -e "s/@TAG@/$DB_TAG/g" -e "s/@VERSION@/$DB_VERSION/g" "$1" > "$2" || return 1
  db_filled "$2"
}
