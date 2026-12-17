#!/usr/bin/env python3
"""Build and exercise the direct-load scene player, and validate its evidence.

The lane is a sibling of the canonical suite: it is not registered as a test and
adds no suite to the required inventory. It has exactly three states -- passed,
failed and unavailable -- and only ``passed`` exits 0. A non-Linux host reports
``unavailable`` with a reason and exits 77; unavailable is never a pass.

On Linux the build stage configures and builds the optional player target, then
configures a second directory with SDL2 disabled and proves the target is
absent. The positive stage generates the reviewed test card, the independent
oracle and the interactive fixture, runs the frame proof twice in separate
processes and requires byte-identical reports, and runs the input proof. The
controls stage runs every named negative control and asserts its exact exit code
and stable token; a nonzero exit alone is not a pass. The invariants stage
proves the committed-range host-only boundary against --base and runs the
canonical check.

Standard library only. Writes stay inside the chosen build directory: the lane
report and run artifacts live there, and the canonical check is pointed at a
build directory inside it and runs the portable tier.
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
import sys
import time
import uuid

ROOT = Path(__file__).resolve().parent.parent
FRAME_BYTES = 153600
FRAME_WIDTH = 320
FRAME_HEIGHT = 240
FRAME_STRIDE = 640
FRAME_FORMAT = 1
SOURCE_REVISION = 38405
FRAME_WORK = 153641
NEUTRAL_WORK = 1597
PRESSED_WORK = 2698
CARD_BYTES = 284
INTERACTIVE_BYTES = 484
IMAGE_MAX = 65536
REPORT_LIMIT = 65536
CORE_LINE_STOP = 3500
LOADER_LINE_TOTAL = 333
LOADER_LINE_STOP = 350
SUITE_TOTAL = 85
SUITE_PORTABLE = 63
SUITE_LOCAL = 22
SCENE_PROFILE = "dreamcast-direct-load-scene"
CANONICAL_TIMEOUT = 600
CANONICAL_TIER = "portable"

FRAME_KEYS = {
    "schema", "mode", "status", "build_id", "api_revision", "sdl2_version",
    "profile", "image_bytes", "oracle_bytes", "work", "stop", "retired",
    "cumulative_retired", "frame_bytes", "frame_width", "frame_height",
    "frame_stride", "frame_format", "source_revision", "oracle_match",
    "reset_count", "reset_generation", "reset_replay",
    "reset_before_load_refused", "viewport_x", "viewport_y", "viewport_width",
    "viewport_height", "cadence_cap_ms", "cadence_max_slices",
    "cadence_steps_zero", "cadence_steps_one_period", "cadence_steps_at_cap",
    "observations", "failures",
}
INPUT_KEYS = {
    "schema", "mode", "status", "build_id", "api_revision", "sdl2_version",
    "profile", "image_bytes", "neutral_work", "pressed_work", "input_effect",
    "reset_replay", "unknown_bit_refused", "mapping_ok", "reset_count",
    "reset_generation", "observations", "failures",
}
FRAME_OBSERVATIONS = (
    "reset_before_load", "descriptor", "oracle_match", "reset_replay",
    "viewport", "cadence_zero", "cadence_one_period", "cadence_at_cap",
    "cadence_non_budget_stops",
)
INPUT_OBSERVATIONS = (
    "input_effect", "reset_replay", "unknown_bit_refused", "mapping_ok",
)
CONTROL_NAMES = (
    "missing", "unreadable", "non_regular", "empty", "odd_length", "oversized",
    "truncated", "oracle_missing", "oracle_empty", "oracle_too_large",
    "oracle_length", "malformed_elf", "unknown_profile",
    "profile_format_mismatch", "disc_extension", "no_display", "wrong_oracle",
    "no_output", "unsupported_frame", "reset_before_load", "unknown_input_bit",
    "timeout", "report_write_failure", "report_exists", "frame_out_exists",
    "digest_mismatch", "digest_match", "frame_out_match", "version", "help",
)
LIMITATIONS = (
    "The player lane qualifies only on Linux x86_64; a non-Linux host is not a qualification target.",
    "A hosted Linux pass is a smoke lane, not a physical Deck observation.",
    "The canonical suite stays unchanged; the player is a sibling evidence lane.",
)

TOKEN_LINE = re.compile(
    r"^dreamblast-player: ([a-z][a-z0-9_]*)(?: offset=0x([0-9a-f]+))?$",
    re.MULTILINE)
BASE_REF = re.compile(r"[0-9A-Za-z][0-9A-Za-z._/-]*")
BUILD_ID = re.compile(r"dreamblast-[0-9a-f]{64}")
VERSION = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+")
PRIVATE_PATH = re.compile("/" + "(?:Users|home)" + r"/[^\s\"']*")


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


common = _load_module("player_lane_compiled_artifact", ROOT / "tools/compiled_artifact.py")
verification = runpy.run_path(str(ROOT / "tools/verification.py"))
API_REVISION = verification["header_api_revision"]()


def sanitize(value: object) -> str:
    text = str(value)
    text = text.replace(str(ROOT), "<workspace>")
    text = PRIVATE_PATH.sub("<path>", text)
    return text[:2000]


def is_integer(value: object) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def resolved_path(path: Path, message: str) -> Path:
    # Path.resolve() raises RuntimeError (not OSError) for a symlink loop on
    # supported interpreters before 3.13; keep that on the driver failure path.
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


def workspace(value: str) -> Path:
    candidate = resolved_workspace(value)
    candidate.mkdir(parents=True, exist_ok=True)
    return candidate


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


def resolve_player(value: str) -> Path:
    supplied = Path(value)
    candidate = supplied if supplied.is_absolute() else ROOT / supplied
    if not candidate.is_file():
        raise DriverError("PLAYER", "the supplied player is not a regular file")
    return candidate


def stage_row(name: str, status: str, exit_code: int, started: float) -> dict:
    return {"name": name, "status": status, "exit_code": exit_code,
            "duration_seconds": round(time.monotonic() - started, 3)}


def control_row(name: str, result: str, exit_code: int, token: str) -> dict:
    return {"name": name, "result": result, "exit_code": exit_code, "token": token}


def execute_bounded(argv, timeout):
    try:
        return common.execute(argv, timeout=timeout)
    except common.Refusal:
        return None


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


def run_expected_failure(name: str, argv, timeout: int, stages: list, category: str):
    started = time.monotonic()
    try:
        result = common.execute(argv, timeout=timeout)
    except common.Refusal as error:
        stages.append(stage_row(name, "failed", -1, started))
        raise DriverError(category, f"{name}: {error}") from error
    if result.returncode == 0:
        stages.append(stage_row(name, "failed", result.returncode, started))
        raise DriverError(category, f"{name} unexpectedly succeeded")
    stages.append(stage_row(name, "passed", result.returncode, started))
    return result


def observed_token(stderr: str):
    match = TOKEN_LINE.search(stderr or "")
    if match is None:
        return None, None
    return match.group(1), match.group(2)


def expect_exit(result, code: int, token: str, offset: str | None = None):
    if result is None:
        return "unexpected", -1, "harness_error"
    observed, observed_offset = observed_token(result.stderr)
    matched = result.returncode == code and observed == token and \
        (offset is None or observed_offset == offset)
    return ("expected" if matched else "unexpected", result.returncode,
            observed if observed is not None else "missing_token")


def read_report(path: Path):
    if not path.is_file() or path.is_symlink():
        return None
    try:
        return common.strict(path)
    except (OSError, common.Refusal):
        return None


def expect_report(result, path: Path, code: int, token: str):
    value = read_report(path)
    if result is None:
        return "unexpected", -1, "harness_error"
    failures = value.get("failures") if isinstance(value, dict) else None
    observed = failures[0] if isinstance(failures, list) and len(failures) == 1 else None
    matched = result.returncode == code and isinstance(value, dict) and \
        value.get("status") == "failed" and observed == token
    return ("expected" if matched else "unexpected", result.returncode,
            observed if isinstance(observed, str) else "missing_token")


def expect_report_flags(result, path: Path, code: int, flags: tuple):
    value = read_report(path)
    if result is None:
        return "unexpected", -1, "harness_error"
    matched = result.returncode == code and isinstance(value, dict) and \
        value.get("status") == "passed" and value.get("failures") == [] and \
        all(value.get(flag) is True for flag in flags)
    return ("expected" if matched else "unexpected", result.returncode,
            flags[0] if matched else "missing_flag")


def encode_fixture(name: str, argv, output: Path, expected: int, timeout: int, stages: list):
    if output.is_file() and not output.is_symlink() and output.stat().st_size == expected:
        return output
    run_checked(name, argv, timeout, stages, "FIXTURE")
    if output.is_symlink() or not output.is_file() or output.stat().st_size != expected:
        raise DriverError("FIXTURE", f"{name} did not produce a {expected}-byte artifact")
    return output


def ensure_fixtures(run_dir: Path, timeout: int, stages: list) -> dict:
    card = encode_fixture(
        "encode_test_card",
        [sys.executable, "-I", ROOT / "tools/encode_pvr_test_card.py",
         "--source", "tests/test_pvr_test_card.c",
         "--case", "case_pvr_test_card_words",
         "--output", run_dir / "test-card.bin"],
        run_dir / "test-card.bin", CARD_BYTES, timeout, stages)
    oracle = encode_fixture(
        "generate_oracle",
        [sys.executable, "-I", ROOT / "tools/test_card_oracle.py",
         "--spec", ROOT / "tests/fixtures/sh4/test_card_pattern.json",
         "--output", run_dir / "oracle.bin"],
        run_dir / "oracle.bin", FRAME_BYTES, timeout, stages)
    interactive = encode_fixture(
        "encode_interactive",
        [sys.executable, "-I", ROOT / "tools/encode_interactive_fixture.py",
         "--source", "tests/test_interactive_devices.c",
         "--case", "case_interactive_guest_words",
         "--output", run_dir / "interactive.bin"],
        run_dir / "interactive.bin", INTERACTIVE_BYTES, timeout, stages)
    return {"card": card, "oracle": oracle, "interactive": interactive}


def validate_frame_report(value: object, returncode: int) -> list:
    errors: list = []
    if not isinstance(value, dict) or set(value) != FRAME_KEYS:
        return ["the frame report key set differs from the documented schema"]
    if not is_integer(value["schema"]) or value["schema"] != 1:
        errors.append("the frame report schema is not 1")
    if value["mode"] != "frame":
        errors.append("the frame report mode is not frame")
    if value["status"] != "passed":
        errors.append("the frame report is not passed")
    if returncode != 0:
        errors.append("the frame run did not exit 0")
    if not isinstance(value["build_id"], str) or BUILD_ID.fullmatch(value["build_id"]) is None:
        errors.append("the frame report build identity is malformed")
    if not is_integer(value["api_revision"]) or value["api_revision"] != API_REVISION:
        errors.append("the frame report API revision differs")
    if not isinstance(value["sdl2_version"], str) or VERSION.fullmatch(value["sdl2_version"]) is None:
        errors.append("the frame report linked version is malformed")
    if value["profile"] != SCENE_PROFILE:
        errors.append("the frame report profile differs")
    for key in ("image_bytes", "oracle_bytes", "work", "stop", "retired",
                "cumulative_retired", "frame_bytes", "frame_width", "frame_height",
                "frame_stride", "frame_format", "source_revision", "reset_count",
                "reset_generation", "viewport_x", "viewport_y", "viewport_width",
                "viewport_height", "cadence_cap_ms", "cadence_max_slices",
                "cadence_steps_zero", "cadence_steps_one_period", "cadence_steps_at_cap"):
        if not is_integer(value[key]):
            errors.append("the frame report primitive is not an integer: " + key)
    for key in ("oracle_match", "reset_replay", "reset_before_load_refused"):
        if not isinstance(value[key], bool):
            errors.append("the frame report primitive is not a boolean: " + key)
    if errors:
        return errors
    expected = {
        "image_bytes": CARD_BYTES, "oracle_bytes": FRAME_BYTES,
        "work": FRAME_WORK, "stop": 0, "retired": FRAME_WORK,
        "cumulative_retired": FRAME_WORK, "frame_bytes": FRAME_BYTES,
        "frame_width": FRAME_WIDTH, "frame_height": FRAME_HEIGHT,
        "frame_stride": FRAME_STRIDE, "frame_format": FRAME_FORMAT,
        "source_revision": SOURCE_REVISION, "reset_count": 1, "reset_generation": 1,
        "viewport_x": 160, "viewport_y": 40, "viewport_width": 960,
        "viewport_height": 720, "cadence_cap_ms": 100, "cadence_max_slices": 6,
        "cadence_steps_zero": 0, "cadence_steps_one_period": 1,
        "cadence_steps_at_cap": 6,
    }
    for key, want in expected.items():
        if value[key] != want:
            errors.append(f"the frame report {key} is {value[key]}, expected {want}")
    for key in ("oracle_match", "reset_replay", "reset_before_load_refused"):
        if value[key] is not True:
            errors.append("the frame report assertion is not true: " + key)
    observations = value["observations"]
    if not isinstance(observations, list) or any(not isinstance(item, str) for item in observations):
        errors.append("the frame report observation list is malformed")
    else:
        for name in FRAME_OBSERVATIONS:
            if name not in observations:
                errors.append("the frame report observation is missing: " + name)
    if value["failures"] != []:
        errors.append("the frame report carries failures")
    return errors


def validate_input_report(value: object, returncode: int) -> list:
    errors: list = []
    if not isinstance(value, dict) or set(value) != INPUT_KEYS:
        return ["the input report key set differs from the documented schema"]
    if not is_integer(value["schema"]) or value["schema"] != 1:
        errors.append("the input report schema is not 1")
    if value["mode"] != "input":
        errors.append("the input report mode is not input")
    if value["status"] != "passed":
        errors.append("the input report is not passed")
    if returncode != 0:
        errors.append("the input run did not exit 0")
    if not isinstance(value["build_id"], str) or BUILD_ID.fullmatch(value["build_id"]) is None:
        errors.append("the input report build identity is malformed")
    if not is_integer(value["api_revision"]) or value["api_revision"] != API_REVISION:
        errors.append("the input report API revision differs")
    if not isinstance(value["sdl2_version"], str) or VERSION.fullmatch(value["sdl2_version"]) is None:
        errors.append("the input report linked version is malformed")
    if value["profile"] != SCENE_PROFILE:
        errors.append("the input report profile differs")
    for key in ("image_bytes", "neutral_work", "pressed_work", "reset_count",
                "reset_generation"):
        if not is_integer(value[key]):
            errors.append("the input report primitive is not an integer: " + key)
    for key in ("input_effect", "reset_replay", "unknown_bit_refused", "mapping_ok"):
        if not isinstance(value[key], bool):
            errors.append("the input report primitive is not a boolean: " + key)
    if errors:
        return errors
    expected = {"image_bytes": INTERACTIVE_BYTES, "neutral_work": NEUTRAL_WORK,
                "pressed_work": PRESSED_WORK, "reset_count": 1, "reset_generation": 1}
    for key, want in expected.items():
        if value[key] != want:
            errors.append(f"the input report {key} is {value[key]}, expected {want}")
    for key in ("input_effect", "reset_replay", "unknown_bit_refused", "mapping_ok"):
        if value[key] is not True:
            errors.append("the input report assertion is not true: " + key)
    observations = value["observations"]
    if not isinstance(observations, list) or any(not isinstance(item, str) for item in observations):
        errors.append("the input report observation list is malformed")
    else:
        for name in INPUT_OBSERVATIONS:
            if name not in observations:
                errors.append("the input report observation is missing: " + name)
    if value["failures"] != []:
        errors.append("the input report carries failures")
    return errors


def positive_stage(player: Path, run_dir: Path, timeout: int, stages: list) -> dict:
    started = time.monotonic()
    try:
        fixtures = ensure_fixtures(run_dir, timeout, stages)
        frame_reports = []
        for index in (1, 2):
            report = run_dir / f"frame-{index}.json"
            result = run_checked(
                f"positive_frame_{index}",
                [player, "--self-test", "--image", fixtures["card"],
                 "--oracle", fixtures["oracle"], "--report", report],
                timeout, stages, "POSITIVE")
            errors = validate_frame_report(common.strict(report), result.returncode)
            if errors:
                raise DriverError("POSITIVE", "; ".join(errors))
            frame_reports.append(report)
        if frame_reports[0].read_bytes() != frame_reports[1].read_bytes():
            raise DriverError("POSITIVE", "two separate frame runs produced different reports")
        input_report = run_dir / "input.json"
        result = run_checked(
            "positive_input",
            [player, "--self-test", "--image", fixtures["interactive"],
             "--report", input_report],
            timeout, stages, "POSITIVE")
        errors = validate_input_report(common.strict(input_report), result.returncode)
        if errors:
            raise DriverError("POSITIVE", "; ".join(errors))
        stages.append(stage_row("positive", "passed", 0, started))
        return {"frame": frame_reports[0], "input": input_report}
    except DriverError:
        stages.append(stage_row("positive", "failed", -1, started))
        raise


def build_stage(build_dir: Path, timeout: int, stages: list) -> Path:
    if not sys.platform.startswith("linux"):
        raise DriverError("UNAVAILABLE", "the build stage requires Linux")
    player_build = build_dir / "player-build"
    nosdl_build = build_dir / "player-nosdl"
    run_checked(
        "player_configure",
        ["cmake", "-S", ROOT, "-B", player_build, "-DCMAKE_BUILD_TYPE=Release",
         "-DDREAMBLAST_PLAYER=ON"],
        timeout, stages, "BUILD")
    run_checked(
        "player_build",
        ["cmake", "--build", player_build, "--target", "dreamblast-player",
         "--parallel", "2"],
        timeout, stages, "BUILD")
    player = player_build / "dreamblast-player"
    if player.is_symlink() or not player.is_file():
        raise DriverError("BUILD", "the player target was not produced")
    result = run_checked(
        "player_nosdl_configure",
        ["cmake", "-S", ROOT, "-B", nosdl_build, "-DCMAKE_BUILD_TYPE=Release",
         "-DDREAMBLAST_PLAYER=ON", "-DCMAKE_DISABLE_FIND_PACKAGE_SDL2=TRUE"],
        timeout, stages, "BUILD")
    if "SDL2" not in result.stdout:
        raise DriverError("BUILD", "the SDL2-absent configure did not report the skipped player")
    run_expected_failure(
        "player_nosdl_build",
        ["cmake", "--build", nosdl_build, "--target", "dreamblast-player"],
        timeout, stages, "BUILD")
    root_cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    if "C_EXTENSIONS OFF" not in root_cmake:
        raise DriverError("BUILD", "the strict C17 policy is missing C_EXTENSIONS OFF")
    for name in ("dreamblast_player.c", "player_selftest.c"):
        source = (ROOT / "tools/linux" / name).read_text(encoding="utf-8")
        if "_POSIX_C_SOURCE" not in source or \
                source.index("_POSIX_C_SOURCE") > source.index("#include"):
            raise DriverError("BUILD", f"{name} does not define the feature macro before its includes")
    return player


def controls_stage(player: Path, run_dir: Path, timeout: int, stages: list) -> list:
    fixtures = ensure_fixtures(run_dir, timeout, stages)
    card = fixtures["card"]
    oracle = fixtures["oracle"]
    interactive = fixtures["interactive"]
    card_bytes = card.read_bytes()
    oracle_bytes = oracle.read_bytes()
    rows: list = []

    def player_run(arguments, environment=None):
        argv = [player, *arguments]
        if environment:
            argv = ["env", *[f"{key}={value}" for key, value in environment.items()], *argv]
        return execute_bounded(argv, timeout)

    def record(name: str, action) -> None:
        try:
            result, code, token = action()
        except (OSError, ValueError, common.Refusal):
            result, code, token = "unexpected", -1, "harness_error"
        rows.append(control_row(name, result, code, token))

    def missing():
        return expect_exit(player_run(["--image", run_dir / "absent-image.bin"]),
                           4, "image_missing")

    def unreadable():
        target = run_dir / "unreadable-image.bin"
        target.write_bytes(card_bytes)
        try:
            os.chmod(target, 0)
            return expect_exit(player_run(["--image", target]), 4, "image_unreadable")
        finally:
            os.chmod(target, 0o600)

    def non_regular():
        directory = run_dir / "image-directory"
        directory.mkdir(exist_ok=True)
        return expect_exit(player_run(["--image", directory]), 4, "image_not_regular")

    def empty():
        target = run_dir / "empty-image.bin"
        target.write_bytes(b"")
        return expect_exit(player_run(["--image", target]), 3, "image_empty")

    def odd_length():
        target = run_dir / "odd-image.bin"
        target.write_bytes(card_bytes[:283])
        return expect_exit(player_run(["--image", target]), 3, "image_odd_length")

    def oversized():
        target = run_dir / "oversized-image.bin"
        target.write_bytes(b"\0" * (IMAGE_MAX + 2))
        return expect_exit(player_run(["--image", target]), 3, "image_too_large")

    def truncated():
        target = run_dir / "truncated-image.bin"
        target.write_bytes(card_bytes[:278])
        report = run_dir / "truncated-report.json"
        return expect_report(
            player_run(["--self-test", "--image", target, "--oracle", oracle,
                        "--report", report]), report, 1, "guest_fault")

    def oracle_missing():
        return expect_exit(
            player_run(["--self-test", "--image", card, "--oracle",
                        run_dir / "absent-oracle.bin"]), 4, "oracle_missing")

    def oracle_empty():
        target = run_dir / "empty-oracle.bin"
        target.write_bytes(b"")
        return expect_exit(
            player_run(["--self-test", "--image", card, "--oracle", target]),
            3, "oracle_empty")

    def oracle_too_large():
        target = run_dir / "large-oracle.bin"
        target.write_bytes(oracle_bytes + b"\0\0")
        return expect_exit(
            player_run(["--self-test", "--image", card, "--oracle", target]),
            3, "oracle_too_large")

    def oracle_length():
        target = run_dir / "short-oracle.bin"
        target.write_bytes(oracle_bytes[:FRAME_BYTES - 2])
        return expect_exit(
            player_run(["--self-test", "--image", card, "--oracle", target]),
            1, "oracle_length")

    def malformed_elf():
        target = run_dir / "malformed.elf"
        target.write_bytes(b"\x7fELF")
        return expect_exit(player_run(["--image", target]), 3, "elf_too_small", "00000004")

    def unknown_profile():
        return expect_exit(
            player_run(["--image", card, "--profile", "bogus"]), 2, "unknown_profile")

    def profile_format_mismatch():
        return expect_exit(
            player_run(["--image", card, "--profile", "dreamcast-direct-load-elf"]),
            3, "profile_format_mismatch")

    def disc_extension():
        return expect_exit(
            player_run(["--image", run_dir / "disc.gdi"]), 3, "disc_container_unsupported")

    def no_display():
        dummy = player_run(["--image", card], {"SDL_VIDEODRIVER": "dummy"})
        invalid = player_run(["--image", card], {"SDL_VIDEODRIVER": "no-such-driver"})
        first = expect_exit(dummy, 77, "video_unavailable")
        second = expect_exit(invalid, 77, "video_unavailable")
        if first[0] == "expected" and second[0] == "expected":
            return "expected", 77, "video_unavailable"
        return "unexpected", first[1] if dummy is not None else -1, first[2]

    def wrong_oracle():
        target = run_dir / "wrong-oracle.bin"
        mutated = bytearray(oracle_bytes)
        mutated[0] ^= 0xFF
        target.write_bytes(bytes(mutated))
        report = run_dir / "wrong-oracle-report.json"
        return expect_report(
            player_run(["--self-test", "--image", card, "--oracle", target,
                        "--report", report]), report, 1, "frame_mismatch")

    def no_output():
        target = run_dir / "loop-image.bin"
        target.write_bytes(b"\xfe\xaf\x09\x00")
        report = run_dir / "no-output-report.json"
        return expect_report(
            player_run(["--self-test", "--image", target, "--oracle", oracle,
                        "--report", report]), report, 1, "no_frame")

    def unsupported_frame():
        literal = b"\x05\x00\x00\x00"
        if card_bytes.count(literal) != 1 or card_bytes[280:284] != literal:
            return "unexpected", -1, "mutant_mismatch"
        target = run_dir / "unsupported-image.bin"
        target.write_bytes(card_bytes[:280] + b"\x07\x00\x00\x00" + card_bytes[284:])
        report = run_dir / "unsupported-report.json"
        return expect_report(
            player_run(["--self-test", "--image", target, "--oracle", oracle,
                        "--report", report]), report, 1, "unsupported_frame")

    def reset_before_load():
        report = run_dir / "reset-before-load-report.json"
        return expect_report_flags(
            player_run(["--self-test", "--image", card, "--oracle", oracle,
                        "--report", report]), report, 0,
            ("reset_before_load_refused",))

    def unknown_input_bit():
        report = run_dir / "unknown-bit-report.json"
        return expect_report_flags(
            player_run(["--self-test", "--image", interactive, "--report", report]),
            report, 0, ("unknown_bit_refused", "mapping_ok"))

    def timeout_control():
        try:
            common.execute([sys.executable, "-I", "-c", "import time; time.sleep(5)"],
                           timeout=0.2)
        except common.Refusal as error:
            matched = str(error) == "timeout"
            return ("expected" if matched else "unexpected", 124, str(error))
        return "unexpected", 0, "no_timeout"

    def report_write_failure():
        directory = run_dir / "unwritable"
        directory.mkdir(exist_ok=True)
        try:
            os.chmod(directory, 0o500)
            return expect_exit(
                player_run(["--self-test", "--image", card, "--oracle", oracle,
                            "--report", directory / "report.json"]),
                70, "report_write_failed")
        finally:
            os.chmod(directory, 0o700)

    def report_exists():
        target = run_dir / "existing-report.json"
        target.write_text("{}", encoding="utf-8")
        return expect_exit(
            player_run(["--self-test", "--image", card, "--oracle", oracle,
                        "--report", target]), 70, "report_exists")

    def frame_out_exists():
        target = run_dir / "existing-frame.bin"
        target.write_bytes(b"")
        return expect_exit(
            player_run(["--self-test", "--image", card, "--oracle", oracle,
                        "--frame-out", target]), 70, "frame_out_exists")

    def digest_mismatch():
        digest = hashlib.sha256(oracle_bytes).hexdigest()
        flipped = digest[:-1] + ("0" if digest[-1] != "0" else "1")
        report = run_dir / "digest-report.json"
        return expect_report(
            player_run(["--self-test", "--image", card, "--oracle", oracle,
                        "--expect-sha256", flipped, "--report", report]),
            report, 1, "frame_digest_mismatch")

    def digest_match():
        digest = hashlib.sha256(oracle_bytes).hexdigest()
        report = run_dir / "digest-match-report.json"
        result = player_run(["--self-test", "--image", card, "--oracle", oracle,
                             "--expect-sha256", digest, "--report", report])
        if result is None:
            return "unexpected", -1, "harness_error"
        observed, _ = observed_token(result.stderr)
        matched = result.returncode == 0 and observed is None
        return ("expected" if matched else "unexpected", result.returncode,
                "digest_match" if matched else (observed or "missing_token"))

    def frame_out_match():
        target = run_dir / "frame-out.bin"
        result = player_run(["--self-test", "--image", card, "--oracle", oracle,
                             "--frame-out", target])
        if result is None:
            return "unexpected", -1, "harness_error"
        try:
            produced = target.read_bytes()
        except OSError:
            return "unexpected", result.returncode, "frame_out_missing"
        matched = result.returncode == 0 and \
            hashlib.sha256(produced).digest() == hashlib.sha256(oracle_bytes).digest()
        return ("expected" if matched else "unexpected", result.returncode,
                "frame_out_match" if matched else "frame_out_mismatch")

    def version_output():
        result = player_run(["--version"])
        if result is None:
            return "unexpected", -1, "harness_error"
        matched = result.returncode == 0 and VERSION.search(result.stdout) is not None
        return ("expected" if matched else "unexpected", result.returncode,
                "version_ok" if matched else "version_missing")

    def help_output():
        result = player_run(["--help"])
        if result is None:
            return "unexpected", -1, "harness_error"
        matched = result.returncode == 0 and "usage:" in result.stdout
        return ("expected" if matched else "unexpected", result.returncode,
                "help_ok" if matched else "help_missing")

    root_runner = getattr(os, "geteuid", lambda: -1)() == 0

    record("missing", missing)
    if root_runner:
        rows.append(control_row("unreadable", "unavailable", -1, "root_runner"))
    else:
        record("unreadable", unreadable)
    record("non_regular", non_regular)
    record("empty", empty)
    record("odd_length", odd_length)
    record("oversized", oversized)
    record("truncated", truncated)
    record("oracle_missing", oracle_missing)
    record("oracle_empty", oracle_empty)
    record("oracle_too_large", oracle_too_large)
    record("oracle_length", oracle_length)
    record("malformed_elf", malformed_elf)
    record("unknown_profile", unknown_profile)
    record("profile_format_mismatch", profile_format_mismatch)
    record("disc_extension", disc_extension)
    record("no_display", no_display)
    record("wrong_oracle", wrong_oracle)
    record("no_output", no_output)
    record("unsupported_frame", unsupported_frame)
    record("reset_before_load", reset_before_load)
    record("unknown_input_bit", unknown_input_bit)
    record("timeout", timeout_control)
    if root_runner:
        rows.append(control_row("report_write_failure", "unavailable", -1, "root_runner"))
    else:
        record("report_write_failure", report_write_failure)
    record("report_exists", report_exists)
    record("frame_out_exists", frame_out_exists)
    record("digest_mismatch", digest_mismatch)
    record("digest_match", digest_match)
    record("frame_out_match", frame_out_match)
    record("version", version_output)
    record("help", help_output)
    return rows


def line_count(paths) -> int:
    return sum(path.read_bytes().count(b"\n") for path in paths)


def invariants_stage(timeout: int, stages: list, build_dir: Path,
                     base: str | None) -> None:
    started = time.monotonic()
    try:
        if not base or ".." in base or BASE_REF.fullmatch(base) is None:
            raise DriverError(
                "INVARIANTS",
                "the invariants stage requires a valid --base to prove the committed range")
        boundary = run_checked(
            "invariants_boundary",
            ["git", "diff", "--name-only", f"{base}..HEAD", "--",
             "src", "include", "loader"],
            timeout, stages, "INVARIANTS")
        if boundary.stdout.strip():
            raise DriverError("INVARIANTS", "a core, public header or loader file changed")
        status = run_checked(
            "invariants_worktree",
            ["git", "status", "--porcelain", "--", "src", "include", "loader"],
            timeout, stages, "INVARIANTS")
        if status.stdout.strip():
            raise DriverError("INVARIANTS", "a core, public header or loader file changed")
        inventory = common.strict(ROOT / "tests/required-suites.json")
        counts = (len(inventory.get("required", [])), len(inventory.get("portable", [])),
                  len(inventory.get("local_toolchain", [])))
        if counts != (SUITE_TOTAL, SUITE_PORTABLE, SUITE_LOCAL):
            raise DriverError("INVARIANTS", f"the suite inventory is {counts}")
        if API_REVISION != 10:
            raise DriverError("INVARIANTS", f"the API revision is {API_REVISION}")
        core_paths = sorted(path for directory in (ROOT / "src", ROOT / "include")
                            for path in directory.rglob("*")
                            if path.is_file() and path.suffix in (".c", ".h")
                            and not fnmatch.fnmatchcase(path.relative_to(ROOT).as_posix(), "src/db_gd*.c"))
        core_total = line_count(core_paths)
        if core_total > CORE_LINE_STOP:
            raise DriverError("INVARIANTS", f"the core line total is {core_total}")
        loader_total = line_count([ROOT / "loader/dreamblast_elf.c",
                                   ROOT / "loader/dreamblast_elf.h"])
        if loader_total != LOADER_LINE_TOTAL or loader_total > LOADER_LINE_STOP:
            raise DriverError("INVARIANTS", f"the loader line total is {loader_total}")
        player_cmake = (ROOT / "tools/linux/CMakeLists.txt").read_text(encoding="utf-8")
        if "add_test" in player_cmake:
            raise DriverError("INVARIANTS", "the player build registers a test")
        run_checked(
            "invariants_canonical",
            ["env", f"DREAMBLAST_BUILD_DIR={build_dir / 'canonical'}",
             "sh", "scripts/check.sh", f"-DDREAMBLAST_TIER={CANONICAL_TIER}"],
            CANONICAL_TIMEOUT, stages, "INVARIANTS")
        stages.append(stage_row("invariants", "passed", 0, started))
    except DriverError:
        stages.append(stage_row("invariants", "failed", -1, started))
        raise


def write_lane_report(path: Path, report: dict) -> None:
    serialized = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if len(serialized.encode("utf-8")) > REPORT_LIMIT:
        report["detail"] = (report.get("detail") or "")[:500]
        report["stages"] = report["stages"][:32]
        report["controls"] = report["controls"][:32]
        serialized = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if len(serialized.encode("utf-8")) > REPORT_LIMIT:
        raise DriverError("REPORT", "the lane report exceeds its bound")
    common.write(path, report)


def run(action: str, build_value: str, timeout: int, player_value, report_value,
        base: str | None) -> dict:
    run_id = uuid.uuid4().hex
    stages: list = []
    controls: list = []
    durations: dict = {}
    started = time.monotonic()
    linux = sys.platform.startswith("linux")
    machine = platform.machine()
    qualified = linux and machine in ("x86_64", "amd64")
    host_category = "NON_LINUX_HOST" if not linux else "UNSUPPORTED_ARCHITECTURE"
    report = {
        "schema": 1,
        "run_id": run_id,
        "action": action,
        "status": "running",
        "stages": stages,
        "controls": controls,
        "durations_seconds": durations,
        "limitations": list(LIMITATIONS),
        "diff_base": base,
        "uname_machine": machine,
        "failure_category": None,
        "detail": None,
    }
    run_dir = None
    try:
        build_dir = workspace(build_value)
        run_dir = build_dir / "player-check" / "runs" / run_id
        run_dir.mkdir(parents=True, exist_ok=False)
        player = resolve_player(player_value) if player_value else None
        requested = {
            "all": ("build", "positive", "controls", "invariants"),
            "build": ("build",),
            "positive": ("positive",),
            "controls": ("controls",),
            "invariants": ("invariants",),
        }[action]
        if not qualified and player is None and action != "invariants":
            report["status"] = "unavailable"
            report["failure_category"] = host_category
            report["detail"] = LIMITATIONS[0]
            return report
        if "build" in requested:
            if player is None:
                player = build_stage(build_dir, timeout, stages)
            else:
                stages.append(stage_row("build", "skipped", -1, time.monotonic()))
        if ("positive" in requested or "controls" in requested) and player is None:
            player = build_stage(build_dir, timeout, stages)
        if "positive" in requested:
            positive_stage(player, run_dir, timeout, stages)
        if "controls" in requested:
            controls.extend(controls_stage(player, run_dir, timeout, stages))
        if "invariants" in requested:
            invariants_stage(timeout, stages, build_dir, base)
        unexpected = [row for row in controls if row["result"] == "unexpected"]
        unavailable = [row for row in controls if row["result"] == "unavailable"]
        if unexpected:
            report["status"] = "failed"
            report["failure_category"] = "CONTROLS"
            report["detail"] = "controls did not match: " + ", ".join(
                row["name"] for row in unexpected)
        elif unavailable:
            report["status"] = "unavailable"
            report["failure_category"] = "ROOT_RUNNER"
            report["detail"] = "permission-dependent controls are not meaningful for this runner"
        elif not qualified:
            report["status"] = "unavailable"
            report["failure_category"] = host_category
            report["detail"] = LIMITATIONS[0]
        else:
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
        durations["total"] = round(time.monotonic() - started, 3)
        for row in stages:
            durations.setdefault(row["name"], row["duration_seconds"])


def relative_report(path: Path) -> str:
    try:
        return str(path.relative_to(ROOT))
    except ValueError:
        return path.name


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage",
                        choices=("all", "build", "positive", "controls", "invariants"),
                        default="all")
    parser.add_argument("--build-dir", default="build-player-host")
    parser.add_argument("--timeout", type=int, default=60)
    parser.add_argument("--player", default=None)
    parser.add_argument("--report", default=None)
    parser.add_argument("--base", default=os.environ.get("DREAMBLAST_DIFF_BASE"),
                        help="git commit the committed-range boundary check compares against")
    options = parser.parse_args()
    if not 1 <= options.timeout <= 60:
        parser.error("--timeout must be between 1 and 60 seconds")
    report_value = options.report or str(Path(options.build_dir) / "player-check.json")
    try:
        build_dir = resolved_workspace(options.build_dir)
        destination = report_destination(report_value, build_dir)
        result = run(options.stage, options.build_dir, options.timeout,
                     options.player, report_value, options.base)
    except DriverError as error:
        print(f"FAIL: player lane {error.category} {sanitize(error)} {report_value}")
        return 1
    except OSError as error:
        print(f"FAIL: player lane IO {sanitize(error)} {report_value}")
        return 1
    try:
        write_lane_report(destination, result)
    except (DriverError, OSError, common.Refusal) as error:
        print(f"FAIL: player lane report {error}", file=sys.stderr)
        return 1
    print(json.dumps(result, sort_keys=True))
    shown = relative_report(destination)
    if result["status"] == "passed":
        print(f"PASS: player lane passed {shown}")
        return 0
    if result["status"] == "unavailable":
        print(f"UNAVAILABLE: player lane unavailable {result['failure_category']} {shown}")
        return 77
    print(f"FAIL: player lane failed {result['failure_category']} {shown}")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
