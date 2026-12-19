#!/usr/bin/env python3
"""Synthetic contract controls for the paired throughput qualification record."""
import ast
import copy
import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import sys
import struct
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
DRIVER = ROOT / "tools/throughput.py"
_PINS = runpy.run_path(str(DRIVER))
BASELINE_COMMIT = _PINS["BASELINE_COMMIT"]
BASELINE_IDENTITY = _PINS["BASELINE_BUILD_IDENTITY"]
WORKLOADS = ("diagnostic-branch", "interactive-neutral", "system-forms")
INSTRUCTIONS = 500_000_000
INPUTS = {
    "diagnostic-branch": {"kind": "embedded-program", "bytes": 4,
                           "sha256": hashlib.sha256(bytes((0xFE, 0xAF, 0x09, 0x00))).hexdigest()},
    "interactive-neutral": {"kind": "encoded-source-case", "source": "tests/test_interactive_devices.c",
                            "case": "case_interactive_guest_words", "bytes": 484,
                            "sha256": "0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007"},
    "system-forms": {"kind": "embedded-system-forms", "bytes": 20,
                     "sha256": hashlib.sha256(struct.pack("<10H", 0x0102, 0x0222, 0x422E, 0x0332,
                                                           0x433E, 0x0442, 0x444E, 0x053A,
                                                           0xAFF6, 0x0009)).hexdigest()},
}


def valid_record():
    """Independent fixed example: ten 2.0s/1.9s pairs for each named workload."""
    baseline_id = BASELINE_IDENTITY
    final_id = "dreamblast-" + "b" * 64
    baseline_hash = "c" * 64
    final_hash = "d" * 64
    common_flags = ["-DDB_BUILD_SCENE", "-I<SOURCE_ROOT>/include",
                    "-I<BUILD_ROOT>/generated/Release", "-O3", "-DNDEBUG", "-std=c17",
                    "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-o", "<OUTPUT>", "-c", "<INPUT>"]

    def arm(revision, commit, identity, binary_hash, sources):
        options = {source: list(common_flags) for source in sources}
        options["tools/throughput.c"] = list(common_flags)
        return {"api_revision": revision, "git_commit": commit,
                "build_identity": identity, "binary_sha256": binary_hash,
                "compiler": "AppleClang", "compiler_version": "21.0.0.21000101",
                "generator": "Unix Makefiles",
                "configuration": "Release", "sanitizers": "OFF",
                "throughput_source_sha256": "e" * 64,
                "core_sources": list(sources), "effective_compile_options": options}

    baseline = arm(5, BASELINE_COMMIT, baseline_id, baseline_hash,
                   ["src/db_cpu.c", "src/db_fpu.c", "src/dreamblast.c"])
    final = arm(6, "2" * 40, final_id, final_hash,
                ["src/db_cpu.c", "src/db_fpu.c", "src/dreamblast.c"])

    workloads = {}
    for workload in WORKLOADS:
        pairs = []
        for index in range(10):
            order = ["baseline", "final"] if index % 2 == 0 else ["final", "baseline"]
            samples = {}
            for label, seconds in (("baseline", 2.0), ("final", 1.9)):
                chosen = baseline if label == "baseline" else final
                samples[label] = {"workload": workload, "seconds": seconds, "instructions": INSTRUCTIONS,
                                  "calls": 500, "retired": INSTRUCTIONS,
                                  "api_revision": chosen["api_revision"],
                                  "build_identity": chosen["build_identity"],
                                  "binary_sha256": chosen["binary_sha256"]}
            pairs.append({"index": index, "order": order, "samples": samples})
        workloads[workload] = {
            "input": INPUTS[workload],
            "instructions_per_sample": INSTRUCTIONS,
            "pair_count": 10,
            "pairs": pairs,
            "summary": {
                "baseline": {"median_seconds": 2.0, "min_seconds": 2.0,
                             "max_seconds": 2.0, "instructions_per_second": 250_000_000.0},
                "final": {"median_seconds": 1.9, "min_seconds": 1.9,
                          "max_seconds": 1.9, "instructions_per_second": 263157894.7368421},
                "time_ratio_final_over_baseline": {
                    "median": 0.95, "min": 0.95, "max": 0.95},
                "speedup_final_over_baseline": 1.0526315789473684,
            },
        }
    return {
        "schema": 2,
        "status": "qualified",
        "mode": "ab",
        "configuration": "Release",
        "minimum_pairs": 10,
        "minimum_instructions_per_sample": INSTRUCTIONS,
        "measurement_band_percent": 5,
        "measurement_interpretation": "changes below 5% are below the measurement band; no performance pass threshold",
        "platform": {"name": "macOS-test", "architecture": "arm64", "translation": "native"},
        "loads": {"before": [1.0, 1.0, 1.0], "after": [1.0, 1.0, 1.0]},
        "arms": {"baseline": baseline, "final": final},
        "workloads": workloads,
    }


def valid_single_arm_record():
    """Independent fixed example: three 2.0s samples per workload at the current header revision."""
    revision = _PINS["helpers"]["API_REVISION"]
    common_flags = ["-DDB_BUILD_SCENE", "-I<SOURCE_ROOT>/include",
                    "-I<BUILD_ROOT>/generated/Release", "-O3", "-DNDEBUG", "-std=c17",
                    "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-o", "<OUTPUT>", "-c", "<INPUT>"]
    sources = ["src/db_cpu.c", "src/db_fpu.c", "src/dreamblast.c"]
    options = {source: list(common_flags) for source in sources}
    options["tools/throughput.c"] = list(common_flags)
    arm = {"api_revision": revision, "git_commit": "1" * 40,
           "build_identity": "dreamblast-" + "a" * 64, "binary_sha256": "b" * 64,
           "compiler": "AppleClang", "compiler_version": "21.0.0.21000101",
           "generator": "Unix Makefiles", "configuration": "Release", "sanitizers": "OFF",
           "throughput_source_sha256": "c" * 64, "core_sources": list(sources),
           "effective_compile_options": options}
    workloads = {}
    for workload in WORKLOADS:
        samples = []
        for index in range(3):
            samples.append({"index": index, "workload": workload, "seconds": 2.0,
                            "instructions": INSTRUCTIONS, "calls": 500, "retired": INSTRUCTIONS,
                            "api_revision": revision, "build_identity": arm["build_identity"],
                            "binary_sha256": arm["binary_sha256"],
                            "real_time_factor": 1.25, "cpu_seconds_per_guest_second": 0.8,
                            "final_state_hash": "0123456789abcdef"})
        workloads[workload] = {
            "input": INPUTS[workload],
            "instructions_per_sample": INSTRUCTIONS,
            "sample_count": 3,
            "samples": samples,
            "summary": {
                "median_seconds": 2.0, "min_seconds": 2.0, "max_seconds": 2.0,
                "instructions_per_second": 250000000.0,
                "median_real_time_factor": 1.25, "min_real_time_factor": 1.25, "max_real_time_factor": 1.25,
                "median_cpu_seconds_per_guest_second": 0.8,
                "min_cpu_seconds_per_guest_second": 0.8,
                "max_cpu_seconds_per_guest_second": 0.8,
                "final_state_hash": "0123456789abcdef",
            },
        }
    return {
        "schema": 3,
        "status": "qualified",
        "mode": "single-arm",
        "configuration": "Release",
        "guest_clock_hz": 200000000,
        "minimum_instructions_per_sample": INSTRUCTIONS,
        "minimum_samples": 3,
        "measurement_band_percent": 5,
        "measurement_interpretation": "changes below 5% are below the measurement band; no performance pass threshold",
        "timing_scope": ("wall seconds are process elapsed around each sample subprocess; they include process "
                         "startup and JSON output, not pure core time"),
        "platform": {"name": "macOS-test", "architecture": "arm64", "translation": "native"},
        "loads": {"before": [1.0, 1.0, 1.0], "after": [1.0, 1.0, 1.0]},
        "arm": arm,
        "workloads": workloads,
    }


class ThroughputRecordTests(unittest.TestCase):
    def validate(self, record):
        with tempfile.TemporaryDirectory(prefix="throughput-record-") as directory:
            path = Path(directory) / "record.json"
            path.write_text(json.dumps(record) + "\n", encoding="utf-8")
            return subprocess.run([sys.executable, "-I", str(DRIVER), "--validate-record", str(path)],
                                  cwd=ROOT, capture_output=True, text=True, timeout=15)

    def test_complete_paired_record_is_accepted(self):
        result = self.validate(valid_record())
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("PASS: throughput qualification record", result.stdout)

    def test_validator_reports_actual_pair_counts(self):
        record = valid_record()
        workload = record["workloads"]["diagnostic-branch"]
        extra = copy.deepcopy(workload["pairs"][-1])
        extra["index"] = 10
        extra["order"] = ["baseline", "final"]
        workload["pairs"].append(extra)
        workload["pair_count"] = 11
        result = self.validate(record)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"diagnostic-branch": 11', result.stdout)

    def test_legitimate_core_source_set_change_is_accepted(self):
        record = valid_record()
        baseline = record["arms"]["baseline"]
        baseline["core_sources"] = ["src/dreamblast.c"]
        del baseline["effective_compile_options"]["src/db_cpu.c"]
        del baseline["effective_compile_options"]["src/db_fpu.c"]
        result = self.validate(record)
        self.assertEqual(result.returncode, 0, result.stderr)

    def assert_refused(self, record, expected):
        result = self.validate(record)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn(expected, result.stderr)

    def test_wrong_api_revision_is_refused(self):
        record = valid_record()
        record["arms"]["final"]["api_revision"] = 5
        self.assert_refused(record, "final API revision mismatch")

    def test_effective_flag_drift_is_refused(self):
        record = valid_record()
        for source in record["arms"]["final"]["core_sources"]:
            argv = record["arms"]["final"]["effective_compile_options"][source]
            argv[argv.index("-O3")] = "-O2"
        self.assert_refused(record, "Core compiler options differ between arms")

    def test_throughput_flag_drift_is_refused(self):
        record = valid_record()
        argv = record["arms"]["final"]["effective_compile_options"]["tools/throughput.c"]
        argv[argv.index("-O3")] = "-O2"
        self.assert_refused(record, "throughput compiler options differ between arms")

    def test_missing_compile_row_is_refused(self):
        record = valid_record()
        del record["arms"]["final"]["effective_compile_options"]["src/db_cpu.c"]
        self.assert_refused(record, "compile-command source coverage differs")

    def test_absolute_build_path_is_refused(self):
        record = valid_record()
        record["arms"]["final"]["effective_compile_options"]["src/db_cpu.c"][1] = (
            "-I" + "/" + "Users" + "/private/dreamblast/include")
        self.assert_refused(record, "compile options expose an absolute path")

    def test_wrong_work_count_is_refused(self):
        record = valid_record()
        record["workloads"]["diagnostic-branch"]["pairs"][0]["samples"]["baseline"]["retired"] -= 1
        self.assert_refused(record, "sample work count differs")

    def test_wrong_sample_workload_is_refused(self):
        record = valid_record()
        record["workloads"]["diagnostic-branch"]["pairs"][0]["samples"]["baseline"]["workload"] = "system-forms"
        self.assert_refused(record, "sample workload identity mismatch")

    def test_too_few_pairs_is_refused(self):
        record = valid_record()
        workload = record["workloads"]["interactive-neutral"]
        workload["pairs"].pop()
        workload["pair_count"] -= 1
        workload["summary"] = {
            "baseline": {"median_seconds": 2.0, "min_seconds": 2.0,
                         "max_seconds": 2.0, "instructions_per_second": 250_000_000.0},
            "final": {"median_seconds": 1.9, "min_seconds": 1.9,
                      "max_seconds": 1.9, "instructions_per_second": 263157894.7368421},
            "time_ratio_final_over_baseline": {"median": 0.95, "min": 0.95, "max": 0.95},
            "speedup_final_over_baseline": 1.0526315789473684,
        }
        self.assert_refused(record, "pair count is below the qualification minimum")

    def test_too_few_instructions_is_refused(self):
        record = valid_record()
        record["workloads"]["diagnostic-branch"]["instructions_per_sample"] = INSTRUCTIONS - 1
        self.assert_refused(record, "work count is below the qualification minimum")

    def test_missing_workload_is_refused(self):
        record = valid_record()
        del record["workloads"]["system-forms"]
        self.assert_refused(record, "workload inventory differs")

    def test_malformed_duration_is_refused(self):
        record = valid_record()
        record["workloads"]["system-forms"]["pairs"][0]["samples"]["final"]["seconds"] = float("nan")
        self.assert_refused(record, "non-finite JSON constant")

    def test_zero_duration_is_refused(self):
        record = valid_record()
        record["workloads"]["system-forms"]["pairs"][0]["samples"]["baseline"]["seconds"] = 0
        self.assert_refused(record, "sample duration must be positive")

    def test_unrepresentable_duration_is_refused(self):
        record = valid_record()
        record["workloads"]["system-forms"]["pairs"][0]["samples"]["baseline"]["seconds"] = 10 ** 400
        self.assert_refused(record, "sample duration must be a finite number")

    def test_binary_identity_mismatch_is_refused(self):
        record = valid_record()
        record["workloads"]["diagnostic-branch"]["pairs"][0]["samples"]["final"]["binary_sha256"] = "e" * 64
        self.assert_refused(record, "sample binary hash mismatch")

    def test_trial_cannot_be_promoted_to_qualification(self):
        record = valid_record()
        record["status"] = "trial"
        self.assert_refused(record, "trial or foreign record cannot be qualified")

    def test_workload_driver_source_mismatch_is_refused(self):
        record = valid_record()
        record["arms"]["final"]["throughput_source_sha256"] = "f" * 64
        self.assert_refused(record, "throughput workload driver sources differ")

    def test_generator_mismatch_is_refused(self):
        record = valid_record()
        record["arms"]["final"]["generator"] = "Ninja"
        self.assert_refused(record, "same compiler and generator")

    def test_compile_path_normalization_preserves_switches(self):
        throughput = runpy.run_path(str(DRIVER))
        build = ROOT / "build-p18/throughput-trial"
        source_file = ROOT / "src/dreamblast.c"
        prefix_map = "-fdebug-prefix-map=" + str(ROOT) + "=" + str(build)
        row = {"directory": str(build), "arguments": ["/usr/bin/cc", prefix_map, "-o", "object.o", "-MT", "dep-target",
                                                          "-MQ", "quoted-target", "-MF", "deps.d", "-c",
                                                          str(source_file)]}
        result = throughput["_normalized_compile_options"](row, ROOT, build, source_file)
        self.assertEqual(result, ["<COMPILER>", "-fdebug-prefix-map=<SOURCE_ROOT>=<BUILD_ROOT>",
                                  "-o", "<OUTPUT>", "-MT", "<DEPENDENCY_TARGET>",
                                  "-MQ", "<DEPENDENCY_TARGET>", "-MF", "<DEPENDENCY_FILE>",
                                  "-c", "<INPUT>"])

    def test_unknown_absolute_option_path_is_refused(self):
        throughput = runpy.run_path(str(DRIVER))
        build = ROOT / "build-p18/throughput-trial"
        source_file = ROOT / "src/dreamblast.c"
        private = "/" + "private" + "/workspace"
        row = {"directory": str(build), "arguments": ["/usr/bin/cc", "-fdebug-prefix-map=" + private + "=.",
                                                          "-o", "object.o", "-c", str(source_file)]}
        with self.assertRaisesRegex(throughput["Refusal"], "absolute path in an option"):
            throughput["_normalized_compile_options"](row, ROOT, build, source_file)

    def test_oversized_record_is_bounded_before_reading(self):
        throughput = runpy.run_path(str(DRIVER))
        with tempfile.TemporaryDirectory(prefix="throughput-large-record-") as directory:
            path = Path(directory) / "oversized.json"
            path.write_bytes(b" " * (8 * 1024 * 1024 + 1))
            with self.assertRaisesRegex(throughput["Refusal"], "exceeds its size bound"):
                throughput["validate_record_command"](path)

    def test_last_optimization_flag_controls_release_validation(self):
        record = valid_record()
        for arm in record["arms"].values():
            for argv in arm["effective_compile_options"].values():
                argv.append("-O0")
        self.assert_refused(record, "do not establish C17 Release optimization")

    def test_ratio_direction_is_final_seconds_over_baseline_seconds(self):
        record = valid_record()
        summary = record["workloads"]["diagnostic-branch"]["summary"]
        self.assertEqual(summary["time_ratio_final_over_baseline"]["median"], 0.95)
        self.assertAlmostEqual(summary["speedup_final_over_baseline"], 1.0 / 0.95)
        summary["speedup_final_over_baseline"] = 0.95
        self.assert_refused(record, "summary does not match raw paired samples")

    def test_baseline_arm_must_be_the_pinned_commit(self):
        record = valid_record()
        record["arms"]["baseline"]["git_commit"] = "3" * 40
        self.assert_refused(record, "baseline arm is not the pinned baseline commit")

    def test_baseline_arm_must_be_the_pinned_build_identity(self):
        record = valid_record()
        record["arms"]["baseline"]["build_identity"] = "dreamblast-" + "a" * 64
        for workload in record["workloads"].values():
            for pair in workload["pairs"]:
                pair["samples"]["baseline"]["build_identity"] = "dreamblast-" + "a" * 64
        self.assert_refused(record, "baseline arm is not the pinned baseline build identity")


class SingleArmRecordTests(unittest.TestCase):
    def validate(self, record):
        with tempfile.TemporaryDirectory(prefix="throughput-single-") as directory:
            path = Path(directory) / "record.json"
            path.write_text(json.dumps(record) + "\n", encoding="utf-8")
            return subprocess.run([sys.executable, "-I", str(DRIVER), "--validate-record", str(path)],
                                  cwd=ROOT, capture_output=True, text=True, timeout=15)

    def assert_refused(self, record, expected):
        result = self.validate(record)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn(expected, result.stderr)

    def test_complete_single_arm_record_is_accepted(self):
        result = self.validate(valid_single_arm_record())
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("PASS: throughput single-arm record", result.stdout)

    def test_missing_real_time_factor_is_refused(self):
        record = valid_single_arm_record()
        del record["workloads"]["diagnostic-branch"]["samples"][0]["real_time_factor"]
        self.assert_refused(record, "sample fields differ")

    def test_zero_real_time_factor_is_refused(self):
        record = valid_single_arm_record()
        record["workloads"]["diagnostic-branch"]["samples"][0]["real_time_factor"] = 0
        self.assert_refused(record, "real_time_factor is outside its allowed range")

    def test_non_finite_real_time_factor_is_refused(self):
        record = valid_single_arm_record()
        record["workloads"]["diagnostic-branch"]["samples"][0]["real_time_factor"] = 10 ** 400
        self.assert_refused(record, "real_time_factor must be a finite number")

    def test_missing_cpu_seconds_per_guest_second_is_refused(self):
        record = valid_single_arm_record()
        del record["workloads"]["system-forms"]["samples"][1]["cpu_seconds_per_guest_second"]
        self.assert_refused(record, "sample fields differ")

    def test_zero_cpu_seconds_per_guest_second_is_refused(self):
        record = valid_single_arm_record()
        record["workloads"]["system-forms"]["samples"][1]["cpu_seconds_per_guest_second"] = 0
        self.assert_refused(record, "cpu_seconds_per_guest_second is outside its allowed range")

    def test_missing_hash_is_refused(self):
        record = valid_single_arm_record()
        del record["workloads"]["interactive-neutral"]["samples"][2]["final_state_hash"]
        self.assert_refused(record, "sample fields differ")

    def test_malformed_hash_is_refused(self):
        record = valid_single_arm_record()
        record["workloads"]["interactive-neutral"]["samples"][2]["final_state_hash"] = "not-a-hash"
        self.assert_refused(record, "final_state_hash is missing or malformed")

    def test_all_zero_hash_is_refused(self):
        record = valid_single_arm_record()
        for sample in record["workloads"]["interactive-neutral"]["samples"]:
            sample["final_state_hash"] = "0000000000000000"
        record["workloads"]["interactive-neutral"]["summary"]["final_state_hash"] = "0000000000000000"
        self.assert_refused(record, "final_state_hash is the all-zero sentinel")

    def test_hash_differing_within_a_workload_is_refused(self):
        record = valid_single_arm_record()
        record["workloads"]["diagnostic-branch"]["samples"][1]["final_state_hash"] = "fedcba9876543210"
        self.assert_refused(record, "final_state_hash differs within a workload")

    def test_real_time_factor_that_does_not_match_is_refused(self):
        record = valid_single_arm_record()
        record["workloads"]["diagnostic-branch"]["samples"][0]["real_time_factor"] = 1.5
        self.assert_refused(record, "real_time_factor does not match retired and seconds")

    def test_cpu_seconds_that_does_not_match_is_refused(self):
        record = valid_single_arm_record()
        record["workloads"]["diagnostic-branch"]["samples"][0]["cpu_seconds_per_guest_second"] = 0.9
        self.assert_refused(record, "cpu_seconds_per_guest_second does not match retired and seconds")

    def test_summary_mismatch_is_refused(self):
        record = valid_single_arm_record()
        record["workloads"]["system-forms"]["summary"]["median_seconds"] = 2.1
        self.assert_refused(record, "summary does not match raw single-arm samples")


class SampleDispatchTests(unittest.TestCase):
    IDENTITY = "dreamblast-" + "a" * 64

    def invoke(self, record, **kwargs):
        completed = mock.Mock(returncode=0, stderr="", stdout=json.dumps(record))
        with mock.patch("subprocess.run", return_value=completed):
            return _PINS["sample"]("driver", self.IDENTITY, "diagnostic-branch", INSTRUCTIONS, None, **kwargs)

    def line(self, schema, hash_value=None):
        record = {"schema": schema, "workload": "diagnostic-branch", "build_identity": self.IDENTITY,
                  "api_revision": _PINS["helpers"]["API_REVISION"], "instructions": INSTRUCTIONS,
                  "calls": 500, "retired": INSTRUCTIONS}
        if hash_value is not None:
            record["final_state_hash"] = hash_value
        return record

    def test_schema_one_line_is_accepted_without_requiring_a_hash(self):
        seconds = self.invoke(self.line(1))
        self.assertIsInstance(seconds, float)
        self.assertGreater(seconds, 0)

    def test_schema_one_line_is_refused_when_a_hash_is_required(self):
        with self.assertRaisesRegex(_PINS["Refusal"], "did not report a final-state hash"):
            self.invoke(self.line(1), require_hash=True)

    def test_schema_two_line_is_accepted_when_a_hash_is_required(self):
        record = self.invoke(self.line(2, "0123456789abcdef"), include_record=True, require_hash=True)
        self.assertEqual(record["final_state_hash"], "0123456789abcdef")

    def test_schema_two_line_with_a_malformed_hash_is_refused(self):
        with self.assertRaisesRegex(_PINS["Refusal"], "different identity or work"):
            self.invoke(self.line(2, "not-a-hash"))


class ToolHygieneTests(unittest.TestCase):
    def test_no_dict_display_repeats_a_constant_key(self):
        for relative in ("tools/linux_portable.py", "tools/throughput.py"):
            tree = ast.parse((ROOT / relative).read_text(encoding="utf-8"))
            for node in ast.walk(tree):
                if isinstance(node, ast.Dict):
                    keys = [key.value for key in node.keys if isinstance(key, ast.Constant)]
                    repeated = sorted({key for key in keys if keys.count(key) > 1}, key=repr)
                    self.assertEqual(repeated, [], "%s line %d repeats %r" % (relative, node.lineno, repeated))

    def test_git_failure_is_a_refusal_not_empty_text(self):
        throughput = runpy.run_path(str(DRIVER))
        self.assertEqual(throughput["git"]("rev-parse", "--is-inside-work-tree"), "true")
        with self.assertRaisesRegex(throughput["Refusal"], "git rev-parse failed"):
            throughput["git"]("rev-parse", "--verify", "refs/heads/no-such-branch-for-this-control")

    def test_interrupted_write_leaves_no_partial_output(self):
        throughput = runpy.run_path(str(DRIVER))
        with tempfile.TemporaryDirectory(prefix="throughput-atomic-") as directory:
            target = Path(directory) / "record.json"
            throughput["write_atomic"](target, "old\n")
            self.assertEqual(target.read_text(), "old\n")
            with mock.patch("os.replace", side_effect=OSError("interrupted")):
                with self.assertRaises(OSError):
                    throughput["write_atomic"](target, "new content\n")
            self.assertEqual(target.read_text(), "old\n")
            self.assertEqual(sorted(path.name for path in Path(directory).iterdir()), ["record.json"])
            blocked = Path(directory) / "blocked"
            blocked.mkdir()
            with self.assertRaises(OSError):
                throughput["write_atomic"](blocked, "x")
            self.assertEqual(sorted(path.name for path in Path(directory).iterdir()), ["blocked", "record.json"])

    def test_ledger_pins_sit_on_their_own_lines_and_parse_unchanged(self):
        source = (ROOT / "tools/verification.py").read_text(encoding="utf-8")
        tree = ast.parse(source)
        node = next(item.value for item in tree.body if isinstance(item, ast.Assign) and
                    any(isinstance(target, ast.Name) and target.id == "LEDGER_PINS" for target in item.targets))
        starts = [element.lineno for element in node.elts]
        self.assertEqual(len(starts), len(set(starts)), "two pins share a source line")
        for earlier, later in zip(node.elts, node.elts[1:]):
            self.assertLess(earlier.end_lineno, later.lineno)
        loaded = runpy.run_path(str(ROOT / "tools/verification.py"))["LEDGER_PINS"]
        self.assertEqual(tuple(ast.literal_eval(element) for element in node.elts), loaded)
        for digest, count, reason in loaded:
            self.assertRegex(digest, "^[0-9a-f]{64}$")
            self.assertIsInstance(count, int)
            self.assertTrue(reason)


HOST_BUDGET_PATH = ROOT / "tools/host_budget.py"
CORE_SOURCE = ROOT / "tools/libretro/dreamblast_libretro.c"
EXPECTED_CONSTANTS = {
    "DB_LIBRETRO_SLICE_WORK": 65536,
    "DB_LIBRETRO_MAX_SLICES": 6,
    "DB_LIBRETRO_FRAME_NS": 16666666,
    "DB_LIBRETRO_STALL_CAP_NS": 100000000,
}


def host_budget_report():
    """A passing disc-stage report with a finite run median and a zero terminal median."""
    return {"status": "passed", "stage": "disc", "seed": 7,
            "terminal_work": {"run_seconds": 0.0025, "terminal_seconds": 0.0}}


class HostBudgetTests(unittest.TestCase):
    def setUp(self):
        self.tool = runpy.run_path(str(HOST_BUDGET_PATH))
        self.source = CORE_SOURCE.read_text(encoding="utf-8")

    def record(self):
        return self.tool["build_record"](host_budget_report(), self.source, "Linux-test", "x86_64")

    def assert_refused(self, record, expected, source_text=None):
        with self.assertRaisesRegex(self.tool["Refusal"], expected):
            self.tool["check_record"](record, source_text or self.source)

    def test_constants_parse_from_the_source(self):
        self.assertEqual(self.tool["parse_constants"](self.source), EXPECTED_CONSTANTS)

    def test_a_changed_source_constant_is_parsed_and_refused(self):
        changed = self.source.replace("DB_LIBRETRO_MAX_SLICES 6U", "DB_LIBRETRO_MAX_SLICES 7U")
        self.assertNotEqual(changed, self.source)
        self.assertEqual(self.tool["parse_constants"](changed)["DB_LIBRETRO_MAX_SLICES"], 7)
        self.assert_refused(self.record(), "constants differ from the source", changed)

    def test_a_changed_frame_constant_is_refused(self):
        record = self.record()
        record["constants"]["DB_LIBRETRO_FRAME_NS"] = 16666667
        self.assert_refused(record, "constants differ from the source")

    def test_wrong_derived_work_is_refused(self):
        record = self.record()
        record["guest_instructions_per_frame"] = 393215
        self.assert_refused(record, "guest instructions per frame differ")

    def test_a_non_unchanged_status_is_refused(self):
        record = self.record()
        record["status"] = "retuned"
        self.assert_refused(record, "status must be unchanged")

    def test_a_report_without_terminal_work_is_refused(self):
        report = host_budget_report()
        del report["terminal_work"]
        with self.assertRaisesRegex(self.tool["Refusal"], "lacks terminal_work"):
            self.tool["build_record"](report, self.source, "Linux-test", "x86_64")

    def test_a_non_passing_report_is_refused(self):
        report = host_budget_report()
        report["status"] = "failed"
        with self.assertRaisesRegex(self.tool["Refusal"], "status must be passed"):
            self.tool["build_record"](report, self.source, "Linux-test", "x86_64")

    def test_a_nonfinite_run_seconds_is_refused(self):
        report = host_budget_report()
        report["terminal_work"]["run_seconds"] = float("inf")
        with self.assertRaisesRegex(self.tool["Refusal"], "run_seconds must be a finite number"):
            self.tool["build_record"](report, self.source, "Linux-test", "x86_64")

    def test_an_oversized_number_is_refused_not_raised(self):
        record = self.record()
        record["measured"]["run_seconds"] = 10 ** 400
        self.assert_refused(record, "run_seconds must be a finite number")

    def test_zero_terminal_seconds_is_accepted(self):
        record = self.record()
        self.assertEqual(record["measured"]["terminal_seconds"], 0.0)
        self.tool["check_record"](record, self.source)

    def test_complete_synthetic_record_passes_the_cli_check(self):
        with tempfile.TemporaryDirectory(prefix="host-budget-") as directory:
            path = Path(directory) / "record.json"
            path.write_text(json.dumps(self.record()) + "\n", encoding="utf-8")
            result = subprocess.run([sys.executable, "-I", str(HOST_BUDGET_PATH), "--check", str(path)],
                                    cwd=ROOT, capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("PASS: host budget record matches the source constants", result.stdout)


class CommittedRecordTests(unittest.TestCase):
    def test_the_committed_schema_3_record_validates(self):
        record = json.loads((ROOT / "docs/measurement-v3.json").read_text(encoding="utf-8"))
        result = runpy.run_path(str(DRIVER))["validate_single_arm_record"](record)
        self.assertEqual(result["workloads"], len(WORKLOADS))

    def test_the_committed_host_budget_record_matches_the_source(self):
        record = json.loads((ROOT / "docs/host-budget.json").read_text(encoding="utf-8"))
        tool = runpy.run_path(str(HOST_BUDGET_PATH))
        tool["check_record"](record, CORE_SOURCE.read_text(encoding="utf-8"))


if __name__ == "__main__":
    outcome = unittest.main(verbosity=2, exit=False).result
    if not outcome.wasSuccessful() or outcome.skipped or outcome.testsRun < 1:
        raise SystemExit(1)
    print("PASS: throughput_contract tests=%d" % outcome.testsRun)
