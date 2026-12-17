"""Compares the booted private state with the declared handoff list, in both directions."""
import json
from pathlib import Path
import secrets
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / 'tools'))
import disc_image  # noqa: E402

program = Path(sys.argv[1]).resolve()
declared = json.loads((root / 'tests/fixtures/disc/handoff.json').read_text())
SOURCES = {'chosen by us', 'mc.pp.se/dc/ip.bin.html', 'mc.pp.se/dc/syscalls.html'}
launches = 0


def run_state(gdi, other, skipped=None):
    global launches
    launches += 1
    done = subprocess.run([str(program), str(gdi), str(other)] + ([skipped] if skipped else []), capture_output=True, text=True, timeout=30)
    assert done.returncode == 0 and 'PASS: disc_boot_state' in done.stdout, (done.returncode, done.stderr)
    state, span, outside, units, deltas, serial, lifecycle = {}, None, None, [], [], None, []
    for line in done.stdout.splitlines():
        parts = line.split()
        if parts[0] == 'STATE':
            assert parts[1] not in state, parts[1]
            state[parts[1]] = int(parts[2], 16)
        elif parts[0] == 'SPAN':
            span = (int(parts[1], 16), int(parts[2]), bytes.fromhex(parts[3]))
        elif parts[0] == 'OUTSIDE':
            outside = int(parts[1])
        elif parts[0] == 'UNIT':
            units.append(' '.join(parts[1:]))
        elif parts[0] == 'LIFECYCLE':
            lifecycle.append(parts[1])
        elif parts[0] == 'DELTA':
            deltas.append(tuple(parts[1:]))
        elif parts[0] == 'SERIAL':
            serial = (int(parts[1]), int(parts[2]), bytes.fromhex(parts[3]), bytes.fromhex(parts[4]))
    assert span is not None and outside is not None and serial is not None
    return state, span, outside, units, deltas, serial, lifecycle


LIFECYCLE_CASES = ['reset-after-close', 'replace', 'refused-replace', 'second-instance',
                   'gd-reset-load', 'gd-replace-detach']


def lifecycle_problems(lines):
    """Each lifecycle case line must appear exactly once and no other case may appear."""
    found = ['lifecycle ' + name for name in LIFECYCLE_CASES if lines.count(name) != 1]
    return found + ['unexpected lifecycle ' + name for name in sorted(set(lines) - set(LIFECYCLE_CASES))]


UNIT_REASONS = ['%s %s' % (reason, tag) for reason in ('out_of_memory', 'load_refused') for tag in ('fresh', 'run')]


def unit_problems(units):
    """The two reasons no file can reach are proven in the program; each case prints its line, once per matrix."""
    found = ['unit ' + name for name in UNIT_REASONS if units.count(name) != 1]
    found += ['unexpected unit ' + name for name in sorted(set(units) - set(UNIT_REASONS))]
    return found


CAUSES = {'boot_sector_region', 'retained_span_record', 'region_read_by_guest'}
SPAN_NAMES = {'retained_span_address', 'retained_span_length', 'retained_span_bytes'}
WINDOW = (0x8C008000, 0x8C00FFFF)


def declaration_problems(handoff):
    """The declared list itself: closed causes, names that fit them, addresses inside the boot-sector window."""
    found, seen = [], set()
    for entry in handoff['direct_load_delta']:
        key = (entry.get('stage'), entry.get('name'))
        found += ['duplicate %s %s' % key] if key in seen else []
        seen.add(key)
        cause = entry.get('cause')
        if cause not in CAUSES:
            found.append('cause %s %s' % key)
            continue
        if not entry.get('reason'):
            found.append('reason %s %s' % key)
        if (cause == 'retained_span_record') != (entry.get('name') in SPAN_NAMES):
            found.append('name %s %s' % key)
        if cause == 'retained_span_record':
            if 'first' in entry or 'last' in entry:
                found.append('address %s %s' % key)
        elif not (WINDOW[0] <= int(entry['first'], 16) <= int(entry['last'], 16) <= WINDOW[1]):
            found.append('window %s %s' % key)
    return found


def span_relation_problem(name, values):
    """The retained-span difference is bounded: the disc span starts at the boot sector address, the direct
    span at the program entry, the disc span is longer by exactly the boot-sector region, and the bytes that
    differ are exactly that region."""
    try:
        disc, direct = (int(v, 16) for v in values)
    except ValueError:
        return True
    if name == 'retained_span_address':
        return (disc, direct) != (WINDOW[0], 0x8C010000)
    if name == 'retained_span_length':
        return disc - direct != WINDOW[1] - WINDOW[0] + 1
    return (disc, direct) != WINDOW


def delta_problems(handoff, deltas):
    """Printed DELTA lines against the declared list, in both directions."""
    found = declaration_problems(handoff)
    printed = {}
    for stage, name, first, last in deltas:
        if (stage, name) in printed:
            found.append('printed twice %s %s' % (stage, name))
        printed[(stage, name)] = (first, last)
    declared_keys = {(e['stage'], e['name']): e for e in handoff['direct_load_delta']}
    for key in sorted(set(printed) - set(declared_keys)):
        found.append('undeclared %s %s' % key)
    for key in sorted(set(declared_keys) - set(printed)):
        found.append('unobserved %s %s' % key)
    for key in sorted(set(printed) & set(declared_keys)):
        entry = declared_keys[key]
        if entry.get('cause') == 'retained_span_record' and span_relation_problem(key[1], printed[key]):
            found.append('span %s %s' % key)
        if entry.get('cause') == 'boot_sector_region' and tuple(int(v, 16) for v in printed[key]) != (int(entry['first'], 16), int(entry['last'], 16)):
            found.append('addresses %s %s' % key)
    return found


def serial_problems(handoff, serial, disc):
    """The serial bytes that differ are inside the declared guest-read window and are the boot-sector bytes."""
    first, last, from_disc, from_direct = serial
    window = [e for e in handoff['direct_load_delta'] if e['cause'] == 'region_read_by_guest']
    if len(window) != 1:
        return ['serial window']
    base, top = int(window[0]['first'], 16), int(window[0]['last'], 16)
    found = []
    if not first <= last or last - first > top - base:
        found.append('serial span')
    sector = base - WINDOW[0]
    if from_disc != disc.boot_sector[sector + first:sector + last + 1] or from_direct != bytes(last - first + 1):
        found.append('serial bytes')
    return found


def problems(handoff, state, span, outside, disc):
    """Every difference between the declared list and what was observed; empty means equal."""
    found = []
    layout = set(handoff['layout'])
    entries = {}
    for entry in handoff['values']:
        if entry['name'] in entries:
            found.append('duplicate ' + entry['name'])
        entries[entry['name']] = entry
        if entry.get('source') not in SOURCES:
            found.append('source ' + entry['name'])
    registers = {name for name in entries if name not in layout}
    for name in sorted(set(state) - registers):
        found.append('undeclared ' + name)
    for name in sorted(registers - set(state)):
        found.append('unobserved ' + name)
    for name in sorted(registers & set(state)):
        if int(entries[name]['value'], 16) != state[name]:
            found.append('value ' + name)
    address, length, body = span
    expected = disc.boot_sector + disc.boot_file
    pad = len(disc.boot_file) % 2
    expected += b'\x00' * pad
    observed = {'boot_sector_address': address, 'boot_sector_length': len(disc.boot_sector),
                'boot_file_address': address + len(disc.boot_sector), 'other_ram_zero': outside,
                'odd_length_pad': body[-1] if pad else 0}
    for name in sorted(layout - set(observed)):
        found.append('unobserved ' + name)
    for name in sorted(layout):
        if name not in entries:
            found.append('missing ' + name)
        elif name in observed and int(entries[name]['value'], 16) != observed[name]:
            found.append('value ' + name)
    if body != expected or length != len(expected):
        found.append('span bytes')
    return found


seed = secrets.randbits(32)
try:
    assert len(declared['direct_load_delta']) == 13
    assert {entry['cause'] for entry in declared['direct_load_delta']} == CAUSES
    vector_offsets = (0xB0, 0xB4, 0xB8, 0xBC, 0xC0, 0xE0)
    vectors = {entry['name']: int(entry['address'], 16) for entry in declared['values']
               if entry['name'].startswith('vector_')}
    assert vectors == {'vector_%02x' % offset: 0x8C000000 + offset for offset in vector_offsets}
    for variant in ('a', 'b'):
        disc = disc_image.build(seed, variant)
        other = disc_image.build(seed, 'b' if variant == 'a' else 'a')
        with tempfile.TemporaryDirectory(prefix='dreamblast-handoff-') as temporary, \
                tempfile.TemporaryDirectory(prefix='dreamblast-handoff-other-') as second:
            state, span, outside, units, deltas, serial, lifecycle = run_state(disc.write(temporary), other.write(second))
        assert lifecycle_problems(lifecycle) == [], (variant, lifecycle)
        assert unit_problems(units) == [], (variant, units)
        assert problems(declared, state, span, outside, disc) == [], (variant, seed)
        assert delta_problems(declared, deltas) == [], (variant, seed)
        assert serial_problems(declared, serial, disc) == [], (variant, seed)
        if variant == 'a':
            changed = json.loads(json.dumps(declared))
            for entry in changed['values']:
                if entry['name'] == 'vbr':
                    entry['value'] = '0x8C000004'
            assert problems(changed, state, span, outside, disc) == ['value vbr']
            print('CONTROL changed-value: a changed declared VBR is detected')
            wrong_vector = json.loads(json.dumps(declared))
            next(entry for entry in wrong_vector['values'] if entry['name'] == 'vector_bc')['value'] = '0xFFFFFFB8'
            assert problems(wrong_vector, state, span, outside, disc) == ['value vector_bc']
            print('CONTROL wrong-vector: a changed BIOS vector is detected by name')
            removed = json.loads(json.dumps(declared))
            removed['values'] = [e for e in removed['values'] if e['name'] != 'fpscr']
            assert problems(removed, state, span, outside, disc) == ['undeclared fpscr']
            print('CONTROL removed-entry: a removed declared FPSCR is detected')
            assert unit_problems(units[1:]) == ['unit ' + units[0]] and unit_problems(units + units[:1]) == ['unit ' + units[0]]
            print('CONTROL unit-lines: a removed or repeated unit-level reason line is detected')
            with tempfile.TemporaryDirectory(prefix='dreamblast-handoff-skip-') as skip_a, \
                    tempfile.TemporaryDirectory(prefix='dreamblast-handoff-skip-other-') as skip_b:
                skip_gdi, skip_other = disc.write(skip_a), other.write(skip_b)
                for skipped in ('out_of_memory', 'load_refused'):
                    without = run_state(skip_gdi, skip_other, skipped)[3]
                    assert unit_problems(without) == ['unit %s %s' % (skipped, tag) for tag in ('fresh', 'run')], (skipped, without)
            print('CONTROL unit-cases: a unit-level case that is not run leaves no line and is detected')
            first = json.loads(json.dumps(declared))
            first['direct_load_delta'][0]['first'] = '0x8C008004'
            assert delta_problems(first, deltas) == ['addresses load boot_sector_region']
            print('CONTROL delta-changed-entry: a changed declared region address is detected')
            fewer = json.loads(json.dumps(declared))
            fewer['direct_load_delta'] = [e for e in fewer['direct_load_delta'] if (e['stage'], e['name']) != ('reset', 'retained_span_length')]
            assert delta_problems(fewer, deltas) == ['undeclared reset retained_span_length']
            print('CONTROL delta-removed-entry: a removed declared pair is detected')
            odd = json.loads(json.dumps(declared))
            odd['direct_load_delta'][1]['cause'] = 'guest_wrote_it'
            assert delta_problems(odd, deltas) == ['cause load retained_span_address']
            print('CONTROL delta-open-cause: a cause outside the closed set is detected')
            wide = json.loads(json.dumps(declared))
            [e for e in wide['direct_load_delta'] if e['name'] == 'serial_prefix'][0]['last'] = '0x8C010000'
            assert 'window run serial_prefix' in delta_problems(wide, deltas)
            print('CONTROL delta-outside-window: an address outside the boot-sector window is detected')
            for name, index, text in (('retained_span_address', 0, '0x8C008004'), ('retained_span_length', 0, '0x00008100'),
                                      ('retained_span_bytes', 1, '0x8C010000')):
                changed_span = [list(d) for d in deltas]
                for d in changed_span:
                    if d[0] == 'load' and d[1] == name:
                        d[2 + index] = text
                assert delta_problems(declared, [tuple(d) for d in changed_span]) == ['span load ' + name], name
            print('CONTROL delta-span-bounds: a changed span address, length or retained byte range is detected')
            assert lifecycle_problems(lifecycle[1:]) == ['lifecycle ' + lifecycle[0]]
            print('CONTROL lifecycle-lines: a removed lifecycle case line is detected')
except AssertionError:
    print('seed=%d' % seed, file=sys.stderr)
    raise
assert launches == 4
print('CONTROL gd-lifecycle: reset, reload, replacement and detach matched the handoff contract')
print('PASS: disc_handoff; variants=a,b fields=%d launches=%d' % (len(declared['values']), launches))
