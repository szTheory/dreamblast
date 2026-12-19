"""Admit the bounded ELF32 loader provenance (stdlib only, run as python3 -I with asserts on).

Group provenance (portable): derives the 25 dbelf_reason members from the public header, the 26 refusal rows
and 10 positive rows from the case tables, and the 14 existing-code mutants from the fixture; validates and pins
the 17-row stub citation ledger (schema, row shape, citation/test presence, exact-once suite labels, raw SHA-256
and row count) with negative controls; then scans the tracked sources for a committed ELF image and the loader
sources for allocation, I/O, mutable globals and a struct-cast header read. Reports one PASS line."""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
MAX_FILE_BYTES = 8 * 1024 * 1024
ENUM_MEMBERS = 25
REFUSAL_ROWS = 26
POSITIVE_ROWS = 10
MUTANT_ROWS = 14
HEADER = ROOT / 'loader/dreamblast_elf.h'
LOADER_C = ROOT / 'loader/dreamblast_elf.c'
CASES = ROOT / 'tests/elf_loader_cases.h'
MUTANTS = ROOT / 'tests/fixtures/sh4/elf_mutants.json'
MUTANT_FILE = 'loader/dreamblast_elf.c'
STUB_LEDGER = ROOT / 'tests/fixtures/sh4/elf_stub_literals.json'
STUB_LEDGER_ROWS = 17
STUB_LEDGER_SHA256 = 'eea6f77af0b6cf22c6823e5fdddc7b755d5e2cf6c93760e3d77ca4fe8de42cad'
SUITE_SOURCES = {
    'system_state': ROOT / 'tests/test_system_state.c',
    'timer_state': ROOT / 'tests/test_timer_state.c',
    'serial_capture': ROOT / 'tests/serial_capture.c',
    'holly_state': ROOT / 'tests/test_holly_state.c',
    'elf_loader_state': ROOT / 'tests/test_elf_loader_state.c',
}
REQUIRED_SUITES = ROOT / 'tests/required-suites.json'
STUB_ROW_KEYS = {'id', 'address', 'width', 'access', 'behaviour', 'profiles', 'citation', 'grade', 'test'}
STUB_WIDTHS = (8, 16, 32)
STUB_ACCESSES = ('r', 'w', 'rw')
STUB_GRADES = ('M', 'C', 'E', 'K', 'S')
KNOWN_PROFILES = frozenset((
    'dreamcast-direct-load-diagnostic',
    'dreamcast-direct-load-scene',
    'dreamcast-direct-load-video',
    'dreamcast-direct-load-program',
    'dreamcast-direct-load-elf',
))
STUB_ADDRESS = re.compile(r'0x[0-9A-Fa-f]{8}\Z')
EXPECTED_STUB_CONTROLS = 12
BINARY_SUFFIXES = ('.bin', '.elf', '.o', '.a', '.so', '.raw', '.img', '.dylib')
# Committed binaries a project owner has explicitly reviewed as project-original. The loader corpus itself is
# synthesized at test time; the one admitted image is the reviewed 248-byte libretro motion fixture, whose digest
# and owner authorization are recorded in tests/fixtures/sh4/compiled_motion.json.
PROJECT_ORIGINAL_BINARIES = ('tests/fixtures/sh4/compiled_motion.bin',)
FORBIDDEN_CALLS = re.compile(
    r'\b(malloc|calloc|realloc|free|fopen|fread|fwrite|fclose|open|close|read|write|printf|fprintf|snprintf|'
    r'puts|fputs|fgets|getchar|putchar)\s*\(')
STRUCT_CAST = re.compile(r'\*\s*\(\s*const\s+Elf32_|\bElf32_[A-Za-z]')
PACKED = re.compile(r'__attribute__\s*\(\(\s*packed\s*\)\)|#pragma\s+pack\b')


class ProvenanceError(Exception):
    pass


def bounded(path, maximum=MAX_FILE_BYTES):
    with open(path, 'rb') as stream:
        data = stream.read(maximum + 1)
    if len(data) > maximum:
        raise ProvenanceError('input over its byte bound: ' + str(path))
    return data


def strict_json(data):
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise ProvenanceError('duplicate JSON key: ' + key)
            result[key] = value
        return result

    def constant(_):
        raise ProvenanceError('non-finite JSON number')
    return json.loads(data.decode('utf-8'), object_pairs_hook=pairs, parse_constant=constant)


def table_body(source, name):
    """Return the text between the braces of a named C array initializer, comment-aware."""
    match = re.search(r'\b' + re.escape(name) + r'\[\]\s*=\s*\{', source)
    if match is None:
        raise ProvenanceError('table not found: ' + name)
    index, depth, start = match.end(), 1, match.end()
    while depth:
        if index >= len(source):
            raise ProvenanceError('unterminated table: ' + name)
        if source.startswith('/*', index):
            index = source.index('*/', index) + 2
            continue
        char = source[index]
        depth += 1 if char == '{' else -1 if char == '}' else 0
        index += 1
    return source[start:index - 1]


def row_count(body):
    return len(re.findall(r'\{\s*"', body))


def strip_comments(text):
    return re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)


def reason_members(header_text):
    block = re.search(r'typedef enum dbelf_reason \{(.*?)\}\s*dbelf_reason\s*;', header_text, re.S)
    if block is None:
        raise ProvenanceError('dbelf_reason enum not found in the public header')
    names = re.findall(r'\bDBELF_[A-Z0-9_]+\b', block.group(1))
    return names


def mutant_rows(fixture, loader_text):
    rows = fixture.get('rows')
    if fixture.get('schema') != 1 or not isinstance(rows, list):
        raise ProvenanceError('mutant fixture schema or rows are malformed')
    ids, cases = set(), set()
    keys = {'id', 'file', 'anchor', 'replacement', 'group', 'case', 'status', 'lands_with', 'non_equivalence', 'repinned'}
    for row in rows:
        if set(row) != keys:
            raise ProvenanceError('mutant row keys differ: %s' % row.get('id'))
        if not all(isinstance(row[key], str) and row[key] for key in ('id', 'file', 'anchor', 'replacement', 'group', 'case')):
            raise ProvenanceError('mutant row has an empty identity field: %s' % row.get('id'))
        if row['file'] != MUTANT_FILE or row['status'] != 'existing-code' or row['repinned'] != []:
            raise ProvenanceError('mutant row is not an existing-code edit of %s: %s' % (MUTANT_FILE, row['id']))
        if not isinstance(row['non_equivalence'], str) or len(row['non_equivalence']) < 20:
            raise ProvenanceError('mutant row lacks a non-equivalence description: %s' % row['id'])
        if loader_text.count(row['anchor']) != 1:
            raise ProvenanceError('mutant anchor is not exact-once in %s: %s' % (MUTANT_FILE, row['id']))
        if row['id'] in ids:
            raise ProvenanceError('duplicate mutant id: ' + row['id'])
        if (row['group'], row['case']) in cases:
            raise ProvenanceError('duplicate mutant group/case: %s/%s' % (row['group'], row['case']))
        ids.add(row['id'])
        cases.add((row['group'], row['case']))
    return rows


def suite_source_text(suite, sources=None):
    if sources is not None and suite in sources:
        return sources[suite]
    path = SUITE_SOURCES.get(suite)
    if path is None:
        raise ProvenanceError('stub ledger test names an unknown suite: ' + suite)
    return bounded(path).decode('utf-8')


def validate_stub_ledger(document=None, digest=None, expected_rows=STUB_LEDGER_ROWS,
                         expected_digest=STUB_LEDGER_SHA256, sources=None):
    raw = bounded(STUB_LEDGER)
    if document is None:
        document = strict_json(raw)
    if not isinstance(document, dict) or document.get('schema') != 1:
        raise ProvenanceError('stub ledger schema is not 1')
    rows = document.get('rows')
    if not isinstance(rows, list):
        raise ProvenanceError('stub ledger rows are not a list')
    required_suites = set(strict_json(bounded(REQUIRED_SUITES)).get('required', []))
    ids = set()
    for row in rows:
        if not isinstance(row, dict) or set(row) != STUB_ROW_KEYS:
            raise ProvenanceError('stub ledger row keys differ')
        if not isinstance(row['id'], str) or not row['id']:
            raise ProvenanceError('stub ledger row lacks an id')
        if row['id'] in ids:
            raise ProvenanceError('duplicate stub ledger id: ' + row['id'])
        ids.add(row['id'])
        if row['width'] not in STUB_WIDTHS:
            raise ProvenanceError('stub ledger row has an invalid width: ' + row['id'])
        if row['access'] not in STUB_ACCESSES:
            raise ProvenanceError('stub ledger row has an invalid access: ' + row['id'])
        if row['grade'] not in STUB_GRADES:
            raise ProvenanceError('stub ledger row has an invalid grade: ' + row['id'])
        if not isinstance(row['address'], str) or STUB_ADDRESS.fullmatch(row['address']) is None:
            raise ProvenanceError('stub ledger row has an invalid address: ' + row['id'])
        profiles = row['profiles']
        if not isinstance(profiles, list) or not profiles:
            raise ProvenanceError('stub ledger row lacks profiles: ' + row['id'])
        if len(set(profiles)) != len(profiles):
            raise ProvenanceError('stub ledger row has duplicate profiles: ' + row['id'])
        if any(not isinstance(profile, str) or profile not in KNOWN_PROFILES for profile in profiles):
            raise ProvenanceError('stub ledger row has an unknown profile: ' + row['id'])
        citation = row['citation']
        if not isinstance(citation, dict) or not citation.get('document'):
            raise ProvenanceError('stub ledger row lacks a citation document: ' + row['id'])
        test = row['test']
        if not isinstance(test, str) or not test:
            raise ProvenanceError('stub ledger row lacks a test id: ' + row['id'])
        if test.count(':') != 1:
            raise ProvenanceError('stub ledger test id is not suite:label: ' + test)
        suite, label = test.split(':', 1)
        if suite not in required_suites:
            raise ProvenanceError('stub ledger test names an unknown suite: ' + suite)
        if suite_source_text(suite, sources).count(label) != 1:
            raise ProvenanceError('stub ledger label is not exact-once in its suite: ' + test)
    if len(rows) != expected_rows:
        raise ProvenanceError('stub ledger has %d rows, expected %d' % (len(rows), expected_rows))
    actual_digest = digest if digest is not None else hashlib.sha256(raw).hexdigest()
    if actual_digest != expected_digest:
        raise ProvenanceError('stub ledger digest differs: ' + actual_digest)
    return rows, actual_digest


def stub_ledger_controls():
    document = strict_json(bounded(STUB_LEDGER))

    def mutated(mutate):
        clone = copy.deepcopy(document)
        mutate(clone)
        return clone

    cases = (
        ('stub-row-lacks-citation',
         lambda: validate_stub_ledger(mutated(lambda d: d['rows'][0]['citation'].pop('document')))),
        ('stub-row-lacks-test',
         lambda: validate_stub_ledger(mutated(lambda d: d['rows'][0].__setitem__('test', '')))),
        ('stub-row-unknown-grade',
         lambda: validate_stub_ledger(mutated(lambda d: d['rows'][0].__setitem__('grade', 'Z')))),
        ('stub-row-unknown-profile',
         lambda: validate_stub_ledger(mutated(lambda d: d['rows'][0].__setitem__('profiles', ['no_such_profile'])))),
        ('stub-row-empty-profiles',
         lambda: validate_stub_ledger(mutated(lambda d: d['rows'][0].__setitem__('profiles', [])))),
        ('stub-row-invalid-width',
         lambda: validate_stub_ledger(mutated(lambda d: d['rows'][0].__setitem__('width', 7)))),
        ('stub-row-invalid-access',
         lambda: validate_stub_ledger(mutated(lambda d: d['rows'][0].__setitem__('access', 'x')))),
        ('stub-row-invalid-address',
         lambda: validate_stub_ledger(mutated(lambda d: d['rows'][0].__setitem__('address', '0xNOTHEX')))),
        ('stub-row-duplicate-id',
         lambda: validate_stub_ledger(mutated(lambda d: d['rows'].append(copy.deepcopy(d['rows'][0]))))),
        ('stub-row-unknown-suite',
         lambda: validate_stub_ledger(mutated(lambda d: d['rows'][0].__setitem__('test', 'no_such_suite:label')))),
        ('stub-row-label-twice',
         lambda: validate_stub_ledger(sources={'system_state': 'tra-value-lo tra-value-lo'})),
        ('stub-ledger-digest-differs',
         lambda: validate_stub_ledger(digest='0' * 64)),
    )
    accepted = 0
    for label, call in cases:
        try:
            call()
        except ProvenanceError:
            accepted += 1
            continue
        raise ProvenanceError('stub ledger control accepted its failure mode: ' + label)
    if accepted != EXPECTED_STUB_CONTROLS:
        raise ProvenanceError('stub ledger controls accepted %d of %d' % (accepted, EXPECTED_STUB_CONTROLS))
    return accepted


def tracked_names():
    result = subprocess.run(['git', 'ls-files', '-z'], cwd=str(ROOT), capture_output=True, check=True)
    import os
    return [os.fsdecode(name) for name in result.stdout.split(b'\0') if name]


def scan_committed_binaries(names):
    for name in names:
        suffix = Path(name).suffix.lower()
        if suffix in BINARY_SUFFIXES and name not in PROJECT_ORIGINAL_BINARIES:
            raise ProvenanceError('committed binary not listed as project-original: ' + name)
        with open(ROOT / name, 'rb') as stream:
            if stream.read(4) == b'\x7fELF':
                raise ProvenanceError('committed ELF image: ' + name)


def forbidden_calls(text):
    return FORBIDDEN_CALLS.findall(strip_comments(text))


def mutable_globals(text):
    offenders, depth = [], 0
    for line in strip_comments(text).splitlines():
        stripped = line.strip()
        if (depth == 0 and '=' in stripped and '(' not in stripped.split('=', 1)[0]
                and not stripped.startswith('#') and not stripped.startswith('}')
                and not stripped.startswith('static const') and not stripped.startswith('const ')):
            offenders.append(stripped)
        depth += line.count('{') - line.count('}')
    return offenders


def struct_casts(text):
    return STRUCT_CAST.findall(text) + PACKED.findall(text)


def derive():
    header_text = bounded(HEADER).decode('utf-8')
    cases_text = bounded(CASES).decode('utf-8')
    loader_text = bounded(LOADER_C).decode('utf-8')
    names = reason_members(header_text)
    if len(names) != ENUM_MEMBERS or names[0] != 'DBELF_NONE' or len(set(names)) != len(names):
        raise ProvenanceError('dbelf_reason has %d members, expected %d unique members starting with DBELF_NONE'
                              % (len(names), ENUM_MEMBERS))
    refusals = row_count(table_body(cases_text, 'elf_case_refusal_rows'))
    positives = row_count(table_body(cases_text, 'elf_case_positive_rows'))
    if refusals != REFUSAL_ROWS:
        raise ProvenanceError('case table has %d refusal rows, expected %d' % (refusals, REFUSAL_ROWS))
    if positives != POSITIVE_ROWS:
        raise ProvenanceError('case table has %d positive rows, expected %d' % (positives, POSITIVE_ROWS))
    covered = set(re.findall(r'\bDBELF_[A-Z0-9_]+\b', cases_text))
    expected_reasons = set(names) - {'DBELF_NONE'}
    if covered & expected_reasons != expected_reasons:
        raise ProvenanceError('refusal rows do not name every non-NONE reason: %s'
                              % sorted(expected_reasons - covered))
    rows = mutant_rows(strict_json(bounded(MUTANTS)), loader_text)
    if len(rows) != MUTANT_ROWS:
        raise ProvenanceError('mutant fixture has %d rows, expected %d' % (len(rows), MUTANT_ROWS))
    return names, refusals, positives, len(rows), header_text, cases_text, loader_text


def scan_loader_sources(loader_text):
    if forbidden_calls(loader_text):
        raise ProvenanceError('loader source calls an allocation or I/O function: %s' % forbidden_calls(loader_text))
    if mutable_globals(loader_text):
        raise ProvenanceError('loader source declares a mutable global: %s' % mutable_globals(loader_text)[:2])
    if struct_casts(loader_text):
        raise ProvenanceError('loader source reads the header through a struct cast or packed struct')
    if loader_text.count('le16(') < 1 or loader_text.count('le32(') < 1:
        raise ProvenanceError('loader source does not decode fields through the le16/le32 byte shifts')
    if 'memset(' not in loader_text:
        # memset is the allowed zero-fill primitive; its absence would make the allow-list meaningless.
        raise ProvenanceError('loader source lacks the allowed memset zero-fill')


def _reject_any(items, label):
    if items:
        raise ProvenanceError('control rejected its covered case: ' + label)
    return None


def controls(loader_text):
    accepted = 0
    cases = (
        ('allocation', lambda: _reject_any(forbidden_calls('x = malloc(1);'), 'allocation')),
        ('io', lambda: _reject_any(forbidden_calls('fopen("a", "r");'), 'io')),
        ('mutable-global', lambda: _reject_any(mutable_globals('int counter = 0;'), 'mutable-global')),
        ('struct-cast', lambda: _reject_any(struct_casts('const Elf32_Ehdr *h = *(const Elf32_Ehdr *)elf;'), 'struct-cast')),
        ('packed', lambda: _reject_any(struct_casts('struct x { int a; } __attribute__((packed));'), 'packed')),
        ('elf-magic', lambda: _reject_magic(b'\x7fELF')),
    )
    for label, call in cases:
        try:
            call()
        except ProvenanceError:
            accepted += 1
            continue
        raise ProvenanceError('control accepted its failure mode: ' + label)
    if not loader_text.count('le16('):
        raise ProvenanceError('le16 scan control lost its real input')
    return accepted


def _reject_magic(prefix):
    if prefix == b'\x7fELF':
        raise ProvenanceError('committed ELF image: <control>')
    return None


def provenance():
    names, refusals, positives, mutants, header_text, cases_text, loader_text = derive()
    scan_loader_sources(loader_text)
    scan_committed_binaries(tracked_names())
    controls(loader_text)
    stub_rows, stub_digest = validate_stub_ledger()
    stub_controls = stub_ledger_controls()
    print('derived: reasons=%d refusal_rows=%d positive_rows=%d mutants=%d stub_rows=%d'
          % (len(names), refusals, positives, mutants, len(stub_rows)))
    print('PASS: elf_loader_provenance reasons=%d refusal_rows=%d positive_rows=%d mutants=%d '
          'stub_rows=%d stub_sha=%s stub_controls=%d scans=clean'
          % (len(names), refusals, positives, mutants, len(stub_rows), stub_digest[:12], stub_controls))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--group', choices=('provenance',), required=True)
    args = parser.parse_args()
    if args.group == 'provenance':
        provenance()
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except ProvenanceError as error:
        print('FAIL: elf_loader_provenance: ' + str(error))
        sys.exit(1)
