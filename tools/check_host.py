#!/usr/bin/env python3
"""Build and run the opt-in, installed-SDK native scene-host check."""

from __future__ import annotations

import argparse
import ctypes
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import selectors
import signal
import stat
import subprocess
import sys
import time
import unittest
import uuid
import re
import runpy
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent.parent
TEXT_ROOT = ROOT
EXPECTED_GUEST_SIZE = 484
EXPECTED_GUEST_SHA256 = "0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007"
REQUIRED_OBSERVATIONS = (
    "installed_scene_consumer", "stale_metadata_control", "foreign_archive_control",
    "wrong_expected_pixel_control", "wrong_expected_pcm_control",
    "relocated_scene_consumer", "appkit_event_queue", "production_draw",
    "guest_rgb565", "spsc_ring", "audio_queue_callback", "guest_pcm_consumption",
    "reset_postconditions", "synchronous_close", "default_bundle_launch", "explicit_fixture_override",
    "invalid_fixture_override_control",
    "nonregular_fixture_control",
)
SCENE_NEGATIVE_ORACLES = {
    "input_response_control": ("suppress-input",
        "GUEST_PRESSED: expected RGB565 0xf800 at work 2698; observed pixel=0x07e0; guest input response absent"),
    "blank_output_control": ("blank-output",
        "GUEST_PRESSED: expected RGB565 0xf800 at work 2698; observed pixel=0x0000; blank output"),
    "missing_output_control": ("missing-output",
        "GUEST_PRESSED: expected RGB565 0xf800 at work 2698; observed no fresh frame at pressed checkpoint"),
}
SCENE_CAPTURE_OBSERVATIONS = {
    "own_window_neutral_capture": "neutral",
    "own_window_pressed_capture": "pressed",
}
SCENE_REQUIRED_OBSERVATIONS = (frozenset(REQUIRED_OBSERVATIONS) | frozenset(SCENE_NEGATIVE_ORACLES) |
    frozenset(SCENE_CAPTURE_OBSERVATIONS))
_VERIFICATION = runpy.run_path(str(ROOT / "tools/verification.py"))
CORE_INPUTS = tuple(_VERIFICATION["core_source_paths"](ROOT))
# Fresh runs must report the revision the public header defines now.
API_REVISION = _VERIFICATION["header_api_revision"]()
RUN = {}
BUILD_DIR = None
STAGE = None
CONFIG = "Release"
NATIVE_JSON_MAX = 1024 * 1024


class CheckFailure(Exception):
    def __init__(self, category: str, stage: str, message: str):
        super().__init__(message)
        self.category = category
        self.stage = stage


def read_json_object(path: Path) -> dict:
    """Bound untrusted native files before decoding, including special files."""
    descriptor = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_CLOEXEC)
    try:
        info = os.fstat(descriptor)
        if not stat.S_ISREG(info.st_mode) or info.st_size > NATIVE_JSON_MAX:
            raise ValueError("native JSON is not a bounded regular file")
        with os.fdopen(descriptor, "rb", closefd=False) as stream:
            payload = stream.read(NATIVE_JSON_MAX + 1)
    finally:
        os.close(descriptor)
    if len(payload) > NATIVE_JSON_MAX:
        raise ValueError("native JSON exceeds its byte bound")

    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise ValueError("duplicate native JSON key")
            result[key] = value
        return result

    def constant(_value):
        raise ValueError("non-finite native JSON value")

    def floating(value):
        number = float(value)
        if not math.isfinite(number):
            raise ValueError("non-finite native JSON number")
        return number

    try:
        document = json.loads(payload.decode("utf-8"), object_pairs_hook=pairs,
                              parse_constant=constant, parse_float=floating)
    except RecursionError as error:
        raise ValueError("native JSON nesting exceeds parser bounds") from error
    if not isinstance(document, dict):
        raise ValueError("native JSON root must be an object")
    return document


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(65536), b""):
            digest.update(block)
    return digest.hexdigest()


def tree_identity(paths: tuple[str, ...]) -> str:
    entries = []
    for relative in paths:
        entries.append(relative.encode("utf-8") + b"\0" + bytes.fromhex(sha256(ROOT / relative)))
    return hashlib.sha256(b"\0".join(entries)).hexdigest()


def normalized(value: str, replacements: tuple[tuple[str, str], ...]) -> str:
    result = value
    for path, label in replacements:
        result = result.replace(path, label)
    return result


def run_command(name: str, command: list[str], cwd: Path, timeout: float,
                category: str, replacements: tuple[tuple[str, str], ...] = (),
                output_limit: int = 262144, expected_returncode: int = 0,
                extra_env: dict[str, str] | None = None) -> subprocess.CompletedProcess[str]:
    started = time.monotonic()
    env = os.environ.copy()
    for key in tuple(env):
        folded = key.casefold()
        if folded.startswith("dreamblast") or folded in {
            "cmake_prefix_path", "cmake_framework_path", "cmake_appbundle_path",
            "cmake_find_package_no_package_registry", "cmake_find_package_no_system_package_registry",
        }:
            env.pop(key, None)
    env.update({
        "CMAKE_FIND_USE_CMAKE_ENVIRONMENT_PATH": "OFF",
        "CMAKE_FIND_USE_PACKAGE_ROOT_PATH": "OFF",
        "CMAKE_FIND_PACKAGE_NO_PACKAGE_REGISTRY": "ON",
        "CMAKE_FIND_PACKAGE_NO_SYSTEM_PACKAGE_REGISTRY": "ON",
        "CMAKE_FIND_USE_PACKAGE_REGISTRY": "OFF",
        "CMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY": "OFF",
    })
    if extra_env:
        env.update(extra_env)
    process = subprocess.Popen(command, cwd=cwd, env=env, stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True, bufsize=0)
    stdout = bytearray()
    stderr = bytearray()
    selector = selectors.DefaultSelector()
    assert process.stdout is not None and process.stderr is not None
    selector.register(process.stdout, selectors.EVENT_READ, stdout)
    selector.register(process.stderr, selectors.EVENT_READ, stderr)
    reason = None
    try:
        while selector.get_map() or process.poll() is None:
            remaining = timeout - (time.monotonic() - started)
            if remaining <= 0:
                reason = "TIMEOUT"
                break
            for key, _ in selector.select(min(remaining, 0.1)):
                chunk = os.read(key.fileobj.fileno(), 8192)
                if not chunk:
                    selector.unregister(key.fileobj)
                    continue
                sink = key.data
                sink.extend(chunk)
                if len(stdout) + len(stderr) > output_limit:
                    reason = "OUTPUT_LIMIT"
                    break
            if reason is not None:
                break
    finally:
        selector.close()
    if reason is not None:
        # This process group was created exclusively for this invocation.
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        process.wait()
        process.stdout.close()
        process.stderr.close()
        elapsed = time.monotonic() - started
        RUN["durations_seconds"][name] = round(elapsed, 3)
        RUN["stages"].append({"name": name, "category": reason, "exit_code": None,
            "pid": process.pid, "output_bytes": len(stdout) + len(stderr)})
        output = normalized((stdout + stderr).decode("utf-8", errors="replace"), replacements)
        raise CheckFailure(reason, name, output[-4000:])
    returncode = process.wait()
    process.stdout.close()
    process.stderr.close()
    elapsed = time.monotonic() - started
    RUN["durations_seconds"][name] = round(elapsed, 3)
    expected_ok = returncode == expected_returncode
    RUN["stages"].append({"name": name, "category": "PASS" if expected_ok else category,
        "exit_code": returncode, "expected_exit_code": expected_returncode,
        "pid": process.pid, "output_bytes": len(stdout) + len(stderr)})
    result = subprocess.CompletedProcess(command, returncode,
        normalized(stdout.decode("utf-8", errors="replace"), replacements),
        normalized(stderr.decode("utf-8", errors="replace"), replacements))
    if not expected_ok:
        raise CheckFailure(category, name, (result.stdout + result.stderr)[-4000:])
    return result


def process_image_path(pid: int) -> Path | None:
    """Return a live macOS process's executable image through libproc."""
    try:
        library = ctypes.CDLL("/usr/lib/libproc.dylib")
        proc_pidpath = library.proc_pidpath
        proc_pidpath.argtypes = (ctypes.c_int, ctypes.c_void_p, ctypes.c_uint32)
        proc_pidpath.restype = ctypes.c_int
        buffer = ctypes.create_string_buffer(4096)
        length = proc_pidpath(pid, buffer, len(buffer))
        if length <= 0:
            return None
        return Path(os.fsdecode(buffer.value)).resolve()
    except (OSError, AttributeError):
        return None


def matching_application_pids(executable: Path) -> list[int]:
    """Find only this run's unique executable, without collecting command lines."""
    if sys.platform != "darwin":
        return []
    library = ctypes.CDLL("/usr/lib/libproc.dylib")
    listing = library.proc_listallpids
    listing.argtypes = (ctypes.c_void_p, ctypes.c_int)
    listing.restype = ctypes.c_int
    capacity = listing(None, 0) + 64
    if not 1 <= capacity <= 65536:
        raise CheckFailure("NATIVE_ATTRIBUTION", "native_cleanup", "process inventory is unavailable or exceeds its bound")
    buffer = (ctypes.c_int * capacity)()
    count = listing(buffer, ctypes.sizeof(buffer))
    if count < 0:
        raise CheckFailure("NATIVE_ATTRIBUTION", "native_cleanup", "process attribution lookup failed")
    expected = executable.resolve()
    return [pid for pid in buffer[:min(count, capacity)] if pid > 1 and process_image_path(pid) == expected]


def stop_owned_application(pid: int, executable: Path) -> None:
    if pid <= 1 or process_image_path(pid) != executable.resolve():
        return
    try:
        if os.getpgid(pid) == pid:
            os.killpg(pid, signal.SIGKILL)
        else:
            os.kill(pid, signal.SIGKILL)
    except ProcessLookupError:
        pass


def cleanup_launched_application(process, executable: Path, app_pid: int | None) -> None:
    try:
        candidates = set(matching_application_pids(executable))
        if app_pid is not None:
            candidates.add(app_pid)
        for candidate in candidates:
            stop_owned_application(candidate, executable)
    finally:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass


def run_launch_services(name: str, bundle: Path, executable: Path, arguments: list[str],
                        native_report: Path, run_id: str, timeout: float,
                        replacements: tuple[tuple[str, str], ...], *, background: bool = False) -> int:
    """Launch one attributed app; non-key checks request background explicitly."""
    env = os.environ.copy()
    for key in tuple(env):
        folded = key.casefold()
        if folded.startswith("dreamblast") or folded in {
            "cmake_prefix_path", "cmake_framework_path", "cmake_appbundle_path",
            "cmake_find_package_no_package_registry", "cmake_find_package_no_system_package_registry",
        }:
            env.pop(key, None)
    command = ["/usr/bin/open", "-n", "-W", *(["-g"] if background else []),
        "-a", str(bundle), "--args", *arguments]
    started = time.monotonic()
    process = subprocess.Popen(command, cwd=ROOT, env=env, stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True, bufsize=0)
    assert process.stdout is not None and process.stderr is not None
    selector = selectors.DefaultSelector()
    stdout = bytearray()
    stderr = bytearray()
    selector.register(process.stdout, selectors.EVENT_READ, stdout)
    selector.register(process.stderr, selectors.EVENT_READ, stderr)
    app_pid = None
    reason = None
    expected_executable_sha = sha256(executable)
    try:
        while selector.get_map() or process.poll() is None or (
                app_pid is not None and process_image_path(app_pid) == executable.resolve()):
            remaining = timeout - (time.monotonic() - started)
            if remaining <= 0:
                reason = "TIMEOUT"
                break
            for key, _ in selector.select(min(remaining, 0.05)):
                chunk = os.read(key.fileobj.fileno(), 8192)
                if not chunk:
                    selector.unregister(key.fileobj)
                    continue
                key.data.extend(chunk)
                if len(stdout) + len(stderr) > 262144:
                    reason = "OUTPUT_LIMIT"
                    break
            if reason is not None:
                break
            if native_report.is_file():
                try:
                    handshake = read_json_object(native_report)
                except (OSError, ValueError):
                    handshake = {}
                candidate = handshake.get("pid")
                if handshake.get("run_id") == run_id and isinstance(candidate, int) and \
                        handshake.get("executable_sha256") == expected_executable_sha:
                    image = process_image_path(candidate)
                    if image == executable.resolve():
                        app_pid = candidate
                    elif handshake.get("status") != "running" and process.poll() is not None:
                        app_pid = candidate
            if process.poll() is not None and not selector.get_map():
                if app_pid is not None and process_image_path(app_pid) == executable.resolve():
                    continue
                break
    except BaseException:
        try:
            cleanup_launched_application(process, executable, app_pid)
        finally:
            process.wait(timeout=5)
            process.stdout.close()
            process.stderr.close()
        raise
    finally:
        selector.close()
    # Attribute even an app that never wrote its startup report; an exact
    # executable path is unique to this owned run, and rechecked before signals.
    if reason is not None or app_pid is None:
        cleanup_launched_application(process, executable, app_pid)
    returncode = process.wait(timeout=5)
    process.stdout.close()
    process.stderr.close()
    elapsed = time.monotonic() - started
    RUN["durations_seconds"][name] = round(elapsed, 3)
    output = normalized((stdout + stderr).decode("utf-8", errors="replace"), replacements)
    stage = {"name": name, "category": "PASS" if reason is None and returncode == 0 and app_pid is not None else
        (reason or "NATIVE_LAUNCH"), "exit_code": returncode, "expected_exit_code": 0,
        "pid": app_pid or process.pid, "launcher_pid": process.pid,
        "output_bytes": len(stdout) + len(stderr), "output_tail": output[-4000:],
        "launched_executable_sha256": expected_executable_sha}
    RUN["stages"].append(stage)
    if stage["category"] != "PASS":
        detail = f"LaunchServices stage {stage['category']} exit={returncode}; {output[-4000:]}"
        raise CheckFailure(stage["category"], name, detail)
    return app_pid


def read_cache(path: Path) -> dict[str, str]:
    values = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("//") and ":" in line and "=" in line:
            key, value = line.split(":", 1)[0], line.split("=", 1)[1]
            values[key] = value
    return values


def resolve_executable(value: str) -> str:
    candidate = Path(value)
    if candidate.is_absolute():
        return str(candidate.resolve())
    located = shutil.which(value)
    return str(Path(located).resolve()) if located else str(candidate.resolve())


def core_reuse_record(cache: dict[str, str], target_data: dict, identity: str,
                      archive: Path, requested_config: str) -> dict:
    keys = ("CMAKE_BUILD_TYPE", "CMAKE_GENERATOR", "CMAKE_C_COMPILER", "CMAKE_C_COMPILER_ARG1",
        "CMAKE_C_FLAGS", "CMAKE_C_FLAGS_DEBUG", "CMAKE_OSX_ARCHITECTURES",
        "CMAKE_OSX_DEPLOYMENT_TARGET", "CMAKE_OSX_SYSROOT", "CMAKE_SYSROOT",
        "DREAMBLAST_SANITIZERS", "CMAKE_INTERPROCEDURAL_OPTIMIZATION")
    return {
        "source_hash": tree_identity(CORE_INPUTS),
        "source_root": str(ROOT.resolve()),
        "build_type": cache.get("CMAKE_BUILD_TYPE", ""),
        "compiler": resolve_executable(cache.get("CMAKE_C_COMPILER", "")),
        "cache_inputs": {key: cache.get(key, "") for key in keys},
        "compiler_id": target_data.get("compiler", ""),
        "compiler_version": target_data.get("compiler_version", ""),
        "sanitizers": target_data.get("sanitizers", ""),
        "requested_config": requested_config,
        "identity": identity,
        "archive_sha256": sha256(archive),
    }


def validate_current_canonical_check(core_build: Path, config: str, identity: str,
                                     target_data: dict, archive: Path) -> dict | None:
    """Accept only a fresh passing check/JUnit that binds current source and build artifacts."""
    try:
        report_path = core_build / "evidence/check.json"
        junit_path = core_build / "evidence/ctest.xml"
        evidence = read_json_object(report_path)
        required = json.loads((ROOT / "tests/required-suites.json").read_text(encoding="utf-8"))["required"]
        if evidence.get("outcome") != "passed" or evidence.get("configuration") != config or \
                not isinstance(evidence.get("run_id"), str) or re.fullmatch(r"[0-9a-f]{32}", evidence["run_id"]) is None or \
                evidence.get("build_identity") != identity or sorted(evidence.get("executed", [])) != sorted(required) or \
                len(evidence.get("executed", [])) != len(required) or not _exact_positive_int(evidence.get("started_monotonic_ns")) or \
                not _exact_positive_int(evidence.get("finished_monotonic_ns")) or \
                evidence["finished_monotonic_ns"] <= evidence["started_monotonic_ns"]:
            return None
        started_unix_ns = evidence.get("started_unix_ns")
        if not _exact_positive_int(started_unix_ns) or report_path.stat().st_mtime_ns < started_unix_ns or \
                not junit_path.is_file() or junit_path.stat().st_mtime_ns < started_unix_ns:
            return None
        verifier = runpy.run_path(str(ROOT / "tools/verification.py"))
        verifier["validate_junit"](junit_path, required)
        current = runpy.run_path(str(ROOT / "tools/measure.py"))["artifact_hashes"](target_data)
        if evidence.get("artifacts") != current or current.get("archive") != sha256(archive):
            return None
        if config == "Debug" and (target_data.get("sanitizers") != "ON" or target_data.get("compiler") != "AppleClang" or
                Path(read_cache(core_build / "CMakeCache.txt").get("CMAKE_C_COMPILER", "")).name != "clang"):
            return None
        current_sources = source_files_manifest()
        return {"run_id": evidence["run_id"], "outcome": "passed",
            "executed_suites": evidence["executed"], "report_sha256": sha256(report_path),
            "report_path": report_path.relative_to(ROOT).as_posix(),
            "junit_sha256": sha256(junit_path), "started_monotonic_ns": evidence["started_monotonic_ns"],
            "junit_path": junit_path.relative_to(ROOT).as_posix(),
            "finished_monotonic_ns": evidence["finished_monotonic_ns"], "configuration": config,
            "build_identity": identity, "artifacts": current,
            "source_manifest_sha256": manifest_digest(current_sources), "archive_sha256": sha256(archive),
            "started_unix_ns": evidence["started_unix_ns"], "ended_unix_ns": evidence["ended_unix_ns"],
            "total_seconds": evidence["total_seconds"]}
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError, ET.ParseError):
        return None


def accept_canonical_check(core_build: Path, config: str, identity: str,
                           target_data: dict, archive: Path) -> dict | None:
    """The one entry for accepting a canonical check: current public text first, then the native validator."""
    try:
        runpy.run_path(str(TEXT_ROOT / "tools/verification.py"))["require_public_text"](TEXT_ROOT)
    except ValueError as error:
        raise CheckFailure("PUBLIC_TEXT", "public_text", str(error)) from error
    return validate_current_canonical_check(core_build, config, identity, target_data, archive)


def _canonical_check_with_reuse(existing: dict | None, current: dict) -> dict:
    """Keep the check identity serializable when Debug reuses a fresh canonical run."""
    result = dict(existing) if existing is not None else dict(current)
    result["reuse"] = dict(current)
    return result


def configure_core_if_needed(core_build: Path, requested_config: str = "Release") -> tuple[str, Path, str]:
    state_path = core_build / ".host-core-reuse.json"
    cache_path = core_build / "CMakeCache.txt"
    config = requested_config
    identity_path = core_build / f"identity-{config}.txt"
    targets_path = core_build / f"targets-{config}.json"
    archive = None
    identity = ""
    configured = None
    cache = {}
    target_data = {}
    reuse = False
    if cache_path.is_file():
        existing_cache = read_cache(cache_path)
        existing_type = existing_cache.get("CMAKE_BUILD_TYPE", "")
        if existing_type != config:
            raise CheckFailure("CORE_CONFIG_MISMATCH", "core_configuration",
                f"existing build cache is {existing_type or 'multi-config'}, requested {config}; refusing to rewrite it")
        if config == "Debug" and (existing_cache.get("DREAMBLAST_SANITIZERS", "").upper() != "ON" or
                Path(existing_cache.get("CMAKE_C_COMPILER", "")).name != "clang"):
            raise CheckFailure("CORE_CONFIG_MISMATCH", "core_configuration",
                "Debug host lane requires the existing Clang ASan/UBSan build cache")
    elif config == "Debug":
        raise CheckFailure("CORE_CONFIG_MISMATCH", "core_configuration",
            "Debug host lane requires an existing instrumented build directory")
    if cache_path.is_file() and identity_path.is_file() and targets_path.is_file():
        try:
            cache = read_cache(cache_path)
            identity = identity_path.read_text(encoding="utf-8").strip()
            target_data = json.loads(targets_path.read_text(encoding="utf-8"))
            archive = Path(target_data["archive"])
            source_hash = tree_identity(CORE_INPUTS)
            previous = json.loads(state_path.read_text(encoding="utf-8"))
            cache_keys = ("CMAKE_BUILD_TYPE", "CMAKE_GENERATOR", "CMAKE_C_COMPILER", "CMAKE_C_COMPILER_ARG1",
                "CMAKE_C_FLAGS", f"CMAKE_C_FLAGS_{config.upper()}", "CMAKE_OSX_ARCHITECTURES",
                "CMAKE_OSX_DEPLOYMENT_TARGET", "CMAKE_OSX_SYSROOT", "CMAKE_SYSROOT",
                "DREAMBLAST_SANITIZERS", "CMAKE_INTERPROCEDURAL_OPTIMIZATION")
            configured = {
                "source_hash": source_hash,
                "source_root": str(ROOT.resolve()),
                "build_type": cache.get("CMAKE_BUILD_TYPE", ""),
                "compiler": resolve_executable(cache.get("CMAKE_C_COMPILER", "")),
                "cache_inputs": {key: cache.get(key, "") for key in cache_keys},
                "compiler_id": target_data.get("compiler", ""),
                "compiler_version": target_data.get("compiler_version", ""),
                "sanitizers": target_data.get("sanitizers", ""),
                "requested_config": config,
                "identity": identity,
                "archive_sha256": sha256(archive),
            }
            reuse = (previous == configured and configured["build_type"] == config and
                Path(cache.get("CMAKE_HOME_DIRECTORY", "")).resolve() == ROOT.resolve() and
                archive.is_file() and (core_build / "db-interactive-devices").is_file() and
                configured["compiler_id"] and configured["compiler_version"])
        except (OSError, KeyError, ValueError, json.JSONDecodeError):
            reuse = False
    if RUN.get("canonical_check") is not None or config == "Debug":
        check_identity = accept_canonical_check(core_build, config, identity, target_data, archive) \
            if archive is not None and identity and targets_path.is_file() else None
        if check_identity is None:
            raise CheckFailure("CORE_CONFIG_MISMATCH", "core_configuration",
                "existing Core archive lacks matching fresh canonical check/JUnit evidence; refusing to rebuild or reconfigure it")
        configured = core_reuse_record(cache, target_data, identity, archive, config)
        atomic_json(state_path, configured)
        RUN["core_build"] = "reused_from_fresh_canonical_check_evidence"
        RUN["canonical_check"] = _canonical_check_with_reuse(RUN.get("canonical_check"), check_identity)
    elif reuse:
        RUN["core_build"] = "reused_after_input_identity_archive_comparison"
    else:
        run_command("core_configure", ["cmake", "-S", str(ROOT), "-B", str(core_build),
            "-DCMAKE_BUILD_TYPE=" + config], ROOT, 25.0, "CORE_CONFIGURE")
        run_command("core_build", ["cmake", "--build", str(core_build), "--config", config,
            "--target", "dreamblast_core", "db-interactive-devices"], ROOT, 25.0, "CORE_BUILD")
        identity = identity_path.read_text(encoding="utf-8").strip()
        archive = Path(json.loads(targets_path.read_text(encoding="utf-8"))["archive"])
        cache = read_cache(cache_path)
        target_data = json.loads(targets_path.read_text(encoding="utf-8"))
        configured = core_reuse_record(cache, target_data, identity, archive, config)
        state_path.write_text(json.dumps(configured, sort_keys=True) + "\n", encoding="utf-8")
        RUN["core_build"] = "configured_and_built"
    if archive is None or not archive.is_file() or not identity:
        raise CheckFailure("CORE_IDENTITY", "core_identity", "core identity or archive is unavailable")
    return identity, archive, config


def run_canonical_check() -> dict:
    """Run the portable canonical gate once and retain its exact current evidence identity."""
    started_ns = time.monotonic_ns()
    started_unix_ns = time.time_ns()
    run_command("canonical_check", ["sh", str(ROOT / "scripts/check.sh")], ROOT, 300.0,
        "CANONICAL_CHECK", ((str(ROOT.resolve()), "<project>"),), output_limit=524288,
        extra_env={"DREAMBLAST_BUILD_DIR": str(BUILD_DIR), "DREAMBLAST_CONFIG": CONFIG})
    finished_ns = time.monotonic_ns()
    report_path = BUILD_DIR / "evidence/check.json"
    junit_path = BUILD_DIR / "evidence/ctest.xml"
    try:
        evidence = read_json_object(report_path)
        required = json.loads((ROOT / "tests/required-suites.json").read_text(encoding="utf-8"))["required"]
        report_stat = report_path.stat()
        junit_stat = junit_path.stat()
        identity = (BUILD_DIR / f"identity-{CONFIG}.txt").read_text(encoding="utf-8").strip()
        target_data = json.loads((BUILD_DIR / f"targets-{CONFIG}.json").read_text(encoding="utf-8"))
        archive = Path(target_data["archive"])
        if report_stat.st_mtime_ns < started_unix_ns or junit_stat.st_mtime_ns < started_unix_ns:
            raise ValueError("canonical check/JUnit is older than this invocation")
        if evidence.get("started_unix_ns", 0) < started_unix_ns or evidence.get("ended_unix_ns", 0) > time.time_ns() or \
                finished_ns <= started_ns:
            raise ValueError("canonical report run boundaries do not match the completed invocation")
        check_identity = accept_canonical_check(BUILD_DIR, CONFIG, identity, target_data, archive)
        if check_identity is None:
            raise ValueError("canonical check/JUnit, required inventory or exact artifacts are stale or inconsistent")
        source_files = source_files_manifest()
        recorded_sources = {key.removeprefix("verification_source:"): value
            for key, value in evidence["artifacts"].items() if key.startswith("verification_source:")}
        if recorded_sources != source_files:
            raise ValueError("canonical source manifest does not match current verification sources")
        return {
            "run_id": evidence["run_id"], "outcome": evidence["outcome"],
            "configuration": evidence["configuration"], "build_identity": evidence["build_identity"],
            "started_monotonic_ns": evidence["started_monotonic_ns"],
            "finished_monotonic_ns": evidence["finished_monotonic_ns"],
            "report_sha256": sha256(report_path), "junit_sha256": sha256(junit_path),
            "report_path": report_path.relative_to(ROOT).as_posix(),
            "junit_path": junit_path.relative_to(ROOT).as_posix(),
            "source_manifest_sha256": manifest_digest(source_files),
            "archive_sha256": sha256(archive), "artifacts": evidence["artifacts"],
            "executed_suites": evidence["executed"],
            "started_unix_ns": evidence["started_unix_ns"], "ended_unix_ns": evidence["ended_unix_ns"],
            "total_seconds": evidence["total_seconds"], "invocation_started_monotonic_ns": started_ns,
            "invocation_finished_monotonic_ns": finished_ns,
        }
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError, ET.ParseError) as error:
        raise CheckFailure("CANONICAL_CHECK", "canonical_evidence", str(error)) from error


def prepare_and_run() -> tuple[subprocess.CompletedProcess[str], Path]:
    global BUILD_DIR
    base = BUILD_DIR / "host-check"
    run_id = uuid.uuid4().hex[:12]
    run_dir = base / "runs" / run_id
    prefix = run_dir / "prefix"
    consumer = run_dir / "consumer"
    host_build = run_dir / "host-build"
    report = run_dir / "report.json"
    for path in (run_dir, prefix, consumer, host_build):
        path.mkdir(parents=True, exist_ok=True)
    RUN.update({"run_id": run_id, "stage": STAGE, "durations_seconds": {}, "stages": [],
        "observations": [], "report": f"{base.name}/runs/{run_id}/report.json"})
    replacements = ((str(ROOT.resolve()), "<project>"), (str(run_dir.resolve()), "<run>"),
        (str(BUILD_DIR.resolve()), "<build>"))

    expected_id, archive, config = configure_core_if_needed(BUILD_DIR, CONFIG)
    RUN["core_build_id"] = expected_id
    RUN["core_archive_sha256"] = sha256(archive)
    fixture_test = BUILD_DIR / "db-interactive-devices"
    run_command("fixture_admission", [sys.executable, "-I", str(ROOT / "tests/test_interactive_fixture.py"),
        str(fixture_test)], ROOT, 25.0, "FIXTURE_ADMISSION", replacements)
    guest = run_dir / "interactive.bin"
    run_command("fixture_encode", [sys.executable, "-I", str(ROOT / "tools/encode_interactive_fixture.py"),
        "--source", "tests/test_interactive_devices.c", "--case", "case_interactive_guest_words",
        "--output", str(guest)], ROOT, 25.0, "FIXTURE_ENCODE", replacements)
    if not guest.is_file() or guest.stat().st_size != EXPECTED_GUEST_SIZE or sha256(guest) != EXPECTED_GUEST_SHA256:
        raise CheckFailure("FIXTURE_IDENTITY", "fixture_identity", "admitted guest size/digest mismatch")
    RUN["guest_sha256_before"] = sha256(guest)
    RUN["fixture"] = {"label": "interactive.bin", "size": EXPECTED_GUEST_SIZE,
        "sha256": EXPECTED_GUEST_SHA256, "rights": "local_use_only"}
    run_command("install_core", ["cmake", "--install", str(BUILD_DIR), "--config", config,
        "--prefix", str(prefix)], ROOT, 25.0, "CORE_INSTALL", replacements)
    shutil.copytree(ROOT / "tools/macos", consumer, dirs_exist_ok=True)
    # Keep the resource name aligned with the app's normal bundle lookup.
    consumer_guest = consumer / "interactive.bin"
    shutil.copyfile(guest, consumer_guest)
    configure = ["cmake", "-S", str(consumer), "-B", str(host_build),
        "-DDreamblast_EXPECTED_PREFIX=" + str(prefix),
        "-DDreamblast_EXPECTED_BUILD_ID=" + expected_id,
        "-DDreamblast_GUEST_FILE=" + str(consumer_guest),
        "-DDreamblast_DIR=" + str(prefix / "lib/cmake/Dreamblast"),
        "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF",
        "-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF", "-DCMAKE_FIND_USE_PACKAGE_ROOT_PATH=OFF",
        "-DCMAKE_FIND_USE_CMAKE_ENVIRONMENT_PATH=OFF"]
    run_command("host_configure", configure, ROOT, 25.0, "HOST_CONFIGURE", replacements)
    run_command("host_build", ["cmake", "--build", str(host_build), "--config", "Release"],
        ROOT, 25.0, "HOST_BUILD", replacements)
    app_bundle = host_build / "dreamblast-host-selftest.app"
    native_report = run_dir / "native-result.json"
    native_executable = app_bundle / "Contents/MacOS/dreamblast-host-selftest"
    native_result = run_native_bundle("native_tracer", native_executable,
        [str(consumer_guest), str(native_report), STAGE, RUN["run_id"]], native_report,
        RUN["run_id"], None, replacements, bundle=app_bundle, launch_services=(STAGE == "host"))
    if not native_report.is_file():
        raise CheckFailure("NATIVE_REPORT", "native_tracer", "launched app produced no native result report")
    RUN["native_result"] = native_result
    RUN["native_report"] = f"host-check/runs/{run_id}/native-result.json"
    native_stage = next(stage for stage in reversed(RUN["stages"]) if stage["name"] == "native_tracer")
    native_stage["category"] = "PASS" if native_result.get("success") is True else "NATIVE_ORACLE"
    native_stage["exit_code"] = 0 if native_result.get("success") is True else 1
    output = "\n".join(native_result.get("failures", []))
    result = subprocess.CompletedProcess(["native-app-bundle"],
        0 if native_result.get("success") is True else 1, stdout=output, stderr="")
    RUN["observations"] = [f"installed_api_revision_{API_REVISION}", "appkit_event_queue", "production_draw",
        "guest_rgb565", "audio_queue_callback", "guest_pcm_consumption", "synchronous_close"]
    RUN["app_bundle_sha256"] = sha256(host_build / "dreamblast-scene-host.app/Contents/MacOS/dreamblast-scene-host")
    return result, report


def digest_source_set() -> str:
    return manifest_digest(source_files_manifest())


def source_files_manifest() -> dict[str, str]:
    paths = runpy.run_path(str(ROOT / "tools/verification.py"))["verification_source_paths"](ROOT)
    return {item.relative_to(ROOT).as_posix(): sha256(item) for item in paths}


def manifest_digest(hashes: dict[str, str]) -> str:
    entries = [label.encode("utf-8") + b"\0" + bytes.fromhex(digest)
        for label, digest in sorted(hashes.items())]
    return hashlib.sha256(b"\0".join(entries)).hexdigest()


def digest_tree(path: Path) -> str:
    return manifest_digest(tree_files_manifest(path))


def tree_files_manifest(path: Path) -> dict[str, str]:
    return {item.relative_to(path).as_posix(): sha256(item)
        for item in sorted(p for p in path.rglob("*") if p.is_file())}


def _exact_positive_int(value) -> bool:
    return type(value) is int and value > 0


def _is_sha256(value) -> bool:
    return isinstance(value, str) and re.fullmatch(r"[0-9a-f]{64}", value) is not None


def _capture_rgba(value) -> tuple[int, int, int, int] | None:
    if not isinstance(value, str) or re.fullmatch(r"[0-9a-f]{8}", value) is None:
        return None
    return tuple(int(value[index:index + 2], 16) for index in (0, 2, 4, 6))


def _capture_tile_matches(value, pressed: bool) -> bool:
    rgba = _capture_rgba(value)
    if rgba is None:
        return False
    red, green, blue, alpha = rgba
    return alpha >= 240 and (red >= 192 and red >= green + 64 and red >= blue + 64 if pressed else
        green >= 192 and green >= red + 64 and green >= blue + 64)


def _capture_background_matches(value) -> bool:
    rgba = _capture_rgba(value)
    return rgba is not None and rgba[0] <= 32 and rgba[1] <= 32 and rgba[2] <= 32 and rgba[3] >= 240


def _validate_window_capture(value: dict, expected_pid: int) -> list[str]:
    errors = []
    if not isinstance(value, dict) or value.get("method") != "ScreenCaptureKit.SCScreenshotManager.captureImageWithFilter" or \
            value.get("pid") != expected_pid:
        return ["native window capture method/PID identity is invalid"]
    captures = {"neutral": False, "pressed": True}
    unavailable_reasons = {"screen_capture_access_denied", "screencapturekit_unsupported", "own_window_not_found"}
    geometry_keys = ("scale_x", "scale_y", "window_width_points", "window_height_points",
        "content_top_points", "canvas_left_points", "canvas_top_points", "canvas_width_points", "canvas_height_points")
    for checkpoint, pressed in captures.items():
        result = value.get(checkpoint)
        if not isinstance(result, dict):
            errors.append("native window capture result is malformed: " + checkpoint)
            continue
        status = result.get("status")
        if status == "unavailable":
            reason = result.get("reason")
            if reason not in unavailable_reasons or any(key in result for key in ("window_id", "geometry", "samples", "sha256")):
                errors.append("native window capture unavailable result is malformed: " + checkpoint)
        elif status == "executed_fail":
            if not isinstance(result.get("reason"), str) or not result["reason"].strip():
                errors.append("native window capture failure lacks a reason: " + checkpoint)
            else:
                errors.append("native window capture attempted and failed: " + checkpoint + ": " + result["reason"])
        elif status == "executed_pass":
            if result.get("pid") != expected_pid:
                errors.append("native window capture PID differs from launched process: " + checkpoint)
            if not _exact_positive_int(result.get("window_id")):
                errors.append("native window capture window identity is invalid: " + checkpoint)
            geometry = result.get("geometry")
            if not isinstance(geometry, dict) or any(type(geometry.get(key)) is not int or geometry[key] <= 0
                    for key in ("image_width", "image_height")) or any(
                    isinstance(geometry.get(key), bool) or not isinstance(geometry.get(key), (int, float)) or
                    not math.isfinite(geometry[key]) for key in geometry_keys):
                errors.append("native window capture geometry is malformed: " + checkpoint)
            else:
                if geometry["image_width"] > 4096 or geometry["image_height"] > 4096 or \
                        not (0.5 <= geometry["scale_x"] <= 4.0) or not (0.5 <= geometry["scale_y"] <= 4.0) or \
                        abs(geometry["scale_x"] - geometry["scale_y"]) > max(0.01, max(geometry["scale_x"], geometry["scale_y"]) * 0.02) or \
                        geometry["window_width_points"] <= 0 or geometry["window_height_points"] <= 0 or \
                        geometry["content_top_points"] < 0 or geometry["canvas_left_points"] < 0 or \
                        geometry["canvas_top_points"] < 0 or geometry["canvas_width_points"] != 640 or \
                        geometry["canvas_height_points"] != 480:
                    errors.append("native window capture geometry bounds or canvas layout differ: " + checkpoint)
            samples = result.get("samples")
            if not isinstance(samples, dict) or not _capture_tile_matches(samples.get("tile_rgba"), pressed) or \
                    not _capture_background_matches(samples.get("background_rgba")):
                errors.append("native window capture independent pixel oracle differs: " + checkpoint)
            if not _is_sha256(result.get("sha256")):
                errors.append("native window capture image digest is invalid: " + checkpoint)
            if "reason" in result:
                errors.append("native window capture pass carries a failure reason: " + checkpoint)
        else:
            errors.append("native window capture status is invalid: " + checkpoint)
    return errors


def _window_capture_observation(result: dict) -> tuple[str, str]:
    status = result.get("status") if isinstance(result, dict) else "executed_fail"
    if status == "unavailable":
        return status, "unavailable: " + str(result.get("reason", "missing reason"))
    if status == "executed_pass":
        samples = result.get("samples", {})
        return status, "tile_rgba=" + str(samples.get("tile_rgba")) + "; background_rgba=" + \
            str(samples.get("background_rgba")) + "; sha256=" + str(result.get("sha256"))
    return "executed_fail", "executed_fail: " + str(result.get("reason", "missing failure reason"))


def _read_bounded_regular(path: Path, limit: int) -> bytes:
    descriptor = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        info = os.fstat(descriptor)
        if not stat.S_ISREG(info.st_mode) or info.st_size > limit:
            raise ValueError("artifact is not a bounded regular file")
        payload = bytearray()
        while len(payload) <= limit:
            chunk = os.read(descriptor, min(65536, limit + 1 - len(payload)))
            if not chunk:
                break
            payload.extend(chunk)
        if len(payload) > limit:
            raise ValueError("artifact exceeds its byte bound")
        return bytes(payload)
    finally:
        os.close(descriptor)


def validate_scene_qualification(value: dict, expected_run_id: str | None = None,
                                 artifact_root: Path | None = None,
                                 check_root: Path | None = None) -> list[str]:
    """Refuse scene records with stale identity, false semantics or incomplete units."""
    if not isinstance(value, dict):
        return ["scene qualification record is not an object"]
    errors = []
    if value.get("schema") != 1 or value.get("outcome") != "passed":
        errors.append("scene qualification schema/outcome is not passing")
    run_id = value.get("run_id")
    if not isinstance(run_id, str) or re.fullmatch(r"[0-9a-f]{32}", run_id) is None or \
            (expected_run_id is not None and run_id != expected_run_id):
        errors.append("scene qualification run ID is missing, stale or foreign")

    check = value.get("canonical_check")
    if not isinstance(check, dict):
        errors.append("canonical check identity is absent")
        check = {}
    check_id = check.get("run_id")
    if not isinstance(check_id, str) or re.fullmatch(r"[0-9a-f]{32}", check_id) is None or \
            check.get("outcome") != "passed" or check.get("configuration") not in ("Release", "Debug") or \
            not isinstance(check.get("build_identity"), str) or not check["build_identity"].startswith("dreamblast-"):
        errors.append("canonical check is stale or does not identify a passing build")
    for key in ("report_sha256", "junit_sha256", "source_manifest_sha256", "archive_sha256"):
        if not _is_sha256(check.get(key)):
            errors.append("canonical check has missing or invalid " + key)
    check_start = check.get("started_monotonic_ns")
    check_end = check.get("finished_monotonic_ns")
    native = value.get("native")
    native_wall_start = native.get("started_unix_ns") if isinstance(native, dict) else None
    if not _exact_positive_int(check_start) or not _exact_positive_int(check_end) or check_end <= check_start:
        errors.append("canonical check run boundaries are missing or inconsistent")
    elif native_wall_start is not None and (not _exact_positive_int(check.get("ended_unix_ns")) or
            not _exact_positive_int(native_wall_start) or check["ended_unix_ns"] >= native_wall_start):
        errors.append("canonical check did not finish before the native app launch")
    if "invocation_started_monotonic_ns" in check and (
            not _exact_positive_int(check.get("invocation_started_monotonic_ns")) or
            not _exact_positive_int(check.get("invocation_finished_monotonic_ns")) or
            check["invocation_finished_monotonic_ns"] <= check["invocation_started_monotonic_ns"]):
        errors.append("canonical parent invocation monotonic boundaries are invalid")
    try:
        required = json.loads((ROOT / "tests/required-suites.json").read_text(encoding="utf-8"))["required"]
        executed = check.get("executed_suites")
        if not isinstance(executed, list) or sorted(executed) != sorted(required) or len(executed) != len(required):
            errors.append("canonical check suite inventory is incomplete or duplicated")
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError):
        errors.append("canonical suite policy is unavailable")
    check_artifacts = check.get("artifacts")
    if not isinstance(check_artifacts, dict) or check_artifacts.get("archive") != check.get("archive_sha256"):
        errors.append("canonical check archive identity differs")
    elif check.get("source_manifest_sha256") != manifest_digest({
            key.removeprefix("verification_source:"): value for key, value in check_artifacts.items()
            if key.startswith("verification_source:")}):
        errors.append("canonical check source manifest digest differs")
    if check_root is not None:
        for path_key, hash_key, limit in (("report_path", "report_sha256", 2 * 1024 * 1024),
                ("junit_path", "junit_sha256", 4 * 1024 * 1024)):
            relative = check.get(path_key)
            if not isinstance(relative, str) or Path(relative).is_absolute() or ".." in Path(relative).parts:
                errors.append("canonical check artifact path is unsafe: " + path_key)
                continue
            try:
                payload = _read_bounded_regular(check_root / relative, limit)
                if hashlib.sha256(payload).hexdigest() != check.get(hash_key):
                    errors.append("canonical check artifact digest differs: " + path_key)
            except (OSError, ValueError):
                errors.append("canonical check artifact is missing or nonregular: " + path_key)

    replay = value.get("replay")
    if not isinstance(replay, dict):
        errors.append("fixed public-API replay evidence is absent")
        replay = {}
    if replay.get("api_revision") != API_REVISION or replay.get("profile") != "dreamcast-direct-load-scene" or \
            not _exact_positive_int(replay.get("consumer_pid")) or not _is_sha256(replay.get("consumer_executable_sha256")):
        errors.append("fixed replay consumer identity differs")
    expected_runs = [(1597, 1597, 1597), (1101, 1101, 2698)]
    runs = replay.get("runs")
    if not isinstance(runs, list) or len(runs) != len(expected_runs):
        errors.append("fixed replay work inventory is incomplete")
    else:
        for row, expected in zip(runs, expected_runs):
            keys = ("requested_retired", "completed_retired", "cumulative_retired")
            if not isinstance(row, dict) or tuple(row.get(key) for key in keys) != expected or \
                    any(type(row.get(key)) is not int for key in keys):
                errors.append("fixed replay requested/completed work differs")
                break
    output_sizes = {"neutral.rgb565le": 153600, "pressed.rgb565le": 153600,
        "silent.pcm16le": 16, "pressed.pcm16le": 816}
    outputs = replay.get("outputs")
    if not isinstance(outputs, list) or len(outputs) != len(output_sizes) or \
            {row.get("name") for row in outputs if isinstance(row, dict)} != set(output_sizes):
        errors.append("fixed replay raw output inventory is incomplete or duplicated")
        outputs = []
    for row in outputs:
        if not isinstance(row, dict):
            errors.append("fixed replay output row is malformed")
            continue
        name, relative = row.get("name"), row.get("path")
        if name not in output_sizes or type(row.get("bytes")) is not int or row["bytes"] != output_sizes.get(name) or \
                not _is_sha256(row.get("sha256")) or not isinstance(relative, str) or \
                Path(relative).is_absolute() or ".." in Path(relative).parts:
            errors.append("fixed replay raw output has invalid size, digest or path")
            continue
        if artifact_root is not None:
            try:
                raw = _read_bounded_regular(artifact_root / relative, output_sizes[name])
                if len(raw) != output_sizes[name] or hashlib.sha256(raw).hexdigest() != row["sha256"]:
                    errors.append("fixed replay raw output is missing or drifted: " + name)
            except (OSError, ValueError):
                errors.append("fixed replay raw output is missing or nonregular: " + name)
    metadata_path = replay.get("metadata_path")
    if not isinstance(metadata_path, str) or Path(metadata_path).is_absolute() or ".." in Path(metadata_path).parts or \
            not _is_sha256(replay.get("metadata_sha256")):
        errors.append("fixed replay metadata identity is invalid")
    elif artifact_root is not None:
        try:
            metadata = _read_bounded_regular(artifact_root / metadata_path, 65536)
            if hashlib.sha256(metadata).hexdigest() != replay["metadata_sha256"]:
                errors.append("fixed replay metadata digest differs")
        except (OSError, ValueError):
            errors.append("fixed replay metadata is missing or nonregular")
    snapshots = replay.get("snapshots")
    if not isinstance(snapshots, list) or len(snapshots) != 2 or \
            {row.get("name") for row in snapshots if isinstance(row, dict)} != {"neutral", "pressed"}:
        errors.append("snapshot geometry inventory is incomplete")
    else:
        for row in snapshots:
            keys = ("width", "height", "stride_bytes", "bytes", "retired")
            if not isinstance(row, dict) or any(type(row.get(key)) is not int for key in keys) or \
                    (row.get("width"), row.get("height"), row.get("stride_bytes"), row.get("bytes"), row.get("format")) != \
                    (320, 240, 640, 153600, "rgb565le"):
                errors.append("snapshot geometry/format differs")
                break
    expected_audio = [("silent", 4, 16, 0, 4), ("pressed", 204, 816, 4, 208)]
    audio = replay.get("audio")
    if not isinstance(audio, list) or len(audio) != 2:
        errors.append("audio frame/range inventory is incomplete")
    else:
        for row, expected in zip(audio, expected_audio):
            keys = ("name", "frames", "bytes", "start_sample", "end_sample")
            if not isinstance(row, dict) or tuple(row.get(key) for key in keys) != expected or \
                    any(type(row.get(key)) is not int for key in keys[1:]):
                errors.append("audio frames/bytes/sample range differs")
                break

    if not isinstance(native, dict):
        errors.append("actual native-process telemetry is absent")
        native = {}
    if not _exact_positive_int(native.get("pid")) or not _is_sha256(native.get("executable_sha256")):
        errors.append("native PID/executable identity is invalid")
    if native.get("telemetry_schema") != 1 or native.get("clock") != "CLOCK_MONOTONIC" or \
            not _exact_positive_int(native.get("monotonic_start_ns")) or \
            not _exact_positive_int(native.get("monotonic_end_ns")) or \
            not _exact_positive_int(native.get("monotonic_duration_ns")) or \
            native.get("monotonic_end_ns", 0) - native.get("monotonic_start_ns", 0) != native.get("monotonic_duration_ns"):
        errors.append("native telemetry interval is missing or inconsistent")
    if not _exact_positive_int(native.get("started_unix_ns")) or \
            not _exact_positive_int(native.get("interval_start_unix_ns")) or \
            native["interval_start_unix_ns"] < native["started_unix_ns"]:
        errors.append("native scene interval wall boundary is missing or precedes process launch")
    if native.get("launched_pid") != native.get("pid") or native.get("launched_executable_sha256") != native.get("executable_sha256"):
        errors.append("native telemetry is not bound to the launched app process")
    counters = native.get("counters")
    counter_names = ("requested_retired", "completed_retired", "requested_sample_frames", "produced_sample_frames",
        "produced_sample_bytes", "snapshot_requests", "snapshot_count", "callback_entries",
        "callback_consumed_frames", "callback_zero_fill_frames", "reset_count")
    if not isinstance(counters, dict) or any(
            type(counters.get(key)) is not int or counters[key] < 0 for key in counter_names):
        errors.append("native telemetry counters are missing or invalid")
    elif counters["completed_retired"] > counters["requested_retired"] or \
            counters["produced_sample_frames"] > counters["requested_sample_frames"] or \
            counters["produced_sample_bytes"] != counters["produced_sample_frames"] * 4 or \
            counters["snapshot_count"] > counters["snapshot_requests"] or \
            counters["callback_consumed_frames"] > counters["produced_sample_frames"] or \
            counters["callback_entries"] == 0 or counters["callback_consumed_frames"] == 0 or \
            counters["reset_count"] == 0:
        errors.append("native telemetry totals are inconsistent or omit actual callback consumption")
    lifetime = native.get("counter_lifetime")
    if not isinstance(lifetime, str) or "span resets" not in lifetime or "setup/reset calls" not in lifetime:
        errors.append("native telemetry reset/lifetime boundary is not stated")
    rss = native.get("peak_rss")
    if not isinstance(rss, dict):
        errors.append("native peak RSS availability is malformed")
    elif isinstance(rss, dict) and rss.get("available") is True:
        if not _exact_positive_int(rss.get("raw_value")) or not _exact_positive_int(rss.get("bytes")) or \
                rss.get("source") != "getrusage(RUSAGE_SELF).ru_maxrss" or rss.get("native_unit") != "bytes" or \
                rss.get("raw_value") != rss.get("bytes"):
            errors.append("native peak RSS identity or units are invalid")
    elif rss.get("available") is not False or not isinstance(rss.get("reason"), str) or not rss["reason"].strip():
        errors.append("unavailable native RSS lacks a reason")
    window_capture = native.get("window_capture")
    errors.extend(_validate_window_capture(window_capture, native.get("pid")))
    native_report_path = native.get("report_path")
    if not isinstance(native_report_path, str) or Path(native_report_path).is_absolute() or ".." in Path(native_report_path).parts or \
            not _is_sha256(native.get("report_sha256")):
        errors.append("actual native report path/digest is invalid")
    elif artifact_root is not None:
        try:
            raw_report = _read_bounded_regular(artifact_root / native_report_path, NATIVE_JSON_MAX)
            native_report = read_json_object(artifact_root / native_report_path)
            if hashlib.sha256(raw_report).hexdigest() != native["report_sha256"] or \
                    native_report.get("run_id") != run_id or native_report.get("pid") != native.get("pid") or \
                    native_report.get("executable_sha256") != native.get("executable_sha256") or \
                    native_report.get("exit_code") != 0 or native_report.get("success") is not True:
                errors.append("actual native report is stale, foreign or failed")
            if native_report.get("window_capture") != window_capture:
                errors.append("actual native report window capture differs from scene record")
        except (OSError, ValueError, UnicodeDecodeError, json.JSONDecodeError, AttributeError):
            errors.append("actual native report is missing, nonregular or malformed")

    observations = value.get("observations")
    if not isinstance(observations, list) or not observations:
        errors.append("required scene observations are absent")
    else:
        names = [row.get("name") for row in observations if isinstance(row, dict)]
        if set(names) != set(SCENE_REQUIRED_OBSERVATIONS) or len(names) != len(SCENE_REQUIRED_OBSERVATIONS) or \
                len(names) != len(set(names)) or any(not isinstance(row, dict) or
                (row.get("outcome") not in ("unavailable", "executed_pass", "executed_fail")
                    if row.get("name") in SCENE_CAPTURE_OBSERVATIONS else row.get("outcome") != "executed_pass") or
                not isinstance(row.get("expected"), str) or not row["expected"] or
                not isinstance(row.get("actual"), str) or not row["actual"] for row in observations):
            errors.append("scene observation inventory is missing, duplicate, skipped or lacks semantics")
        for name, checkpoint in SCENE_CAPTURE_OBSERVATIONS.items():
            rows = [row for row in observations if isinstance(row, dict) and row.get("name") == name]
            result = window_capture.get(checkpoint) if isinstance(window_capture, dict) else None
            expected_outcome, expected_actual = _window_capture_observation(result)
            if len(rows) != 1 or rows[0].get("outcome") != expected_outcome or rows[0].get("actual") != expected_actual:
                errors.append("scene window capture observation differs from its native result: " + checkpoint)
        scene_oracles = {"wrong_expected_pixel_control": "SCENE_CONTRACT: neutral framebuffer differs",
            "wrong_expected_pcm_control": "SCENE_CONTRACT: pressed PCM sample bytes or range differs",
            **{name: oracle[1] for name, oracle in SCENE_NEGATIVE_ORACLES.items()}}
        for name, expected in scene_oracles.items():
            matches = [row for row in observations if isinstance(row, dict) and row.get("name") == name]
            if len(matches) != 1 or matches[0].get("actual") != expected:
                errors.append("scene negative control has an absent or wrong semantic reason: " + name)
    controls = value.get("negative_controls")
    expected_control_names = set(SCENE_NEGATIVE_ORACLES)
    if not isinstance(controls, list) or len(controls) != len(expected_control_names) or \
            {row.get("name") for row in controls if isinstance(row, dict)} != expected_control_names:
        errors.append("scene negative child inventory is incomplete or duplicated")
        controls = []
    stages = value.get("stages")
    if not isinstance(stages, list):
        errors.append("scene process stage inventory is absent")
        stages = []
    for control in controls:
        if not isinstance(control, dict):
            errors.append("scene negative child row is malformed")
            continue
        name = control.get("name")
        mode, expected_reason = SCENE_NEGATIVE_ORACLES.get(name, (None, None))
        report_path = control.get("report_path")
        if control.get("mode") != mode or control.get("expected_reason") != expected_reason or \
                control.get("actual_reason") != expected_reason or control.get("expected_exit_code") != 1 or \
                control.get("actual_exit_code") != 1 or not _exact_positive_int(control.get("pid")) or \
                not _is_sha256(control.get("executable_sha256")) or not _is_sha256(control.get("bundle_sha256")) or \
                not _is_sha256(control.get("report_sha256")) or not isinstance(report_path, str) or \
                Path(report_path).is_absolute() or ".." in Path(report_path).parts:
            errors.append("scene negative child identity, named reason or exit result differs: " + str(name))
            continue
        if control.get("bundle_sha256") != native.get("app_bundle_sha256"):
            errors.append("scene negative child bundle differs from the positive app bundle")
        linked = [stage for stage in stages if isinstance(stage, dict) and stage.get("name") == control.get("native_stage")]
        if len(linked) != 1 or linked[0].get("category") != "PASS" or linked[0].get("pid") != control.get("pid"):
            errors.append("scene negative child has no matching bounded launch stage")
        if artifact_root is not None:
            try:
                payload = _read_bounded_regular(artifact_root / report_path, NATIVE_JSON_MAX)
                child = read_json_object(artifact_root / report_path)
                if hashlib.sha256(payload).hexdigest() != control["report_sha256"] or \
                        child.get("run_id") != run_id or child.get("pid") != control["pid"] or \
                        child.get("executable_sha256") != control["executable_sha256"] or \
                        child.get("test_mode") != mode or child.get("success") is not False or \
                        child.get("failures") != [expected_reason] or child.get("exit_code") != 1:
                    errors.append("scene negative child report is stale or not the exact named semantic failure: " + str(name))
            except (OSError, ValueError, json.JSONDecodeError):
                errors.append("scene negative child report is missing, nonregular or malformed: " + str(name))
    return errors


def validate_success_report(value: dict, expected_run_id: str | None = None,
                            artifact_root: Path | None = None) -> list[str]:
    """Strict anti-false-green validation for a completed native package journey."""
    errors = []
    if not isinstance(value, dict) or value.get("success") is not True:
        return ["report is not a successful object"]
    run_id = value.get("run_id")
    if not isinstance(run_id, str) or re.fullmatch(r"[0-9a-f]{32}", run_id) is None:
        errors.append("run ID is absent or malformed")
    if expected_run_id is not None and run_id != expected_run_id:
        errors.append("report run ID is stale or differs from this invocation")
    if not isinstance(value.get("started_unix_ns"), int) or not isinstance(value.get("run_finished_unix_ns"), int) or \
            value["run_finished_unix_ns"] <= value["started_unix_ns"]:
        errors.append("run interval is missing or inconsistent")
    if value.get("api_revision") != API_REVISION or not str(value.get("core_build_id", "")).startswith("dreamblast-"):
        errors.append("core API/build identity differs")
    fixture = value.get("fixture", {})
    if not isinstance(fixture, dict) or fixture.get("size") != EXPECTED_GUEST_SIZE or \
            fixture.get("sha256") != EXPECTED_GUEST_SHA256 or fixture.get("rights") != "local_use_only":
        errors.append("admitted guest identity differs")
    elif any(not isinstance(fixture.get(key), str) or re.fullmatch(r"[0-9a-f]{64}", fixture[key]) is None or
             fixture.get(key + "_after") != fixture.get(key)
             for key in ("source_sha256", "encoder_sha256", "manifest_sha256")):
        errors.append("fixture source/encoder/manifest before/after identity is missing or changed")
    for before, after in (
        ("source_before", "source_after"),
        ("core_source_sha256_before", "core_source_sha256_after"),
        ("host_source_sha256_before", "host_source_sha256_after"),
        ("core_archive_sha256_before", "core_archive_sha256_after"),
        ("installed_archive_sha256_before", "installed_archive_sha256_after"),
        ("relocated_archive_sha256_before", "relocated_archive_sha256_after"),
        ("app_bundle_sha256_before", "app_bundle_sha256_after"),
        ("guest_sha256_before", "guest_sha256_after"),
    ):
        left, right = value.get(before), value.get(after)
        if not isinstance(left, str) or re.fullmatch(r"[0-9a-f]{64}", left) is None or left != right:
            errors.append(f"artifact drift or missing digest: {before}/{after}")
    for before_key, after_key in (("source_files_before", "source_files_after"),
                                  ("host_source_files_before", "host_source_files_after"),
                                  ("core_source_files", "core_source_files_after"),
                                  ("app_bundle_files_before", "app_bundle_files_after")):
        before_files, after_files = value.get(before_key), value.get(after_key)
        if not isinstance(before_files, dict) or not before_files or before_files != after_files:
            errors.append(f"per-file source/artifact manifest is absent or drifted: {before_key}/{after_key}")
        elif any(not isinstance(name, str) or Path(name).is_absolute() or ".." in Path(name).parts or
                 not isinstance(digest, str) or re.fullmatch(r"[0-9a-f]{64}", digest) is None
                 for name, digest in before_files.items()):
            errors.append(f"per-file manifest contains an unsafe label or invalid digest: {before_key}")
    core_sources = value.get("core_source_files")
    if isinstance(core_sources, dict) and set(core_sources) != set(CORE_INPUTS):
        errors.append("Core source identity does not list the exact identity inputs")
    source_files = value.get("source_files_before")
    if isinstance(source_files, dict) and manifest_digest(source_files) != value.get("source_before"):
        errors.append("recursive verification source digest does not match its per-file manifest")
    host_files = value.get("host_source_files_before")
    if isinstance(host_files, dict) and manifest_digest(host_files) != value.get("host_source_sha256_before"):
        errors.append("host source digest does not match its per-file manifest")
    if isinstance(core_sources, dict) and manifest_digest(core_sources) != value.get("core_source_sha256_before"):
        errors.append("Core source digest does not match its per-file identity inputs")
    app_files = value.get("app_bundle_files_after")
    if isinstance(app_files, dict) and manifest_digest(app_files) != value.get("app_bundle_sha256_after"):
        errors.append("app bundle content digest differs from its per-file manifest")
    for key in ("core_archive_sha256", "compiler_version", "cmake_version", "configuration", "host_source_sha256"):
        if not isinstance(value.get(key), str) or not value[key]:
            errors.append(f"missing identity field: {key}")
    observations = value.get("observations")
    if not isinstance(observations, list):
        errors.append("observation inventory is absent")
        observations = []
    names = [x.get("name") for x in observations if isinstance(x, dict)]
    if sorted(names) != sorted(REQUIRED_OBSERVATIONS):
        errors.append("observation inventory is incomplete or duplicated")
    for item in observations:
        if not isinstance(item, dict) or item.get("outcome") != "executed_pass" or \
                not isinstance(item.get("duration_seconds"), (int, float)) or \
                not math.isfinite(item["duration_seconds"]) or item["duration_seconds"] <= 0 or \
                not isinstance(item.get("expected"), str) or not item["expected"] or \
                not isinstance(item.get("actual"), str) or not item["actual"]:
            errors.append("an observation is skipped, failed, undated, or lacks semantics")
            break
    stages = value.get("stages")
    if not isinstance(stages, list) or not stages:
        errors.append("process stage list is absent")
        stages = []
    stage_names = [x.get("name") for x in stages if isinstance(x, dict)]
    if len(stage_names) != len(set(stage_names)):
        errors.append("process stage is duplicated")
    durations = value.get("durations_seconds", {})
    for stage in stages:
        if not isinstance(stage, dict) or stage.get("category") != "PASS" or \
                stage.get("exit_code") != stage.get("expected_exit_code") or \
                not isinstance(stage.get("pid"), int) or stage["pid"] <= 0 or \
                not isinstance(durations.get(stage.get("name")), (int, float)) or \
                durations[stage["name"]] <= 0:
            errors.append("a process stage failed, timed out, skipped, or lacks duration/PID")
            break
    children = value.get("native_processes")
    if not isinstance(children, list) or len(children) != 3:
        errors.append("native child identity inventory is incomplete")
    else:
        child_pids = [x.get("pid") for x in children if isinstance(x, dict)]
        if len(child_pids) != 3 or len(set(child_pids)) != 3:
            errors.append("native child PIDs are missing or duplicated")
        for child in children:
            if not isinstance(child, dict) or not isinstance(child.get("executable_sha256"), str) or \
                    re.fullmatch(r"[0-9a-f]{64}", child["executable_sha256"]) is None or \
                    not isinstance(child.get("bundle_sha256"), str) or \
                    re.fullmatch(r"[0-9a-f]{64}", child["bundle_sha256"]) is None or \
                    not isinstance(child.get("bundle_files"), dict) or not child["bundle_files"] or \
                    not isinstance(child.get("report"), str) or Path(child["report"]).is_absolute() or \
                    ".." in Path(child["report"]).parts:
                errors.append("native child executable/report identity is invalid")
                break
            if manifest_digest(child["bundle_files"]) != child["bundle_sha256"]:
                errors.append("native child bundle digest differs from its per-file contents")
                break
            linked_stages = [stage for stage in stages if isinstance(stage, dict) and
                stage.get("name") == child.get("name")]
            if len(linked_stages) != 1 or linked_stages[0].get("pid") != child.get("pid"):
                errors.append("native child PID does not match the observed process stage")
                break
            if artifact_root is not None:
                native_path = artifact_root / child["report"]
                try:
                    native = read_json_object(native_path)
                except (OSError, ValueError):
                    errors.append("native child report artifact is absent or malformed")
                    break
                if native.get("run_id") != run_id or native.get("pid") != child["pid"] or \
                        native.get("executable_sha256") != child["executable_sha256"]:
                    errors.append("native child report has stale run/PID/executable identity")
                    break
                if child.get("name") == "production_default_smoke":
                    if native.get("fixture_mode") != "bundle_default" or native.get("window_visible") != 1 or \
                            native.get("quiet_requested") is not True or native.get("queue_volume_status") != 0 or \
                            isinstance(native.get("queue_volume"), bool) or native.get("queue_volume") != 0 or \
                            native.get("callback_entries", 0) < 1 or native.get("synchronous_dispose_succeeded") != 1:
                        errors.append("production default-launch report does not prove visible default fixture and callback")
                        break
                elif child.get("name") == "production_override_smoke":
                    if native.get("fixture_mode") != "override" or native.get("window_visible") != 1 or \
                            native.get("quiet_requested") is not True or native.get("queue_volume_status") != 0 or \
                            isinstance(native.get("queue_volume"), bool) or native.get("queue_volume") != 0 or \
                            native.get("fixture_sha256") != EXPECTED_GUEST_SHA256 or \
                            native.get("callback_entries", 0) < 1 or native.get("synchronous_dispose_succeeded") != 1:
                        errors.append("explicit fixture override report does not prove exact visible fixture and callback")
                        break
                elif native.get("success") is not True or native.get("failures"):
                    errors.append("native self-test child report is incomplete or failed")
                    break
                elif child.get("name") == "installed_native":
                    render = native.get("render_diagnostics", {})
                    pcm = native.get("pcm_diagnostics", {})
                    if native.get("canvas_first_responder") is not True or native.get("event_count", 0) < 1 or \
                            native.get("dispatched_event_count", 0) < 1 or native.get("audio_callback") is not True or \
                            native.get("nonzero_pcm") is not True or native.get("ring_self_test") is not True or \
                            native.get("reset_count", 0) < 2 or native.get("resigned_key_count", 0) < 1 or \
                            native.get("became_key_count", 0) < 2:
                        errors.append("native responder/ring/audio/reset/focus transition observations are missing")
                        break
                    if render.get("neutral", {}).get("provider_data_pixel") != 2016 or \
                            render.get("pressed", {}).get("provider_data_pixel") != 63488 or \
                            render.get("appkit_neutral", {}).get("bitmap_available") is not True or \
                            render.get("appkit_pressed", {}).get("bitmap_available") is not True or \
                            pcm.get("guest_frames_checked", 0) < 204 or \
                            pcm.get("first_mismatch_frame") != 4294967295 or \
                            pcm.get("first_mismatch_sample") != 18446744073709551615:
                        errors.append("native raw RGB565/AppKit draw/PCM oracles are incomplete")
                        break
    for name in ("stale_metadata_control", "foreign_archive_control"):
        matches = [item for item in observations if isinstance(item, dict) and item.get("name") == name]
        if len(matches) != 1:
            errors.append(f"identity control is missing or duplicated: {name}")
    semantics = {
        "stale_metadata_control": ("Dreamblast package identity mismatch", "stale_metadata_configure", 1),
        "foreign_archive_control": ("Dreamblast runtime identity mismatch", "foreign_archive_run", 73),
        "wrong_expected_pixel_control": ("SCENE_CONTRACT: neutral framebuffer differs", "wrong_expected_pixel_run", 1),
        "wrong_expected_pcm_control": ("SCENE_CONTRACT: pressed PCM sample bytes or range differs", "wrong_expected_pcm_run", 1),
    }
    for name, (reason, stage_name, exit_code) in semantics.items():
        matching_observation = [x for x in observations if isinstance(x, dict) and x.get("name") == name]
        if len(matching_observation) == 1 and matching_observation[0].get("actual") != reason:
            errors.append(f"identity control has the wrong failure reason: {name}")
        matching_stage = [x for x in stages if isinstance(x, dict) and x.get("name") == stage_name]
        if len(matching_stage) != 1 or matching_stage[0].get("category") != "PASS" or \
                matching_stage[0].get("exit_code") != exit_code or matching_stage[0].get("expected_exit_code") != exit_code:
            errors.append(f"identity control process result is wrong: {stage_name}")
    for stage_name in ("foreign_archive_configure", "foreign_archive_build",
                       "wrong_expected_pixel_configure", "wrong_expected_pixel_build",
                       "wrong_expected_pcm_configure", "wrong_expected_pcm_build"):
        matching_stage = [x for x in stages if isinstance(x, dict) and x.get("name") == stage_name]
        if len(matching_stage) != 1 or matching_stage[0].get("category") != "PASS" or \
                matching_stage[0].get("exit_code") != 0 or matching_stage[0].get("expected_exit_code") != 0:
            errors.append(f"foreign archive did not successfully configure and link: {stage_name}")
    fifo_controls = [x for x in observations if isinstance(x, dict) and x.get("name") == "nonregular_fixture_control"]
    if len(fifo_controls) != 1 or fifo_controls[0].get("actual") != "host and consumer rejected FIFO":
        errors.append("nonregular fixture refusal is absent or has the wrong reason")
    for name in ("nonregular_host_fixture", "nonregular_consumer_fixture"):
        matches = [x for x in stages if isinstance(x, dict) and x.get("name") == name]
        if len(matches) != 1 or matches[0].get("category") != "PASS" or \
                matches[0].get("exit_code") != 1 or matches[0].get("expected_exit_code") != 1:
            errors.append("nonregular fixture refusal did not execute without a timeout")
    invalid_fixture = [x for x in observations if isinstance(x, dict) and x.get("name") == "invalid_fixture_override_control"]
    if len(invalid_fixture) != 1 or invalid_fixture[0].get("actual") != \
            "INITIALIZATION: The selected guest fixture failed its bounded identity check":
        errors.append("invalid fixture override did not fail at the bounded guest identity check")
    override_observation = [x for x in observations if isinstance(x, dict) and x.get("name") == "explicit_fixture_override"]
    if len(override_observation) != 1 or override_observation[0].get("actual") != \
            "override / " + EXPECTED_GUEST_SHA256:
        errors.append("explicit fixture override did not use the admitted exact guest")
    invalid_fixture_stage = [x for x in stages if isinstance(x, dict) and x.get("name") == "invalid_fixture_override"]
    if len(invalid_fixture_stage) != 1 or invalid_fixture_stage[0].get("category") != "PASS" or \
            invalid_fixture_stage[0].get("exit_code") != 1 or invalid_fixture_stage[0].get("expected_exit_code") != 1:
        errors.append("invalid fixture override process result is wrong")
    if not isinstance(value.get("focus_availability"), dict):
        errors.append("focus/key availability observation is absent")
    return errors


def atomic_json(path: Path, value: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    os.replace(temporary, path)


def observation(name: str, passed: bool, expected: str, actual: str, duration: float = 0.0) -> None:
    RUN["observations"].append({"name": name, "outcome": "executed_pass" if passed else "executed_fail",
        "duration_seconds": round(duration, 3), "expected": expected, "actual": actual})
    if not passed:
        raise CheckFailure("NATIVE_ORACLE", name, f"expected {expected}; got {actual}")


def package_configure(name: str, source: Path, build: Path, prefix: Path, expected_id: str,
                      compiler: str, fixture: Path, replacements: tuple[tuple[str, str], ...],
                      expected_returncode: int = 0, config: str = "Release",
                      extra_c_flags: str | None = None) -> subprocess.CompletedProcess[str]:
    command = ["cmake", "-S", str(source), "-B", str(build),
        "-DDreamblast_EXPECTED_PREFIX=" + str(prefix),
        "-DDreamblast_EXPECTED_BUILD_ID=" + expected_id,
        "-DDreamblast_GUEST_FILE=" + str(fixture),
        "-DDreamblast_DIR=" + str(prefix / "lib/cmake/Dreamblast"),
        "-DCMAKE_C_COMPILER=" + compiler, "-DCMAKE_BUILD_TYPE=" + config,
        "-DCMAKE_FIND_PACKAGE_NO_PACKAGE_REGISTRY=ON", "-DCMAKE_FIND_PACKAGE_NO_SYSTEM_PACKAGE_REGISTRY=ON",
        "-DCMAKE_FIND_USE_PACKAGE_ROOT_PATH=OFF", "-DCMAKE_FIND_USE_CMAKE_ENVIRONMENT_PATH=OFF",
        "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF", "-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF"]
    if extra_c_flags:
        command.append("-DCMAKE_C_FLAGS=" + extra_c_flags)
    return run_command(name, command, ROOT, 25.0, "PACKAGE_CONFIGURE", replacements,
        expected_returncode=expected_returncode)


def build_and_run_consumer(name: str, source: Path, build: Path, prefix: Path, expected_id: str,
                           compiler: str, fixture: Path, replacements: tuple[tuple[str, str], ...],
                           config: str = "Release", output_dir: Path | None = None) -> dict | None:
    package_configure(name + "_configure", source, build, prefix, expected_id, compiler, fixture,
        replacements, config=config)
    run_command(name + "_build", ["cmake", "--build", str(build), "--config", config],
        ROOT, 25.0, "PACKAGE_BUILD", replacements)
    executable = build / "dreamblast-scene-contract"
    command = [str(executable), str(fixture)]
    if output_dir is not None:
        output_dir.mkdir(parents=True, exist_ok=False)
        command.append(str(output_dir))
    result = run_command(name + "_run", command, ROOT, 12.0,
        "PACKAGE_RUNTIME", replacements)
    if "PASS: independent scene consumer" not in result.stdout:
        raise CheckFailure("PACKAGE_ORACLE", name, "consumer exited zero without its exact PASS marker")
    observation(name, True, "neutral/pressed/PCM/copy/reset public API oracle", result.stdout.strip(),
        RUN["durations_seconds"][name + "_run"])
    return {"executable": executable, "pid": RUN["stages"][-1]["pid"]} if output_dir is not None else None


def run_native_bundle(name: str, executable: Path, arguments: list[str], native_report: Path,
                      run_id: str, expected_fixture_mode: str | None, replacements,
                      bundle: Path | None = None, launch_services: bool = False,
                      expected_failure: str | None = None, retain_as_positive: bool = True) -> dict:
    native_report.unlink(missing_ok=True)
    before_executable = sha256(executable)
    before_bundle_files = tree_files_manifest(bundle) if bundle is not None else {"<executable>": before_executable}
    before_bundle = manifest_digest(before_bundle_files)
    if launch_services:
        if bundle is None:
            raise CheckFailure("NATIVE_LAUNCH", name, "LaunchServices requires an app bundle")
        run_launch_services(name, bundle, executable, arguments, native_report, run_id,
            12.0, replacements)
    else:
        command = [str(executable), *arguments]
        run_command(name, command, ROOT, 12.0, "NATIVE_RUNTIME", replacements)
    stage = next(x for x in reversed(RUN["stages"]) if x["name"] == name)
    if not native_report.is_file():
        raise CheckFailure("NATIVE_REPORT", name, "native child exited without a fresh report")
    try:
        native = read_json_object(native_report)
    except (OSError, ValueError) as error:
        raise CheckFailure("NATIVE_REPORT", name, f"invalid native report: {error}") from error
    if native.get("run_id") != run_id or native.get("pid") != stage["pid"]:
        raise CheckFailure("NATIVE_IDENTITY", name, "native report run ID/PID does not match launched child")
    if native.get("executable_sha256") != before_executable:
        raise CheckFailure("NATIVE_IDENTITY", name, "native-reported executable digest differs from launched binary")
    after_executable = sha256(executable)
    after_bundle_files = tree_files_manifest(bundle) if bundle is not None else {"<executable>": after_executable}
    after_bundle = manifest_digest(after_bundle_files)
    if before_executable != after_executable or before_bundle_files != after_bundle_files:
        raise CheckFailure("ARTIFACT_DRIFT", name, "executed native app changed during run")
    if expected_fixture_mode is not None and native.get("fixture_mode") != expected_fixture_mode:
        raise CheckFailure("NATIVE_FIXTURE", name, "production launch did not use bundled default fixture")
    if expected_failure is None:
        if native.get("success") is False or native.get("failures"):
            raise CheckFailure("NATIVE_ORACLE", name, json.dumps(native.get("failures", [])))
    elif native.get("success") is not False or native.get("failures") != [expected_failure] or \
            native.get("exit_code") != 1 or native.get("test_mode") != arguments[-1]:
        raise CheckFailure("NATIVE_NEGATIVE_ORACLE", name,
            "expected one exact semantic failure and child exit 1; actual=" + json.dumps({
                "success": native.get("success"), "failures": native.get("failures"),
                "exit_code": native.get("exit_code"), "test_mode": native.get("test_mode")}))
    if retain_as_positive:
        RUN.setdefault("native_processes", []).append({"name": name, "pid": stage["pid"],
            "executable_sha256": before_executable, "bundle_sha256": before_bundle,
            "bundle_files": before_bundle_files,
            "report": native_report.relative_to(ROOT).as_posix()})
    if bundle is not None:
        RUN["app_bundle_sha256_before"] = before_bundle
        RUN["app_bundle_sha256_after"] = after_bundle
        RUN["app_bundle_files_before"] = before_bundle_files
        RUN["app_bundle_files_after"] = after_bundle_files
        RUN["app_bundle_file_hashes"] = after_bundle_files
        RUN["app_bundle_sha256"] = after_bundle
    return native


def collect_scene_replay(outputs_dir: Path, consumer: dict) -> dict:
    metadata_path = outputs_dir / "replay.json"
    try:
        metadata = read_json_object(metadata_path)
    except (OSError, ValueError) as error:
        raise CheckFailure("SCENE_REPLAY", "replay_metadata", f"bounded replay metadata unavailable: {error}") from error
    if metadata.get("schema") != 1 or metadata.get("api_revision") != API_REVISION or \
            metadata.get("profile") != "dreamcast-direct-load-scene" or \
            metadata.get("consumer_pid") != consumer["pid"]:
        raise CheckFailure("SCENE_REPLAY", "replay_metadata", "consumer replay identity/schema differs")
    expected_runs = [(1597, 1597, 1597), (1101, 1101, 2698)]
    runs = metadata.get("runs")
    if not isinstance(runs, list) or len(runs) != len(expected_runs) or any(
            tuple(row.get(key) for key in ("requested_retired", "completed_retired", "cumulative_retired")) != expected
            for row, expected in zip(runs, expected_runs)):
        raise CheckFailure("SCENE_REPLAY", "replay_metadata", "literal requested/completed work differs")
    output_sizes = {"neutral.rgb565le": 153600, "pressed.rgb565le": 153600,
        "silent.pcm16le": 16, "pressed.pcm16le": 816}
    outputs = []
    for name, size in output_sizes.items():
        try:
            raw = _read_bounded_regular(outputs_dir / name, size)
        except (OSError, ValueError) as error:
            raise CheckFailure("SCENE_REPLAY", "replay_output", f"missing/nonregular {name}: {error}") from error
        if len(raw) != size:
            raise CheckFailure("SCENE_REPLAY", "replay_output", f"wrong byte count for {name}")
        outputs.append({"name": name, "path": "replay-outputs/" + name,
            "bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()})
    snapshots = metadata.get("snapshots")
    if not isinstance(snapshots, list) or len(snapshots) != 2:
        raise CheckFailure("SCENE_REPLAY", "replay_metadata", "snapshot inventory differs")
    for snapshot in snapshots:
        if not isinstance(snapshot, dict) or any(type(snapshot.get(key)) is not int for key in
                ("width", "height", "stride_bytes", "bytes", "retired")) or \
                (snapshot.get("width"), snapshot.get("height"), snapshot.get("stride_bytes"),
                    snapshot.get("bytes"), snapshot.get("format")) != (320, 240, 640, 153600, "rgb565le"):
            raise CheckFailure("SCENE_REPLAY", "replay_metadata", "snapshot geometry/format differs")
        found = next(row for row in outputs if row["name"] == snapshot["name"] + ".rgb565le")
        snapshot["sha256"] = found["sha256"]
    audio = metadata.get("audio")
    expected_audio = [("silent", 4, 16, 0, 4), ("pressed", 204, 816, 4, 208)]
    if not isinstance(audio, list) or len(audio) != 2 or any(
            tuple(row.get(key) for key in ("name", "frames", "bytes", "start_sample", "end_sample")) != expected
            for row, expected in zip(audio, expected_audio)):
        raise CheckFailure("SCENE_REPLAY", "replay_metadata", "sample frame/byte/range observations differ")
    for row in audio:
        found = next(output for output in outputs if output["name"] == row["name"] + ".pcm16le")
        row["sha256"] = found["sha256"]
    executable = consumer["executable"]
    return {"api_revision": API_REVISION, "profile": metadata["profile"], "consumer_pid": consumer["pid"],
        "consumer_executable_sha256": sha256(executable), "consumer_executable": str(executable.relative_to(ROOT)),
        "runs": runs, "outputs": outputs, "snapshots": snapshots, "audio": audio,
        "metadata_path": "replay-outputs/replay.json", "metadata_sha256": sha256(metadata_path)}


def prepare_package_and_run() -> tuple[subprocess.CompletedProcess[str], Path]:
    """Exercise install, exact negative controls, relocation and owned native children."""
    global BUILD_DIR
    base = BUILD_DIR / "host-check"
    run_id = uuid.uuid4().hex
    run_dir = base / "runs" / run_id
    prefix = run_dir / "prefix"
    relocated = run_dir / "relocated-prefix"
    consumer_source = run_dir / "consumer-source"
    guest = run_dir / "interactive.bin"
    report = run_dir / "report.json"
    scene_record_path = run_dir / "scene-qualification.json"
    scene_record_path.unlink(missing_ok=True)
    run_dir.mkdir(parents=True, exist_ok=False)
    source_files_before = source_files_manifest()
    host_files_before = tree_files_manifest(ROOT / "tools/macos")
    RUN.update({"run_id": run_id, "stage": STAGE, "durations_seconds": {}, "stages": [],
        "observations": [], "report": f"host-check/runs/{run_id}/report.json",
        "started_unix_ns": time.time_ns(), "source_before": manifest_digest(source_files_before),
        "source_files_before": source_files_before,
        "host_source_sha256_before": manifest_digest(host_files_before),
        "host_source_files_before": host_files_before,
        "native_processes": [], "success": False,
        "scene_record": scene_record_path.relative_to(ROOT).as_posix()})
    replacements = ((str(ROOT.resolve()), "<project>"), (str(run_dir.resolve()), "<run>"),
        (str(BUILD_DIR.resolve()), "<build>"))
    if STAGE == "all":
        RUN["canonical_check"] = run_canonical_check()
    expected_id, archive, config = configure_core_if_needed(BUILD_DIR, CONFIG)
    compiler = resolve_executable(read_cache(BUILD_DIR / "CMakeCache.txt").get("CMAKE_C_COMPILER", "clang"))
    RUN["core_build_id"] = expected_id
    RUN["api_revision"] = API_REVISION
    RUN["core_source_files"] = {relative: sha256(ROOT / relative) for relative in CORE_INPUTS}
    RUN["core_source_sha256_before"] = manifest_digest(RUN["core_source_files"])
    RUN["core_archive_sha256"] = sha256(archive)
    RUN["core_archive_sha256_before"] = RUN["core_archive_sha256"]
    RUN["compiler"] = Path(compiler).name
    RUN["configuration"] = config
    version = run_command("cmake_version", ["cmake", "--version"], ROOT, 5.0, "TOOLCHAIN", replacements)
    compiler_version = run_command("compiler_version", [compiler, "--version"], ROOT, 5.0, "TOOLCHAIN", replacements)
    RUN["cmake_version"] = version.stdout.splitlines()[0] if version.stdout else "unknown"
    RUN["compiler_version"] = compiler_version.stdout.splitlines()[0] if compiler_version.stdout else "unknown"
    fixture_test = BUILD_DIR / "db-interactive-devices"
    run_command("fixture_admission", [sys.executable, "-I", str(ROOT / "tests/test_interactive_fixture.py"),
        str(fixture_test)], ROOT, 25.0, "FIXTURE_ADMISSION", replacements)
    run_command("fixture_encode", [sys.executable, "-I", str(ROOT / "tools/encode_interactive_fixture.py"),
        "--source", "tests/test_interactive_devices.c", "--case", "case_interactive_guest_words",
        "--output", str(guest)], ROOT, 25.0, "FIXTURE_ENCODE", replacements)
    if not guest.is_file() or guest.stat().st_size != EXPECTED_GUEST_SIZE or sha256(guest) != EXPECTED_GUEST_SHA256:
        raise CheckFailure("FIXTURE_IDENTITY", "fixture_identity", "admitted guest size/digest mismatch")
    RUN["guest_sha256_before"] = sha256(guest)
    RUN["fixture"] = {"label": "interactive.bin", "size": EXPECTED_GUEST_SIZE,
        "sha256": EXPECTED_GUEST_SHA256, "rights": "local_use_only",
        "source_sha256": sha256(ROOT / "tests/test_interactive_devices.c"),
        "encoder_sha256": sha256(ROOT / "tools/encode_interactive_fixture.py"),
        "manifest_sha256": sha256(ROOT / "tests/fixtures/sh4/interactive.json")}
    run_command("install_core", ["cmake", "--install", str(BUILD_DIR), "--config", config,
        "--prefix", str(prefix)], ROOT, 25.0, "CORE_INSTALL", replacements)
    installed_archive = next(prefix.rglob("libdreamblast_core.a"))
    RUN["installed_archive_sha256_before"] = sha256(installed_archive)
    RUN["installed_package_files_before"] = tree_files_manifest(prefix)
    shutil.copytree(ROOT / "tests/host-consumer", consumer_source)
    stale = run_dir / "stale-prefix"
    shutil.copytree(prefix, stale)
    config_file = stale / "lib/cmake/Dreamblast/DreamblastConfig.cmake"
    old_config = config_file.read_text(encoding="utf-8")
    stale_id = expected_id[:-1] + ("0" if expected_id[-1] != "0" else "1")
    config_file.write_text(old_config.replace(expected_id, stale_id), encoding="utf-8")
    stale_build = run_dir / "stale-build"
    stale_result = package_configure("stale_metadata_configure", consumer_source, stale_build,
        stale, expected_id, compiler, guest, replacements, expected_returncode=1, config=config)
    if stale_result.stdout.count("Dreamblast package identity mismatch") + stale_result.stderr.count("Dreamblast package identity mismatch") != 1:
        raise CheckFailure("IDENTITY_CONTROL", "stale_metadata_configure", "wrong configure failure reason")
    if any(token in (stale_result.stdout + stale_result.stderr).lower() for token in (
        "could not find a package configuration file", "missing header")):
        raise CheckFailure("IDENTITY_CONTROL", "stale_metadata_configure", "stale control failed before identity check")
    observation("stale_metadata_control", True, "specific package identity configure rejection",
        "Dreamblast package identity mismatch", RUN["durations_seconds"]["stale_metadata_configure"])
    foreign = run_dir / "foreign-prefix"
    shutil.copytree(prefix, foreign)
    foreign_archives = list(foreign.rglob("libdreamblast_core.a"))
    if len(foreign_archives) != 1:
        raise CheckFailure("IDENTITY_CONTROL", "foreign_archive", "installed archive count differs")
    foreign_archive = foreign_archives[0]
    archive_bytes = foreign_archive.read_bytes()
    id_bytes = expected_id.encode("ascii")
    foreign_id = stale_id.encode("ascii")
    replacements_count = archive_bytes.count(id_bytes)
    if replacements_count == 0:
        raise CheckFailure("IDENTITY_CONTROL", "foreign_archive", "runtime identity string was not embedded")
    foreign_archive.write_bytes(archive_bytes.replace(id_bytes, foreign_id))
    if sha256(foreign_archive) == RUN["core_archive_sha256"]:
        raise CheckFailure("IDENTITY_CONTROL", "foreign_archive", "foreign archive digest did not change")
    foreign_build = run_dir / "foreign-build"
    package_configure("foreign_archive_configure", consumer_source, foreign_build, foreign,
        expected_id, compiler, guest, replacements, config=config)
    run_command("foreign_archive_build", ["cmake", "--build", str(foreign_build), "--config", config],
        ROOT, 25.0, "IDENTITY_CONTROL", replacements)
    foreign_run = run_command("foreign_archive_run", [str(foreign_build / "dreamblast-scene-contract"), str(guest)],
        ROOT, 12.0, "IDENTITY_CONTROL", replacements, expected_returncode=73)
    if foreign_run.stderr != "Dreamblast runtime identity mismatch\n" or "PASS:" in foreign_run.stdout:
        raise CheckFailure("IDENTITY_CONTROL", "foreign_archive_run", "wrong runtime identity failure reason")
    observation("foreign_archive_control", True, "linked runtime mismatch, exit 73, exact stderr/no PASS",
        "Dreamblast runtime identity mismatch", RUN["durations_seconds"]["foreign_archive_run"])

    installed_consumer_build = run_dir / "consumer-installed-build"
    replay_outputs = run_dir / "replay-outputs"
    consumer_identity = build_and_run_consumer("installed_scene_consumer", consumer_source, installed_consumer_build,
        prefix, expected_id, compiler, guest, replacements, config, output_dir=replay_outputs)
    RUN["replay"] = collect_scene_replay(replay_outputs, consumer_identity)
    for control, define, diagnostic in (
        ("wrong_expected_pixel", "DB_CONTRACT_WRONG_EXPECTED_PIXEL", "SCENE_CONTRACT: neutral framebuffer differs"),
        ("wrong_expected_pcm", "DB_CONTRACT_WRONG_EXPECTED_PCM", "SCENE_CONTRACT: pressed PCM sample bytes or range differs"),
    ):
        control_build = run_dir / (control + "-build")
        package_configure(control + "_configure", consumer_source, control_build, prefix, expected_id,
            compiler, guest, replacements, config=config, extra_c_flags="-D" + define)
        run_command(control + "_build", ["cmake", "--build", str(control_build), "--config", config],
            ROOT, 25.0, "CONTROL_BUILD", replacements)
        control_run = run_command(control + "_run", [str(control_build / "dreamblast-scene-contract"), str(guest)],
            ROOT, 12.0, "CONTROL_ORACLE", replacements, expected_returncode=1)
        if control_run.stderr != diagnostic + "\n" or "PASS:" in control_run.stdout:
            raise CheckFailure("CONTROL_ORACLE", control + "_run", "wrong expected value missed its named semantic oracle")
        observation(control + "_control", True, "intentionally wrong independent expected value fails at its named oracle",
            diagnostic, RUN["durations_seconds"][control + "_run"])
    host_source_installed = run_dir / "host-source-installed"
    shutil.copytree(ROOT / "tools/macos", host_source_installed)
    shutil.copyfile(guest, host_source_installed / "interactive.bin")
    installed_host_build = run_dir / "host-installed-build"
    package_configure("installed_host_configure", host_source_installed, installed_host_build,
        prefix, expected_id, compiler, host_source_installed / "interactive.bin", replacements, config=config)
    run_command("installed_host_build", ["cmake", "--build", str(installed_host_build), "--config", config],
        ROOT, 25.0, "HOST_BUILD", replacements)
    installed_bundle_root = installed_host_build / "dreamblast-host-selftest.app"
    installed_bundle = installed_bundle_root / "Contents/MacOS/dreamblast-host-selftest"
    installed_native_report = run_dir / "installed-native-result.json"
    installed_native = run_native_bundle("installed_native", installed_bundle,
        [str(host_source_installed / "interactive.bin"), str(installed_native_report), "host", run_id],
        installed_native_report, run_id, None, replacements, bundle=installed_bundle_root,
        launch_services=True)
    if installed_native.get("canvas_first_responder") is not True or installed_native.get("audio_callback") is not True:
        raise CheckFailure("NATIVE_ORACLE", "installed_native", "installed host responder/callback evidence absent")
    native_duration = RUN["durations_seconds"]["installed_native"]
    observation("appkit_event_queue", True, "ordinary queued AppKit event reaches first responder",
        f"events={installed_native.get('event_count')}, dispatched={installed_native.get('dispatched_event_count')}", native_duration)
    observation("production_draw", True, "production drawRect plus compatible AppKit bitmap cache",
        "neutral/pressed view cache evidence passed", native_duration)
    observation("guest_rgb565", True, "independent raw/provider and scene pixel oracles",
        "neutral green, pressed red", native_duration)
    if installed_native.get("ring_self_test") is not True:
        raise CheckFailure("NATIVE_ORACLE", "installed_native", "SPSC ring contract was not reported")
    observation("spsc_ring", True, "bounded SPSC copy/wrap/drop/underrun semantics",
        "ring self-test passed", native_duration)
    observation("audio_queue_callback", True, "actual system Audio Queue callback", "callback entered and exited", native_duration)
    observation("guest_pcm_consumption", True, "literal loop PCM consumed by real callback",
        "±2048 periodic samples matched", native_duration)
    if installed_native.get("reset_count", 0) < 2:
        raise CheckFailure("NATIVE_ORACLE", "installed_native", "reset postconditions were not exercised")
    observation("reset_postconditions", True, "reset clears frame/audio state and restores neutral guest state",
        f"R and Reset button completed; resets={installed_native.get('reset_count')}", native_duration)
    observation("synchronous_close", True, "callback lifetime balanced at synchronous queue disposal",
        "native close passed", native_duration)

    RUN["scene_negative_controls"] = []
    RUN["scene_negative_observations"] = []
    negative_modes = (
        ("input_response_control", "suppress-input", "pixel=0x07e0; guest input response absent",
            "real queued Space reaches responder but guest remains neutral"),
        ("blank_output_control", "blank-output", "pixel=0x0000; blank output",
            "valid-sized blank frame reaches the pressed pixel oracle"),
        ("missing_output_control", "missing-output", "no fresh frame at pressed checkpoint",
            "missing frame reaches the pressed output oracle"),
    )
    installed_bundle_digest = manifest_digest(tree_files_manifest(installed_bundle_root))
    installed_executable_digest = sha256(installed_bundle)
    for observation_name, mode, failure_actual, expected_text in negative_modes:
        native_name = "negative_" + observation_name.removesuffix("_control")
        negative_report = run_dir / (native_name + ".json")
        failure_reason = "GUEST_PRESSED: expected RGB565 0xf800 at work 2698; observed " + failure_actual
        negative = run_native_bundle(native_name, installed_bundle,
            [str(host_source_installed / "interactive.bin"), str(negative_report), "host", run_id, mode],
            negative_report, run_id, None, replacements, bundle=installed_bundle_root,
            launch_services=True, expected_failure=failure_reason, retain_as_positive=False)
        stage = next(item for item in RUN["stages"] if item.get("name") == native_name)
        if stage.get("category") != "PASS" or negative.get("pid") != stage.get("pid"):
            raise CheckFailure("NATIVE_NEGATIVE_ORACLE", native_name, "negative child PID/stage identity differs")
        if process_image_path(stage["pid"]) == installed_bundle.resolve():
            try:
                os.kill(stage["pid"], signal.SIGKILL)
            except ProcessLookupError:
                pass
            raise CheckFailure("NATIVE_CHILD_LEAK", native_name, "failing native child remained alive after its bounded launch")
        report_relative = negative_report.relative_to(run_dir).as_posix()
        RUN["scene_negative_controls"].append({"name": observation_name, "mode": mode,
            "native_stage": native_name, "pid": negative["pid"], "executable_sha256": installed_executable_digest,
            "bundle_sha256": installed_bundle_digest, "report_path": report_relative,
            "report_sha256": sha256(negative_report), "expected_exit_code": 1,
            "actual_exit_code": negative["exit_code"], "expected_reason": failure_reason,
            "actual_reason": negative["failures"][0]})
        RUN["scene_negative_observations"].append({"name": observation_name,
            "outcome": "executed_pass", "expected": expected_text,
            "actual": failure_reason, "duration_seconds": RUN["durations_seconds"][native_name]})

    shutil.copytree(prefix, relocated)
    RUN["relocated_package_files_before"] = tree_files_manifest(relocated)
    original_hidden = run_dir / "prefix-hidden"
    prefix.rename(original_hidden)
    try:
        metadata = "\n".join(p.read_text(encoding="utf-8", errors="ignore")
            for p in relocated.rglob("*.cmake"))
        for forbidden in (str(ROOT.resolve()), str(BUILD_DIR.resolve()), str(original_hidden.resolve())):
            if forbidden in metadata:
                raise CheckFailure("RELOCATION", "metadata_paths", "installed metadata names source/build/original prefix")
        RUN["relocated_archive_sha256"] = sha256(next(relocated.rglob("libdreamblast_core.a")))
        shutil.copyfile(guest, run_dir / "interactive-relocated.bin")
        relocated_guest = run_dir / "interactive-relocated.bin"
        relocated_consumer_build = run_dir / "consumer-relocated-build"
        build_and_run_consumer("relocated_scene_consumer", consumer_source, relocated_consumer_build,
            relocated, expected_id, compiler, relocated_guest, replacements, config)
        RUN["observations"][-1].update({"expected": "original prefix hidden; package remains usable",
            "actual": "relocated consumer configured, linked and passed"})
        host_source_relocated = run_dir / "host-source-relocated"
        shutil.copytree(ROOT / "tools/macos", host_source_relocated)
        shutil.copyfile(relocated_guest, host_source_relocated / "interactive.bin")
        relocated_host_build = run_dir / "host-relocated-build"
        package_configure("relocated_host_configure", host_source_relocated, relocated_host_build,
            relocated, expected_id, compiler, host_source_relocated / "interactive.bin", replacements, config=config)
        run_command("relocated_host_build", ["cmake", "--build", str(relocated_host_build), "--config", config],
            ROOT, 25.0, "HOST_BUILD", replacements)
        bundle_root = relocated_host_build / "dreamblast-scene-host.app"
        app_executable = bundle_root / "Contents/MacOS/dreamblast-scene-host"
        app_native_report = run_dir / "default-launch-result.json"
        smoke = run_native_bundle("production_default_smoke", app_executable,
            ["--quiet-smoke", "--smoke-ms", "1200", "--smoke-report", str(app_native_report),
             "--report-run-id", run_id], app_native_report, run_id, "bundle_default", replacements,
            bundle=bundle_root)
        if smoke.get("fixture_sha256") != EXPECTED_GUEST_SHA256 or smoke.get("api_revision") != API_REVISION or \
                smoke.get("build_id") != expected_id or smoke.get("window_visible") != 1 or \
                smoke.get("callback_entries", 0) < 1 or smoke.get("callbacks_balanced_at_dispose") != 1 or \
                smoke.get("synchronous_dispose_succeeded") != 1:
            raise CheckFailure("NATIVE_ORACLE", "production_default_smoke", "default fixture launch/runtime evidence incomplete")
        observation("default_bundle_launch", True, "default bundled fixture, visible app, real callback, balanced close",
            "bundle_default / " + smoke["fixture_sha256"], RUN["durations_seconds"]["production_default_smoke"])
        override_report = run_dir / "override-launch-result.json"
        override = run_native_bundle("production_override_smoke", app_executable,
            ["--fixture", str(guest), "--quiet-smoke", "--smoke-ms", "1200", "--smoke-report",
             str(override_report), "--report-run-id", run_id], override_report, run_id, "override", replacements,
            bundle=bundle_root)
        if override.get("fixture_sha256") != EXPECTED_GUEST_SHA256 or override.get("window_visible") != 1 or \
                override.get("callback_entries", 0) < 1 or override.get("synchronous_dispose_succeeded") != 1:
            raise CheckFailure("NATIVE_ORACLE", "production_override_smoke", "explicit fixture launch evidence incomplete")
        observation("explicit_fixture_override", True, "bounded --fixture exact identity path loads the admitted image",
            "override / " + override["fixture_sha256"], RUN["durations_seconds"]["production_override_smoke"])
        wrong_guest = run_dir / "wrong-fixture.bin"
        wrong_bytes = bytearray(guest.read_bytes())
        wrong_bytes[0] ^= 1
        wrong_guest.write_bytes(wrong_bytes)
        invalid_report = run_dir / "invalid-fixture-result.json"
        invalid_report.unlink(missing_ok=True)
        invalid = run_command("invalid_fixture_override", [str(app_executable), "--fixture", str(wrong_guest),
            "--quiet-smoke", "--smoke-ms", "500", "--smoke-report", str(invalid_report),
            "--report-run-id", run_id], ROOT, 12.0, "FIXTURE_IDENTITY", replacements,
            expected_returncode=1)
        expected_error = "INITIALIZATION: The selected guest fixture failed its bounded identity check\n"
        if invalid.stderr != expected_error or "PASS:" in invalid.stdout or invalid_report.exists():
            raise CheckFailure("FIXTURE_IDENTITY", "invalid_fixture_override", "invalid override did not fail closed without a stale report")
        observation("invalid_fixture_override_control", True, "wrong exact fixture is rejected before window/run and writes no success report",
            expected_error.rstrip("\n"), RUN["durations_seconds"]["invalid_fixture_override"])
        fifo = run_dir / "fixture.fifo"
        os.mkfifo(fifo)
        fifo_report = run_dir / "fifo-result.json"
        fifo_host = run_command("nonregular_host_fixture", [str(app_executable), "--fixture", str(fifo),
            "--quiet-smoke", "--smoke-ms", "500", "--smoke-report", str(fifo_report),
            "--report-run-id", run_id], ROOT, 2.0, "FIXTURE_IDENTITY", replacements,
            expected_returncode=1)
        fifo_consumer = run_command("nonregular_consumer_fixture", [str(relocated_consumer_build / "dreamblast-scene-contract"), str(fifo)],
            ROOT, 2.0, "FIXTURE_IDENTITY", replacements, expected_returncode=1)
        if fifo_host.stderr != expected_error or fifo_report.exists() or \
                fifo_consumer.stderr != "SCENE_CONTRACT: fixture length is not exact\n":
            raise CheckFailure("FIXTURE_IDENTITY", "nonregular_fixture", "FIFO refusal reason differs")
        observation("nonregular_fixture_control", True, "special-file fixtures refuse without a writer or timeout",
            "host and consumer rejected FIFO", RUN["durations_seconds"]["nonregular_host_fixture"] +
            RUN["durations_seconds"]["nonregular_consumer_fixture"])
        RUN["focus_availability"] = {
            "installed_selftest": {key: installed_native.get(key) for key in
                ("window_visible", "window_key", "application_active", "became_key_count", "resigned_key_count")},
            "production_default": {key: smoke.get(key) for key in
                ("window_visible", "window_key", "application_active")},
            "production_override": {key: override.get(key) for
                key in ("window_visible", "window_key", "application_active")},
        }
    finally:
        original_hidden.rename(prefix)
    source_files_after = source_files_manifest()
    RUN["source_files_after"] = source_files_after
    RUN["source_after"] = manifest_digest(source_files_after)
    if RUN["source_files_before"] != RUN["source_files_after"]:
        raise CheckFailure("ARTIFACT_DRIFT", "source_snapshot", "verification source changed during package run")
    host_files_after = tree_files_manifest(ROOT / "tools/macos")
    RUN["host_source_files_after"] = host_files_after
    RUN["host_source_sha256_after"] = manifest_digest(host_files_after)
    RUN["host_source_sha256"] = RUN["host_source_sha256_after"]
    if RUN["host_source_files_before"] != RUN["host_source_files_after"]:
        raise CheckFailure("ARTIFACT_DRIFT", "host_source_snapshot", "native host source changed during package run")
    core_files_after = {relative: sha256(ROOT / relative) for relative in CORE_INPUTS}
    RUN["core_source_files_after"] = core_files_after
    RUN["core_source_sha256_after"] = manifest_digest(core_files_after)
    if RUN["core_source_files"] != RUN["core_source_files_after"]:
        raise CheckFailure("ARTIFACT_DRIFT", "core_source_snapshot", "Core inputs changed during package run")
    RUN["core_archive_sha256_after"] = sha256(archive)
    RUN["installed_archive_sha256_after"] = sha256(installed_archive)
    RUN["relocated_archive_sha256_before"] = RUN["relocated_archive_sha256"]
    RUN["relocated_archive_sha256_after"] = sha256(next(relocated.rglob("libdreamblast_core.a")))
    RUN["installed_package_files_after"] = tree_files_manifest(prefix)
    RUN["relocated_package_files_after"] = tree_files_manifest(relocated)
    RUN["guest_sha256_after"] = sha256(guest)
    fixture_files_after = {
        "source_sha256": sha256(ROOT / "tests/test_interactive_devices.c"),
        "encoder_sha256": sha256(ROOT / "tools/encode_interactive_fixture.py"),
        "manifest_sha256": sha256(ROOT / "tests/fixtures/sh4/interactive.json"),
    }
    RUN["fixture"].update({key + "_after": value for key, value in fixture_files_after.items()})
    for key, value in fixture_files_after.items():
        if RUN["fixture"].get(key) != value:
            raise CheckFailure("ARTIFACT_DRIFT", "fixture_source_snapshot", key + " changed during run")
    if RUN["core_archive_sha256_after"] != RUN["core_archive_sha256"] or RUN["guest_sha256_after"] != EXPECTED_GUEST_SHA256:
        raise CheckFailure("ARTIFACT_DRIFT", "artifact_snapshot", "core archive or admitted guest changed during run")
    if RUN["installed_archive_sha256_before"] != RUN["installed_archive_sha256_after"] or \
            RUN["relocated_archive_sha256_before"] != RUN["relocated_archive_sha256_after"]:
        raise CheckFailure("ARTIFACT_DRIFT", "package_archive_snapshot", "installed or relocated archive changed")
    if RUN["installed_package_files_before"] != RUN["installed_package_files_after"] or \
            RUN["relocated_package_files_before"] != RUN["relocated_package_files_after"]:
        raise CheckFailure("ARTIFACT_DRIFT", "package_tree_snapshot", "installed or relocated package tree changed")
    if sorted(x["name"] for x in RUN["observations"]) != sorted(REQUIRED_OBSERVATIONS):
        raise CheckFailure("REPORT_INCOMPLETE", "observations", "observation inventory is missing or duplicated")
    RUN["run_finished_unix_ns"] = time.time_ns()
    RUN["success"] = True
    RUN["report_path"] = report.relative_to(ROOT).as_posix()
    report_errors = validate_success_report(RUN, run_id, ROOT)
    if report_errors:
        RUN["success"] = False
        raise CheckFailure("REPORT_INCOMPLETE", "evidence_validation", "; ".join(report_errors))
    if RUN.get("canonical_check") is not None:
        native_process = next((item for item in RUN["native_processes"] if item.get("name") == "installed_native"), None)
        if native_process is None:
            raise CheckFailure("SCENE_RECORD", "native_identity", "installed native process identity is absent")
        native_path = ROOT / native_process["report"]
        native_result = read_json_object(native_path)
        native_interval = native_result.get("native_interval", {})
        native_telemetry = native_result.get("telemetry", {})
        native_rss = native_result.get("peak_rss", {})
        scene_record = {
            "schema": 1, "outcome": "passed", "run_id": run_id,
            "canonical_check": RUN["canonical_check"],
            "replay": RUN["replay"],
            "native": {"pid": native_process["pid"], "launched_pid": native_result.get("pid"),
                "executable_sha256": native_process["executable_sha256"],
                "launched_executable_sha256": native_result.get("executable_sha256"),
                "started_unix_ns": native_result.get("started_unix_ns"),
                "interval_start_unix_ns": native_interval.get("start_unix_ns"),
                "monotonic_start_ns": native_interval.get("start_ns"),
                "monotonic_end_ns": native_interval.get("end_ns"),
                "monotonic_duration_ns": native_interval.get("duration_ns"),
                "clock": native_interval.get("clock"),
                "telemetry_schema": 1,
                "counter_lifetime": native_telemetry.get("counter_lifetime"),
                "counters": {"requested_retired": native_telemetry.get("requested_retired"),
                    "completed_retired": native_telemetry.get("completed_retired"),
                    "requested_sample_frames": native_telemetry.get("requested_sample_frames"),
                    "produced_sample_frames": native_telemetry.get("produced_sample_frames"),
                    "produced_sample_bytes": native_telemetry.get("produced_sample_bytes"),
                    "snapshot_requests": native_telemetry.get("snapshot_requests"),
                    "snapshot_count": native_telemetry.get("snapshot_count"),
                    "callback_entries": native_telemetry.get("callback_entries"),
                    "callback_consumed_frames": native_telemetry.get("callback_consumed_frames"),
                    "callback_zero_fill_frames": native_telemetry.get("callback_zero_fill_frames"),
                    "reset_count": native_telemetry.get("reset_count")},
                "peak_rss": native_rss,
                "report_path": native_path.relative_to(run_dir).as_posix(), "report_sha256": sha256(native_path),
                "app_bundle_sha256": native_process["bundle_sha256"],
                "app_bundle_files": native_process["bundle_files"],
                "callback_entries": native_result.get("lifecycle", {}).get("callback_entries"),
                "callback_exits": native_result.get("lifecycle", {}).get("callback_exits"),
                "callbacks_balanced_at_dispose": native_result.get("lifecycle", {}).get("callbacks_balanced_at_dispose"),
                "guest_pcm_frames_checked": native_result.get("pcm_diagnostics", {}).get("guest_frames_checked"),
                "render_diagnostics": native_result.get("render_diagnostics"),
                "pcm_diagnostics": native_result.get("pcm_diagnostics"),
                "window_capture": native_result.get("window_capture")},
            "artifacts": {"verification_sources_before": RUN["source_files_before"],
                "verification_sources_after": RUN["source_files_after"],
                "verification_source_sha256": RUN["source_before"],
                "core_source_files_before": RUN["core_source_files"],
                "core_source_files_after": RUN["core_source_files_after"],
                "core_archive_sha256_before": RUN["core_archive_sha256_before"],
                "core_archive_sha256_after": RUN["core_archive_sha256_after"],
                "guest": RUN["fixture"], "guest_binary_sha256": RUN["guest_sha256_before"],
                "installed_package_files_before": RUN["installed_package_files_before"],
                "installed_package_files_after": RUN["installed_package_files_after"],
                "relocated_package_files_before": RUN["relocated_package_files_before"],
                "relocated_package_files_after": RUN["relocated_package_files_after"],
                "host_source_files_before": RUN["host_source_files_before"],
                "host_source_files_after": RUN["host_source_files_after"],
                "app_bundle_files": native_process["bundle_files"]},
            "negative_controls": RUN.get("scene_negative_controls", []),
            "stages": RUN["stages"],
            "observations": RUN["observations"] + RUN.get("scene_negative_observations", []) + [
                {"name": name, "outcome": _window_capture_observation(
                    native_result.get("window_capture", {}).get(checkpoint))[0],
                    "expected": "independently checked own-window pixels or explicit unavailability",
                    "actual": _window_capture_observation(
                        native_result.get("window_capture", {}).get(checkpoint))[1]}
                for name, checkpoint in SCENE_CAPTURE_OBSERVATIONS.items()],
        }
        scene_errors = validate_scene_qualification(scene_record, run_id, run_dir, ROOT)
        if scene_errors:
            raise CheckFailure("SCENE_RECORD", "scene_evidence_validation", "; ".join(scene_errors))
        atomic_json(scene_record_path, scene_record)
        RUN["scene_qualification_sha256"] = sha256(scene_record_path)
    result = subprocess.CompletedProcess(["native package journey"], 0,
        "PASS: installed and relocated consumers plus native host evidence", "")
    return result, report


class HostTracerTest(unittest.TestCase):
    def test_native_event_guest_draw_audio_and_dispose(self):
        try:
            result, _ = prepare_package_and_run() if STAGE in ("package", "all") else prepare_and_run()
        except CheckFailure as failure:
            RUN["success"] = False
            RUN["failure_category"] = failure.category
            RUN["failure_stage"] = failure.stage
            self.fail(f"{failure.category} at {failure.stage}: {failure}")
        self.assertEqual(result.returncode, 0, "NATIVE_ORACLE: " + result.stdout + result.stderr)
        RUN["success"] = True


def main(argv: list[str] | None = None) -> int:
    global BUILD_DIR, STAGE, CONFIG
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", choices=("tracer", "host", "package", "all"), required=True)
    parser.add_argument("--build-dir", default="build")
    parser.add_argument("--config", choices=("Release", "Debug"), default="Release")
    options = parser.parse_args(argv)
    STAGE = options.stage
    CONFIG = options.config
    BUILD_DIR = Path(options.build_dir)
    if not BUILD_DIR.is_absolute():
        BUILD_DIR = ROOT / BUILD_DIR
    BUILD_DIR = BUILD_DIR.resolve()
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    suite = unittest.TestSuite([HostTracerTest("test_native_event_guest_draw_audio_and_dispose")])
    outcome = unittest.TextTestRunner(stream=sys.stdout, verbosity=2).run(suite)
    if RUN:
        report_path = BUILD_DIR / "host-check" / "runs" / RUN["run_id"] / "report.json"
        RUN.setdefault("success", outcome.wasSuccessful())
        RUN["selftest_duration_seconds"] = sum(RUN.get("durations_seconds", {}).values())
        RUN.setdefault("run_finished_unix_ns", time.time_ns())
        RUN.setdefault("source_after", digest_source_set())
        atomic_json(report_path, RUN)
        (BUILD_DIR / "host-check" / "latest-run.txt").write_text(RUN["run_id"] + "\n", encoding="utf-8")
        print("HOST_REPORT: " + str(report_path.relative_to(ROOT)))
    return 0 if outcome.wasSuccessful() else 1


if __name__ == "__main__":
    raise SystemExit(main())
