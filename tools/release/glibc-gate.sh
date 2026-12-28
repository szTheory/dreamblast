#!/bin/sh
# Release gate for a built player, disc command or core.
#
# Enforces the GLIBC_2.35 floor from readelf --version-info, the DT_NEEDED
# dependency allowlist, the absence of RPATH/RUNPATH, a stripped player and the
# absence of private build paths or credential patterns. Every failure exits
# nonzero: this is a release gate, not a warning.
set -eu

MAX=2.35
BINARY=

usage() {
  cat >&2 <<'EOF'
usage: glibc-gate.sh [--max VERSION] BINARY
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --max) MAX=$2; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    -*) echo "glibc-gate: unknown option: $1" >&2; usage; exit 2 ;;
    *)
      [ -z "$BINARY" ] || { echo "glibc-gate: one binary at a time" >&2; usage; exit 2; }
      BINARY=$1
      shift
      ;;
  esac
done

[ -n "$BINARY" ] || { usage; exit 2; }
[ -f "$BINARY" ] || { echo "glibc-gate: no such binary: $BINARY" >&2; exit 1; }

# 1. glibc floor: the highest required symbol version must not exceed the limit.
MAX_SYMBOL=$(readelf --version-info "$BINARY" | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1)
[ -n "$MAX_SYMBOL" ] || {
  echo "glibc-gate: no GLIBC version symbols found in $BINARY" >&2
  exit 1
}
LIMIT="GLIBC_$MAX"
HIGHEST=$(printf '%s\n%s\n' "$LIMIT" "$MAX_SYMBOL" | sort -V | tail -1)
[ "$HIGHEST" = "$LIMIT" ] || {
  echo "glibc-gate: $BINARY requires $MAX_SYMBOL, above the $LIMIT floor" >&2
  exit 1
}
printf 'max_glibc_symbol = %s\n' "$MAX_SYMBOL"

# 2. DT_NEEDED allowlist. The core and the disc command must need exactly libc;
# the player may need the system SDL2 SONAME, libc, and libm only when the link actually uses math.
NEEDED=$(readelf -d "$BINARY" \
  | sed -n 's/.*(NEEDED).*Shared library: \[\(.*\)\]/\1/p' | sort -u)
[ -n "$NEEDED" ] || {
  echo "glibc-gate: no DT_NEEDED entries found in $BINARY" >&2
  exit 1
}
case "$(basename -- "$BINARY")" in
  *.so)
    [ "$NEEDED" = "libc.so.6" ] || {
      echo "glibc-gate: core needs [$NEEDED], expected exactly libc.so.6" >&2
      exit 1
    }
    ;;
  dreamblast-disc-boot)
    [ "$NEEDED" = "libc.so.6" ] || {
      echo "glibc-gate: disc command needs [$NEEDED], expected exactly libc.so.6" >&2
      exit 1
    }
    ;;
  *)
    UNEXPECTED=$(printf '%s\n' "$NEEDED" \
      | grep -v -x -e 'libSDL2-2.0.so.0' -e 'libc.so.6' -e 'libm.so.6' || true)
    [ -z "$UNEXPECTED" ] || {
      echo "glibc-gate: player needs unexpected libraries: $UNEXPECTED" >&2
      exit 1
    }
    printf '%s\n' "$NEEDED" | grep -qx 'libSDL2-2.0.so.0' || {
      echo "glibc-gate: player does not link libSDL2-2.0.so.0" >&2
      exit 1
    }
    ;;
esac
printf 'dt_needed = %s\n' "$(printf '%s' "$NEEDED" | tr '\n' ' ' | sed 's/ $//')"

# 3. No RPATH or RUNPATH: every dependency is a system library.
if readelf -d "$BINARY" | grep -Eq '\((RPATH|RUNPATH)\)'; then
  echo "glibc-gate: $BINARY carries an RPATH or RUNPATH" >&2
  exit 1
fi

# 4. Executables must be stripped; the core's exported API stays as built.
case "$(basename -- "$BINARY")" in
  *.so) ;;
  *)
    file "$BINARY" | grep -qE '(^|, )stripped$' || {
      echo "glibc-gate: executable is not stripped" >&2
      exit 1
    }
    if readelf -S "$BINARY" | grep -Eq '\.symtab|\.debug_'; then
      echo "glibc-gate: executable still has .symtab or .debug_* sections" >&2
      exit 1
    fi
    ;;
esac

# 5. No private build paths or credential patterns in the shipped binary.
if strings "$BINARY" \
    | grep -F -q -e '/'"Users/" -e '/'"home/" -e '.plan'"ning" \
      -e 'ghp_' -e 'sk-' -e 'AKIA' -e 'BEGIN PRIVATE KEY'; then
  echo "glibc-gate: $BINARY contains a private path or credential pattern" >&2
  exit 1
fi

echo "PASS: glibc-gate $BINARY"
