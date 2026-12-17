#!/usr/bin/env python3
"""Build, display and validate the admitted PVR test card in the native AppKit host.

The driver admits the frozen test-card guest, generates the independent oracle, builds the
strict-descriptor host and its self-test, launches each mode in the background with owned-process
attribution, and validates the self-test's bounded JSON report. ``unavailable`` capture or window
evidence is a recorded non-pass, never a success. Standard library only.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
from pathlib import Path
import re
import runpy
import subprocess
import sys
import time
import uuid

ROOT = Path(__file__).resolve().parent.parent
MANIFEST = ROOT / "tests/fixtures/sh4/pvr_test_card.json"
SPEC = ROOT / "tests/fixtures/sh4/test_card_pattern.json"
SOURCE = "tests/test_pvr_test_card.c"
ENCODER = "tools/encode_pvr_test_card.py"
ORACLE = "tools/test_card_oracle.py"
CASE = "case_pvr_test_card_words"
FRAME_BYTES = 153600
_VERIFICATION = runpy.run_path(str(ROOT / "tools/verification.py"))
CORE_INPUTS = tuple(_VERIFICATION["core_source_paths"](ROOT))
API_REVISION = _VERIFICATION["header_api_revision"]()
HOST_INPUTS = ("tools/macos/SceneHost.h", "tools/macos/SceneHost.m",
    "tools/macos/CMakeLists.txt", "tools/macos/testcard_selftest.m", "tools/check_host.py",
    "tools/check_test_card_host.py", "tools/compiled_artifact.py", "tools/verification.py",
    "tests/test_pvr_test_card.c",
    "tools/encode_pvr_test_card.py", "tools/test_card_oracle.py",
    "tests/fixtures/sh4/test_card_pattern.json", "tests/fixtures/sh4/pvr_test_card.json")
REPORT_KEYS = {
    "schema", "run_id", "pid", "build_id", "api_revision", "image_sha256",
    "executable_sha256", "mode", "status", "exit_code", "window_visible", "window_key",
    "application_active", "provider_frame_sha256", "provider_frame_length",
    "provider_frame_available", "pixel_samples", "reset_count", "reset_generation",
    "snapshot_source_revision", "capture", "observations", "failures",
}
OBSERVATION_KEYS = {
    "name", "raw_pixel", "provider_pixel", "expected_pixel", "raw_available",
    "provider_available",
}
NEGATIVE_REASONS = {
    "wrong-pixel": "WRONG_EXPECTED_PIXEL",
    "missing-output": "MISSING_OUTPUT",
}
CAPTURE_REASONS = {"screen_capture_access_denied", "screencapturekit_unsupported", "own_window_not_found"}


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


common = _load_module("testcard_host_compiled_artifact", ROOT / "tools/compiled_artifact.py")
launch_services = _load_module("testcard_host_launch_services", ROOT / "tools/check_host.py")
_manifest_digest = launch_services.manifest_digest


def _source_hashes(paths: tuple[str, ...]) -> dict[str, str]:
    return {name: common.sha(ROOT / name, 16 * 1024 * 1024) for name in paths}


def workspace(value: str) -> Path:
    supplied = Path(value)
    candidate = supplied if supplied.is_absolute() else ROOT / supplied
    if candidate.is_symlink() or candidate.resolve().parent != ROOT or not candidate.name.startswith("build"):
        raise DriverError("INVALID_METADATA", "build directory containment")
    candidate.mkdir(parents=True, exist_ok=True)
    return candidate.resolve()


def _bounded_child(name: str, argv: list, timeout: int) -> dict:
    started = time.monotonic()
    try:
        result = common.execute(argv, timeout=timeout)
    except common.Refusal as error:
        raise DriverError("BUILD_OR_ADMISSION", f"{name}: {error}") from error
    if result.returncode != 0:
        raise DriverError("BUILD_OR_ADMISSION", f"{name} exited {result.returncode}: {result.stderr[-2000:]}")
    return {"name": name, "category": "PASS", "exit_code": result.returncode,
        "duration_seconds": round(time.monotonic() - started, 3)}


def expected_samples() -> list[dict]:
    spec = common.strict(SPEC)
    samples = []
    for index, bar in enumerate(spec["bars"]):
        samples.append({"name": bar["name"], "x": 160, "y": index * 30 + 15,
            "word": int(bar["word"], 16)})
    sentinel = spec["sentinel"]
    samples.append({"name": "sentinel", "x": sentinel["x"], "y": sentinel["y"],
        "word": int(sentinel["word"], 16)})
    return samples


def _admit(build_dir: Path, timeout: int, report: dict) -> tuple[Path, str, int, int, dict]:
    manifest = common.strict(MANIFEST)
    if not isinstance(manifest, dict):
        raise DriverError("IDENTITY_MISMATCH", "admission manifest is not an object")
    image = manifest.get("binary")
    expectation = manifest.get("expectation")
    if not isinstance(image, dict) or not isinstance(expectation, dict):
        raise DriverError("IDENTITY_MISMATCH", "admission manifest lacks its binary or expectation record")
    frames = expectation.get("frames")
    if not isinstance(frames, list) or not frames or not isinstance(frames[0], dict):
        raise DriverError("IDENTITY_MISMATCH", "admission manifest lacks a frame expectation")
    expected = frames[0]
    for label, relative, pinned in (
        ("test-card source", SOURCE, manifest.get("source")),
        ("test-card encoder", ENCODER, manifest.get("encoder")),
        ("test-card pattern spec", "tests/fixtures/sh4/test_card_pattern.json",
         expectation.get("pattern_spec")),
        ("test-card oracle", ORACLE, expectation.get("oracle")),
    ):
        if not isinstance(pinned, dict):
            raise DriverError("IDENTITY_MISMATCH", f"{label} admission record is not an object")
        if pinned.get("path") != relative:
            raise DriverError("IDENTITY_MISMATCH", f"{label} path differs from the admission manifest")
        if common.sha(ROOT / relative, 1024 * 1024) != pinned.get("sha256"):
            raise DriverError("IDENTITY_MISMATCH", f"{label} digest differs from the admission manifest")
    admitted = build_dir / "admitted"
    admitted.mkdir(parents=True, exist_ok=True)
    guest = admitted / "guest.bin"
    oracle = admitted / "oracle.bin"
    report["stages"].append(_bounded_child("guest_encode", [sys.executable, "-I", ROOT / ENCODER,
        "--source", SOURCE, "--case", CASE, "--output", guest], timeout))
    if guest.is_symlink() or guest.stat().st_size != image["size"] or \
            common.sha(guest, 65536) != image["sha256"]:
        raise DriverError("IDENTITY_MISMATCH", "encoded test-card guest differs from the admission manifest")
    report["stages"].append(_bounded_child("oracle_generate", [sys.executable, "-I", ROOT / ORACLE,
        "--spec", SPEC, "--output", oracle], timeout))
    if oracle.is_symlink() or oracle.stat().st_size != FRAME_BYTES:
        raise DriverError("IDENTITY_MISMATCH", "generated oracle length differs from the frozen frame mode")
    oracle_sha = common.sha(oracle, FRAME_BYTES)
    work = expected["work"]
    if type(work) is not int or not 1 <= work <= 1000000:
        raise DriverError("IDENTITY_MISMATCH", "admitted test-card workpoint is invalid")
    source_revision = expected["source_revision"]
    if type(source_revision) is not int or source_revision < 0:
        raise DriverError("IDENTITY_MISMATCH", "admitted test-card source revision is invalid")
    return guest, oracle_sha, work, source_revision, image


def _build_native(build_dir: Path, timeout: int, report: dict) -> tuple[Path, Path, str, dict, int]:
    guest, oracle_sha, work, source_revision, image = _admit(build_dir, timeout, report)
    core_sources = _source_hashes(CORE_INPUTS)
    host_sources = _source_hashes(HOST_INPUTS)
    core_build = build_dir / "core"
    sdk = build_dir / "sdk"
    host_build = build_dir / "host-build"
    report["stages"].append(_bounded_child("core_configure", ["cmake", "-S", ROOT, "-B", core_build,
        "-DCMAKE_BUILD_TYPE=Release"], timeout))
    report["stages"].append(_bounded_child("core_build", ["cmake", "--build", core_build,
        "--target", "dreamblast_core", "dreamblast_elf",
        "dreamblast_disc", "dreamblast-disc-boot", "--parallel", "2"], timeout))
    build_id_file = core_build / "identity-Release.txt"
    if not build_id_file.is_file():
        raise DriverError("MISSING_ARTIFACT", "current Core Release build identity is missing")
    build_id = common.bounded(build_id_file, 128).decode("ascii").strip()
    if re.fullmatch(r"dreamblast-[0-9a-f]{64}", build_id) is None:
        raise DriverError("IDENTITY_MISMATCH", "current Core build identity is malformed")
    report["stages"].append(_bounded_child("install_sdk", ["cmake", "--install", core_build,
        "--prefix", sdk], timeout))
    config = sdk / "lib/cmake/Dreamblast/DreamblastConfig.cmake"
    config_text = common.bounded(config, 1024 * 1024).decode("utf-8")
    match = re.search(r'set\(Dreamblast_BUILD_ID "(dreamblast-[0-9a-f]{64})"\)', config_text)
    if match is None or match.group(1) != build_id:
        raise DriverError("IDENTITY_MISMATCH", "installed SDK differs from the current Core build")
    configure = ["cmake", "-S", ROOT / "tools/macos", "-B", host_build,
        "-DDreamblast_EXPECTED_PREFIX=" + str(sdk), "-DDreamblast_EXPECTED_BUILD_ID=" + build_id,
        "-DDreamblast_TESTCARD_ONLY=ON",
        "-DDreamblast_TESTCARD_GUEST_FILE=" + str(guest),
        "-DDreamblast_TESTCARD_GUEST_BYTES=" + str(image["size"]),
        "-DDreamblast_TESTCARD_GUEST_SHA256=" + image["sha256"],
        "-DDreamblast_TESTCARD_WORK=" + str(work),
        "-DDreamblast_DIR=" + str(sdk / "lib/cmake/Dreamblast"), "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF", "-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF",
        "-DCMAKE_FIND_USE_PACKAGE_ROOT_PATH=OFF", "-DCMAKE_FIND_USE_CMAKE_ENVIRONMENT_PATH=OFF"]
    report["stages"].append(_bounded_child("native_configure", configure, timeout))
    report["stages"].append(_bounded_child("native_build", ["cmake", "--build", host_build,
        "--config", "Release", "--target", "dreamblast-testcard-host", "dreamblast-testcard-selftest",
        "--parallel", "2"], timeout))
    for bundle_name in ("dreamblast-testcard-host", "dreamblast-testcard-selftest"):
        bundled = host_build / (bundle_name + ".app") / "Contents/Resources/guest.bin"
        if bundled.is_symlink() or bundled.stat().st_size != image["size"] or \
                common.sha(bundled, 65536) != image["sha256"]:
            raise DriverError("IDENTITY_MISMATCH", "built AppKit bundle does not contain the admitted image")
    executable = host_build / "dreamblast-testcard-selftest.app/Contents/MacOS/dreamblast-testcard-selftest"
    bundle = host_build / "dreamblast-testcard-selftest.app"
    executable_sha = common.sha(executable, 256 * 1024 * 1024)
    report["identity"] = {"image_bytes": image["size"], "image_sha256": image["sha256"],
        "oracle_sha256": oracle_sha, "work": work, "build_id": build_id,
        "core_source_files": core_sources, "core_source_sha256": _manifest_digest(core_sources),
        "host_source_files": host_sources, "host_source_sha256": _manifest_digest(host_sources),
        "executable_sha256": executable_sha}
    if _manifest_digest(_source_hashes(CORE_INPUTS)) != report["identity"]["core_source_sha256"] or \
            _manifest_digest(_source_hashes(HOST_INPUTS)) != report["identity"]["host_source_sha256"]:
        raise DriverError("IDENTITY_MISMATCH", "Core or native host sources changed during build")
    return executable, bundle, build_id, {"image_sha256": image["sha256"],
        "executable_sha256": executable_sha, "source_revision": source_revision}, work


def _validate_samples(samples, expected, *, wrong: bool) -> list[str]:
    errors: list[str] = []
    if not isinstance(samples, list) or len(samples) != len(expected):
        return ["native pixel sample inventory differs"]
    for index, (sample, want) in enumerate(zip(samples, expected)):
        if not isinstance(sample, dict) or set(sample) != OBSERVATION_KEYS:
            errors.append("native pixel sample is malformed: " + want["name"])
            continue
        if sample["name"] != want["name"]:
            errors.append("native pixel sample name differs: " + want["name"])
            continue
        for key in ("raw_pixel", "provider_pixel", "expected_pixel"):
            if type(sample[key]) is not int or sample[key] < 0:
                errors.append("native pixel sample primitive is invalid: " + want["name"])
                break
        if type(sample["raw_available"]) is not bool or type(sample["provider_available"]) is not bool:
            errors.append("native pixel sample availability is invalid: " + want["name"])
            continue
        if index == 0 and wrong:
            if sample["expected_pixel"] != 0 or sample["raw_pixel"] != want["word"] or \
                    sample["provider_pixel"] != want["word"]:
                errors.append("wrong-pixel control changed output instead of expectation")
            continue
        if sample["expected_pixel"] != want["word"] or sample["raw_pixel"] != want["word"] or \
                sample["provider_pixel"] != want["word"] or sample["raw_available"] is not True or \
                sample["provider_available"] is not True:
            errors.append("native raw/provider pixel differs at " + want["name"])
    return errors


def validate_native_report(value: object, *, mode: str, run_id: str, pid: int,
    build_id: str, image_sha256: str, executable_sha256: str, oracle_sha256: str,
    oracle_bytes: int, source_revision: int, expected: list[dict]) -> list[str]:
    errors: list[str] = []
    if not isinstance(value, dict) or set(value) != REPORT_KEYS:
        return ["native report is incomplete or contains unknown fields"]
    if mode not in ("positive", "wrong-pixel", "missing-output"):
        errors.append("native report mode is unknown")
    if type(value["schema"]) is not int or value["schema"] != 1:
        errors.append("native schema is invalid")
    if value["run_id"] != run_id or value["pid"] != pid or value["mode"] != mode:
        errors.append("native run, process, or mode identity is stale")
    if value["build_id"] != build_id or type(value["api_revision"]) is not int or \
            value["api_revision"] != API_REVISION:
        errors.append("native Core identity or API revision differs")
    if value["image_sha256"] != image_sha256 or value["executable_sha256"] != executable_sha256:
        errors.append("native image or executable identity differs")
    expected_declared_exit = {"passed": 0, "expected_failure": 1, "unavailable": 77}.get(value["status"])
    if type(value["exit_code"]) is not int or expected_declared_exit is None or \
            value["exit_code"] != expected_declared_exit:
        errors.append("native report's declared exit code differs from its semantic result")
    for key in ("pid", "api_revision", "provider_frame_length", "reset_count", "reset_generation",
                "snapshot_source_revision"):
        if type(value[key]) is not int or value[key] < 0:
            errors.append("native numeric primitive is invalid: " + key)
    for key in ("window_visible", "window_key", "application_active", "provider_frame_available"):
        if type(value[key]) is not bool:
            errors.append("native boolean primitive is invalid: " + key)
    if not isinstance(value["provider_frame_sha256"], str) or \
            (value["provider_frame_sha256"] and re.fullmatch(r"[0-9a-f]{64}", value["provider_frame_sha256"]) is None):
        errors.append("native provider frame digest is malformed")
    if not isinstance(value["pixel_samples"], list):
        errors.append("native pixel samples are not a list")
    if not isinstance(value["observations"], list) or any(not isinstance(x, str) for x in value["observations"]):
        errors.append("native observation list is malformed")
    if not isinstance(value["failures"], list) or any(not isinstance(x, str) for x in value["failures"]):
        errors.append("native failure list is malformed")
    errors.extend(launch_services._validate_window_capture(value.get("capture"), pid))
    capture = value.get("capture") if isinstance(value.get("capture"), dict) else {}
    for checkpoint in ("neutral", "pressed"):
        row = capture.get(checkpoint) if isinstance(capture.get(checkpoint), dict) else {}
        if row.get("status") != "unavailable" or row.get("reason") not in CAPTURE_REASONS:
            errors.append("native capture is not unavailable with an admitted reason: " + checkpoint)
    if errors:
        return errors
    if value["status"] == "unavailable":
        if value["failures"] != ["FOREGROUND_UNAVAILABLE"]:
            errors.append("unavailable native evidence lacks its recorded reason")
        errors.append("unavailable native evidence cannot qualify the test-card host")
        return errors
    if value["window_visible"] != 1:
        errors.append("native result was not produced by a visible own window")
    if value["status"] == "passed":
        if value["failures"]:
            errors.append("positive native child did not pass cleanly")
        if value["reset_count"] != 1:
            errors.append("positive native child did not reset exactly once")
        if value["reset_generation"] != 1:
            errors.append("positive native child did not complete its reset")
        if value["provider_frame_available"] is not True:
            errors.append("positive native child did not produce the full provider frame")
        elif value["provider_frame_sha256"] != oracle_sha256 or \
                value["provider_frame_length"] != oracle_bytes:
            errors.append("positive native provider frame differs from the oracle")
        if value["snapshot_source_revision"] != source_revision:
            errors.append("positive native snapshot source revision differs from the admitted frame")
        errors.extend(_validate_samples(value["pixel_samples"], expected, wrong=False))
        for observation in ("window_visible", "reset_replay", "clean_close"):
            if observation not in value["observations"]:
                errors.append("positive native observation missing: " + observation)
        return errors
    reason = NEGATIVE_REASONS.get(mode)
    if value["status"] != "expected_failure" or value["failures"] != [reason]:
        errors.append("native negative did not report its exact semantic failure")
    if value["reset_count"] != 0:
        errors.append("negative native child reset unexpectedly")
    if value["reset_generation"] != 0:
        errors.append("negative native child completed a reset unexpectedly")
    if mode == "missing-output":
        if value["provider_frame_available"] is not False or value["provider_frame_length"] != 0 or \
                value["provider_frame_sha256"] != "":
            errors.append("missing-output control claimed a provider frame")
        if value["pixel_samples"]:
            errors.append("missing-output control claimed pixel samples")
        if value["snapshot_source_revision"] != 0:
            errors.append("missing-output control observed a copied frame")
    elif mode == "wrong-pixel":
        if value["snapshot_source_revision"] != source_revision:
            errors.append("wrong-pixel control snapshot source revision differs from the admitted frame")
        errors.extend(_validate_samples(value["pixel_samples"], expected, wrong=True))
    if "clean_close" not in value["observations"]:
        errors.append("negative native child did not close cleanly")
    return errors


def _run_native(name: str, bundle: Path, executable: Path, run_dir: Path, run_id: str, mode: str,
    timeout: int, expected: dict, build_id: str, oracle_sha256: str, oracle_bytes: int,
    source_revision: int, samples: list[dict], report: dict) -> dict:
    native_report = run_dir / f"{name}.json"
    if native_report.exists() or native_report.is_symlink():
        raise DriverError("IDENTITY_MISMATCH", "native report destination already exists")
    arguments = ["--report", str(native_report), "--run-id", run_id, "--mode", mode,
        "--oracle-sha256", oracle_sha256, "--oracle-bytes", str(oracle_bytes)]
    launch_services.RUN = {"stages": [], "durations_seconds": {}}
    replacements = ((str(ROOT), "<workspace>"),)
    try:
        pid = launch_services.run_launch_services(name, bundle, executable, arguments,
            native_report, run_id, timeout, replacements, background=True)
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
    errors = validate_native_report(native, mode=mode, run_id=run_id, pid=pid, build_id=build_id,
        image_sha256=expected["image_sha256"], executable_sha256=expected["executable_sha256"],
        oracle_sha256=oracle_sha256, oracle_bytes=oracle_bytes, source_revision=source_revision,
        expected=samples)
    if native.get("status") == "unavailable":
        if errors != ["unavailable native evidence cannot qualify the test-card host"]:
            raise DriverError("NATIVE_ORACLE", "; ".join(errors))
        stage["category"] = "FOREGROUND_UNAVAILABLE"
        stage["detail"] = "own window did not become visible before the native observation deadline"
        return native
    if stage.get("category") != "PASS":
        errors.append("LaunchServices did not observe the expected attributed app lifetime")
    if errors:
        raise DriverError("NATIVE_ORACLE", "; ".join(errors))
    stage["category"] = "PASS"
    stage["semantic_result"] = native["status"]
    return native


def run(action: str, build_value: str, timeout: int) -> dict:
    run_id = uuid.uuid4().hex
    report: dict = {"schema": 1, "run_id": run_id, "action": action, "status": "running",
        "stages": [], "native_results": [], "durations_seconds": {},
        "limits": {"child_timeout_seconds": timeout, "output_bytes": 1024 * 1024}}
    start = time.monotonic()
    run_dir = None
    try:
        build_dir = workspace(build_value)
        run_dir = build_dir / "testcard-host-check" / "runs" / run_id
        run_dir.mkdir(parents=True, exist_ok=False)
        report["report_path"] = str(run_dir / "report.json")
        if sys.platform != "darwin":
            raise DriverError("UNAVAILABLE", "native AppKit checks require macOS")
        executable, bundle, build_id, expected, _work = _build_native(build_dir, timeout, report)
        samples = expected_samples()
        oracle_sha256 = report["identity"]["oracle_sha256"]
        positive = _run_native("native-positive", bundle, executable, run_dir, run_id, "positive",
            timeout, expected, build_id, oracle_sha256, FRAME_BYTES,
            expected["source_revision"], samples, report)
        report["native_results"].append({"name": "positive", "status": positive["status"],
            "report": f"testcard-host-check/runs/{run_id}/native-positive.json", "pid": positive["pid"]})
        if positive["status"] == "unavailable":
            report["status"] = "unavailable"
            report["failure_category"] = "FOREGROUND_UNAVAILABLE"
            report["detail"] = "The own window did not become visible; no native evidence was claimed."
            return report
        if action != "verify-positive":
            for mode in NEGATIVE_REASONS:
                result = _run_native("native-" + mode, bundle, executable, run_dir, run_id, mode,
                    timeout, expected, build_id, oracle_sha256, FRAME_BYTES,
                    expected["source_revision"], samples, report)
                report["native_results"].append({"name": mode, "status": result["status"],
                    "expected_reason": NEGATIVE_REASONS[mode],
                    "report": f"testcard-host-check/runs/{run_id}/native-{mode}.json",
                    "pid": result["pid"]})
                if result["status"] == "unavailable":
                    report["status"] = "unavailable"
                    report["failure_category"] = "FOREGROUND_UNAVAILABLE"
                    report["detail"] = "A control child lost its visible own window before observation."
                    return report
        for bundle_name in ("dreamblast-testcard-host", "dreamblast-testcard-selftest"):
            bundled = build_dir / "host-build" / (bundle_name + ".app") / "Contents/Resources/guest.bin"
            if bundled.is_symlink() or bundled.stat().st_size != report["identity"]["image_bytes"] or \
                    common.sha(bundled, 65536) != report["identity"]["image_sha256"]:
                raise DriverError("IDENTITY_MISMATCH", "admitted guest changed during native execution")
        if _manifest_digest(_source_hashes(CORE_INPUTS)) != report["identity"]["core_source_sha256"] or \
                _manifest_digest(_source_hashes(HOST_INPUTS)) != report["identity"]["host_source_sha256"]:
            raise DriverError("IDENTITY_MISMATCH", "Core or native source changed during execution")
        executed = [row["name"] for row in report["native_results"]]
        observations = ["window_visible", "eight_bar_pixels", "sentinel_pixel",
            "reset_replay", "clean_close", "capture_unavailable_with_reason"]
        if positive.get("provider_frame_available") is True:
            observations.append("provider_frame_digest")
        if "wrong-pixel" in executed:
            observations.append("wrong_expected_pixel_control")
        if "missing-output" in executed:
            observations.append("missing_output_control")
        report["status"] = "passed"
        report["observations"] = observations
        report["executed_modes"] = executed
        report["limitations"] = ["No window capture or physical display pixels were measured.",
            "The test card is a direct-load scene snapshot; this is not scan-out, PVR/TA rendering or hardware accuracy."]
        return report
    except DriverError as error:
        report["status"] = "failed"
        report["failure_category"] = error.category
        report["detail"] = str(error)
        return report
    except (OSError, common.Refusal, ValueError, KeyError, TypeError,
            subprocess.SubprocessError) as error:
        report["status"] = "failed"
        report["failure_category"] = "HARNESS_ERROR"
        report["detail"] = str(error)
        return report
    except Exception as error:  # never leave status:"running" or escape to a traceback
        report["status"] = "failed"
        report["failure_category"] = "HARNESS_ERROR"
        report["detail"] = f"{type(error).__name__}: {error}"
        return report
    finally:
        report["durations_seconds"]["total"] = round(time.monotonic() - start, 3)
        if run_dir is not None:
            try:
                common.write(run_dir / "report.json", report)
            except OSError as error:  # destination unavailable; still return the structured result
                print(f"report write failed: {error}", file=sys.stderr)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", choices=("all", "verify-positive", "verify-controls"), default="all")
    parser.add_argument("--build-dir", default="build-p28-testcard")
    parser.add_argument("--timeout", type=int, default=60)
    options = parser.parse_args()
    if not 1 <= options.timeout <= 60:
        parser.error("--timeout must be between 1 and 60 seconds")
    result = run(options.stage, options.build_dir, options.timeout)
    print(json.dumps(result, sort_keys=True))
    report_path = result.get("report_path", options.build_dir)
    if result["status"] == "passed":
        print(f"PASS: testcard native lane passed {report_path}")
        return 0
    if result["status"] == "unavailable":
        print(f"UNAVAILABLE: testcard native lane did not qualify {report_path}")
        return 77
    print(f"FAIL: testcard native lane {result.get('failure_category', 'failed')} {report_path}")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
