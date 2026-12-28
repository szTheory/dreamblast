"""Record and check the host per-frame budget against the libretro adapter's pacing defines.

The record is evidence, not a retune: the four defines are parsed from the source
without eval, the derived work per frame is recomputed, and a record that names a
different constant, a different status or a malformed measurement is refused.

Standard library only.
"""
import argparse
import ast
import json
import math
import os
from pathlib import Path
import re
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / 'tools' / 'libretro' / 'dreamblast_libretro.c'
SOURCE_RELATIVE = 'tools/libretro/dreamblast_libretro.c'
HARNESS_RELATIVE = 'tools/libretro_harness.py'
CONSTANT_NAMES = ('DB_LIBRETRO_SLICE_WORK', 'DB_LIBRETRO_MAX_SLICES',
                  'DB_LIBRETRO_FRAME_NS', 'DB_LIBRETRO_STALL_CAP_NS')
RECORD_KEYS = {'schema', 'status', 'guest_instructions_per_frame', 'constants',
               'measured', 'platform', 'source', 'harness'}
MEASURED_KEYS = {'run_seconds', 'terminal_seconds', 'samples', 'clock', 'stage', 'seed'}
PLATFORM_KEYS = {'name', 'architecture'}
DEFINE = re.compile(r'^\s*#define\s+(DB_LIBRETRO_\w+)\s+(.+?)\s*$', re.MULTILINE)


class Refusal(Exception):
    """A named refusal; the message is the reason."""


def _integer_expression(text):
    """Evaluate only integer literals and +, -, * and integer / without eval."""
    text = re.sub(r'UINT(?:32|64)_C', '', text)
    text = re.sub(r'(?<=\d)[uU]\b', '', text)
    try:
        tree = ast.parse(text.strip(), mode='eval')
    except SyntaxError:
        raise Refusal('constant is not an integer expression')
    return _evaluate(tree)


def _evaluate(node):
    if isinstance(node, ast.Expression):
        return _evaluate(node.body)
    if isinstance(node, ast.Constant) and type(node.value) is int:
        return node.value
    if isinstance(node, ast.BinOp):
        left, right = _evaluate(node.left), _evaluate(node.right)
        if isinstance(node.op, ast.Add):
            return left + right
        if isinstance(node.op, ast.Sub):
            return left - right
        if isinstance(node.op, ast.Mult):
            return left * right
        if isinstance(node.op, ast.Div):
            if right == 0:
                raise Refusal('constant divides by zero')
            return left // right
    raise Refusal('constant uses an operator or literal outside integer arithmetic')


def parse_constants(source_text):
    """The four adapter pacing defines, evaluated from their integer expressions."""
    found = {}
    for match in DEFINE.finditer(source_text):
        name = match.group(1)
        if name in CONSTANT_NAMES:
            found[name] = _integer_expression(match.group(2))
    missing = [name for name in CONSTANT_NAMES if name not in found]
    if missing:
        raise Refusal('missing define: ' + ', '.join(missing))
    return {name: found[name] for name in CONSTANT_NAMES}


def _finite(value, label, minimum, inclusive):
    if type(value) not in (int, float):
        raise Refusal(label + ' must be a finite number')
    try:
        finite = math.isfinite(value)
    except (OverflowError, TypeError):
        finite = False
    if not finite:
        raise Refusal(label + ' must be a finite number')
    if inclusive and value < minimum:
        raise Refusal(label + ' is outside its allowed range')
    if not inclusive and value <= minimum:
        raise Refusal(label + ' is outside its allowed range')
    return value


def check_record(record, source_text):
    """Refuse any record whose shape, constants, derived work or measurement differs."""
    if not isinstance(record, dict) or set(record) != RECORD_KEYS:
        raise Refusal('record keys differ')
    if record['schema'] != 1:
        raise Refusal('record schema must be 1')
    if record['status'] != 'unchanged':
        raise Refusal('record status must be unchanged')
    constants = parse_constants(source_text)
    if record['constants'] != constants:
        raise Refusal('record constants differ from the source')
    derived = constants['DB_LIBRETRO_SLICE_WORK'] * constants['DB_LIBRETRO_MAX_SLICES']
    if record['guest_instructions_per_frame'] != derived:
        raise Refusal('guest instructions per frame differ from the source')
    measured = record['measured']
    if not isinstance(measured, dict) or set(measured) != MEASURED_KEYS:
        raise Refusal('measured keys differ')
    _finite(measured['run_seconds'], 'run_seconds', 0, inclusive=False)
    _finite(measured['terminal_seconds'], 'terminal_seconds', 0, inclusive=True)
    if measured['samples'] != 3:
        raise Refusal('measured samples must be 3')
    if measured['clock'] != 'process_cpu_time':
        raise Refusal('measured clock must be process_cpu_time')
    if measured['stage'] != 'disc':
        raise Refusal('measured stage must be disc')
    if measured['seed'] != 7:
        raise Refusal('measured seed must be 7')
    platform = record['platform']
    if not isinstance(platform, dict) or set(platform) != PLATFORM_KEYS:
        raise Refusal('platform keys differ')
    if not all(isinstance(platform[key], str) and platform[key] for key in PLATFORM_KEYS):
        raise Refusal('platform name and architecture must be nonempty')
    if record['source'] != SOURCE_RELATIVE:
        raise Refusal('record source path differs')
    if record['harness'] != HARNESS_RELATIVE:
        raise Refusal('record harness path differs')


def build_record(report, source_text, platform_name, platform_architecture):
    """A complete record from one passing disc-stage report, validated before it is written."""
    if not isinstance(report, dict):
        raise Refusal('harness report must be an object')
    if report.get('status') != 'passed':
        raise Refusal('harness report status must be passed')
    if report.get('stage') != 'disc':
        raise Refusal('harness report stage must be disc')
    work = report.get('terminal_work')
    if not isinstance(work, dict):
        raise Refusal('harness report lacks terminal_work')
    run_seconds = _finite(work.get('run_seconds'), 'run_seconds', 0, inclusive=False)
    terminal_seconds = _finite(work.get('terminal_seconds'), 'terminal_seconds', 0, inclusive=True)
    constants = parse_constants(source_text)
    record = {
        'schema': 1,
        'status': 'unchanged',
        'guest_instructions_per_frame': constants['DB_LIBRETRO_SLICE_WORK'] * constants['DB_LIBRETRO_MAX_SLICES'],
        'constants': constants,
        'measured': {
            'run_seconds': run_seconds,
            'terminal_seconds': terminal_seconds,
            'samples': 3,
            'clock': 'process_cpu_time',
            'stage': 'disc',
            'seed': report.get('seed'),
        },
        'platform': {'name': platform_name, 'architecture': platform_architecture},
        'source': SOURCE_RELATIVE,
        'harness': HARNESS_RELATIVE,
    }
    check_record(record, source_text)
    return record


def write_atomic(output, text):
    """Write beside the target and replace it, so no partial record is ever visible."""
    output = Path(output)
    output.parent.mkdir(parents=True, exist_ok=True)
    descriptor, temporary = tempfile.mkstemp(prefix='.' + output.name + '-', suffix='.tmp', dir=output.parent)
    try:
        with os.fdopen(descriptor, 'w') as stream:
            stream.write(text)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, output)
    finally:
        Path(temporary).unlink(missing_ok=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record', action='store_true')
    parser.add_argument('--harness-report')
    parser.add_argument('--output')
    parser.add_argument('--platform-name')
    parser.add_argument('--platform-architecture')
    parser.add_argument('--check')
    args = parser.parse_args(argv)
    try:
        source_text = SOURCE.read_text(encoding='utf-8')
        if args.check:
            record = json.loads(Path(args.check).read_text(encoding='utf-8'))
            check_record(record, source_text)
            print('PASS: host budget record matches the source constants')
            return 0
        if args.record:
            required = (args.harness_report, args.output, args.platform_name, args.platform_architecture)
            if not all(required):
                raise Refusal('--record requires --harness-report, --output, --platform-name and '
                              '--platform-architecture')
            report = json.loads(Path(args.harness_report).read_text(encoding='utf-8'))
            record = build_record(report, source_text, args.platform_name, args.platform_architecture)
            text = json.dumps(record, indent=2, sort_keys=True) + '\n'
            write_atomic(args.output, text)
            print('PASS: host budget record written')
            return 0
        raise Refusal('choose --record or --check')
    except (Refusal, OSError, ValueError) as error:
        print('host-budget: ' + str(error), file=sys.stderr)
        return 2


if __name__ == '__main__':
    raise SystemExit(main())
