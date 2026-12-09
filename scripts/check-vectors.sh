#!/bin/sh
# One local command for both vector lanes: fetch what is missing, verify the pinned files, judge them.
# DREAMBLAST_BUILD_DIR names the build directory that holds db-vector-judge (default: build).
# The integer lane takes the arguments of this script (judge semantics are unchanged); the float lane runs
# in closure mode on the same corpus. A float fetch runs only when a float file is missing.
set -eu
root="$(cd "$(dirname "$0")/.." && pwd)"
build="${DREAMBLAST_BUILD_DIR:-build}"
case "$build" in
  /*) ;;
  *) build="$root/$build" ;;
esac
python3 -I "$root/tools/vectors.py" fetch
python3 -I "$root/tools/vectors.py" verify
# Float files are fetched only when one is genuinely missing, and the download is checked against the tracked
# manifest: the repair writes its own manifest to a scratch file and never rewrites the tracked one. Any other
# verify failure (an altered or truncated file, an edited manifest) is shown and stops the script.
if ! float_out="$(python3 -I "$root/tools/vectors.py" verify --lane float 2>&1)"; then
  case "$float_out" in
    *missing_file:*|*missing_corpus:*)
      echo "float corpus incomplete; fetching: $float_out" >&2
      scratch="$(mktemp -d)"
      trap 'rm -f "$scratch/float-manifest.json"; rmdir "$scratch"' EXIT
      python3 -I "$root/tools/vectors.py" fetch --bootstrap --lane float --manifest "$scratch/float-manifest.json"
      ;;
    *)
      echo "$float_out" >&2
      exit 1
      ;;
  esac
  python3 -I "$root/tools/vectors.py" verify --lane float
fi
python3 -I "$root/tools/vectors.py" judge --lane float --closure --harness "$build/db-vector-judge"
python3 -I "$root/tools/vectors.py" judge --harness "$build/db-vector-judge" "$@"
