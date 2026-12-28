#!/usr/bin/env python3
"""Original controls for the bounded GCC torture guest protocol."""
import argparse
import copy
import importlib.util
import json
import os
import signal
import subprocess
import sys
import tempfile
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
SPEC = importlib.util.spec_from_file_location("gcc_torture", ROOT / "tools/gcc_torture.py")
if SPEC is None or SPEC.loader is None:
    raise RuntimeError("cannot load GCC torture driver")
DRIVER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(DRIVER)


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def expect(image, expected, runner, budget=64, chunk=7):
    observed = DRIVER.execute_image(runner, image, budget=budget, chunk=chunk, timeout=5)
    require(observed["outcome"] == expected,
            f"expected {expected}, got {observed.get('outcome')}: {observed}")
    return observed


def cleanup_group():
    """Darwin answers EPERM, not ESRCH, for a group holding only unreaped children."""
    real_killpg = os.killpg
    for refused in (signal.SIGTERM, signal.SIGKILL):
        answers = []

        def zombie_once(pgid, sig):
            if sig == refused and sig not in answers:
                answers.append(sig)
                raise PermissionError(1, "Operation not permitted")
            real_killpg(pgid, sig)

        with mock.patch.object(os, "killpg", zombie_once):
            try:
                DRIVER.run_child([sys.executable, "-I", "-c", "print('x' * 4096)"],
                                 cwd=ROOT, timeout=5, output_limit=16)
            except DRIVER.Refusal as error:
                require(error.reason == "harness_output_bound", "cleanup changed the refusal")
            else:
                raise AssertionError("output bound was not refused")
        require(answers == [refused], "cleanup control did not run")
    sleeper = subprocess.Popen([sys.executable, "-I", "-c", "import time; time.sleep(30)"],
                               start_new_session=True)
    try:
        with mock.patch.object(os, "killpg", side_effect=PermissionError(1, "Operation not permitted")):
            try:
                DRIVER._kill_group(sleeper, 0.05)
            except PermissionError:
                pass
            else:
                raise AssertionError("an unsignalable live group was reported as killed")
    finally:
        sleeper.kill()
        sleeper.wait()


def protocol_group(runner):
    runner = Path(runner)
    if not runner.is_absolute():
        runner = ROOT / runner
    require(runner.is_file(), "runner executable is missing")

    # SH-4 little-endian instruction bytes; expectations do not come from the runner.
    expect(bytes.fromhex("45 e1 00 e0 0b 00 09 00"), "pass", runner)
    expect(bytes.fromhex("46 e1 00 e0 0b 00 09 00"), "abort", runner)
    expect(bytes.fromhex("45 e1 01 e0 0b 00 09 00"), "exit_nonzero", runner)
    expect(bytes.fromhex("99 e1 00 e0 0b 00 09 00"), "wrong_tag", runner)
    expect(bytes.fromhex("0b 00 09 00"), "stray_return", runner)
    expect(bytes.fromhex("00 c3"), "trap", runner)
    expect(bytes.fromhex("ff ff"), "unsupported:0xffff", runner)
    expect(bytes.fromhex("12 60"), "guest_fault:load", runner)
    expect(bytes.fromhex("fe af 09 00"), "budget", runner, budget=16, chunk=3)

    bad = DRIVER.run_child([sys.executable, "-I", "-c", "print('not-json')"],
                           cwd=ROOT, timeout=2, output_limit=128)
    try:
        DRIVER.decode_protocol(bad, expected={"image_bytes": 1, "budget": 1, "chunk": 1})
    except DRIVER.Refusal as error:
        require(error.reason == "bad_protocol", "malformed output got the wrong classification")
    else:
        raise AssertionError("malformed output was accepted")

    cleanup_group()

    missing = ROOT / "build-p18/gcc/no-such-image.bin"
    refused = DRIVER.run_child([runner, "--image", missing, "--size", "1", "--budget", "1", "--chunk", "1"],
                               cwd=ROOT, timeout=2, output_limit=128)
    try:
        DRIVER.decode_protocol(refused, expected={"image_bytes": 1, "budget": 1, "chunk": 1})
    except DRIVER.Refusal as error:
        require(error.reason == "harness_refusal", "runner refusal got the wrong classification")
    else:
        raise AssertionError("runner refusal was accepted")

    python = sys.executable
    try:
        DRIVER.run_child([python, "-I", "-c", "import time; time.sleep(10)"],
                         cwd=ROOT, timeout=0.1, output_limit=128)
    except DRIVER.Refusal as error:
        require(error.reason == "harness_timeout", "timeout got the wrong classification")
    else:
        raise AssertionError("timed child was accepted")

    try:
        DRIVER.run_child([python, "-I", "-c", "print('x' * 4096)"],
                         cwd=ROOT, timeout=2, output_limit=128)
    except DRIVER.Refusal as error:
        require(error.reason == "harness_output_bound", "output overflow got the wrong classification")
    else:
        raise AssertionError("oversized output was accepted")

    print("PASS: gcc_torture protocol original return and failure controls")
    print("PASS: gcc_torture protocol malformed, timeout and output-bound controls")


def directives_group():
    cases = 0

    def policy(text, level="os"):
        nonlocal cases
        cases += 1
        return DRIVER.directive_policy(text.encode(), level, "sh-elf")

    nested = policy('/* { dg-options { "-fwrapv" } } */')
    require(nested["skip"] is None and nested["flags"] == ["-fwrapv"],
            "nested Tcl option list was not parsed as data")
    selected = policy('/* { dg-options "-fwrapv" { target { sh*-elf } } } */')
    require(selected["skip"] is None and selected["flags"] == ["-fwrapv"],
            "nested target selector did not match the admitted triplet")
    target_skip = policy('/* { dg-do run { target { arm*-*-* } } } */')
    require(target_skip["skip"] == "directive:target_mismatch", "non-target selector was not skipped")
    skip_if = policy('/* { dg-skip-if "" { target { sh*-elf } } { "-O0" } { "" } } */', "o0")
    require(skip_if["skip"] == "directive:skip_if", "nested skip-if option list was misread")
    skip_os_filter = policy('/* { dg-skip-if "memory bound" { target { sh*-elf } } { "*" } { "-Os" } } */')
    require(skip_os_filter["skip"] is None,
            "skip-if exclusion did not apply to the selected optimization option")
    skip_o0_filter = policy('/* { dg-skip-if "memory bound" { target { sh*-elf } } { "*" } { "-Os" } } */', "o0")
    require(skip_o0_filter["skip"] == "directive:skip_if",
            "skip-if inclusion pattern did not match the selected optimization option")
    xfail = policy('/* { dg-xfail-run-if "known" { target { sh*-elf } } } */')
    require(xfail["expected_failure"], "run xfail selector was not recorded")
    xfail_non_target = policy('/* { dg-xfail-if "platform issue" { target nvptx-*-* } } */')
    require(not xfail_non_target["expected_failure"], "nonmatching xfail target was applied")
    xfail_os_filter = policy('/* { dg-xfail-if "known" { target { sh*-elf } } { "*" } { "-Os" } } */')
    require(not xfail_os_filter["expected_failure"],
            "xfail exclusion did not apply to the selected optimization option")
    xfail_o0_filter = policy('/* { dg-xfail-if "known" { target { sh*-elf } } { "*" } { "-Os" } } */', "o0")
    require(xfail_o0_filter["expected_failure"],
            "xfail inclusion pattern did not match the selected optimization option")
    extra_skip_condition = policy('/* { dg-skip-if "unsupported form" { target { sh*-elf } } "" "" "" } */')
    require(extra_skip_condition["skip"] == "unhandled_directive:dg-skip-if",
            "extra skip-if conditions were silently ignored")
    alias_requirement = policy('/* { dg-require-alias "" } */')
    require(alias_requirement["skip"] is None, "empty alias requirement was rejected")
    freestanding_requirement = policy('/* { dg-require-effective-target freestanding } */')
    require(freestanding_requirement["skip"] == "directive:requires_freestanding",
            "freestanding target capability was not resolved from GCC's target contract")
    freestanding_skip = policy('/* { dg-skip-if "hosted only" { target freestanding } { "*" } { "" } } */')
    require(freestanding_skip["skip"] is None,
            "freestanding skip selector was incorrectly applied to the admitted target")
    size_requirement = policy('/* { dg-require-effective-target size20plus } */')
    require(size_requirement["skip"] is None,
            "size20plus capability did not reflect the SH target's 32-bit object model")
    timeout = policy('/* { dg-timeout-factor 8 } */')
    require(timeout["factor"] == 8, "recognized timeout factor was not applied")
    over_timeout = policy('/* { dg-timeout-factor 9 } */')
    require(over_timeout["skip"] == "directive:timeout_factor_outside_bound",
            "unbounded timeout factor was accepted")
    stack_options = policy('/* { dg-add-options stack_size } */')
    require(stack_options["flags"] == ["-DSTACK_SIZE=65536"], "stack-size feature mapping changed")
    stack_requirement = policy('/* { dg-require-stack-size { 100000 * 4 + 1024 } } */')
    require(stack_requirement["skip"] == "directive:requires_stack_size",
            "bounded stack expression did not use the declared reserve")
    unknown = policy('/* { dg-final { scan-assembler "danger" } } */')
    require(unknown["skip"] == "unhandled_directive:dg-final", "unknown directive was not named")
    plugin = policy('/* { dg-options "-fplugin=/tmp/unsafe.so" } */')
    require(plugin["skip"] == "directive:option_outside_closed_set" and not plugin["flags"],
            "plugin option escaped the closed flag set")
    linker = policy('/* { dg-options "-Wl,-T,/tmp/unsafe.ld" } */')
    require(linker["skip"] == "directive:option_outside_closed_set" and not linker["flags"],
            "linker output or script option was forwarded")
    conflicting = policy('/* { dg-options "-O2" } */')
    require(conflicting["skip"] == "directive:conflicting_optimization",
            "conflicting optimization level was forwarded")
    malformed = policy('/* { dg-options { "-fwrapv" }')
    require(malformed["skip"] == "unhandled_directive:malformed", "malformed Tcl did not skip safely")
    string_literal = policy('const char *s = "{ dg-options \\"-fplugin=/tmp/x\\" }";')
    require(string_literal["skip"] is None and not string_literal["flags"],
            "directive-shaped source text outside a comment was interpreted")
    require(cases == 25, "directive control count changed")
    print("PASS: gcc_torture directives controls=%d/25 nested lists, selectors and closed options" % cases)


def stubs_group(native, cc):
    native = Path(native)
    if not native.is_absolute():
        native = ROOT / native
    require(native.is_file(), "native stub control executable is missing")
    result = DRIVER.run_child([native], cwd=ROOT, timeout=5, output_limit=4096)
    require(result.returncode == 0, "original memory and string stubs failed native semantic controls")

    source = ROOT / "tests/fixtures/sh4/torture_stubs.c"
    original = source.read_bytes()
    needle = b"return (int)a[i] - (int)b[i];"
    require(original.count(needle) == 1, "memcmp mutation anchor changed")
    mutated = original.replace(needle, b"return 0;", 1)
    with tempfile.TemporaryDirectory(prefix="gcc-stub-mutant-") as temp_name:
        temp = Path(temp_name)
        bad = temp / "mutant.c"
        binary = temp / "mutant-stubs"
        bad.write_bytes(mutated)
        compiled = DRIVER.run_child([cc, "-std=c17", "-Wall", "-Wextra", "-Werror", "-fno-builtin",
                                     "-I", DRIVER.PROJECT_INCLUDE_ROOT,
                                     ROOT / "tests/test_gcc_torture_stubs.c", bad, "-o", binary],
                                    cwd=ROOT, timeout=10, output_limit=8192)
        require(compiled.returncode == 0, "incorrect memcmp mutant did not compile")
        observed = DRIVER.run_child([binary], cwd=ROOT, timeout=5, output_limit=4096)
        require(observed.returncode != 0, "incorrect memcmp behavior passed the canary controls")
    print("PASS: gcc_torture stubs native controls=12/12 memcmp-mutant=rejected")


def _synthetic_record():
    levels = {}
    for level in ("os", "o0"):
        case = {"name": "synthetic-pass.c", "level": level,
                "source_inputs": {"gcc/testsuite/synthetic-pass.c": {"bytes": 7, "sha256": "a" * 64}},
                "missing_includes": [],
                "policy": {"flags": [], "timeout_factor": 1, "expected_failure": False},
                "status": "passed", "outcome": "pass",
                "execution": {"budget": 100000000, "chunk": 65536, "run_calls": 1,
                              "retired": 9, "outcome": "pass", "core_identity": "synthetic-core",
                              "state": {"stop": "program_return", "pc": 0xfffffff0,
                                        "fault_address": 0, "fault_opcode_address": None,
                                        "fault_opcode": None, "gpr": [0] * 16, "t": 0,
                                        "pending_branch": 0, "branch_target": 0}},
                "repeat": {"budget": 100000000, "chunk": 262144, "run_calls": 1,
                           "retired": 9, "outcome": "pass", "core_identity": "synthetic-core",
                           "state": {"stop": "program_return", "pc": 0xfffffff0,
                                     "fault_address": 0, "fault_opcode_address": None,
                                     "fault_opcode": None, "gpr": [0] * 16, "t": 0,
                                     "pending_branch": 0, "branch_target": 0}}}
        levels[level] = {"cases": [case], "summary": DRIVER._summary_for([case])}
    return {"schema": 1, "status": "observed_complete", "archive": {"name": "synthetic"},
            "toolchain": {"gcc": "synthetic"}, "target": "sh-elf", "profile": "synthetic-profile",
            "lane": {"test": "invented"}, "project_inputs": {"driver": "synthetic"},
            "host_runner": {"sha256": "b" * 64}, "core_identity": "synthetic-core",
            "repeat_validation": "passed",
            "controls": [{"name": "synthetic-stub", "expected": "pass", "outcome": "pass"}],
            "levels": levels}


def manifest_group():
    record = _synthetic_record()
    manifest = DRIVER._manifest_from_record(record)
    accepted = DRIVER.check_record_data(record, manifest)
    require(accepted["pass_floor_os"] == 1 and accepted["pass_floor_o0"] == 1,
            "synthetic first-pass floor was not derived from observations")

    changed = copy.deepcopy(record)
    changed["levels"]["os"]["cases"][0]["source_inputs"]["gcc/testsuite/synthetic-pass.c"]["sha256"] = "c" * 64
    _must_refuse(changed, manifest, "changed source identity")

    missing = copy.deepcopy(record)
    missing["levels"]["o0"]["cases"].clear()
    _must_refuse(missing, manifest, "missing case")

    mutant = copy.deepcopy(record)
    case = mutant["levels"]["os"]["cases"][0]
    case["status"] = "failed"
    case["outcome"] = "unsupported:0x0009"
    mutant["levels"]["os"]["summary"] = DRIVER._summary_for([case])
    require(mutant["levels"]["os"]["summary"]["passed"] < manifest["levels"]["os"]["pass_floor"],
            "decoder mutant did not lower the observed pass count")
    _must_refuse(mutant, manifest, "behavior-changing guest judgment")

    extra_pass = copy.deepcopy(record)
    extra_pass["levels"]["o0"]["cases"][0]["outcome"] = "unexpected_pass"
    _must_refuse(extra_pass, manifest, "unexpected pass")

    conflict_record = copy.deepcopy(record)
    conflict_record["repeat_validation"] = "passed_with_budget_conflicts"
    for level in ("os", "o0"):
        conflict_case = copy.deepcopy(conflict_record["levels"][level]["cases"][0])
        conflict_case["name"] = "synthetic-pass-z.c"
        conflict_case["source_inputs"] = {"gcc/testsuite/synthetic-pass-z.c":
                                           {"bytes": 9, "sha256": "d" * 64}}
        conflict_case["status"] = "failed"
        conflict_case["outcome"] = "repeat_budget_conflict"
        conflict_case["execution"] = {"budget": 100000000, "retired": 26000000,
                                       "chunk": 65536, "outcome": "pass"}
        conflict_case.pop("repeat", None)
        conflict_record["levels"][level]["cases"].append(conflict_case)
        conflict_record["levels"][level]["summary"] = DRIVER._summary_for(
            conflict_record["levels"][level]["cases"])
    conflict_manifest = DRIVER._manifest_from_record(conflict_record)
    conflict_check = DRIVER.check_record_data(conflict_record, conflict_manifest)
    require(conflict_check["pass_floor_os"] == 1 and conflict_check["pass_floor_o0"] == 1,
            "repeat-budget conflicts were counted as passing cases")

    disagreement = copy.deepcopy(record)
    disagreement["levels"]["os"]["cases"][0]["repeat"]["state"]["pc"] = 0x8c010002
    _must_refuse(disagreement, manifest, "different repeated exposed state")
    print("PASS: gcc_torture manifest controls=6/6 drift, omissions, budget conflict and mutant accounted")


def _must_refuse(record, manifest, label):
    try:
        DRIVER.check_record_data(record, manifest)
    except DRIVER.Refusal:
        return
    raise AssertionError(label + " was accepted")


def portable_contract_group(runner, native_stubs, cc):
    protocol_group(runner)
    directives_group()
    stubs_group(native_stubs, cc)
    manifest_group()
    print("PASS: gcc_torture_contract controls=4/4 rejected")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--group", choices=("protocol", "directives", "stubs", "manifest", "portable_contract"), required=True)
    parser.add_argument("--runner")
    parser.add_argument("--native-stubs")
    parser.add_argument("--cc")
    args = parser.parse_args()
    if args.group == "protocol":
        require(args.runner, "--runner is required for protocol controls")
        protocol_group(args.runner)
    elif args.group == "directives":
        directives_group()
    elif args.group == "stubs":
        require(args.native_stubs and args.cc, "--native-stubs and --cc are required for stub controls")
        stubs_group(args.native_stubs, args.cc)
    elif args.group == "manifest":
        manifest_group()
    else:
        require(args.runner and args.native_stubs and args.cc,
                "portable_contract requires runner, native stubs and host compiler")
        portable_contract_group(args.runner, args.native_stubs, args.cc)


if __name__ == "__main__":
    main()
