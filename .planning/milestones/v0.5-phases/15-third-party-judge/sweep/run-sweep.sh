#!/bin/sh
# Equivalence sweep: the pre-split Core against the current Core, plus a negative control (the current Core
# with the AND row mask widened). Run from anywhere inside the repository; outputs go to build-p15-sweep/.
# Fails unless old equals new and the control differs.
set -eu
ROOT=$(git rev-parse --show-toplevel)
cd "$ROOT"
OLD_COMMIT=0bb7d0fe575b2801dbd3aaa95f6b61ce05368ff0
SWEEP=.planning/phases/15-third-party-judge/sweep/db_sweep.c
W=build-p15-sweep
CC=${CC:-cc}
FLAGS="-std=c17 -O2 -Wall -Wextra"
mkdir -p "$W/old" "$W/hdr" "$W/mut/src"
printf '#define DB_COMPILED_BUILD_ID "sweep"\n' > "$W/hdr/dreamblast_build.h"
git archive "$OLD_COMMIT" src include | tar -x -C "$W/old"
cp src/*.c src/*.h "$W/mut/src/"
python3 -I - "$W/mut/src/db_cpu.c" <<'PY'
import sys
path = sys.argv[1]
text = open(path, encoding='utf-8').read()
row = '{UINT16_C(0xff00), UINT16_C(0xc900), DB_ROW_SCENE, 0U, DB_OP_AND_IMM},'
assert text.count(row) == 1, 'control row not found exactly once'
open(path, 'w', encoding='utf-8').write(text.replace(row, row.replace('0xff00', '0xfd00'), 1))
PY
# shellcheck disable=SC2086
$CC $FLAGS -I"$W/old/src" -I"$W/old/include" -I"$W/hdr" "$SWEEP" "$W/old/src/dreamblast.c" -o "$W/sweep-old"
# shellcheck disable=SC2086
$CC $FLAGS -Isrc -Iinclude -I"$W/hdr" "$SWEEP" src/*.c -o "$W/sweep-new"
# shellcheck disable=SC2086
$CC $FLAGS -I"$W/mut/src" -Iinclude -I"$W/hdr" "$SWEEP" "$W/mut/src/db_cpu.c" "$W/mut/src/dreamblast.c" -o "$W/sweep-mut"
"$W/sweep-old" > "$W/old.txt" &
P1=$!
"$W/sweep-new" > "$W/new.txt" &
P2=$!
"$W/sweep-mut" > "$W/mutant.txt" &
P3=$!
wait "$P1"
wait "$P2"
wait "$P3"
test -s "$W/old.txt"
cmp "$W/old.txt" "$W/new.txt"
test -s "$W/mutant.txt"
if cmp -s "$W/new.txt" "$W/mutant.txt"; then
    echo "FAIL: the widened-row control produced no difference" >&2
    exit 1
fi
echo "old lines: $(wc -l < "$W/old.txt")"
echo "new differing lines: $(diff "$W/old.txt" "$W/new.txt" | grep -c '^<' || true)"
echo "mutant differing lines: $(diff "$W/new.txt" "$W/mutant.txt" | grep -c '^<' || true)"
tail -n 1 "$W/new.txt"
echo "PASS: sweep old equals new and the control differs"
