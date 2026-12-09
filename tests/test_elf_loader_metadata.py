"""Admit the bounded ELF32 loader provenance (stdlib only, run as python3 -I with asserts on).

Group provenance (portable): derives the 25 dbelf_reason members from the public header, the 26 refusal rows
and 10 positive rows from the case tables, and the 14 existing-code mutants from the fixture; then scans the
tracked sources for a committed ELF image and the loader sources for allocation, I/O, mutable globals and a
struct-cast header read. Reports one PASS line."""
import argparse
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
BINARY_SUFFIXES = ('.bin', '.elf', '.o', '.a', '.so', '.raw', '.img', '.dylib')
# A committed fixture a project owner has explicitly reviewed as project-original would be named here. Today the
# loader corpus is synthesized at test time, so no tracked binary is admitted.
PROJECT_ORIGINAL_BINARIES = ()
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
    print('derived: reasons=%d refusal_rows=%d positive_rows=%d mutants=%d' % (len(names), refusals, positives, mutants))
    print('PASS: elf_loader_provenance reasons=%d refusal_rows=%d positive_rows=%d mutants=%d scans=clean'
          % (len(names), refusals, positives, mutants))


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
