"""Host-only strict verdict and evidence validation. No emulator policy shortcut."""
import hashlib
import json
import math
import os
from pathlib import Path
import re
import selectors
import signal
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

OUTPUT_LIMIT = 65536
PROFILE = 'dreamcast-direct-load-diagnostic'
HEADER = Path(__file__).resolve().parent.parent / 'include/dreamblast/dreamblast.h'
_REVISION_DEFINE = re.compile(r'^#define[ \t]+DB_API_REVISION[ \t]+UINT32_C\(([0-9]+)\)[ \t]*$', re.M)

def header_api_revision(header_text=None):
    """The API revision a fresh run must report, read from the public header (exactly one definition)."""
    if header_text is None:
        header_text = HEADER.read_text(encoding='utf-8')
    found = _REVISION_DEFINE.findall(header_text)
    if len(found) != 1:
        raise ValueError('the public header must define DB_API_REVISION exactly once, found %d' % len(found))
    return int(found[0])

API_REVISION = header_api_revision()

_PROJECT_LINE = re.compile(r'^project\(Dreamblast[ \t]+VERSION[ \t]+([0-9]+\.[0-9]+\.[0-9]+)(?=[ \t)])', re.M)

def project_version(root):
    """The one written version, read from the project line of that root's CMakeLists.txt."""
    found = _PROJECT_LINE.findall((Path(root) / 'CMakeLists.txt').read_text(encoding='utf-8'))
    if len(found) != 1:
        raise ValueError('CMakeLists.txt must state the Dreamblast project VERSION exactly once, found %d' % len(found))
    return found[0]

def release_tag(root):
    """The release tag for that version: 1.2.0 is v1.2, 1.2.3 is v1.2.3."""
    return 'v' + project_version(root).removesuffix('.0')

def verification_source_paths(source_root):
    """One bounded source definition shared by the canonical and measurement drivers."""
    root = Path(source_root)
    declared = ("CMakeLists.txt", ".github/workflows", "cmake", "include", "loader", "disc", "src", "tests", "tools", "scripts")
    paths = set()
    for relative in declared:
        candidate = root / relative
        if candidate.is_file():
            paths.add(candidate)
        elif candidate.is_dir():
            paths.update(path for path in candidate.rglob("*") if path.is_file())
    return [path for path in sorted(paths)
        if "__pycache__" not in path.parts and path.suffix != ".pyc" and path.name != ".DS_Store"]

def require_public_text(root):
    """Run that root's public-text group against the files as they are now; refuse with public_text on any failure.

    Prose is not part of the evidence identity, so every acceptance path calls this on current text instead."""
    script = Path(root) / "tests/test_evidence_contract.py"
    if not script.is_file():
        raise ValueError("public_text: the public text check is missing")
    try:
        done = subprocess.run([sys.executable, "-I", str(script), "--group", "public"],
            capture_output=True, timeout=60, cwd=str(root), check=False)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise ValueError("public_text: the public text check did not finish: " + type(error).__name__) from error
    if done.returncode != 0:
        raise ValueError("public_text: current public text fails its checks")

def core_source_paths(source_root):
    """The one derived Core and loader source set: public header, every C source and header under src/ and loader/, build recipe, package config.

    Repository-relative posix paths, sorted by name within each tree. Every list that names Core or loader inputs derives from this."""
    root = Path(source_root)
    sources = sorted(path.relative_to(root).as_posix() for path in (root / "src").iterdir()
        if path.is_file() and path.suffix in (".c", ".h"))
    loader = sorted(path.relative_to(root).as_posix() for path in (root / "loader").iterdir()
        if path.is_file() and path.suffix in (".c", ".h"))
    disc_root = root / "disc"
    disc = sorted(path.relative_to(root).as_posix() for path in disc_root.iterdir()
        if path.is_file() and path.suffix in (".c", ".h")) if disc_root.is_dir() else []
    return ["include/dreamblast/dreamblast.h"] + sources + loader + disc + ["CMakeLists.txt", "cmake/DreamblastConfig.cmake.in"]

def _uint(value, maximum=0xffffffff):
    if type(value) is not int or not 0 <= value <= maximum:
        raise ValueError('invalid unsigned field')
    return value

def _pairs(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError('duplicate JSON field')
        result[key] = value
    return result

def _bad_constant(value):
    raise ValueError('non-finite JSON constant: ' + value)

def classify(returncode, stdout, stderr, expected, budget, identity, no_progress_pc=None, revision=None):
    """Corroborate trusted runner protocol; never infer general termination."""
    if returncode not in (0, 2, 3, 4, 5):
        return {'outcome': 'harness-error', 'detail': 'unexpected-process-exit', 'returncode': returncode}
    if not stdout.strip():
        return {'outcome': 'missing-output' if returncode == 0 else 'harness-error', 'detail': 'missing-record'}
    try:
        report = json.loads(stdout, object_pairs_hook=_pairs, parse_constant=_bad_constant)
        if not isinstance(report, dict) or _uint(report['schema']) != 1:
            raise ValueError('invalid schema')
        if report['profile'] != PROFILE or _uint(report['api_revision']) != (API_REVISION if revision is None else revision):
            raise ValueError('foreign profile/API')
        if report['build_identity'] != identity:
            raise ValueError('foreign build identity')
        if returncode == 3:
            if report['status'] != 'refused' or report['stage'] not in ('arguments','file','load','run'):
                raise ValueError('inconsistent refused record')
            return {'outcome': 'refused', 'detail': report['stage'], 'report': report}
        if returncode == 5:
            if report['status'] != 'harness-failure':
                raise ValueError('inconsistent internal failure')
            return {'outcome': 'harness-error', 'detail': 'native-internal-failure', 'report': report}
        if stderr:
            raise ValueError('unexpected runner diagnostic')
        if report['work_unit'] != 'retired-instruction' or _uint(report['requested']) != budget:
            raise ValueError('wrong work declaration')
        retired = _uint(report['retired'])
        if retired > budget or _uint(report['cumulative_retired'], 0xffffffffffffffff) != retired:
            raise ValueError('impossible work')
        for field in ('mailbox','pc','r3','fault_address','branch_target'):
            _uint(report[field])
        _uint(report['opcode'], 0xffff)
        _uint(report['pending_branch'], 1)
        if _uint(report['expected']) != expected or report['expected_source'] != 'host-argument':
            raise ValueError('wrong expectation declaration')
        if not isinstance(report['fixture'], str) or not report['fixture']:
            raise ValueError('missing fixture identity')
        stop = _uint(report['stop'], 5)
        if returncode == 4:
            if stop == 0 or retired >= budget or report['status'] != 'guest-stop':
                raise ValueError('inconsistent guest stop')
            return {'outcome': 'guest-fault', 'detail': str(stop), 'report': report}
        if stop != 0 or retired != budget:
            raise ValueError('inconsistent budget stop')
        if returncode == 0:
            if report['status'] != 'match' or report['mailbox'] != expected:
                raise ValueError('false semantic success')
            return {'outcome': 'passed', 'report': report}
        if report['status'] != 'mismatch' or report['mailbox'] == expected:
            raise ValueError('false mismatch')
        if report['mailbox'] == 0:
            if no_progress_pc is not None and report['pc'] == no_progress_pc and report['pending_branch'] == 0 and report['branch_target'] == 0 and retired > 0:
                return {'outcome': 'no-progress', 'detail': 'declared-loop-boundary-without-mailbox', 'report': report}
            return {'outcome': 'missing-output', 'detail': 'required-mailbox-absent-at-budget', 'report': report}
        return {'outcome': 'semantic-mismatch', 'report': report}
    except (ValueError, KeyError, TypeError, RecursionError) as error:
        return {'outcome': 'harness-error', 'detail': 'invalid-record: ' + str(error)}

def kill_group(pgid, reap=None, timeout=2.0):
    """SIGKILL an owned process group.

    Darwin answers EPERM, not ESRCH, while the group holds only exited, unreaped
    processes: reap ours, if we have a child there, and ask again. EPERM that
    outlasts the bound is raised, so a live process that cannot be signalled is
    never reported as killed."""
    deadline = time.monotonic() + timeout
    while True:
        try:
            os.killpg(pgid, signal.SIGKILL)
            return
        except ProcessLookupError:
            return
        except PermissionError:
            if reap is not None:
                reap()
            if time.monotonic() >= deadline:
                raise
            time.sleep(0.01)


def kill_owned_group(process, timeout=2.0):
    """SIGKILL the group this child leads, under the same guarantee."""
    kill_group(process.pid, process.poll, timeout)


def evaluate(command, expected, budget, identity, timeout=5.0, no_progress_pc=None):
    """POSIX owned-child runner with combined output and monotonic wall bounds."""
    try:
        _uint(expected); _uint(budget)
        if budget > 1000000:
            return {'outcome': 'refused', 'detail': 'host-budget-bound'}
        if not isinstance(command, (list, tuple)) or not command or not all(isinstance(arg, str) for arg in command):
            raise ValueError('invalid command')
        if not isinstance(identity, str) or not identity or not math.isfinite(timeout) or not 0 < timeout <= 30:
            raise ValueError('invalid harness request')
        if os.name != 'posix':
            raise ValueError('host process collector is qualified only on POSIX')
    except (ValueError, TypeError):
        return {'outcome': 'harness-error', 'detail': 'invalid-harness-request'}
    process = None
    streams = []
    output = {'stdout': bytearray(), 'stderr': bytearray()}
    deadline = time.monotonic() + timeout
    def terminate():
        kill_owned_group(process)
        process.wait(timeout=2)
    try:
        process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, bufsize=0, start_new_session=True)
        streams = [process.stdout, process.stderr]
        with selectors.DefaultSelector() as selector:
            selector.register(process.stdout, selectors.EVENT_READ, 'stdout')
            selector.register(process.stderr, selectors.EVENT_READ, 'stderr')
            while selector.get_map():
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    terminate()
                    return {'outcome': 'timeout', 'detail': 'host-deadline'}
                for key, _ in selector.select(remaining):
                    size = sum(len(value) for value in output.values())
                    chunk = os.read(key.fd, min(4096, OUTPUT_LIMIT - size + 1))
                    if not chunk:
                        selector.unregister(key.fileobj)
                        key.fileobj.close()
                    else:
                        output[key.data].extend(chunk)
                        if sum(len(value) for value in output.values()) > OUTPUT_LIMIT:
                            terminate()
                            return {'outcome': 'harness-error', 'detail': 'output-limit'}
            try:
                process.wait(timeout=max(0, deadline-time.monotonic()))
            except subprocess.TimeoutExpired:
                terminate()
                return {'outcome': 'timeout', 'detail': 'host-deadline'}
        stdout = output['stdout'].decode('utf-8')
        stderr = output['stderr'].decode('utf-8')
        verdict = classify(process.returncode, stdout, stderr, expected, budget, identity, no_progress_pc)
        if stderr:
            verdict['diagnostic_stderr'] = stderr
        return verdict
    except (OSError, UnicodeError, subprocess.TimeoutExpired) as error:
        return {'outcome': 'harness-error', 'detail': type(error).__name__}
    finally:
        if process is not None and process.poll() is None:
            terminate()
        for stream in streams:
            stream.close()

def validate_inventory(document, required):
    if not isinstance(document, dict):
        raise ValueError('invalid inventory document shape')
    tests = document.get('tests')
    if not isinstance(tests, list) or not tests or not required or len(required) != len(set(required)):
        raise ValueError('empty/invalid required inventory')
    names = []
    for test in tests:
        if not isinstance(test, dict) or not isinstance(test.get('properties', []), list):
            raise ValueError('invalid inventory test shape')
        name = test['name']
        if not isinstance(name, str) or not name or name in names:
            raise ValueError('duplicate/invalid test')
        properties=test.get('properties', [])
        if any(not isinstance(item, dict) for item in properties):
            raise ValueError('invalid inventory property shape')
        if any(item['name'] == 'DISABLED' and item['value'] for item in properties):
            raise ValueError('disabled test: ' + name)
        names.append(name)
    if not set(required) <= set(names):
        raise ValueError('missing required tests')
    return names

TIERS = ('portable', 'full')
GUEST_EVIDENCE_KEYS = ('compiled_guest', 'interactive_guest', 'paced_guest', 'float_guest')

def validate_policy(policy):
    """Schema 2 inventory: required is the full list; portable and local_toolchain partition it exactly."""
    if not isinstance(policy, dict) or type(policy.get('schema')) is not int or policy['schema'] != 2:
        raise ValueError('required suite policy schema must be 2')
    arrays = {}
    for key in ('required', 'portable', 'local_toolchain'):
        value = policy.get(key)
        if not isinstance(value, list) or not value or any(not isinstance(item, str) or not item for item in value):
            raise ValueError(key + ' must be a nonempty list of nonempty suite names')
        if any(re.fullmatch(r'[A-Za-z0-9_]+', item) is None for item in value):
            raise ValueError(key + ' lists a suite name that is not letters, digits and underscores')
        if len(value) != len(set(value)):
            raise ValueError(key + ' lists a suite more than once')
        arrays[key] = value
    shared = set(arrays['portable']) & set(arrays['local_toolchain'])
    if shared:
        raise ValueError('portable and local_toolchain overlap: ' + ', '.join(sorted(shared)))
    if (set(arrays['portable']) | set(arrays['local_toolchain']) != set(arrays['required'])
            or len(arrays['portable']) + len(arrays['local_toolchain']) != len(arrays['required'])):
        raise ValueError('portable and local_toolchain must partition required')
    return policy

def select_tier(policy, tier):
    """The exact suite list a tier must register and execute."""
    if not isinstance(tier, str) or tier not in TIERS:
        raise ValueError('unknown tier: ' + str(tier))
    validate_policy(policy)
    return list(policy['portable'] if tier == 'portable' else policy['required'])

def validate_tier_inventory(document, policy, tier):
    """Shape through validate_inventory, then the enabled CTest names must equal the tier exactly."""
    selected = select_tier(policy, tier)
    names = validate_inventory(document, selected)
    if sorted(names) != sorted(selected):
        raise ValueError('tier ' + tier + ' inventory has extra suites: ' + ', '.join(sorted(set(names) - set(selected))))
    return names

def validate_tier_evidence(report, policy):
    """A check report is only as strong as its tier: the executed list must be that tier, and guest evidence follows the tier."""
    if not isinstance(report, dict) or report.get('tier') not in TIERS:
        raise ValueError('check evidence lacks a known tier')
    tier = report['tier']
    selected = select_tier(policy, tier)
    executed = report.get('executed')
    if not isinstance(executed, list) or len(executed) != len(selected) or set(executed) != set(selected):
        raise ValueError('executed suites differ from tier ' + tier)
    present = [key for key in GUEST_EVIDENCE_KEYS if key in report]
    if tier == 'portable' and present:
        raise ValueError('portable check evidence must not carry guest evidence: ' + ', '.join(present))
    missing = [key for key in GUEST_EVIDENCE_KEYS if key not in report]
    if tier == 'full' and missing:
        raise ValueError('full check evidence lacks guest evidence: ' + ', '.join(missing))
    validate_tests_timeout(report.get('tests_timeout_seconds'))
    validate_test_stages(report.get('stages'), tier)
    validate_suite_order(report.get('suite_order'), policy, tier)
    validate_costs(report.get('costs'), policy, tier, report.get('test_seconds'))
    return tier

def validate_test_stages(stages, tier):
    """The recorded test stages are the execution order itself: one tests stage for tier portable, tests-portable before
    tests-local for tier full, each exactly once and each with exit code 0.

    The suite order in a report is derived from the merged JUnit, so this is the check that the cheap tier really ran first."""
    if tier not in TIERS:
        raise ValueError('test stages: unknown tier ' + str(tier))
    if not isinstance(stages, list) or any(not isinstance(row, dict) for row in stages):
        raise ValueError('test stages: the stage list is missing or malformed')
    recorded = [row for row in stages if isinstance(row.get('name'), str) and row['name'] in TESTS_STAGES]
    expected = ['tests'] if tier == 'portable' else ['tests-portable', 'tests-local']
    if [row['name'] for row in recorded] != expected:
        raise ValueError('test stages: tier ' + tier + ' must record exactly ' + ', '.join(expected) + ' in that order')
    for row in recorded:
        if type(row.get('exit_code')) is not int or row['exit_code'] != 0:
            raise ValueError('test stages: stage ' + row['name'] + ' did not exit with code 0')
    return recorded

def validate_junit(path, names):
    root = ET.parse(path).getroot()
    cases = root.findall('.//testcase')
    if root.tag != 'testsuite' or len(cases) != len(names) or int(root.get('tests', '-1')) != len(names):
        raise ValueError('empty/incomplete executed evidence')
    for field in ('failures', 'errors', 'disabled', 'skipped'):
        if int(root.get(field, '0')) != 0:
            raise ValueError('nonpassing test count')
    observed = []
    durations = {}
    for case in cases:
        name = case.get('name')
        duration = float(case.get('time', 'nan'))
        if name not in names or name in observed or case.get('status') != 'run' or not math.isfinite(duration) or duration < 0:
            raise ValueError('missing/duplicate/unexecuted case')
        if any(case.find(tag) is not None for tag in ('failure','error','skipped')):
            raise ValueError('failed/skipped case')
        observed.append(name); durations[name] = duration
    if set(observed) != set(names):
        raise ValueError('missing executed test')
    return durations

def merge_junit(paths, output):
    """Concatenates the testcase elements of several JUnit files, in the order given, into one testsuite file.

    The counters are the sums of the parts, so a failure in any part stays visible to validate_junit."""
    merged = ET.Element('testsuite')
    totals = {'tests': 0, 'failures': 0, 'errors': 0, 'disabled': 0, 'skipped': 0}
    for path in paths:
        root = ET.parse(path).getroot()
        if root.tag != 'testsuite':
            raise ValueError('JUnit part is not a testsuite')
        for field in totals:
            totals[field] += int(root.get(field, '0'))
        for case in root.findall('.//testcase'):
            merged.append(case)
    merged.attrib.update({field: str(value) for field, value in totals.items()})
    ET.ElementTree(merged).write(output, encoding='utf-8', xml_declaration=True)
    return output

COST_TIERS = ('portable', 'local_toolchain')
COST_SLOWEST = 5
DELIVERY_WAIT_KEY = 'delivery_wait_seconds'
DELIVERY_WAIT_ENVIRONMENT = 'DREAMBLAST_DELIVERY_WAIT_SECONDS'

def _seconds(value, label):
    if type(value) not in (int, float) or not math.isfinite(value) or value < 0:
        raise ValueError('cost table: ' + label + ' must be a finite nonnegative number')
    return float(value)

def validate_suite_order(order, policy, tier):
    """The recorded execution order of suites: the tier's suites exactly once each, cheap tier first.

    For tier full every portable suite precedes every local-toolchain suite; for tier portable no suite outside
    the portable array appears."""
    if tier not in TIERS:
        raise ValueError('suite order: unknown tier ' + str(tier))
    selected = select_tier(policy, tier)
    if not isinstance(order, list) or any(not isinstance(name, str) for name in order):
        raise ValueError('suite order must be a list of suite names')
    outside = [name for name in order if name not in policy['portable']] if tier == 'portable' else []
    if outside:
        raise ValueError('suite order: a portable report lists a suite outside the portable array: ' + ', '.join(sorted(set(outside))))
    if len(order) != len(selected) or set(order) != set(selected):
        raise ValueError('suite order differs from tier ' + tier)
    if tier == 'full':
        local = set(policy['local_toolchain'])
        first_local = next((index for index, name in enumerate(order) if name in local), None)
        last_portable = max((index for index, name in enumerate(order) if name not in local), default=-1)
        if first_local is not None and first_local < last_portable:
            raise ValueError('suite order: local-toolchain suite ' + order[first_local] + ' started before portable suite ' + order[last_portable])
    return order

def compute_costs(durations, policy, tier, delivery_wait=None):
    """The cost table of a run: per tier the suite count and summed JUnit seconds, every suite's seconds and the slowest five.

    Every number is a JUnit time attribute or a sum of them. delivery_wait is added only when a measurement was supplied."""
    names = select_tier(policy, tier)
    if not isinstance(durations, dict) or set(durations) != set(names):
        raise ValueError('cost table: suite seconds differ from tier ' + tier)
    table = {}
    for key in COST_TIERS if tier == 'full' else COST_TIERS[:1]:
        members = {name: _seconds(durations[name], name) for name in policy[key]}
        table[key] = {'suites': len(members), 'seconds': sum(members.values()), 'by_suite': members}
    ranked = sorted(durations.items(), key=lambda item: (-item[1], item[0]))[:COST_SLOWEST]
    table['slowest'] = [{'name': name, 'seconds': seconds} for name, seconds in ranked]
    if delivery_wait is not None:
        table[DELIVERY_WAIT_KEY] = _seconds(delivery_wait, DELIVERY_WAIT_KEY)
    return table

def validate_costs(table, policy, tier, durations=None):
    """Refuses a cost table that omits a suite, files a suite under the wrong tier, lists the slowest out of order,
    or holds a negative or non-finite number. The delivery wait is absent or a valid measured number."""
    if tier not in TIERS:
        raise ValueError('cost table: unknown tier ' + str(tier))
    select_tier(policy, tier)
    if not isinstance(table, dict):
        raise ValueError('cost table: missing')
    keys = COST_TIERS if tier == 'full' else COST_TIERS[:1]
    unknown = set(table) - set(keys) - {'slowest', DELIVERY_WAIT_KEY}
    if unknown:
        raise ValueError('cost table: unexpected entries ' + ', '.join(sorted(unknown)))
    seconds_by_name = {}
    for key in keys:
        part = table.get(key)
        if not isinstance(part, dict) or set(part) != {'suites', 'seconds', 'by_suite'} or not isinstance(part['by_suite'], dict):
            raise ValueError('cost table: tier ' + key + ' is missing or malformed')
        members = part['by_suite']
        expected = set(policy[key])
        omitted = expected - set(members)
        if omitted:
            raise ValueError('cost table: tier ' + key + ' omits suite ' + ', '.join(sorted(omitted)))
        foreign = set(members) - expected
        if foreign:
            raise ValueError('cost table: suite ' + ', '.join(sorted(foreign)) + ' is listed under the wrong tier ' + key)
        values = {name: _seconds(members[name], name) for name in members}
        if type(part['suites']) is not int or part['suites'] != len(values):
            raise ValueError('cost table: tier ' + key + ' suite count differs from its members')
        total = _seconds(part['seconds'], key + ' seconds')
        if not math.isclose(total, sum(values.values()), rel_tol=1e-9, abs_tol=1e-9):
            raise ValueError('cost table: tier ' + key + ' seconds differ from the sum of its suites')
        seconds_by_name.update(values)
    if durations is not None and (not isinstance(durations, dict) or {name: float(value) for name, value in durations.items()} != seconds_by_name):
        raise ValueError('cost table: suite seconds differ from the JUnit times')
    slowest = table.get('slowest')
    if not isinstance(slowest, list) or any(not isinstance(row, dict) or set(row) != {'name', 'seconds'} for row in slowest):
        raise ValueError('cost table: slowest list is missing or malformed')
    if len(slowest) != min(COST_SLOWEST, len(seconds_by_name)):
        raise ValueError('cost table: slowest list must hold the five slowest suites')
    values = [_seconds(row['seconds'], 'slowest seconds') for row in slowest]
    for row in slowest:
        if row['name'] not in seconds_by_name or float(row['seconds']) != seconds_by_name[row['name']]:
            raise ValueError('cost table: slowest suite ' + str(row['name']) + ' differs from its tier entry')
    if len({row['name'] for row in slowest}) != len(slowest):
        raise ValueError('cost table: slowest list repeats a suite')
    if any(left < right for left, right in zip(values, values[1:])):
        raise ValueError('cost table: slowest suites are out of order')
    if values != sorted(seconds_by_name.values(), reverse=True)[:len(values)]:
        raise ValueError('cost table: slowest list is not the slowest suites')
    if DELIVERY_WAIT_KEY in table:
        _seconds(table[DELIVERY_WAIT_KEY], DELIVERY_WAIT_KEY)
    return table

def delivery_wait_from_environment(environ):
    """None when the variable is unset; the measured number when it is a plain nonnegative decimal; ValueError otherwise."""
    if DELIVERY_WAIT_ENVIRONMENT not in environ:
        return None
    text = environ[DELIVERY_WAIT_ENVIRONMENT]
    if re.fullmatch(r'[0-9]+(\.[0-9]+)?', text) is None or not math.isfinite(float(text)):
        raise ValueError(DELIVERY_WAIT_ENVIRONMENT + ' must be a nonnegative decimal number of seconds')
    return float(text)

TESTS_TIMEOUT_ENVIRONMENT = 'DREAMBLAST_TESTS_TIMEOUT_SECONDS'
TESTS_TIMEOUT_DEFAULT = 240
TESTS_TIMEOUT_MAXIMUM = 900
TESTS_STAGES = ('tests', 'tests-portable', 'tests-local')

def tests_timeout_from_environment(environ):
    """The wall bound of one test stage in seconds: 240 when the variable is unset, otherwise whole seconds in 240..900.

    Anything else (empty, signed, decimal, spaced, below the default or above the cap) is refused, so a raised bound
    is always an explicit, bounded and recorded choice and the host default never relaxes by accident."""
    if TESTS_TIMEOUT_ENVIRONMENT not in environ:
        return TESTS_TIMEOUT_DEFAULT
    text = environ[TESTS_TIMEOUT_ENVIRONMENT]
    if re.fullmatch(r'[0-9]{1,4}', text) is None or not TESTS_TIMEOUT_DEFAULT <= int(text) <= TESTS_TIMEOUT_MAXIMUM:
        raise ValueError(TESTS_TIMEOUT_ENVIRONMENT + ' must be whole seconds from ' + str(TESTS_TIMEOUT_DEFAULT) + ' to ' + str(TESTS_TIMEOUT_MAXIMUM))
    return int(text)

def stage_timeout(name, tests_timeout=TESTS_TIMEOUT_DEFAULT):
    """The bound of one check stage: only the test stages use the selected bound; every other stage keeps the default bound."""
    return tests_timeout if name in TESTS_STAGES else TESTS_TIMEOUT_DEFAULT

def validate_tests_timeout(value):
    """A recorded test-stage bound is a whole number of seconds from 240 to 900 (never a bool, string or float)."""
    if type(value) is not int or not TESTS_TIMEOUT_DEFAULT <= value <= TESTS_TIMEOUT_MAXIMUM:
        raise ValueError('tests timeout: the recorded bound must be whole seconds from ' + str(TESTS_TIMEOUT_DEFAULT) + ' to ' + str(TESTS_TIMEOUT_MAXIMUM))
    return value

TRUNCATION_MARKER = 'This part of the test output was removed'
CONTROL_OUTPUT_CAP = 262144
LEDGER_ENTRY_KEYS = {'suite', 'tiers', 'line'}

def validate_ctest_custom(path):
    """CTest keeps 1,024 bytes of a passed test's output unless the build directory raises the cap."""
    try:
        text = Path(path).read_text(encoding='utf-8')
    except (OSError, UnicodeError):
        raise ValueError('control evidence would be truncated: CTestCustom.cmake is missing or unreadable')
    values = {}
    for kind in ('PASSED', 'FAILED'):
        found = re.findall(r'^set\(CTEST_CUSTOM_MAXIMUM_' + kind + r'_TEST_OUTPUT_SIZE ([0-9]+)\)$', text, re.MULTILINE)
        values[kind] = int(found[-1]) if found else 0
    if values['PASSED'] < CONTROL_OUTPUT_CAP or values['FAILED'] < CONTROL_OUTPUT_CAP:
        raise ValueError('control evidence would be truncated: the passed-test output cap is below ' + str(CONTROL_OUTPUT_CAP))
    return values['PASSED']

def control_ledger_errors(junit_path, ledger, names, tier, policy=None):
    """Every way the control ledger fails against one JUnit report. An empty list means every control line is present.

    The ledger is {schema: 1, entries: [{suite, tiers, line}]}. An entry applies to the selected tier when its tiers list
    names it. An applicable entry needs its suite in the run, a non-empty untruncated output and the exact whole line
    exactly once. With a policy, every suite must be in the required inventory and local-toolchain suites are full only."""
    errors = []
    if tier not in TIERS:
        return ['unknown tier: ' + str(tier)]
    if not isinstance(ledger, dict) or type(ledger.get('schema')) is not int or ledger['schema'] != 1:
        return ['control ledger schema must be 1']
    entries = ledger.get('entries')
    if not isinstance(entries, list) or not entries:
        return ['control ledger entries must be a nonempty list']
    required = set(policy['required']) if isinstance(policy, dict) else None
    local = set(policy['local_toolchain']) if isinstance(policy, dict) else set()
    seen = set()
    applicable = []
    for index, entry in enumerate(entries):
        label = 'entry ' + str(index)
        if not isinstance(entry, dict) or set(entry) != LEDGER_ENTRY_KEYS:
            errors.append(label + ': exact keys suite, tiers and line are required')
            continue
        suite, tiers, line = entry['suite'], entry['tiers'], entry['line']
        if not isinstance(suite, str) or not suite or not isinstance(line, str) or not line or '\n' in line or '\r' in line:
            errors.append(label + ': suite and a one-line control text are required')
            continue
        label = suite + ': ' + line[:60]
        if (not isinstance(tiers, list) or not tiers or any(not isinstance(item, str) or item not in TIERS for item in tiers)
                or len(tiers) != len(set(tiers)) or 'full' not in tiers):
            errors.append(label + ': tiers must be a nonempty subset of portable and full that includes full')
            continue
        if (suite, line) in seen:
            errors.append(label + ': duplicate ledger entry')
            continue
        seen.add((suite, line))
        if required is not None and suite not in required:
            errors.append(label + ': suite is not in the required inventory')
            continue
        if suite in local and tiers != ['full']:
            errors.append(label + ': a local-toolchain suite is full tier only')
            continue
        if tier in tiers:
            applicable.append((suite, line))
    try:
        root = ET.parse(junit_path).getroot()
    except (OSError, ET.ParseError) as error:
        return errors + ['unreadable JUnit report: ' + type(error).__name__]
    outputs = {}
    for case in root.findall('.//testcase'):
        outputs[case.get('name')] = case.findtext('system-out') or ''
    for suite, line in applicable:
        label = suite + ': ' + line[:60]
        if suite not in names or suite not in outputs:
            errors.append(label + ': suite is absent from the run')
            continue
        output = outputs[suite]
        if not output.strip():
            errors.append(label + ': suite output is empty')
        elif TRUNCATION_MARKER in output:
            errors.append(label + ': suite output is truncated')
        else:
            found = [candidate for candidate in output.splitlines() if candidate == line]
            if len(found) != 1:
                errors.append(label + ': control line occurs ' + str(len(found)) + ' times, expected exactly once')
    return errors

def validate_controls(junit_path, ledger, names, tier, policy=None):
    """Raises ValueError carrying every ledger error; returns how many entries applied to the tier."""
    errors = control_ledger_errors(junit_path, ledger, names, tier, policy)
    if errors:
        raise ValueError('control ledger: ' + '; '.join(errors))
    return sum(1 for entry in ledger['entries'] if tier in entry['tiers'])

# Each element is (SHA-256 hex of the raw ledger bytes, entry count, reason), in append order. The last element is the one
# enforced. An earlier element is history: never edit, reorder or remove one, and append a new element in the same commit
# that changes any ledger entry.
LEDGER_PINS = (
    ('c2c5030e9f21b0328afe0a2220ae6f22a437191d03dd60da0a18636b73c96e9d', 42, 'ledger as released at the v0.4 tag'),
    ('d7a4b40b861585f8921d813a93efb37f91330d02246bc2f9266aced5b89af511', 86, 'added the timer and paced mutant result lines and the ledger pin control lines before any Core edit'),
    ('eccd061cf5ce33552be76e5188abadc9ff463b903d92f5711972c9da4d494750', 110, 'added the vector suite control lines'),
    ('c2eb42cb978f48d22509272f378ddc688bc3560be9ca4f45763582f29dd5e75a', 113, 'added the Core source list control lines'),
    ('6e33f41c01d7e3ca1188da63a8da2077dd7c867d1cd3abe02c658150b78cdcdc', 117, 'added the decode table check lines'),
    ('05d110b9e555ed806da3273c88068144dc328753feabc8d2ac14ac9679f73eaf', 133, 'added the prose identity and public text control lines'),
    ('af75300bdcbbe525f12710fae34c2d452589dd686c8f000f566799d89c68328e', 135, 'added the vector manifest entry pin and bootstrap directory control lines'),
    ('083300501a24ba8068179a568d1e2040c2f1593e003bed4ac67382dae2cd33db', 150, 'added the outside program admission control lines'),
    ('3969e053baedfccaee1271ee0e3c483e9b788d2779759d9ac3635ecc8386a283', 164, 'added the serial capture suite boot and exit lines'),
    ('fe010e395115d55ff320359e2bdade1c7b235a2b4347f13b2204d77e821b7857', 166, 'added the program-only forms of the first batch, their execution group and the profile mismatch control'),
    ('71e60a005e0289ad1eb3f0058717c843384816a45c26db1eb43974337bea502e', 176, 'added the program-only forms of the second batch, the execution, slot, fault and decode set lines'),
    ('6d016683c31254880be94f99bc2131a27fb490f4ee290a07c74d66a574c364be', 197, 'added the alias, register and drain lines of the serial capture suite'),
    ('fa5a8788a0b29bfce8be6c75efb8cb2dcdcf5d463eb65ace84c5b337b0ded153', 209, 'added the outside program run lines'),
    ('83709c59aa284ddf438435b654b0eb59fe1601749c0ca8c3c4917f9f1ce8e567', 213, 'added the splits, reset and old-profile lines of the serial capture suite'),
    ('f42e34e0a34a81a09462d3fe3435ed1c8fdc85be22809498df7c8f1a51a37742', 224, 'added the serial mutation lane lines'),
    ('405beb2d060ca70129101eea96a43349cd3892a285797351d122fc169451f8ab', 232, 'added the outside program installed consumer lines'),
    ('fc09c59d761127556f66e0b39097a3a9a566c64ce3985a1ea28975d10edf7815', 236, 'added the frozen integer breadth inventory and its census controls'),
    ('119842256553b47b5f8df1263fb55e99e104a2f47551c5253079857ff1ad8661', 252, 'added ordered access, fetch and malformed trace controls'),
    ('461d534e767be843de262fcb0e705b4aea444be7351027a706137fcec2a2601c', 263,
     'added B1 guest, budget gate and delayed self-branch controls'),
    ('19977e3827afba27b9908a349f389f89e9072f95c2515a87122531079f70a2b8', 267,
     'added B2 prepared-route and census controls'),
    ('30a3713a374b1168dc5157e777d08b357cc58dd1ef0029c12c6e888a039e8ddd', 270,
     'added B2 serial behavior and old-profile controls'),
    ('e913db8e303fd1714c4cb6fb68d5236134e9080f0f1efd379a5301808ab59423', 270,
     'updated the decoder inventory and admitted vector totals for B2'),
    ('d6450d56248a615968ad6eae54b56be6b90cdfbd91bcf3fd586fc9e73b31bd32', 277,
     'added B3 prepared-route and execution/profile controls and updated decoder/vector totals'),
    ('f7cec0cd5cba36213f0f6871f2d2f63e00c3cfa6838b26325a6d7313634df15a', 284,
     'added B4 execution/profile controls, updated the census and decoder controls, and pinned the prepared census controls'),
    ('6848fb554a9eb7246a7387339bbe3ec09b6ce98001eb507354d424bacb9ac5a8', 295,
     'added B5 manual-route, prepared-table, execution and updated vector-count controls'),
    ('014a062ca5c78ac6c1376b0bf33d9e7cfc1f9d8bdb6430d3dad4c0f5b0b1ec1d', 299,
     'added B6 long-transfer fault, profile and execution controls and updated decode and vector totals'),
    ('3662839e1017adf88dd2645ab5fe14663d48b07d23a73a674efea2f9861bb59d', 310,
     'added B7 profile, fault, prepared-census and execution controls and updated vector totals'),
    ('39f2ce058331169c4f6e5a58389d2a7572c6a945d62007e7fbba62130de7ea38', 317,
     'added B8 execution, unsupported-stop, profile and TAS ordering controls'),
    ('ef961320ae31cc7314c3a05612ef8095fc4768a6d2f031b330971512e5d6e854', 317,
     'updated vector totals and control counts for B8'),
    ('203c81f5df96da327ea3c33aae8437da49c29f75b85b3b3b1dde278995c1397e', 324,
     'added B9 prepared-route, input-predicate and census controls'),
    ('592f4339186851981d3190ee1fa88b99318c87d15a705d5653b8127fa91f462b', 330,
     'added B9 PREF execution, unsupported-stop and profile controls'),
    ('4b7fec8bbe58ec17f03123a21f317b9f00ba07f511dba3cf5d042e38ae7e45de', 330,
     'recorded the B9 unjudged no-file form and updated decoder check count'),
    ('777be41d813a3ea29c586e661e3a6a1dae93841097541c38242de6e15e751da4', 337,
     'added the final breadth evidence render control and six report-drift negatives'),
    ('1a716ab55b543e511fc88a715a101bcac752ce9f48d64f5620059b8ba9682e95', 338,
     'required a source-matched final verification appendix in the breadth report'),
    ('b4101f837145567a612768fcd0efc35ecc7753746e1eed22bf6858d3af08aea1', 344,
     'added the original GCC torture protocol, parser, stub and manifest controls'),
    ('08e5de7ee8f657bed8c61bde573105b84ce761afd7b37f59795073d939f4e1a8', 344,
     'updated the parser control count after adding the source-string exclusion case'),
    ('316d9be37b5cf497a80d8dd0fb340cefd11dd67f027192f5aa2e1aecb328d5a2', 344,
     'recorded repeat-budget conflict outcomes without counting them in pass floors'),
    ('4a7c2b671caa618df2b52f5c3972af7ed0db873c52d757c56be61503d21b5807', 344,
     'added measured GCC target selector and directive arity controls'),
    ('eb0e2ab46af1ab3cf2e054636f26d48bbc827d9b3a8ded703035940c8b16892a', 344,
     'raised paced host driver control count from 41 to 48'),
    ('26b0a0c5b8526b0c87dee5d5d9435dab0c0eaffaaa06e029457043075c0bdb67', 374,
     'added the float vector contract and float corpus lane control lines'),
    ('75916c99f499d0a34a3afc921d283edc871c2e6726e3a3775f7541c8543deb97', 383,
     'added the float guest provenance, admission and contract control lines'),
    ('34d9177f21ae2e3ad11ed299e5806998142b2dd67d6c9f254f5cdde13f85aa88', 389,
     'added the batch A float lane control lines'),
    ('8c4ba62583a48e6ef127ac13164dd724fa0bb23c92e57d3fe25e835c3663300f', 409,
     'added the float mutation lane control lines'),
    ('f50741f8966f29434654cdc5ed9e11761c1cfd61004b1c9967f68da651872cf4', 411,
     'added the batch B float lane control lines'),
    ('04d02ddbd48eed54ee35cb66b091aa8351422743ea7fe74397611a887ab371e7', 414,
     'added the batch C float lane control lines'),
    ('5a955583e8e8f6a4f020cecbe5a74081cfd5ef4937b52f4517b8d512b2945404', 422,
     'added the float mutation lane batch B and C mutant lines'),
    ('e8a299cf9687a3ef3017e4352b07856fcc19e57db538180a83ced494bd11114e', 423,
     'added the float mutation lane determinism mutant line'),
    ('97fc3d120f2a7eb864d95727fdd25845f50eee0176b2cfa4a74cc21b6332319d', 425,
     'added the delay-slot saved-address mutant line, the case-mismatch self-control line and moved the float lane totals to 22 and 8'),
    ('5e7ced09badf1d03a478b08d36c40ad2af95f6b26a5c82bbc0a93c1f436a22e8', 432,
     'added the seven delay-slot, block-bit, status-register, compare, divide-overflow and sticky-unit mutant lines and moved the float lane total to 29'),
    ('f06f3f3b0d1b88dd353fb82d6b4cde642d354851f50eb5625d110c25dba1ef0e', 432,
     'moved the float guest provenance control count from 10 to 12 (three refused-form controls and one acceptance control replace the two later-form controls)'),
    ('7b90074b77c2337ae5c6916c40ddd7acdb2760042a3b82b58cd95ce7f32ff701', 432,
     'moved the float guest provenance control count from 12 to 21 (nine source scan, form coverage, operand search and consumer literal controls)'),
    ('bbb6c37e0fb372054bf5b8a7140886d129305aa41cd8eacc5a91e27567047a82', 432,
     'moved the float guest provenance control count from 21 to 24 (three determinism report refusals: wrong mode, wrong observation name, zero checks)'),
    ('d2794460f8d4ee1a4ea6b465c31f7969abcd3e528417e474ef86d50404b59f1b', 442,
     'moved the float guest contract from 6 to 16 control lines (diagnostic profile refusal and probe, contraction, nearest-only and swapped-phase mutants per lane) and the provenance count from 24 to 25 (extra multiply-add word refused)'),
    ('5fda7d96221332d941b3f20ad5824d4d1e33572a98f06151c3411b8c6da03a2e', 477,
     'added the Linux portable contract suite control lines, the throughput contract pass line and the tier contract pass line for the 64 suite inventory'),
    ('d8e02804eb83dd5d7d8f93e601343042fbef737935fccf5d0b7376475c411bdb', 477,
     'moved the tier contract pass line to 24 controls after the cheap-first order and cost table controls'),
    ('dd1790f9730ff38337e497e87ed5532e57480a00a1e79cd2d668762d4f331076', 477,
     'moved the tier contract pass line to 25 controls after the float guest block by tier control'),
    ('85955a8f92feaa03199deef671e4f45be7ee8dfda6e30c0767d4f0fd8189c7a8', 482,
     'added the Linux route default-no-rebuild, explicit rebuild opt-in and pinned-digest rebuild controls and moved the Linux portable contract pass line to 37'),
    ('ad56a627fb6aa0743323f70c1db251ef3c72c5f402d625455b3415d02f110108', 486,
     'added the bounded test-stage timeout controls: four Linux portable contract lines (pass line 41) and the tier contract pass line at 28 controls'),
    ('c83046aebcc6c759b8cd26331c8163db736e71350848d2618881e20bb43b9caf', 486,
     'moved the tier contract pass line to 31 controls after the test stage order, stage exit code and suite name grammar controls'),
    ('027fa50c36c5bde8b517addcf6ddd45277da81be4a9a99a3d89f0177748952e7', 486,
     'moved the float guest provenance control count from 25 to 35 (exact determinism counts, pinned retired count and status register loads in the consumer, integer constants in float expressions)'),
    ('8e80c1613f739c2e33477a32b0e2c9296b2bfc1322cb0929cfd16d4e6ce65b5d', 500,
     'added the Holly provenance table controls and moved the tier contract counts to 48 portable and 65 total'),
    ('7d94aee0f06a2f2dbf49eee921c41b1ad3396e2b34ffc2eecae799735605cfbe', 509,
     'added the Holly model and table-versus-model control lines'),
    ('5809c1d71a3d6ac6a2ecb8d4b37a5055c4ed785c468f6940fffc899b9873d979', 518,
     'added the Holly stop rule gate controls'),
    ('6537bd6499d780445a1af498a4a1c3ce79de45a546ff74134debb748b5078e58', 518,
     'moved the tier contract counts for the Holly state suite to 49 portable and 66 total'),
    ('6f44869539114865b7d69b9aa655f89b760cc3083a1552bd04e84ed376c42103', 527,
     'added the Holly suite and words provenance controls'),
    ('bd8de7061e61620e0c7d30b37e4ec3d7e43fcda0d0b318e1087dc001301efc37', 535,
     'added the Holly state suite control lines and the controls inventory check'),
    ('76213ffdbf423fe1484d57059d3b0d4e6cdc996992fcbd4fff5d7a692ed9d90f', 540,
     'added the Holly stop table controls'),
    ('229ef32f5798544180f7a8a1a2ac26a6e8265abd7497bd15212d1d856e244f13', 549,
     'added the Holly mutant table, asymmetry data and rounding model controls'),
    ('f7524ae8d7c12c0663949af8fbb82978def07fa85f0e8eaa00d7f7bb7d923a88', 550,
     'added the Holly encoding crosscheck control line and moved the tier contract counts to 49 portable and 67 total'),
    ('27a2c5edd7b45b8f806c8087c666d6e109c1bd422edf876e12fd89f25052b3b4', 551,
     'added the Holly simplification removal control line'),
    ('adb0ae0e1fe45dd32b4022f981e69fdc6cdbb7c41f7c3d225a4718cb8e8a8852', 554,
     'added the Holly state probe and probe row control lines, updated the crosscheck line and moved the tier contract counts to 50 portable and 68 total'),
    ('d647c08def3f451ab726cef11f10f7e03f2b83e886736084eb833a2b3c129060', 597,
     'added the Holly status sweep controls and the Holly mutation lane lines and moved the tier contract counts to 51 portable and 69 total'),
    ('6c7fce6141913d521b994ce3a8a459a972ce91e11caaecef88eeb9f70ff48201', 597,
     'turned the two pending scan-out mutant lines into killed lines and moved the lane result to 31 of 31'),
    ('3a58480bf6d0982b7246752bf5fe82d2474fa0c889740d37f2f67b9b24da5ad3', 607,
     'added the video guest contract and admission lines and moved the tier contract counts to 20 local-toolchain and 71 total'),
    ('4b0dbed584764c73c7a0baf209eb595b1b8745e1515a29bffc621027bad3d442', 607,
     'restored the float mutation lane result line to 29 of 29 and moved the Holly encoding crosscheck line to 29 guests and 1180 words'),
    ('2d46cad04b435a2002b728f6c2dbe522cc7477253af287432f13afa268d67941', 609,
     'added the video guest wrong divisor control lines and moved the contract result to 10 of 10'),
    ('cd9d4f00b4146bff8ca3ed252fa537bf00556b9a1bdfe7348b28b63700e7fe6e', 609,
     'moved the evidence contract pass line to four public controls for the video fixture frame-rate scan'),
    ('ca6bd2d45c0720f47163a0743ad886bc4e445e50878bf7041ddd2e0e203477d6', 610,
     'added the clock-change-any-bit mutant line and moved the Holly lane result to 32 of 32'),
    ('85d3ec2cd187d17c94f8de3ecafb75225c18cc1d2bf522fc47f33d640210e3ba', 631,
     'added the outside video model and image run lines, the thirteen outside mutant lines and moved the Holly lane and tier results'),
    ('3d8289c42f1f51ffcbe4278ce620a398d668b552f85261eef614402de82e4e74', 631,
     'registered the four bounded ELF32 loader suites and moved the tier contract counts to 56 portable and 77 total'),
    ('8db5dfb7d8281abdcb53de24f1b41b53de55b2cc035213296dc87e20c2d9c5a3', 636,
     'registered the elf_consumer_contract local suite and moved the tier contract counts to 56 portable and 78 total'),
    ('cb5e4b747ae44a2a69e01cec3327fd373078fc9ee04b8010a02e38b3eef9c074', 659,
     'registered the pvr test card provenance and contract suites and moved the tier contract counts to 58 portable and 80 total'),
    ('049ef58ff02a1eacf539c7c19690f004ceec458e60e4c2638d9bd86b3ac9b75c', 661,
     'fixed the Phase 28 Info findings, added the probe-coordinate and header-profile controls, moved the contract pass line to nine controls and re-pinned the ledger'),
    ('267abffb2dd7ef404a51024f2abf93ffbbe4448734087a6ba07574cc7c00f3c3', 661,
     'moved the probe-coordinate and header-profile controls to the portable tier so the canonical portable check requires them'),
    ('4ed35b38e5218156ef60a5f8928d3799d67571e0dde7139ebd63033d61708208', 695, 'registered the four disc boot suites and moved the tier contract counts to 62 portable and 84 total'),
    ('2ea35ed2704ad8a04e20feb49c60a938c53d043a5f93577d114a37576e652c0b', 697,
     'added the ISO and raw image comparisons to disc_oracle and moved its PASS line to 11 launches'),
    ('6c6862f0567ba30f631a744e9fe3adde478f88c55a2c55b5dbcf1335e641d194', 704,
     'added the ISO and raw boot cases and argument grammar to disc_boot and moved its PASS line to 31 launches'),
    ('5e409c845e8f2d52963504dca082f8bfd735e0541c9975a17e6bd0a41a1aaf09', 705,
     'added the unit-level reason control to disc_boot_state'),
    ('8d6c11c0668cc0a308df1b12d67f13e7af5894b3244d4900b0f78b536ea5086d', 708,
     'added the one-launch reason matrix, the coverage check and its controls to disc_boot'),
    ('6750e7de35034e72a163ff615410f48aae550f96dafec3f760311d505326c569', 712,
     'added the direct-load delta controls to disc_handoff'),
    ('b21d6525cf0f777b51d17abccfee16267ae4185d520a1791d81adbd3ee1f6002', 714,
     'added the lifecycle and no-global-state controls to disc_boot_state and disc_oracle'),
    ('e6f95ae729e6b3aaa29d7f49a70c15005f1a434ad4a1dbb621a0ac92ce1981f0', 716,
     'added the precedence pairs and the driver controls to disc_boot'),
    ('723f312e10f4a56ab19c29cea4faf06d980b1936a6e4b5341322a6443b0fe2f2', 717,
     'added the image target to disc_fuzz and moved its PASS line to 40,600 cases'),
    ('a01a1a41f22f752ce795c963f32850e6c16136c45695e314df786564574dd8f1', 717,
     'added the live-descendant negative control to paced_host_driver_contract'),
    ('1f59d06f5edc217ee90099c2b5d19f62e4fb0766be75408c9c62c3d0f20af99b', 718,
     'added the span-bounds control to disc_boot_state'),
    ('4e5ea20f76392ecc34fd442cdfbd803d6ebb2b5167d41d7ae6fea5105e04c90e', 719,
     'added the unit-case control to disc_boot_state and moved its PASS line to 4 launches'),
    ('cc0701350239d3073ede57de1c65b49f0bf77b4631785146960155bfb541ce75', 719,
     'moved the disc_boot_state PASS line to 94 fields for the six vector words and the other-RAM rule'),
    ('a219f3b709f6e7f1a6d0e1d06c2f101c7469f2024b7254fca301899e8138c1a5', 722,
     'added the GD syscall vector and mode controls and updated the suite inventory'),
    ('bed1e4623df3f6d1d9caf8a83892fea0f59f13fa3723913e8280acea98d7ba73', 724,
     'added GD request lifecycle, TOC and polling controls'),
    ('78c1cdbf838cab1ca108d0ae48d21ba079cad3f3e3b5a49fec6ff9160bc6ede3', 726,
     'added GD PIO atomic read, reader failure and missing call controls'),
    ('54e10f40d1e2ea855db1ae9e877975fc93034cb13f5841ae9d0a26fcd5e7a108', 729,
     'covered the marker disc geometry and GD ABI without adding oracle launches'),
    ('46aaf4c6bcb7047b7004af911742c531c12fb688a45ffbf6f3ffda2e61bd4a93', 731,
     'added the two generated GD marker proofs to disc boot'),
    ('e9709e7a73958d8711a7804690393a61b47f7f3fcb78d2f3792a544ff201d501', 733,
     'covered wrong BIOS vectors and reader lifecycle across boot and load'),
    ('e7b81199691887489256615e2ec1f723151c3652c6a749483a228223ed90513a', 739,
     'added end-to-end GD negative cases and the verdict controls'),
    ('dc711944f937648ae4632f01ec3ab3c5efba8d77b39ab0f41e9c709a2f64b211', 740,
     'guarded the GD-ROM evidence caveat and pinned source in the public guide'),
    ('a37301377590a7c506fa6097c44ec9909c36a17a4805f65da3e1f5b3c1c39367', 741,
     'required the G1 packet and failure-path proof in the GD suite'),
    ('1b2493035055f817c9ae40404eb8ed35ebcaa73d7ad1f448ddb3d978fb2c1d8c', 745,
     'added the installed and relocated disc journeys and their wrong-marker and missing-image controls'),
    ('14cd3fa9e09b5f2883e7afc54407817e6e49f5b746bda4b0cb930b23b59667df', 770,
     'added the release content scan controls, one per rule'),
    ('12642a62e0311b961b880c6510388b6658a391bef7b35bb9c592551d4fef043e', 780,
     'added one content scan control per current access token shape'),
    ('2415eec0b1655ee34562cf7975b776f593ae57b411a7764f99d5cbc8a5cde16e', 787,
     'added one content scan control per part of an archive beyond its member bytes'),
    ('f4e435457c3cdeef0961847531541d486e3ed35c395b9a28a03237ebbbce4995', 789,
     'added the non-ASCII and root home directory content scan controls'),
    ('293c8feb56317d5cd63cb1865b7bd5aad0d6ba76f31afa0a3a8aa8031990771a', 790,
     'added the unreadable directory content scan control'),
    ('805a35a59103356d8e30f1667b2e2e473227925fbb6b4f8d07ca9f5b0563d87a', 790,
     'raised the tier contract control count to 40 for the derived suite inventory controls'),
    ('274f62b79b4ecbbeb4835769a20a9d3118a0f457fa847f481c9d0e92d53ccdf9', 790,
     'raised the tier contract control count to 46 for the release wiring and rehearsal checker controls'),
    ('1314c1c9650825e5a58a648cd5e85aee6755b781262facf8d293627a50711e30', 790,
     'moved the disc oracle and disc boot pass lines to the variant d and quirk corpus launch counts'),
    ('c7b2462fdafa74ff72b25f8524cc70f19818e6235787789805a8fe75052f1e0c', 801, 'added the libretro contract suite lines and moved the tier line to 64 portable suites'),
    ('458050936cda3aa88c4323e1171076c300d15e1849098f336910dd8a29566826', 803, 'added the bundle member set and disc system member lines'),
    ('3d9b70927ce251b251674d63d33863f246d3adb316388745e6f4d205592fac88', 810, 'added the stale-text and scope-sentence control lines'),
    ('a6585a250ac5c954b4d48793381dddeb234bc1998496022c9823f26023c07706', 822, 'added the runbook token, reason-count and extension control lines'),
    ('9aaf9b30b77525a8c246e36fe2cb2fd18c9ac8b8d6d988e0915f5878005d4995', 822,
     'moved the throughput contract pass line to 48 controls for the schema-3 single-arm record'),
    ('9bccf11e21568dd7c53b02228f2ff72034488a2c62885a69caf17e8cb48feda4', 839,
     'added the disc sweep control and pass lines and moved the tier line to 65 portable suites'),
    ('91a349266db0c4e644148d7fbea0027fe732d80ff4d48ae1e7c813f40146207d', 854,
     'added the private-corpus guard, index-row and import and workflow scan control lines'),
    ('f982fca236c63f8e2673d15b8c8ec0519c8a01171e71e370a36b793d26afaaff', 854,
     'moved the throughput contract pass line to 58 controls for the host budget record'),
    ('c0978293eb4b1b1dd978874a6fac0c2e76f50bd44c6b4ac8d4fa4a652ad08de5', 855,
     'validated the committed records and closed the private-json and overflow gaps'),
    ('fe4063718afc236dae1a2063bf6382732d4c38ff528042f5dcab8d79aaace0a5', 859,
     'added the release asset set controls and the four counted refusal lines'),
    ('88e758258d5e9c258f5c50988e6dc589a5875e27c68079bb98300ede4240f10c', 868,
     'added the split report control and pass lines and moved the tier inventory to 88/66/22'),
    ('0f5ec39735d10dc57b10a564459cfa089e8eccb3552f0192460ddeaae9f3ef8a', 984,
     'added the probe reasons, classifier, private guard, sweep, firmware boundary and generated lane lines and moved the tier inventory to 94/72/22'),
    ('572f28fa34f3415308f06dc32274b3db2dad37df4ade4351a18b1427f5f73cc4', 986,
     'added the probe sweep schema:1 and classification error rows'),
    ('4f50940de77d8db6b55df2188ee29999e673df286710164a8e1d8d4459c91092', 987,
     'added the probe sweep marker projection row'),
    ('38bf79478bec0b5721444d673a949a04950a95e2d0cc03834566b503cac44d8c', 989,
     'added the probe classifier driver-shape and detail-contract rows'),
    ('fcd03934eea533f02dbed621fd186fb9c530d510125c292a0f0b820f60185ea5', 990,
     'added the probe classifier clean program-return row'),
    ('f619a3cb5075c12d4019639aba0bf6ebe9d68a9af04da8e1a7014e0dff597c23', 999,
     'corrected the tier_contract inventory line and the generated-faults wording for the Phase 43 boot lane'),
    ('cb287104ccdb74a05ac57d18154da169b3a3add2a6a79295d70c6f389f95765f', 1004,
     'added the BL=1 probe-lane control lines and the twelfth generated fault'),
    ('e95798e6b2a53b6efe94ad71b68ab6fcb1241b7b81b7eb02cffc3d470242804b', 1008,
     'added the BL=1 named-stop, FPU-disable, interrupt and old-profile boot_cpu controls'),
    ('3037069ba351e3299d3da4cd901f94c2a192f14a1e8b38235dab730e90d24909', 1015,
     'added the boot_map RAM alias, open bus, P3 subrange, fetch fault, ROM crossing and area-7 control lines'),
    ('65cc32ad8d0d5c310ccab2d2c930413ec27ef3e4aa257bc78398035ca660c63d', 1019,
     'added the boot_map VRAM alias, stub window, synthetic RTC and program CCR control lines'),
    ('be58b6e67a438972981f3abb41e1cb5e7a6f9d353730ff123d48840ae2fa493b', 1034,
     'added the boot_ledger runtime-table, one-to-one, ordering, owner-data, pin and mutation controls'),
    ('50794438032accf143dcec36b14f8247764cfab7bbce6b87263c5be3b2969dbb', 1053,
     'added the boot_cache CCR, OCRAM, QACR, store-queue, PREF, cache-array and OCB control lines'),
    ('e8b213a79b721a69f0e7365d5437657f664f619c9ec2f0abd890aca145ade580', 1054,
     'added the boot_map OCRAM execution control line'),
    ('3183420afb91d69c9d2f9691df54da389e66bfc5574fc7f7e6a167f0cb537206', 1055,
     'added the boot_map stub-row coverage control line'),
    ('53f74f2787946c8f4a7a9866009011023338eb891ebc7ea91b767bb6ecce22ca', 1061,
     'added the boot_cpu G1 security window vector pass corrupt fetch and gate control lines'),
    ('53593699006104e800d746d3e292fb1bf117ca5e116b53b2def9f0cd4ee1342a', 1062,
     'added the boot_cpu boot-profile reset zero-RAM control line'),
    ('c5f5da191851c8bc5ed9fe6cfeae7d0c8cf2859c8ab7f395e8ff9e8153722827', 1065,
     'added the generated-flash factory, checksum-trailer and corrupt-trailer probe-lane control lines'),
    ('fbfcc7985b8e509298c4f1b8ac1c19c996cf1caa35bcc1741c5ebc0368f54a7d', 1072,
     'added the disc area-block and the driver flash source, absent, blank and region-mismatch control lines'),
    ('abe2253f73d3a962136a6fecbf258e1d02d6950756b7b158165a4494d42069be', 1086,
     'added the boot_intc suite control lines and moved the tier inventory to 99/77/22'),
    ('d62fa49d5671927dd65b539ef7d4f1cfe515eb6b48e69f68088f39ee4e113c2a', 1088,
     'added the boot_intc DMAC completion and cap control lines'),
    ('6543a47cd49278ee184989889a42cde1f764a803def19745236393c287e37728', 1096,
     'added the G1-driving probe-lane stage, security and synthetic-disc control lines'),
    ('f98cdaf6d67b9719b65acc112e57581a74e59fbeaee840d145c941939f4dbbd4', 1098,
     'appended code 25 security_mismatch and moved the probe-reasons and probe-classifier lines'),
    ('8d8d31f946bbacd1c47e89740e953dcbed3cbff9508f181cb9794b0aad2dc481', 1111,
     'added the boot_pvr PVR, store-queue and TA acceptance control lines'),
    ('77d5580a4ff21774d417a1a9ffe3432e696b65e4dcf85e2c1ff578ebd481ce21', 1137,
     'added the probe_frame positive and uniform lines and the boot_frame decode control lines'),
    ('349551e70106ac0076aff3a39adc5e1ee38db3965c46f447b294ff9a26b53bbd', 1162,
     'added the frame_record schema, freeze-order, privacy and mutation control lines'),
    ('b2ce987a7c8b8fd455813cf9633df55534a72b0b8ece418d3bc1b722140adafa', 1180,
     'added the frame_record comparator lines and the probe_frame record-match and mutation lines'),
    ('3deee6511390cdbe94099f266bf2acda86d737a7e3cc196a1b6e55676b09513e', 1194,
     'appended codes 26 and 27 and the probe_frame uniform and record-mismatch classifier lines'),
    ('9405c266c7b03d728c48bdc28389ba851986eb659cd1750e379b258525a7267d', 1196,
     'added the context-save count and underflow control lines'),
    ('b06cc4a86068fd4cd832325b9b06fd78841171c8159ff0c2f75888ebd3b0fa40', 1196,
     'moved the tier contract inventory line to 81 portable and 103 total for the Phase 45 suites'),
    ('abadadaa0841c24cdce7e0e438c57c091bb5d2ad80ebcf3d7f69f568ddb4e9e8', 1197,
     'added the line-doubled owner frame-record round-trip control line'),
    ('dbde8f85a4a2749d530d9c48bc080806be3f707d2c66fde3e5d9f236bcedc591', 1199,
     'added the owner-build-observed and record-profile refusal control lines'),
    ('eaa4a3897fe3285e6a0c0677e2b5eae0b8bb408f18a13fc0060df9ec127da819', 1200,
     'added the probe_frame runner-merge control line for classifier code 27'),
    ('cc49e5f2cd6d78e2a9ec82b7711c185b1dc6a5fc007cf6e3c833ce420eebdf1f', 1201,
     'added the PVR byte-lane latch control line'),
    ('363f7f3f22c542bab860658150a2c4b2ca94488a804ecf1903f6ee4c489358c5', 1202,
     'added the --trace-pc P1 alias control line'),
    ('4e439e3086eec3e2108bedf953027891bf5b641802aba116f41431dc3e8a237b', 1205,
     'added the boot GD alternate-status completion control lines'),
    ('0d09ea9768202787a25b6dfefcec00ab01e1a144e0cb98508889e4dc7eb73c70', 1213,
     'added the probe ranking, rule-arm and rank emission control lines'),
    ('882196db434b72b370b94b3e77b81fa39d2bde23207cf3e87e31aebc3ae798bb', 1215,
     'added the firmware-hash and game-name scan control lines'),
    ('6e843dd3b6791d553a4fb6a049bd12738f8aa6cb55f6218b7e5923169df94bda', 1216,
     'added the probe flash-source argument control line'),
    ('557a535437ca45d762e63940ae002bb3b028e12c9e65642333aaa30c2e8eaae9', 1218,
     'added the ranker malformed stage and registry type-guard control lines'),
    ('4aae9a396c77aa145dc7ca46d9fb0b67fa3d7c1f38fc0d502f5c05236b5cf7cd', 1219,
     'added the ranker pre-run refusal bucket control line'),
    ('6b734ee83c0dc60af0d30f5887692a5339cdae405cfaa9a2845ea3df7f37a23a', 1221,
     'added the ranker registry-name and unknown-code control lines'),
    ('a9b5c299d4ae1e862dffca62f3b2730aabbb20aa82f90f6c2b32580c4e570e29', 1226,
     'added the firmware-hash YAML, spaced-key, prefixed, rom-key and image control lines'),
    ('763321cf7041967c86d18f4b4332107166e82d227224a0351135bcf1e6e134c7', 1227,
     'added the ranker duplicate-arm control line'),
    ('784de2deaf7544619649c42d07d50c6140cfb1aae9655f6dfa104f8c738744db', 1235,
     'added the ranker CLI missing-input, bad-rule, clean and malformed-row control lines'),
    ('f4ee1104f451ccc57aa2e21458c2b3c925340dad68be58a56e0a61074e16f9e5', 1237,
     'added the G1 probe accessor packet and data-phase control lines'),
    ('ce1f68450551a9ce42247af0370cf40fe7184e008b1a91c2091f5014541973e6', 1244,
     'added generated G1 trace selector, capture and ordered event controls'),
    ('383aa0704353580a69e3d14e0a4f82036b1626c18eb7ff546adc447003cd26ba', 1245,
     'added the boot_intc event-register read and write control line'),
    ('8c17fd3a87a4817290d38e9846e6a6f117c43fa44883161b462e25d3c6fb40d8', 1248,
     'added the boot mode identity, PVR identity and VSYNC control lines'),
)

def validate_ledger_pin(ledger_bytes, ledger, history=LEDGER_PINS):
    """Refuses a ledger whose raw bytes or entry count differ from the last pin element; returns that digest.

    The reason word after the fixed prefix is history (the pin list is unusable), digest or entry count."""
    prefix = 'control ledger pin: '
    if not isinstance(history, (tuple, list)) or not history:
        raise ValueError(prefix + 'history is empty')
    for element in history:
        if (not isinstance(element, (tuple, list)) or len(element) != 3
                or not isinstance(element[0], str) or re.fullmatch(r'[0-9a-f]{64}', element[0]) is None
                or type(element[1]) is not int or element[1] < 1
                or not isinstance(element[2], str) or not element[2]):
            raise ValueError(prefix + 'history element is not a lowercase SHA-256, a positive count and a reason')
    digest, count, _ = history[-1]
    if hashlib.sha256(ledger_bytes).hexdigest() != digest:
        raise ValueError(prefix + 'digest differs from the last pin element')
    entries = ledger.get('entries') if isinstance(ledger, dict) else None
    if (len(entries) if isinstance(entries, list) else -1) != count:
        raise ValueError(prefix + 'entry count differs from the last pin element')
    return digest

def prepare_junit(path):
    """A successful old report must never stand in for a new CTest invocation."""
    if path.exists():
        path.unlink()
