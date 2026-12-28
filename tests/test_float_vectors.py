"""Portable contract of the float lane of the third-party vector tool (standard library, run as python3 -I with asserts on).

Project-authored records stand in for the corpus: an add, a single-precision load and an FPSCR load, each with the
exclusions its rules name, one file the lane refuses by design, and one separately pinned refused-form file. Every
expected value is worked out from exact single-precision sums and written to a private temporary directory, then
judged by the real harness and the real tool functions. A positive run passes first, then each counted control must
be refused for its own reason. Nothing here reads downloaded data or the network, and no judgement of the downloaded
corpus is claimed; the local-toolchain suite float_vectors does that. Agreement here is agreement with records
written for this test, never hardware accuracy."""
import argparse
import contextlib
import copy
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import struct
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent


def load(name, relative):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


vectors = load('vectors', 'tools/vectors.py')
integer = load('test_vectors', 'tests/test_vectors.py')

EXPECTED_CONTROLS = 30  # counted controls; removing one control call must change this number
INTEGER_OUTPUT_SHA256 = 'd57223a79295291b15e8ead040a021929ce30c7ffeaf05ab35ac62f43bd70494'
FORMS = (('lds-fpscr', '0100mmmm01101010'), ('fmov-s-load', '1111nnnnmmmm1000'), ('fadd', '1111nnnnmmmm0000'))
ADD_NAME = '1111nnnnmmmm0000_sz0_pr0.json.bin'
LOAD_NAME = '1111nnnnmmmm1000_sz0_pr0.json.bin'
LDS_NAME = '0100mmmm01101010_sz0_pr0.json.bin'
REFUSED_NAME = '1111mmmm00011101_sz0_pr0.json.bin'
PIN_NAME = '1111nnmm11101101_sz0_pr0.json.bin'
RULES = ('fd-set', 'reserved-rm', 'dn-clear', 'enable-bits', 'pr-set', 'sz-pr-set', 'fpscr-write-refused',
         'nan-pattern', 'nan-operand-or-result', 'ftrc-disagree', 'unaligned-data')
UNMATCHED = ['reserved-rm', 'dn-clear', 'enable-bits', 'pr-set', 'sz-pr-set', 'nan-pattern', 'ftrc-disagree']
CONTROL_FORMS = ('fadd', 'fmov-s-load')  # the synthetic corpus has no FTRC or FCMP/GT file
SR_MD, SR_FD = 0x40000000, 0x00008000
FPSCR_DN, FPSCR_PR = 0x00040000, 0x00080000
NAN = 0x7fc00000
RECORDS = 500
EXPECTED = (4, 1, 1)  # judged plus refused-by-design files, refused-form pins, excluded double-precision files


def bits(value):
    return struct.unpack('<I', struct.pack('<f', value))[0]


# ---- records, packed in the committed layout -------------------------------------------------------
def float_state(pc, sr, regs, fpscr, fp1, fp0, fpul=0):
    value = integer.state(pc, sr, regs)
    value.update({'fpscr': fpscr, 'fpul': fpul, 'fp1': list(fp1), 'fp0': list(fp0)})
    return value


def pack_state(identifier, value):
    tail = [value['pc'], value['gbr'], value['sr'], value['ssr'], value['spc'], value['vbr'], value['sgr'],
            0, 0, 0, 0, value['fpscr'], value['fpul']]
    words = [0x11c, identifier] + value['r'] + value['bank'] + value['fp0'] + value['fp1'] + tail
    return struct.pack('<71I', *words)


def pack_record(item):
    saved = integer.pack_state
    integer.pack_state = pack_state
    try:
        return integer.pack_record(item)
    finally:
        integer.pack_state = saved


def base(index):
    regs = [0x0c010000 + 0x100 * k for k in range(16)]
    fp1 = [bits(0.5 * (k + 1)) for k in range(16)]
    fp0 = [bits(100.0 + k) for k in range(16)]
    return regs, fp1, fp0, 0x8c000100 + 2 * (index % 64)


def add_records():
    """FADD FRm,FRn: FRn becomes FRn + FRm, an exact single-precision sum. Two records are excluded by rule."""
    items = []
    for index in range(RECORDS):
        regs, fp1, fp0, pc = base(index)
        n, m = 1 + index % 7, 8 + index % 5
        fp1[n], fp1[m] = bits(1.5 + index), bits(0.25 * (index % 9))
        fpscr, sr = FPSCR_DN | (index & 1), SR_MD
        if index == 7:
            sr |= SR_FD
        if index == 8:
            fp1[n] = NAN
        initial = float_state(pc, sr, regs, fpscr, fp1, fp0)
        final = copy.deepcopy(initial)
        final['pc'] = pc + 8
        if index == 8:
            final['fp1'][n] = NAN
        elif index != 7:
            final['fp1'][n] = bits(struct.unpack('<f', struct.pack('<I', fp1[n]))[0] +
                                   struct.unpack('<f', struct.pack('<I', fp1[m]))[0])
        items.append(integer.record(0xf000 | n << 8 | m << 4, initial, final))
    return items


def load_records():
    """FMOV.S @Rm,FRn: FRn receives the longword at Rm. One record reads an unaligned address and is excluded."""
    items = []
    for index in range(RECORDS):
        regs, fp1, fp0, pc = base(index)
        n, m = 1 + index % 7, 8 + index % 5
        regs[m] = 0x0c020000 + 4 * index + (1 if index == 5 else 0)
        value = bits(2.0 + index)
        initial = float_state(pc, SR_MD, regs, FPSCR_DN | (index & 1), fp1, fp0)
        final = copy.deepcopy(initial)
        final['pc'] = pc + 8
        final['fp1'][n] = value
        items.append(integer.record(0xf008 | n << 8 | m << 4, initial, final, read=(regs[m], 4, value)))
    return items


def lds_records():
    """LDS Rm,FPSCR: FPSCR keeps the low 22 bits of Rm. One value has PR set and is excluded."""
    items = []
    for index in range(RECORDS):
        regs, fp1, fp0, pc = base(index)
        regs[3] = FPSCR_DN | (index & 1) | (FPSCR_PR if index == 9 else 0)
        initial = float_state(pc, SR_MD, regs, FPSCR_DN, fp1, fp0)
        final = copy.deepcopy(initial)
        final['pc'] = pc + 8
        final['fpscr'] = regs[3] & 0x003fffff
        items.append(integer.record(0x436a, initial, final))
    return items


def synthetic_predictions():
    admitted = {ADD_NAME: (498, {'fd-set': 1, 'nan-operand-or-result': 1}, 'fadd'),
                LOAD_NAME: (499, {'unaligned-data': 1}, 'fmov-s-load'),
                LDS_NAME: (499, {'fpscr-write-refused': 1}, 'lds-fpscr')}
    files = [{'name': name, 'form': form, 'total': RECORDS, 'admitted': count, 'excluded': dict(excluded)}
             for name, (count, excluded, form) in admitted.items()]
    return {'core_commit': 'f' * 40, 'rules': list(RULES), 'rule_facts': {rule: 'synthetic ' + rule for rule in RULES},
            'files': files, 'unmatched_rules': list(UNMATCHED),
            'refused_by_design_in_lane': [{'name': REFUSED_NAME, 'form': 'flds',
                                           'reason': 'a synthetic refused form with a manual reason'}]}


def build(directory, records_edit=None):
    """Writes the synthetic corpus; returns the manifest, the predictions and the ledger built from them."""
    contents = {ADD_NAME: add_records(), LOAD_NAME: load_records(), LDS_NAME: lds_records()}
    if records_edit is not None:
        records_edit(contents)
    data = {name: b''.join(pack_record(item) for item in items) for name, items in contents.items()}
    data[REFUSED_NAME] = b'\x01' * vectors.FILE_BYTES
    pins = {PIN_NAME: b'\x02' * vectors.FILE_BYTES}
    entries = {}
    for blob in (data, pins):
        for name, content in blob.items():
            (Path(directory) / name).write_bytes(content)
            entries[name] = {'name': name, 'size': vectors.FILE_BYTES, 'sha256': hashlib.sha256(content).hexdigest()}
    manifest = {'files': [entries[name] for name in sorted(data)], 'refused_files': [entries[PIN_NAME]],
                'excluded_pr1': 1}
    predictions = synthetic_predictions()
    return manifest, predictions, vectors.build_float_ledger(predictions, FORMS)


def decoded_words():
    words = set()
    for _, pattern in FORMS:
        words |= set(vectors.pattern_words(pattern))
    return words


def run_judge(harness, directory, manifest, ledger, decoded=None, closure=True, expected=EXPECTED):
    return vectors.judge_float_corpus(
        harness, Path(directory), manifest, ledger, forms=FORMS, control_forms=CONTROL_FORMS, closure=closure,
        expected=expected, decoded=decoded_words() if decoded is None else decoded)


def judged_text(harness, directory, manifest, ledger):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        assert run_judge(harness, directory, manifest, ledger) == 0
    return out.getvalue()


# ---- controls --------------------------------------------------------------------------------------
def refused(label, fragment, call):
    """Runs call; it must raise VectorRefusal carrying fragment, and must not print a PASS line."""
    out = io.StringIO()
    try:
        with contextlib.redirect_stdout(out):
            call()
    except vectors.VectorRefusal as error:
        text = str(error) + '\n' + out.getvalue()
        assert fragment in text, 'control %s rejected for the wrong reason: %s' % (label, str(error)[:80])
        assert 'PASS' not in out.getvalue(), 'control %s printed a PASS line' % label
        print('CONTROL float %s rejected' % label)
        return 1
    raise RuntimeError('The float lane accepted incorrect ' + label)


def judged_edit(label, harness, fragment, records_edit=None, disk_edit=None, ledger_edit=None, manifest_edit=None,
                decoded=None, closure=True):
    def call():
        with tempfile.TemporaryDirectory() as directory:
            manifest, _, ledger = build(directory, records_edit)
            if disk_edit is not None:
                disk_edit(directory)
            if ledger_edit is not None:
                ledger_edit(ledger)
            if manifest_edit is not None:
                manifest_edit(manifest)
            run_judge(harness, directory, manifest, ledger, decoded=decoded, closure=closure)
    return refused(label, fragment, call)


def static_edit(label, fragment, predictions_edit=None, ledger_edit=None):
    def call():
        with tempfile.TemporaryDirectory() as directory:
            manifest, predictions, ledger = build(directory)
            if predictions_edit is not None:
                predictions_edit(predictions)
                ledger = vectors.build_float_ledger(predictions, FORMS)
            if ledger_edit is not None:
                ledger_edit(ledger)
            vectors.check_float_ledger(ledger, predictions, manifest, FORMS)
    return refused(label, fragment, call)


def real_manifest_edit(label, edit):
    """The committed manifest with an entry count changed; only its own file-count reason may reject it."""
    def call():
        document = json.loads((ROOT / vectors.DEFAULT_FLOAT_MANIFEST).read_text(encoding='utf-8'))
        edit(document)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'manifest.json'
            path.write_text(json.dumps(document), encoding='utf-8')
            vectors.load_float_manifest(path)
    return refused(label, 'invalid_manifest: file count', call)


def real_breadth_edit(label, fragment, edit):
    """The committed ledger with a breadth file moved between judged and refused, against the committed
    predictions and manifest."""
    def call():
        real = vectors.load_float_manifest(ROOT / vectors.DEFAULT_FLOAT_MANIFEST)
        ledger = vectors.load_float_ledger(ROOT / vectors.DEFAULT_FLOAT_LEDGER)
        edit(ledger)
        vectors.check_float_ledger(ledger, vectors.strict_json(ROOT / vectors.DEFAULT_FLOAT_PREDICTIONS), real)
    return refused(label, fragment, call)


def positive_group(harness):
    with tempfile.TemporaryDirectory() as directory:
        manifest, predictions, ledger = build(directory)
        vectors.check_float_ledger(ledger, predictions, manifest, FORMS)
        text = judged_text(harness, directory, manifest, ledger)
        assert 'CLOSURE composition judged=3 refused_by_design=1 lane_files=4 refused_form_pins=1 ' \
               'excluded_double_precision=1 total=6' in text
        assert 'PASS: float_vectors files=3 admitted=1496 excluded=4 pending=0 refused=1 controls=5/5 rejected' in text
        assert judged_text(harness, directory, manifest, ledger) == text, 'two runs print different output'
        assert vectors.check_float_closure(ledger, manifest, FORMS, EXPECTED) == (3, 1, 1, 1)
        before = {path.name: hashlib.sha256(path.read_bytes()).hexdigest() for path in Path(directory).iterdir()}
        judged_text(harness, directory, manifest, ledger)
        after = {path.name: hashlib.sha256(path.read_bytes()).hexdigest() for path in Path(directory).iterdir()}
        assert before == after, 'the judge changed a corpus file'
    real = vectors.load_float_manifest(ROOT / vectors.DEFAULT_FLOAT_MANIFEST)
    ledger = vectors.load_float_ledger(ROOT / vectors.DEFAULT_FLOAT_LEDGER)
    predictions = vectors.strict_json(ROOT / vectors.DEFAULT_FLOAT_PREDICTIONS)
    vectors.check_float_ledger(ledger, predictions, real)
    composition = vectors.check_float_closure(ledger, real)
    assert composition == (49, 0, 6, 11) and composition[0] + composition[1] == vectors.FLOAT_FILES
    assert not ledger['pending'] and len(ledger['judged']) + len(ledger['refused']) == 49
    assert sum(composition) == 66, 'the pinned lane composition is not 66 files'


def integer_group(harness):
    """The integer lane's output on its own synthetic corpus is the same bytes the lane printed before the float
    lane existed."""
    with tempfile.TemporaryDirectory() as directory:
        manifest, ledger = integer.build(directory)
        text = integer.judged_text(harness, directory, manifest, ledger)
    assert hashlib.sha256(text.encode('utf-8')).hexdigest() == INTEGER_OUTPUT_SHA256, \
        'the integer lane output changed'


def control_group(harness):
    count = 0

    def wrong_register(contents):
        item = contents[ADD_NAME][20]
        n = (item['opcodes'][1] >> 8) & 15
        m = (item['opcodes'][1] >> 4) & 15
        item['final']['fp1'][m] = item['final']['fp1'][n]
        item['final']['fp1'][n] = item['initial']['fp1'][n]

    def one_ulp(contents):
        item = contents[ADD_NAME][20]
        item['final']['fp1'][(item['opcodes'][1] >> 8) & 15] += 1

    def wrong_fpscr(contents):
        contents[ADD_NAME][20]['final']['fpscr'] ^= 4

    def altered(directory):
        path = Path(directory) / ADD_NAME
        blob = bytearray(path.read_bytes())
        blob[1000] ^= 1
        path.write_bytes(bytes(blob))

    def pin_altered(directory):
        path = Path(directory) / PIN_NAME
        blob = bytearray(path.read_bytes())
        blob[10] ^= 1
        path.write_bytes(bytes(blob))

    def move_to_judged(ledger):
        entry = ledger['refused'].pop()
        ledger['judged'].append({'name': entry['name'], 'form': entry['form'], 'total': RECORDS, 'admitted': 0,
                                 'excluded': {}})

    def pin_in_judged(ledger):
        ledger['judged'][0]['name'] = PIN_NAME

    def pending(ledger):
        entry = ledger['judged'].pop()
        ledger['pending'].append({'name': entry['name'], 'form': entry['form'], 'stage': 'moves'})

    def no_reason(ledger):
        ledger['refused'][0]['reason'] = ' '

    def swap_rules(ledger):
        ledger['rules'][0], ledger['rules'][1] = ledger['rules'][1], ledger['rules'][0]

    def swap_new_rules(ledger):
        names = [rule['name'] for rule in ledger['rules']]
        first, second = names.index('nan-pattern'), names.index('nan-operand-or-result')
        ledger['rules'][first], ledger['rules'][second] = ledger['rules'][second], ledger['rules'][first]

    def move_form(form):
        def move(ledger):
            entry = next(item for item in ledger['judged'] if item['form'] == form)
            ledger['judged'].remove(entry)
            ledger['refused'].append({'name': entry['name'], 'form': entry['form'], 'reason': 'moved by a control'})
        return move

    def off_by_one(ledger):
        ledger['judged'][0]['admitted'] += 1

    def drop_entry(document, key):
        document[key].pop()

    def add_entry(document, key):
        document[key].append(copy.deepcopy(document[key][-1]))

    count += judged_edit('missing_file', harness, 'missing_file: ' + LOAD_NAME,
                         disk_edit=lambda directory: (Path(directory) / LOAD_NAME).unlink())
    count += judged_edit('altered_file', harness, 'altered_file: ' + ADD_NAME, disk_edit=altered)
    count += judged_edit('truncated_file', harness, 'truncated_file: ' + LDS_NAME,
                         disk_edit=lambda directory: (Path(directory) / LDS_NAME).write_bytes(
                             (Path(directory) / LDS_NAME).read_bytes()[:-10]))
    count += judged_edit('missing_pin', harness, 'missing_file: ' + PIN_NAME,
                         disk_edit=lambda directory: (Path(directory) / PIN_NAME).unlink())
    count += judged_edit('altered_pin', harness, 'altered_file: ' + PIN_NAME, disk_edit=pin_altered)
    count += real_manifest_edit('manifest_48_entries', lambda document: drop_entry(document, 'files'))
    count += real_manifest_edit('manifest_50_entries', lambda document: add_entry(document, 'files'))
    count += real_manifest_edit('pin_list_5_entries', lambda document: drop_entry(document, 'refused_files'))
    count += real_manifest_edit('pin_list_7_entries', lambda document: add_entry(document, 'refused_files'))
    count += judged_edit('ledger_count_off_by_one', harness, 'count_drift: ' + ADD_NAME, ledger_edit=off_by_one)
    count += static_edit('ledger_differs_from_predictions', 'count_drift: float ledger differs from the predictions',
                         ledger_edit=off_by_one)
    count += static_edit('unused_rule', 'unused_rule: rule reserved-rm matches no vector',
                         predictions_edit=lambda predictions: predictions['unmatched_rules'].remove('reserved-rm'))
    count += judged_edit('rule_order_changed', harness, 'unknown_rule: harness and ledger rule names differ',
                         ledger_edit=swap_rules)
    count += judged_edit('refused_file_judged', harness, 'refused_judged', ledger_edit=move_to_judged)
    count += judged_edit('refused_pin_judged', harness, 'refused_judged', ledger_edit=pin_in_judged)
    count += judged_edit('refused_without_reason', harness, 'refused_without_reason', ledger_edit=no_reason)
    count += judged_edit('pending_at_closure', harness, 'closure_pending', ledger_edit=pending)
    count += judged_edit('composition_sum', harness, 'closure_sum',
                         manifest_edit=lambda manifest: manifest.update({'excluded_pr1': 2}))
    count += judged_edit('unlisted_word', harness, 'unlisted_word',
                         decoded=decoded_words() | {0xf00e})
    count += judged_edit('one_ulp_wrong_result', harness, 'reason=wrong_register field=fr', records_edit=one_ulp)
    count += judged_edit('wrong_register', harness, 'reason=wrong_register field=fr', records_edit=wrong_register)
    count += judged_edit('wrong_fpscr', harness, 'reason=wrong_register field=fpscr', records_edit=wrong_fpscr)
    count += judged_edit('judged_pattern_refused', harness, 'unjudged_mismatch: judged pattern',
                         decoded=decoded_words() - set(vectors.pattern_words('1111nnnnmmmm1000')))
    count += real_breadth_edit('judged_without_records', 'judged_without_records: 1111nnnn00001101',
                               lambda ledger: next(item for item in ledger['judged'] if item['form'] == 'fsts').update(
                                   {'admitted': 0, 'excluded': {'fd-set': RECORDS}}))
    count += static_edit('unused_rule_undeclared', 'unused_rule: rule ftrc-disagree matches no vector',
                         predictions_edit=lambda predictions: predictions['unmatched_rules'].remove('ftrc-disagree'))
    count += judged_edit('harness_rule_order_differs', harness, 'unknown_rule: harness and ledger rule names differ',
                         ledger_edit=swap_new_rules)
    count += real_breadth_edit('breadth_file_moved', 'count_drift: float ledger differs from the predictions',
                               move_form('ftrc'))
    count += judged_edit('empty_refused_list', harness, 'count_drift',
                         ledger_edit=lambda ledger: ledger['refused'].clear())
    count += real_breadth_edit('fmac_moved', 'count_drift: float ledger differs from the predictions',
                               move_form('fmac'))
    count += real_breadth_edit('fdiv_moved', 'count_drift: float ledger differs from the predictions',
                               move_form('fdiv'))
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--harness', required=True)
    arguments = parser.parse_args()
    harness = arguments.harness
    positive_group(harness)
    integer_group(harness)
    count = control_group(harness)
    assert count == EXPECTED_CONTROLS, 'counted %d controls, expected %d' % (count, EXPECTED_CONTROLS)
    print('PASS: float_vector_contract controls=%d' % count)


if __name__ == '__main__':
    main()
