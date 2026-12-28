"""Focused false-green and bounded-child checks for the native host driver."""

from __future__ import annotations

import copy
import importlib.util
import json
import os
import runpy
from pathlib import Path
import signal
import sys
import subprocess
import tempfile
import time
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
VERIFICATION = runpy.run_path(str(ROOT / "tools/verification.py"))
HEADER_REVISION = VERIFICATION["header_api_revision"]()
HEADER_AT_SEVEN = (ROOT / "include/dreamblast/dreamblast.h").read_text().replace(
    "DB_API_REVISION UINT32_C(%d)" % HEADER_REVISION, "DB_API_REVISION UINT32_C(%d)" % (HEADER_REVISION + 1), 1)
SPEC = importlib.util.spec_from_file_location("dreamblast_host_check", ROOT / "tools/check_host.py")
assert SPEC is not None and SPEC.loader is not None
host_check = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = host_check
SPEC.loader.exec_module(host_check)


class HostEvidenceTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.run_id = "a" * 32
        self.report = self.valid_report()

    def tearDown(self):
        self.temp.cleanup()

    def valid_report(self):
        digest = "b" * 64
        installed_bundle_files = {"Contents/MacOS/dreamblast-host-selftest": digest}
        production_bundle_files = {"Contents/MacOS/dreamblast-scene-host": "d" * 64}
        installed_bundle_digest = host_check.manifest_digest(installed_bundle_files)
        production_bundle_digest = host_check.manifest_digest(production_bundle_files)
        source_files = {"src/dreamblast.c": "1" * 64}
        host_files = {"CMakeLists.txt": "2" * 64}
        core_files = {key: "3" * 64 for key in host_check.CORE_INPUTS}
        native_rows = [
            {"name": "installed_native", "pid": 101, "executable_sha256": digest,
             "bundle_sha256": installed_bundle_digest, "bundle_files": installed_bundle_files,
             "report": "installed-native.json"},
            {"name": "production_default_smoke", "pid": 102, "executable_sha256": "d" * 64,
             "bundle_sha256": production_bundle_digest, "bundle_files": production_bundle_files,
             "report": "default-launch.json"},
            {"name": "production_override_smoke", "pid": 103, "executable_sha256": "f" * 64,
             "bundle_sha256": production_bundle_digest, "bundle_files": production_bundle_files,
             "report": "override-launch.json"},
        ]
        (self.root / "installed-native.json").write_text(json.dumps({
            "run_id": self.run_id, "pid": 101, "executable_sha256": digest,
            "success": True, "failures": [], "canvas_first_responder": True,
            "event_count": 3, "dispatched_event_count": 3, "audio_callback": True,
            "nonzero_pcm": True, "ring_self_test": True, "reset_count": 2,
            "resigned_key_count": 1, "became_key_count": 2,
            "render_diagnostics": {"neutral": {"provider_data_pixel": 2016},
                "pressed": {"provider_data_pixel": 63488},
                "appkit_neutral": {"bitmap_available": True},
                "appkit_pressed": {"bitmap_available": True}},
            "pcm_diagnostics": {"guest_frames_checked": 204,
                "first_mismatch_frame": 4294967295, "first_mismatch_sample": 18446744073709551615}}), encoding="utf-8")
        (self.root / "default-launch.json").write_text(json.dumps({
            "run_id": self.run_id, "pid": 102, "executable_sha256": "d" * 64,
            "fixture_mode": "bundle_default", "window_visible": 1, "callback_entries": 9,
            "quiet_requested": True, "queue_volume_status": 0, "queue_volume": 0.0,
            "synchronous_dispose_succeeded": 1}), encoding="utf-8")
        (self.root / "override-launch.json").write_text(json.dumps({
            "run_id": self.run_id, "pid": 103, "executable_sha256": "f" * 64,
            "fixture_mode": "override", "fixture_sha256": host_check.EXPECTED_GUEST_SHA256,
            "quiet_requested": True, "queue_volume_status": 0, "queue_volume": 0.0,
            "window_visible": 1, "callback_entries": 9, "synchronous_dispose_succeeded": 1}), encoding="utf-8")
        stages = [
            ("stale_metadata_configure", 1, 1, 11),
            ("foreign_archive_configure", 0, 0, 12),
            ("foreign_archive_build", 0, 0, 13),
            ("foreign_archive_run", 73, 73, 14),
            ("wrong_expected_pixel_configure", 0, 0, 15),
            ("wrong_expected_pixel_build", 0, 0, 16),
            ("wrong_expected_pixel_run", 1, 1, 17),
            ("wrong_expected_pcm_configure", 0, 0, 18),
            ("wrong_expected_pcm_build", 0, 0, 19),
            ("wrong_expected_pcm_run", 1, 1, 20),
            ("installed_native", 0, 0, 101),
            ("production_default_smoke", 0, 0, 102),
            ("production_override_smoke", 0, 0, 103),
            ("invalid_fixture_override", 1, 1, 21),
            ("nonregular_host_fixture", 1, 1, 22),
            ("nonregular_consumer_fixture", 1, 1, 23),
        ]
        observations = []
        for name in host_check.REQUIRED_OBSERVATIONS:
            actual = "executed semantic assertion"
            expected = "independent host/API expectation"
            if name == "stale_metadata_control":
                actual = "Dreamblast package identity mismatch"
                expected = "specific package identity configure rejection"
            elif name == "foreign_archive_control":
                actual = "Dreamblast runtime identity mismatch"
                expected = "linked runtime mismatch, exit 73, exact stderr/no PASS"
            elif name == "wrong_expected_pixel_control":
                actual = "SCENE_CONTRACT: neutral framebuffer differs"
                expected = "independently wrong expected pixel fails at the named oracle"
            elif name == "wrong_expected_pcm_control":
                actual = "SCENE_CONTRACT: pressed PCM sample bytes or range differs"
                expected = "independently wrong expected PCM fails at the named oracle"
            elif name == "invalid_fixture_override_control":
                actual = "INITIALIZATION: The selected guest fixture failed its bounded identity check"
                expected = "wrong fixture is rejected by exact admission"
            elif name == "nonregular_fixture_control":
                actual = "host and consumer rejected FIFO"
                expected = "special files refuse without a timeout"
            elif name == "explicit_fixture_override":
                actual = "override / " + host_check.EXPECTED_GUEST_SHA256
                expected = "exact admitted fixture supplied through --fixture"
            observations.append({"name": name, "outcome": "executed_pass", "duration_seconds": 0.01,
                "expected": expected, "actual": actual})
        return {
            "success": True, "run_id": self.run_id, "started_unix_ns": 1, "run_finished_unix_ns": 2,
            "api_revision": host_check.API_REVISION, "core_build_id": "dreamblast-" + "f" * 64,
            "fixture": {"size": host_check.EXPECTED_GUEST_SIZE, "sha256": host_check.EXPECTED_GUEST_SHA256,
                        "rights": "local_use_only", "source_sha256": "7" * 64,
                        "source_sha256_after": "7" * 64, "encoder_sha256": "8" * 64,
                        "encoder_sha256_after": "8" * 64, "manifest_sha256": "9" * 64,
                        "manifest_sha256_after": "9" * 64},
            "source_before": host_check.manifest_digest(source_files),
            "source_after": host_check.manifest_digest(source_files),
            "source_files_before": source_files, "source_files_after": source_files,
            "host_source_sha256_before": host_check.manifest_digest(host_files),
            "host_source_sha256_after": host_check.manifest_digest(host_files),
            "host_source_sha256": host_check.manifest_digest(host_files),
            "host_source_files_before": host_files, "host_source_files_after": host_files,
            "core_source_files": core_files, "core_source_files_after": core_files,
            "core_source_sha256_before": host_check.manifest_digest(core_files),
            "core_source_sha256_after": host_check.manifest_digest(core_files),
            "core_archive_sha256": "3" * 64, "core_archive_sha256_before": "3" * 64,
            "core_archive_sha256_after": "3" * 64,
            "installed_archive_sha256_before": "4" * 64, "installed_archive_sha256_after": "4" * 64,
            "relocated_archive_sha256_before": "5" * 64, "relocated_archive_sha256_after": "5" * 64,
            "app_bundle_sha256_before": production_bundle_digest,
            "app_bundle_sha256_after": production_bundle_digest,
            "app_bundle_files_before": production_bundle_files,
            "app_bundle_files_after": production_bundle_files,
            "app_bundle_file_hashes": production_bundle_files,
            "guest_sha256_before": host_check.EXPECTED_GUEST_SHA256,
            "guest_sha256_after": host_check.EXPECTED_GUEST_SHA256,
            "compiler_version": "Apple clang test", "cmake_version": "cmake version test",
            "configuration": "Release", "focus_availability": {},
            "observations": observations,
            "stages": [{"name": name, "category": "PASS", "exit_code": code,
                        "expected_exit_code": expected, "pid": pid} for name, code, expected, pid in stages],
            "durations_seconds": {name: 0.01 for name, *_ in stages},
            "native_processes": native_rows,
        }

    def errors(self, report=None, run_id=None):
        return host_check.validate_success_report(report or self.report, run_id or self.run_id, self.root)

    def test_complete_fresh_report_passes(self):
        self.assertEqual(self.errors(), [])

    def test_fresh_report_follows_the_header_revision(self):
        self.assertEqual(host_check.API_REVISION, HEADER_REVISION)
        seven = copy.deepcopy(self.report)
        seven["api_revision"] = HEADER_REVISION + 1
        with mock.patch.object(host_check, "API_REVISION", VERIFICATION["header_api_revision"](HEADER_AT_SEVEN)):
            self.assertEqual(self.errors(seven), [])
            self.assertTrue(any("API/build identity" in item for item in self.errors(self.report)))

    def test_missing_duplicate_and_skipped_observations_fail(self):
        missing = copy.deepcopy(self.report)
        missing["observations"].pop()
        self.assertTrue(any("incomplete" in item for item in self.errors(missing)))
        duplicate = copy.deepcopy(self.report)
        duplicate["observations"].append(copy.deepcopy(duplicate["observations"][0]))
        self.assertTrue(any("duplicated" in item or "incomplete" in item for item in self.errors(duplicate)))
        skipped = copy.deepcopy(self.report)
        skipped["observations"][0]["outcome"] = "unavailable"
        self.assertTrue(any("skipped" in item for item in self.errors(skipped)))

    def test_stale_run_identity_and_artifact_drift_fail(self):
        self.assertTrue(any("run ID" in item for item in self.errors(run_id="c" * 32)))
        wrong_run = copy.deepcopy(self.report)
        wrong_run["run_id"] = "c" * 32
        self.assertTrue(any("run ID" in item for item in self.errors(wrong_run)))
        drift = copy.deepcopy(self.report)
        drift["source_after"] = "9" * 64
        self.assertTrue(any("drift" in item for item in self.errors(drift)))
        app_drift = copy.deepcopy(self.report)
        app_drift["app_bundle_files_after"]["Contents/MacOS/dreamblast-scene-host"] = "9" * 64
        self.assertTrue(any("per-file source/artifact manifest" in item or "app bundle content digest" in item
            for item in self.errors(app_drift)))

    def test_wrong_identity_reason_or_control_exit_fails(self):
        wrong_reason = copy.deepcopy(self.report)
        next(x for x in wrong_reason["observations"] if x["name"] == "foreign_archive_control")["actual"] = "link failed"
        self.assertTrue(any("wrong failure reason" in item for item in self.errors(wrong_reason)))
        wrong_exit = copy.deepcopy(self.report)
        next(x for x in wrong_exit["stages"] if x["name"] == "foreign_archive_build")["exit_code"] = 1
        self.assertTrue(any("did not successfully configure and link" in item for item in self.errors(wrong_exit)))
        wrong_pixel = copy.deepcopy(self.report)
        next(x for x in wrong_pixel["observations"] if x["name"] == "wrong_expected_pixel_control")["actual"] = "compile failed"
        self.assertTrue(any("wrong failure reason" in item for item in self.errors(wrong_pixel)))

    def test_native_report_missing_or_wrong_pid_and_digest_fail(self):
        (self.root / "default-launch.json").unlink()
        self.assertTrue(any("artifact is absent" in item for item in self.errors()))
        self.valid_report()
        changed = json.loads((self.root / "installed-native.json").read_text(encoding="utf-8"))
        changed["pid"] = 999
        (self.root / "installed-native.json").write_text(json.dumps(changed), encoding="utf-8")
        self.assertTrue(any("stale run/PID/executable" in item for item in self.errors()))

    def test_native_host_requires_real_focus_transitions_and_both_resets(self):
        for key, value in (("resigned_key_count", 0), ("became_key_count", 1), ("reset_count", 1)):
            with self.subTest(key=key):
                (self.root / "installed-native.json").write_text(json.dumps({
                    "run_id": self.run_id, "pid": 101, "executable_sha256": "b" * 64,
                    "success": True, "failures": [], "canvas_first_responder": True,
                    "event_count": 3, "dispatched_event_count": 3, "audio_callback": True,
                    "nonzero_pcm": True, "ring_self_test": True, "reset_count": 2,
                    "resigned_key_count": 1, "became_key_count": 2,
                    "render_diagnostics": {"neutral": {"provider_data_pixel": 2016},
                        "pressed": {"provider_data_pixel": 63488},
                        "appkit_neutral": {"bitmap_available": True},
                        "appkit_pressed": {"bitmap_available": True}},
                    "pcm_diagnostics": {"guest_frames_checked": 204,
                        "first_mismatch_frame": 4294967295, "first_mismatch_sample": 18446744073709551615},
                    key: value
                }), encoding="utf-8")
                self.assertTrue(any("focus transition observations" in item for item in self.errors()))

    def test_bounded_child_output_and_deadline_fail_closed(self):
        host_check.RUN = {"durations_seconds": {}, "stages": []}
        with self.assertRaises(host_check.CheckFailure) as overflow:
            host_check.run_command("overflow", [sys.executable, "-c", "import os; os.write(1, b'x' * 8192)"],
                self.root, 2.0, "CONTROL", output_limit=1024)
        self.assertEqual(overflow.exception.category, "OUTPUT_LIMIT")
        self.assertEqual(host_check.RUN["stages"][-1]["category"], "OUTPUT_LIMIT")
        with self.assertRaises(host_check.CheckFailure) as timeout:
            host_check.run_command("timeout", [sys.executable, "-c", "import time; time.sleep(2)"],
                self.root, 0.1, "CONTROL", output_limit=1024)
        self.assertEqual(timeout.exception.category, "TIMEOUT")
        self.assertEqual(host_check.RUN["stages"][-1]["category"], "TIMEOUT")
        timed_out_pid = host_check.RUN["stages"][-1]["pid"]
        with self.assertRaises(ProcessLookupError):
            os.kill(timed_out_pid, 0)

    def test_timeout_kills_only_the_owned_process_group_descendants(self):
        host_check.RUN = {"durations_seconds": {}, "stages": []}
        child_info = self.root / "child-process.json"
        script = (
            "import json, pathlib, subprocess, sys, time; "
            "child=subprocess.Popen([sys.executable,'-c','import time; time.sleep(30)']); "
            "pathlib.Path(sys.argv[1]).write_text(json.dumps({'pid':child.pid,'pgrp':__import__('os').getpgrp()})); "
            "time.sleep(30)"
        )
        with self.assertRaises(host_check.CheckFailure) as timeout:
            host_check.run_command("owned_group_timeout", [sys.executable, "-I", "-c", script,
                str(child_info)], self.root, 0.2, "CONTROL")
        self.assertEqual(timeout.exception.category, "TIMEOUT")
        child = json.loads(child_info.read_text(encoding="utf-8"))
        process_group = host_check.RUN["stages"][-1]["pid"]
        self.assertEqual(child["pgrp"], process_group)
        child_pid = child["pid"]
        try:
            for _ in range(20):
                status = host_check.process_image_path(child_pid)
                if status is None:
                    break
                time.sleep(0.05)
            self.assertIsNone(status, "timed-out child remained runnable")
        finally:
            try:
                os.kill(child_pid, signal.SIGKILL)
            except ProcessLookupError:
                pass

    def test_native_json_rejects_oversize_ambiguous_and_non_object_documents(self):
        path = self.root / "native.json"
        for payload in (b'{"ok":true,"ok":false}', b'{"x":{"id":1,"id":2}}',
                        b'{"x":NaN}', b'{"x":1e999}', b'[]', b'null', b'\xff'):
            with self.subTest(payload=payload):
                path.write_bytes(payload)
                with self.assertRaises(ValueError):
                    host_check.read_json_object(path)
        path.write_bytes(b' ' * (host_check.NATIVE_JSON_MAX + 1))
        with self.assertRaises(ValueError):
            host_check.read_json_object(path)
        path.write_bytes(b'{"ok":true}')
        self.assertEqual(host_check.read_json_object(path), {"ok": True})

    def test_native_json_refuses_a_fifo_without_waiting_for_a_writer(self):
        path = self.root / "native.fifo"
        os.mkfifo(path)
        code = ("import importlib.util, pathlib, sys; "
                "s=importlib.util.spec_from_file_location('host',sys.argv[1]); "
                "m=importlib.util.module_from_spec(s); s.loader.exec_module(m)\n"
                "try: m.read_json_object(pathlib.Path(sys.argv[2]))\n"
                "except ValueError: print('REFUSED')\n"
                "else: raise AssertionError('FIFO was accepted')\n")
        host_check.RUN = {"durations_seconds": {}, "stages": []}
        result = host_check.run_command("fifo_reader", [sys.executable, "-I", "-c", code,
            str(ROOT / "tools/check_host.py"), str(path)], self.root, 2.0, "CONTROL")
        self.assertEqual(result.stdout, "REFUSED\n")

    def test_incomplete_debug_reuse_refuses_to_reconfigure_sanitizer_cache(self):
        cache = self.root / "CMakeCache.txt"
        cache.write_text("CMAKE_BUILD_TYPE:STRING=Debug\n"
            "CMAKE_C_COMPILER:FILEPATH=clang\nDREAMBLAST_SANITIZERS:BOOL=ON\n", encoding="utf-8")
        before = cache.read_bytes()
        with mock.patch.object(host_check, "run_command", side_effect=AssertionError("must not reconfigure")):
            with self.assertRaises(host_check.CheckFailure) as refusal:
                host_check.configure_core_if_needed(self.root, "Debug")
        self.assertEqual(refusal.exception.category, "CORE_CONFIG_MISMATCH")
        self.assertIn("refusing to rebuild or reconfigure", str(refusal.exception))
        self.assertEqual(cache.read_bytes(), before)

    def test_launch_services_reaps_app_before_its_startup_handshake(self):
        self.probe_launcher_exit(False)

    def test_launch_services_waits_for_app_after_launcher_exit(self):
        self.probe_launcher_exit(True)

    def probe_launcher_exit(self, with_handshake):
        pid_file=self.root/'app-pid';heartbeat=self.root/'heartbeat'
        child="\n".join(['import time','from pathlib import Path',
            'p=Path('+repr(str(heartbeat))+')','while True:',
            ' p.write_text(str(time.time()))',' time.sleep(.02)'])
        launch="\n".join(['import subprocess,sys,time','from pathlib import Path',
            'p=subprocess.Popen([sys.executable,"-c",'+repr(child)+'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,start_new_session=True)',
            'Path('+repr(str(pid_file))+').write_text(str(p.pid))','deadline=time.monotonic()+2',
            'while not Path('+repr(str(heartbeat))+').exists() and time.monotonic()<deadline:',
            ' time.sleep(.01)'])
        executable=Path(sys.executable).resolve();real_popen=subprocess.Popen
        def popen(argv,**kwargs):
            self.assertEqual(argv[0],'/usr/bin/open')
            process=real_popen([sys.executable,'-I','-c',launch],**kwargs)
            if with_handshake:
                deadline=time.monotonic()+2
                while not heartbeat.exists() and time.monotonic()<deadline:time.sleep(.01)
                self.assertTrue(pid_file.exists())
                (self.root/'missing-report.json').write_text(json.dumps({'status':'running',
                    'run_id':self.run_id,'pid':int(pid_file.read_text()),
                    'executable_sha256':host_check.sha256(executable)}))
            return process
        def matches(_executable):
            return [int(pid_file.read_text())] if pid_file.exists() else []
        def image(pid):
            return executable if pid_file.exists() and pid==int(pid_file.read_text()) else None
        previous=host_check.RUN
        host_check.RUN={'stages':[],'durations_seconds':{}}
        try:
            with mock.patch.object(host_check.subprocess,'Popen',side_effect=popen), \
                    mock.patch.object(host_check,'matching_application_pids',side_effect=matches), \
                    mock.patch.object(host_check,'process_image_path',side_effect=image):
                with self.assertRaises(host_check.CheckFailure):
                    host_check.run_launch_services('pre-handshake',self.root/'own.app',executable,[],
                        self.root/'missing-report.json',self.run_id,3,(),background=True)
            self.assertTrue(heartbeat.is_file())
            last=heartbeat.read_bytes();time.sleep(.15)
            self.assertEqual(last,heartbeat.read_bytes(),'app survived launcher exit without a handshake')
        finally:
            host_check.RUN=previous
            if pid_file.exists():
                try:os.killpg(int(pid_file.read_text()),signal.SIGKILL)
                except ProcessLookupError:pass

    def test_cached_compiler_name_resolves_through_path(self):
        self.assertEqual(host_check.resolve_executable("python3"),
            str(Path(host_check.shutil.which("python3")).resolve()))

    def test_debug_reuse_requires_matching_current_check_and_artifacts(self):
        build = self.root / "build"
        (build / "evidence").mkdir(parents=True)
        archive = build / "libdreamblast_core.a"
        archive.write_bytes(b"instrumented archive")
        identity = "dreamblast-" + "a" * 64
        target = {"archive": str(archive), "benchmark": str(ROOT / "build/dreamblast-benchmark"),
            "runner": str(ROOT / "build/dreamblast-headless"), "compiler": "AppleClang",
            "compiler_version": "test clang", "sanitizers": "ON"}
        required = json.loads((ROOT / "tests/required-suites.json").read_text(encoding="utf-8"))["required"]
        report = build / "evidence/check.json"
        self.assertIsNone(host_check.validate_current_canonical_check(build, "Debug", identity, target, archive))
        report.write_text(json.dumps({"outcome": "failed", "configuration": "Debug",
            "build_identity": identity, "run_id": "a" * 32, "executed": required,
            "artifacts": {"archive": host_check.sha256(archive)}}), encoding="utf-8")
        self.assertIsNone(host_check.validate_current_canonical_check(build, "Debug", identity, target, archive))


if __name__ == "__main__":
    unittest.main(verbosity=2)
