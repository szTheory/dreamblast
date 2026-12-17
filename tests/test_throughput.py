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


if __name__ == "__main__":
    outcome = unittest.main(verbosity=2, exit=False).result
    if not outcome.wasSuccessful() or outcome.skipped or outcome.testsRun < 1:
        raise SystemExit(1)
    print("PASS: throughput_contract tests=%d" % outcome.testsRun)
