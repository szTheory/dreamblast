#!/usr/bin/env python3
"""Write a Markdown CTest JUnit summary for the GitHub job step summary.

Standard library only. Reads one CTest ``--output-junit`` file and prints a
heading, the total/passed/failed/skipped/error counts, the total seconds and the
five slowest test cases. It never prints an absolute path, a workspace locator
or captured test output.

A missing, empty or unreadable report prints one placeholder line and exits 0 so
an ``if: always()`` summary step cannot turn a real CTest failure into a
different failure or mask it.
"""

import os
import sys
import xml.etree.ElementTree as ET


NO_REPORT = "_No JUnit report was produced._"
SLOWEST = 5


def _seconds(value):
    try:
        seconds = float(value)
    except (TypeError, ValueError):
        return 0.0
    if seconds != seconds or seconds < 0:
        return 0.0
    return seconds


def _case_seconds(case):
    return _seconds(case.get("time", "0"))


def _counts(cases):
    failed = errors = skipped = 0
    for case in cases:
        if case.find("failure") is not None:
            failed += 1
        if case.find("error") is not None:
            errors += 1
        if case.find("skipped") is not None or case.find("disabled") is not None:
            skipped += 1
    total = len(cases)
    passed = total - failed - errors - skipped
    return total, passed, failed, skipped, errors


def _name(value):
    return (value or "").replace("|", "\\|")


def summarize(path):
    try:
        root = ET.parse(path).getroot()
    except (OSError, ET.ParseError):
        return None
    cases = list(root.iter("testcase"))
    if not cases:
        return None
    return cases


def render(cases, label):
    total, passed, failed, skipped, errors = _counts(cases)
    seconds = sum(_case_seconds(case) for case in cases)
    lines = [
        "### Hosted suite summary: {0}".format(label),
        "",
        "**Total:** {0} tests, {1} passed, {2} failed, {3} skipped, "
        "{4} errors in {5:.2f} s".format(
            total, passed, failed, skipped, errors, seconds),
        "",
        "#### Five slowest test cases",
        "",
        "| Test | Seconds |",
        "|------|---------|",
    ]
    slowest = sorted(
        cases, key=lambda case: (-_case_seconds(case), case.get("name") or ""))
    for case in slowest[:SLOWEST]:
        lines.append("| {0} | {1:.3f} |".format(
            _name(case.get("name")), _case_seconds(case)))
    lines.append("")
    return "\n".join(lines)


def main(argv):
    if len(argv) != 2:
        sys.stderr.write("usage: junit_summary.py <junit.xml>\n")
        return 2
    path = argv[1]
    cases = summarize(path)
    if cases is None:
        print(NO_REPORT)
        return 0
    label = os.environ.get("GITHUB_MATRIX_NAME") or os.path.splitext(
        os.path.basename(path))[0]
    print(render(cases, label))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
