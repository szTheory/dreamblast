"""Sweep many disc images through the headless boot driver and print a stable ladder.

One subprocess per input, a per-input deadline, a bounded stdout read and a
process-group kill. The tool reads no disc content itself: it classifies the
driver's one JSON line and groups the results by the first rung reached.

Standard library only. The histogram is emitted as sorted, compact JSON so its
bytes are stable and can be compared exactly.
"""
import argparse
import json
import math
import os
from pathlib import Path
import runpy
import selectors
import subprocess
import sys
import tempfile
import time

CI_VARIABLES = ('CI', 'GITHUB_ACTIONS', 'GITLAB_CI', 'BUILDKITE', 'CIRCLECI', 'TRAVIS',
                'JENKINS_URL', 'APPVEYOR', 'TF_BUILD')

_TOOLS = Path(__file__).resolve().parent
# Python runs isolated (-I), so the tools directory is not importable by default.
sys.path.insert(0, str(_TOOLS))
import disc_image  # noqa: E402
import probe_classify  # noqa: E402
import probe_rank  # noqa: E402

_VERIFICATION = runpy.run_path(str(_TOOLS / 'verification.py'))
OUTPUT_LIMIT = _VERIFICATION['OUTPUT_LIMIT']
kill_owned_group = _VERIFICATION['kill_owned_group']

PROFILE = 'dreamcast-hle-disc-boot'
PROBE_PROFILE = 'dreamcast-bios-disc-boot'
REGISTRY_PATH = _TOOLS.parent / 'docs' / 'probe-reasons.json'
RULE_PATH = _TOOLS.parent / 'docs' / 'breadth-rule.json'
RUNG_ORDER = ('error', 'refused', 'guest-stop', 'budget', 'returned', 'marker')
BOOT_STATUSES = ('refused', 'guest-stop', 'returned', 'harness-failure')
# Row keys that could carry private data; a probe row refuses any of them or any path-like value.
FORBIDDEN_ROW_KEYS = frozenset({'path', 'file', 'image', 'bios', 'flash', 'marker', 'serial', 'title',
                                'disc_path', 'corpus'})


def _zero_inputs():
    """The one explicit refusal for a sweep that has nothing to run."""
    print('sweep: zero inputs', file=sys.stderr)
    return 2


def _usage_error(message):
    print('sweep: ' + message, file=sys.stderr)
    return 2


def private_guard(repo, output, private_flag):
    """The layered refusal that keeps a private sweep inside git-ignored local/ and out of CI.

    Returns 2 after printing one named token, or None when the output may be written.
    The checks run in a fixed order so each token is reachable on its own."""
    if any(name in os.environ for name in CI_VARIABLES):
        return _usage_error('private_mode_in_ci')
    repo = Path(repo).resolve()
    resolved = Path(output).resolve()
    local = (repo / 'local').resolve()
    under_local = resolved == local or local in resolved.parents
    if under_local and not private_flag:
        return _usage_error('private_mode_requires_flag')
    ignored = subprocess.run(['git', '-C', str(repo), 'check-ignore', '-q', str(resolved)],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if ignored.returncode != 0:
        return _usage_error('private_output_not_ignored')
    if not under_local:
        return _usage_error('private_output_outside_local')
    return None


def project_row(index, rung, key):
    """One classified result projected to an index row, never a path, serial, marker or read list.

    A 1-based index and a known rung are required. An error or refusal keeps its named reason,
    a guest stop keeps the stop name before the page bucket, and every other rung is counts-only."""
    if type(index) is not int or index <= 0:
        raise ValueError('private_row_not_index')
    if rung not in RUNG_ORDER:
        raise ValueError('private_row_not_index')
    if rung in ('error', 'refused'):
        if not isinstance(key, str) or not key:
            raise ValueError('private_row_not_index')
        return {'index': index, 'rung': rung, 'reason': key}
    if rung == 'guest-stop':
        if not isinstance(key, str) or '@' not in key:
            raise ValueError('private_row_not_index')
        stop_name = key.split('@', 1)[0]
        if not stop_name:
            raise ValueError('private_row_not_index')
        return {'index': index, 'rung': rung, 'stop_name': stop_name}
    return {'index': index, 'rung': rung}


def _timeout_scale():
    """The sanitizer multiplier, defaulting to one; a bad value is refused, not ignored."""
    text = os.environ.get('DREAMBLAST_TIMEOUT_SCALE', '1.0')
    try:
        value = float(text)
    except (TypeError, ValueError):
        return None
    if not math.isfinite(value) or value <= 0:
        return None
    return value


def _report(stdout):
    """The parsed boot report, or None when stdout is not exactly one accepted schema line.

    Schema 1 is the shipped HLE line and schema 2 is the boot-profile probe line; the profile
    must match its schema, so one lane cannot silently accept the other's report."""
    lines = stdout.decode('utf-8', 'replace').splitlines()
    if len(lines) != 1 or not lines[0].strip():
        return None
    try:
        report = json.loads(lines[0])
    except (TypeError, ValueError):
        return None
    if not isinstance(report, dict):
        return None
    schema, profile = report.get('schema'), report.get('profile')
    if not ((schema == 1 and profile == PROFILE) or (schema == 2 and profile == PROBE_PROFILE)):
        return None
    if report.get('status') not in BOOT_STATUSES:
        return None
    return report


def classify(returncode, stdout, stderr, expected_marker):
    """Map one finished run to (rung, key) exactly as the ladder documents.

    A deadline is passed as returncode None by the runner; an oversized stdout is
    judged before a signal because the runner kills the child on overflow."""
    if returncode is None:
        return 'error', 'timeout'
    if len(stdout) > OUTPUT_LIMIT:
        return 'error', 'oversized'
    if returncode < 0:
        return 'error', 'signal:%d' % -returncode
    report = _report(stdout)
    if report is None:
        return 'error', 'unparseable'
    if returncode == 0 and stderr:
        return 'error', 'stderr'
    if returncode == 5:
        return 'error', 'exit:5'
    if returncode == 3:
        return 'refused', str(report.get('reason', 'refused'))
    if returncode == 4:
        if report.get('stop') == 0:
            return 'budget', 'budget'
        name = str(report.get('stop_name', 'stop'))
        pc = report.get('pc', 0)
        if not isinstance(pc, int):
            pc = 0
        return 'guest-stop', '%s@0x%05x' % (name, pc >> 12)
    if returncode == 0:
        marker = expected_marker.hex() if isinstance(expected_marker, (bytes, bytearray)) else str(expected_marker)
        if report.get('serial_hex') == marker:
            return 'marker', marker
        return 'returned', 'returned'
    return 'error', 'exit:%d' % returncode


def run_one(driver, path, timeout, arguments=None):
    """Run one driver process; returns (returncode or None for a deadline, stdout, stderr).

    arguments(path) builds the command for the probe lane; without it the command is exactly the
    shipped [driver, '--disc', path]. The child leads its own session so the deadline can kill the
    whole group. A PermissionError that outlasts the kill bound is raised, never reported as killed."""
    command = arguments(path) if arguments is not None else [driver, '--disc', path]
    process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                               start_new_session=True)
    deadline = time.monotonic() + timeout
    buffers = {process.stdout: bytearray(), process.stderr: bytearray()}
    timed_out = False
    oversized = False
    try:
        with selectors.DefaultSelector() as selector:
            for pipe in buffers:
                os.set_blocking(pipe.fileno(), False)
                selector.register(pipe, selectors.EVENT_READ)
            while selector.get_map():
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    timed_out = True
                    break
                for key, _ in selector.select(min(remaining, 0.05)):
                    data = os.read(key.fileobj.fileno(), 8192)
                    if not data:
                        selector.unregister(key.fileobj)
                        continue
                    if key.fileobj is process.stdout:
                        buffers[key.fileobj].extend(data)
                        if len(buffers[key.fileobj]) > OUTPUT_LIMIT:
                            oversized = True
                            break
                    else:
                        room = OUTPUT_LIMIT - len(buffers[key.fileobj])
                        if room > 0:
                            buffers[key.fileobj].extend(data[:room])
                if oversized:
                    break
        if timed_out or oversized:
            kill_owned_group(process)
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                pass
        else:
            try:
                process.wait(timeout=max(0.001, deadline - time.monotonic()))
            except subprocess.TimeoutExpired:
                timed_out = True
                kill_owned_group(process)
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    pass
    except BaseException:
        try:
            kill_owned_group(process)
        except BaseException:
            pass
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            pass
        raise
    finally:
        process.stdout.close()
        process.stderr.close()
    stdout = bytes(buffers[process.stdout])
    stderr = bytes(buffers[process.stderr])
    return (None if timed_out else process.returncode), stdout, stderr


def histogram(results):
    """The stable ladder: rung totals, the booted headline and the sorted groups."""
    counts = {rung: 0 for rung in RUNG_ORDER}
    groups = {}
    for rung, key in results:
        counts[rung] += 1
        groups[(rung, key)] = groups.get((rung, key), 0) + 1
    ordered = sorted(groups.items(), key=lambda item: (-item[1], RUNG_ORDER.index(item[0][0]), item[0][1]))
    return {
        'schema': 1,
        'total': len(results),
        'ladder': {
            'refused': counts['refused'],
            'booted': counts['guest-stop'] + counts['budget'] + counts['returned'],
            'marker': counts['marker'],
        },
        'rungs': counts,
        'groups': [{'rung': rung, 'key': key, 'count': count} for (rung, key), count in ordered],
    }


def _write_atomic(path, data):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + '.tmp-%d' % os.getpid())
    try:
        temporary.write_bytes(data)
        os.replace(temporary, path)
    finally:
        if temporary.exists():
            temporary.unlink()


def corpus_inputs(roots):
    """Corpus roots in argument order; a directory expands to its .gdi files sorted by relative path."""
    paths = []
    for root in roots:
        path = Path(root)
        if path.is_dir():
            paths.extend(str(found) for found in sorted(path.rglob('*.gdi'),
                                                        key=lambda item: item.relative_to(path).as_posix()))
        else:
            paths.append(str(path))
    return paths


def generate_inputs(count, seed, directory):
    """N good variant-a discs with seeds seed..seed+N-1, each with its own expected marker."""
    paths, markers = [], []
    for index in range(count):
        disc = disc_image.build(seed + index, 'a')
        paths.append(str(disc.write(Path(directory) / ('disc%04d' % index))))
        markers.append(disc_image.marker_for(seed + index))
    return paths, markers


def _sweep(driver, paths, markers, timeout, json_path):
    results = []
    for path, marker in zip(paths, markers):
        try:
            returncode, stdout, stderr = run_one(driver, path, timeout)
        except OSError:
            results.append(('error', 'spawn'))
            continue
        results.append(classify(returncode, stdout, stderr, marker))
    report = histogram(results)
    text = json.dumps(report, sort_keys=True, separators=(',', ':')) + '\n'
    sys.stdout.write(text)
    if json_path:
        _write_atomic(json_path, text.encode('utf-8'))
    return 0


def _counts_only(results):
    """The histogram's counts without any group key, so no marker hex or reason can leak into a summary."""
    report = histogram(results)
    return {'schema': report['schema'], 'total': report['total'],
            'ladder': report['ladder'], 'rungs': report['rungs']}


def probe_arguments(driver, bios, flash, budget=None, stage_budgets=(), repeat=None):
    """Build the probe command for one image; a missing flash is omitted so the driver generates one."""
    def build(path):
        command = [driver, '--bios', bios]
        if flash is not None:
            # The probe driver refuses --flash without --flash-source; the sweep's private mode
            # supplies the owner flash the caller named, so the source is the owner's.
            command += ['--flash', flash, '--flash-source', 'owner']
        command += ['--disc', path]
        if budget is not None:
            command += ['--budget', str(budget)]
        for item in stage_budgets:
            command += ['--stage-budget', item]
        if repeat is not None:
            command += ['--repeat', str(repeat)]
        return command
    return build


def probe_result(returncode, stdout, stderr):
    """Map one finished probe process to ('error', key) or ('observation', report).

    A deadline is passed as returncode None by the runner; an oversized stdout is judged before a
    signal. A timeout stays an error class and never enters the ladder. Only a schema:2 probe report
    is an observation, so a default-build schema:1 refusal is an error row, not a classification
    crash."""
    if returncode is None:
        return 'error', 'timeout'
    if len(stdout) > OUTPUT_LIMIT:
        return 'error', 'oversized'
    if returncode < 0:
        return 'error', 'signal:%d' % -returncode
    report = _report(stdout)
    if report is None:
        return 'error', 'unparseable'
    if report.get('schema') != 2:
        return 'error', 'schema'
    if returncode == 5:
        return 'error', 'exit:5'
    if returncode == 0 and stderr:
        return 'error', 'stderr'
    if returncode not in (0, 3, 4):
        return 'error', 'exit:%d' % returncode
    return 'observation', report


def _path_like(value):
    """Whether a detail value carries a path, a private key or a drive-letter string."""
    if isinstance(value, dict):
        for key, item in value.items():
            if key in FORBIDDEN_ROW_KEYS or _path_like(item):
                return True
        return False
    if isinstance(value, (list, tuple)):
        return any(_path_like(item) for item in value)
    if isinstance(value, str):
        return '/' in value or '\\' in value or (len(value) > 1 and value[1] == ':')
    return False


def project_probe_row(index, observation, registry):
    """One classified probe result projected to an index-only row.

    The classifier reads the registry; a non-positive index, an unknown stage or code, or any
    path-like key is refused. No path, title, serial or marker leaves this function."""
    if type(index) is not int or index <= 0:
        raise ValueError('private_row_not_index')
    if not isinstance(observation, dict):
        raise ValueError('private_row_not_index')
    verdict = probe_classify.classify(observation, registry)
    stage = verdict.get('stage')
    if stage is not None and stage not in registry.get('stages', ()):
        raise ValueError('private_row_not_index')
    try:
        probe_classify.entry_for_code(registry, verdict.get('code'))
    except KeyError:
        raise ValueError('private_row_not_index')
    detail = verdict.get('detail')
    if not isinstance(detail, dict):
        raise ValueError('private_row_not_index')
    # The marker is an image identifier, not a publishable detail, so the row keeps its presence
    # only through the code and never the value; a valid marker observation must not abort the run.
    detail = {key: value for key, value in detail.items() if key != 'marker'}
    if _path_like(detail):
        raise ValueError('private_row_not_index')
    return {'index': index, 'stage': stage, 'code': verdict['code'], 'name': verdict['name'],
            'class': verdict['class'], 'detail': detail}


def probe_histogram(rows):
    """Counts by stage name and code name only; a timeout or other error stays out of the ladder."""
    stages, codes = {}, {}
    errors = 0
    for row in rows:
        if 'error' in row:
            errors += 1
            continue
        stage = row.get('stage')
        if isinstance(stage, str):
            stages[stage] = stages.get(stage, 0) + 1
        name = row.get('name')
        if isinstance(name, str):
            codes[name] = codes.get(name, 0) + 1
    return {'schema': 2, 'total': len(rows), 'errors': errors,
            'stages': dict(sorted(stages.items())), 'codes': dict(sorted(codes.items()))}


def probe_input_guard(repo, inputs):
    """Every probe input must resolve under <repo>/local/retail/ and be git-ignored.

    Returns 2 after printing one named token, or None when every input is allowed. The containment
    root is exactly local/retail/ and is never widened."""
    repo = Path(repo).resolve()
    retail = (repo / 'local' / 'retail').resolve()
    for item in inputs:
        resolved = Path(item).resolve()
        if resolved != retail and retail not in resolved.parents:
            return _usage_error('private_input_outside_retail')
        ignored = subprocess.run(['git', '-C', str(repo), 'check-ignore', '-q', str(resolved)],
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if ignored.returncode != 0:
            return _usage_error('private_input_not_ignored')
    return None


def _probe_output_guard(repo, output):
    """The probe index may live only under <repo>/local/retail/, not the wider local/."""
    repo = Path(repo).resolve()
    resolved = Path(output).resolve()
    retail = (repo / 'local' / 'retail').resolve()
    if resolved != retail and retail not in resolved.parents:
        return _usage_error('private_output_outside_retail')
    return None


def _sweep_probe_private(driver, paths, timeout, output, registry, rule, builder):
    """Run each probe image in sorted path order and write index-only rows, index.tsv, counts and rank."""
    output = Path(output)
    ordered = sorted(paths, key=lambda item: Path(item).as_posix())
    rows = []
    for index, path in enumerate(ordered, 1):
        try:
            returncode, stdout, stderr = run_one(driver, path, timeout, arguments=builder)
        except OSError:
            rows.append({'index': index, 'error': 'spawn'})
            continue
        kind, payload = probe_result(returncode, stdout, stderr)
        if kind == 'error':
            rows.append({'index': index, 'error': payload})
        else:
            try:
                rows.append(project_probe_row(index, payload, registry))
            except (ValueError, KeyError):
                rows.append({'index': index, 'error': 'classification'})
    for row in rows:
        text = json.dumps(row, sort_keys=True) + '\n'
        _write_atomic(output / ('probe-%04d.json' % row['index']), text.encode('utf-8'))
    index_text = ''.join('%d\t%s\n' % (index, path) for index, path in enumerate(ordered, 1))
    _write_atomic(output / 'index.tsv', index_text.encode('utf-8'))
    summary = probe_histogram(rows)
    text = json.dumps(summary, sort_keys=True, separators=(',', ':')) + '\n'
    _write_atomic(output / 'summary.json', text.encode('utf-8'))
    # The ranker reads only the projected row fields, so no path, title, serial, marker or hash reaches it.
    ranking = probe_rank.rank(rows, registry, rule)
    rank_text = json.dumps(ranking, sort_keys=True, separators=(',', ':')) + '\n'
    _write_atomic(output / 'rank.json', rank_text.encode('utf-8'))
    print('sweep: probe total=%d errors=%d' % (summary['total'], summary['errors']))
    return 0


def _sweep_private(driver, pairs, timeout, output):
    """Run each input in sorted path order and write index-only rows plus a counts-only summary."""
    output = Path(output)
    results = []
    for path, marker in sorted(pairs, key=lambda item: Path(item[0]).as_posix()):
        try:
            returncode, stdout, stderr = run_one(driver, path, timeout)
        except OSError:
            results.append(('error', 'spawn'))
            continue
        results.append(classify(returncode, stdout, stderr, marker))
    for index, (rung, key) in enumerate(results, 1):
        row = project_row(index, rung, key)
        text = json.dumps(row, sort_keys=True) + '\n'
        _write_atomic(output / ('disc-%04d.json' % index), text.encode('utf-8'))
    summary = _counts_only(results)
    text = json.dumps(summary, sort_keys=True, separators=(',', ':')) + '\n'
    _write_atomic(output / 'summary.json', text.encode('utf-8'))
    print('sweep: private total=%d refused=%d booted=%d marker=%d' % (
        summary['total'], summary['ladder']['refused'], summary['ladder']['booted'],
        summary['ladder']['marker']))
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True)
    parser.add_argument('--corpus', action='append', default=[])
    parser.add_argument('--generate', type=int)
    parser.add_argument('--seed', type=int, default=1)
    parser.add_argument('--timeout', type=float, default=None)
    parser.add_argument('--json')
    parser.add_argument('--output')
    parser.add_argument('--private-corpus', action='store_true')
    parser.add_argument('--probe', action='store_true')
    parser.add_argument('--bios')
    parser.add_argument('--flash')
    parser.add_argument('--budget', type=int)
    parser.add_argument('--stage-budget', action='append', default=[])
    parser.add_argument('--repeat', type=int)
    args = parser.parse_args(argv)

    if args.probe:
        if not args.output:
            return _usage_error('--probe requires --output')
        if not args.bios:
            return _usage_error('--probe requires --bios')
    if args.private_corpus and not args.output:
        return _usage_error('--private-corpus requires --output')
    if args.output is not None:
        refused = private_guard(Path(__file__).resolve().parent.parent, args.output, args.private_corpus)
        if refused is not None:
            return refused
    if args.probe:
        refused = _probe_output_guard(Path(__file__).resolve().parent.parent, args.output)
        if refused is not None:
            return refused
        if not args.private_corpus:
            return _usage_error('private_mode_requires_flag')
    if args.private_corpus and args.json:
        return _usage_error('--json is not available in private mode')

    if args.probe and args.generate is not None:
        return _usage_error('--generate is not available in probe mode')
    if args.corpus and args.generate is not None:
        return _usage_error('--corpus and --generate are exclusive')
    if args.generate is not None and args.generate < 0:
        return _usage_error('--generate must be non-negative')
    if args.generate == 0:
        return _zero_inputs()
    if not args.corpus and args.generate is None:
        return _zero_inputs()

    scale = _timeout_scale()
    if scale is None:
        return _usage_error('invalid DREAMBLAST_TIMEOUT_SCALE')
    # The probe uses the CONTEXT-locked 120 s wall clock; the HLE path keeps its 20 s default.
    timeout_value = args.timeout if args.timeout is not None else (120.0 if args.probe else 20.0)
    if not math.isfinite(timeout_value) or timeout_value <= 0:
        return _usage_error('invalid --timeout')
    timeout = timeout_value * scale
    driver = str(Path(args.driver).resolve())
    if not Path(driver).is_file():
        return _usage_error('driver not found')

    if args.probe:
        paths = corpus_inputs(args.corpus)
        if not paths:
            return _zero_inputs()
        guarded = paths + [args.bios] + ([args.flash] if args.flash is not None else [])
        refused = probe_input_guard(Path(__file__).resolve().parent.parent, guarded)
        if refused is not None:
            return refused
        registry = probe_classify.load_registry(REGISTRY_PATH)
        try:
            rule = probe_rank.load_rule(RULE_PATH)
        except (OSError, ValueError) as error:
            return _usage_error(str(error) or 'rule_invalid')
        builder = probe_arguments(driver, args.bios, args.flash, args.budget, args.stage_budget,
                                  args.repeat)
        return _sweep_probe_private(driver, paths, timeout, args.output, registry, rule, builder)

    if args.generate is not None:
        with tempfile.TemporaryDirectory(prefix='dreamblast-sweep-') as temporary:
            paths, markers = generate_inputs(args.generate, args.seed, temporary)
            if not paths:
                return _zero_inputs()
            if args.output is not None:
                return _sweep_private(driver, list(zip(paths, markers)), timeout, args.output)
            print('sweep: mode=generate', file=sys.stderr)
            return _sweep(driver, paths, markers, timeout, args.json)

    paths = corpus_inputs(args.corpus)
    if not paths:
        return _zero_inputs()
    marker = disc_image.marker_for(args.seed)
    if args.output is not None:
        return _sweep_private(driver, [(path, marker) for path in paths], timeout, args.output)
    print('sweep: mode=corpus seed=%d expected_marker=%s' % (args.seed, marker.hex()), file=sys.stderr)
    return _sweep(driver, paths, [marker] * len(paths), timeout, args.json)


if __name__ == '__main__':
    raise SystemExit(main())
