#!/usr/bin/env python3
"""Build and qualify the admitted compiled guest in the native AppKit host."""

from __future__ import annotations

import argparse
import ctypes
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import runpy
import selectors
import signal
import subprocess
import sys
import tempfile
import time
import uuid

ROOT = Path(__file__).resolve().parent.parent
OLD_GUEST_SHA256 = "0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007"
_VERIFICATION = runpy.run_path(str(ROOT / "tools/verification.py"))
CORE_INPUTS = tuple(_VERIFICATION["core_source_paths"](ROOT))
# Fresh runs must report the revision the public header defines now.
API_REVISION = _VERIFICATION["header_api_revision"]()
HOST_INPUTS = ("tools/macos/SceneHost.h", "tools/macos/SceneHost.m",
    "tools/macos/CMakeLists.txt", "tools/macos/interactive_selftest.m",
    "tools/check_host.py", "tools/check_interactive_host.py", "tests/test_interactive_host.py",
    "tools/encode_interactive_fixture.py", "tests/test_interactive_devices.c", "tests/fixtures/sh4/interactive.json")
REPORT_KEYS = {
    "schema", "run_id", "pid", "build_id", "api_revision", "image_sha256",
    "executable_sha256", "mode", "status", "exit_code", "window_visible", "window_key",
    "application_active", "canvas_first_responder", "events", "dispatched_events",
    "reset_count", "preflight", "observations", "failures", "final_poll",
    "final_sampled", "final_busy",
}
OBSERVATION_KEYS = {
    "name", "poll", "sampled", "busy", "retired", "expected_sample", "raw_pixel",
    "provider_pixel", "expected_pixel", "raw_available", "provider_available",
    "production_draw", "pixel_samples", "passed",
}
PIXEL_SAMPLE_NAMES = ("tile_top_left", "tile_bottom_right", "tile_center", "before_x",
    "after_x", "before_y", "after_y")
PIXEL_SAMPLE_KEYS = {"raw_pixel", "provider_pixel", "expected_pixel", "raw_available",
    "provider_available", "draw_rgba"}
NEGATIVE_REASONS = {
    "suppress-input": "SUPPRESSED_INPUT",
    "wrong-pixel": "WRONG_EXPECTED_PIXEL",
    "missing-output": "MISSING_OUTPUT",
}


class DriverError(RuntimeError):
    def __init__(self, category: str, message: str):
        super().__init__(message)
        self.category = category


def _load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise DriverError("HARNESS_ERROR", "could not load shared artifact helpers")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


common = _load_module("interactive_host_compiled_artifact", ROOT / "tools/compiled_artifact.py")
guest = _load_module("interactive_host_guest", ROOT / "tools/interactive_guest.py")
launch_services = _load_module("interactive_host_launch_services", ROOT / "tools/check_host.py")


def _manifest_digest(files: dict[str, str]) -> str:
    items = [name.encode("utf-8") + b"\0" + bytes.fromhex(digest)
        for name, digest in sorted(files.items())]
    return hashlib.sha256(b"\0".join(items)).hexdigest()


def _source_hashes(paths: tuple[str, ...]) -> dict[str, str]:
    return {name: common.sha(ROOT / name, 16 * 1024 * 1024) for name in paths}


def _process_image_path(pid: int) -> Path | None:
    if sys.platform != "darwin":
        return None
    try:
        library = ctypes.CDLL("/usr/lib/libproc.dylib")
        proc_pidpath = library.proc_pidpath
        proc_pidpath.argtypes = (ctypes.c_int, ctypes.c_void_p, ctypes.c_uint32)
        proc_pidpath.restype = ctypes.c_int
        buffer = ctypes.create_string_buffer(4096)
        if proc_pidpath(pid, buffer, len(buffer)) <= 0:
            return None
        return Path(os.fsdecode(buffer.value)).resolve()
    except (AttributeError, OSError):
        return None


def _validate_preflight(value: object, expected_names: list[str]) -> list[str]:
    errors: list[str] = []
    if not isinstance(value, list) or len(value) != len(expected_names):
        return ["preflight inventory is missing, duplicated, or extra"]
    seen = []
    for item in value:
        if not isinstance(item, dict) or set(item) != {
            "event", "visible", "active", "key", "can_be_key", "events_before", "passed"
        }:
            errors.append("preflight record has the wrong fields")
            continue
        seen.append(item["event"])
        for key in ("visible", "active", "key", "can_be_key", "passed"):
            if type(item[key]) is not bool and type(item[key]) is not int:
                errors.append("preflight primitive type is invalid")
        if type(item["events_before"]) is not int or item["events_before"] < 0:
            errors.append("preflight event count is invalid")
        if type(item["passed"]) is not bool or item["passed"] is not True or any(item[key] != 1 for key in ("visible", "active", "key", "can_be_key")):
            errors.append("own-window foreground preflight did not pass")
        expected_before = {"space-down": 0, "space-up": 1, "r-reset": 2}.get(item["event"])
        if expected_before is not None and item["events_before"] != expected_before:
            errors.append("preflight event count is not linked to preceding dispatches")
    if seen != expected_names:
        errors.append("preflight order or event names differ")
    return errors


def _validate_unavailable_preflight(value: dict, mode: str) -> list[str]:
    records = value["preflight"]
    if not isinstance(records, list) or not records:
        return ["unavailable result lacks a foreground preflight record"]
    expected = {"positive": ["space-down", "space-up", "r-reset"],
        "suppress-input": ["space-down"], "wrong-pixel": [], "missing-output": []}.get(mode, [])
    names = [item.get("event") if isinstance(item, dict) else None for item in records]
    if names == ["startup"]:
        pass
    elif names != expected[:len(names)] or len(names) > len(expected):
        return ["unavailable preflight event order is invalid"]
    errors: list[str] = []
    expected_fields = {"event", "visible", "active", "key", "can_be_key", "events_before", "passed"}
    for item in records:
        if not isinstance(item, dict) or set(item) != expected_fields:
            errors.append("unavailable preflight record has the wrong fields")
            continue
        if type(item["passed"]) is not bool:
            errors.append("unavailable preflight result must be a boolean")
        for key in ("visible", "active", "key", "can_be_key"):
            if type(item[key]) not in (bool, int) or item[key] not in (0, 1):
                errors.append("unavailable focus observation is malformed")
        if type(item["events_before"]) is not int or item["events_before"] < 0:
            errors.append("unavailable event count is malformed")
    failed = records[-1] if isinstance(records[-1], dict) else {}
    if failed.get("passed") is not False or all(failed.get(key) == 1 for key in ("visible", "active", "key", "can_be_key")):
        errors.append("unavailable result has no failed own-window condition")
    if any(not isinstance(item, dict) or item.get("passed") is not True for item in records[:-1]):
        errors.append("a later event was checked after preflight had failed")
    if failed.get("events_before") != value["events"] or value["dispatched_events"] != value["events"]:
        errors.append("events were dispatched after the failed preflight")
    return errors


def validate_native_report(value: object, *, mode: str, run_id: str, pid: int,
    build_id: str, image_sha256: str, executable_sha256: str,
    expected_failure: str | None = None) -> list[str]:
    errors: list[str] = []
    if not isinstance(value, dict) or set(value) != REPORT_KEYS:
        return ["native report is incomplete or contains unknown fields"]
    if mode not in ("positive", "suppress-input", "wrong-pixel", "missing-output"):
        errors.append("native report mode is unknown")
    if type(value["schema"]) is not int or value["schema"] != 1:
        errors.append("native schema is invalid")
    if value["run_id"] != run_id or value["pid"] != pid or value["mode"] != mode:
        errors.append("native run, process, or mode identity is stale")
    if value["build_id"] != build_id or type(value["api_revision"]) is not int or value["api_revision"] != API_REVISION:
        errors.append("native Core identity or API revision differs")
    if value["image_sha256"] != image_sha256 or value["executable_sha256"] != executable_sha256:
        errors.append("native image or executable identity differs")
    expected_declared_exit = {"passed": 0, "expected_failure": 1, "unavailable": 77}.get(value["status"])
    if type(value["exit_code"]) is not int or expected_declared_exit is None or \
            value["exit_code"] != expected_declared_exit:
        errors.append("native report's declared application exit code differs from its semantic result")
    for key in ("pid", "api_revision", "events", "dispatched_events", "reset_count", "final_poll", "final_sampled", "final_busy"):
        if type(value[key]) is not int or value[key] < 0:
            errors.append("native numeric primitive is invalid: " + key)
    for key in ("window_visible", "window_key", "application_active", "canvas_first_responder"):
        if type(value[key]) not in (bool, int):
            errors.append("native boolean primitive is invalid: " + key)
    if value["status"] == "unavailable":
        errors.extend(_validate_unavailable_preflight(value, mode))
        errors.append("unavailable native evidence cannot qualify the compiled host")
        return errors
    if value["window_visible"] != 1:
        errors.append("native result was not produced by a visible own window")
    if mode in ("positive", "suppress-input") and any(value[key] != 1 for key in
            ("window_key", "application_active", "canvas_first_responder")):
        errors.append("native event lane did not remain in its own active key window")
    preflight_names = {
        "positive": ["space-down", "space-up", "r-reset"],
        "suppress-input": ["space-down"],
        "wrong-pixel": [],
        "missing-output": [],
    }.get(mode, [])
    errors.extend(_validate_preflight(value["preflight"], preflight_names))
    if not isinstance(value["failures"], list) or any(not isinstance(x, str) for x in value["failures"]):
        errors.append("native failure list is malformed")
        return errors
    observations = value["observations"]
    inventory_valid = isinstance(observations, list) and all(isinstance(x, dict) and set(x) == OBSERVATION_KEYS for x in observations)
    missing_output_valid = False
    if not inventory_valid:
        # The missing-output control intentionally uses a smaller no-stale-frame record.
        if mode == "missing-output" and isinstance(observations, list) and len(observations) == 1 and \
                isinstance(observations[0], dict) and set(observations[0]) == {
                    "name", "poll", "sampled", "busy", "has_image", "stale_raw_readable"
                }:
            item = observations[0]
            if item["name"] != "missing_output" or type(item["poll"]) is not int or item["poll"] <= 0 or \
                    type(item["sampled"]) is not int or type(item["busy"]) is not int or \
                    item["sampled"] != 0xFFFF or item["busy"] != 0 or item["has_image"] is not False or \
                    item["stale_raw_readable"] is not False:
                errors.append("missing output did not clear stale native pixels")
            else:
                missing_output_valid = True
        else:
            errors.append("native observation inventory is malformed")
    elif inventory_valid:
        names = [x["name"] for x in observations]
        expected_names = {
            "positive": ["neutral", "pressed", "released", "reset_replay"],
            "suppress-input": ["neutral", "pressed"],
            "wrong-pixel": ["neutral"],
        }.get(mode, [])
        if names != expected_names:
            errors.append("native semantic observation inventory differs")
        colors = {"neutral": 0x07E0, "pressed": 0xF800, "released": 0x07E0, "reset_replay": 0x07E0}
        samples = {"neutral": 0xFFFF, "pressed": 0xFFFB, "released": 0xFFFF, "reset_replay": 0xFFFF}
        point_expected = {"tile_top_left": colors, "tile_bottom_right": colors, "tile_center": colors,
            "before_x": {name: 0 for name in colors}, "after_x": {name: 0 for name in colors},
            "before_y": {name: 0 for name in colors}, "after_y": {name: 0 for name in colors}}
        for item in observations:
            name = item["name"]
            if not isinstance(name, str) or name not in colors:
                errors.append("unknown native semantic observation")
                continue
            numeric_fields = ("poll", "sampled", "busy", "retired", "expected_sample", "raw_pixel", "provider_pixel", "expected_pixel")
            if any(type(item.get(key)) is not int or item[key] < 0 for key in numeric_fields):
                errors.append("native observation numeric primitive is invalid")
                continue
            if any(type(item.get(key)) is not bool for key in ("raw_available", "provider_available", "production_draw", "passed")):
                errors.append("native observation boolean primitive is invalid")
                continue
            pixel_samples = item.get("pixel_samples")
            if not isinstance(pixel_samples, dict) or set(pixel_samples) != set(PIXEL_SAMPLE_NAMES):
                errors.append("native per-pixel observation inventory differs")
                continue
            sample_errors = False
            for point in PIXEL_SAMPLE_NAMES:
                sample = pixel_samples.get(point)
                if not isinstance(sample, dict) or set(sample) != PIXEL_SAMPLE_KEYS:
                    errors.append("native pixel sample is missing or malformed: " + point)
                    sample_errors = True
                    continue
                if any(type(sample.get(key)) is not int or sample[key] < 0 for key in
                        ("raw_pixel", "provider_pixel", "expected_pixel")) or \
                        any(type(sample.get(key)) is not bool for key in ("raw_available", "provider_available")):
                    errors.append("native pixel sample primitive is invalid: " + point)
                    sample_errors = True
                    continue
                rgba = sample.get("draw_rgba")
                if not isinstance(rgba, list) or len(rgba) != 4 or any(type(channel) not in (int, float) or
                        not 0.0 <= channel <= 1.0 for channel in rgba):
                    errors.append("native production draw sample is malformed: " + point)
                    sample_errors = True
                    continue
                expected_pixel = point_expected[point][name]
                wrong_center = mode == "wrong-pixel" and name == "neutral" and point == "tile_center"
                if wrong_center:
                    if sample["expected_pixel"] != 0xF800 or sample["raw_pixel"] != 0x07E0 or \
                            sample["provider_pixel"] != 0x07E0 or sample["raw_available"] is not True or \
                            sample["provider_available"] is not True or not (
                                rgba[1] >= 0.75 and rgba[1] >= rgba[0] + 0.3 and rgba[1] >= rgba[2] + 0.3):
                        errors.append("wrong-pixel control changed output instead of expectation")
                    continue
                suppressed_press = mode == "suppress-input" and name == "pressed"
                if suppressed_press:
                    tile_point = point.startswith("tile_")
                    actual_pixel = 0x07E0 if tile_point else 0
                    expected_pixel = 0xF800 if tile_point else 0
                    if sample["expected_pixel"] != expected_pixel or sample["raw_pixel"] != actual_pixel or \
                            sample["provider_pixel"] != actual_pixel or sample["raw_available"] is not True or \
                            sample["provider_available"] is not True:
                        errors.append("suppressed-input control did not retain the neutral guest frame")
                        continue
                    if actual_pixel == 0x07E0:
                        draw_match = rgba[3] >= 0.999 and rgba[1] >= 0.75 and rgba[1] >= rgba[0] + 0.3 and rgba[1] >= rgba[2] + 0.3
                    else:
                        draw_match = rgba[3] >= 0.999 and rgba[0] <= 0.02 and rgba[1] <= 0.02 and rgba[2] <= 0.02
                    if not draw_match:
                        errors.append("suppressed-input control changed or lost production draw output")
                    continue
                if sample["expected_pixel"] != expected_pixel or sample["raw_pixel"] != expected_pixel or \
                        sample["provider_pixel"] != expected_pixel or sample["raw_available"] is not True or \
                        sample["provider_available"] is not True:
                    # The suppressed-input control must report that host output
                    # was cleared while the guest keeps sampling neutral.
                    if not (mode == "suppress-input" and name == "pressed" and
                            sample["raw_available"] is False and sample["provider_available"] is False and
                            sample["raw_pixel"] == 0 and sample["provider_pixel"] == 0):
                        errors.append("native raw/provider pixel differs at " + point)
                if expected_pixel == 0x07E0:
                    draw_match = rgba[3] >= 0.999 and rgba[1] >= 0.75 and rgba[1] >= rgba[0] + 0.3 and rgba[1] >= rgba[2] + 0.3
                elif expected_pixel == 0xF800:
                    draw_match = rgba[3] >= 0.999 and rgba[0] >= 0.75 and rgba[0] >= rgba[1] + 0.3 and rgba[0] >= rgba[2] + 0.3
                else:
                    draw_match = rgba[3] >= 0.999 and rgba[0] <= 0.02 and rgba[1] <= 0.02 and rgba[2] <= 0.02
                if not draw_match:
                    errors.append("production AppKit draw differs at " + point)
                    sample_errors = True
            if mode == "wrong-pixel" and name == "neutral":
                if item["poll"] <= 0 or item["busy"] != 0 or item["sampled"] != 0xFFFF or \
                        item["expected_sample"] != 0xFFFF or item["expected_pixel"] != 0xF800 or item["raw_pixel"] != 0x07E0 or \
                        item["provider_pixel"] != 0x07E0 or item["passed"] is not False or \
                        item["production_draw"] is not False:
                    errors.append("wrong-pixel control failed for an unrelated reason")
                continue
            if mode == "suppress-input" and name == "pressed":
                if item["sampled"] != 0xFFFF or item["busy"] != 0 or item["raw_available"] is not True or \
                        item["provider_available"] is not True or item["raw_pixel"] != 0x07E0 or \
                        item["provider_pixel"] != 0x07E0 or item["expected_sample"] != 0xFFFB or \
                        item["expected_pixel"] != 0xF800 or item["poll"] <= observations[0]["poll"] or \
                        item["production_draw"] is not False or item["passed"] is not False:
                    errors.append("suppressed-input control failed for an unrelated reason")
                continue
            if item["poll"] <= 0 or item["busy"] != 0 or item["sampled"] != samples[name] or \
                    item["expected_sample"] != samples[name] or item["raw_pixel"] != colors[name] or \
                    item["provider_pixel"] != colors[name] or item["expected_pixel"] != colors[name] or \
                    item["raw_available"] is not True or item["provider_available"] is not True or \
                    item["production_draw"] is not True or item["passed"] is not True:
                errors.append("native completed-poll or literal pixel oracle failed: " + name)
        if mode == "positive":
            if len(observations) == 4 and all(type(item.get("poll")) is int for item in observations):
                progress = [item["poll"] for item in observations[:3]]
                if not progress[0] < progress[1] < progress[2] or observations[3]["poll"] != observations[0]["poll"]:
                    errors.append("native guest progress did not advance/replay")
                if observations[0]["retired"] != observations[3]["retired"]:
                    errors.append("reset did not replay the same initial guest work")
            else:
                errors.append("native positive observation inventory is incomplete")
    if isinstance(observations, list) and observations:
        final = observations[-1]
        if isinstance(final, dict) and all(type(final.get(key)) is int for key in ("poll", "sampled", "busy")):
            if (value["final_poll"], value["final_sampled"], value["final_busy"]) != \
                    (final["poll"], final["sampled"], final["busy"]):
                errors.append("final mailbox does not match the last native observation")

    if expected_failure is None:
        if value["status"] != "passed" or value["failures"]:
            errors.append("positive native child did not pass cleanly")
        if value["events"] != 2 or value["dispatched_events"] != 3 or value["reset_count"] != 1:
            errors.append("positive event/reset counts differ")
    else:
        if value["status"] != "expected_failure" or value["failures"] != [expected_failure]:
            errors.append("native negative did not report its exact semantic failure")
        if mode == "missing-output" and not missing_output_valid:
            errors.append("missing-output control lacks a verified no-stale-frame observation")
        expected_counts = {"suppress-input": (1, 1, 0), "wrong-pixel": (0, 0, 0), "missing-output": (0, 0, 0)}
        if mode in expected_counts and (value["events"], value["dispatched_events"], value["reset_count"]) != expected_counts[mode]:
            errors.append("native negative event/reset counts differ")
    return errors


def _bounded_child(name: str, argv: list[str], timeout: float, *, expected_code: int = 0,
    output_limit: int = 262144) -> dict:
    started = time.monotonic()
    try:
        result = common.execute(argv, timeout=timeout)
    except common.Refusal as error:
        raise DriverError("BUILD_OR_ADMISSION", f"{name}: {error}") from error
    if result.returncode != expected_code:
        raise DriverError("BUILD_OR_ADMISSION", f"{name} exited {result.returncode}: {result.stderr[-2000:]}")
    if len(result.stdout.encode()) + len(result.stderr.encode()) > output_limit:
        raise DriverError("OUTPUT_LIMIT", name + " exceeded its output bound")
    return {"name": name, "category": "PASS", "exit_code": result.returncode,
        "duration_seconds": round(time.monotonic() - started, 3)}


def _old_fixture(run_dir: Path, timeout: int, report: dict) -> Path:
    """Generate the unchanged old target's resource from admitted public source."""
    fixture = run_dir / "interactive.bin"
    report["stages"].append(_bounded_child("legacy_fixture_encode", [sys.executable, "-I",
        ROOT / "tools/encode_interactive_fixture.py", "--source", "tests/test_interactive_devices.c",
        "--case", "case_interactive_guest_words", "--output", fixture], timeout))
    if fixture.is_symlink() or fixture.stat().st_size != 484 or common.sha(fixture, 1024) != OLD_GUEST_SHA256:
        raise DriverError("IDENTITY_MISMATCH", "source-built legacy resource differs")
    return fixture


def _build_native(scratch: Path, toolchain: Path, run_dir: Path, timeout: int, report: dict) -> tuple[Path, Path, str, dict]:
    admitted = guest.admit(scratch, toolchain, timeout=timeout)
    guest_path = scratch / "guest/guest.bin"
    image = admitted["image"]
    image_sha = image["sha256"]
    if common.sha(guest_path, 65536) != image_sha or guest_path.stat().st_size != image["bytes"]:
        raise DriverError("IDENTITY_MISMATCH", "admitted interactive image changed before host build")
    core_sources = _source_hashes(CORE_INPUTS)
    host_sources = _source_hashes(HOST_INPUTS)
    run_dir.mkdir(parents=True, exist_ok=False)
    sdk = run_dir / "sdk"
    core_build = ROOT / "build-phase9-core"
    build_id_file = core_build / "identity-Release.txt"
    if not build_id_file.is_file():
        raise DriverError("MISSING_ARTIFACT", "current Core Release build identity is missing")
    cached_build_id = common.bounded(build_id_file, 128).decode("ascii").strip()
    old_fixture = _old_fixture(run_dir, timeout, report)
    report["identity"] = {"image_bytes": image["bytes"], "image_sha256": image_sha,
        "manifest_sha256": common.sha(scratch / "guest/manifest.json"),
        "guest_sources": admitted["sources"], "guest_recipes": admitted["recipes"],
        "guest_tools": admitted["tools"], "core_build_id_before_build": cached_build_id, "core_source_files": core_sources,
        "core_source_sha256": _manifest_digest(core_sources),
        "host_source_files": host_sources, "host_source_sha256": _manifest_digest(host_sources),
        "old_guest_sha256": OLD_GUEST_SHA256}
    stages = report["stages"]
    stages.append(_bounded_child("core_release_build", ["cmake", "--build", core_build,
        "--config", "Release", "--parallel", "2"], timeout))
    if _manifest_digest(_source_hashes(CORE_INPUTS)) != _manifest_digest(core_sources):
        raise DriverError("IDENTITY_MISMATCH", "Core sources changed during the current Release build")
    build_id = common.bounded(build_id_file, 128).decode("ascii").strip()
    if re.fullmatch(r"dreamblast-[0-9a-f]{64}", build_id) is None:
        raise DriverError("IDENTITY_MISMATCH", "current Core build identity is malformed")
    report["identity"]["core_build_id"] = build_id
    stages.append(_bounded_child("install_current_sdk", ["cmake", "--install", core_build,
        "--config", "Release", "--prefix", sdk], timeout))
    config = sdk / "lib/cmake/Dreamblast/DreamblastConfig.cmake"
    config_text = common.bounded(config, 1024 * 1024).decode("utf-8")
    match = re.search(r'set\(Dreamblast_BUILD_ID "(dreamblast-[0-9a-f]{64})"\)', config_text)
    if match is None or match.group(1) != build_id:
        raise DriverError("IDENTITY_MISMATCH", "installed SDK differs from the current Core build")
    host_build = run_dir / "host-build"
    configure = ["cmake", "-S", ROOT / "tools/macos", "-B", host_build,
        "-DDreamblast_EXPECTED_PREFIX=" + str(sdk), "-DDreamblast_EXPECTED_BUILD_ID=" + build_id,
        "-DDreamblast_GUEST_FILE=" + str(old_fixture), "-DDreamblast_INTERACTIVE_GUEST_FILE=" + str(guest_path),
        "-DDreamblast_INTERACTIVE_GUEST_BYTES=" + str(image["bytes"]),
        "-DDreamblast_INTERACTIVE_GUEST_SHA256=" + image_sha,
        "-DDreamblast_DIR=" + str(sdk / "lib/cmake/Dreamblast"), "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF", "-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF",
        "-DCMAKE_FIND_USE_PACKAGE_ROOT_PATH=OFF", "-DCMAKE_FIND_USE_CMAKE_ENVIRONMENT_PATH=OFF"]
    stages.append(_bounded_child("native_configure", configure, timeout))
    stages.append(_bounded_child("native_build", ["cmake", "--build", host_build, "--config", "Release",
        "--target", "dreamblast-interactive-host", "dreamblast-interactive-selftest", "--parallel", "2"], timeout))
    production_bundle = host_build / "dreamblast-interactive-host.app"
    test_bundle = host_build / "dreamblast-interactive-selftest.app"
    for bundle in (production_bundle, test_bundle):
        bundled = bundle / "Contents/Resources/guest.bin"
        if bundled.is_symlink() or bundled.stat().st_size != image["bytes"] or common.sha(bundled, 65536) != image_sha:
            raise DriverError("IDENTITY_MISMATCH", "built AppKit bundle does not contain the admitted image")
    executable = test_bundle / "Contents/MacOS/dreamblast-interactive-selftest"
    production_executable = production_bundle / "Contents/MacOS/dreamblast-interactive-host"
    executable_sha = common.sha(executable, 256 * 1024 * 1024)
    report["identity"].update({"host_executable_sha256": common.sha(production_executable, 256 * 1024 * 1024),
        "selftest_executable_sha256": executable_sha, "core_source_sha256_after_build": _manifest_digest(_source_hashes(CORE_INPUTS)),
        "host_source_sha256_after_build": _manifest_digest(_source_hashes(HOST_INPUTS))})
    if report["identity"]["core_source_sha256_after_build"] != report["identity"]["core_source_sha256"] or \
            report["identity"]["host_source_sha256_after_build"] != report["identity"]["host_source_sha256"]:
        raise DriverError("IDENTITY_MISMATCH", "Core or native host sources changed during build")
    report["identity"]["sdk_archive_sha256"] = common.sha(sdk / "lib/libdreamblast_core.a", 256 * 1024 * 1024)
    report["identity"]["installed_package_sha256"] = common.sha(config)
    return executable, production_executable, build_id, {"image_sha256": image_sha,
        "executable_sha256": executable_sha, "production_executable_sha256": report["identity"]["host_executable_sha256"]}


def _run_native(name: str, executable: Path, run_dir: Path, run_id: str, mode: str,
    timeout: int, expected: dict, build_id: str, report: dict) -> dict:
    native_report = run_dir / f"{name}.json"
    if native_report.exists() or native_report.is_symlink():
        raise DriverError("IDENTITY_MISMATCH", "native report destination already exists")
    argv = [str(executable), "--report", str(native_report), "--run-id", run_id, "--mode", mode]
    started = time.monotonic()
    process = subprocess.Popen(argv, cwd=ROOT, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
        stderr=subprocess.PIPE, start_new_session=True, bufsize=0)
    assert process.stdout is not None and process.stderr is not None
    selector = selectors.DefaultSelector()
    output = {process.stdout: bytearray(), process.stderr: bytearray()}
    for stream in output:
        os.set_blocking(stream.fileno(), False)
        selector.register(stream, selectors.EVENT_READ, output[stream])
    owned_image_seen = False
    reason = None
    def kill_owned_group() -> None:
        try:
            # start_new_session makes process.pid the dedicated group ID; this
            # remains true when the leader exits but a descendant holds pipes.
            os.killpg(process.pid, signal.SIGKILL)
        except (ProcessLookupError, PermissionError):
            pass

    try:
        while selector.get_map() or process.poll() is None:
            remaining = timeout - (time.monotonic() - started)
            if remaining <= 0:
                reason = "TIMEOUT"
                break
            if _process_image_path(process.pid) == executable.resolve():
                owned_image_seen = True
            for key, _ in selector.select(min(remaining, 0.05)):
                chunk = os.read(key.fileobj.fileno(), 8192)
                if not chunk:
                    selector.unregister(key.fileobj)
                    continue
                key.data.extend(chunk)
                if len(output[process.stdout]) + len(output[process.stderr]) > 262144:
                    reason = "OUTPUT_LIMIT"
                    break
            if reason is not None:
                break
    except BaseException:
        kill_owned_group()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            pass
        process.stdout.close()
        process.stderr.close()
        raise
    finally:
        selector.close()
    if reason is not None:
        kill_owned_group()
    try:
        returncode = process.wait(timeout=5)
    except subprocess.TimeoutExpired as error:
        kill_owned_group()
        raise DriverError("PROCESS_CLEANUP", "native process group did not exit after bounded cleanup") from error
    process.stdout.close()
    process.stderr.close()
    stdout = output[process.stdout].decode("utf-8", errors="replace")
    stderr = output[process.stderr].decode("utf-8", errors="replace")
    stage = {"name": name, "pid": process.pid, "process_group": process.pid,
        "category": reason or "PASS", "exit_code": returncode,
        "duration_seconds": round(time.monotonic() - started, 3),
        "owned_executable_observed": owned_image_seen, "executable_sha256": common.sha(executable, 256 * 1024 * 1024),
        "stdout_bytes": len(stdout.encode()), "stderr_bytes": len(stderr.encode())}
    report["stages"].append(stage)
    if reason is not None:
        raise DriverError(reason, f"native child {name} exceeded its bound")
    if not owned_image_seen or stage["executable_sha256"] != expected["executable_sha256"]:
        raise DriverError("OWNED_PROCESS", "native child executable could not be attributed to the launched process")
    try:
        native = common.strict(native_report)
    except (OSError, common.Refusal) as error:
        raise DriverError("MISSING_OUTPUT", f"native child omitted a valid report: {error}") from error
    errors = validate_native_report(native, mode=mode, run_id=run_id, pid=process.pid,
        build_id=build_id, image_sha256=expected["image_sha256"],
        executable_sha256=expected["executable_sha256"],
        expected_failure=NEGATIVE_REASONS.get(mode) if mode != "positive" else None)
    if native.get("status") == "unavailable":
        if errors != ["unavailable native evidence cannot qualify the compiled host"]:
            raise DriverError("NATIVE_ORACLE", "; ".join(errors))
        stage["category"] = "FOREGROUND_UNAVAILABLE"
        stage["injected_events"] = native.get("events")
        stage["detail"] = "own visible, active, key window preflight failed before event injection"
        return native
    expected_exit = 0 if mode == "positive" else 1
    if returncode != expected_exit:
        errors.append("native child exit status differs from its semantic lane")
    if stderr.strip() and not (mode != "positive" and stderr.strip() == "INTERACTIVE_EXPECTED_FAILURE: " + NEGATIVE_REASONS[mode]):
        errors.append("native child wrote an unexpected diagnostic")
    if errors:
        raise DriverError("NATIVE_ORACLE", "; ".join(errors))
    stage["category"] = "PASS"
    stage["semantic_result"] = native["status"]
    return native


def _run_app_bundle(name: str, bundle: Path, executable: Path, run_dir: Path, run_id: str,
    mode: str, timeout: int, expected: dict, build_id: str, report: dict, *,
    background: bool) -> dict:
    """Launch a real AppKit bundle through LaunchServices and validate its own report."""
    native_report = run_dir / f"{name}.json"
    if native_report.exists() or native_report.is_symlink():
        raise DriverError("IDENTITY_MISMATCH", "native report destination already exists")
    arguments = ["--report", str(native_report), "--run-id", run_id, "--mode", mode]
    launch_services.RUN = {"stages": [], "durations_seconds": {}}
    replacements = ((str(ROOT), "<workspace>"),)
    try:
        pid = launch_services.run_launch_services(name, bundle, executable, arguments,
            native_report, run_id, timeout, replacements, background=background)
    except launch_services.CheckFailure as error:
        stages = launch_services.RUN.get("stages", [])
        stage = dict(stages[-1]) if stages else {"name": name, "category": error.category}
        stage["name"] = name
        stage["duration_seconds"] = launch_services.RUN.get("durations_seconds", {}).get(name)
        stage["detail"] = str(error)[-4000:]
        report["stages"].append(stage)
        raise DriverError(error.category, str(error)[-4000:]) from error
    stages = launch_services.RUN.get("stages", [])
    if len(stages) != 1 or stages[0].get("pid") != pid:
        raise DriverError("OWNED_PROCESS", "LaunchServices did not return one attributable app process")
    stage = dict(stages[0])
    stage["duration_seconds"] = launch_services.RUN.get("durations_seconds", {}).get(name)
    report["stages"].append(stage)
    try:
        native = common.strict(native_report)
    except (OSError, common.Refusal) as error:
        raise DriverError("MISSING_OUTPUT", f"native app omitted a valid report: {error}") from error
    errors = validate_native_report(native, mode=mode, run_id=run_id, pid=pid,
        build_id=build_id, image_sha256=expected["image_sha256"],
        executable_sha256=expected["executable_sha256"],
        expected_failure=NEGATIVE_REASONS.get(mode) if mode != "positive" else None)
    if native.get("status") == "unavailable":
        if errors != ["unavailable native evidence cannot qualify the compiled host"]:
            raise DriverError("NATIVE_ORACLE", "; ".join(errors))
        stage["category"] = "FOREGROUND_UNAVAILABLE"
        stage["injected_events"] = native.get("events")
        stage["detail"] = "own visible, active, key window preflight failed before event injection"
        return native
    expected_exit = 0 if mode == "positive" else 1
    if native.get("exit_code") != expected_exit:
        errors.append("native app-declared exit code differs from its semantic lane")
    if stage.get("category") != "PASS":
        errors.append("LaunchServices did not observe the expected attributed app lifetime")
    if errors:
        raise DriverError("NATIVE_ORACLE", "; ".join(errors))
    stage["category"] = "PASS"
    stage["semantic_result"] = native["status"]
    stage["app_declared_exit_code"] = native["exit_code"]
    return native


def _run_production_smoke(bundle: Path, executable: Path, run_dir: Path, run_id: str,
    timeout: int, expected: dict, build_id: str, report: dict) -> dict:
    """Check the production compiled bundle's default guest without taking focus."""
    name = "production_background_smoke"
    native_report = run_dir / f"{name}.json"
    if native_report.exists() or native_report.is_symlink():
        raise DriverError("IDENTITY_MISMATCH", "production smoke report destination already exists")
    arguments = ["--quiet-smoke", "--smoke-ms", "500", "--smoke-report", str(native_report),
        "--report-run-id", run_id]
    launch_services.RUN = {"stages": [], "durations_seconds": {}}
    replacements = ((str(ROOT), "<workspace>"),)
    try:
        pid = launch_services.run_launch_services(name, bundle, executable, arguments,
            native_report, run_id, min(timeout, 10), replacements, background=True)
    except launch_services.CheckFailure as error:
        stages = launch_services.RUN.get("stages", [])
        stage = dict(stages[-1]) if stages else {"name": name, "category": error.category}
        stage["name"] = name
        stage["duration_seconds"] = launch_services.RUN.get("durations_seconds", {}).get(name)
        stage["detail"] = str(error)[-4000:]
        report["stages"].append(stage)
        raise DriverError(error.category, str(error)[-4000:]) from error
    stages = launch_services.RUN.get("stages", [])
    if len(stages) != 1 or stages[0].get("pid") != pid:
        raise DriverError("OWNED_PROCESS", "LaunchServices did not return one attributed production app")
    stage = dict(stages[0])
    stage["duration_seconds"] = launch_services.RUN.get("durations_seconds", {}).get(name)
    report["stages"].append(stage)
    try:
        native = common.strict(native_report)
    except (OSError, common.Refusal) as error:
        raise DriverError("MISSING_OUTPUT", f"production app omitted a valid report: {error}") from error
    required = {"run_id", "pid", "build_id", "api_revision", "fixture_mode", "fixture_sha256",
        "executable_sha256", "window_visible", "window_key", "application_active", "quiet_requested",
        "queue_volume_status", "queue_volume", "callback_entries", "callback_exits",
        "callbacks_balanced_at_dispose", "synchronous_dispose_succeeded", "queue_disposals",
        "stop_status", "dispose_status", "interactive_guest"}
    if set(native) != required or native.get("run_id") != run_id or native.get("pid") != pid or \
            native.get("build_id") != build_id or native.get("api_revision") != API_REVISION or \
            native.get("fixture_mode") != "bundle_default" or native.get("fixture_sha256") != expected["image_sha256"] or \
            native.get("executable_sha256") != expected["production_executable_sha256"] or \
            native.get("window_visible") != 1 or native.get("quiet_requested") is not True or \
            native.get("queue_volume_status") != 0 or type(native.get("queue_volume")) not in (int, float) or \
            native.get("queue_volume") != 0 or type(native.get("callback_entries")) is not int or \
            native.get("callback_entries") < 1 or native.get("callbacks_balanced_at_dispose") != 1 or \
            native.get("synchronous_dispose_succeeded") != 1 or stage.get("category") != "PASS":
        raise DriverError("NATIVE_ORACLE", "production background smoke identity, lifetime, or default image is incomplete")
    guest_evidence = native["interactive_guest"]
    guest_keys = {"image_sha256", "poll", "sampled", "busy", "retired", "has_progress",
        "raw_pixel_available", "raw_pixel"}
    if not isinstance(guest_evidence, dict) or set(guest_evidence) != guest_keys or \
            guest_evidence.get("image_sha256") != expected["image_sha256"] or \
            type(guest_evidence.get("poll")) is not int or guest_evidence["poll"] <= 0 or \
            type(guest_evidence.get("sampled")) is not int or guest_evidence["sampled"] != 0xFFFF or \
            type(guest_evidence.get("busy")) is not int or guest_evidence["busy"] != 0 or \
            type(guest_evidence.get("retired")) is not int or guest_evidence["retired"] < 0 or \
            guest_evidence.get("has_progress") is not True or guest_evidence.get("raw_pixel_available") is not True or \
            type(guest_evidence.get("raw_pixel")) is not int or guest_evidence["raw_pixel"] != 0x07E0:
        raise DriverError("NATIVE_ORACLE", "production smoke did not prove a fresh neutral poll and green raw pixel")
    report["production_smoke"] = {"status": "passed", "pid": pid,
        "report": f"native/runs/{run_id}/{name}.json", "fixture_sha256": native["fixture_sha256"],
        "poll": guest_evidence["poll"], "sampled": guest_evidence["sampled"],
        "busy": guest_evidence["busy"], "raw_pixel": guest_evidence["raw_pixel"]}
    stage["semantic_result"] = "default_compiled_guest_visible_background_smoke"
    return native


def native_runs(scratch: Path) -> Path:
    native = scratch / "native"
    if native.is_symlink() or (native.exists() and not native.is_dir()):
        raise DriverError("INVALID_METADATA", "native parent must be an owned directory")
    native.mkdir(exist_ok=True)
    runs = native / "runs"
    if runs.is_symlink() or (runs.exists() and not runs.is_dir()):
        raise DriverError("INVALID_METADATA", "native run directory cannot be a link")
    runs.mkdir(exist_ok=True)
    common.output_path(native / "latest-run.txt")
    return runs


def write_latest(scratch: Path, run_id: str) -> None:
    if re.fullmatch(r"[0-9a-f]{32}", run_id) is None:
        raise DriverError("INVALID_METADATA", "invalid native run marker")
    native = native_runs(scratch).parent
    latest = common.output_path(native / "latest-run.txt")
    descriptor, temporary = tempfile.mkstemp(prefix=".latest-", dir=native)
    try:
        with os.fdopen(descriptor, "w") as stream:
            stream.write(run_id + "\n")
        os.replace(temporary, latest)
    finally:
        Path(temporary).unlink(missing_ok=True)


def run(action: str, scratch_value: str, toolchain_value: str, timeout: int) -> dict:
    scratch = guest.workspace(scratch_value)
    toolchain = common.workspace(toolchain_value)
    run_id = uuid.uuid4().hex
    runs = native_runs(scratch)
    run_dir = runs / run_id
    report: dict = {"schema": 1, "run_id": run_id,
        "action": action, "status": "running", "stages": [], "native_results": [],
        "durations_seconds": {}, "limits": {"child_timeout_seconds": timeout, "output_bytes": 262144,
            "foreground_preflight_seconds": 5}}
    start = time.monotonic()
    try:
        if sys.platform != "darwin":
            raise DriverError("UNAVAILABLE", "native AppKit checks require macOS")
        executable, production_executable, build_id, expected = _build_native(scratch, toolchain,
            run_dir, timeout, report)
        production_bundle = run_dir / "host-build/dreamblast-interactive-host.app"
        test_bundle = run_dir / "host-build/dreamblast-interactive-selftest.app"
        _run_production_smoke(production_bundle, production_executable, run_dir, run_id,
            timeout, expected, build_id, report)
        positive = _run_app_bundle("native-positive", test_bundle, executable, run_dir, run_id,
            "positive", timeout, expected, build_id, report, background=False)
        report["native_results"].append({"name": "positive", "status": positive["status"],
            "report": f"native/runs/{run_id}/native-positive.json", "pid": positive["pid"]})
        if positive["status"] == "unavailable":
            report["status"] = "unavailable"
            report["failure_category"] = "FOREGROUND_UNAVAILABLE"
            report["detail"] = "No native events were injected; the own-window foreground preflight failed."
            return report
        if action == "verify-controls":
            for mode in NEGATIVE_REASONS:
                result = _run_app_bundle("native-" + mode, test_bundle, executable, run_dir,
                    run_id, mode, timeout, expected, build_id, report,
                    background=mode in ("wrong-pixel", "missing-output"))
                report["native_results"].append({"name": mode, "status": result["status"],
                    "expected_reason": NEGATIVE_REASONS[mode],
                    "report": f"native/runs/{run_id}/native-{mode}.json", "pid": result["pid"]})
                if result["status"] == "unavailable":
                    report["status"] = "unavailable"
                    report["failure_category"] = "FOREGROUND_UNAVAILABLE"
                    report["detail"] = "A control child lost the own-window foreground preflight before events."
                    return report
        if common.sha(scratch / "guest/manifest.json") != report["identity"]["manifest_sha256"] or \
                common.sha(scratch / "guest/guest.bin", 65536) != report["identity"]["image_sha256"]:
            raise DriverError("IDENTITY_MISMATCH", "admitted guest changed during native execution")
        if _manifest_digest(_source_hashes(CORE_INPUTS)) != report["identity"]["core_source_sha256"] or \
                _manifest_digest(_source_hashes(HOST_INPUTS)) != report["identity"]["host_source_sha256"]:
            raise DriverError("IDENTITY_MISMATCH", "Core or native source changed during execution")
        report["status"] = "passed"
        report["observations"] = ["appkit_keydown", "guest_completed_poll", "raw_frame_pixel",
            "provider_pixel", "production_draw", "appkit_keyup", "reset_replay"]
        if action == "verify-controls":
            report["observations"] += ["suppressed_input_control", "wrong_expected_pixel_control", "missing_output_control"]
        report["limitations"] = ["No window capture or physical display pixels were measured.",
            "The new guest has no PCM oracle; old-lane audio remains separate regression evidence."]
        return report
    except DriverError as error:
        report["status"] = "failed"
        report["failure_category"] = error.category
        report["detail"] = str(error)
        return report
    except (OSError, common.Refusal, ValueError, KeyError, TypeError) as error:
        report["status"] = "failed"
        report["failure_category"] = "HARNESS_ERROR"
        report["detail"] = str(error)
        return report
    finally:
        report["durations_seconds"]["total"] = round(time.monotonic() - start, 3)
        if run_dir.exists():
            common.write(run_dir / "report.json", report)
        write_latest(scratch, run_id)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("verify-positive", "verify-controls"))
    parser.add_argument("--scratch", default="build-phase10")
    parser.add_argument("--toolchain", default="build-phase9")
    parser.add_argument("--timeout", type=int, default=60)
    options = parser.parse_args()
    if not 1 <= options.timeout <= 60:
        parser.error("--timeout must be between 1 and 60 seconds")
    result = run(options.action, options.scratch, options.toolchain, options.timeout)
    print(json.dumps(result, sort_keys=True))
    if result["status"] == "passed":
        return 0
    if result["status"] == "unavailable":
        return 77
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
