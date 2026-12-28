#!/bin/sh
# Configure and build the Linux x86_64 direct-load player and libretro core in
# the pinned release container, prove the headless frame self-test, strip the
# player, stage the core, run the release gate on both shipped binaries and
# write deterministic BUILD-INFO provenance.
#
# Run this inside tools/release/container.sh: it needs the container's
# source-built SDL2 2.30.11 under /usr/local. The configure step pins the
# baseline x86-64 ISA, keeps build paths out of the binary, skips RPATH and
# forces deterministic static archives.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
. "$SCRIPT_DIR/version.sh"
DB_API=$(sed -n 's/^#define DB_API_REVISION UINT32_C(\([0-9][0-9]*\))$/\1/p' \
  "$REPO_ROOT/include/dreamblast/dreamblast.h")
[ -n "$DB_API" ] || { echo "build-player: DB_API_REVISION not found" >&2; exit 1; }

BUILD_DIR=build-release
TARGET=all

BUILD_TESTING=OFF
TEST_REGEX=
JUNIT=

usage() {
  cat >&2 <<'EOF'
usage: build-player.sh [--build-dir DIR] [--target player|core|all]
                       [--tests] [--test-regex PATTERN] [--junit PATH]
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --build-dir) BUILD_DIR=$2; shift 2 ;;
    --target) TARGET=$2; shift 2 ;;
    --tests) BUILD_TESTING=ON; shift ;;
    --test-regex) TEST_REGEX=$2; shift 2 ;;
    --junit) JUNIT=$2; shift 2 ;;
    --help|-h) usage; exit 0 ;;
    *) echo "build-player: unknown argument: $1" >&2; usage; exit 2 ;;
  esac
done

case "$TARGET" in
  player|core|all) ;;
  *) echo "build-player: --target must be player, core or all" >&2; exit 2 ;;
esac

cd "$REPO_ROOT"

# CMAKE_C_ARCHIVE_CREATE overrides the archive rule wholesale, so it must name
# the archive and the objects explicitly; the D modifier asks GNU ar for
# deterministic archives so the static libraries are reproducible.
cmake -S . -B "$BUILD_DIR" \
  -DBUILD_TESTING=$BUILD_TESTING \
  -DDREAMBLAST_TIER=portable \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SKIP_RPATH=ON \
  -DDREAMBLAST_PLAYER=ON \
  -DDREAMBLAST_LIBRETRO=ON \
  -DCMAKE_C_ARCHIVE_CREATE="ar qcD <TARGET> <OBJECTS>" \
  -DCMAKE_C_FLAGS="-ffile-prefix-map=$PWD=." \
  -DCMAKE_EXE_LINKER_FLAGS="-Wl,-z,relro,-z,now"

PLAYER="$BUILD_DIR/tools/linux/dreamblast-player"
CORE="$BUILD_DIR/libretro/dreamblast_libretro.so"
DISC_ARCHIVE="$BUILD_DIR/libdreamblast_disc.a"
DISC_BOOT="$BUILD_DIR/dreamblast-disc-boot"

# One configure/build serves the release assets, the installed library and, with
# --tests, the portable suites. The default `all` target produces the test and
# benchmark executables plus everything installed; the explicit player/core
# targets keep the asset-only path small. The container build is gcc/Release, so
# it uses the measured --parallel 4 level.
if [ "$BUILD_TESTING" = ON ]; then
  cmake --build "$BUILD_DIR" --parallel 4
else
  case "$TARGET" in
    player) cmake --build "$BUILD_DIR" --target dreamblast-player --parallel 4 ;;
    core) cmake --build "$BUILD_DIR" --target dreamblast_libretro --parallel 4 ;;
    all) cmake --build "$BUILD_DIR" --target dreamblast-player dreamblast_libretro \
      dreamblast_elf dreamblast_disc dreamblast-disc-boot --parallel 4 ;;
  esac
fi

if [ "$BUILD_TESTING" = ON ]; then
  # Assert the test, benchmark and installable-archive targets before CTest so a
  # missing target fails here instead of surfacing later as a "not found" suite.
  for required in \
    "$BUILD_DIR/dreamblast-headless" \
    "$BUILD_DIR/db-api-contract" \
    "$BUILD_DIR/db-pvr-testcard" \
    "$BUILD_DIR/dreamblast-benchmark" \
    "$BUILD_DIR/libdreamblast_core.a" \
    "$BUILD_DIR/libdreamblast_elf.a" \
    "$DISC_ARCHIVE" \
    "$DISC_BOOT"; do
    [ -f "$required" ] || {
      echo "build-player: required target not built: $required" >&2
      exit 1
    }
  done
fi

if [ "$TARGET" = player ] || [ "$TARGET" = all ]; then
  [ -f "$PLAYER" ] || {
    echo "build-player: player target not produced: $PLAYER" >&2
    exit 1
  }
fi
if [ "$TARGET" = core ] || [ "$TARGET" = all ]; then
  [ -f "$CORE" ] || {
    echo "build-player: core target not produced: $CORE" >&2
    exit 1
  }
fi

if [ "$BUILD_TESTING" = ON ]; then
  # One CTest invocation from the build directory that also installs the library
  # and stages the player. Test temporaries live beside the build tree so they
  # share the bind mount's filesystem. The default exclusion keeps vector_contract
  # in the local canonical check, where the retained v0.5 corpus exists.
  mkdir -p -- "$BUILD_DIR/tmp"
  # A translated (emulated) x86-64 host runs each emulated process several times
  # slower than native, so four concurrent suites contend and miss their bounds,
  # and a shared bind mount does not carry the file locks and script execs two
  # suites rely on. The three knobs let that host run the same inventory serially,
  # with a larger default timeout and a container-local temp directory; each
  # defaults to the measured native recipe, so CI is unchanged.
  if [ -n "${DREAMBLAST_CTEST_TMPDIR:-}" ]; then
    CTEST_TMP=$DREAMBLAST_CTEST_TMPDIR
  else
    CTEST_TMP=$(CDPATH= cd -- "$BUILD_DIR/tmp" && pwd)
  fi
  set -- ctest --test-dir "$BUILD_DIR" -C Release --output-on-failure \
    --no-tests=error --parallel "${DREAMBLAST_CTEST_PARALLEL:-4}"
  [ -n "${DREAMBLAST_CTEST_TIMEOUT:-}" ] && set -- "$@" --timeout "$DREAMBLAST_CTEST_TIMEOUT"
  [ -n "$JUNIT" ] && set -- "$@" --output-junit "$JUNIT"
  if [ -n "$TEST_REGEX" ]; then
    set -- "$@" -R "$TEST_REGEX"
  else
    set -- "$@" -E '^vector_contract$'
  fi
  TMPDIR="$CTEST_TMP" "$@"
fi

if [ "$TARGET" = player ] || [ "$TARGET" = all ]; then
  # The 284-byte test card and the independent 153,600-byte expected frame are
  # generated from the committed source and frozen spec, never shipped as a
  # binary here.
  CARD="$BUILD_DIR/testcard.bin"
  ORACLE="$BUILD_DIR/testcard-frame.bin"
  REPORT="$BUILD_DIR/selftest-report.json"
  python3 -I tools/encode_pvr_test_card.py --source tests/test_pvr_test_card.c \
    --case case_pvr_test_card_words --output "$CARD"
  python3 -I tools/test_card_oracle.py \
    --spec tests/fixtures/sh4/test_card_pattern.json --output "$ORACLE"

  rm -f -- "$REPORT"
  "$PLAYER" --self-test --image "$CARD" --oracle "$ORACLE" --report "$REPORT"
  grep -q '"status":"passed"' "$REPORT" || {
    echo "build-player: self-test report status is not passed" >&2
    exit 1
  }
  grep -q '"oracle_match":true' "$REPORT" || {
    echo "build-player: self-test report oracle_match is not true" >&2
    exit 1
  }
  VERSION_OUT=$("$PLAYER" --version)
  [ "$VERSION_OUT" = "dreamblast-player $DB_VERSION api $DB_API" ] || {
    echo "build-player: unexpected --version output: $VERSION_OUT" >&2
    exit 1
  }
  printf 'PASS: %s\n' "$VERSION_OUT"
fi

# Stage the release binaries: the player is stripped, the core is copied as
# built, and the gate inspects both.
STRIPPED_DIR="$BUILD_DIR/stripped"
mkdir -p -- "$STRIPPED_DIR"
STRIPPED_PLAYER="$STRIPPED_DIR/dreamblast-player"
STRIPPED_CORE="$STRIPPED_DIR/dreamblast_libretro.so"
if [ "$TARGET" = player ] || [ "$TARGET" = all ]; then
  strip --strip-unneeded -o "$STRIPPED_PLAYER" "$PLAYER"
  sh "$SCRIPT_DIR/glibc-gate.sh" "$STRIPPED_PLAYER"
fi
if [ "$TARGET" = core ] || [ "$TARGET" = all ]; then
  cp -- "$CORE" "$STRIPPED_CORE"
  sh "$SCRIPT_DIR/glibc-gate.sh" "$STRIPPED_CORE"
fi

# The documented deviation: Ubuntu 22.04's SDL2 2.0.20 is below the player's
# 2.0.22 minimum, so the container builds SDL2 2.30.11 from source for headers
# and linking. The tarball bundles nothing; the runtime resolves the system
# libSDL2-2.0.so.0 SONAME.
SDL_BUILD=$(sdl2-config --version)
[ "$SDL_BUILD" = "2.30.11" ] || {
  echo "build-player: sdl2-config reports $SDL_BUILD, expected 2.30.11" >&2
  exit 1
}

if [ "$TARGET" = player ] || [ "$TARGET" = all ]; then
  sh "$SCRIPT_DIR/build-info.sh" --kind player \
    --build-dir "$BUILD_DIR" \
    --artifact "dreamblast-player-$DB_TAG-linux-x86_64.tar.gz" \
    --output "$BUILD_DIR/BUILD-INFO-player.txt" \
    --binary "$STRIPPED_PLAYER" \
    --base-image-id "${DREAMBLAST_BASE_IMAGE_ID:-}"
fi
if [ "$TARGET" = core ] || [ "$TARGET" = all ]; then
  sh "$SCRIPT_DIR/build-info.sh" --kind core \
    --build-dir "$BUILD_DIR" \
    --artifact "dreamblast-libretro-$DB_TAG-prerelease-linux-x86_64.tar.gz" \
    --output "$BUILD_DIR/BUILD-INFO-core.txt" \
    --binary "$STRIPPED_CORE" \
    --base-image-id "${DREAMBLAST_BASE_IMAGE_ID:-}"
  printf 'PASS: core %s\n' "$CORE"
fi
