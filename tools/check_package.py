#!/usr/bin/env python3
"""Three-state package evidence lane for the release assets of the project version.

The lane is a sibling of the canonical suite: it is not registered as a test and
adds no suite to the required inventory. It has exactly three states -- passed,
failed and unavailable -- and only ``passed`` exits 0. A non-Linux or non-x86_64
host reports ``unavailable`` with a reason and exits 77; unavailable is never a
pass. The invariants stage stays host-agnostic.

Stages:

``package``
    Runs ``tools/release/build-release.sh`` twice into two clean output
    directories with two separate build directories, compares the three tarballs
    and ``BOOT-SCOPE.md`` byte-for-byte, checks the exact member sets, relative
    paths and modes, verifies the release-level and bundle ``SHA256SUMS``,
    proves a player-only download passes ``sha256sum --ignore-missing -c
    SHA256SUMS``, runs
    the glibc gate on the extracted player and core, asserts the stripped player
    and the sample digests, boots a generated disc with the command extracted
    from the library tarball and with a consumer built against that prefix,
    scans every member for private paths and credentials,
    writes the pending Deck observation from the artifact rows and copies the
    verified artifacts to ``$BUILD_DIR/package/`` or to ``--artifacts`` when
    supplied. With ``--tests`` the recipe configures ``BUILD_TESTING=ON``,
    builds the portable suites and the installable archives from the same build
    directory and writes one JUnit report per build; ``--test-regex`` bounds the
    suite selection for a local run.

``esde``
    Parses both ES-DE custom-system files, asserts the exact systems, fullnames,
    paths, ``.bin .BIN`` extensions and commands with no ``<platform>`` and no
    disc extensions, extracts the player tarball, runs the shipped sample
    self-test and asserts ``status`` passed and ``oracle_match`` true.

``rights``
    Asserts the license, README, notices, SAMPLES and manifest rights records,
    runs the provenance suite for its exact PASS and rights-control lines, audits
    the stripped player's dynamic symbol table for shell, exec, dynamic-loader
    and network imports, scans for absolute host paths and runs the documented
    refusal smoke.

``observation``
    Reads the record the package stage generated, asserts pending status, the
    exact player and libretro artifact names, hashes, sizes and commands, the
    expected visual observations, and recomputes the artifact hashes.

``invariants``
    Proves the suite inventory in tests/required-suites.json partitions its
    required list, the API revision comes from the public header and the
    core/loader line bounds hold.

Standard library only. Writes stay inside the chosen build directory.
"""

from __future__ import annotations

import argparse
import fnmatch
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import platform
import re
import runpy
import secrets
import shutil
import sys
import tempfile
import time
import uuid
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent.parent
BUILD_RELEASE = ROOT / "tools/release/build-release.sh"
GLIBC_GATE = ROOT / "tools/release/glibc-gate.sh"
STAGE_ORDER = ("package", "esde", "rights", "observation", "invariants")
REPORT_LIMIT = 65536
GLIBC_MAX = (2, 35)
CORE_LINE_STOP = 3500
LOADER_LINE_TOTAL = 333
LOADER_LINE_STOP = 350
PLAYER_COMMAND = "~/Applications/dreamblast-player --image %ROM% --fullscreen"
LIBRETRO_COMMAND = "%EMULATOR_RETROARCH% -L %CORE_RETROARCH%/dreamblast_libretro.so %ROM%"

MANIFEST = ROOT / "tests/fixtures/sh4/pvr_test_card.json"
LICENSE = ROOT / "LICENSE"
README = ROOT / "README.md"
BOOT_SCOPE = ROOT / "docs/player/BOOT-SCOPE.md"
RUNBOOK = ROOT / "docs/player/RUNBOOK.md"
SAMPLES = ROOT / "docs/player/SAMPLES.md"
PLAYER_NOTICES = ROOT / "tools/release/THIRD-PARTY-NOTICES.md"
LIBRETRO_NOTICES = ROOT / "tools/libretro/THIRD-PARTY-NOTICES.md"
STANDALONE_XML = ROOT / "tools/release/es_systems.xml"
LIBRETRO_XML = ROOT / "tools/libretro/es_systems.xml"
LIBRETRO_DISC_XML = ROOT / "tools/libretro/es_systems_disc.xml"
LIBRETRO_INFO = ROOT / "tools/libretro/dreamblast_libretro.info"

LIBRETRO_MEMBERS = frozenset((
    "BUILD-INFO.txt",
    "LICENSE",
    "RUNBOOK.md",
    "SHA256SUMS",
    "THIRD-PARTY-NOTICES.md",
    "dreamblast_libretro.info",
    "dreamblast_libretro.so",
    "es_systems.xml",
    "es_systems_disc.xml",
    "test-motion.bin",
))
LIBRARY_COMPONENTS = frozenset(("bin", "lib", "include", "LICENSE", "BUILD-INFO.txt"))
DISC_COMMAND = "bin/dreamblast-disc-boot"
LIBRARY_REQUIRED = (
    "lib/libdreamblast_core.a",
    "lib/libdreamblast_elf.a",
    "lib/libdreamblast_disc.a",
    "include/dreamblast/dreamblast.h",
    "include/dreamblast/dreamblast_elf.h",
    "include/dreamblast/dreamblast_disc.h",
    DISC_COMMAND,
)
BOOT_SCOPE_PHRASES = (
    "does not boot Dreamcast software",
    "not a Dreamcast console frontend",
    "elf_profile_unsupported",
    "GD-ROM",
    "KOS",
    "PVR",
    "retail",
    "not a sandbox",
    "Retail games do not boot",
)
RUNBOOK_PHRASES = (
    "not a sandbox",
    "no shell, network or write operation",
)
FORBIDDEN_SYMBOLS = frozenset((
    "system", "popen", "pclose", "fork", "vfork", "posix_spawn", "posix_spawnp",
    "wordexp", "dlopen", "dlmopen", "SDL_LoadObject", "SDL_OpenURL",
    "socket", "socketpair", "connect", "bind", "listen", "accept",
    "send", "recv", "sendto", "recvfrom", "sendmsg", "recvmsg",
    "getaddrinfo", "getnameinfo", "gethostbyname", "gethostbyaddr",
))
CREDENTIAL_PATTERNS = (
    re.compile(r"(?<![A-Za-z0-9])ghp_[A-Za-z0-9]{20,}"),
    re.compile(r"(?<![A-Za-z0-9])AKIA[0-9A-Z]{16}"),
    re.compile(r"(?<![A-Za-z0-9])sk-[A-Za-z0-9]{16,}"),
    re.compile(r"BEGIN PRIVATE KEY"),
)
PRIVATE_PATH = re.compile("/" + "(?:Users|home)" + r"/[^\s\"']*")
TOKEN_LINE = re.compile(r"^dreamblast-player: ([a-z][a-z0-9_]*)(?: offset=0x[0-9a-f]+)?$",
                        re.MULTILINE)
OBSERVATION_LINE = re.compile(r"^([a-z0-9_]+):[ \t]*(\S.*?)[ \t]*$", re.MULTILINE)
LIMITATIONS = (
    "The package lane qualifies only on Linux x86_64; a non-Linux host is not a qualification target.",
    "A container or hosted Linux pass is a smoke lane, not a physical Deck observation.",
    "The prerelease bundle covers direct-load scene images and synthetic-disc boot to a host status frame: no guest video, no retail game and no audio claim.",
    "The pending Deck observation stays pending until the owner runs it at the exact artifact hash.",
)


class DriverError(RuntimeError):
    def __init__(self, category: str, message: str):
        super().__init__(message)
        self.category = category


def _load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise DriverError("HARNESS_ERROR", "could not load the shared artifact helpers")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


common = _load_module("package_lane_compiled_artifact", ROOT / "tools/compiled_artifact.py")
verification = runpy.run_path(str(ROOT / "tools/verification.py"))
API_REVISION = verification["header_api_revision"]()
VERSION = verification["project_version"](ROOT)
TAG = verification["release_tag"](ROOT)
PLAYER_TOP = f"dreamblast-player-{TAG}-linux-x86_64"
PLAYER_ARTIFACT = PLAYER_TOP + ".tar.gz"
LIBRETRO_ARTIFACT = f"dreamblast-libretro-{TAG}-prerelease-linux-x86_64.tar.gz"
LIBRARY_ARTIFACT = f"dreamblast-{TAG}-linux-x86_64.tar.gz"
PACKAGE_FILES = (PLAYER_ARTIFACT, LIBRETRO_ARTIFACT, LIBRARY_ARTIFACT,
                 "BOOT-SCOPE.md", "SHA256SUMS")
PLAYER_MEMBERS = frozenset((
    PLAYER_TOP,
    PLAYER_TOP + "/BOOT-SCOPE.md",
    PLAYER_TOP + "/BUILD-INFO.txt",
    PLAYER_TOP + "/LICENSE",
    PLAYER_TOP + "/README.md",
    PLAYER_TOP + "/SHA256SUMS",
    PLAYER_TOP + "/SAMPLES.md",
    PLAYER_TOP + "/THIRD-PARTY-NOTICES.md",
    PLAYER_TOP + "/dreamblast-player",
    PLAYER_TOP + "/es_systems.xml",
    PLAYER_TOP + "/samples",
    PLAYER_TOP + "/samples/testcard-frame.bin",
    PLAYER_TOP + "/samples/testcard.bin",
))


def sanitize(value: object) -> str:
    text = str(value)
    text = text.replace(str(ROOT), "<workspace>")
    text = PRIVATE_PATH.sub("<path>", text)
    return text[:2000]


def require(condition, category: str, message: str) -> None:
    if not condition:
        raise DriverError(category, message)


def resolved_path(path: Path, message: str) -> Path:
    try:
        return path.resolve()
    except (OSError, RuntimeError) as error:
        raise DriverError("INVALID_METADATA", f"{message}: {sanitize(error)}") from error


def resolved_workspace(value: str) -> Path:
    supplied = Path(value)
    candidate = supplied if supplied.is_absolute() else ROOT / supplied
    if candidate.is_symlink():
        raise DriverError("INVALID_METADATA", "build directory containment")
    resolved = resolved_path(candidate, "build directory")
    if resolved.parent != ROOT or not candidate.name.startswith("build"):
        raise DriverError("INVALID_METADATA", "build directory containment")
    return resolved


def report_destination(value: str, build_dir: Path) -> Path:
    supplied = Path(value)
    candidate = supplied if supplied.is_absolute() else ROOT / supplied
    if candidate.is_symlink():
        raise DriverError("INVALID_METADATA", "report destination is a symbolic link")
    parent = resolved_path(candidate.parent, "report destination")
    if parent != build_dir and build_dir not in parent.parents:
        raise DriverError("INVALID_METADATA", "report destination containment")
    if candidate.exists() and candidate.is_dir():
        raise DriverError("INVALID_METADATA", "report destination is a directory")
    parent.mkdir(parents=True, exist_ok=True)
    return parent / candidate.name


def resolve_input(value: str, label: str) -> Path:
    supplied = Path(value)
    candidate = supplied if supplied.is_absolute() else ROOT / supplied
    if not candidate.is_file() or candidate.is_symlink():
        raise DriverError("INPUT", f"the supplied {label} is not a regular file")
    return candidate


def workspace_path(value, build_dir: Path, label: str) -> Path:
    supplied = Path(value)
    candidate = supplied if supplied.is_absolute() else ROOT / supplied
    if candidate.is_symlink():
        raise DriverError("INVALID_METADATA", f"the {label} path is a symbolic link")
    resolved = resolved_path(candidate, label)
    if resolved != build_dir and build_dir not in resolved.parents:
        raise DriverError("INVALID_METADATA", f"the {label} path is outside the build directory")
    return resolved


def resolved_targets(options, build_dir: Path) -> tuple:
    """Resolve the artifacts directory and observation path inside the build directory."""
    artifacts_dir = workspace_path(options.artifacts, build_dir, "artifacts") \
        if options.artifacts else build_dir / "package"
    observation = workspace_path(options.observation, build_dir, "observation") \
        if options.observation else build_dir / "observation.md"
    return artifacts_dir, observation


def stage_row(name: str, status: str, exit_code: int, started: float) -> dict:
    return {"name": name, "status": status, "exit_code": exit_code,
            "duration_seconds": round(time.monotonic() - started, 3)}


def control_row(name: str, result: str, exit_code: int, token: str) -> dict:
    return {"name": name, "result": result, "exit_code": exit_code, "token": token}


def run_checked(name: str, argv, timeout: int, stages: list, category: str):
    started = time.monotonic()
    try:
        result = common.execute(argv, timeout=timeout)
    except common.Refusal as error:
        stages.append(stage_row(name, "failed", -1, started))
        raise DriverError(category, f"{name}: {error}") from error
    if result.returncode != 0:
        stages.append(stage_row(name, "failed", result.returncode, started))
        raise DriverError(category,
                          f"{name} exited {result.returncode}: {result.stderr[-2000:]}")
    stages.append(stage_row(name, "passed", result.returncode, started))
    return result


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def tar_listing(tarball: Path, timeout: int, stages: list) -> list:
    result = run_checked("package_members", ["tar", "-tzf", str(tarball)],
                         timeout, stages, "PACKAGE")
    return [line.rstrip("/") for line in result.stdout.splitlines() if line.strip()]


def extract(tarball: Path, destination: Path, timeout: int, stages: list) -> None:
    run_checked("package_extract", ["tar", "-xzf", str(tarball), "-C", str(destination)],
                timeout, stages, "PACKAGE")


def check_member_paths(names: list, expected, category: str) -> None:
    for name in names:
        require(not name.startswith("/"), category, f"absolute member path: {name}")
        require(".." not in name.split("/"), category, f"parent-relative member path: {name}")
        require(name == Path(name).as_posix(), category, f"non-relative member path: {name}")
    require(len(names) == len(set(names)), category,
            "duplicate member paths in the archive")
    if expected is not None:
        require(sorted(names) == sorted(expected), category,
                f"member set differs: {sorted(set(names) ^ set(expected))}")


def symbolic_mode(text: str, category: str = "PACKAGE") -> int:
    require(len(text) == 10 and text[0] in "-d", category,
            f"unexpected tar mode field: {text}")
    perms = text[1:]
    # setuid (s/S), setgid (s/S) and sticky (t/T) bits are outside the artifact
    # contract; reject them instead of folding them into the permission digits.
    require(not any(char in "sStT" for char in perms), category,
            f"setuid/setgid/sticky mode is not accepted: {text}")
    value = 0
    for group in range(3):
        digit = 0
        for bit, char in enumerate(perms[group * 3:(group + 1) * 3]):
            if char in "rwx":
                digit |= 1 << (2 - bit)
        value = value * 8 + digit
    return value


def check_member_modes(tarball: Path, executables, timeout: int, stages: list,
                       category: str = "PACKAGE") -> None:
    result = run_checked(f"{category.lower()}_modes", ["tar", "-tvzf", str(tarball)],
                         timeout, stages, category)
    seen = {}
    for line in result.stdout.splitlines():
        if not line.strip():
            continue
        fields = line.split()
        require(len(fields) >= 6, category, f"unparseable tar listing: {line}")
        name = fields[-1].rstrip("/")
        require(name not in seen, category, f"duplicate tar member: {name}")
        seen[name] = (fields[0][0] == "d", symbolic_mode(fields[0], category))
    for name, (is_dir, mode) in seen.items():
        expected = 0o755 if is_dir or name in executables else 0o644
        require(mode == expected, category,
                f"member {name} mode {mode:04o} != {expected:04o}")


def scan_members(root: Path, category: str, timeout: int, stages: list) -> None:
    for path in sorted(root.rglob("*")):
        if not path.is_file():
            continue
        payload = path.read_bytes()
        text_like = b"\0" not in payload[:8192]
        if text_like:
            decoded = payload.decode("utf-8", errors="replace")
            haystack = decoded
        else:
            haystack = run_checked("package_strings", ["strings", "-a", str(path)],
                                   timeout, stages, category).stdout
        for token in ("/" + "Users/", "/" + "home/", "." + "planning"):
            require(token not in haystack, category,
                    f"private path token {token!r} in {path.name}")
        for pattern in CREDENTIAL_PATTERNS:
            require(pattern.search(haystack) is None, category,
                    f"credential pattern in {path.name}")


def observation_player_sha256(observation: Path, category: str) -> str:
    require(observation.is_file() and not observation.is_symlink(), category,
            "the Deck observation record is missing; supply --observation with "
            "the expected player digest")
    text = observation.read_text(encoding="utf-8")
    values = {match.group(1): match.group(2) for match in OBSERVATION_LINE.finditer(text)}
    digest = values.get("player_sha256")
    require(digest is not None, category, "the observation record lacks player_sha256")
    return digest


def check_player_archive(tarball: Path, observation: Path, category: str,
                         timeout: int, stages: list) -> None:
    """Validate members, modes and the observed digest before extract/execute."""
    require(tarball.is_file(), category,
            "the player tarball is missing from the artifacts directory")
    names = tar_listing(tarball, timeout, stages)
    check_member_paths(names, PLAYER_MEMBERS, category)
    check_member_modes(tarball, {PLAYER_TOP + "/dreamblast-player"}, timeout, stages, category)
    require(sha256_file(tarball) == observation_player_sha256(observation, category),
            category, "the player tarball digest does not match the observation")


def verify_player_bundle(out: Path, work: Path, timeout: int, stages: list) -> None:
    tarball = out / PLAYER_ARTIFACT
    names = tar_listing(tarball, timeout, stages)
    check_member_paths(names, PLAYER_MEMBERS, "PACKAGE")
    check_member_modes(tarball, {PLAYER_TOP + "/dreamblast-player"}, timeout, stages)
    extract(tarball, work, timeout, stages)
    top = work / PLAYER_TOP
    run_checked("package_player_checksums",
                ["sh", "-c", 'cd "$1" && sha256sum -c SHA256SUMS', "sh", str(top)],
                timeout, stages, "PACKAGE")
    player = top / "dreamblast-player"
    require(player.is_file(), "PACKAGE", "the extracted player is missing")
    run_checked("package_player_gate", ["sh", str(GLIBC_GATE), str(player)],
                timeout, stages, "PACKAGE")
    dynamic = run_checked("package_player_dynamic", ["readelf", "-d", str(player)],
                          timeout, stages, "PACKAGE").stdout
    require("RPATH" not in dynamic and "RUNPATH" not in dynamic, "PACKAGE",
            "the player carries an RPATH or RUNPATH")
    manifest = common.strict(MANIFEST)
    card_sha = manifest["cases"][0]["sha256"]
    frame_sha = manifest["rights"]["items"][2]["frame_sha256"]
    require(sha256_file(top / "samples/testcard.bin") == card_sha, "PACKAGE",
            "the shipped test card digest differs from the manifest")
    require(sha256_file(top / "samples/testcard-frame.bin") == frame_sha, "PACKAGE",
            "the shipped expected frame digest differs from the manifest")
    scan_members(top, "PACKAGE", timeout, stages)


def verify_single_player_asset(out: Path, run_dir: Path, timeout: int, stages: list) -> None:
    """A reader who downloads only the player tarball must still verify it."""
    with tempfile.TemporaryDirectory(prefix=".package-single-", dir=run_dir) as temporary:
        single = Path(temporary)
        shutil.copyfile(out / PLAYER_ARTIFACT, single / PLAYER_ARTIFACT)
        shutil.copyfile(out / "SHA256SUMS", single / "SHA256SUMS")
        run_checked("package_player_only_checksums",
                    ["sh", "-c", 'cd "$1" && sha256sum --ignore-missing -c SHA256SUMS',
                     "sh", str(single)], timeout, stages, "PACKAGE")


def verify_libretro_bundle(out: Path, work: Path, timeout: int, stages: list) -> None:
    tarball = out / LIBRETRO_ARTIFACT
    names = tar_listing(tarball, timeout, stages)
    check_member_paths(names, LIBRETRO_MEMBERS, "PACKAGE")
    check_member_modes(tarball, {"dreamblast_libretro.so"}, timeout, stages)
    extract(tarball, work, timeout, stages)
    run_checked("package_libretro_checksums",
                ["sh", "-c", 'cd "$1" && sha256sum -c SHA256SUMS', "sh", str(work)],
                timeout, stages, "PACKAGE")
    core = work / "dreamblast_libretro.so"
    run_checked("package_core_gate", ["sh", str(GLIBC_GATE), str(core)],
                timeout, stages, "PACKAGE")
    scan_members(work, "PACKAGE", timeout, stages)


def boot_library_prefix(prefix: Path, work: Path, timeout: int, stages: list) -> None:
    """Boot a generated disc with the extracted command and with a consumer built on the prefix."""
    disc_image = _load_module("package_lane_disc_image", ROOT / "tools/disc_image.py")
    seed = secrets.token_hex(8)
    expected = disc_image.marker_for(seed).hex()
    disc_directory = work / "disc"
    disc_directory.mkdir()
    gdi = disc_image.build(seed, "a").write(disc_directory)

    result = run_checked("package_disc_command", [str(prefix / DISC_COMMAND), "--disc", str(gdi)],
                         timeout, stages, "PACKAGE")
    try:
        report = json.loads(result.stdout)
    except ValueError as error:
        raise DriverError("PACKAGE", "the disc command printed no JSON report") from error
    require(report.get("status") == "returned" and report.get("serial_hex") == expected,
            "PACKAGE", "the extracted disc command did not print the disc marker")

    config = prefix / "lib/cmake/Dreamblast/DreamblastConfig.cmake"
    found = re.search(r'^set\(Dreamblast_BUILD_ID "([0-9A-Za-z._-]+)"\)$',
                      config.read_text(encoding="utf-8"), re.MULTILINE)
    require(found is not None, "PACKAGE", "the package config states no build identity")
    build = work / "consumer"
    run_checked("package_consumer_configure",
                ["cmake", "-S", str(ROOT / "tests/consumer"), "-B", str(build),
                 "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF",
                 "-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF",
                 f"-DDreamblast_DIR={config.parent}",
                 f"-DDreamblast_EXPECTED_PREFIX={prefix}",
                 f"-DDreamblast_EXPECTED_BUILD_ID={found.group(1)}",
                 f"-DDreamblast_EXPECTED_VERSION={VERSION}"],
                timeout, stages, "PACKAGE")
    run_checked("package_consumer_build",
                ["cmake", "--build", str(build), "--target", "disc-consumer", "disc-consumer-control",
                 "--parallel", "4"],
                timeout, stages, "PACKAGE")
    consumed = run_checked("package_consumer_run", [str(build / "disc-consumer"), str(gdi)],
                           timeout, stages, "PACKAGE")
    require(consumed.stdout.strip() == "serial_hex=" + expected, "PACKAGE",
            "the consumer built against the library did not print the disc marker")

    # The second-file disc reads a file at guest time, so its trace needs the attached reader. The
    # expected bytes come from the independent trace of the generated disc, never from a consumer.
    second_directory = work / "disc-c"
    second_directory.mkdir()
    second = disc_image.build(seed, "c")
    second_gdi = second.write(second_directory)
    trace = disc_image.expected_trace(second, disc_image.SCRIPT)[0].hex()
    second_run = run_checked("package_disc_command_second",
                             [str(prefix / DISC_COMMAND), "--disc", str(second_gdi)],
                             timeout, stages, "PACKAGE")
    try:
        second_report = json.loads(second_run.stdout)
    except ValueError as error:
        raise DriverError("PACKAGE", "the disc command printed no JSON report for the second-file disc") from error
    require(second_report.get("status") == "returned" and second_report.get("serial_hex") == trace,
            "PACKAGE", "the extracted disc command did not print the second-file disc trace")
    attached = run_checked("package_consumer_run_second",
                           [str(build / "disc-consumer"), str(second_gdi)], timeout, stages, "PACKAGE")
    require(attached.stdout.strip() == "serial_hex=" + trace, "PACKAGE",
            "the consumer built against the library did not print the second-file disc trace")
    started = time.monotonic()
    try:
        omitted = common.execute([str(build / "disc-consumer-control"), str(second_gdi)], timeout=timeout)
    except common.Refusal as error:
        stages.append(stage_row("package_consumer_control", "failed", -1, started))
        raise DriverError("PACKAGE", f"package_consumer_control: {error}") from error
    require(omitted.returncode != 0 or omitted.stdout.strip() != "serial_hex=" + trace, "PACKAGE",
            "the consumer built without the attach reproduced the second-file disc trace")
    stages.append(stage_row("package_consumer_control", "passed", omitted.returncode, started))


def verify_library_bundle(out: Path, work: Path, timeout: int, stages: list) -> None:
    tarball = out / LIBRARY_ARTIFACT
    names = tar_listing(tarball, timeout, stages)
    check_member_paths(names, None, "PACKAGE")
    components = {name.split("/")[0] for name in names}
    require(components == set(LIBRARY_COMPONENTS), "PACKAGE",
            f"the library top-level components are {sorted(components)}")
    require([name for name in names if name.startswith("bin/")] == [DISC_COMMAND],
            "PACKAGE", "the library bin/ must hold exactly the disc command")
    for required in LIBRARY_REQUIRED:
        require(required in names, "PACKAGE", f"the library is missing {required}")
    check_member_modes(tarball, {DISC_COMMAND}, timeout, stages)
    prefix = work / "prefix"
    prefix.mkdir()
    extract(tarball, prefix, timeout, stages)
    scan_members(prefix, "PACKAGE", timeout, stages)
    run_checked("package_disc_gate", ["sh", str(GLIBC_GATE), str(prefix / DISC_COMMAND)],
                timeout, stages, "PACKAGE")
    boot_library_prefix(prefix.resolve(), work.resolve(), timeout, stages)


def write_observation(path: Path, rows: list) -> None:
    by_name = {row["name"]: row for row in rows}
    player = by_name[PLAYER_ARTIFACT]
    libretro = by_name[LIBRETRO_ARTIFACT]
    text = f"""# Deck launch observation

status: pending

player_artifact: {PLAYER_ARTIFACT}
player_sha256: {player['sha256']}
player_bytes: {player['bytes']}
player_command: {PLAYER_COMMAND}

libretro_artifact: {LIBRETRO_ARTIFACT}
libretro_sha256: {libretro['sha256']}
libretro_bytes: {libretro['bytes']}
libretro_command: {LIBRETRO_COMMAND}

## Why this is pending

The owner host is macOS arm64. Both bundles were built and verified in the
pinned Linux x86_64 container, but the physical Steam Deck launch has not been
run. This record stays `pending` until the owner runs it and records the result.

## Expected observations

- Player: the 320x240 RGB565 eight-bar test card appears fullscreen with no
  window decorations after the `--fullscreen` launch.
- Libretro: the bar steps left to right in two-pixel increments, reaching x=318
  and then wrapping back to the left edge, without any input.
- Libretro: holding A turns the bar red; releasing it returns the bar to green.
- Libretro: Back/Select returns the bar to the start of its sequence.
- Libretro: the log contains `DREAMBLAST libretro: loaded 248 bytes (scene)`.
- Libretro disc: launching a generated `.gdi` from the disc folder shows a
  dark-green frame whose footer reads `HOST STATUS - NO GUEST VIDEO`, the word
  RETURNED and 32 hex digits, and the frontend notification reads
  `Dreamblast disc returned: serial <the same digits in lowercase>`.
- Libretro disc: a stopped guest shows a red frame and
  `Dreamblast disc stopped: <name>`; a refusal shows
  `Dreamblast refused: disc_<reason>`.
- Pending owner observation at the published artifact: whether the published
  Flatpak RetroArch bytes can read the track files next to a granted `.gdi`,
  and whether the notification is visible in Gaming Mode. A local-package
  build has read sibling tracks and, in Gaming Mode, shown the returned frame
  and footer; the log records `SET_MESSAGE_EXT` with the same serial, so delivery
  is confirmed while the popup's visibility is not observed. The published
  bytes are not observed, and none of these is a pass for the published artifact.

## Record

The owner must run both copy-paste commands on the Deck, confirm the
observations above, and replace `status: pending` with the observed result, the
date and these exact artifact hashes. Re-verify the SHA-256 and byte counts
before recording; do not edit them.
"""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def package_stage(artifacts_dir: Path, run_dir: Path, timeout: int, stages: list,
                  base_image_id: str, motion_value: str, observation: Path,
                  tests: bool = False, test_regex: str = "") -> list:
    require(bool(base_image_id), "PACKAGE",
            "the package stage requires --base-image-id or DREAMBLAST_BASE_IMAGE_ID")
    require(artifacts_dir != run_dir and artifacts_dir not in run_dir.parents
            and run_dir not in artifacts_dir.parents, "PACKAGE",
            "the artifacts directory must not overlap the package run directory")
    require(observation != artifacts_dir and artifacts_dir not in observation.parents,
            "PACKAGE",
            "the observation path must not be inside the artifacts directory")
    require(BUILD_RELEASE.is_file(), "PACKAGE", "tools/release/build-release.sh is missing")
    motion = resolve_input(motion_value, "motion")
    outputs = []
    for label in ("a", "b"):
        out = run_dir / f"out-{label}"
        build = run_dir / f"build-{label}"
        out.mkdir(parents=True, exist_ok=False)
        argv = ["sh", str(BUILD_RELEASE), "--output", str(out), "--build-dir", str(build),
                "--base-image-id", base_image_id, "--motion", str(motion)]
        # The release shape builds the portable suites and the installable archives
        # from the same build directory as the assets. The default inventory stays
        # the full portable tier; a bounded run passes an explicit regex.
        if tests:
            argv.append("--tests")
            if test_regex:
                argv.extend(["--test-regex", test_regex])
            argv.extend(["--junit", str(run_dir / f"junit-{label}.xml")])
        elif test_regex:
            argv.extend(["--test-regex", test_regex])
        run_checked(f"package_build_{label}", argv, timeout, stages, "PACKAGE")
        for name in PACKAGE_FILES:
            require((out / name).is_file(), "PACKAGE",
                    f"build {label} produced no {name}")
        outputs.append(out)
    for name in (PLAYER_ARTIFACT, LIBRETRO_ARTIFACT, LIBRARY_ARTIFACT, "BOOT-SCOPE.md"):
        require((outputs[0] / name).read_bytes() == (outputs[1] / name).read_bytes(),
                "PACKAGE", f"two clean builds differ byte-for-byte: {name}")
    stages.append(stage_row("package_reproducible", "passed", 0, time.monotonic()))

    out = outputs[0]
    run_checked("package_checksums",
                ["sh", "-c", 'cd "$1" && sha256sum -c SHA256SUMS', "sh", str(out)],
                timeout, stages, "PACKAGE")

    with tempfile.TemporaryDirectory(prefix=".package-player-", dir=run_dir) as temporary:
        verify_player_bundle(out, Path(temporary), timeout, stages)
    verify_single_player_asset(out, run_dir, timeout, stages)
    with tempfile.TemporaryDirectory(prefix=".package-libretro-", dir=run_dir) as temporary:
        verify_libretro_bundle(out, Path(temporary), timeout, stages)
    with tempfile.TemporaryDirectory(prefix=".package-library-", dir=run_dir) as temporary:
        verify_library_bundle(out, Path(temporary), timeout, stages)

    rows = []
    for name in (PLAYER_ARTIFACT, LIBRETRO_ARTIFACT, LIBRARY_ARTIFACT):
        path = out / name
        rows.append({"name": name, "sha256": sha256_file(path),
                     "bytes": path.stat().st_size})
    write_observation(observation, rows)

    target = artifacts_dir
    if target.exists():
        require(target.is_dir(), "PACKAGE", "the artifacts path is not a directory")
        unexpected = sorted(entry.name for entry in target.iterdir()
                            if entry.name not in PACKAGE_FILES)
        require(not unexpected, "PACKAGE",
                f"the artifacts directory holds unexpected entries: {unexpected}")
    target.mkdir(parents=True, exist_ok=True)
    for name in PACKAGE_FILES:
        shutil.copyfile(out / name, target / name)
    return rows


def parse_system(path: Path) -> dict:
    try:
        root = ET.parse(path).getroot()
    except (ET.ParseError, OSError) as error:
        raise DriverError("ESDE", f"could not parse {path.name}: {sanitize(error)}") from error
    systems = root.findall("system") if root.tag == "systemList" else [root]
    require(len(systems) == 1, "ESDE", f"{path.name} does not contain exactly one system")

    def child(name):
        element = systems[0].find(name)
        return element.text.strip() if element is not None and element.text else None

    return {"name": child("name"), "fullname": child("fullname"),
            "path": child("path"), "extension": child("extension"),
            "command": child("command"), "platform": child("platform")}


def esde_stage(artifacts_dir: Path, observation: Path, run_dir: Path,
               timeout: int, stages: list) -> None:
    standalone = parse_system(STANDALONE_XML)
    require(standalone["name"] == "dreamblast", "ESDE",
            f"standalone system name is {standalone['name']!r}")
    require(standalone["fullname"] == "Dreamblast Direct-Load", "ESDE",
            f"standalone fullname is {standalone['fullname']!r}")
    require(standalone["path"] == "%ROMPATH%/dreamblast", "ESDE",
            f"standalone path is {standalone['path']!r}")
    require(standalone["extension"] == ".bin .BIN", "ESDE",
            f"standalone extension is {standalone['extension']!r}")
    require(standalone["command"] == PLAYER_COMMAND, "ESDE",
            f"standalone command is {standalone['command']!r}")
    require(standalone["platform"] is None, "ESDE", "the standalone system has a platform hint")
    libretro = parse_system(LIBRETRO_XML)
    require(libretro["name"] == "dreamblast-libretro", "ESDE",
            f"libretro system name is {libretro['name']!r}")
    require(libretro["fullname"] == "Dreamblast Direct-Load (RetroArch)", "ESDE",
            f"libretro fullname is {libretro['fullname']!r}")
    require(libretro["path"] == "%ROMPATH%/dreamblast", "ESDE",
            f"libretro path is {libretro['path']!r}")
    require(libretro["extension"] == ".bin .BIN", "ESDE",
            f"libretro extension is {libretro['extension']!r}")
    require(libretro["command"] == LIBRETRO_COMMAND, "ESDE",
            f"libretro command is {libretro['command']!r}")
    require(libretro["platform"] is None, "ESDE", "the libretro system has a platform hint")
    disc = parse_system(LIBRETRO_DISC_XML)
    require(disc["name"] == "dreamblast-disc-libretro", "ESDE",
            f"disc system name is {disc['name']!r}")
    require(disc["fullname"] == "Dreamblast Disc (RetroArch)", "ESDE",
            f"disc system fullname is {disc['fullname']!r}")
    require(disc["path"] == "%ROMPATH%/dreamblast-disc", "ESDE",
            f"disc system path is {disc['path']!r}")
    require(disc["extension"] == ".gdi .GDI", "ESDE",
            f"disc system extension is {disc['extension']!r}")
    require(disc["command"] == LIBRETRO_COMMAND, "ESDE",
            f"disc system command is {disc['command']!r}")
    require(disc["platform"] is None, "ESDE", "the disc system has a platform hint")
    for extension in (".bin", ".raw", ".iso", ".cdi", ".chd", ".cue"):
        require(extension not in disc["extension"].lower(), "ESDE",
                f"the disc system extension lists {extension}")
    for extension in (".gdi", ".cdi", ".iso", ".chd", ".cue"):
        require(extension not in standalone["extension"].lower(), "ESDE",
                f"the standalone extension lists a disc container: {extension}")
        require(extension not in libretro["extension"].lower(), "ESDE",
                f"the libretro extension lists a disc container: {extension}")

    info = {}
    for line in LIBRETRO_INFO.read_text(encoding="utf-8").splitlines():
        key, separator, value = line.partition("=")
        if separator:
            info[key.strip()] = value.strip().strip('"')
    for key, expected in (("manufacturer", "Dreamblast"),
                          ("systemname", "Dreamblast Direct-Load"),
                          ("systemid", "dreamblast"),
                          ("supported_extensions", "bin|BIN|gdi|GDI")):
        require(info.get(key) == expected, "ESDE",
                f"the libretro info {key} is {info.get(key)!r}, expected {expected!r}")

    tarball = artifacts_dir / PLAYER_ARTIFACT
    check_player_archive(tarball, observation, "ESDE", timeout, stages)
    with tempfile.TemporaryDirectory(prefix=".esde-", dir=run_dir) as temporary:
        extract(tarball, Path(temporary), timeout, stages)
        top = Path(temporary) / PLAYER_TOP
        report = Path(temporary) / "selftest.json"
        run_checked(
            "esde_selftest",
            [str(top / "dreamblast-player"), "--self-test",
             "--image", str(top / "samples/testcard.bin"),
             "--oracle", str(top / "samples/testcard-frame.bin"),
             "--report", str(report)],
            timeout, stages, "ESDE")
        try:
            value = json.loads(report.read_text(encoding="utf-8"))
        except (OSError, ValueError) as error:
            raise DriverError("ESDE", f"the self-test report is unreadable: {sanitize(error)}") from error
        require(value.get("status") == "passed" and value.get("oracle_match") is True,
                "ESDE", "the shipped sample self-test did not pass with oracle_match true")

    if observation.is_file():
        require("--image %ROM% --fullscreen" in observation.read_text(encoding="utf-8"),
                "ESDE", "the standalone --image %ROM% --fullscreen command is not recorded")


def dynamic_symbols(binary: Path, timeout: int, stages: list) -> set:
    result = common.execute(["nm", "-D", str(binary)], timeout=timeout)
    if result.returncode == 0:
        names = set()
        for line in result.stdout.splitlines():
            fields = line.split()
            if fields:
                names.add(fields[-1].split("@", 1)[0])
        return names
    result = common.execute(["readelf", "--dyn-syms", str(binary)], timeout=timeout)
    require(result.returncode == 0, "RIGHTS", "neither nm -D nor readelf --dyn-syms succeeded")
    names = set()
    for line in result.stdout.splitlines():
        fields = line.split()
        for index, field in enumerate(fields):
            if field == "UND" and index + 1 < len(fields):
                names.add(fields[index + 1].split("@", 1)[0].rstrip(")"))
                break
    return names


def refusal_token(result) -> str:
    match = TOKEN_LINE.search(result.stderr or "")
    return match.group(1) if match is not None else "missing_token"


def rights_stage(artifacts_dir: Path, observation: Path, run_dir: Path, timeout: int,
                 stages: list, motion_value: str, controls: list) -> None:
    license_text = LICENSE.read_text(encoding="utf-8")
    require("Copyright 2026 Dreamblast contributors" in license_text, "RIGHTS",
            "LICENSE lacks the project copyright line")
    readme_text = README.read_text(encoding="utf-8")
    require("undecided" not in readme_text.lower(), "RIGHTS",
            "README still says the project licensing is undecided")
    for document in ("docs/player/RUNBOOK.md", "docs/player/BOOT-SCOPE.md",
                     "docs/player/ES-DE.md", "docs/player/SAMPLES.md"):
        require(document in readme_text, "RIGHTS", f"README does not link {document}")
    player_notices = PLAYER_NOTICES.read_text(encoding="utf-8")
    require("1997-2025 Sam Lantinga" in player_notices, "RIGHTS",
            "the player notices lack the SDL2 zlib copyright line")
    require("2026-12-10" in player_notices and "reaffirmed 2026-12-11" in player_notices,
            "RIGHTS", "the player notices lack the test-card authorization record")
    libretro_notices = LIBRETRO_NOTICES.read_text(encoding="utf-8")
    require("MIT licensed" in libretro_notices, "RIGHTS",
            "the libretro notices lack the libretro.h MIT notice")
    require("owner-authorized-2026-12-11" in libretro_notices, "RIGHTS",
            "the libretro notices lack the motion-card authorization token")
    samples_text = SAMPLES.read_text(encoding="utf-8")
    manifest = common.strict(MANIFEST)
    card_sha = manifest["cases"][0]["sha256"]
    frame_sha = manifest["rights"]["items"][2]["frame_sha256"]
    require(card_sha in samples_text and frame_sha in samples_text, "RIGHTS",
            "SAMPLES.md lacks the test-card binary or frame digest")
    require("2026-12-10" in samples_text, "RIGHTS",
            "SAMPLES.md lacks the test-card authorization date")
    for item in manifest["rights"]["items"]:
        require(item["redistribution"] == "owner-authorized-2026-12-10", "RIGHTS",
                f"manifest rights item is not authorized: {item['item']}")
        require(item["license"] == "Apache-2.0", "RIGHTS",
                f"manifest rights item license differs: {item['item']}")

    suite = common.execute([sys.executable, "-I", "tests/test_pvr_test_card_fixture.py"],
                           timeout=timeout)
    require(suite.returncode == 0, "RIGHTS",
            f"the provenance suite exited {suite.returncode}: {suite.stderr[-2000:]}")
    require("PASS: pvr_test_card_provenance; exact source/encoder/recipe/case/spec/rights "
            "admission, independence guards and malformed-input refusals" in suite.stdout,
            "RIGHTS", "the provenance suite PASS line is missing")
    require("CONTROL rights refused: test card rights policy changed" in suite.stdout,
            "RIGHTS", "the provenance suite rights-control line is missing")

    for document, phrases in ((BOOT_SCOPE, BOOT_SCOPE_PHRASES), (RUNBOOK, RUNBOOK_PHRASES)):
        text = document.read_text(encoding="utf-8")
        for phrase in phrases:
            require(phrase in text, "RIGHTS",
                    f"{document.name} lacks the statement: {phrase}")

    tarball = artifacts_dir / PLAYER_ARTIFACT
    check_player_archive(tarball, observation, "RIGHTS", timeout, stages)
    with tempfile.TemporaryDirectory(prefix=".rights-", dir=run_dir) as temporary:
        extract(tarball, Path(temporary), timeout, stages)
        top = Path(temporary) / PLAYER_TOP
        player = top / "dreamblast-player"
        symbols = dynamic_symbols(player, timeout, stages)
        for name in symbols:
            forbidden = name in FORBIDDEN_SYMBOLS or name.startswith("exec")
            require(not forbidden, "RIGHTS",
                    f"the player imports a forbidden dynamic symbol: {name}")
        strings = run_checked("rights_strings", ["strings", "-a", str(player)],
                              timeout, stages, "RIGHTS").stdout
        for token in ("/" + "Users/", "/" + "home/"):
            require(token not in strings, "RIGHTS",
                    f"the player contains an absolute host path: {token}")

        scratch = Path(temporary) / "inputs"
        scratch.mkdir()
        def smoke(name, arguments, code, expected_token):
            result = common.execute([str(player), *arguments], timeout=timeout)
            token = refusal_token(result)
            matched = result.returncode == code and token == expected_token
            controls.append(control_row(name, "expected" if matched else "unexpected",
                                        result.returncode, token))
            require(matched, "RIGHTS",
                    f"the {name} refusal returned {result.returncode}/{token}, "
                    f"expected {code}/{expected_token}")

        smoke("missing", ["--image", str(scratch / "absent.bin")], 4, "image_missing")
        smoke("disc", ["--image", str(scratch / "disc.gdi")], 3, "disc_container_unsupported")
        oversized = scratch / "oversized.bin"
        oversized.write_bytes(b"\0" * 65538)
        smoke("oversized", ["--image", str(oversized)], 3, "image_too_large")
        directory = scratch / "image-directory"
        directory.mkdir()
        smoke("non_regular", ["--image", str(directory)], 4, "image_not_regular")

        elf = Path(motion_value)
        if not elf.is_absolute():
            elf = ROOT / elf
        candidates = [elf.with_name("guest.elf"), ROOT / "build-phase9/guest/guest.elf"]
        valid_elf = next((path for path in candidates if path.is_file()), None)
        if valid_elf is not None:
            smoke("elf", ["--image", str(valid_elf)], 3, "elf_profile_unsupported")
        else:
            malformed = scratch / "malformed.elf"
            malformed.write_bytes(b"\x7fELF")
            smoke("elf", ["--image", str(malformed)], 3, "elf_too_small")
        stages.append(stage_row("rights_controls", "passed", 0, time.monotonic()))
        stages.append(stage_row("rights", "passed", 0, time.monotonic()))


def observation_stage(observation: Path, artifacts_dir: Path,
                      timeout: int, stages: list) -> None:
    require(observation.is_file() and not observation.is_symlink(), "OBSERVATION",
            "the Deck observation record is missing")
    text = observation.read_text(encoding="utf-8")
    values = {match.group(1): match.group(2) for match in OBSERVATION_LINE.finditer(text)}
    require(values.get("status") == "pending", "OBSERVATION",
            f"the observation status is {values.get('status')!r}, expected pending")
    require(values.get("player_artifact") == PLAYER_ARTIFACT, "OBSERVATION",
            f"the player artifact is {values.get('player_artifact')!r}")
    require(values.get("libretro_artifact") == LIBRETRO_ARTIFACT, "OBSERVATION",
            f"the libretro artifact is {values.get('libretro_artifact')!r}")
    for label, artifact, key_sha, key_bytes in (
            ("player", PLAYER_ARTIFACT, "player_sha256", "player_bytes"),
            ("libretro", LIBRETRO_ARTIFACT, "libretro_sha256", "libretro_bytes")):
        path = artifacts_dir / artifact
        require(path.is_file(), "OBSERVATION", f"the {label} artifact is missing")
        require(values.get(key_sha) == sha256_file(path), "OBSERVATION",
                f"the observation {label} SHA-256 does not match the artifact")
        size = values.get(key_bytes)
        require(size is not None and size.isdigit() and int(size) == path.stat().st_size,
                "OBSERVATION", f"the observation {label} size does not match the artifact")
    require("--image %ROM% --fullscreen" in (values.get("player_command") or ""),
            "OBSERVATION", "the standalone command is not recorded")
    libretro_command = values.get("libretro_command") or ""
    require("-L" in libretro_command and "dreamblast_libretro.so" in libretro_command and
            "%ROM%" in libretro_command, "OBSERVATION",
            "the libretro command is not recorded")
    for phrase in ("eight-bar", "fullscreen", "two-pixel", "x=318", "red", "green", "loaded",
                   "HOST STATUS - NO GUEST VIDEO"):
        require(phrase in text, "OBSERVATION",
                f"the expected observation is missing: {phrase}")
    stages.append(stage_row("observation", "passed", 0, time.monotonic()))


def line_count(paths) -> int:
    return sum(path.read_bytes().count(b"\n") for path in paths)


def invariants_stage(timeout: int, stages: list) -> None:
    inventory = common.strict(ROOT / "tests/required-suites.json")
    try:
        verification["validate_policy"](inventory)
    except ValueError as error:
        raise DriverError("INVARIANTS", f"the suite inventory is refused: {error}")
    core_paths = sorted(path for directory in (ROOT / "src", ROOT / "include")
                        for path in directory.rglob("*")
                        if path.is_file() and path.suffix in (".c", ".h")
                        and not fnmatch.fnmatchcase(path.relative_to(ROOT).as_posix(), "src/db_gd*.c")
                        and not fnmatch.fnmatchcase(path.relative_to(ROOT).as_posix(), "src/db_boot.c"))
    core_total = line_count(core_paths)
    require(core_total <= CORE_LINE_STOP, "INVARIANTS",
            f"the core line total is {core_total}")
    loader_total = line_count([ROOT / "loader/dreamblast_elf.c",
                               ROOT / "loader/dreamblast_elf.h"])
    require(loader_total == LOADER_LINE_TOTAL and loader_total <= LOADER_LINE_STOP,
            "INVARIANTS", f"the loader line total is {loader_total}")
    player_cmake = (ROOT / "tools/linux/CMakeLists.txt").read_text(encoding="utf-8")
    require("add_test" not in player_cmake, "INVARIANTS",
            "the player build registers a test")
    stages.append(stage_row("invariants", "passed", 0, time.monotonic()))


def write_lane_report(path: Path, report: dict) -> None:
    serialized = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if len(serialized.encode("utf-8")) > REPORT_LIMIT:
        report["detail"] = (report.get("detail") or "")[:500]
        report["stages"] = report["stages"][:32]
        report["controls"] = report["controls"][:32]
        report["artifacts"] = report["artifacts"][:8]
        serialized = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if len(serialized.encode("utf-8")) > REPORT_LIMIT:
        raise DriverError("REPORT", "the lane report exceeds its bound")
    common.write(path, report)


def requested_stages(values) -> list:
    requested = []
    for value in values or ["all"]:
        for stage in (STAGE_ORDER if value == "all" else (value,)):
            if stage not in requested:
                requested.append(stage)
    return requested


def run(options, requested: list, build_dir: Path) -> dict:
    run_id = uuid.uuid4().hex
    stages: list = []
    controls: list = []
    artifacts: list = []
    started = time.monotonic()
    linux = sys.platform.startswith("linux")
    machine = platform.machine()
    qualified = linux and machine in ("x86_64", "amd64")
    host_category = "NON_LINUX_HOST" if not linux else "UNSUPPORTED_ARCHITECTURE"
    artifacts_dir, observation = resolved_targets(options, build_dir)
    report = {
        "schema": 1,
        "run_id": run_id,
        "requested_stages": requested,
        "status": "running",
        "stages": stages,
        "controls": controls,
        "artifacts": artifacts,
        "limitations": list(LIMITATIONS),
        "uname_machine": machine,
        "host_platform": sys.platform,
        "failure_category": None,
        "detail": None,
        "observation": sanitize(observation),
        "artifacts_dir": sanitize(artifacts_dir),
    }
    try:
        run_dir = build_dir / "package-check" / "runs" / run_id
        run_dir.mkdir(parents=True, exist_ok=False)
        unavailable: list = []
        for stage in requested:
            if stage == "invariants":
                invariants_stage(options.timeout, stages)
                continue
            if not qualified:
                stages.append(stage_row(stage, "unavailable", 77, time.monotonic()))
                unavailable.append(stage)
                continue
            if stage == "package":
                artifacts.extend(package_stage(
                    artifacts_dir, run_dir, options.timeout, stages,
                    options.base_image_id, options.motion, observation,
                    options.tests, options.test_regex))
            elif stage == "esde":
                esde_stage(artifacts_dir, observation, run_dir, options.timeout, stages)
            elif stage == "rights":
                rights_stage(artifacts_dir, observation, run_dir, options.timeout,
                             stages, options.motion, controls)
            elif stage == "observation":
                observation_stage(observation, artifacts_dir, options.timeout, stages)
        if unavailable:
            report["status"] = "unavailable"
            report["failure_category"] = host_category if not qualified else "STAGE_UNAVAILABLE"
            report["detail"] = ", ".join(unavailable) + " unavailable: " + LIMITATIONS[0]
            return report
        report["status"] = "passed"
        return report
    except DriverError as error:
        report["status"] = "failed"
        report["failure_category"] = error.category
        report["detail"] = sanitize(error)
        return report
    except (OSError, common.Refusal, ValueError, KeyError, TypeError) as error:
        report["status"] = "failed"
        report["failure_category"] = "HARNESS_ERROR"
        report["detail"] = sanitize(f"{type(error).__name__}: {error}")
        return report
    except Exception as error:  # never leave status running or escape to a traceback
        report["status"] = "failed"
        report["failure_category"] = "HARNESS_ERROR"
        report["detail"] = sanitize(f"{type(error).__name__}: {error}")
        return report
    finally:
        report["durations_seconds"] = {"total": round(time.monotonic() - started, 3)}


def preserved_destination(destination: Path, result: dict) -> Path:
    """Keep a passed qualification report when a non-qualifying host runs the lane.

    The lane is unavailable off Linux x86_64. Writing the unavailable report to
    the default path would overwrite the Linux report the release record cites,
    so an existing passed report stays where it is and the unavailable run lands
    beside it with its run id.
    """
    if result.get("status") != "unavailable" or not destination.exists():
        return destination
    try:
        existing = json.loads(destination.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return destination
    if not isinstance(existing, dict) or existing.get("status") != "passed":
        return destination
    return destination.with_name(
        f"{destination.stem}.unavailable-{result['run_id'][:8]}{destination.suffix}")


def relative_report(path: Path) -> str:
    try:
        return str(path.relative_to(ROOT))
    except ValueError:
        return path.name


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", action="append", choices=("all",) + STAGE_ORDER,
                        default=None, help="repeatable; defaults to all")
    parser.add_argument("--build-dir", default="build-release")
    parser.add_argument("--base-image-id",
                        default=os.environ.get("DREAMBLAST_BASE_IMAGE_ID", ""))
    parser.add_argument("--motion", default="build-phase30.1/guest/guest.bin")
    parser.add_argument("--tests", action="store_true",
                        help="build the release shape with BUILD_TESTING=ON and run the suites")
    parser.add_argument("--test-regex", default="",
                        help="CTest -R regex for the release-shape suite selection")
    parser.add_argument("--report", default=None)
    parser.add_argument("--artifacts", default=None)
    parser.add_argument("--observation", default=None)
    parser.add_argument("--timeout", type=int, default=3600)
    options = parser.parse_args()
    if not 1 <= options.timeout <= 7200:
        parser.error("--timeout must be between 1 and 7200 seconds")
    try:
        build_dir = resolved_workspace(options.build_dir)
        report_value = options.report or str(build_dir / "package-check.json")
        destination = report_destination(report_value, build_dir)
        artifacts_dir, observation = resolved_targets(options, build_dir)
        for label, candidate in (("report", destination), ("observation", observation)):
            if candidate == artifacts_dir or artifacts_dir in candidate.parents:
                raise DriverError(
                    "INVALID_METADATA",
                    f"the {label} path must not be inside the artifacts directory")
    except DriverError as error:
        print(f"FAIL: package lane {error.category} {sanitize(error)}")
        return 1
    requested = requested_stages(options.stage)
    result = run(options, requested, build_dir)
    destination = preserved_destination(destination, result)
    try:
        write_lane_report(destination, result)
    except (DriverError, OSError, common.Refusal) as error:
        print(f"FAIL: package lane report {error}", file=sys.stderr)
        return 1
    print(json.dumps(result, sort_keys=True))
    shown = relative_report(destination)
    if result["status"] == "passed":
        print(f"PASS: package lane passed {shown}")
        return 0
    if result["status"] == "unavailable":
        print(f"UNAVAILABLE: package lane unavailable {result['failure_category']} {shown}")
        return 77
    print(f"FAIL: package lane failed {result['failure_category']} {shown}")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
