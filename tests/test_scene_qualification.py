"""GUI-free false-green guards for the scene qualification record."""

from __future__ import annotations

import importlib.util
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
SPEC = importlib.util.spec_from_file_location("dreamblast_host_check", ROOT / "tools/check_host.py")
assert SPEC is not None and SPEC.loader is not None
host_check = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = host_check
SPEC.loader.exec_module(host_check)

PVR_TEST_CARD_CTEST = ("pvr_test_card_provenance", "pvr_test_card_contract")
PVR_TEST_CARD_SCRIPTS = {
    "pvr_test_card_provenance": "test_pvr_test_card_fixture.py",
    "pvr_test_card_contract": "test_pvr_test_card_contract.py",
}


class SceneQualificationGuardTests(unittest.TestCase):
    def test_debug_canonical_reuse_identity_remains_json_serializable(self):
        current = {"run_id": "a" * 32, "outcome": "passed"}
        record = host_check._canonical_check_with_reuse(None, current)
        self.assertEqual(record["reuse"], current)
        self.assertIsNot(record["reuse"], record)
        self.assertIsNot(record["reuse"], current)
        json.dumps(record)

    @staticmethod
    def capture_result(status, color=None, reason=None, pid=41, window_id=61):
        if status == "unavailable":
            return {"status": status, "reason": reason or "screen_recording_not_authorized"}
        result = {"status": status, "pid": pid, "window_id": window_id,
            "geometry": {"image_width": 1344, "image_height": 1184,
                "scale_x": 2.0, "scale_y": 2.0,
                "window_width_points": 672.0, "window_height_points": 592.0,
                "content_top_points": 24.0, "canvas_left_points": 16.0,
                "canvas_top_points": 40.0, "canvas_width_points": 640.0,
                "canvas_height_points": 480.0},
            "samples": {"tile_rgba": color or "00ff00ff", "background_rgba": "000000ff"},
            "sha256": "a" * 64}
        if reason is not None:
            result["reason"] = reason
        return result

    def invalid_record(self):
        required = json.loads((ROOT / "tests/required-suites.json").read_text(encoding="utf-8"))["required"]
        observations = []
        special_actuals = {
            "wrong_expected_pixel_control": "SCENE_CONTRACT: neutral framebuffer differs",
            "wrong_expected_pcm_control": "SCENE_CONTRACT: pressed PCM sample bytes or range differs",
            **{name: oracle[1] for name, oracle in host_check.SCENE_NEGATIVE_ORACLES.items()},
        }
        capture_names = set(host_check.SCENE_CAPTURE_OBSERVATIONS)
        for name in sorted(host_check.SCENE_REQUIRED_OBSERVATIONS - capture_names):
            observations.append({"name": name, "outcome": "executed_pass",
                "expected": "independent semantic outcome", "actual": special_actuals.get(name, "executed semantic assertion")})
        window_capture = {"method": "ScreenCaptureKit.SCScreenshotManager.captureImageWithFilter",
            "pid": 41,
            "neutral": self.capture_result("unavailable", reason="screen_capture_access_denied"),
            "pressed": self.capture_result("unavailable", reason="screen_capture_access_denied")}
        for checkpoint in ("neutral", "pressed"):
            observations.append({"name": "own_window_" + checkpoint + "_capture", "outcome": "unavailable",
                "expected": "independently checked own-window pixels or explicit unavailability",
                "actual": "unavailable: screen_capture_access_denied"})
        bundle_files = {"Contents/MacOS/dreamblast-host-selftest": "5" * 64}
        bundle_sha256 = host_check.manifest_digest(bundle_files)
        negative_controls = []
        stages = []
        for index, (name, (mode, reason)) in enumerate(host_check.SCENE_NEGATIVE_ORACLES.items(), start=51):
            stage_name = "negative_" + name.removesuffix("_control")
            stages.append({"name": stage_name, "category": "PASS", "exit_code": 0,
                "expected_exit_code": 0, "pid": index})
            negative_controls.append({"name": name, "mode": mode, "native_stage": stage_name,
                "pid": index, "executable_sha256": "6" * 64, "bundle_sha256": bundle_sha256,
                "report_path": stage_name + ".json", "report_sha256": "7" * 64,
                "expected_exit_code": 1, "actual_exit_code": 1,
                "expected_reason": reason, "actual_reason": reason})
        return {
            # Refusal-only fixture. Tests never treat this parser input as native success evidence.
            "schema": 1, "outcome": "malformed_test_fixture", "run_id": "a" * 32,
            "canonical_check": {"run_id": "b" * 32, "outcome": "passed", "configuration": "Release",
                "build_identity": "dreamblast-" + "c" * 64, "started_monotonic_ns": 10,
                "finished_monotonic_ns": 20, "report_sha256": "d" * 64, "junit_sha256": "e" * 64,
                "ended_unix_ns": 25,
                "report_path": "build/evidence/check.json", "junit_path": "build/evidence/ctest.xml",
                "source_manifest_sha256": "f" * 64, "archive_sha256": "1" * 64,
                "artifacts": {"archive": "1" * 64}, "executed_suites": required},
            "replay": {"api_revision": host_check.API_REVISION, "profile": "dreamcast-direct-load-scene", "consumer_pid": 31,
                "consumer_executable_sha256": "2" * 64,
                "runs": [{"requested_retired": 1597, "completed_retired": 1597, "cumulative_retired": 1597},
                         {"requested_retired": 1101, "completed_retired": 1101, "cumulative_retired": 2698}],
                "metadata_path": "replay.json", "metadata_sha256": "9" * 64,
                "outputs": [{"name": name, "path": name, "bytes": size, "sha256": "3" * 64}
                    for name, size in (("neutral.rgb565le", 153600), ("pressed.rgb565le", 153600),
                        ("silent.pcm16le", 16), ("pressed.pcm16le", 816))],
                "snapshots": [{"name": name, "width": 320, "height": 240, "stride_bytes": 640,
                    "format": "rgb565le", "bytes": 153600, "retired": retired}
                    for name, retired in (("neutral", 1597), ("pressed", 2698))],
                "audio": [{"name": name, "frames": frames, "bytes": size, "start_sample": start,
                    "end_sample": end} for name, frames, size, start, end in
                    (("silent", 4, 16, 0, 4), ("pressed", 204, 816, 4, 208))]},
            "native": {"telemetry_schema": 1, "pid": 41, "launched_pid": 41, "executable_sha256": "4" * 64,
                "launched_executable_sha256": "4" * 64, "started_unix_ns": 30,
                "interval_start_unix_ns": 35,
                "clock": "CLOCK_MONOTONIC", "monotonic_start_ns": 30, "monotonic_end_ns": 40,
                "monotonic_duration_ns": 10,
                "counter_lifetime": "DBSceneHost instance and audio state; producer and ring callback totals span resets; run totals include setup/reset calls",
                "report_path": "installed-native-result.json", "report_sha256": "8" * 64,
                "app_bundle_sha256": bundle_sha256, "app_bundle_files": bundle_files,
                "counters": {"requested_retired": 1101, "completed_retired": 1101,
                    "requested_sample_frames": 100, "produced_sample_frames": 50,
                    "produced_sample_bytes": 200, "snapshot_requests": 2, "snapshot_count": 1,
                    "callback_entries": 2, "callback_consumed_frames": 32,
                    "callback_zero_fill_frames": 1, "reset_count": 1},
                "peak_rss": {"available": True, "raw_value": 100, "bytes": 100, "native_unit": "bytes",
                    "source": "getrusage(RUSAGE_SELF).ru_maxrss"}, "window_capture": window_capture},
            "negative_controls": negative_controls, "stages": stages, "observations": observations,
        }

    def test_non_object_record_is_refused(self):
        validator = getattr(host_check, "validate_scene_qualification", None)
        self.assertTrue(callable(validator), "scene qualification needs a strict record validator")
        errors = validator(None)
        self.assertTrue(errors)

    def test_replay_revision_follows_the_header(self):
        runner = runpy.run_path(str(ROOT / "tools/verification.py"))
        current = runner["header_api_revision"]()
        seven_header = (ROOT / "include/dreamblast/dreamblast.h").read_text().replace(
            "DB_API_REVISION UINT32_C(%d)" % current, "DB_API_REVISION UINT32_C(%d)" % (current + 1), 1)
        self.assertEqual(host_check.API_REVISION, current)
        stale_text = "fixed replay consumer identity differs"
        record = self.invalid_record()
        self.assertNotIn(stale_text, host_check.validate_scene_qualification(record))
        with mock.patch.object(host_check, "API_REVISION", runner["header_api_revision"](seven_header)):
            self.assertIn(stale_text, host_check.validate_scene_qualification(record))
            record["replay"]["api_revision"] = current + 1
            self.assertNotIn(stale_text, host_check.validate_scene_qualification(record))

    def test_boolean_is_not_a_native_counter(self):
        record = self.invalid_record()
        record["native"]["counters"]["callback_entries"] = True
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("counters" in error for error in errors), errors)

    def test_callback_copied_frames_cannot_exceed_producer_output(self):
        record = self.invalid_record()
        record["native"]["counters"]["callback_consumed_frames"] = 51
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("telemetry totals" in error for error in errors), errors)

    def test_wrong_semantic_negative_reason_is_refused(self):
        record = self.invalid_record()
        pixel = next(row for row in record["observations"] if row["name"] == "wrong_expected_pixel_control")
        pixel["actual"] = "generic child exited nonzero"
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("negative control" in error for error in errors), errors)

    def test_omitted_required_suite_is_refused(self):
        record = self.invalid_record()
        record["canonical_check"]["executed_suites"].pop()
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("suite inventory" in error for error in errors), errors)

    def test_duplicate_required_suite_and_duplicate_observation_are_refused(self):
        record = self.invalid_record()
        record["canonical_check"]["executed_suites"].append(record["canonical_check"]["executed_suites"][0])
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("suite inventory" in error for error in errors), errors)

        record = self.invalid_record()
        record["observations"].append(dict(record["observations"][0]))
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("observation inventory" in error for error in errors), errors)

    def test_unavailable_observation_and_rss_without_reason_are_refused(self):
        record = self.invalid_record()
        record["observations"][0]["outcome"] = "unavailable"
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("observation inventory" in error for error in errors), errors)

        record = self.invalid_record()
        record["native"]["peak_rss"] = {"available": False, "reason": "  "}
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("unavailable native RSS" in error for error in errors), errors)

    def test_stale_run_pid_executable_and_archive_identity_are_refused(self):
        record = self.invalid_record()
        errors = host_check.validate_scene_qualification(record, expected_run_id="c" * 32)
        self.assertTrue(any("run ID" in error for error in errors), errors)

        record = self.invalid_record()
        record["native"]["launched_pid"] += 1
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("launched app process" in error for error in errors), errors)

        record = self.invalid_record()
        record["native"]["launched_executable_sha256"] = "0" * 64
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("launched app process" in error for error in errors), errors)

        record = self.invalid_record()
        record["canonical_check"]["archive_sha256"] = "0" * 64
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("archive identity differs" in error for error in errors), errors)

    def test_missing_and_drifted_canonical_check_artifacts_are_refused(self):
        record = self.invalid_record()
        record["canonical_check"]["report_path"] = "evidence/check.json"
        record["canonical_check"]["junit_path"] = "evidence/ctest.xml"
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            errors = host_check.validate_scene_qualification(record, check_root=root)
            self.assertEqual(sum("missing or nonregular" in error for error in errors), 2, errors)

            (root / "evidence").mkdir()
            (root / "evidence/check.json").write_bytes(b"stale check")
            (root / "evidence/ctest.xml").write_bytes(b"stale junit")
            errors = host_check.validate_scene_qualification(record, check_root=root)
            self.assertEqual(sum("artifact digest differs" in error for error in errors), 2, errors)

    def test_drifted_raw_and_special_file_outputs_are_refused(self):
        record = self.invalid_record()
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for row in record["replay"]["outputs"]:
                data = bytes(row["bytes"])
                (root / row["path"]).write_bytes(data)
                row["sha256"] = hashlib.sha256(data).hexdigest()
            (root / "neutral.rgb565le").write_bytes(b"x" + bytes(153599))
            errors = host_check.validate_scene_qualification(record, artifact_root=root)
            self.assertTrue(any("raw output is missing or drifted: neutral.rgb565le" in error for error in errors), errors)

            (root / "neutral.rgb565le").unlink()
            os.mkfifo(root / "neutral.rgb565le")
            errors = host_check.validate_scene_qualification(record, artifact_root=root)
            self.assertTrue(any("raw output is missing or nonregular" in error for error in errors), errors)

    def test_missing_and_stale_native_reports_and_negative_children_are_refused(self):
        record = self.invalid_record()
        record["native"]["report_path"] = "installed-native-result.json"
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            errors = host_check.validate_scene_qualification(record, artifact_root=root)
            self.assertTrue(any("native report is missing" in error for error in errors), errors)

            stale_native = {"run_id": "f" * 32, "pid": 999, "executable_sha256": "0" * 64,
                "exit_code": 1, "success": False}
            payload = json.dumps(stale_native).encode("utf-8")
            (root / "installed-native-result.json").write_bytes(payload)
            record["native"]["report_sha256"] = hashlib.sha256(payload).hexdigest()
            errors = host_check.validate_scene_qualification(record, artifact_root=root)
            self.assertTrue(any("native report is stale, foreign or failed" in error for error in errors), errors)

            control = record["negative_controls"][0]
            errors = host_check.validate_scene_qualification(record, artifact_root=root)
            self.assertTrue(any("negative child report is missing" in error for error in errors), errors)
            child = {"run_id": record["run_id"], "pid": control["pid"],
                "executable_sha256": control["executable_sha256"], "test_mode": control["mode"],
                "success": False, "failures": [control["expected_reason"]], "exit_code": 1}
            child_payload = json.dumps(child).encode("utf-8")
            (root / control["report_path"]).write_bytes(child_payload)
            control["report_sha256"] = hashlib.sha256(child_payload).hexdigest()
            child["failures"] = ["wrong semantic reason"]
            (root / control["report_path"]).write_text(json.dumps(child), encoding="utf-8")
            errors = host_check.validate_scene_qualification(record, artifact_root=root)
            self.assertTrue(any("negative child report is stale or not the exact named semantic failure" in error
                for error in errors), errors)

    def test_required_gui_free_suites_are_registered_once_with_timeouts(self):
        policy = json.loads((ROOT / "tests/required-suites.json").read_text(encoding="utf-8"))
        self.assertEqual(policy["schema"], 2)
        required = policy["required"]
        expected = {
            "guest_semantics", "api_contract", "cpu_diagnostics", "scene_framebuffer", "cpu_provenance",
            "scene_provenance", "interactive_devices", "interactive_provenance", "audio_counter_boundary",
            "installed_consumer", "harness_contract", "measurement_contract", "host_driver_contract",
            "scene_qualification_contract",
            "compiled_cpu_support", "compiled_toolchain_contract", "compiled_guest_admission", "compiled_guest_contract",
            "interactive_guest_admission", "interactive_guest_contract", "interactive_host_driver_contract",
            "compiled_qualification_contract",
            "dormant_equivalence", "dormant_equivalence_compiled", "system_state", "system_state_probe",
            "system_provenance", "system_encoding_crosscheck", "timer_state_probe", "timer_state",
            "timer_mutation_lane", "timer_provenance", "timer_encoding_crosscheck", "tier_contract",
            "paced_state", "paced_guest_contract", "paced_host_driver_contract",
            "paced_provenance", "paced_mutation_lane", "paced_guest_admission", "paced_encoding_crosscheck",
            "evidence_contract", "vector_contract", "float_vector_contract", "float_model", "float_pins", "float_breadth_pins", "float_guest_provenance", "float_guest_admission", "float_guest_contract",
            "fpu_state", "float_literals", "core_bound",
            "elf_loader_state", "elf_loader_provenance", "elf_loader_bound", "elf_mutation_lane", "elf_consumer_contract",
            "integer_vectors", "float_vectors", "outside_program_contract",
            "outside_program_admission", "serial_capture", "outside_program_run", "outside_program_consumers", "serial_mutation_lane", "float_mutation_lane",
            "linux_portable_contract", "throughput_contract", "holly_provenance", "holly_state", "holly_state_probe", "holly_mutation_lane", "holly_encoding_crosscheck",
            "video_guest_admission", "video_guest_contract", "outside_video_model", "outside_video_run",
            "pvr_test_card_provenance", "pvr_test_card_contract",
            "disc_oracle", "disc_boot", "disc_boot_state", "disc_fuzz", "gd_syscalls",
        }
        expected_local = {
            "compiled_guest_admission", "compiled_guest_contract", "interactive_guest_admission", "interactive_guest_contract",
            "dormant_equivalence_compiled", "system_encoding_crosscheck", "timer_encoding_crosscheck",
            "paced_guest_contract", "paced_guest_admission", "paced_encoding_crosscheck", "integer_vectors", "float_vectors",
            "float_guest_admission", "float_guest_contract",
            "outside_program_admission", "outside_program_run", "outside_program_consumers", "holly_encoding_crosscheck",
            "video_guest_admission", "video_guest_contract", "outside_video_run", "elf_consumer_contract",
        }
        expected_portable = {
            "guest_semantics", "api_contract", "cpu_diagnostics", "scene_framebuffer", "cpu_provenance",
            "scene_provenance", "interactive_devices", "interactive_provenance", "audio_counter_boundary",
            "installed_consumer", "harness_contract", "measurement_contract", "host_driver_contract",
            "scene_qualification_contract", "compiled_cpu_support", "compiled_toolchain_contract",
            "interactive_host_driver_contract", "compiled_qualification_contract", "dormant_equivalence",
            "system_state", "system_state_probe", "system_provenance", "timer_state_probe", "timer_state",
            "timer_mutation_lane", "timer_provenance", "tier_contract", "paced_state", "paced_host_driver_contract",
            "paced_provenance", "paced_mutation_lane", "evidence_contract", "vector_contract", "float_vector_contract",
            "float_model", "float_pins", "float_breadth_pins", "float_guest_provenance", "fpu_state", "float_literals", "core_bound", "elf_loader_state", "elf_loader_provenance", "elf_loader_bound", "elf_mutation_lane", "outside_program_contract", "serial_capture", "serial_mutation_lane", "float_mutation_lane",
            "linux_portable_contract", "throughput_contract", "holly_provenance", "holly_state", "holly_state_probe", "holly_mutation_lane", "outside_video_model",
            "pvr_test_card_provenance", "pvr_test_card_contract",
            "disc_oracle", "disc_boot", "disc_boot_state", "disc_fuzz", "gd_syscalls",
        }
        self.assertEqual(set(required), expected)
        self.assertEqual(len(required), len(expected), "required CTest inventory must be unique")
        self.assertEqual(len(expected), 85)
        self.assertEqual(len(expected_portable), 63)
        self.assertEqual(len(expected_local), 22)
        self.assertFalse(expected_portable & expected_local, "the tiers must be disjoint")
        self.assertEqual(expected_portable | expected_local, expected, "the tiers must cover the full inventory")
        for tier in ("portable", "local_toolchain"):
            self.assertEqual(len(policy[tier]), len(set(policy[tier])), tier + " lists a suite twice")
        self.assertEqual(set(policy["portable"]), expected_portable)
        self.assertEqual(set(policy["local_toolchain"]), expected_local)
        cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertRegex(cmake, r"add_test\(NAME host_driver_contract COMMAND \$\{Python3_EXECUTABLE\} -I \$\{CMAKE_CURRENT_SOURCE_DIR\}/tests/test_host_check\.py\)")
        self.assertRegex(cmake, r"add_test\(NAME scene_qualification_contract COMMAND \$\{Python3_EXECUTABLE\} -I \$\{CMAKE_CURRENT_SOURCE_DIR\}/tests/test_scene_qualification\.py\)")
        for suite in PVR_TEST_CARD_CTEST:
            self.assertRegex(cmake, r"add_test\(NAME " + suite +
                r" COMMAND \$\{Python3_EXECUTABLE\} -I \$\{CMAKE_CURRENT_SOURCE_DIR\}/tests/" +
                PVR_TEST_CARD_SCRIPTS[suite] + r" \$<TARGET_FILE:db-pvr-testcard>\)")
        self.assertRegex(cmake, r"set_tests_properties\([^)]*pvr_test_card_provenance[^)]*pvr_test_card_contract[^)]*TIMEOUT [1-9][0-9]*\)")
        self.assertRegex(cmake, r"set_tests_properties\([^)]*host_driver_contract[^)]*scene_qualification_contract[^)]*TIMEOUT [1-9][0-9]*\)")

    def test_missing_raw_output_is_refused(self):
        record = self.invalid_record()
        with tempfile.TemporaryDirectory() as temp:
            for row in record["replay"]["outputs"]:
                data = bytes(row["bytes"])
                path = Path(temp) / row["path"]
                path.write_bytes(data)
                row["sha256"] = hashlib.sha256(data).hexdigest()
            (Path(temp) / "pressed.rgb565le").unlink()
            errors = host_check.validate_scene_qualification(record, artifact_root=Path(temp))
        self.assertTrue(any("missing or nonregular" in error for error in errors), errors)

    def test_native_launch_and_scene_interval_are_distinct_boundaries(self):
        record = self.invalid_record()
        errors = host_check.validate_scene_qualification(record)
        self.assertFalse(any("native app launch" in error or "scene interval wall" in error for error in errors), errors)
        # A check finishing after process entry must fail even before scene replay starts.
        record["canonical_check"]["ended_unix_ns"] = 32
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("native app launch" in error for error in errors), errors)
        record["canonical_check"]["ended_unix_ns"] = 25
        record["native"]["interval_start_unix_ns"] = 29
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("scene interval wall" in error for error in errors), errors)
        record["native"].pop("interval_start_unix_ns")
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("scene interval wall" in error for error in errors), errors)

    def test_missing_native_telemetry_is_refused(self):
        record = self.invalid_record()
        record["native"].pop("monotonic_start_ns")
        record["native"].pop("monotonic_end_ns")
        record["native"].pop("counters")
        record["native"].pop("peak_rss")
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("native telemetry" in error for error in errors), errors)

    def test_missing_real_semantic_negative_is_refused(self):
        record = self.invalid_record()
        record["observations"] = [row for row in record["observations"] if row["name"] != "input_response_control"]
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("observation inventory" in error for error in errors), errors)

    def test_capture_unavailable_is_explicit_and_never_a_pass(self):
        record = self.invalid_record()
        errors = host_check.validate_scene_qualification(record)
        capture_errors = [error for error in errors if "window capture" in error or "scene observation inventory" in error]
        self.assertEqual(capture_errors, [], errors)
        self.assertEqual(record["native"]["window_capture"]["neutral"]["status"], "unavailable")
        self.assertEqual(record["observations"][-2]["outcome"], "unavailable")

    def test_capture_success_requires_own_window_identity_and_independent_pixels(self):
        record = self.invalid_record()
        capture = record["native"]["window_capture"]
        capture["neutral"] = self.capture_result("executed_pass", color="00ff00ff")
        capture["pressed"] = self.capture_result("executed_pass", color="ff0000ff")
        record["observations"][-2]["outcome"] = "executed_pass"
        record["observations"][-2]["actual"] = "tile_rgba=00ff00ff; background_rgba=000000ff; sha256=" + "a" * 64
        record["observations"][-1]["outcome"] = "executed_pass"
        record["observations"][-1]["actual"] = "tile_rgba=ff0000ff; background_rgba=000000ff; sha256=" + "a" * 64
        errors = host_check.validate_scene_qualification(record)
        self.assertFalse(any("window capture" in error or "scene observation inventory" in error for error in errors), errors)

        capture["pressed"]["pid"] = 99
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("window capture" in error and "PID" in error for error in errors), errors)

        capture["pressed"]["pid"] = 41
        capture["pressed"]["window_id"] = 0
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("window capture" in error and "window" in error for error in errors), errors)

        capture["pressed"]["window_id"] = 61
        capture["pressed"]["samples"]["tile_rgba"] = "00ff00ff"
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("window capture" in error and "pixel" in error for error in errors), errors)

    def test_capture_deadline_and_malformed_result_refuse_qualification(self):
        record = self.invalid_record()
        record["native"]["window_capture"]["pressed"] = {"status": "executed_fail", "reason": "capture_deadline_expired"}
        record["observations"][-1]["outcome"] = "executed_fail"
        record["observations"][-1]["actual"] = "capture_deadline_expired"
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("window capture" in error and "failed" in error for error in errors), errors)

        record = self.invalid_record()
        record["native"]["window_capture"]["neutral"] = {"status": "executed_pass", "pid": 41}
        errors = host_check.validate_scene_qualification(record)
        self.assertTrue(any("window capture" in error and "malformed" in error for error in errors), errors)

    def test_native_ci_is_separately_manual_gated_and_has_no_publication_route(self):
        workflow = (ROOT / ".github/workflows/check.yml").read_text(encoding="utf-8")
        native_match = re.search(r"(?ms)^  native-host:\n(.*)$", workflow)
        self.assertIsNotNone(native_match, "native host must be an isolated opt-in job")
        self.assertRegex(workflow, r"(?m)^      run_native_host:\n        description: .+\n        required: true\n        default: false\n        type: boolean$")
        self.assertRegex(workflow, r"(?m)^      run_checks:\n        description: .+\n        required: true\n        default: false\n        type: boolean$")
        portable = workflow.split("  native-host:", 1)[0]
        self.assertIn("if: ${{ github.event_name != 'workflow_dispatch' || inputs.run_checks }}", portable)
        self.assertRegex(workflow, r"(?m)^  push:\n    branches: \[main\]$")
        self.assertRegex(workflow, r"(?m)^  pull_request:\n    branches: \[main\]$")
        self.assertIn("name: gcc-release", portable)
        self.assertIn("name: clang-sanitizers", portable)
        tier_flag = "-DDREAMBLAST_TIER=" + "portable"
        self.assertEqual(portable.count(tier_flag), 1, "the hosted fast job passes the portable tier exactly once")
        self.assertEqual(workflow.count(tier_flag), 1, "the portable tier flag belongs to the hosted fast job only")
        native = native_match.group(1)
        self.assertNotIn("DREAMBLAST_TIER", native)
        self.assertIn("if: ${{ inputs.run_native_host && vars.DREAMBLAST_NATIVE_CI_ENABLED == 'true' }}", native)
        self.assertRegex(native, r"(?m)^    runs-on: macos-[A-Za-z0-9.-]+$")
        self.assertRegex(native, r"(?m)^    timeout-minutes: [1-9][0-9]*$")
        self.assertIn("permissions:\n      contents: read", native)
        self.assertIn("actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1", native)
        self.assertIn("persist-credentials: false", native)
        self.assertEqual(native.count("python3 -I tools/check_host.py --stage all --build-dir build"), 1)
        self.assertIn("CMake and Python", native)
        self.assertIn("foreground AppKit/LaunchServices", native)
        self.assertIn("real Audio Queue callback support", native)
        self.assertIn("runner label does not guarantee", native)
        self.assertNotRegex(workflow, r"(?m)^  (?:workflow_run|repository_dispatch):")
        self.assertNotIn("actions/upload-artifact", workflow)
        self.assertNotIn("contents: write", workflow)


    CHEAP_SCRIPTS = (
        "tests/test_evidence_contract.py --group public",
        "tests/test_core_bound.py",
        "tests/test_loader_bound.py",
        "tests/test_linux_portable.py",
        "tests/test_tier_contract.py",
        "tests/test_scene_qualification.py",
    )
    STEP_ORDER = (
        "Run the cheap contract scripts",
        "Configure the portable tier",
        "Build the portable tier",
        "Run the disc boot lane (synthetic discs)",
        "Run the portable suites",
    )

    @classmethod
    def required_fast_problems(cls, workflow):
        job = re.search(r"(?ms)^  required-fast:\n(.*?)^  native-host:", workflow)
        if job is None:
            return ["required-fast job missing"]
        job = job.group(1)
        steps = {}
        order = []
        for block in re.split(r"(?m)^      - (?=uses:|name:)", job)[1:]:
            match = re.search(r"(?m)^(?:\s*)name: (.+)$", block)
            name = match.group(1) if match else block.splitlines()[0]
            steps[name] = block
            order.append(name)
        problems = []
        positions = []
        for wanted in cls.STEP_ORDER:
            found = [n for n in order if n.startswith(wanted)]
            if len(found) != 1:
                problems.append("step missing or duplicated: " + wanted)
            else:
                positions.append(order.index(found[0]))
        if not problems and positions != sorted(positions):
            problems.append("steps out of order")
        cheap = [n for n in order if n.startswith(cls.STEP_ORDER[0])]
        if cheap:
            for script in cls.CHEAP_SCRIPTS:
                if "python3 -I " + script not in steps[cheap[0]]:
                    problems.append("cheap step lacks " + script)
        lane = [n for n in order if n.startswith(cls.STEP_ORDER[3])]
        if lane:
            run = steps[lane[0]]
            if "-R '^disc_'" not in run:
                problems.append("lane lacks the disc filter")
            if "--no-tests=error" not in run:
                problems.append("lane allows an empty test list")
        if job.count("cmake -S .") != 1:
            problems.append("configure line is not exactly once")
        return problems

    def test_boot_lane_and_cheap_step_order_in_required_fast(self):
        workflow = (ROOT / ".github/workflows/check.yml").read_text(encoding="utf-8")
        self.assertEqual(self.required_fast_problems(workflow), [])
        first_step = re.search(r"(?m)^    steps:\n      - uses: ", workflow)
        self.assertIsNotNone(first_step, "the checkout step comes first")
        cheap_at = workflow.index("name: Run the cheap contract scripts")
        self.assertGreater(cheap_at, first_step.end())
        self.assertLess(cheap_at, workflow.index("name: Install SDL2 for the player"))

        def block(text, name):
            match = re.search(r"(?ms)^(?:      # [^\n]*\n)*      - name: " + re.escape(name) + r".*?(?=^      (?:#|- )|\Z|^  native-host:)", text)
            self.assertIsNotNone(match, name)
            return match.group(0)

        lane = block(workflow, "Run the disc boot lane (synthetic discs)")
        cheap = block(workflow, "Run the cheap contract scripts")
        suites = block(workflow, "Run the portable suites")
        build = block(workflow, "Build the portable tier")
        planted = {
            "lane after suites": workflow.replace(lane, "").replace(suites, suites + lane),
            "lane removed": workflow.replace(lane, ""),
            "no-tests flag removed": workflow.replace(lane, lane.replace(" --no-tests=error", "")),
            "second configure": workflow.replace(build, build + "      - name: Again\n        run: cmake -S . -B other\n"),
            "cheap after build": workflow.replace(cheap, "").replace(build, build + cheap),
            "cheap removed": workflow.replace(cheap, ""),
            "script dropped": workflow.replace(" && python3 -I tests/test_core_bound.py", ""),
        }
        for label, text in planted.items():
            self.assertNotEqual(text, workflow, label)
            self.assertTrue(self.required_fast_problems(text), "planted copy not reported: " + label)


    REPLAY_RECIPE_LINE = "RUN apt-get update && apt-get " + "install -y --no-install-recommends cmake clang libclang-rt-18-dev && rm -rf /var/lib/apt/lists/*"

    @classmethod
    def replay_wrapper_problems(cls, text):
        problems = []
        if text.count("--pull=false") < 2:
            problems.append("no pull option")
        if "dreamblast-act-replay:" not in text:
            problems.append("no tag prefix")
        installs = [line.rstrip("'") for line in text.splitlines() if "apt-get " + "install" in line]
        if installs != [cls.REPLAY_RECIPE_LINE]:
            problems.append("install lines are not exactly the recipe line")
        if 'docker rmi "$TAG"' not in text:
            problems.append("image not removed by the exact tag variable")
        act_call = re.search(r"(?ms)^act -j required-fast.*?(?=^\S|\Z)", text)
        if act_call is None or '--container-options "--label $LABEL' not in act_call.group(0):
            problems.append("label option missing on the act call")
        if 'label=$LABEL' not in text or 'docker rm "$id"' not in text:
            problems.append("container removal is not driven by the run label")
        for pattern, why in (
            (r"prune", "bulk cleanup"),
            (r"(?m)(?:^|[;&|\s])pkill\b", "pkill"),
            (r"(?m)(?:^|[;&|\s])killall\b", "killall"),
            (r"(?m)^[^#\n]*(?:^|[;&|\s])kill\s", "kill command"),
            (r"docker\s+kill", "docker kill"),
            (r"ancestor", "image ancestry filter"),
            (r"rmi[^\n]*\*|image\s+rm[^\n]*\*", "wildcard image removal"),
        ):
            if re.search(pattern, text):
                problems.append(why)
        return problems

    def test_act_replay_wrapper_cleans_up_only_its_own_objects(self):
        path = ROOT / "tools/ci/act-replay.sh"
        self.assertTrue(os.access(path, os.X_OK))
        syntax = subprocess.run(["sh", "-n", str(path)], capture_output=True, text=True)
        self.assertEqual(syntax.returncode, 0, syntax.stderr)
        text = path.read_text(encoding="utf-8")
        self.assertEqual(self.replay_wrapper_problems(text), [])
        planted = {
            "bulk cleanup": text + "\ndocker system prune -f\n",
            "pull removed": text.replace("--pull=false -t", "-t"),
            "extra install": text + "\nRUN apt-get " + "install -y curl\n",
            "ancestry filter": text + "\ndocker ps -q --filter ancestor=x\n",
            "label removed": text.replace('--container-options "--label $LABEL', '--container-options "'),
        }
        for label, copy in planted.items():
            self.assertNotEqual(copy, text, label)
            self.assertTrue(self.replay_wrapper_problems(copy), "planted copy not reported: " + label)


if __name__ == "__main__":
    unittest.main(verbosity=2)
