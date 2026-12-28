"""Stub-ledger contract: schema 1, a closed evidence vocabulary, one-to-one with the runtime table,
append-only and pinned.

Every control prints one CONTROL line and the file ends with one PASS line. Run with python3 -I (no
site, no user path); the ledger is public and carries no media data, path or hash."""
import copy
import hashlib
import json
from pathlib import Path
import re

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')

root = Path(__file__).resolve().parent.parent
LEDGER = root / 'docs' / 'boot-stub-ledger.json'
SOURCE = root / 'src' / 'db_boot.c'
FILE_CAP = 1048576
HEX = re.compile(r'^0x[0-9a-f]+$')
TABLE = re.compile(r'static const db_boot_stub boot_stubs\[\] = \{(.*?)\n\};', re.S)
ROW = re.compile(
    r'^\s*\{\s*UINT32_C\(0x([0-9a-f]+)\)\s*,\s*UINT32_C\(0x([0-9a-f]+)\)\s*,\s*([0-9]+)U\s*,\s*'
    r'(DB_BOOT_STUB_(?:READ|WRITE)(?:\s*\|\s*DB_BOOT_STUB_(?:READ|WRITE))?)\s*,\s*'
    r'"([^"]*)"\s*,\s*"([^"]*)"\s*\},?\s*$')
VOCABULARY = ('accepted-and-recorded', 'open-bus-declared', 'cache-array-accepted', 'sq-accepted',
              'fixed-synthetic-rtc')
FORBIDDEN = re.compile(r'/(Users|home)/|[A-Za-z]:\\|[0-9a-f]{32,}')
# Each element is (SHA-256 hex of the raw ledger bytes, entry count, reason), in append order. The last
# element is enforced. An earlier element is history: never edit, reorder or remove one; append a new
# element in the same commit that changes the ledger.
LEDGER_PINS = (
    ('b56d74cd3e9c341e313e6f39378e781740213768664f787f7f018cf3dd7fa6b1', 6,
     'initial ledger: the open bus and five accepted-but-unmodelled windows'),
    ('a08ddef68b1045bc2b543532133cec4ffb9d1129f6f6187ebd42e1e70cdf2f2d', 11,
     'appended the store-queue and four cache-array accept-and-record rows'),
    ('b45fc80b196acc7df117b89051b036e805db257044b58dc276d59dbf118b72db', 11,
     'moved the two broad rows to the Phase-44 end state with the G1 security DMA and INTC model and the TMU1/2 model'),
    ('58a119f5f543b750352048e527512110644a2cd49d1a7adfeaee041b8815b7ed', 11,
     'named the Phase-45 PVR model and its unknown-offset recording in the broad Holly row scope'),
)
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def read_text(path):
    with open(path, 'rb') as stream:
        data = stream.read(FILE_CAP + 1)
    assert len(data) <= FILE_CAP, 'input over its byte bound: ' + str(path)
    return data


def strict_json(raw):
    def pairs(items):
        result = {}
        for key, value in items:
            assert key not in result, 'duplicate JSON key: ' + key
            result[key] = value
        return result

    def constant(_):
        raise AssertionError('non-finite JSON number')
    return json.loads(raw.decode('utf-8'), object_pairs_hook=pairs, parse_constant=constant)


def access_name(expression):
    parts = {part.strip() for part in expression.split('|')}
    if parts == {'DB_BOOT_STUB_READ'}:
        return 'read'
    if parts == {'DB_BOOT_STUB_WRITE'}:
        return 'write'
    if parts == {'DB_BOOT_STUB_READ', 'DB_BOOT_STUB_WRITE'}:
        return 'read-write'
    raise AssertionError('unknown access expression: ' + expression)


def parse_rows(source):
    """The runtime boot_stubs rows; every non-blank table line must parse."""
    block = TABLE.search(source)
    assert block, 'no boot_stubs table in src/db_boot.c'
    rows = []
    for line in block.group(1).splitlines():
        if not line.strip():
            continue
        match = ROW.match(line)
        assert match, 'unparsed boot_stubs row: ' + line.strip()
        address, size, width, access, evidence, scope = match.groups()
        rows.append({'address': int(address, 16), 'size': int(size, 16), 'width': int(width),
                     'access': access_name(access), 'evidence': evidence, 'scope': scope})
    return rows


def entry_address(entry):
    address = entry.get('address')
    if address == 'unmapped':
        return 0
    if isinstance(address, str) and HEX.match(address):
        return int(address, 16)
    return None


def contains(address, size, inner_address, inner_size):
    return size != 0 and inner_size != 0 and inner_address >= address and \
        inner_address + inner_size <= address + size


def ledger_errors(ledger, rows):
    """Every contract violation in a ledger dict against the runtime rows; empty means valid."""
    errors = []
    if not isinstance(ledger, dict):
        return ['ledger is not an object']
    if ledger.get('schema') != 1:
        errors.append('schema is not 1')
    if ledger.get('version') != 1:
        errors.append('version is not 1')
    if ledger.get('evidence_labels') != list(VOCABULARY):
        errors.append('evidence vocabulary differs from the closed list')
    entries = ledger.get('entries')
    if not isinstance(entries, list) or not entries:
        errors.append('entries is not a non-empty list')
        return errors
    keys = []
    for entry in entries:
        if not isinstance(entry, dict):
            errors.append('an entry is not an object')
            continue
        address = entry_address(entry)
        if address is None:
            errors.append('malformed address %r' % (entry.get('address'),))
            continue
        width = entry.get('width')
        if type(width) is not int or width not in (0, 1, 2, 4):
            errors.append('bad width for %r' % entry.get('address'))
        if entry.get('access') not in ('read', 'write', 'read-write'):
            errors.append('bad access for %r' % entry.get('address'))
        if entry.get('evidence') not in VOCABULARY:
            errors.append('unknown evidence label for %r' % entry.get('address'))
        if not isinstance(entry.get('scope'), str) or not entry.get('scope'):
            errors.append('missing scope for %r' % entry.get('address'))
        keys.append((address, width))
    if len(set(keys)) != len(keys):
        errors.append('duplicate address and width key')
    if len(entries) != len(rows):
        errors.append('entry count differs from the runtime table')
    for entry, row in zip(entries, rows):
        if entry_address(entry) != row['address']:
            errors.append('address differs from the runtime row')
        if entry.get('width') != row['width']:
            errors.append('width differs from the runtime row')
        if entry.get('access') != row['access']:
            errors.append('access differs from the runtime row')
        if entry.get('evidence') != row['evidence']:
            errors.append('evidence differs from the runtime row')
    if not any(entry.get('address') == 'unmapped' and entry.get('evidence') == 'open-bus-declared'
               for entry in entries):
        errors.append('the open-bus row is missing or mislabeled')
    return errors


def order_errors(rows):
    """A narrower window must precede a broader window that fully contains it."""
    errors = []
    for i, outer in enumerate(rows):
        for j, inner in enumerate(rows):
            if i < j and contains(outer['address'], outer['size'], inner['address'], inner['size']):
                errors.append('a broader row precedes a narrower row it contains')
    return errors


def owner_errors(entries):
    errors = []
    for entry in entries:
        for value in entry.values():
            if isinstance(value, str) and FORBIDDEN.search(value):
                errors.append('an entry carries a path or a hash')
    return errors


def pin_errors(raw, ledger):
    digest, count, _ = LEDGER_PINS[-1]
    errors = []
    if hashlib.sha256(raw).hexdigest() != digest:
        errors.append('digest differs from the last pin element')
    if len(ledger.get('entries') or ()) != count:
        errors.append('entry count differs from the last pin element')
    return errors


def main():
    source = read_text(SOURCE).decode('utf-8')
    raw = read_text(LEDGER)
    ledger = strict_json(raw)
    rows = parse_rows(source)
    assert len(rows) == 11, len(rows)
    control('runtime-table: %d boot_stubs rows parsed from src/db_boot.c' % len(rows))

    errors = ledger_errors(ledger, rows)
    assert errors == [], errors
    control('ledger: schema 1, version 1, closed evidence vocabulary, %d entries' % len(ledger['entries']))
    control('one-to-one: address, width, access and evidence match the runtime rows')
    control('open-bus: the unmapped row is labeled open-bus-declared')

    errors = order_errors(rows)
    assert errors == [], errors
    control('ordering: every narrower window precedes a broader window that contains it')

    errors = owner_errors(ledger['entries'])
    assert errors == [], errors
    control('owner-data: no entry carries a path or a hash')

    errors = pin_errors(raw, ledger)
    assert errors == [], errors
    control('pin: raw digest and entry count match the last LEDGER_PINS element')

    def mutated(mutate):
        candidate = copy.deepcopy(ledger)
        mutate(candidate)
        return ledger_errors(candidate, rows)

    cases = (
        ('removed-row', lambda l: l['entries'].pop(), 'entry count differs from the runtime table'),
        ('changed-address', lambda l: l['entries'][1].__setitem__('address', '0x005f7000'),
         'address differs from the runtime row'),
        ('duplicate-key', lambda l: l['entries'].append(copy.deepcopy(l['entries'][1])),
         'duplicate address and width key'),
        ('unknown-label', lambda l: l['entries'][1].__setitem__('evidence', 'cache-array-accurate'),
         'unknown evidence label'),
        ('deleted-open-bus', lambda l: l['entries'].pop(0), 'the open-bus row is missing or mislabeled'),
        ('accuracy-claim', lambda l: l['entries'].append(
            {'address': '0x0f000000', 'width': 4, 'access': 'read-write',
             'scope': 'a cache row that claims hit accuracy', 'evidence': 'cache-hit-accurate'}),
         'unknown evidence label'),
    )
    for name, mutate, expected in cases:
        found = mutated(mutate)
        assert any(expected in error for error in found), (name, found)
        control('%s: refused (%s)' % (name, expected))

    wrong = bytearray(raw)
    wrong[-2] = ord(' ') if wrong[-2] != ord(' ') else ord('\n')
    found = pin_errors(bytes(wrong), ledger)
    assert any('digest differs' in error for error in found), found
    control('digest: a changed byte is refused')

    print('PASS: boot_ledger entries=%d controls=%d' % (len(ledger['entries']), controls))


main()
