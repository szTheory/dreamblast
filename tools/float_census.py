#!/usr/bin/env python3
"""Counts-only census, ledger predictions and model cross-check for the single-precision float vector files.

Reads only manifest-verified corpus files, never executes or extracts them, and prints and writes counts, names,
sizes and rules only: no record value is ever printed. Every output path is a command-line argument.

  float_census.py --corpus DIR --manifest FILE                       print the census report
  float_census.py ... --report-out FILE                              also write the report to FILE
  float_census.py ... --write-predictions FILE --core-commit HASH    write the ledger predictions
  float_census.py ... --check FILE                                   re-derive the predictions and compare
  float_census.py ... --cross-check                                  recompute every in-lane form with the model
  float_census.py ... --write-breadth FILE --core-commit HASH        add the breadth key to an existing predictions file
"""
import argparse
import collections
import importlib.util
import json
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parent.parent


def load_module(name, relative):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


vectors = load_module('vectors_lane', 'tools/vectors.py')
model = load_module('float_model_lane', 'tools/float_model.py')

FILE_BYTES = 394000
RECORD_BYTES = 788
RECORD_COUNT = 500
STATE_WORDS = 69
STATE_HEADER_BYTES = 8
STATE_BYTES = STATE_HEADER_BYTES + STATE_WORDS * 4
CYCLE_COUNT = 4
CYCLE_BYTES = 44
CYCLES_HEADER_BYTES = 12
OPCODE_COUNT = 5
OPCODES_HEADER_BYTES = 8
FORMAT_RECORD_SIZE = 0x314
FORMAT_STATE_SIZE = 0x11C
HARNESS_SOURCE = 'tests/vector_judge.c'

SR_FD = 1 << 15
FPSCR_DN = 1 << 18
FPSCR_PR = 1 << 19
FPSCR_SZ = 1 << 20
FPSCR_FR = 1 << 21
FPSCR_CAUSE = 0x3F000
FPSCR_FLAG = 0x7C
FPSCR_ENABLE = 0xF80
MASK32 = 0xFFFFFFFF

RULES = ('fd-set', 'reserved-rm', 'dn-clear', 'enable-bits', 'pr-set', 'sz-pr-set', 'fpscr-write-refused',
         'nan-operand-or-result', 'unaligned-data')
RULE_FACTS = {
    'fd-set': 'SR.FD is 1 in the initial state: the FPU-disabled exception is not implemented yet',
    'reserved-rm': 'initial FPSCR rounding mode is 2 or 3: only round to nearest and round toward zero are supported',
    'dn-clear': 'initial FPSCR.DN is 0: denormal results and operands are not modelled',
    'enable-bits': 'an FPSCR exception enable bit is set in the initial state: float traps are not implemented',
    'pr-set': 'initial FPSCR.PR is 1 with SZ=0: double-precision forms are not implemented',
    'sz-pr-set': 'initial FPSCR.SZ and PR are both 1: that mode is not implemented',
    'fpscr-write-refused': 'the value an FPSCR load would store has PR set, a reserved rounding mode, DN clear or an enable bit set',
    'nan-operand-or-result': 'a source or the recorded destination of an arithmetic form is a NaN: NaN payloads are excluded, never rewritten',
    'unaligned-data': 'the effective address of a data access is not a multiple of its size',
}
REFUSED_BY_DESIGN_REASONS = {
    'fdiv': 'division: divide-by-zero and invalid cause and flag semantics belong to the next float phase',
    'fcmp-eq': 'comparison: sets the T bit with its own NaN rules, owned by the next float phase',
    'fcmp-gt': 'comparison: sets the T bit with its own NaN rules, owned by the next float phase',
    'fmac': 'fused multiply-add: single rounding of a product and sum, owned by the next float phase',
    'flds': 'FPUL load from a float register: outside the form set of this phase',
    'fsts': 'FPUL store to a float register: outside the form set of this phase',
    'float': 'integer to float conversion: rounding mode use is owned by the next float phase',
    'ftrc': 'float to integer truncation: saturation rules are owned by the next float phase',
    'fneg': 'sign flip: outside the form set of this phase',
    'fabs': 'sign clear: outside the form set of this phase',
    'fsqrt': 'square root: invalid-operation semantics are owned by the next float phase',
    'fldi0': 'constant load: outside the form set of this phase',
    'fldi1': 'constant load: outside the form set of this phase',
}
UNKNOWN_FORM = 'unknown'


class CensusRefusal(ValueError):
    pass


# ---- layout cross-check against the harness source --------------------------------------------------
def harness_constant(source, name):
    match = re.search(r'^#define %s\s+(?:UINT32_C\()?(0x[0-9a-fA-F]+|\d+)U?\)?\s*$' % name, source, re.MULTILINE)
    if match is None:
        raise CensusRefusal('layout: constant %s not found in the harness source' % name)
    return int(match.group(1), 0)


def check_layout():
    source = (ROOT / HARNESS_SOURCE).read_text(encoding='utf-8')
    expected = (('FILE_BYTES', FILE_BYTES), ('RECORD_BYTES', RECORD_BYTES), ('RECORD_COUNT', RECORD_COUNT),
                ('STATE_WORDS', STATE_WORDS), ('CYCLE_COUNT', CYCLE_COUNT), ('CYCLE_BYTES', CYCLE_BYTES),
                ('FORMAT_RECORD_SIZE', FORMAT_RECORD_SIZE), ('FORMAT_STATE_SIZE', FORMAT_STATE_SIZE))
    for name, value in expected:
        if harness_constant(source, name) != value:
            raise CensusRefusal('layout drift: %s differs from the harness' % name)
    if STATE_BYTES * 2 + 4 + CYCLES_HEADER_BYTES + CYCLE_COUNT * CYCLE_BYTES + OPCODES_HEADER_BYTES + \
            OPCODE_COUNT * 4 != RECORD_BYTES or RECORD_BYTES * RECORD_COUNT != FILE_BYTES:
        raise CensusRefusal('layout drift: record arithmetic does not close')
    return len(expected)


# ---- record reader --------------------------------------------------------------------------------------
class State:
    __slots__ = ('r', 'fp0', 'fp1', 'sr', 'fpscr', 'fpul', 'pc')

    def __init__(self, words):
        self.r = words[0:16]
        self.fp0 = words[24:40]
        self.fp1 = words[40:56]
        self.pc = words[56]
        self.sr = words[58]
        self.fpscr = words[67]
        self.fpul = words[68]


def read_state(data, offset, state_id):
    size, ident = struct.unpack_from('<II', data, offset)
    if size != FORMAT_STATE_SIZE or ident != state_id:
        raise CensusRefusal('layout: state header')
    return State(struct.unpack_from('<%dI' % STATE_WORDS, data, offset + STATE_HEADER_BYTES))


class Record:
    __slots__ = ('initial', 'final', 'cycles', 'opcodes')


def read_record(data, offset):
    if struct.unpack_from('<I', data, offset)[0] != FORMAT_RECORD_SIZE:
        raise CensusRefusal('layout: record size field')
    record = Record()
    record.initial = read_state(data, offset + 4, 1)
    record.final = read_state(data, offset + 4 + STATE_BYTES, 2)
    base = offset + 4 + 2 * STATE_BYTES
    if struct.unpack_from('<3I', data, base) != (0xBC, 3, 4):
        raise CensusRefusal('layout: cycles header')
    record.cycles = []
    for index in range(CYCLE_COUNT):
        fields = struct.unpack_from('<IIIIQIIQI', data, base + CYCLES_HEADER_BYTES + index * CYCLE_BYTES)
        record.cycles.append({'actions': fields[0], 'write_address': fields[3], 'write_value': fields[4],
                              'write_size': fields[5], 'read_address': fields[6], 'read_value': fields[7],
                              'read_size': fields[8]})
    opcodes = base + CYCLES_HEADER_BYTES + CYCLE_COUNT * CYCLE_BYTES
    if struct.unpack_from('<II', data, opcodes) != (0x1C, 4):
        raise CensusRefusal('layout: opcodes header')
    record.opcodes = struct.unpack_from('<%dI' % OPCODE_COUNT, data, opcodes + OPCODES_HEADER_BYTES)
    return record


def read_records(corpus, entry):
    reason = vectors.check_file(corpus, entry)
    if reason is not None:
        raise CensusRefusal('%s: %s' % (reason, entry['name']))
    data = (corpus / entry['name']).read_bytes()
    if len(data) != FILE_BYTES:
        raise CensusRefusal('layout: file size ' + entry['name'])
    return [read_record(data, index * RECORD_BYTES) for index in range(RECORD_COUNT)]


# ---- forms ----------------------------------------------------------------------------------------------
FORM_LABELS = {
    '1111001111111101': ('fschg', 'move'), '1111101111111101': ('frchg', 'move'),
    '1111mmmm00011101': ('flds', 'other'), '1111mmmm00111101': ('ftrc', 'other'),
    '1111nnnn00001101': ('fsts', 'other'), '1111nnnn00101101': ('float', 'other'),
    '1111nnnn01001101': ('fneg', 'other'), '1111nnnn01011101': ('fabs', 'other'),
    '1111nnnn01101101': ('fsqrt', 'other'), '1111nnnn10001101': ('fldi0', 'other'),
    '1111nnnn10011101': ('fldi1', 'other'),
    '1111nnnnmmmm0000': ('fadd', 'arith'), '1111nnnnmmmm0001': ('fsub', 'arith'),
    '1111nnnnmmmm0010': ('fmul', 'arith'), '1111nnnnmmmm0011': ('fdiv', 'other'),
    '1111nnnnmmmm0100': ('fcmp-eq', 'other'), '1111nnnnmmmm0101': ('fcmp-gt', 'other'),
    '1111nnnnmmmm0110': ('fmov-s-load-indexed', 'move'), '1111nnnnmmmm0111': ('fmov-s-store-indexed', 'move'),
    '1111nnnnmmmm1000': ('fmov-s-load', 'move'), '1111nnnnmmmm1001': ('fmov-s-load-postinc', 'move'),
    '1111nnnnmmmm1010': ('fmov-s-store', 'move'), '1111nnnnmmmm1011': ('fmov-s-store-predec', 'move'),
    '1111nnnnmmmm1100': ('fmov', 'move'), '1111nnnnmmmm1110': ('fmac', 'other'),
    '0100mmmm01011010': ('lds-fpul', 'transfer'), '0100mmmm01010110': ('lds-l-fpul', 'transfer'),
    '0000nnnn01011010': ('sts-fpul', 'transfer'), '0100nnnn01010010': ('sts-l-fpul', 'transfer'),
    '0100mmmm01101010': ('lds-fpscr', 'transfer'), '0100mmmm01100110': ('lds-l-fpscr', 'transfer'),
    '0000nnnn01101010': ('sts-fpscr', 'transfer'), '0100nnnn01100010': ('sts-l-fpscr', 'transfer'),
}
PAIR_LABELS = {
    'nnn0mmm01100': 'pair-dr-from-dr', 'nnn0mmm11100': 'pair-dr-from-xd',
    'nnn1mmm01100': 'pair-xd-from-dr', 'nnn1mmm11100': 'pair-xd-from-xd',
    'nnn0mmmm0110': 'pair-dr-load-indexed', 'nnn1mmmm0110': 'pair-xd-load-indexed',
    'nnn0mmmm1000': 'pair-dr-load', 'nnn1mmmm1000': 'pair-xd-load',
    'nnn0mmmm1001': 'pair-dr-load-postinc', 'nnn1mmmm1001': 'pair-xd-load-postinc',
    'nnnnmmm00111': 'pair-dr-store-indexed', 'nnnnmmm10111': 'pair-xd-store-indexed',
    'nnnnmmm01010': 'pair-dr-store', 'nnnnmmm11010': 'pair-xd-store',
    'nnnnmmm01011': 'pair-dr-store-predec', 'nnnnmmm11011': 'pair-xd-store-predec',
}


def form_of(name):
    """(label, kind) of a judged-lane file from its pattern; kind is arith, move, pair, transfer or other."""
    pattern = vectors.word_pattern(name)
    if pattern in FORM_LABELS:
        return FORM_LABELS[pattern]
    if pattern.startswith('1111') and name.endswith('_sz1_pr0' + vectors.NAME_SUFFIX) and pattern[4:] in PAIR_LABELS:
        return PAIR_LABELS[pattern[4:]], 'pair'
    raise CensusRefusal('unknown float form: ' + name[:24])


def judged_form(kind):
    """The forms this phase executes are judged; 'other' forms stay hash-checked and unjudged."""
    return kind in ('arith', 'move', 'pair', 'transfer')


# ---- per-record predicates (opcode and initial state; the recorded NaN screen also reads the recorded result) --
def is_nan(bits):
    return model.classify(bits) in ('snan', 'qnan')


def first_read_value(record):
    for cycle in record.cycles:
        if cycle['actions'] & 1:
            return cycle['read_value'] & MASK32
    return None


def data_access(record):
    """(is_write, address, size) of the one data access of a judged form, or None for a register-only form."""
    op = record.opcodes[1]
    n = (op >> 8) & 15
    m = (op >> 4) & 15
    r = record.initial.r
    size = 8 if record.initial.fpscr & FPSCR_SZ else 4
    if op & 0xF000 == 0xF000:
        low = op & 15
        if low == 6:
            return (False, (r[m] + r[0]) & MASK32, size)
        if low == 7:
            return (True, (r[n] + r[0]) & MASK32, size)
        if low in (8, 9):
            return (False, r[m], size)
        if low == 10:
            return (True, r[n], size)
        if low == 11:
            return (True, (r[n] - size) & MASK32, size)
        return None
    family = op & 0xF0FF
    if family in (0x4056, 0x4066):
        return (False, r[n], 4)
    if family in (0x4052, 0x4062):
        return (True, (r[n] - 4) & MASK32, 4)
    return None


def arith_registers(record):
    op = record.opcodes[1]
    return (op >> 8) & 15, (op >> 4) & 15


def fpscr_write_value(record):
    op = record.opcodes[1]
    family = op & 0xF0FF
    if family == 0x406A:
        return record.initial.r[(op >> 8) & 15]
    if family == 0x4066:
        return first_read_value(record)
    return None


def classify(record, kind):
    """First matching exclusion rule name, or None when the record is admitted."""
    initial = record.initial
    fpscr = initial.fpscr
    if initial.sr & SR_FD:
        return 'fd-set'
    if fpscr & 3 >= 2:
        return 'reserved-rm'
    if not fpscr & FPSCR_DN:
        return 'dn-clear'
    if fpscr & FPSCR_ENABLE:
        return 'enable-bits'
    if fpscr & FPSCR_PR:
        return 'sz-pr-set' if fpscr & FPSCR_SZ else 'pr-set'
    value = fpscr_write_value(record)
    if (record.opcodes[1] & 0xF0FF) in (0x406A, 0x4066):
        if value is None or model.fpscr_refused(model.fpscr_write(value)):
            return 'fpscr-write-refused'
    if kind == 'arith':
        n, m = arith_registers(record)
        if is_nan(initial.fp1[n]) or is_nan(initial.fp1[m]) or is_nan(record.final.fp1[n]):
            return 'nan-operand-or-result'
    access = data_access(record)
    if access is not None and access[1] & (access[2] - 1):
        return 'unaligned-data'
    return None


# ---- census ---------------------------------------------------------------------------------------------
def pair_view(record, state, field):
    """Registers of the pair named by a 4-bit field: the odd bit selects the XD view (fp0), else DR (fp1)."""
    view = state.fp0 if field & 1 else state.fp1
    return view, field & 14


def census_file(entry, records, kind):
    name = entry['name']
    sz_name = '_sz1_' in name
    out = collections.OrderedDict()
    out['records'] = len(records)
    for label, mask, shift in (('pr', 1, 19), ('sz', 1, 20), ('fr', 1, 21), ('dn', 1, 18), ('rm', 3, 0)):
        out[label] = dict(sorted(collections.Counter((r.initial.fpscr >> shift) & mask for r in records).items()))
    out['fpscr_enable_nonzero'] = sum(bool(r.initial.fpscr & FPSCR_ENABLE) for r in records)
    out['fpscr_cause_nonzero'] = sum(bool(r.initial.fpscr & FPSCR_CAUSE) for r in records)
    out['fpscr_flag_nonzero'] = sum(bool(r.initial.fpscr & FPSCR_FLAG) for r in records)
    out['sz_differs_from_name'] = sum(bool(r.initial.fpscr & FPSCR_SZ) != sz_name for r in records)
    out['sr_fd_set'] = sum(bool(r.initial.sr & SR_FD) for r in records)
    out['final_fpscr_changed'] = sum(r.final.fpscr != r.initial.fpscr for r in records)
    nan_count = 0
    for r in records:
        op = r.opcodes[1]
        n, m = (op >> 8) & 15, (op >> 4) & 15
        if kind == 'arith':
            nan_count += is_nan(r.initial.fp1[n]) or is_nan(r.initial.fp1[m]) or is_nan(r.final.fp1[n])
        elif kind in ('move', 'pair') and (op & 0xF000) == 0xF000 and (op & 15) <= 12:
            nan_count += is_nan(r.initial.fp1[m]) or is_nan(r.final.fp1[n]) or is_nan(r.initial.fp1[n])
    out['nan_records'] = nan_count
    return out


def cycle_sizes(records):
    reads, writes = collections.Counter(), collections.Counter()
    address_mismatch = 0
    for r in records:
        access = data_access(r)
        for cycle in r.cycles:
            if cycle['actions'] & 1:
                reads[cycle['read_size']] += 1
                if access is not None and (access[0] or cycle['read_address'] != access[1]):
                    address_mismatch += 1
            if cycle['actions'] & 2:
                writes[cycle['write_size']] += 1
                if access is not None and (not access[0] or cycle['write_address'] != access[1]):
                    address_mismatch += 1
    return dict(sorted(reads.items())), dict(sorted(writes.items())), address_mismatch


def pair_order(records):
    """Which register of a pair holds the word at the lower address: counts of conformant and reversed records."""
    even_low = odd_low = undecided = 0
    for r in records:
        op = r.opcodes[1]
        low = op & 15
        access = data_access(r)
        if access is None or access[2] != 8:
            continue
        for cycle in r.cycles:
            if access[0] and cycle['actions'] & 2:
                value, field = cycle['write_value'], (op >> 4) & 15
                view, even = pair_view(r, r.initial, field)
                low_word, high_word = value & MASK32, (value >> 32) & MASK32
                source_even, source_odd = view[even], view[even + 1]
            elif not access[0] and cycle['actions'] & 1:
                value, field = cycle['read_value'], (op >> 8) & 15
                view, even = pair_view(r, r.final, field)
                low_word, high_word = value & MASK32, (value >> 32) & MASK32
                source_even, source_odd = view[even], view[even + 1]
            else:
                continue
            if low_word == high_word:
                undecided += 1
            elif (low_word, high_word) == (source_even, source_odd):
                even_low += 1
            elif (low_word, high_word) == (source_odd, source_even):
                odd_low += 1
            else:
                undecided += 1
    return even_low, odd_low, undecided


def pair_alignment(records):
    eight = four_only = other = faulted_or_skipped = 0
    for r in records:
        access = data_access(r)
        if access is None or access[2] != 8:
            continue
        if access[1] & 7 == 0:
            eight += 1
        elif access[1] & 3 == 0:
            four_only += 1
        else:
            other += 1
    return eight, four_only, other


def single_alignment(records):
    aligned = misaligned = 0
    for r in records:
        access = data_access(r)
        if access is None or access[2] != 4:
            continue
        if access[1] & 3:
            misaligned += 1
        else:
            aligned += 1
    return aligned, misaligned


def bank_map(records):
    """Where the destination change appears, split by initial FPSCR.FR: counts of fp1-only, fp0-only, both."""
    table = collections.Counter()
    for r in records:
        fr = 1 if r.initial.fpscr & FPSCR_FR else 0
        changed0 = r.initial.fp0 != r.final.fp0
        changed1 = r.initial.fp1 != r.final.fp1
        if changed0 or changed1:
            table[(fr, 'both' if changed0 and changed1 else 'fp0' if changed0 else 'fp1')] += 1
    return table


def xd_destination(records):
    """For pair loads with an odd destination field (XD), whether the change lands in fp0 or fp1."""
    table = collections.Counter()
    for r in records:
        op = r.opcodes[1]
        if (op & 15) in (6, 8, 9, 12) and (op >> 8) & 1:
            changed0 = r.initial.fp0 != r.final.fp0
            changed1 = r.initial.fp1 != r.final.fp1
            table['fp0' if changed0 and not changed1 else 'fp1' if changed1 and not changed0 else
                  'unchanged' if not changed0 and not changed1 else 'both'] += 1
    return table


def register_pair_moves(records):
    """Pair register moves: records where the destination pair equals the source pair read from its view."""
    conformant = total = 0
    for r in records:
        op = r.opcodes[1]
        if (op & 0xF00F) != 0xF00C:
            continue
        source, source_even = pair_view(r, r.initial, (op >> 4) & 15)
        target, target_even = pair_view(r, r.final, (op >> 8) & 15)
        total += 1
        conformant += (target[target_even], target[target_even + 1]) == (source[source_even], source[source_even + 1])
    return conformant, total


def frchg_swaps(records):
    swapped = 0
    for r in records:
        if r.final.fp0 == r.initial.fp1 and r.final.fp1 == r.initial.fp0:
            swapped += 1
    return swapped


def load_selection(corpus, manifest):
    """Judged-lane records: {name: (kind, label, records)} for the 49 manifest files."""
    verified = collections.OrderedDict()
    for entry in manifest['files']:
        label, kind = form_of(entry['name'])
        verified[entry['name']] = (entry, label, kind, read_records(corpus, entry))
    return verified


def rule_counts(data):
    per_file = []
    for name, (entry, label, kind, records) in data.items():
        if not judged_form(kind):
            continue
        counts = collections.Counter()
        for record in records:
            rule = classify(record, kind)
            if rule is not None:
                counts[rule] += 1
        excluded = {rule: counts[rule] for rule in RULES if counts[rule]}
        per_file.append({'name': name, 'form': label, 'total': len(records),
                         'admitted': len(records) - sum(excluded.values()), 'excluded': excluded})
    return per_file


def build_predictions(data, manifest, core_commit):
    per_file = rule_counts(data)
    totals = collections.Counter()
    for item in per_file:
        for rule, count in item['excluded'].items():
            totals[rule] += count
    unjudged = [{'name': name, 'form': label, 'reason': REFUSED_BY_DESIGN_REASONS[label]}
                for name, (entry, label, kind, records) in data.items() if not judged_form(kind)]
    return collections.OrderedDict([
        ('schema', 1),
        ('lane', 'float'),
        ('core_commit', core_commit),
        ('rules', list(RULES)),
        ('rule_facts', dict(RULE_FACTS)),
        ('files', per_file),
        ('totals', collections.OrderedDict([
            ('judged_files', len(per_file)),
            ('records', sum(item['total'] for item in per_file)),
            ('admitted', sum(item['admitted'] for item in per_file)),
            ('excluded', {rule: totals[rule] for rule in RULES}),
        ])),
        ('unmatched_rules', [rule for rule in RULES if totals[rule] == 0]),
        ('refused_by_design_in_lane', unjudged),
        ('refused_form_pins', {'count': len(manifest['refused_files']),
                               'names': [entry['name'] for entry in manifest['refused_files']]}),
        ('excluded_pr1', manifest['excluded_pr1']),
        ('accounting', {'judged': len(per_file), 'refused_by_design_in_lane': len(unjudged),
                        'in_lane': len(per_file) + len(unjudged), 'refused_form_pins': len(manifest['refused_files']),
                        'excluded_pr1': manifest['excluded_pr1'],
                        'all': len(per_file) + len(unjudged) + len(manifest['refused_files']) + manifest['excluded_pr1']}),
    ])


# ---- report ---------------------------------------------------------------------------------------------
def table(headers, rows):
    lines = ['| ' + ' | '.join(headers) + ' |', '|' + '|'.join(' --- ' for _ in headers) + '|']
    lines += ['| ' + ' | '.join(str(cell) for cell in row) + ' |' for row in rows]
    return lines


def report(data, predictions):
    lines = ['## FILE-TABLE', '']
    rows = []
    for name, (entry, label, kind, records) in data.items():
        c = census_file(entry, records, kind)
        rows.append((label, kind, c['records'], c['pr'], c['sz'], c['fr'], c['dn'], c['rm'],
                     '%d/%d/%d' % (c['fpscr_enable_nonzero'], c['fpscr_cause_nonzero'], c['fpscr_flag_nonzero']),
                     c['sz_differs_from_name'], c['sr_fd_set'], c['final_fpscr_changed'], c['nan_records']))
    lines += table(('form', 'kind', 'records', 'PR', 'SZ', 'FR', 'DN', 'RM', 'enable/cause/flag nonzero',
                    'SZ differs from name', 'SR.FD=1', 'final FPSCR changed', 'NaN records'), rows)
    lines += ['', '## PAIR-ORDER', '']
    rows = []
    for name, (entry, label, kind, records) in data.items():
        if kind == 'pair' and ('load' in label or 'store' in label) and 'indexed' not in label or \
                kind == 'pair' and 'indexed' in label:
            rows.append((label,) + pair_order(records))
    lines += table(('form', 'even register holds lower-address word', 'odd register holds lower-address word',
                    'undecided (equal or unmatched words)'), rows)
    lines += ['', '## PAIR-ALIGN', '']
    rows = []
    for name, (entry, label, kind, records) in data.items():
        if kind == 'pair' and ('load' in label or 'store' in label):
            rows.append((label,) + pair_alignment(records))
    lines += table(('form', 'address multiple of 8', 'multiple of 4 only', 'not a multiple of 4'), rows)
    lines += ['', 'Single-precision memory forms (4-byte accesses):', '']
    rows = []
    for name, (entry, label, kind, records) in data.items():
        if kind in ('move', 'transfer') and any(data_access(r) is not None for r in records):
            rows.append((label,) + single_alignment(records))
    lines += table(('form', 'aligned', 'misaligned'), rows)
    lines += ['', '## BANK-MAP', '']
    rows = []
    for name, (entry, label, kind, records) in data.items():
        if kind in ('arith', 'move', 'pair') and label not in ('fschg',):
            t = bank_map(records)
            rows.append((label, t[(0, 'fp1')], t[(0, 'fp0')], t[(0, 'both')], t[(1, 'fp1')], t[(1, 'fp0')],
                         t[(1, 'both')]))
    lines += table(('form', 'FR=0 fp1 only', 'FR=0 fp0 only', 'FR=0 both', 'FR=1 fp1 only', 'FR=1 fp0 only',
                    'FR=1 both'), rows)
    lines += ['']
    for name, (entry, label, kind, records) in data.items():
        if label == 'frchg':
            lines.append('FRCHG records where final fp0 equals initial fp1 and final fp1 equals initial fp0: %d of %d'
                         % (frchg_swaps(records), len(records)))
    xd = collections.Counter()
    moved = [0, 0]
    for name, (entry, label, kind, records) in data.items():
        if kind == 'pair':
            xd.update(xd_destination(records))
            conformant, total = register_pair_moves(records)
            moved[0] += conformant
            moved[1] += total
    lines.append('Pair register moves whose destination pair equals the source pair read from its view '
                 '(odd field selects the fp0 view, even the fp1 view): %d of %d' % tuple(moved))
    lines.append('Pair loads and register moves with an odd destination field, change lands in: %s' % dict(xd))
    lines += ['', '## ACCESS-SIZES', '']
    rows = []
    for name, (entry, label, kind, records) in data.items():
        if kind in ('move', 'pair', 'transfer') and any(data_access(r) is not None for r in records):
            reads, writes, mismatch = cycle_sizes(records)
            rows.append((label, reads, writes, mismatch))
    lines += table(('form', 'read cycle sizes', 'write cycle sizes', 'cycle address differs from computed'), rows)
    lines += ['', '## RULE-COUNTS', '']
    rows = [(item['form'], item['total'], item['admitted'],
             ' '.join('%s=%d' % pair for pair in item['excluded'].items())) for item in predictions['files']]
    lines += table(('form', 'records', 'admitted', 'excluded by rule'), rows)
    totals = predictions['totals']
    lines += ['', 'Totals: judged files %d, records %d, admitted %d, excluded %s.'
              % (totals['judged_files'], totals['records'], totals['admitted'], totals['excluded'])]
    lines += ['Rules that match no record: %s.' % (', '.join(predictions['unmatched_rules']) or 'none')]
    lines += ['Refused by design in the lane (hash-checked, never judged): %d. Refused-form pins: %d. Excluded by name: %d.'
              % (len(predictions['refused_by_design_in_lane']), predictions['refused_form_pins']['count'],
                 predictions['excluded_pr1'])]
    return lines


def trailing_add_effect(record):
    """Every recorded sequence ends with a padding add of R1 to itself after the tested word: the general registers
    change by that effect only (R1 doubled) and by nothing the float form could do."""
    initial, final = record.initial.r, record.final.r
    return (record.opcodes[2] == 0x311C and final[1] == (initial[1] * 2) & MASK32 and
            all(initial[k] == final[k] for k in range(16) if k != 1))


# ---- cross-check against the model ----------------------------------------------------------------------
OPERATIONS = {'fadd': model.add, 'fsub': model.sub, 'fmul': model.mul}


def exact_nonzero(label, a, b):
    """True when the exact result of the flushed operands is not zero."""
    value_a, _ = model._flushed(a)
    value_b, _ = model._flushed(b)
    if label == 'fmul':
        return value_a * value_b != 0
    return (value_a + value_b if label == 'fadd' else value_a - value_b) != 0


def cross_check(data):
    compared = disagreed = after_only = before_only = 0
    denormal_inputs = flushed_results = 0
    problems = []
    for name, (entry, label, kind, records) in data.items():
        if label not in OPERATIONS:
            continue
        operation = OPERATIONS[label]
        file_compared = file_agreed = 0
        for index, record in enumerate(records):
            initial, final = record.initial, record.final
            fpscr = initial.fpscr
            if initial.sr & SR_FD or fpscr & 3 >= 2 or not fpscr & FPSCR_DN:
                continue
            n, m = arith_registers(record)
            a, b = initial.fp1[n], initial.fp1[m]
            if is_nan(a) or is_nan(b) or is_nan(final.fp1[n]):
                continue
            mode = fpscr & 3
            recorded = final.fp1[n]
            denormal_inputs += model.classify(a) == 'denormal' or model.classify(b) == 'denormal'
            flushed_results += recorded & 0x7FFFFFFF == 0 and exact_nonzero(label, a, b)
            by_after = operation(a, b, mode, 'after') == recorded
            by_before = operation(a, b, mode, 'before') == recorded
            file_compared += 1
            if by_after and not by_before:
                after_only += 1
            elif by_before and not by_after:
                before_only += 1
            if not (by_after or by_before):
                disagreed += 1
                problems.append('FAIL: file=%s index=%d field=fp1[%d]' % (name[:16], index, n))
                continue
            unrelated = (initial.fp0 == final.fp0 and
                         all(initial.fp1[k] == final.fp1[k] for k in range(16) if k != n) and
                         trailing_add_effect(record) and initial.fpscr == final.fpscr and initial.fpul == final.fpul)
            if not unrelated:
                disagreed += 1
                problems.append('FAIL: file=%s index=%d field=unrelated-state' % (name[:16], index))
                continue
            file_agreed += 1
        compared += file_compared
        print('FILE %s form=%s compared=%d agreed=%d' % (name, label, file_compared, file_agreed))
    for line in problems[:20]:
        print(line)
    agreed = compared - disagreed
    print('INFO: records with a denormal source=%d; recorded zero results with a nonzero exact value=%d'
          % (denormal_inputs, flushed_results))
    print('%s: float_census cross-check compared=%d agreed=%d disagreed=%d flush_after_only=%d flush_before_only=%d'
          % ('PASS' if compared and not disagreed else 'FAIL', compared, agreed, disagreed, after_only, before_only))
    return 0 if compared and not disagreed else 1


# ---- breadth forms: cross-check, rule table and predictions ------------------------------------------------
BATCHES = collections.OrderedDict([
    ('fcmp-eq', 'A'), ('fcmp-gt', 'A'), ('float', 'A'), ('ftrc', 'A'), ('fabs', 'A'), ('fneg', 'A'),
    ('fldi0', 'A'), ('fldi1', 'A'), ('flds', 'A'), ('fsts', 'A'), ('fdiv', 'B'), ('fsqrt', 'B'), ('fmac', 'C')])
FLUSH_SENSITIVE = ('fdiv', 'fsqrt', 'fmac')
FLUSH_VARIANTS = model.FLUSH_VARIANTS
CANONICAL_NAN = model.CANONICAL_NAN
POSITIVE_OVERFLOW_BITS = 0x4F000000
FPSCR_CAUSE_FLAG = FPSCR_CAUSE | FPSCR_FLAG

BREADTH_RULES = ('fd-set', 'reserved-rm', 'dn-clear', 'enable-bits', 'pr-set', 'sz-pr-set', 'fpscr-write-refused',
                 'nan-pattern', 'nan-operand-or-result', 'ftrc-disagree', 'unaligned-data')
BREADTH_RULE_FACTS = {
    'fd-set': 'SR.FD is 1 in the initial state: the recorded post-state of an FPU-disable exception is not comparable '
              'with the project entry (manual: general FPU disable exception, event code H\'800, section 5.6.2) and is '
              'excluded, never rewritten',
    'reserved-rm': 'initial FPSCR rounding mode is 2 or 3: only round to nearest and round toward zero are supported '
                   '(manual 6.3.2, RM field)',
    'dn-clear': 'initial FPSCR.DN is 0: denormal results and operands are not modelled (manual 6.2.3)',
    'enable-bits': 'an FPSCR exception enable bit is set in the initial state: float traps are not implemented',
    'pr-set': 'initial FPSCR.PR is 1 with SZ=0: double-precision forms are not implemented',
    'sz-pr-set': 'initial FPSCR.SZ and PR are both 1: that mode is not implemented',
    'fpscr-write-refused': 'the value an FPSCR load would store has PR set, a reserved rounding mode, DN clear or an '
                           'enable bit set',
    'nan-pattern': 'FDIV, FSQRT or FMAC recorded destination is a NaN other than H\'7FBFFFFF: the manual fixes the '
                   'canonical qNaN output (6.2.2) and the recorded pattern is kept and excluded, never rewritten',
    'nan-operand-or-result': 'a source or the recorded destination of FADD, FSUB, FMUL, FDIV, FSQRT or FMAC is a NaN: '
                             'NaN payloads are excluded, never rewritten (manual 6.2.2)',
    'ftrc-disagree': 'FTRC source is +INF or a positive value of at least 2^31 and the recorded FPUL is not '
                     'H\'7FFFFFFF: the manual table gives +MAX for positive overflow (9.46) and the Core follows the '
                     'manual; the record is listed by id and never rewritten',
    'unaligned-data': 'the effective address of a data access is not a multiple of its size',
}
FPSCR_FLAGS_RULE = 'fpscr-flags-set'
FPSCR_FLAGS_FACT = ('the recorded FPSCR differs from the initial FPSCR in cause or flag bits: the manual sets cause '
                    'and flag bits on inexact, overflow, underflow, divide by zero and invalid results (6.7 and the '
                    'form pages), and the project never sets them (it keeps written cause and flag bits only), so '
                    'the recorded post-state is excluded, never rewritten')


def breadth_registers(record):
    op = record.opcodes[1]
    return (op >> 8) & 15, (op >> 4) & 15


def breadth_screened(record):
    initial = record.initial
    fpscr = initial.fpscr
    return not (initial.sr & SR_FD or fpscr & 3 >= 2 or not fpscr & FPSCR_DN or fpscr & FPSCR_ENABLE or
                fpscr & FPSCR_PR)


def breadth_expect(label, record, flush):
    """Expected change from the model only: ('fp1', n, value), ('fpul', value) or ('t', bit). FLDS and FTRC name their
    FRm in bits 11..8 (the field the other forms call n)."""
    initial = record.initial
    n, m = breadth_registers(record)
    mode = initial.fpscr & 3
    fp1 = initial.fp1
    if label == 'fdiv':
        return ('fp1', n, model.div(fp1[n], fp1[m], mode, flush))
    if label == 'fsqrt':
        return ('fp1', n, model.sqrt(fp1[n], mode, flush))
    if label == 'fmac':
        return ('fp1', n, model.fmac(fp1[0], fp1[m], fp1[n], mode, flush))
    if label == 'float':
        return ('fp1', n, model.from_int(initial.fpul, mode))
    if label == 'ftrc':
        return ('fpul', model.ftrc(fp1[n]))
    if label == 'flds':
        return ('fpul', fp1[n])
    if label == 'fsts':
        return ('fp1', n, initial.fpul)
    if label == 'fneg':
        return ('fp1', n, model.fneg(fp1[n]))
    if label == 'fabs':
        return ('fp1', n, model.fabs(fp1[n]))
    if label == 'fldi0':
        return ('fp1', n, 0x00000000)
    if label == 'fldi1':
        return ('fp1', n, 0x3F800000)
    if label == 'fcmp-eq':
        return ('t', model.fcmp_eq(fp1[n], fp1[m]))
    if label == 'fcmp-gt':
        return ('t', model.fcmp_gt(fp1[n], fp1[m]))
    raise CensusRefusal('no breadth model for form ' + label)


def breadth_destination_matches(label, record, expected):
    initial, final = record.initial, record.final
    if expected[0] == 'fp1':
        return final.fp1[expected[1]] == expected[2]
    if expected[0] == 'fpul':
        return final.fpul == expected[1]
    return final.sr == (initial.sr & ~1 & MASK32) | expected[1]


def breadth_unrelated(label, record, expected):
    """Everything except the destination is unchanged; the SR compares whole except the T bit of a compare. FPSCR is
    reported separately."""
    initial, final = record.initial, record.final
    dest_n = expected[1] if expected[0] == 'fp1' else None
    return (initial.fp0 == final.fp0 and
            all(initial.fp1[k] == final.fp1[k] for k in range(16) if k != dest_n) and
            trailing_add_effect(record) and
            (expected[0] == 'fpul' or initial.fpul == final.fpul) and
            (initial.sr == final.sr if expected[0] != 't' else initial.sr & ~1 == final.sr & ~1))


def ftrc_overflow_class(record):
    source = record.initial.fp1[breadth_registers(record)[0]]
    return POSITIVE_OVERFLOW_BITS <= source <= model.POSITIVE_INFINITY and record.final.fpul != 0x7FFFFFFF


def nan_pattern_destination(label, record):
    if label not in FLUSH_SENSITIVE:
        return False
    destination = record.final.fp1[breadth_registers(record)[0]]
    return is_nan(destination) and destination != CANONICAL_NAN


def breadth_cross_check(data):
    """Cross-check the 13 remaining forms against the model; returns (exit code, per-variant report lines)."""
    totals = collections.Counter()
    variant_totals = {flush: 0 for flush in FLUSH_VARIANTS}
    variant_sensitive = 0
    separating = []
    problems = []
    forms_seen = set()
    for name, (entry, label, kind, records) in data.items():
        if label not in BATCHES:
            continue
        forms_seen.add(label)
        counts = collections.Counter()
        for index, record in enumerate(records):
            if not breadth_screened(record):
                continue
            counts['compared'] += 1
            matches = {}
            for flush in FLUSH_VARIANTS:
                expected = breadth_expect(label, record, flush)
                matches[flush] = breadth_destination_matches(label, record, expected)
            expected = breadth_expect(label, record, 'after')
            unrelated = breadth_unrelated(label, record, expected)
            fpscr_delta = record.initial.fpscr ^ record.final.fpscr
            if fpscr_delta:
                counts['fpscr_changed'] += 1
            if fpscr_delta & ~FPSCR_CAUSE_FLAG:
                unrelated = False
            if label in FLUSH_SENSITIVE:
                variant_sensitive += 1
                for flush in FLUSH_VARIANTS:
                    variant_totals[flush] += matches[flush] and unrelated
                if len(set(matches.values())) > 1:
                    separating.append('%s#%d matches=%s' % (name[:16], index,
                                                          ','.join(f for f in FLUSH_VARIANTS if matches[f]) or 'none'))
            by_after, by_before = matches['after'], matches['before']
            if by_after and not by_before:
                counts['after_only'] += 1
            elif by_before and not by_after:
                counts['before_only'] += 1
            if by_after or by_before:
                if unrelated:
                    counts['agreed'] += 1
                else:
                    counts['disagreed'] += 1
                    problems.append('FAIL: file=%s index=%d field=unrelated-state' % (name[:16], index))
                continue
            if unrelated and label == 'ftrc' and ftrc_overflow_class(record):
                counts['ledgered_ftrc'] += 1
            elif unrelated and label in FLUSH_SENSITIVE and nan_pattern_destination(label, record) and \
                    expected[0] == 'fp1' and expected[2] == CANONICAL_NAN:
                counts['ledgered_nan'] += 1
            else:
                counts['disagreed'] += 1
                problems.append('FAIL: file=%s index=%d field=%s' % (
                    name[:16], index, {'fp1': 'fp1[%d]' % (expected[1] if expected[0] == 'fp1' else 0),
                                       'fpul': 'fpul', 't': 'sr.t'}[expected[0]]))
        totals.update(counts)
        print('FILE %s form=%s compared=%d agreed=%d ledgered_ftrc=%d ledgered_nan=%d disagreed=%d after_only=%d '
              'before_only=%d fpscr_changed=%d' % (
                  name, label, counts['compared'], counts['agreed'], counts['ledgered_ftrc'], counts['ledgered_nan'],
                  counts['disagreed'], counts['after_only'], counts['before_only'], counts['fpscr_changed']))
    for line in problems[:20]:
        print(line)
    ledgered = totals['ledgered_ftrc'] + totals['ledgered_nan']
    ok = len(forms_seen) == len(BATCHES) and totals['compared'] and not totals['disagreed']
    print('INFO: breadth flush variants over %d records of the flush-sensitive forms (fdiv, fsqrt, fmac): %s; '
          'records that separate the variants=%d' % (
              variant_sensitive, ' '.join('%s_agreed=%d' % (f, variant_totals[f]) for f in FLUSH_VARIANTS),
              len(separating)))
    for line in separating[:50]:
        print('SEPARATES: ' + line)
    print('INFO: breadth screened records whose final FPSCR differs from the initial FPSCR=%d' % totals['fpscr_changed'])
    print('%s: float_census breadth cross-check compared=%d agreed=%d ledgered=%d disagreed=%d flush_after_only=%d '
          'flush_before_only=%d' % ('PASS' if ok else 'FAIL', totals['compared'], totals['agreed'], ledgered,
                                    totals['disagreed'], totals['after_only'], totals['before_only']))
    return 0 if ok else 1


def phase19_variants(data):
    """Per-variant agreement of the model with the FADD, FSUB and FMUL records under all three flush variants."""
    compared = 0
    agreed = {flush: 0 for flush in FLUSH_VARIANTS}
    separating = []
    for name, (entry, label, kind, records) in data.items():
        if label not in OPERATIONS:
            continue
        for index, record in enumerate(records):
            initial, final = record.initial, record.final
            fpscr = initial.fpscr
            if initial.sr & SR_FD or fpscr & 3 >= 2 or not fpscr & FPSCR_DN:
                continue
            n, m = arith_registers(record)
            a, b = initial.fp1[n], initial.fp1[m]
            if is_nan(a) or is_nan(b) or is_nan(final.fp1[n]):
                continue
            compared += 1
            hits = {flush: OPERATIONS[label](a, b, fpscr & 3, flush) == final.fp1[n] for flush in FLUSH_VARIANTS}
            for flush in FLUSH_VARIANTS:
                agreed[flush] += hits[flush]
            if len(set(hits.values())) > 1:
                separating.append('%s#%d matches=%s' % (name[:16], index,
                                                      ','.join(f for f in FLUSH_VARIANTS if hits[f]) or 'none'))
    print('INFO: phase-19 forms (fadd, fsub, fmul) flush variants over %d records: %s; records that separate the '
          'variants=%d' % (compared, ' '.join('%s_agreed=%d' % (f, agreed[f]) for f in FLUSH_VARIANTS), len(separating)))
    for line in separating[:50]:
        print('SEPARATES: ' + line)


def breadth_nan_sources(label, record):
    initial = record.initial
    n, m = breadth_registers(record)
    if label in ('fadd', 'fsub', 'fmul', 'fdiv'):
        return (initial.fp1[n], initial.fp1[m])
    if label == 'fsqrt':
        return (initial.fp1[n],)
    if label == 'fmac':
        return (initial.fp1[0], initial.fp1[m], initial.fp1[n])
    return ()


def classify_breadth(record, kind, label):
    """First matching rule of the breadth table, from the recorded vector only (never a Core run)."""
    initial = record.initial
    fpscr = initial.fpscr
    if initial.sr & SR_FD:
        return 'fd-set'
    if fpscr & 3 >= 2:
        return 'reserved-rm'
    if not fpscr & FPSCR_DN:
        return 'dn-clear'
    if fpscr & FPSCR_ENABLE:
        return 'enable-bits'
    if fpscr & FPSCR_PR:
        return 'sz-pr-set' if fpscr & FPSCR_SZ else 'pr-set'
    value = fpscr_write_value(record)
    if (record.opcodes[1] & 0xF0FF) in (0x406A, 0x4066):
        if value is None or model.fpscr_refused(model.fpscr_write(value)):
            return 'fpscr-write-refused'
    n = breadth_registers(record)[0]
    if nan_pattern_destination(label, record):
        return 'nan-pattern'
    if any(is_nan(source) for source in breadth_nan_sources(label, record)) or \
            (label in ('fadd', 'fsub', 'fmul', 'fdiv', 'fsqrt', 'fmac') and is_nan(record.final.fp1[n])):
        return 'nan-operand-or-result'
    if label == 'ftrc' and ftrc_overflow_class(record):
        return 'ftrc-disagree'
    access = data_access(record)
    if access is not None and access[1] & (access[2] - 1):
        return 'unaligned-data'
    return None


def breadth_file_entry(name, label, records, kind):
    counts = collections.Counter()
    ids = []
    for index, record in enumerate(records):
        rule = classify_breadth(record, kind, label)
        if rule is not None:
            counts[rule] += 1
            if rule == 'ftrc-disagree':
                ids.append('%s#%d' % (name, index))
    excluded = collections.OrderedDict((rule, counts[rule]) for rule in BREADTH_RULES if counts[rule])
    entry = collections.OrderedDict([('name', name), ('form', label), ('total', len(records)),
                                     ('admitted', len(records) - sum(excluded.values())), ('excluded', excluded)])
    return entry, ids


def stage_summary(entries, stage, landed, remaining):
    totals = collections.Counter()
    for entry in entries:
        for rule, count in entry['excluded'].items():
            totals[rule] += count
    return collections.OrderedDict([
        ('stage', stage), ('landed_forms', landed), ('judged_files', len(entries)),
        ('records', sum(entry['total'] for entry in entries)),
        ('admitted', sum(entry['admitted'] for entry in entries)),
        ('excluded', collections.OrderedDict((rule, totals[rule]) for rule in BREADTH_RULES)),
        ('unmatched_rules', [rule for rule in BREADTH_RULES if totals[rule] == 0]),
        ('refused_by_design_remaining', remaining)])


def build_breadth(data, core_commit):
    old_files = []
    new_files = []
    ids = []
    for name, (entry, label, kind, records) in data.items():
        if label in BATCHES:
            file_entry, file_ids = breadth_file_entry(name, label, records, kind)
            file_entry['batch'] = BATCHES[label]
            new_files.append(file_entry)
            ids += file_ids
        elif judged_form(kind):
            old_files.append(breadth_file_entry(name, label, records, kind)[0])
    if len(new_files) != len(BATCHES):
        raise CensusRefusal('count: breadth file count %d' % len(new_files))
    stages = []
    landed_labels = []
    for stage in ('A', 'B', 'C'):
        landed_labels += [item['form'] for item in new_files if item['batch'] == stage]
        landed = [item for item in new_files if item['form'] in landed_labels]
        stages.append(stage_summary(old_files + landed, 'A' if stage == 'A' else ('A+B' if stage == 'B' else 'A+B+C'),
                                    list(landed_labels), len(BATCHES) - len(landed_labels)))
    totals = collections.Counter()
    for item in new_files:
        for rule, count in item['excluded'].items():
            totals[rule] += count
    return collections.OrderedDict([
        ('rules', list(BREADTH_RULES)),
        ('rule_facts', dict(BREADTH_RULE_FACTS)),
        ('batches', collections.OrderedDict(BATCHES)),
        ('files', new_files),
        ('totals', collections.OrderedDict([
            ('files', len(new_files)), ('records', sum(item['total'] for item in new_files)),
            ('admitted', sum(item['admitted'] for item in new_files)),
            ('excluded', collections.OrderedDict((rule, totals[rule]) for rule in BREADTH_RULES))])),
        ('unmatched_rules', [rule for rule in BREADTH_RULES if totals[rule] == 0]),
        ('stages', stages),
        ('phase19_files', collections.OrderedDict([
            ('files', len(old_files)), ('admitted', sum(item['admitted'] for item in old_files)),
            ('excluded', sum(sum(item['excluded'].values()) for item in old_files))])),
        ('disagreements', collections.OrderedDict([('rule', 'ftrc-disagree'), ('count', len(ids)), ('ids', ids)])),
        ('breadth_core_commit', core_commit),
    ])


# ---- main -----------------------------------------------------------------------------------------------
def comparable(predictions):
    return {key: value for key, value in predictions.items() if key not in ('core_commit', 'breadth')}


def comparable_breadth(breadth):
    return {key: value for key, value in breadth.items() if key != 'breadth_core_commit'}


def rooted(path):
    """A relative path means relative to the repository root, for reading and writing alike."""
    path = Path(path)
    return path if path.is_absolute() else ROOT / path


def write_json(path, value):
    rooted(path).write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--corpus', default=vectors.DEFAULT_CORPUS)
    parser.add_argument('--manifest', default=vectors.DEFAULT_FLOAT_MANIFEST)
    parser.add_argument('--report-out')
    parser.add_argument('--write-predictions')
    parser.add_argument('--core-commit')
    parser.add_argument('--check')
    parser.add_argument('--write-breadth')
    parser.add_argument('--cross-check', action='store_true')
    arguments = parser.parse_args(argv)
    try:
        layout = check_layout()
        manifest = vectors.load_float_manifest(vectors.absolute(arguments.manifest))
        corpus = vectors.corpus_directory(arguments.corpus)
        data = load_selection(corpus, manifest)
        vectors.verify_entries(corpus, manifest['refused_files'])
        if len(data) != vectors.FLOAT_FILES:
            raise CensusRefusal('count: judged file count %d' % len(data))
        if arguments.cross_check:
            first = cross_check(data)
            phase19_variants(data)
            second = breadth_cross_check(data)
            return first or second
        predictions = build_predictions(data, manifest, arguments.core_commit or '')
        accounting = predictions['accounting']
        if accounting['in_lane'] != 49 or accounting['all'] != 66:
            raise CensusRefusal('count: accounting %s' % accounting)
        if arguments.write_predictions:
            if not arguments.core_commit or not re.fullmatch(r'[0-9a-f]{40}', arguments.core_commit):
                raise CensusRefusal('--write-predictions needs --core-commit with a 40-hex hash')
            write_json(arguments.write_predictions, predictions)
        if arguments.write_breadth:
            if not arguments.core_commit or not re.fullmatch(r'[0-9a-f]{40}', arguments.core_commit):
                raise CensusRefusal('--write-breadth needs --core-commit with a 40-hex hash')
            target = rooted(arguments.write_breadth)
            existing = vectors.strict_json(target)
            if 'breadth' in existing:
                raise CensusRefusal('the breadth key is frozen: an amendment is its own commit, made by hand')
            existing['breadth'] = build_breadth(data, arguments.core_commit)
            write_json(target, existing)
        if arguments.check:
            committed = vectors.strict_json(Path(arguments.check) if Path(arguments.check).is_absolute()
                                            else ROOT / arguments.check)
            if comparable(json.loads(json.dumps(predictions))) != comparable(committed):
                raise CensusRefusal('count_drift: re-derived predictions differ from the committed predictions')
            if not re.fullmatch(r'[0-9a-f]{40}', str(committed.get('core_commit'))):
                raise CensusRefusal('count_drift: predictions carry no Core commit hash')
            breadth = committed.get('breadth')
            if not isinstance(breadth, dict):
                raise CensusRefusal('count_drift: predictions carry no breadth key')
            derived = json.loads(json.dumps(build_breadth(data, str(breadth.get('breadth_core_commit')))))
            if comparable_breadth(derived) != comparable_breadth(breadth):
                raise CensusRefusal('count_drift: re-derived breadth predictions differ from the committed breadth key')
            if not re.fullmatch(r'[0-9a-f]{40}', str(breadth.get('breadth_core_commit'))):
                raise CensusRefusal('count_drift: breadth predictions carry no Core commit hash')
            if breadth['disagreements']['count'] != len(breadth['disagreements']['ids']):
                raise CensusRefusal('count_drift: disagreement count differs from its id list')
            stage_c = breadth['stages'][-1]
            if (stage_c['admitted'], stage_c['judged_files']) != (
                    predictions['totals']['admitted'] + breadth['totals']['admitted'],
                    predictions['totals']['judged_files'] + breadth['totals']['files']):
                raise CensusRefusal('count_drift: final stage differs from the Phase 19 totals plus the breadth totals')
            print('PASS: float_census breadth files=%d admitted=%d excluded=%d disagreements=%d stages=%d'
                  % (breadth['totals']['files'], breadth['totals']['admitted'],
                     sum(breadth['totals']['excluded'].values()), breadth['disagreements']['count'],
                     len(breadth['stages'])))
        lines = report(data, predictions)
        if arguments.report_out:
            rooted(arguments.report_out).write_text('\n'.join(lines) + '\n', encoding='utf-8')
        elif not arguments.check and not arguments.write_predictions and not arguments.write_breadth:
            print('\n'.join(lines))
        totals = predictions['totals']
        print('PASS: float_census files=%d judged=%d refused_by_design=%d refused_pins=%d admitted=%d excluded=%d layout=%d'
              % (len(data), totals['judged_files'], len(predictions['refused_by_design_in_lane']),
                 predictions['refused_form_pins']['count'], totals['admitted'], sum(totals['excluded'].values()),
                 layout))
        return 0
    except (CensusRefusal, vectors.VectorRefusal, OSError, KeyError) as error:
        print('FAIL: ' + str(error), file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
