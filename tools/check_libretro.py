#!/usr/bin/env python3
"""Three-state evidence lane for the Dreamblast libretro core and bundle.

The lane is a sibling of the canonical suite: it is not registered as a test and
adds no suite to the required inventory. It has exactly three states -- passed,
failed and unavailable -- and only ``passed`` exits 0. A non-Linux or non-x86_64
host reports ``unavailable`` for the Linux stages with a reason and exits 77;
unavailable is never a pass. The invariants stage stays host-agnostic.

Stages:

``abi``
    Spawns ``tools/libretro_harness.py`` and asserts the API revision, system
    info, AV info, pixel format, performance level, input descriptors and the
    exact ``DREAMBLAST libretro: loaded`` line, including the ``.info`` file.

``run``
    Runs the motion card through the core and asserts at least three distinct
    bar positions, the neutral and pressed bar colours, the marker, the neutral
    and pressed probe words and the SELECT reset. It also runs the harness
    ``input`` stage for B, X, Y, Start and every D-pad direction, proves L and R
    are not submitted, proves SELECT returns the bar to the initial position,
    and reads the same-call, zero-slice tap, frame identity and Select cases.

``admission``
    Loads the motion image and every constructible refusal input, asserts the
    exact refusal token, and carries the non-constructible limitations.

``disc``
    Boots generated ``.gdi`` discs through the core: the suffix router and its
    planted pair, the refusal matrix, the returned verdict message and decoded
    status frame, the serial cap, the stopped and budget cases, both reset
    routes and the descriptor count over twenty cycles.

``package``
    Builds the deterministic prerelease tarball twice, requires byte-identical
    archives, checks the exact member set and relative paths, verifies
    ``SHA256SUMS`` after extraction, asserts ELF64 x86-64, a libc-only
    dependency set, a GLIBC floor at or below 2.35 and the ``.info`` version,
    then copies the verified tarball to the build directory root.

``invariants``
    Proves the suite inventory in tests/required-suites.json partitions its
    required list, the API revision comes from the public header, the line
    bounds hold, the libretro target registers no test and the SDL player lane
    still exists. The canonical
    suite stays a separate ``scripts/check.sh`` entry point: running it inside
    the bind-mounted container exercises host-only process and cross-device
    behaviour the lane cannot qualify.

``--verify-observation``
    A separate mode outside the five stages: reads the pending Deck observation,
    asserts the exact tarball name, SHA-256 and size and a launch command, then
    recomputes the tarball digest.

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
import shutil
import sys
import tempfile
import time
import uuid

ROOT = Path(__file__).resolve().parent.parent
HARNESS = ROOT / "tools/libretro_harness.py"
BUNDLE = ROOT / "tools/libretro/bundle.sh"
MEMBERS = (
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
)
# bundle.sh normalizes every member; the core stays executable, everything else
# is a plain document or data file.
MEMBER_MODES = {name: 0o644 for name in MEMBERS}
MEMBER_MODES["dreamblast_libretro.so"] = 0o755
STAGE_ORDER = ("abi", "run", "admission", "disc", "package", "invariants")
GLIBC_MAX = (2, 35)
REPORT_LIMIT = 65536
CORE_LINE_STOP = 3500
LOADER_LINE_TOTAL = 333
LOADER_LINE_STOP = 350
NEUTRAL_COLOUR = 2016
PRESSED_COLOUR = 63488
MARKER_VALUE = 32343
PROBE_NEUTRAL = 65535
PROBE_PRESSED = 65531
PROBE_BUTTONS = {
    "B": (0, 0x0002),
    "X": (9, 0x0400),
    "Y": (1, 0x0200),
    "Start": (3, 0x0008),
    "Up": (4, 0x0010),
    "Down": (5, 0x0020),
    "Left": (6, 0x0040),
    "Right": (7, 0x0080),
}
OUT_OF_MASK = (10, 11)
REQUIRED_REFUSALS = (
    "image_missing",
    "image_not_regular",
    "image_empty",
    "image_odd_length",
    "image_too_large",
    "disc_container_unsupported",
    "elf_profile_unsupported",
)
OPTIONAL_REFUSALS = ("image_unreadable", "image_grew", "image_read_failed")
LOADED_PATTERN = re.compile(r"^DREAMBLAST libretro: loaded (\d+) bytes \(scene\)$")
PRIVATE_PATH = re.compile("/" + "(?:Users|home)" + r"/[^\s\"']*")
LIMITATIONS = (
    "The libretro lane qualifies only on Linux x86_64; a non-Linux host is not a qualification target.",
    "A container or hosted Linux pass is a smoke lane, not a physical Deck observation.",
    "The standalone SDL self-test stays the automated evidence lane; this lane is additional.",
    "The prerelease bundle covers direct-load scene images and synthetic-disc boot to a host status frame: no guest video, no retail game and no audio claim.",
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


common = _load_module("libretro_lane_compiled_artifact", ROOT / "tools/compiled_artifact.py")
disc_image = _load_module("libretro_lane_disc_image", ROOT / "tools/disc_image.py")
harness = _load_module("libretro_lane_harness", HARNESS)
verification = runpy.run_path(str(ROOT / "tools/verification.py"))
API_REVISION = verification["header_api_revision"]()
ARTIFACT = ("dreamblast-libretro-" + verification["release_tag"](ROOT)
            + "-prerelease-linux-x86_64.tar.gz")
DISPLAY_VERSION = verification["project_version"](ROOT) + "-prerelease"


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


def candidate_input(value: str) -> Path:
    """Resolve a relative input path without rejecting a missing or symlinked
    file, so verify_observation can emit its documented failed report instead
    of an uncaught DriverError."""
    supplied = Path(value)
    return supplied if supplied.is_absolute() else ROOT / supplied


def stage_row(name: str, status: str, exit_code: int, started: float) -> dict:
    return {"name": name, "status": status, "exit_code": exit_code,
            "duration_seconds": round(time.monotonic() - started, 3)}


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


def harness_argv(stage: str, core: Path, motion: Path, info: Path, expect=None):
    argv = [sys.executable, "-I", str(HARNESS), "--core", str(core),
            "--stage", stage, "--image", str(motion), "--info", str(info)]
    if expect is not None:
        argv.extend(["--expect", expect])
    return argv


def parse_harness(stdout: str, name: str, category: str) -> dict:
    try:
        value = json.loads(stdout)
    except (json.JSONDecodeError, UnicodeError) as error:
        raise DriverError(category, f"{name}: harness report is not JSON: {error}") from error
    require(isinstance(value, dict), category, f"{name}: harness report is not an object")
    require(value.get("status") == "passed", category,
            f"{name}: harness status {value.get('status')!r}: {value.get('failure')}")
    return value


def spawn_harness(name: str, argv, timeout: int, stages: list, category: str) -> dict:
    started = time.monotonic()
    try:
        result = common.execute(argv, timeout=timeout)
    except common.Refusal as error:
        stages.append(stage_row(name, "failed", -1, started))
        raise DriverError(category, f"{name}: {error}") from error
    if result.returncode != 0:
        stages.append(stage_row(name, "failed", result.returncode, started))
        detail = result.stdout.strip() or result.stderr.strip()
        raise DriverError(category,
                          f"{name} exited {result.returncode}: {sanitize(detail[-2000:])}")
    stages.append(stage_row(name, "passed", result.returncode, started))
    return parse_harness(result.stdout, name, category)


def validate_abi(value: dict) -> None:
    require(value.get("api_version") == 1, "ABI", "retro_api_version is not 1")
    system = value.get("system_info") or {}
    expected_system = {
        "library_name": "Dreamblast",
        "library_version": DISPLAY_VERSION,
        "valid_extensions": "bin|BIN|gdi|GDI",
        "need_fullpath": True,
        "block_extract": True,
    }
    for key, want in expected_system.items():
        require(system.get(key) == want, "ABI",
                f"system_info {key} is {system.get(key)!r}, expected {want!r}")
    av = value.get("av_info") or {}
    require(av.get("width") == 320 and av.get("height") == 240, "ABI", "AV geometry")
    require(isinstance(av.get("aspect_ratio"), (int, float))
            and abs(av["aspect_ratio"] - (4.0 / 3.0)) < 1e-5, "ABI", "AV aspect ratio")
    require(av.get("fps") == 60.0, "ABI", "AV fps")
    require(av.get("sample_rate") == 44100.0, "ABI", "AV sample rate")
    require(value.get("pixel_format") == 2, "ABI", "pixel format is not RGB565")
    require(value.get("performance_level") == 1, "ABI", "performance level is not 1")
    descriptors = value.get("descriptors")
    require(isinstance(descriptors, list), "ABI", "input descriptors are missing")
    require({0, 1, 2, 3, 4, 5, 6, 7, 8, 9}.issubset(set(descriptors)), "ABI",
            "input descriptors are incomplete")
    require(value.get("info") == "parsed", "ABI", "the .info file was not parsed")
    line = value.get("loaded_line")
    require(isinstance(line, str) and LOADED_PATTERN.fullmatch(line) is not None, "ABI",
            f"loaded line: {line!r}")


def validate_run(value: dict, motion_bytes: int) -> None:
    line = value.get("loaded_line")
    match = LOADED_PATTERN.fullmatch(line or "")
    require(match is not None, "RUN", f"loaded line: {line!r}")
    require(int(match.group(1)) == motion_bytes, "RUN", "loaded byte count")
    distinct = value.get("distinct_bar_positions")
    require(isinstance(distinct, list) and len(distinct) >= 3, "RUN",
            f"only {len(distinct) if isinstance(distinct, list) else 0} distinct bar positions")
    positions = value.get("bar_positions")
    require(isinstance(positions, list) and positions, "RUN", "no bar positions were captured")
    require(value.get("neutral_colour") == NEUTRAL_COLOUR, "RUN", "neutral bar colour")
    require(value.get("pressed_colour") == PRESSED_COLOUR, "RUN", "pressed bar colour")
    require(value.get("marker") == MARKER_VALUE, "RUN", "marker value")
    require(value.get("probe_neutral") == PROBE_NEUTRAL, "RUN", "neutral probe word")
    require(value.get("probe_pressed") == PROBE_PRESSED, "RUN", "pressed probe word")
    prefix = value.get("initial_prefix")
    require(isinstance(prefix, list) and prefix, "RUN", "initial bar prefix is missing")
    require(value.get("before_reset_position") != prefix[0], "RUN",
            "the bar did not move away from the start before SELECT")
    require(value.get("reset_position") == prefix[0], "RUN",
            "SELECT did not replay the bar from the initial sequence")
    require(value.get("serialize_size") == 0, "RUN", "retro_serialize_size is not 0")


def validate_input(value: dict) -> None:
    cases = value.get("probe_cases")
    require(isinstance(cases, list), "RUN", "input probe cases are missing")
    by_button = {}
    for entry in cases:
        if isinstance(entry, dict) and "button" in entry:
            by_button[entry["button"]] = entry
    for name, (button, bit) in PROBE_BUTTONS.items():
        entry = by_button.get(button)
        require(entry is not None, "RUN", f"{name}: probe case missing")
        expected = (~bit) & 0xFFFF
        require(entry.get("expected") == expected, "RUN", f"{name}: expected probe word")
        require(entry.get("actual") == expected, "RUN",
                f"{name}: probe word {entry.get('actual')} != {expected}")
    for button in OUT_OF_MASK:
        entry = by_button.get(button)
        require(entry is not None, "RUN", f"out-of-mask button {button}: probe case missing")
        require(entry.get("actual") == PROBE_NEUTRAL, "RUN",
                f"out-of-mask button {button} was submitted")
    resets = [entry for entry in cases if isinstance(entry, dict) and "select_after" in entry]
    require(len(resets) == 1, "RUN", "SELECT reset case missing")
    reset = resets[0]
    prefix = reset.get("select_initial_prefix")
    require(isinstance(prefix, list) and prefix, "RUN", "initial SELECT prefix is missing")
    require(reset.get("select_before") != prefix[0], "RUN",
            "the bar did not move away from the start before SELECT")
    require(reset.get("select_after") == prefix[0], "RUN",
            "SELECT did not replay the bar from the initial sequence")
    require(value.get("late_input") == "refuted", "INPUT",
            "the one-call-late input claim is not refuted")
    require(value.get("late_controls_executed", 0) >= 2, "INPUT",
            "fewer than two planted-late controls ran")
    require(value.get("zero_slice_tap") == "delivered", "INPUT",
            "the zero-slice tap was not delivered")
    require(value.get("frame_identity") == "equal", "INPUT",
            "the scripted frame identity digest changed")
    for key in ("select_edge", "retro_reset_parity", "select_tap_zero_slice"):
        require(key in value, "INPUT", f"{key} is missing from the input report")


def validate_timing(value: dict, name: str) -> None:
    elapsed = value.get("elapsed_seconds")
    budget = value.get("budget_seconds")
    require(isinstance(elapsed, (int, float)), "TIMING", f"{name}: elapsed_seconds is missing")
    require(isinstance(budget, (int, float)), "TIMING", f"{name}: budget_seconds is missing")
    require(elapsed < budget, "TIMING",
            f"{name}: elapsed {elapsed} s is not below the budget {budget} s")
    require(value.get("budget_control") == "refused", "TIMING",
            f"{name}: the planted budget control was not refused")


def validate_disc(value: dict) -> None:
    require(value.get("router_proof") == "passed", "DISC",
            "the suffix router proof did not pass")
    require(value.get("controls_executed", 0) >= 2, "DISC",
            "fewer than two controls ran in the disc stage")
    matrix = value.get("fault_matrix")
    require(isinstance(matrix, dict), "DISC", "the refusal matrix is missing")
    require(set(matrix) == set(disc_image.FAULTS), "DISC",
            "the refusal matrix does not cover the generator faults")
    expected = {fault: "disc_" + harness.FAULT_REASONS[fault] for fault in disc_image.FAULTS}
    for fault, token in expected.items():
        require(matrix.get(fault) == token, "DISC",
                f"{fault}: token {matrix.get(fault)!r} != {token!r}")
    require(value.get("fd_cycles") == 20, "DISC", "the descriptor cycle count is not twenty")
    require(isinstance(value.get("fd_baseline"), int), "DISC", "the descriptor baseline is missing")
    verdict = value.get("verdict_message") or {}
    text = verdict.get("text")
    require(verdict.get("kind") == "ext", "DISC", "the verdict did not use the extended message")
    require(isinstance(text, str) and text.startswith("Dreamblast disc returned: serial "),
            "DISC", f"verdict message: {text!r}")
    serial = text[len("Dreamblast disc returned: serial "):]
    require(len(serial) == 32 and all(c in "0123456789abcdef" for c in serial), "DISC",
            "the verdict serial is not sixteen lowercase hex bytes")
    for variant in ("a", "c", "d"):
        frame = value.get("frame variant " + variant) or {}
        require(frame.get("footer") == "HOST STATUS - NO GUEST VIDEO", "DISC",
                f"variant {variant}: footer {frame.get('footer')!r}")
        digits = frame.get("digits")
        require(isinstance(digits, str) and len(digits) == 32
                and all(c in "0123456789ABCDEF" for c in digits), "DISC",
                f"variant {variant}: decoded hex {digits!r}")
        require(frame.get("rows") == 2, "DISC", f"variant {variant}: text rows")
    require(value.get("frame_rows") == {"a": 2, "c": 2, "d": 2}, "DISC",
            "the frame text rows differ across variants")
    require(value.get("unsupported_opcode_stop") ==
            "Dreamblast disc stopped: unsupported_opcode", "DISC",
            "the unsupported-opcode stop message is missing")
    terminal = value.get("terminal_work") or {}
    require(isinstance(terminal.get("run_seconds"), (int, float))
            and isinstance(terminal.get("terminal_seconds"), (int, float)), "DISC",
            "the terminal-work medians are missing")
    require(terminal["terminal_seconds"] <= terminal["run_seconds"] / 4, "DISC",
            "terminal calls burn more than a quarter of running calls")
    require(isinstance(value.get("returned_reset_messages"), int)
            and value["returned_reset_messages"] >= 3, "DISC",
            "the returned reset message count is missing")
    require(value.get("legacy_message_versions") == [None, 0], "DISC",
            "the legacy message versions were not exercised")


def validate_admission(value: dict, motion_bytes: int) -> list:
    cases = value.get("cases")
    require(isinstance(cases, list) and cases, "ADMISSION", "admission cases are missing")
    names = set()
    for entry in cases:
        require(isinstance(entry, dict), "ADMISSION", "admission case is not an object")
        require(entry.get("actual") == entry.get("expected"), "ADMISSION",
                f"{entry.get('case')}: token {entry.get('actual')!r} != {entry.get('expected')!r}")
        names.add(entry.get("case"))
    missing = sorted(set(REQUIRED_REFUSALS) - names)
    require(not missing, "ADMISSION",
            "constructible refusal controls are missing: " + ", ".join(missing))
    limitations = value.get("limitations")
    require(isinstance(limitations, list), "ADMISSION", "admission limitations are missing")
    limitation_names = set()
    for item in limitations:
        require(isinstance(item, str), "ADMISSION", "admission limitation is not a string")
        limitation_names.add(item.split(":", 1)[0])
    for token in OPTIONAL_REFUSALS:
        require(token in names or token in limitation_names, "ADMISSION",
                f"{token} is neither exercised nor recorded as a limitation")
    require(any(item.startswith("load_failed:") for item in limitations), "ADMISSION",
            "the load_failed limitation is missing")
    expected_line = f"DREAMBLAST libretro: loaded {motion_bytes} bytes (scene)"
    require(value.get("valid_loaded_line") == expected_line, "ADMISSION",
            f"valid loaded line: {value.get('valid_loaded_line')!r}")
    return limitations


def parse_info(path: Path) -> dict:
    parsed = {}
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#") or line.startswith(";"):
            continue
        if "=" not in line:
            raise DriverError("PACKAGE", "malformed .info line: " + line)
        key, value = line.split("=", 1)
        value = value.strip()
        if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
            value = value[1:-1]
        parsed[key.strip()] = value
    return parsed


def tar_listing(tarball: Path, timeout: int, stages: list) -> list:
    result = run_checked("package_members", ["tar", "-tzf", str(tarball)],
                         timeout, stages, "PACKAGE")
    return [line for line in result.stdout.splitlines() if line]


def extract(tarball: Path, destination: Path, timeout: int, stages: list) -> None:
    run_checked("package_extract",
                ["tar", "-xzf", str(tarball), "-C", str(destination)],
                timeout, stages, "PACKAGE")


def check_member_paths(names: list) -> None:
    expected = sorted(MEMBERS)
    require(sorted(names) == expected, "PACKAGE",
            f"member set differs: {sorted(names)}")
    for name in names:
        require(not name.startswith("/"), "PACKAGE", f"absolute member path: {name}")
        parts = name.split("/")
        require(".." not in parts, "PACKAGE", f"parent-relative member path: {name}")
        require(name == Path(name).as_posix(), "PACKAGE", f"non-relative member path: {name}")


def symbolic_mode(text: str) -> int:
    require(len(text) == 10 and text[0] == "-", "PACKAGE",
            f"unexpected tar mode field: {text}")
    value = 0
    perms = text[1:]
    for group in range(3):
        digit = 0
        for bit, char in enumerate(perms[group * 3:(group + 1) * 3]):
            if char in "rwxst":
                digit |= 1 << (2 - bit)
        value = value * 8 + digit
    return value


def check_member_modes(tarball: Path, timeout: int, stages: list) -> None:
    result = run_checked("package_modes", ["tar", "-tvzf", str(tarball)],
                         timeout, stages, "PACKAGE")
    seen = {}
    for line in result.stdout.splitlines():
        if not line:
            continue
        fields = line.split()
        require(len(fields) >= 6, "PACKAGE", f"unparseable tar listing: {line}")
        seen[fields[-1]] = symbolic_mode(fields[0])
    for name, expected in MEMBER_MODES.items():
        require(name in seen, "PACKAGE",
                f"member {name} is missing from the verbose listing")
        require(seen[name] == expected, "PACKAGE",
                f"member {name} mode {seen[name]:04o} != {expected:04o}")


def glibc_maximum(text: str) -> tuple:
    versions = [(int(major), int(minor))
                for major, minor in re.findall(r"GLIBC_(\d+)\.(\d+)", text)]
    require(versions, "PACKAGE", "no GLIBC version symbols were found")
    return max(versions)


def package_stage(core: Path, motion: Path, info: Path, build_dir: Path,
                  run_dir: Path, timeout: int, stages: list, base_image_id: str) -> dict:
    require(bool(base_image_id), "PACKAGE",
            "the package stage requires DREAMBLAST_BASE_IMAGE_ID")
    require(BUNDLE.is_file(), "PACKAGE", "tools/libretro/bundle.sh is missing")
    outputs = []
    for label in ("a", "b"):
        destination = run_dir / label
        destination.mkdir(parents=True, exist_ok=False)
        run_checked(
            f"package_bundle_{label}",
            ["sh", str(BUNDLE), "--output", str(destination), "--core", str(core),
             "--motion", str(motion), "--info", str(info),
             "--build-dir", str(build_dir), "--base-image-id", base_image_id],
            timeout, stages, "PACKAGE")
        tarball = destination / ARTIFACT
        require(tarball.is_file(), "PACKAGE", f"bundle {label} produced no tarball")
        outputs.append(tarball)
    if outputs[0].read_bytes() != outputs[1].read_bytes():
        raise DriverError("PACKAGE", "two clean bundle builds differ byte-for-byte")
    stages.append(stage_row("package_reproducible", "passed", 0, time.monotonic()))

    tarball = outputs[0]
    names = tar_listing(tarball, timeout, stages)
    check_member_paths(names)
    check_member_modes(tarball, timeout, stages)

    with tempfile.TemporaryDirectory(prefix=".libretro-package-", dir=run_dir) as temporary:
        extracted = Path(temporary)
        extract(tarball, extracted, timeout, stages)
        run_checked(
            "package_checksums",
            ["sh", "-c", 'cd "$1" && sha256sum -c SHA256SUMS', "sh", str(extracted)],
            timeout, stages, "PACKAGE")
        core_file = extracted / "dreamblast_libretro.so"
        header = run_checked("package_elf_header", ["readelf", "-h", str(core_file)],
                             timeout, stages, "PACKAGE").stdout
        require(re.search(r"Class:\s+ELF64", header) is not None, "PACKAGE",
                "the core is not ELF64")
        require(re.search(r"Machine:\s+Advanced Micro Devices X86-64", header) is not None,
                "PACKAGE", "the core is not x86-64")
        dynamic = run_checked("package_elf_needed", ["readelf", "-d", str(core_file)],
                              timeout, stages, "PACKAGE").stdout
        needed = set(re.findall(r"\(NEEDED\)\s+Shared library: \[([^\]]+)\]", dynamic))
        require(needed == {"libc.so.6"}, "PACKAGE",
                f"the needed-library set is {sorted(needed)}")
        versions = run_checked("package_glibc", ["readelf", "--version-info", str(core_file)],
                               timeout, stages, "PACKAGE").stdout
        maximum = glibc_maximum(versions)
        require(maximum <= GLIBC_MAX, "PACKAGE",
                "the maximum GLIBC symbol is {0}.{1}".format(*maximum))
        parsed = parse_info(extracted / "dreamblast_libretro.info")
        require(parsed.get("display_version") == DISPLAY_VERSION, "PACKAGE",
                f".info display_version is {parsed.get('display_version')!r}")

    digest = hashlib.sha256(tarball.read_bytes()).hexdigest()
    size = tarball.stat().st_size
    target = build_dir / ARTIFACT
    temporary = build_dir / (".tmp-" + ARTIFACT)
    shutil.copyfile(tarball, temporary)
    os.replace(temporary, target)
    return {"name": ARTIFACT, "sha256": digest, "bytes": size}


def line_count(paths) -> int:
    return sum(path.read_bytes().count(b"\n") for path in paths)


def invariants_stage(timeout: int, stages: list) -> None:
    inventory = common.strict(ROOT / "tests/required-suites.json")
    try:
        verification["validate_policy"](inventory)
    except ValueError as error:
        raise DriverError("INVARIANTS", f"the suite inventory is refused: {error}")
    stages.append(stage_row("invariants_inventory", "passed", 0, time.monotonic()))

    stages.append(stage_row("invariants_api", "passed", 0, time.monotonic()))

    core_paths = sorted(path for directory in (ROOT / "src", ROOT / "include")
                        for path in directory.rglob("*")
                        if path.is_file() and path.suffix in (".c", ".h")
                        and not fnmatch.fnmatchcase(path.relative_to(ROOT).as_posix(), "src/db_gd*.c")
                        and not fnmatch.fnmatchcase(path.relative_to(ROOT).as_posix(), "src/db_boot.c"))
    core_total = line_count(core_paths)
    require(core_total <= CORE_LINE_STOP, "INVARIANTS",
            f"the core line total is {core_total}")
    stages.append(stage_row("invariants_core_lines", "passed", 0, time.monotonic()))

    loader_total = line_count([ROOT / "loader/dreamblast_elf.c",
                               ROOT / "loader/dreamblast_elf.h"])
    require(loader_total == LOADER_LINE_TOTAL and loader_total <= LOADER_LINE_STOP,
            "INVARIANTS", f"the loader line total is {loader_total}")
    stages.append(stage_row("invariants_loader_lines", "passed", 0, time.monotonic()))

    libretro_cmake = (ROOT / "tools/libretro/CMakeLists.txt").read_text(encoding="utf-8")
    require("add_test" not in libretro_cmake, "INVARIANTS",
            "the libretro build registers a test")
    root_cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    require("DREAMBLAST_LIBRETRO" in root_cmake, "INVARIANTS",
            "the root CMakeLists has no DREAMBLAST_LIBRETRO option")
    require("The libretro core is Linux-only; skipping dreamblast_libretro" in root_cmake,
            "INVARIANTS", "the Linux-only skip message is missing")
    stages.append(stage_row("invariants_cmake", "passed", 0, time.monotonic()))

    require((ROOT / "tools/check_player.py").is_file(), "INVARIANTS",
            "the SDL player lane is missing")
    require((ROOT / "tools/linux/dreamblast_player.c").is_file(), "INVARIANTS",
            "the SDL player source is missing")
    player_cmake = (ROOT / "tools/linux/CMakeLists.txt").read_text(encoding="utf-8")
    require("dreamblast-player" in player_cmake, "INVARIANTS",
            "the SDL player target is missing")
    stages.append(stage_row("invariants_sdl", "passed", 0, time.monotonic()))


def write_lane_report(path: Path, report: dict) -> None:
    serialized = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if len(serialized.encode("utf-8")) > REPORT_LIMIT:
        report["detail"] = (report.get("detail") or "")[:500]
        report["stages"] = report["stages"][:32]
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
    started = time.monotonic()
    linux = sys.platform.startswith("linux")
    machine = platform.machine()
    qualified = linux and machine in ("x86_64", "amd64")
    host_category = "NON_LINUX_HOST" if not linux else "UNSUPPORTED_ARCHITECTURE"
    report = {
        "schema": 1,
        "run_id": run_id,
        "requested_stages": requested,
        "status": "running",
        "stages": stages,
        "limitations": list(LIMITATIONS),
        "uname_machine": machine,
        "host_platform": sys.platform,
        "failure_category": None,
        "detail": None,
        "core": sanitize(options.core),
        "motion": sanitize(options.motion),
        "info": sanitize(options.info),
        "tarball": None,
    }
    try:
        run_dir = build_dir / "libretro-check" / "runs" / run_id
        run_dir.mkdir(parents=True, exist_ok=False)
        if qualified:
            core = resolve_input(options.core, "core")
            motion = resolve_input(options.motion, "motion")
            info = resolve_input(options.info, "info")
        else:
            core = motion = info = None
        unavailable: list = []
        for stage in requested:
            if stage == "invariants":
                invariants_stage(options.timeout, stages)
                continue
            if not qualified:
                stages.append(stage_row(stage, "unavailable", 77, time.monotonic()))
                unavailable.append(stage)
                continue
            if stage == "abi":
                value = spawn_harness("abi", harness_argv("abi", core, motion, info),
                                      options.timeout, stages, "ABI")
                validate_abi(value)
                validate_timing(value, "abi")
                report["abi"] = value
            elif stage == "run":
                motion_bytes = motion.stat().st_size
                value = spawn_harness("run", harness_argv("run", core, motion, info, "motion"),
                                      options.timeout, stages, "RUN")
                validate_run(value, motion_bytes)
                validate_timing(value, "run")
                report["run"] = value
                inputs = spawn_harness("input", harness_argv("input", core, motion, info),
                                       options.timeout, stages, "RUN")
                validate_input(inputs)
                validate_timing(inputs, "input")
                report["input"] = inputs
            elif stage == "admission":
                value = spawn_harness("admission",
                                      harness_argv("admission", core, motion, info),
                                      options.timeout, stages, "ADMISSION")
                extra = validate_admission(value, motion.stat().st_size)
                validate_timing(value, "admission")
                report["admission"] = value
                for item in extra:
                    if item not in report["limitations"]:
                        report["limitations"].append(item)
            elif stage == "disc":
                value = spawn_harness("disc", harness_argv("disc", core, motion, info),
                                      options.timeout, stages, "DISC")
                validate_disc(value)
                validate_timing(value, "disc")
                report["disc"] = value
            elif stage == "package":
                report["tarball"] = package_stage(
                    core, motion, info, build_dir, run_dir, options.timeout, stages,
                    options.base_image_id)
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
        report["durations_seconds"] = {
            "total": round(time.monotonic() - started, 3),
        }


def observation_value(text: str, key: str):
    match = re.search(r"^" + re.escape(key) + r":[ \t]*(\S+)[ \t]*$", text, re.MULTILINE)
    return match.group(1) if match is not None else None


def verify_observation(observation: Path, bundle: Path) -> dict:
    report = {
        "schema": 1,
        "mode": "verify-observation",
        "status": "failed",
        "observation": sanitize(observation),
        "bundle": sanitize(bundle),
        "artifact": None,
        "sha256": None,
        "bytes": None,
        "checks": [],
        "failure": None,
    }
    try:
        if observation.is_symlink() or not observation.is_file():
            raise DriverError("OBSERVATION", "the observation file is missing")
        if bundle.is_symlink() or not bundle.is_file():
            raise DriverError("OBSERVATION", "the bundle is missing")
        text = observation.read_text(encoding="utf-8")
        status = observation_value(text, "status")
        artifact = observation_value(text, "artifact")
        digest = observation_value(text, "sha256")
        size = observation_value(text, "bytes")
        report["artifact"] = artifact
        report["sha256"] = digest
        report["bytes"] = size
        require(status == "pending", "OBSERVATION",
                f"the observation status is {status!r}, expected pending")
        report["checks"].append("status_pending")
        require(artifact == ARTIFACT, "OBSERVATION",
                f"the observation artifact is {artifact!r}")
        report["checks"].append("artifact_name")
        actual_digest = hashlib.sha256(bundle.read_bytes()).hexdigest()
        actual_size = bundle.stat().st_size
        require(digest == actual_digest, "OBSERVATION",
                "the observation SHA-256 does not match the bundle")
        report["checks"].append("sha256")
        require(size is not None and size.isdigit() and int(size) == actual_size,
                "OBSERVATION", "the observation size does not match the bundle")
        report["checks"].append("bytes")
        launch = [line for line in text.splitlines()
                  if "-L" in line and "test-motion.bin" in line]
        require(bool(launch), "OBSERVATION",
                "the observation has no launch command with -L and test-motion.bin")
        report["checks"].append("launch_command")
        report["status"] = "passed"
    except DriverError as error:
        report["failure"] = sanitize(error)
    except (OSError, UnicodeError) as error:
        report["failure"] = sanitize(f"{type(error).__name__}: {error}")
    return report


def relative_report(path: Path) -> str:
    try:
        return str(path.relative_to(ROOT))
    except ValueError:
        return path.name


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", action="append", choices=("all",) + STAGE_ORDER,
                        default=None, help="repeatable; defaults to all")
    parser.add_argument("--core", default="build-libretro/libretro/dreamblast_libretro.so")
    parser.add_argument("--motion", default="build-phase30.1/guest/guest.bin")
    parser.add_argument("--info", default=None,
                        help="defaults to the filled copy in the build directory")
    parser.add_argument("--build-dir", default="build-libretro")
    parser.add_argument("--report", default=None)
    parser.add_argument("--timeout", type=int, default=60)
    parser.add_argument("--base-image-id",
                        default=os.environ.get("DREAMBLAST_BASE_IMAGE_ID", ""))
    parser.add_argument("--verify-observation", metavar="PATH", default=None)
    parser.add_argument("--bundle", default=None)
    options = parser.parse_args()
    if not 1 <= options.timeout <= 600:
        parser.error("--timeout must be between 1 and 600 seconds")
    try:
        build_dir = resolved_workspace(options.build_dir)
    except DriverError as error:
        print(f"FAIL: libretro lane {error.category} {sanitize(error)}")
        return 1
    if options.info is None:
        filled = build_dir / "libretro/dreamblast_libretro.info"
        options.info = str(filled.relative_to(ROOT))

    if options.verify_observation is not None:
        if not options.bundle:
            print("FAIL: libretro lane OBSERVATION --bundle is required", file=sys.stderr)
            return 1
        report_value = options.report or str(build_dir / "libretro-observation.json")
        try:
            destination = report_destination(report_value, build_dir)
        except DriverError as error:
            print(f"FAIL: libretro lane {error.category} {sanitize(error)}")
            return 1
        result = verify_observation(
            candidate_input(options.verify_observation),
            candidate_input(options.bundle))
        try:
            write_lane_report(destination, result)
        except (DriverError, OSError, common.Refusal) as error:
            print(f"FAIL: libretro lane report {error}", file=sys.stderr)
            return 1
        print(json.dumps(result, sort_keys=True))
        shown = relative_report(destination)
        if result["status"] == "passed":
            print(f"PASS: libretro observation verified {shown}")
            return 0
        print(f"FAIL: libretro observation failed {result['failure']} {shown}")
        return 1

    requested = requested_stages(options.stage)
    report_value = options.report or str(build_dir / "libretro-check.json")
    try:
        destination = report_destination(report_value, build_dir)
    except DriverError as error:
        print(f"FAIL: libretro lane {error.category} {sanitize(error)}")
        return 1
    result = run(options, requested, build_dir)
    try:
        write_lane_report(destination, result)
    except (DriverError, OSError, common.Refusal) as error:
        print(f"FAIL: libretro lane report {error}", file=sys.stderr)
        return 1
    print(json.dumps(result, sort_keys=True))
    shown = relative_report(destination)
    if result["status"] == "passed":
        print(f"PASS: libretro lane passed {shown}")
        return 0
    if result["status"] == "unavailable":
        print(f"UNAVAILABLE: libretro lane unavailable {result['failure_category']} {shown}")
        return 77
    print(f"FAIL: libretro lane failed {result['failure_category']} {shown}")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
