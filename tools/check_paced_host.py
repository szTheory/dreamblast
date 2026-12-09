#!/usr/bin/env python3
"""Build and run the timer-paced guest in the native AppKit host, in the background by default.

The test executable is started directly from its AppKit bundle. This qualifies native host behavior but does not
qualify macOS LaunchServices delivery. Only verify-own-window may take focus, and only with --own-window authorised.
"""

from __future__ import annotations

import argparse
import fcntl
import importlib.util
import json
import os
from pathlib import Path
import re
import selectors
import shutil
import signal
import stat
import sys
import subprocess
import time
import uuid

ROOT = Path(__file__).resolve().parent.parent
TEXT_ROOT = ROOT
HOST_FILES = ("tools/macos/SceneHost.h", "tools/macos/SceneHost.m", "tools/macos/paced/CMakeLists.txt",
    "tools/macos/paced/paced_selftest.m", "tools/check_paced_host.py", "tools/paced_guest.py",
    "tests/fixtures/sh4/compiled_paced.json")
PACED_HOST_INPUTS = HOST_FILES
CONFIGURATION = "Release"
MODES = ("positive", "wrong-pixel", "missing-output", "suppress-input", "own-window")
CONTROLS = (("wrong-pixel", "WRONG_EXPECTED_PIXEL"), ("missing-output", "MISSING_OUTPUT"),
    ("suppress-input", "SUPPRESSED_INPUT"))
ACTIONS = ("build", "verify-positive", "verify-controls", "verify-own-window")
GREEN, RED = 0x07E0, 0xF800
NEUTRAL, PRESSED = 0xFFFF, 0xFFFB
JOURNEY_SAMPLED = [NEUTRAL] * 3 + [PRESSED] * 2 + [NEUTRAL] * 13 + [NEUTRAL]
FIRST_LAP_TICKS = 18
POSITIVE_OBSERVATIONS = ("tick-progress", "released", "responder-press", "responder-release",
    "cached-draw", "reset", "own-window-events")
OWN_WINDOW_OBSERVATIONS = ("tick-progress", "released", "os-press", "os-release",
    "cached-draw", "reset", "own-window-events")
CONTROL_OBSERVATIONS = {"wrong-pixel": ("tick-progress", "cached-draw"),
    "missing-output": ("tick-progress", "missing-output"),
    "suppress-input": ("tick-progress", "responder-press")}
BACKGROUND_OWN_WINDOW = {"authorised": False, "status": "unavailable", "reason": "not-authorised"}
UNAVAILABLE_REASONS = ("startup-not-ready", "preflight-failed")
STATUS_EXIT = {"passed": 0, "expected_failure": 1, "unavailable": 77, "failed": 1}
REPORT_KEYS = {"schema", "run_id", "pid", "mode", "status", "exit_code", "api_revision", "build_id",
    "image_sha256", "image_bytes", "executable_sha256", "window_visible", "window_key", "application_active",
    "responder_calls", "queued_events", "dispatched_events", "reset_count", "draw_count", "ticks",
    "observations", "failures", "preflight", "own_window"}
OBSERVATION_KEYS = {"name", "status", "reason", "tick", "sampled", "busy", "retired", "pixel"}
PREFLIGHT_KEYS = {"event", "visible", "active", "key", "first_responder", "events_before", "passed"}
RECORD_KEYS = {"schema", "run_id", "action", "status", "launch_method", "identity", "stages",
    "durations_seconds", "limits", "own_window"}
IDENTITY_KEYS = {"core_identity", "check_run_id", "check_sha256", "core_source_files", "core_source_sha256",
    "host_source_files", "host_source_sha256", "manifest_sha256", "image_sha256", "image_bytes",
    "host_executable_sha256", "selftest_executable_sha256", "sdk_archive_sha256", "core_archive_sha256",
    "installed_package_sha256"}
READ_LIMIT = 1024 * 1024
OUTPUT_LIMIT = 262144
LAUNCH_METHOD = "direct-executable"


def _load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load shared helpers")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


common = _load_module("paced_host_artifact", ROOT / "tools/compiled_artifact.py")
paced = _load_module("paced_host_guest", ROOT / "tools/paced_guest.py")
# Read-only import: bounded child and macOS process-image attribution.
shared = _load_module("paced_host_shared", ROOT / "tools/check_interactive_host.py")
DriverError = shared.DriverError
verification = _load_module("paced_host_verification", ROOT / "tools/verification.py")
# Fresh runs must report the revision the public header defines now.
API_REVISION = verification.header_api_revision()
CORE_FILES = tuple(paced.CORE_SOURCES)


def _manifest_digest(files: dict) -> str:
    return shared._manifest_digest(files)


def _hashes(paths) -> dict:
    return {name: common.sha(ROOT / name, 16 * 1024 * 1024) for name in paths}


def read_json(path, maximum: int = READ_LIMIT) -> dict:
    """Bounded read of one JSON object: no duplicate keys, no non-finite numbers, no trailing bytes."""
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise ValueError("duplicate JSON key")
            result[key] = value
        return result

    def constant(_):
        raise ValueError("non-finite JSON number")

    payload = common.bounded(Path(path), maximum)
    try:
        value = json.loads(payload.decode("utf-8"), object_pairs_hook=pairs, parse_constant=constant)
    except (UnicodeError, json.JSONDecodeError, RecursionError) as error:
        raise ValueError("malformed bounded JSON") from error
    if not isinstance(value, dict):
        raise ValueError("JSON object required")
    return value


def _int(value, low: int = 0, high: int = 2 ** 64) -> bool:
    return type(value) is int and low <= value <= high


def _hex(value, length: int) -> bool:
    return isinstance(value, str) and re.fullmatch("[0-9a-f]{%d}" % length, value) is not None


def _observation_shape(item) -> bool:
    return (isinstance(item, dict) and set(item) == OBSERVATION_KEYS and isinstance(item["name"], str)
        and isinstance(item["status"], str) and isinstance(item["reason"], str)
        and all(_int(item[key]) for key in ("tick", "sampled", "busy", "retired", "pixel")))


def _ticks_shape(value) -> bool:
    return (isinstance(value, list) and len(value) <= 64 and all(isinstance(row, list) and len(row) == 3
        and all(_int(cell) for cell in row) for row in value))


def _expect_mark(errors: list, item: dict, name: str, tick_row, pixel: int, sampled: int) -> None:
    """One passed observation must repeat its own row of the tick trace and carry the literal pixel."""
    if item["status"] == "unavailable":
        errors.append("native observation " + name + " was recorded unavailable and cannot count as passed")
    elif (item["status"] != "passed" or item["reason"] != "none" or item["busy"] != 0 or item["pixel"] != pixel
            or item["sampled"] != sampled or [item["tick"], item["sampled"], item["retired"]] != tick_row):
        errors.append("native observation " + name + " does not match its tick, controller word and tile colour")


def _journey(value: dict, errors: list, own: bool) -> None:
    names = OWN_WINDOW_OBSERVATIONS if own else POSITIVE_OBSERVATIONS
    observations = value["observations"]
    if not all(_observation_shape(item) for item in observations) or [item["name"] for item in observations] != list(names):
        errors.append("native semantic observation inventory differs")
        return
    ticks = value["ticks"]
    expected_ticks = list(range(1, FIRST_LAP_TICKS + 1)) + [1]
    if (not _ticks_shape(ticks) or [row[0] for row in ticks] != expected_ticks
            or [row[1] for row in ticks] != JOURNEY_SAMPLED):
        errors.append("native tick trace is not one completed tick per update with the literal input words")
        return
    lap = [row[2] for row in ticks[:FIRST_LAP_TICKS]]
    if lap != sorted(set(lap)) or lap[0] == 0 or ticks[FIRST_LAP_TICKS][2] != ticks[0][2]:
        errors.append("native guest work did not advance, or the reset did not replay the initial trace")
    rows = {item["name"]: item for item in observations}
    press, release = ("os-press", "os-release") if own else ("responder-press", "responder-release")
    _expect_mark(errors, rows["released"], "released", ticks[2], GREEN, NEUTRAL)
    _expect_mark(errors, rows[press], press, ticks[3], RED, PRESSED)
    _expect_mark(errors, rows[release], release, ticks[5], GREEN, NEUTRAL)
    _expect_mark(errors, rows["tick-progress"], "tick-progress", ticks[FIRST_LAP_TICKS - 1], GREEN, NEUTRAL)
    _expect_mark(errors, rows["cached-draw"], "cached-draw", ticks[FIRST_LAP_TICKS - 1], GREEN, NEUTRAL)
    _expect_mark(errors, rows["reset"], "reset", ticks[FIRST_LAP_TICKS], GREEN, NEUTRAL)
    window = rows["own-window-events"]
    zero = all(window[key] == 0 for key in ("tick", "sampled", "busy", "retired", "pixel"))
    if own:
        if window["status"] != "passed" or window["reason"] != "none" or not zero:
            errors.append("own-window events were not observed as passed")
    elif window["status"] != "unavailable" or window["reason"] != "not-authorised" or not zero:
        errors.append("background own-window observation must be unavailable with reason not-authorised")
    if value["failures"] != [] or value["status"] != "passed":
        errors.append("native journey did not pass cleanly")
    if value["reset_count"] != 1 or value["draw_count"] < len(ticks):
        errors.append("native reset or production draw counts differ")
    if own:
        if (value["responder_calls"], value["queued_events"], value["dispatched_events"]) != (0, 3, 3):
            errors.append("own-window event counts differ")
    elif (value["responder_calls"], value["queued_events"], value["dispatched_events"]) != (3, 0, 3):
        errors.append("responder-level event counts differ or an operating-system event was queued")


def _control(value: dict, errors: list, mode: str, reason: str) -> None:
    observations = value["observations"]
    names = CONTROL_OBSERVATIONS[mode]
    if not all(_observation_shape(item) for item in observations) or [item["name"] for item in observations] != list(names):
        errors.append("native control observation inventory differs")
        return
    if value["status"] != "expected_failure" or value["failures"] != [reason]:
        errors.append("native control did not report its exact semantic failure: " + reason)
    first, second = observations
    ticks = value["ticks"]
    if not _ticks_shape(ticks):
        errors.append("native control tick trace is malformed")
        return
    if (first["status"] != "passed" or first["reason"] != "none" or first["tick"] != 1 or first["sampled"] != NEUTRAL
            or first["busy"] != 0 or not ticks or [first["tick"], first["sampled"], first["retired"]] != ticks[0]):
        errors.append("native control did not first complete a neutral tick")
    if second["status"] != "failed" or second["reason"] != reason or second["busy"] != 0:
        errors.append("native control observation lacks its named failure")
    if mode == "wrong-pixel":
        if len(ticks) != 1 or second["tick"] != 1 or second["pixel"] != GREEN or second["sampled"] != NEUTRAL:
            errors.append("wrong-pixel control changed output instead of the expectation")
        counts = (0, 0, 0)
    elif mode == "missing-output":
        if (len(ticks) != 2 or second["tick"] != 2 or second["sampled"] != NEUTRAL or second["pixel"] != 0
                or [second["tick"], second["sampled"], second["retired"]] != ticks[1] or second["retired"] <= first["retired"]):
            errors.append("missing-output control did not clear the stale frame after a completed tick")
        counts = (0, 0, 0)
    else:
        if (len(ticks) != 2 or second["tick"] != 2 or second["sampled"] != NEUTRAL or second["pixel"] != GREEN
                or [second["tick"], second["sampled"], second["retired"]] != ticks[1] or second["retired"] <= first["retired"]):
            errors.append("suppressed-input control did not keep the released word and green tile")
        counts = (1, 0, 1)
    if (value["responder_calls"], value["queued_events"], value["dispatched_events"]) != counts or value["reset_count"] != 0:
        errors.append("native control event or reset counts differ")
    if value["draw_count"] < 1:
        errors.append("native control never drew through the production canvas")


def _own_window_unavailable(value: dict, errors: list) -> None:
    observations = value["observations"]
    if (not observations or not all(_observation_shape(item) for item in observations) or
            [item["name"] for item in observations] != ["own-window-events"]):
        errors.append("unavailable own-window result must carry exactly one own-window observation")
        return
    item = observations[0]
    if item["status"] != "unavailable" or item["reason"] not in UNAVAILABLE_REASONS:
        errors.append("unavailable own-window observation lacks its preflight reason")
    if value["failures"] != [] or value["own_window"] != {"authorised": True, "status": "unavailable",
            "reason": item["reason"]}:
        errors.append("unavailable own-window summary differs")
    preflight = value["preflight"]
    if (not isinstance(preflight, list) or not preflight or not all(isinstance(row, dict) and set(row) == PREFLIGHT_KEYS
            for row in preflight) or preflight[-1].get("passed") is not False
            or any(row.get("passed") is not True for row in preflight[:-1])):
        errors.append("unavailable own-window result has no failed foreground condition")
    if value["queued_events"] != value["dispatched_events"] or value["responder_calls"] != 0:
        errors.append("events were left queued or delivered after the failed preflight")


def validate_report(value: object, *, mode: str, run_id: str, pid: int, build_id: str, image_sha256: str,
    image_bytes: int, executable_sha256: str) -> list:
    """Every reason one native self-test report cannot count; an empty list means it is exactly what it claims."""
    if not isinstance(value, dict) or set(value) != REPORT_KEYS:
        return ["native report is incomplete or contains unknown fields"]
    errors: list = []
    if mode not in MODES:
        return ["native report mode is unknown"]
    own = mode == "own-window"
    if type(value["schema"]) is not int or value["schema"] != 1:
        errors.append("native schema is invalid")
    if value["run_id"] != run_id or type(value["pid"]) is not int or value["pid"] != pid or value["mode"] != mode:
        errors.append("native run, process, or mode identity is stale")
    if value["build_id"] != build_id or type(value["api_revision"]) is not int or value["api_revision"] != API_REVISION:
        errors.append("native Core identity or API revision differs")
    if value["image_sha256"] != image_sha256 or type(value["image_bytes"]) is not int or value["image_bytes"] != image_bytes:
        errors.append("native image identity differs")
    if value["executable_sha256"] != executable_sha256:
        errors.append("native executable identity differs")
    status = value["status"]
    if not isinstance(status, str) or status not in STATUS_EXIT or type(value["exit_code"]) is not int or \
            value["exit_code"] != STATUS_EXIT[status]:
        errors.append("native report's declared exit code differs from its semantic result")
    for key in ("responder_calls", "queued_events", "dispatched_events", "reset_count", "draw_count"):
        if not _int(value[key], 0, 1 << 32):
            errors.append("native counter is invalid: " + key)
    for key in ("window_visible", "window_key", "application_active"):
        if type(value[key]) is not bool:
            errors.append("native boolean primitive is invalid: " + key)
    if not isinstance(value["failures"], list) or any(not isinstance(item, str) for item in value["failures"]):
        errors.append("native failure list is malformed")
    if not isinstance(value["observations"], list) or not _ticks_shape(value["ticks"]) or \
            not isinstance(value["preflight"], list) or not isinstance(value["own_window"], dict):
        errors.append("native observation, tick or own-window collections are malformed")
    if errors:
        return errors
    if own and status == "unavailable":
        _own_window_unavailable(value, errors)
        return errors
    if not own:
        if value["queued_events"] != 0:
            errors.append("operating-system events were queued in a background mode")
        if value["window_visible"] is not True or value["window_key"] is not False or value["application_active"] is not False:
            errors.append("background run was not a visible, non-key, inactive window")
        if value["own_window"] != BACKGROUND_OWN_WINDOW:
            errors.append("background own-window summary must be unavailable with reason not-authorised")
        if value["preflight"] != []:
            errors.append("background run recorded a foreground preflight")
    else:
        if value["own_window"] != {"authorised": True, "status": "passed", "reason": "none"}:
            errors.append("own-window passed requires an authorised run with delivered events")
        if value["dispatched_events"] <= 0:
            errors.append("own-window passed with no dispatched events")
        if (value["window_visible"], value["window_key"], value["application_active"]) != (True, True, True):
            errors.append("own-window run did not keep its window visible, key and active")
        preflight = value["preflight"]
        if (len(preflight) != 3 or not all(isinstance(row, dict) and set(row) == PREFLIGHT_KEYS and row["passed"] is True
                for row in preflight) or [row["event"] for row in preflight] != ["space-down", "space-up", "r-reset"]):
            errors.append("own-window foreground preflight inventory differs")
    if mode in ("positive", "own-window"):
        _journey(value, errors, own)
    else:
        _control(value, errors, mode, dict(CONTROLS)[mode])
    return errors


def _stage_errors(record: dict, modes: list, kind: str) -> list:
    errors = []
    stages = {stage.get("name"): stage for stage in record["stages"] if isinstance(stage, dict)}
    for mode in modes:
        stage = stages.get("native-" + mode)
        report = record["reports"][mode] if "reports" in record else record["report"]
        if stage is None:
            errors.append("missing launch stage for " + mode)
            continue
        accepted = ("FOREGROUND_UNAVAILABLE",) if report["status"] == "unavailable" else ("PASS",)
        if (stage.get("category") not in accepted or type(stage.get("pid")) is not int or stage["pid"] <= 1
                or stage["pid"] != report["pid"]
                or stage.get("exit_code") != report["exit_code"]
                or stage.get("launch_method") != LAUNCH_METHOD
                or stage.get("background_requested") is not (kind != "own-window")
                or stage.get("process_group") != stage.get("pid")
                or stage.get("owned_executable_observed") is not True
                or stage.get("launched_executable_sha256") != record["identity"]["selftest_executable_sha256"]):
            errors.append("direct launch stage for " + mode + " is not attributable to the selftest executable")
    return errors


def validate_record(record: object, *, expect: dict, kind: str) -> list:
    """Re-check a run record against the current inputs named by expect; kind is positive, controls or own-window."""
    if kind not in ("positive", "controls", "own-window"):
        return ["unknown record kind"]
    if not isinstance(record, dict) or set(record) != RECORD_KEYS | ({"reports"} if kind == "controls" else {"report"}):
        return ["run record is incomplete or contains unknown fields"]
    errors: list = []
    if type(record["schema"]) is not int or record["schema"] != 2 or not _hex(record["run_id"], 32):
        errors.append("run record schema or run id is invalid")
    if record["launch_method"] != LAUNCH_METHOD:
        errors.append("run did not use the approved direct executable launch path")
    if record["action"] != {"positive": "verify-positive", "controls": "verify-controls",
            "own-window": "verify-own-window"}[kind]:
        errors.append("run record belongs to another action")
    identity = record["identity"]
    if not isinstance(identity, dict) or set(identity) != IDENTITY_KEYS:
        return errors + ["run identity is incomplete or contains unknown fields"]
    if identity["core_identity"] != expect["core_identity"]:
        errors.append("run used another Core identity than the canonical check")
    if identity["core_source_files"] != expect["core_source_files"] or \
            identity["core_source_sha256"] != _manifest_digest(expect["core_source_files"]):
        errors.append("a Core input changed after the run")
    if identity["host_source_files"] != expect["host_source_files"] or \
            identity["host_source_sha256"] != _manifest_digest(expect["host_source_files"]):
        errors.append("a paced host input changed after the run")
    if identity["image_sha256"] != expect["image_sha256"] or identity["image_bytes"] != expect["image_bytes"] or \
            identity["manifest_sha256"] != expect["manifest_sha256"]:
        errors.append("run used another paced image than the current admission")
    if any(identity[key] != expect.get(key) for key in ("check_run_id", "check_sha256")):
        errors.append("run belongs to another canonical check")
    for key in ("check_run_id", "check_sha256", "host_executable_sha256", "selftest_executable_sha256",
            "sdk_archive_sha256", "core_archive_sha256", "installed_package_sha256"):
        if not (_hex(identity[key], 32) if key == "check_run_id" else _hex(identity[key], 64)):
            errors.append("run identity digest is malformed: " + key)
    if errors:
        return errors
    modes = ["positive"] if kind == "positive" else ["own-window"] if kind == "own-window" else [m for m, _ in CONTROLS]
    reports = record["reports"] if kind == "controls" else {modes[0]: record["report"]}
    if not isinstance(reports, dict) or sorted(reports) != sorted(modes):
        return ["run record holds the wrong native reports"]
    for mode in modes:
        report = reports[mode]
        errors.extend(mode + ": " + text for text in validate_report(report, mode=mode, run_id=record["run_id"],
            pid=report.get("pid") if isinstance(report, dict) else -1, build_id=identity["core_identity"],
            image_sha256=identity["image_sha256"], image_bytes=identity["image_bytes"],
            executable_sha256=identity["selftest_executable_sha256"]))
    if errors:
        return errors
    errors.extend(_stage_errors(record, modes, kind))
    if kind == "positive":
        first = reports["positive"]["ticks"][0]
        trace = expect.get("trace")
        if trace and trace["ticks"][0] == 1 and first[2] != trace["retired"][0]:
            errors.append("tick 1 completed at another retired count than the measured trace")
        if record["status"] != "passed" or record["own_window"] != BACKGROUND_OWN_WINDOW:
            errors.append("positive record must be passed with own-window unavailable (not-authorised)")
    elif kind == "controls":
        if record["status"] != "passed" or record["own_window"] != BACKGROUND_OWN_WINDOW:
            errors.append("controls record must be passed with own-window unavailable (not-authorised)")
    else:
        report = reports["own-window"]
        if record["own_window"] != report["own_window"] or record["status"] != ("passed" if report["status"] == "passed" else "unavailable"):
            errors.append("own-window record summary differs from its native report")
    return errors


def own_window_status(record: dict) -> str:
    """passed only for an authorised run that delivered events; every other record is unavailable."""
    window = record.get("own_window") if isinstance(record, dict) else None
    report = record.get("report") if isinstance(record, dict) else None
    if (isinstance(window, dict) and window.get("authorised") is True and window.get("status") == "passed"
            and isinstance(report, dict) and type(report.get("dispatched_events")) is int and report["dispatched_events"] > 0):
        return "passed"
    return "unavailable"


def build_directory(value) -> Path:
    candidate = Path(value)
    candidate = candidate if candidate.is_absolute() else ROOT / candidate
    if candidate.is_symlink() or candidate.resolve().parent != ROOT or not candidate.name.startswith("build"):
        raise DriverError("INVALID_METADATA", "build directory containment")
    return candidate.resolve()


def expectation(build: Path, scratch: Path, toolchain: Path, timeout: int) -> dict:
    """What a record must equal today: the canonical Release check, the current Core, host and image inputs."""
    try:
        verification.require_public_text(TEXT_ROOT)
    except ValueError as error:
        raise DriverError("PUBLIC_TEXT", str(error)) from error
    identity_file = build / ("identity-" + CONFIGURATION + ".txt")
    identity = common.bounded(identity_file, 128).decode("ascii").strip()
    if re.fullmatch(r"dreamblast-[0-9a-f]{64}", identity) is None:
        raise DriverError("IDENTITY_MISMATCH", "current Core build identity is malformed")
    check_path = build / "evidence/check.json"
    check = read_json(check_path)
    if (check.get("outcome") != "passed" or check.get("tier") != "full" or check.get("configuration") != CONFIGURATION
            or check.get("build_identity") != identity or not _hex(check.get("run_id"), 32)):
        raise DriverError("MISSING_ARTIFACT", "no passing full-tier canonical Release check for this identity")
    core = _hashes(CORE_FILES)
    artifacts = check.get("artifacts")
    if not isinstance(artifacts, dict) or any(artifacts.get("verification_source:" + name) != digest
            for name, digest in core.items()):
        raise DriverError("IDENTITY_MISMATCH", "a Core input differs from the canonical check that built the identity")
    admitted = paced.admit(scratch, toolchain, timeout=timeout)
    return {"core_identity": identity, "check_run_id": check["run_id"], "check_sha256": common.sha(check_path),
        "core_source_files": core, "host_source_files": _hashes(PACED_HOST_INPUTS),
        "manifest_sha256": common.sha(scratch / "guest/manifest.json"), "image_sha256": admitted["image"]["sha256"],
        "image_bytes": admitted["image"]["bytes"], "trace": paced.fixture()["measured_trace"]}


def _build_native(build: Path, scratch: Path, toolchain: Path, run_dir: Path, timeout: int, report: dict) -> tuple:
    expect = expectation(build, scratch, toolchain, timeout)
    guest_path = scratch / "guest/guest.bin"
    image_sha, image_bytes = expect["image_sha256"], expect["image_bytes"]
    if common.sha(guest_path, 65536) != image_sha or guest_path.stat().st_size != image_bytes:
        raise DriverError("IDENTITY_MISMATCH", "admitted paced image changed before the host build")
    core_before = expect["core_source_files"]
    host_before = expect["host_source_files"]
    targets = read_json(build / ("targets-" + CONFIGURATION + ".json"))
    core_archive = Path(targets["archive"])
    run_dir.mkdir(parents=True, exist_ok=False)
    sdk = run_dir / "sdk"
    stages = report["stages"]
    stages.append(shared._bounded_child("install_current_sdk", ["cmake", "--install", build, "--config",
        CONFIGURATION, "--prefix", sdk], timeout))
    config = sdk / "lib/cmake/Dreamblast/DreamblastConfig.cmake"
    match = re.search(r'set\(Dreamblast_BUILD_ID "(dreamblast-[0-9a-f]{64})"\)',
        common.bounded(config, 1024 * 1024).decode("utf-8"))
    if match is None or match.group(1) != expect["core_identity"]:
        raise DriverError("IDENTITY_MISMATCH", "installed SDK differs from the canonical Release build")
    host_build = run_dir / "host-build"
    configure = ["cmake", "-S", ROOT / "tools/macos/paced", "-B", host_build,
        "-DDreamblast_EXPECTED_PREFIX=" + str(sdk), "-DDreamblast_EXPECTED_BUILD_ID=" + expect["core_identity"],
        "-DDreamblast_PACED_GUEST_FILE=" + str(guest_path), "-DDreamblast_PACED_GUEST_BYTES=" + str(image_bytes),
        "-DDreamblast_PACED_GUEST_SHA256=" + image_sha, "-DDreamblast_DIR=" + str(sdk / "lib/cmake/Dreamblast"),
        "-DCMAKE_BUILD_TYPE=" + CONFIGURATION, "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF",
        "-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF", "-DCMAKE_FIND_USE_PACKAGE_ROOT_PATH=OFF",
        "-DCMAKE_FIND_USE_CMAKE_ENVIRONMENT_PATH=OFF"]
    stages.append(shared._bounded_child("native_configure", configure, timeout))
    stages.append(shared._bounded_child("native_build", ["cmake", "--build", host_build, "--config", CONFIGURATION,
        "--target", "dreamblast-paced-host", "dreamblast-paced-selftest", "--parallel", "2"], timeout))
    bundles = {name: host_build / (name + ".app") for name in ("dreamblast-paced-host", "dreamblast-paced-selftest")}
    for bundle in bundles.values():
        bundled = bundle / "Contents/Resources/guest.bin"
        if bundled.is_symlink() or bundled.stat().st_size != image_bytes or common.sha(bundled, 65536) != image_sha:
            raise DriverError("IDENTITY_MISMATCH", "built AppKit bundle does not contain the admitted image")
    selftest = bundles["dreamblast-paced-selftest"] / "Contents/MacOS/dreamblast-paced-selftest"
    host = bundles["dreamblast-paced-host"] / "Contents/MacOS/dreamblast-paced-host"
    if _hashes(CORE_FILES) != core_before or _hashes(PACED_HOST_INPUTS) != host_before:
        raise DriverError("IDENTITY_MISMATCH", "Core or paced host sources changed during the build")
    identity = {"core_identity": expect["core_identity"], "check_run_id": expect["check_run_id"],
        "check_sha256": expect["check_sha256"], "core_source_files": core_before,
        "core_source_sha256": _manifest_digest(core_before), "host_source_files": host_before,
        "host_source_sha256": _manifest_digest(host_before), "manifest_sha256": expect["manifest_sha256"],
        "image_sha256": image_sha, "image_bytes": image_bytes,
        "host_executable_sha256": common.sha(host, 256 * 1024 * 1024),
        "selftest_executable_sha256": common.sha(selftest, 256 * 1024 * 1024),
        "sdk_archive_sha256": common.sha(sdk / "lib/libdreamblast_core.a", 256 * 1024 * 1024),
        "core_archive_sha256": common.sha(core_archive, 256 * 1024 * 1024),
        "installed_package_sha256": common.sha(config)}
    return identity, bundles["dreamblast-paced-selftest"], selftest, expect


def _launch_direct(name: str, executable: Path, arguments: list[str], timeout: float, *, background: bool) -> dict:
    """Start the bundle executable directly, bound its process group and attribute the exact Mach-O image."""
    executable = Path(executable).resolve()
    executable_sha = common.sha(executable, 256 * 1024 * 1024)
    env = os.environ.copy()
    for key in tuple(env):
        folded = key.casefold()
        if folded.startswith("dreamblast") or folded in {
            "cmake_prefix_path", "cmake_framework_path", "cmake_appbundle_path",
            "cmake_find_package_no_package_registry", "cmake_find_package_no_system_package_registry",
        }:
            env.pop(key, None)
    command = [str(executable), *arguments]
    started = time.monotonic()
    try:
        process = subprocess.Popen(command, cwd=ROOT, env=env, stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True, bufsize=0)
    except OSError as error:
        detail = str(error).replace(str(ROOT), "<workspace>")[-1000:]
        return {"name": name, "launch_method": LAUNCH_METHOD, "background_requested": background,
            "category": "NATIVE_LAUNCH", "exit_code": None, "pid": 0,
            "launched_executable_sha256": executable_sha, "duration_seconds": round(time.monotonic() - started, 3),
            "output_bytes": 0, "output_tail": detail}

    assert process.stdout is not None and process.stderr is not None
    output = {process.stdout: bytearray(), process.stderr: bytearray()}
    selector = selectors.DefaultSelector()
    for stream in output:
        os.set_blocking(stream.fileno(), False)
        selector.register(stream, selectors.EVENT_READ, output[stream])
    owned_image_seen = False
    reason = None

    def kill_owned_group() -> None:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass

    try:
        while selector.get_map() or process.poll() is None:
            remaining = timeout - (time.monotonic() - started)
            if remaining <= 0:
                reason = "TIMEOUT"
                break
            try:
                image = shared.launch_services.process_image_path(process.pid)
            except (OSError, AttributeError):
                image = None
            if image == executable:
                owned_image_seen = True
            for key, _ in selector.select(min(remaining, 0.05)):
                try:
                    chunk = os.read(key.fileobj.fileno(), 8192)
                except BlockingIOError:
                    continue
                if not chunk:
                    selector.unregister(key.fileobj)
                    continue
                key.data.extend(chunk)
                if sum(len(value) for value in output.values()) > OUTPUT_LIMIT:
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
        exit_code = process.wait(timeout=5)
    except subprocess.TimeoutExpired as error:
        kill_owned_group()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired as cleanup_error:
            process.stdout.close()
            process.stderr.close()
            raise DriverError("PROCESS_CLEANUP", "direct native process group did not exit after bounded cleanup") from cleanup_error
        exit_code = process.returncode
    process.stdout.close()
    process.stderr.close()
    stdout = output[process.stdout]
    stderr = output[process.stderr]
    text = (stdout + stderr).decode("utf-8", errors="replace").replace(str(ROOT), "<workspace>")
    category = reason or ("PASS" if owned_image_seen else "OWNED_PROCESS")
    return {"name": name, "launch_method": LAUNCH_METHOD, "background_requested": background,
        "category": category, "exit_code": exit_code, "pid": process.pid,
        "process_group": process.pid, "launched_executable_sha256": executable_sha,
        "owned_executable_observed": owned_image_seen, "duration_seconds": round(time.monotonic() - started, 3),
        "output_bytes": len(stdout) + len(stderr), "output_tail": text[-200:]}


def _run_app(name: str, bundle: Path, executable: Path, run_dir: Path, run_id: str, mode: str, timeout: int,
    identity: dict, report: dict, *, background: bool = True) -> dict:
    """Run the bundled AppKit self-test executable directly and validate its own report."""
    native_report = run_dir / (name + ".json")
    if native_report.exists() or native_report.is_symlink():
        raise DriverError("IDENTITY_MISMATCH", "native report destination already exists")
    arguments = ["--report", str(native_report), "--run-id", run_id, "--mode", mode]
    stage = _launch_direct(name, executable, arguments, timeout, background=background)
    stage["name"] = name
    report["stages"].append(stage)
    if stage.get("category") != "PASS":
        raise DriverError(str(stage.get("category", "NATIVE_LAUNCH")),
            str(stage.get("output_tail", "direct executable launch failed"))[-4000:])
    try:
        native = read_json(native_report)
    except (OSError, ValueError, common.Refusal) as error:
        raise DriverError("MISSING_OUTPUT", "native app omitted a valid report: " + str(error)) from error
    if native.get("status") == "running":
        stage["category"] = "NATIVE_LAUNCH"
        detail = "AppKit process exited before its startup handshake was replaced by a completed native report"
        stage["detail"] = detail
        raise DriverError("NATIVE_LAUNCH", detail + "; process exit=" + str(stage.get("exit_code")))
    errors = validate_report(native, mode=mode, run_id=run_id, pid=stage["pid"], build_id=identity["core_identity"],
        image_sha256=identity["image_sha256"], image_bytes=identity["image_bytes"],
        executable_sha256=identity["selftest_executable_sha256"])
    if stage.get("launched_executable_sha256") != identity["selftest_executable_sha256"]:
        errors.append("direct launcher executable digest differs from the expected bundle executable")
    if stage.get("exit_code") != native.get("exit_code"):
        errors.append("direct process exit code differs from the native report")
    if errors:
        raise DriverError("NATIVE_ORACLE", "; ".join(errors))
    if native["status"] == "unavailable":
        stage["category"] = "FOREGROUND_UNAVAILABLE"
        stage["detail"] = "own visible, active, key window preflight failed before event injection"
        return native
    stage["semantic_result"] = native["status"]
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
    common.output_path(native / "latest.json")
    return runs


def write_latest(scratch: Path, key: str, run_id: str) -> None:
    """latest.json maps positive, controls and own_window to the repository-relative path of a run record."""
    if key not in ("positive", "controls", "own_window") or not _hex(run_id, 32):
        raise DriverError("INVALID_METADATA", "invalid native latest marker")
    native = native_runs(scratch).parent
    # An exclusive lock beside the pointer serialises the read-modify-write so concurrent runs never lose an update.
    descriptor = os.open(native / "latest.lock", os.O_RDWR | os.O_CREAT | getattr(os, "O_NOFOLLOW", 0), 0o600)
    try:
        if not stat.S_ISREG(os.fstat(descriptor).st_mode):
            raise DriverError("INVALID_METADATA", "latest lock must be a regular file")
        fcntl.flock(descriptor, fcntl.LOCK_EX)
        latest = common.output_path(native / "latest.json")
        current = {"schema": 1}
        if latest.exists():
            current = read_json(latest)
            if current.get("schema") != 1 or not set(current) <= {"schema", "positive", "controls", "own_window"}:
                raise DriverError("INVALID_METADATA", "latest marker is malformed")
        current[key] = str((native / "runs" / run_id / "record.json").relative_to(ROOT))
        common.write(latest, current)
    finally:
        os.close(descriptor)


PRUNE_MIN_AGE_SECONDS = 600


def prune_runs(runs: Path, keep: set, *, min_age: float = 0, now: float = None) -> int:
    """Remove superseded run directories (each holds an installed SDK and two bundles); only owned hex-named
    directories are touched and anything named in keep, or a link, is left alone. With min_age, a directory
    modified more recently than that many seconds is left alone too, so a run that is still building or running
    is never removed by another invocation."""
    removed = 0
    if runs.is_symlink() or not runs.is_dir():
        return removed
    current = time.time() if now is None else now
    for entry in sorted(runs.iterdir()):
        if not (_hex(entry.name, 32) and entry.name not in keep and entry.is_dir() and not entry.is_symlink()):
            continue
        if min_age and current - entry.stat().st_mtime < min_age:
            continue
        shutil.rmtree(entry)
        removed += 1
    return removed


def run(action: str, options) -> dict:
    scratch = paced.workspace(options.scratch)
    toolchain = common.workspace(options.toolchain)
    build = build_directory(options.build_dir)
    run_id = uuid.uuid4().hex
    run_dir = native_runs(scratch) / run_id
    record: dict = {"schema": 2, "run_id": run_id, "action": action, "status": "running",
        "launch_method": LAUNCH_METHOD, "identity": {}, "stages": [], "durations_seconds": {},
        "limits": {"child_timeout_seconds": options.timeout, "output_bytes": OUTPUT_LIMIT},
        "own_window": dict(BACKGROUND_OWN_WINDOW)}
    kind = {"verify-positive": "positive", "verify-controls": "controls", "verify-own-window": "own-window"}.get(action)
    started = time.monotonic()
    try:
        if sys.platform != "darwin":
            raise DriverError("UNAVAILABLE", "native AppKit checks require macOS")
        identity, bundle, executable, expect = _build_native(build, scratch, toolchain, run_dir, options.timeout, record)
        record["identity"] = identity
        record["durations_seconds"]["build"] = round(time.monotonic() - started, 3)
        if action == "build":
            record["status"] = "passed"
            return record
        launched = time.monotonic()
        if kind == "controls":
            reports = {}
            for mode, _ in CONTROLS:
                reports[mode] = _run_app("native-" + mode, bundle, executable, run_dir, run_id, mode,
                    options.timeout, identity, record)
            record["reports"] = reports
        else:
            mode = "positive" if kind == "positive" else "own-window"
            native = _run_app("native-" + mode, bundle, executable, run_dir, run_id, mode, options.timeout,
                identity, record, background=kind == "positive")
            record["report"] = native
            if kind == "own-window":
                record["own_window"] = dict(native["own_window"])
        record["durations_seconds"]["native"] = round(time.monotonic() - launched, 3)
        fresh = expectation(build, scratch, toolchain, options.timeout)
        record["status"] = "unavailable" if kind == "own-window" and record["report"]["status"] == "unavailable" else "passed"
        errors = validate_record(record, expect=fresh, kind=kind)
        if errors:
            record["status"] = "failed"
            raise DriverError("NATIVE_ORACLE", "; ".join(errors))
        return record
    except DriverError as error:
        record["status"] = "failed"
        record["failure_category"] = error.category
        record["detail"] = str(error)
        return record
    except (OSError, common.Refusal, ValueError, KeyError, TypeError) as error:
        record["status"] = "failed"
        record["failure_category"] = "HARNESS_ERROR"
        record["detail"] = str(error)
        return record
    finally:
        record["durations_seconds"]["total"] = round(time.monotonic() - started, 3)
        if run_dir.exists():
            if record["status"] == "running":
                record["status"] = "failed"
            try:
                common.write(run_dir / "record.json", record)
                if record["status"] in ("passed", "unavailable") and kind is not None:
                    write_latest(scratch, kind.replace("-", "_"), run_id)
                # Failed and build runs are pruned too, but only once they are old: this run's directory, the
                # directories latest.json names and anything recently modified are kept.
                keep = {run_id}
                latest_path = scratch / "native/latest.json"
                if latest_path.exists():
                    keep |= {Path(value).parent.name for key, value in read_json(latest_path).items() if key != "schema"}
                prune_runs(run_dir.parent, keep, min_age=PRUNE_MIN_AGE_SECONDS)
            except (OSError, DriverError, common.Refusal, ValueError, KeyError, TypeError) as error:
                # A bookkeeping failure must not replace the returned record with a traceback.
                record["status"] = "failed"
                record["failure_category"] = "HARNESS_ERROR"
                record["detail"] = "run bookkeeping failed: " + str(error)


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=ACTIONS)
    parser.add_argument("--build-dir", default="build")
    parser.add_argument("--config", default=CONFIGURATION, choices=(CONFIGURATION,))
    parser.add_argument("--scratch", default="build-phase14")
    parser.add_argument("--toolchain", default="build-phase9")
    parser.add_argument("--timeout", type=int, default=60)
    parser.add_argument("--own-window", choices=("unavailable", "authorised"), default="unavailable")
    options = parser.parse_args(argv)
    if not 1 <= options.timeout <= 60:
        parser.error("--timeout must be between 1 and 60 seconds")
    if options.scratch != "build-phase14":
        parser.error("--scratch must be build-phase14")
    if options.own_window == "authorised" and options.action != "verify-own-window":
        parser.error("--own-window authorised is accepted only by verify-own-window")
    if options.action == "verify-own-window" and options.own_window != "authorised":
        print("UNAVAILABLE: paced native own-window reason=not-authorised (nothing was launched)")
        return 77
    record = run(options.action, options)
    status = record["status"]
    if status == "failed":
        print("FAIL: " + str(record.get("failure_category")) + ": " + str(record.get("detail")), file=sys.stderr)
        return 1
    if options.action == "build":
        print("PASS: paced native build core=" + record["identity"]["core_identity"][11:27] + " image=" + record["identity"]["image_sha256"][:16])
        return 0
    seconds = record["durations_seconds"]
    if options.action == "verify-positive":
        report = record["report"]
        print("PASS: paced native positive mode=background ticks=%d draws=%d responder=%d resets=%d own-window=%s" % (
            len(report["ticks"]), report["draw_count"], report["responder_calls"], report["reset_count"],
            own_window_status(record)))
    elif options.action == "verify-controls":
        for mode, reason in CONTROLS:
            print("CONTROL paced-native %s reason=%s" % (mode, reason))
        print("PASS: paced native controls %d/%d" % (len(record["reports"]), len(CONTROLS)))
    elif status == "unavailable":
        print("UNAVAILABLE: paced native own-window reason=" + record["own_window"]["reason"])
        return 77
    else:
        report = record["report"]
        print("PASS: paced native own-window mode=own-window ticks=%d dispatched=%d own-window=passed" % (
            len(report["ticks"]), report["dispatched_events"]))
    print("INFO: paced native run=%s build=%.1fs native=%.1fs total=%.1fs" % (record["run_id"],
        seconds.get("build", 0.0), seconds.get("native", 0.0), seconds.get("total", 0.0)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
