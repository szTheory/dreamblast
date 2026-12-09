"""Portable contract of the third-party vector lane (standard library, run as python3 -I with asserts on).

Project-authored records stand in for the corpus: two judged forms (a post-increment long load and an add) plus
one form with no vector file. Every expected value is worked out from the manual operation lines of those two
instructions, written to a private temporary directory and judged by the real harness. A separate four-instruction
probe exercises ordered memory operations. A positive run passes first, then each counted control must be refused
for its own reason. Nothing here reads downloaded data or the network, and no judgement of the downloaded corpus is
claimed; the full-tier suite integer_vectors does that."""
import argparse
import contextlib
import copy
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import stat
import struct
import subprocess
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('vectors', ROOT / 'tools/vectors.py')
vectors = importlib.util.module_from_spec(spec)
spec.loader.exec_module(vectors)

EXPECTED_CONTROLS = 77  # counted controls; removing one control call must change this number
FORMS = (('mov-l-load-postinc', '0110nnnnmmmm0110'), ('add', '0011nnnnmmmm1100'), ('nop', '0000000000001001'))
LOAD_NAME = '0110nnnnmmmm0110_sz0_pr0.json.bin'
ADD_NAME = '0011nnnnmmmm1100_sz0_pr0.json.bin'
RULES = ('trapa-no-entry', 'privileged-in-user', 'enters-user-mode', 'rte-slot-old-bank', 'unaligned-fetch',
         'address-in-user', 'unaligned-data', 'self-branch')
SR_MD, SR_RB = 0x40000000, 0x20000000
NOP = 0x0009
RECORDS = 500


# ---- records, packed in the committed layout -------------------------------------------------------
def state(pc, sr, regs, ssr=SR_MD, spc=0x8c000500, gbr=0):
    return {'pc': pc, 'gbr': gbr, 'sr': sr, 'ssr': ssr, 'spc': spc, 'vbr': 0x8c000000,
            'sgr': 0x0c00f000, 'r': list(regs),
            'bank': [0x0c030000 + 0x10 * k for k in range(8)]}


def cycle(actions=0, fetch=0, read=None, write=None):
    return {'actions': actions, 'fetch': fetch, 'read': read, 'write': write}


def record(opcode, initial, final=None, read=None):
    """Four instructions run from pc: a no-op, the instruction under test and two no-ops."""
    pc = initial['pc']
    cycles = [cycle(4, pc + 2 * k) for k in range(4)]
    if read is not None:
        cycles[2]['actions'] |= 1
        cycles[2]['read'] = read
    return {'initial': initial, 'final': copy.deepcopy(initial if final is None else final), 'cycles': cycles,
            'opcodes': [NOP, opcode, NOP, NOP, NOP]}


def pack_state(identifier, value):
    tail = [value['pc'], value['gbr'], value['sr'], value['ssr'], value['spc'], value['vbr'], value['sgr'],
            0, 0, 0, 0, 0, 0]
    words = [0x11c, identifier] + value['r'] + value['bank'] + [0] * 32 + tail
    return struct.pack('<71I', *words)


def pack_record(item):
    data = struct.pack('<I', 0x314) + pack_state(1, item['initial']) + pack_state(2, item['final'])
    data += struct.pack('<3I', 0xbc, 3, 4)
    for entry in item['cycles']:
        address, size, value = entry['read'] if entry['read'] else (0, 0, 0)
        waddress, wsize, wvalue = entry['write'] if entry['write'] else (0, 0, 0)
        data += struct.pack('<IIIIQIIQI', entry['actions'], entry['fetch'], 0, waddress, wvalue, wsize,
                            address, value, size)
    data += struct.pack('<2I', 0x1c, 4) + struct.pack('<5I', *item['opcodes'])
    assert len(data) == 788
    return data


def load_records():
    """MOV.L @R3+,R2: R2 receives the longword at R3 and R3 grows by four."""
    items = []
    for index in range(RECORDS):
        regs = [0x0c010000 + 0x100 * k for k in range(16)]
        regs[3] = 0x0c020000 + 4 * index
        value = (0x01020304 + 0x11 * index) & 0xffffffff
        initial = state(0x8c000100 + 2 * (index % 64), SR_MD | (index & 1), regs)
        final = copy.deepcopy(initial)
        final['r'][2] = value
        final['r'][3] = regs[3] + 4
        final['pc'] = initial['pc'] + 8
        items.append(record(0x6236, initial, final, read=(regs[3], 4, value)))
    return items


def add_records():
    """ADD R3,R2 for most records, then one record of each exclusion and a second self-branch."""
    items = []
    for index in range(RECORDS - len(RULES) - 1):
        regs = [0x0c010000 + 0x100 * k for k in range(16)]
        regs[2] = (0x00001000 + 0x37 * index) & 0xffffffff
        regs[3] = (0x7fff0000 + 0x1d * index) & 0xffffffff
        initial = state(0x8c000200 + 2 * (index % 64), SR_MD, regs)
        final = copy.deepcopy(initial)
        final['r'][2] = (regs[2] + regs[3]) & 0xffffffff
        final['pc'] = initial['pc'] + 8
        items.append(record(0x323c, initial, final))
    regs = [0x0c010000 + 0x100 * k for k in range(16)]
    pc = 0x8c000300
    privileged = state(pc, 0, regs)
    user_entry = state(pc, SR_MD, [0] + regs[1:])
    old_bank = state(pc, SR_MD, regs, ssr=SR_MD | SR_RB)
    odd_fetch = state(pc + 1, SR_MD, regs)
    odd_data = state(pc, SR_MD, regs[:2] + [0x0c010002] + regs[3:])
    address_user_regs = list(regs)
    address_user_regs[1] = 0x80000000
    address_user = state(pc, 0, address_user_regs)
    plain = state(pc, SR_MD, regs)
    taken = state(pc, SR_MD | 1, regs)
    for opcode, initial in ((0xc301, plain), (0x402e, privileged), (0x400e, user_entry), (0x002b, old_bank),
                            (NOP, odd_fetch), (0x0193, address_user), (0x6326, odd_data),
                            (0x8ffe, plain), (0x8dfe, taken)):
        items.append(record(opcode, initial))
    return items


OR_NAME = '0010nnnnmmmm1011_sz0_pr0.json.bin'


def or_records():
    """OR R3,R2 (word 0x223b): R2 becomes R2 | R3, worked out from the manual operation line Rn | Rm -> Rn.
    The word is decoded only by the program profile, so the scene profile alone must refuse it."""
    items = []
    for index in range(RECORDS):
        regs = [0x0c010000 + 0x100 * k for k in range(16)]
        regs[2] = (0x0000f0f0 + 0x91 * index) & 0xffffffff
        regs[3] = (0x00ff00ff ^ (0x1357 * index)) & 0xffffffff
        initial = state(0x8c000400 + 2 * (index % 64), SR_MD | (index & 1), regs)
        final = copy.deepcopy(initial)
        final['r'][2] = regs[2] | regs[3]
        final['pc'] = initial['pc'] + 8
        items.append(record(0x223b, initial, final))
    return items


def build(directory, records_edit=None, bytes_edit=None, forms_present=2):
    """Writes the synthetic corpus and returns its manifest, ledger and file bytes."""
    contents = {LOAD_NAME: [pack_record(item) for item in load_records()]}
    if forms_present == 2:
        contents[ADD_NAME] = [pack_record(item) for item in add_records()]
    if records_edit is not None:
        loads = load_records()
        records_edit(loads)
        contents[LOAD_NAME] = [pack_record(item) for item in loads]
    data = {name: bytearray(b''.join(parts)) for name, parts in contents.items()}
    if bytes_edit is not None:
        bytes_edit(data)
    entries = []
    for name, blob in sorted(data.items()):
        (Path(directory) / name).write_bytes(bytes(blob))
        entries.append({'name': name, 'size': vectors.FILE_BYTES, 'sha256': hashlib.sha256(bytes(blob)).hexdigest()})
    files = [{'name': LOAD_NAME, 'form': 'mov-l-load-postinc', 'total': RECORDS, 'admitted': RECORDS, 'excluded': {}}]
    unjudged = [{'form': 'nop', 'pattern': '0000000000001001'}]
    if forms_present == 2:
        exclusions = {rule: 1 for rule in RULES}
        exclusions['self-branch'] = 2
        files.append({'name': ADD_NAME, 'form': 'add', 'total': RECORDS,
                      'admitted': RECORDS - sum(exclusions.values()), 'excluded': exclusions})
    else:
        unjudged.insert(0, {'form': 'add', 'pattern': '0011nnnnmmmm1100'})
    ledger = {'rules': [{'name': rule} for rule in RULES], 'files': files, 'unjudged': unjudged}
    return {'files': entries}, ledger


def decoded_words():
    words = set()
    for _, pattern in FORMS:
        words |= set(vectors.pattern_words(pattern))
    return words


def run_judge(harness, directory, manifest, ledger, decoded=None):
    return vectors.judge_corpus(harness, Path(directory), manifest, ledger, forms=FORMS,
                                decoded=decoded_words() if decoded is None else decoded)


def judged_text(harness, directory, manifest, ledger):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        assert run_judge(harness, directory, manifest, ledger) == 0
    return out.getvalue()


# ---- controls --------------------------------------------------------------------------------------
def refused(label, fragment, call, forbidden=None):
    """Runs call; it must raise VectorRefusal (or print a failure line) carrying fragment and not forbidden."""
    out = io.StringIO()
    try:
        with contextlib.redirect_stdout(out):
            call()
    except vectors.VectorRefusal as error:
        text = str(error) + '\n' + out.getvalue()
        assert fragment in text, 'control %s rejected for the wrong reason: %s' % (label, str(error)[:80])
        assert forbidden is None or forbidden not in text, 'control %s reported the outranked reason' % label
        assert 'PASS' not in out.getvalue(), 'control %s printed a PASS line' % label
        print('CONTROL %s rejected' % label)
        return 1
    raise RuntimeError('The lane accepted incorrect ' + label)


def access_control_group(harness):
    result = subprocess.run([harness, '--access-controls'], check=False, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if result.returncode != 0:
        raise AssertionError('ordered-access controls failed: ' + result.stderr.strip() + '\n' + result.stdout.strip())
    lines = result.stdout.splitlines()
    rejected = [line for line in lines if line.endswith(' rejected')]
    assert len(rejected) == 9, 'ordered-access harness emitted %d rejected controls, expected 9' % len(rejected)
    assert lines[-1:] == ['PASS: vector_access_controls positives=8 negatives=9'], \
        'ordered-access harness omitted its positive/negative summary'
    for line in lines:
        print(line)
    return len(rejected)


def b6_alignment_group(harness):
    cases = (
        ('0100mmmm00000110_sz0_pr0.json.bin', 0x4306, 3, (0x1000, 0x1001)),
        ('0100nnnn00000010_sz0_pr0.json.bin', 0x4f02, 15, (0x1004, 0x1005)),
    )
    with tempfile.TemporaryDirectory() as directory:
        for filename, opcode, base_register, addresses in cases:
            records = []
            for index in range(RECORDS):
                address = addresses[0] if index < RECORDS - 1 else addresses[1]
                regs = [0x1000 + 0x100 * k for k in range(16)]
                regs[base_register] = address
                initial = state(0x8c001000 + 8 * index, SR_MD, regs)
                records.append(record(opcode, initial))
            path = Path(directory) / filename
            path.write_bytes(b''.join(pack_record(item) for item in records))
            result = vectors.run_harness(harness, path, filename, True)
            assert result['failed'] == 0, 'B6 input-only alignment classification failed'
            assert result['total'] == RECORDS and result['admitted'] == RECORDS - 1, \
                'B6 aligned and unaligned counts differ'
            counts = dict(result['rules'])
            assert counts['unaligned-data'] == 1, 'B6 longword alignment used the wrong effective address'
    print('CONTROL b6-memory-census accepted')
    return 1


def b7_alignment_group(harness):
    cases = (
        ('0100mmmm00010111_sz0_pr0.json.bin', 0x4317, 'base', (0x1000, 0x1001)),
        ('0100nnnn00010011_sz0_pr0.json.bin', 0x4313, 'predec', (0x1004, 0x1005)),
        ('11000101dddddddd_sz0_pr0.json.bin', 0xc502, 'gbr', (0x1000, 0x1001)),
        ('11000110dddddddd_sz0_pr0.json.bin', 0xc603, 'gbr', (0x1000, 0x1001)),
        ('11000001dddddddd_sz0_pr0.json.bin', 0xc102, 'gbr', (0x1000, 0x1001)),
        ('11000010dddddddd_sz0_pr0.json.bin', 0xc203, 'gbr', (0x1000, 0x1001)),
    )
    with tempfile.TemporaryDirectory() as directory:
        for filename, opcode, address_kind, addresses in cases:
            items = []
            for index in range(RECORDS):
                address = addresses[0] if index < RECORDS - 1 else addresses[1]
                regs = [0x1000 + 0x100 * k for k in range(16)]
                gbr = 0
                if address_kind == 'base':
                    regs[3] = address
                elif address_kind == 'predec':
                    regs[3] = address
                else:
                    gbr = address
                initial = state(0x8c002000 + 8 * index, 0, regs, gbr=gbr)
                items.append(record(opcode, initial))
            path = Path(directory) / filename
            path.write_bytes(b''.join(pack_record(item) for item in items))
            result = vectors.run_harness(harness, path, filename, True)
            assert result['failed'] == 0, 'B7 input-only alignment classification failed for ' + filename
            assert result['total'] == RECORDS and result['admitted'] == RECORDS - 1, \
                'B7 aligned and unaligned counts differ for ' + filename
            assert dict(result['rules'])['unaligned-data'] == 1, \
                'B7 alignment used the wrong effective address for ' + filename
    print('CONTROL b7-memory-census accepted')
    return 1


def judged_edit(label, harness, fragment, records_edit=None, bytes_edit=None, ledger_edit=None, forbidden=None,
                disk_edit=None):
    def call():
        with tempfile.TemporaryDirectory() as directory:
            manifest, ledger = build(directory, records_edit, bytes_edit)
            if disk_edit is not None:
                disk_edit(Path(directory) / LOAD_NAME)
            if ledger_edit is not None:
                ledger_edit(ledger)
            run_judge(harness, directory, manifest, ledger)
    return refused(label, fragment, call, forbidden)


def control_group(harness):
    count = 0

    def breadth_inputs():
        document = vectors.strict_json(ROOT / vectors.BREADTH_PATH)
        manifest = vectors.load_manifest(ROOT / vectors.DEFAULT_MANIFEST)
        return document, manifest

    def wrong_register(loads):
        loads[5]['final']['r'][0] ^= 1

    def added_access(loads):
        loads[5]['cycles'][3]['actions'] |= 2
        loads[5]['cycles'][3]['write'] = (0x0c000000, 4, 0)

    def removed_read(loads):
        loads[5]['cycles'][2]['actions'] &= ~1

    def removed_read_and_register(loads):
        removed_read(loads)
        wrong_register(loads)

    def truncate(path):
        path.write_bytes(path.read_bytes()[:-10])

    def alter(path):
        blob = bytearray(path.read_bytes())
        blob[1000] ^= 1
        path.write_bytes(bytes(blob))

    def bad_magic(data):
        data[LOAD_NAME][788 * 3] ^= 1

    def drift(ledger):
        ledger['files'][0]['admitted'] -= 1
        ledger['files'][0]['excluded'] = {'trapa-no-entry': 1}

    def unused(ledger):
        ledger['rules'].append({'name': 'extra-rule'})

    def renamed(ledger):
        ledger['rules'][-1]['name'] = 'renamed-rule'
        ledger['files'][1]['excluded']['renamed-rule'] = ledger['files'][1]['excluded'].pop(RULES[-1])

    def bad_sum(ledger):
        ledger['files'][1]['admitted'] += 1

    count += judged_edit('wrong_register', harness, 'reason=wrong_register', records_edit=wrong_register)
    count += judged_edit('missing_access', harness, 'reason=missing_access', records_edit=added_access)
    count += judged_edit('extra_access', harness, 'reason=extra_access', records_edit=removed_read)
    count += judged_edit('access_outranks_register', harness, 'reason=extra_access',
                         records_edit=removed_read_and_register, forbidden='reason=wrong_register')
    count += judged_edit('truncated_file', harness, 'truncated_file', disk_edit=truncate)
    count += judged_edit('altered_file', harness, 'altered_file', disk_edit=alter)

    def missing_file():
        with tempfile.TemporaryDirectory() as directory:
            manifest, ledger = build(directory)
            (Path(directory) / ADD_NAME).unlink()
            run_judge(harness, directory, manifest, ledger)
    count += refused('missing_file', 'missing_file', missing_file)

    def missing_corpus():
        with tempfile.TemporaryDirectory() as directory:
            manifest, ledger = build(directory)
        with tempfile.TemporaryDirectory() as empty:
            run_judge(harness, empty, manifest, ledger)
    count += refused('missing_corpus', 'missing_corpus', missing_corpus)
    count += judged_edit('bad_magic', harness, 'bad_magic', bytes_edit=bad_magic)
    count += judged_edit('count_drift', harness, 'count_drift', ledger_edit=drift)
    count += judged_edit('unused_rule', harness, 'unused_rule', ledger_edit=unused)
    count += judged_edit('unknown_rule', harness, 'unknown_rule', ledger_edit=renamed)
    count += judged_edit('bad_sum', harness, 'bad_sum', ledger_edit=bad_sum)

    names = [LOAD_NAME, ADD_NAME]
    unjudged = [{'form': 'nop', 'pattern': '0000000000001001'}]
    count += refused('unlisted_word', 'unlisted_word',
                     lambda: vectors.check_coverage(decoded_words() | {0xffff}, names, unjudged, FORMS))
    partial = decoded_words() - {vectors.pattern_words('0011nnnnmmmm1100')[7]}
    count += refused('half_decoded_pattern', 'half_decoded_pattern',
                     lambda: vectors.check_coverage(partial, names, unjudged, FORMS))

    def unverified_download():
        with tempfile.TemporaryDirectory() as directory:
            destination = Path(directory) / LOAD_NAME
            entry = {'name': LOAD_NAME, 'size': 5, 'sha256': hashlib.sha256(b'right').hexdigest()}
            try:
                vectors.install_verified(b'wrong', destination, entry)
            finally:
                assert not destination.exists(), 'a file with the final name exists after a hash mismatch'
                assert not list(Path(directory).iterdir()), 'a temporary file was left behind'
    count += refused('unverified_download', 'fetch_refused', unverified_download)

    def interrupted_judge():
        with tempfile.TemporaryDirectory() as directory:
            manifest, ledger = build(directory)
            killer = Path(directory) / 'killed-harness'
            killer.write_text('#!/bin/sh\nkill -9 $$\n')
            killer.chmod(stat.S_IRWXU)
            run_judge(killer, directory, manifest, ledger)
    count += refused('interrupted_judge', 'harness_error', interrupted_judge)

    def invalid_name():
        with tempfile.TemporaryDirectory() as directory:
            manifest, ledger = build(directory)
            manifest['files'][0]['name'] = '../' + manifest['files'][0]['name']
            run_judge(harness, directory, manifest, ledger)
    count += refused('invalid_name', 'invalid_name', invalid_name)

    def unjudged_mismatch():
        with tempfile.TemporaryDirectory() as directory:
            manifest, ledger = build(directory, forms_present=1)
            ledger['unjudged'] = [{'form': 'nop', 'pattern': '0000000000001001'}]
            run_judge(harness, directory, manifest, ledger)
    count += refused('unjudged_mismatch', 'unjudged_mismatch', unjudged_mismatch)

    def doctored_entry():
        manifest = json.loads((ROOT / vectors.DEFAULT_MANIFEST).read_text())
        assert vectors.load_manifest(ROOT / vectors.DEFAULT_MANIFEST) == manifest, 'the pinned manifest is refused'
        manifest['files'][0]['sha256'] = '0' * 64
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'manifest.json'
            path.write_text(json.dumps(manifest))
            vectors.load_manifest(path)
    count += refused('doctored_entry', 'file digests', doctored_entry)

    def unsafe_directory():
        vectors.split_listing(['a b/' + LOAD_NAME])
    count += refused('unsafe_directory', 'directory pattern', unsafe_directory)

    def only_scene_profile():
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / OR_NAME
            path.write_bytes(b''.join(pack_record(item) for item in or_records()))
            both = vectors.run_harness(harness, path, OR_NAME, False)
            assert both['failed'] == 0 and both['admitted'] == RECORDS, 'the OR records are not judged by the pair of machines'
            result = vectors.run_harness(harness, path, OR_NAME, False, profile='scene')
            for line in result['failures']:
                print(line)
            if result['failed']:
                raise vectors.VectorRefusal('judge_failed: %d record(s) disagree' % result['failed'])
    count += refused('profile_mismatch', 'reason=profile_mismatch', only_scene_profile)

    def breadth_missing():
        document, manifest = breadth_inputs()
        document['candidates'].pop()
        vectors.validate_breadth_inventory(document, manifest)
    count += refused('breadth-inventory-missing', 'breadth_inventory_missing', breadth_missing)

    def breadth_extra():
        document, manifest = breadth_inputs()
        document['candidates'].append({})
        vectors.validate_breadth_inventory(document, manifest)
    count += refused('breadth-inventory-extra', 'breadth_inventory_extra', breadth_extra)

    def breadth_overlap():
        document, manifest = breadth_inputs()
        document['candidates'][-1]['pattern'] = document['candidates'][0]['pattern']
        vectors.validate_breadth_inventory(document, manifest)
    count += refused('breadth-inventory-overlap', 'breadth_inventory_overlap', breadth_overlap)

    def breadth_identity_drift():
        document, manifest = breadth_inputs()
        next(item for item in document['candidates'] if item['family'] == 'B7' and item['pattern'] ==
             '11001101iiiiiiii')['form'] = 'and-b-gbr-relabelled'
        vectors.validate_breadth_inventory(document, manifest)
    count += refused('breadth-inventory-identity', 'breadth_inventory_identity', breadth_identity_drift)

    def breadth_budget_stops():
        vectors.check_breadth_budget_gates(2203, 2253, 2468, 2518, 2467, 2517)
    count += refused('breadth-budget-stop', 'breadth_budget_stop', breadth_budget_stops)

    count += breadth_evidence_report_controls()

    def breadth_prepared_inputs():
        document, manifest = breadth_inputs()
        candidates = vectors.validate_breadth_inventory(document, manifest)
        prepared = vectors.load_b2_prepared(ROOT / vectors.B2_PREPARED_PATH)
        ledger = vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER)
        return candidates, manifest, prepared, ledger

    def prepared_edit(label, fragment, edit):
        candidates, manifest, prepared, ledger = breadth_prepared_inputs()
        edit(prepared)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text('```b2-prepared-json\n' + json.dumps(prepared) + '\n```\n')
            return refused(label, fragment,
                           lambda: vectors.validate_b2_prepared_record(path, candidates, manifest, ledger))

    count += prepared_edit('breadth-b2-prepared-missing', 'breadth_prepared_missing',
                           lambda record: record['forms'].pop())
    count += prepared_edit('breadth-b2-prepared-route', 'breadth_prepared_route',
                           lambda record: record['forms'][0].update(route='tested-unsupported-stop'))
    count += prepared_edit('breadth-b2-prepared-counts', 'breadth_prepared_counts',
                           lambda record: record['forms'][0].update(admitted=499))

    def b3_prepared_inputs():
        document, manifest = breadth_inputs()
        candidates = vectors.validate_breadth_inventory(document, manifest)
        prepared = vectors.load_b3_prepared(ROOT / vectors.B3_PREPARED_PATH)
        ledger = vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER)
        return candidates, manifest, prepared, ledger

    def b3_prepared_edit(label, fragment, edit):
        candidates, manifest, prepared, ledger = b3_prepared_inputs()
        edit(prepared)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text('```b3-prepared-json\n' + json.dumps(prepared) + '\n```\n')
            return refused(label, fragment,
                           lambda: vectors.validate_b3_prepared_record(path, candidates, manifest, ledger))

    count += b3_prepared_edit('breadth-b3-prepared-missing', 'breadth_prepared_missing',
                              lambda record: record['forms'].pop())
    count += b3_prepared_edit('breadth-b3-prepared-route', 'breadth_prepared_route',
                              lambda record: record['forms'][0].update(route='tested-unsupported-stop'))
    count += b3_prepared_edit('breadth-b3-prepared-counts', 'breadth_prepared_counts',
                              lambda record: record['forms'][0].update(admitted=499))

    def b4_prepared_inputs():
        document, manifest = breadth_inputs()
        candidates = vectors.validate_breadth_inventory(document, manifest)
        prepared = vectors.load_b4_prepared(ROOT / vectors.B4_PREPARED_PATH)
        ledger = vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER)
        return candidates, manifest, prepared, ledger

    def b4_prepared_edit(label, fragment, edit):
        candidates, manifest, prepared, ledger = b4_prepared_inputs()
        edit(prepared)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text('```b4-prepared-json\n' + json.dumps(prepared) + '\n```\n')
            return refused(label, fragment,
                           lambda: vectors.validate_b4_prepared_record(path, candidates, manifest, ledger))

    count += b4_prepared_edit('breadth-b4-prepared-missing', 'breadth_prepared_missing',
                              lambda record: record['forms'].pop())
    count += b4_prepared_edit('breadth-b4-prepared-route', 'breadth_prepared_route',
                              lambda record: record['forms'][0].update(route='tested-unsupported-stop'))
    count += b4_prepared_edit('breadth-b4-prepared-counts', 'breadth_prepared_counts',
                              lambda record: record['forms'][0].update(admitted=499))

    def b5_prepared_inputs():
        document, manifest = breadth_inputs()
        candidates = vectors.validate_breadth_inventory(document, manifest)
        prepared = vectors.load_b5_prepared(ROOT / vectors.B5_PREPARED_PATH)
        ledger = vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER)
        return candidates, manifest, prepared, ledger

    def b5_prepared_edit(label, fragment, edit):
        candidates, manifest, prepared, ledger = b5_prepared_inputs()
        edit(prepared)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text('```b5-prepared-json\n' + json.dumps(prepared) + '\n```\n')
            return refused(label, fragment,
                           lambda: vectors.validate_b5_prepared_record(path, candidates, manifest, ledger))

    count += b5_prepared_edit('breadth-b5-prepared-missing', 'breadth_prepared_missing',
                              lambda record: record['forms'].pop())
    count += b5_prepared_edit('breadth-b5-prepared-route', 'breadth_prepared_route',
                              lambda record: record['forms'][0].update(route='tested-unsupported-stop'))
    count += b5_prepared_edit('breadth-b5-prepared-counts', 'breadth_prepared_counts',
                              lambda record: record['forms'][0].update(admitted=499))

    def b5_manual_basis():
        document, manifest = breadth_inputs()
        next(item for item in document['candidates'] if item['form'] == 'sts-mach')['disposition_basis'] = 'unsupported basis'
        vectors.validate_breadth_inventory(document, manifest)
    count += refused('breadth-b5-manual-basis', 'breadth_unaudited_disposition', b5_manual_basis)

    def b5_table_missing():
        candidates, manifest, _, ledger = b5_prepared_inputs()
        source = (ROOT / vectors.B5_PREPARED_PATH).read_text()
        row = next(line for line in source.splitlines() if line.startswith('| `sts-macl` |'))
        source = source.replace(row + '\n', '', 1)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text(source)
            vectors.validate_b5_prepared_record(path, candidates, manifest, ledger)
    count += refused('breadth-b5-prepared-table', 'breadth_prepared_table', b5_table_missing)

    def b6_prepared_inputs():
        document, manifest = breadth_inputs()
        candidates = vectors.validate_breadth_inventory(document, manifest)
        prepared = vectors.load_b6_prepared(ROOT / vectors.B6_PREPARED_PATH)
        ledger = vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER)
        return candidates, manifest, prepared, ledger

    def b6_prepared_edit(label, fragment, edit):
        candidates, manifest, prepared, ledger = b6_prepared_inputs()
        edit(prepared)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text('## B6 prepared evidence\n| Form | Route |\n|---|---|\n' +
                            '| `clrmac` | `offline-vector-judgment`; citation |\n' +
                            '```b6-prepared-json\n' + json.dumps(prepared) + '\n```\n')
            return refused(label, fragment,
                           lambda: vectors.validate_b6_prepared_record(path, candidates, manifest, ledger))

    count += b6_prepared_edit('breadth-b6-prepared-missing', 'breadth_prepared_missing',
                              lambda record: record['forms'].pop())
    count += b6_prepared_edit('breadth-b6-prepared-route', 'breadth_prepared_route',
                              lambda record: record['forms'][0].update(route='tested-unsupported-stop'))
    count += b6_prepared_edit('breadth-b6-prepared-counts', 'breadth_prepared_counts',
                              lambda record: record['forms'][0].update(admitted=499))

    def b6_table_missing():
        candidates, manifest, _, ledger = b6_prepared_inputs()
        source = (ROOT / vectors.B6_PREPARED_PATH).read_text()
        row = next(line for line in source.splitlines() if line.startswith('| `clrmac` |'))
        source = source.replace(row + '\n', '', 1)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text(source)
            vectors.validate_b6_prepared_record(path, candidates, manifest, ledger)
    count += refused('breadth-b6-prepared-table', 'breadth_prepared_table', b6_table_missing)
    def b7_prepared_inputs():
        document, manifest = breadth_inputs()
        candidates = vectors.validate_breadth_inventory(document, manifest)
        prepared = vectors.load_b7_prepared(ROOT / vectors.B7_PREPARED_PATH)
        ledger = vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER)
        return candidates, manifest, prepared, ledger

    def b7_prepared_edit(label, fragment, edit):
        candidates, manifest, prepared, ledger = b7_prepared_inputs()
        edit(prepared)
        expected = [item for item in candidates if item['family'] == 'B7']
        table = '## B7 prepared evidence\n| Form | Route | Operation and input census |\n|---|---|---|\n'
        table += ''.join('| `%s` | `%s`; offline census | Expected values are written before Core. |\n' %
                         (item['form'], item['planned_route']) for item in expected)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text(table + '```b7-prepared-json\n' + json.dumps(prepared) + '\n```\n')
            return refused(label, fragment,
                           lambda: vectors.validate_b7_prepared_record(path, candidates, manifest, ledger))

    count += b7_prepared_edit('breadth-b7-prepared-missing', 'breadth_prepared_missing',
                              lambda record: record['forms'].pop())
    count += b7_prepared_edit('breadth-b7-prepared-route', 'breadth_prepared_route',
                              lambda record: record['forms'][0].update(route='tested-unsupported-stop'))
    count += b7_prepared_edit('breadth-b7-prepared-counts', 'breadth_prepared_counts',
                              lambda record: record['forms'][0].update(admitted=499))

    def b7_table_missing():
        candidates, manifest, _, ledger = b7_prepared_inputs()
        source = (ROOT / vectors.B7_PREPARED_PATH).read_text()
        row = next(line for line in source.splitlines() if line.startswith('| `ldc-gbr` |') and
                   '`offline-vector-judgment`' in line)
        source = source.replace(row + '\n', '', 1)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text(source)
            vectors.validate_b7_prepared_record(path, candidates, manifest, ledger)
    count += refused('breadth-b7-prepared-table', 'breadth_prepared_table', b7_table_missing)

    def b8_prepared_inputs():
        document, manifest = breadth_inputs()
        candidates = vectors.validate_breadth_inventory(document, manifest)
        prepared = vectors.load_b8_prepared(ROOT / vectors.B8_PREPARED_PATH)
        ledger = vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER)
        return candidates, manifest, prepared, ledger

    def b8_prepared_edit(label, fragment, edit):
        candidates, manifest, prepared, ledger = b8_prepared_inputs()
        edit(prepared)
        expected = [item for item in candidates if item['family'] == 'B8']
        table = '## B8 prepared evidence\n| Form | Route | Operation and input census |\n|---|---|---|\n'
        table += ''.join('| `%s` | `%s`; prepared disposition | Authored before Core. |\n' %
                         (item['form'], item['planned_route']) for item in expected)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text(table + '```b8-prepared-json\n' + json.dumps(prepared) + '\n```\n')
            return refused(label, fragment,
                           lambda: vectors.validate_b8_prepared_record(path, candidates, manifest, ledger))

    count += b8_prepared_edit('breadth-b8-prepared-missing', 'breadth_prepared_missing',
                              lambda record: record['forms'].pop())
    count += b8_prepared_edit('breadth-b8-prepared-route', 'breadth_prepared_route',
                              lambda record: record['forms'][0].update(route='manual-oracle-before-core'))
    count += b8_prepared_edit('breadth-b8-prepared-counts', 'breadth_prepared_counts',
                              lambda record: record['forms'][0].update(admitted=499))
    count += b8_prepared_edit('breadth-b8-prepared-nofile', 'breadth_prepared_route',
                              lambda record: record['forms'][8].update(total=0))

    def b8_table_missing():
        candidates, manifest, _, ledger = b8_prepared_inputs()
        source = (ROOT / vectors.B8_PREPARED_PATH).read_text()
        row = next(line for line in source.splitlines() if line.startswith('| `clrs` |'))
        source = source.replace(row + '\n', '', 1)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text(source)
            vectors.validate_b8_prepared_record(path, candidates, manifest, ledger)
    count += refused('breadth-b8-prepared-table', 'breadth_prepared_table', b8_table_missing)

    def b9_prepared_inputs():
        document, manifest = breadth_inputs()
        candidates = vectors.validate_breadth_inventory(document, manifest)
        prepared = vectors.load_b9_prepared(ROOT / vectors.B9_PREPARED_PATH)
        ledger = vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER)
        return candidates, manifest, prepared, ledger

    def b9_prepared_edit(label, fragment, edit):
        candidates, manifest, prepared, ledger = b9_prepared_inputs()
        edit(prepared)
        expected = [item for item in candidates if item['family'] == 'B9']
        table = '## B9 prepared evidence\n| Form | Route | Operation and input census |\n|---|---|---|\n'
        table += ''.join('| `%s` | `%s`; prepared disposition | Authored before Core. |\n' %
                         (item['form'], item['planned_route']) for item in expected)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text(table + '```b9-prepared-json\n' + json.dumps(prepared) + '\n```\n')
            return refused(label, fragment,
                           lambda: vectors.validate_b9_prepared_record(path, candidates, manifest, ledger))

    count += b9_prepared_edit('breadth-b9-prepared-missing', 'breadth_prepared_missing',
                              lambda record: record['forms'].pop())
    count += b9_prepared_edit('breadth-b9-prepared-route', 'breadth_prepared_route',
                              lambda record: record['forms'][0].update(route='tested-unsupported-stop'))
    count += b9_prepared_edit('breadth-b9-prepared-counts', 'breadth_prepared_counts',
                              lambda record: record['forms'][next(i for i, form in enumerate(record['forms'])
                                                                  if form['vector_filename'] is not None)].update(
                                                                      admitted=499))
    count += b9_prepared_edit('breadth-b9-prepared-nofile', 'breadth_prepared_route',
                              lambda record: record['forms'][0].update(total=0))

    def b9_table_missing():
        candidates, manifest, _, ledger = b9_prepared_inputs()
        source = (ROOT / vectors.B9_PREPARED_PATH).read_text()
        row = next(line for line in source.splitlines() if line.startswith('| `pref` |'))
        source = source.replace(row + '\n', '', 1)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oracles.md'
            path.write_text(source)
            vectors.validate_b9_prepared_record(path, candidates, manifest, ledger)
    count += refused('breadth-b9-prepared-table', 'breadth_prepared_table', b9_table_missing)
    count += b6_alignment_group(harness)
    count += b7_alignment_group(harness)
    count += access_control_group(harness)
    return count


def positive_group(harness):
    with tempfile.TemporaryDirectory() as directory:
        manifest, ledger = build(directory)
        text = judged_text(harness, directory, manifest, ledger)
        assert 'PASS: integer_vectors files=2 admitted=991 excluded=9 unjudged=1 controls=3/3 rejected' in text
        again = judged_text(harness, directory, manifest, ledger)
        assert again == text, 'two runs print different output'
        before = {name.name: hashlib.sha256(name.read_bytes()).hexdigest() for name in Path(directory).iterdir()}
        first = vectors.harness_controls(harness, Path(directory) / LOAD_NAME, LOAD_NAME)
        second = vectors.harness_controls(harness, Path(directory) / LOAD_NAME, LOAD_NAME)
        assert first == second == vectors.CONTROL_LINES, 'the reject controls differ between two runs'
        after = {name.name: hashlib.sha256(name.read_bytes()).hexdigest() for name in Path(directory).iterdir()}
        assert before == after, 'the reject controls changed a corpus file'
        derived = vectors.derive_unjudged([LOAD_NAME, ADD_NAME], FORMS)
        assert derived == ledger['unjudged'] == [{'form': 'nop', 'pattern': '0000000000001001'}]
        vectors.check_coverage(decoded_words(), [LOAD_NAME, ADD_NAME], derived, FORMS)

    document = vectors.strict_json(ROOT / vectors.BREADTH_PATH)
    manifest = vectors.load_manifest(ROOT / vectors.DEFAULT_MANIFEST)
    candidates = vectors.validate_breadth_inventory(document, manifest)
    digest, paths, contents = vectors.baseline_core(
        document['baseline']['core_revision'], document['baseline']['core_files'])
    assert digest == document['baseline']['core_sha256'], 'the frozen Core revision digest differs'
    baseline_rows = vectors.decode_rows(contents['src/db_cpu.c'], 'baseline')
    assert vectors.validate_breadth_census(baseline_rows, manifest, candidates) == (63, 104)
    current_rows = vectors.decode_rows((ROOT / 'src/db_cpu.c').read_text(encoding='utf-8'), 'current')
    current_coverage, _ = vectors.row_profile_coverage(
        [row for row in current_rows if row['op'] != 'DB_OP_FPU'], 'current')
    assert vectors.integer_coverage(harness) == set().union(*current_coverage.values()), \
        'the live decode rows differ from the judge coverage'
    print('CONTROL breadth-inventory-pass accepted')
    prepared = vectors.validate_b2_prepared_record(ROOT / vectors.B2_PREPARED_PATH, candidates, manifest,
                                                   vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER))
    assert len(prepared) == 12, 'the B2 prepared record does not account for every frozen form'
    print('CONTROL breadth-b2-prepared-pass accepted')
    prepared = vectors.validate_b3_prepared_record(ROOT / vectors.B3_PREPARED_PATH, candidates, manifest,
                                                   vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER))
    assert len(prepared) == 17, 'the B3 prepared record does not account for every frozen form'
    print('CONTROL breadth-b3-prepared-pass accepted')
    prepared = vectors.validate_b4_prepared_record(ROOT / vectors.B4_PREPARED_PATH, candidates, manifest,
                                                   vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER))
    assert len(prepared) == 12, 'the B4 prepared record does not account for every frozen form'
    print('CONTROL breadth-b4-prepared-pass accepted')
    prepared = vectors.validate_b5_prepared_record(ROOT / vectors.B5_PREPARED_PATH, candidates, manifest,
                                                   vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER))
    assert len(prepared) == 7 and sum(entry['route'] == 'manual-oracle-before-core' for entry in prepared) == 2, \
        'the B5 prepared record does not account for its five vector and two manual routes'
    print('CONTROL breadth-b5-prepared-pass accepted')
    prepared = vectors.validate_b6_prepared_record(ROOT / vectors.B6_PREPARED_PATH, candidates, manifest,
                                                   vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER))
    assert len(prepared) == 8 and sum(entry['admitted'] for entry in prepared) == 2523, \
        'the B6 prepared record does not match its eight input-only routes'
    print('CONTROL breadth-b6-prepared-pass accepted')
    prepared = vectors.validate_b7_prepared_record(ROOT / vectors.B7_PREPARED_PATH, candidates, manifest,
                                                   vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER))
    assert len(prepared) == 14 and sum(entry['admitted'] for entry in prepared) == 4965 and \
        sum(sum(entry['excluded'].values()) for entry in prepared) == 2035 and \
        all(entry['route'] == 'offline-vector-judgment' for entry in prepared), \
        'the B7 prepared record does not match its 14 input-only routes'
    print('CONTROL breadth-b7-prepared-pass accepted')
    prepared = vectors.validate_b8_prepared_record(ROOT / vectors.B8_PREPARED_PATH, candidates, manifest,
                                                   vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER))
    assert len(prepared) == 13 and sum(entry['route'] == 'offline-vector-judgment' for entry in prepared) == 3 and \
        sum(entry['route'] == 'tested-unsupported-stop' for entry in prepared) == 10 and \
        sum(entry['vector_filename'] is not None for entry in prepared) == 11, \
        'the B8 prepared record does not distinguish the three judged forms from ten stops'
    print('CONTROL breadth-b8-prepared-pass accepted')
    prepared = vectors.validate_b9_prepared_record(ROOT / vectors.B9_PREPARED_PATH, candidates, manifest,
                                                   vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER))
    assert len(prepared) == 9 and sum(entry['route'] == 'manual-oracle-before-core' for entry in prepared) == 1 and \
        sum(entry['route'] == 'tested-unsupported-stop' for entry in prepared) == 8 and \
        sum(entry['vector_filename'] is not None for entry in prepared) == 6 and \
        next(entry for entry in prepared if entry['form'] == 'pref')['total'] is None, \
        'the B9 prepared record does not preserve PREF manual disposition and six input-only files'
    print('CONTROL breadth-b9-prepared-pass accepted')
    breadth_evidence_report_pass()


def breadth_evidence_inputs():
    document = vectors.strict_json(ROOT / vectors.BREADTH_PATH)
    manifest = vectors.load_manifest(ROOT / vectors.DEFAULT_MANIFEST)
    candidates = vectors.validate_breadth_inventory(document, manifest)
    ledger = vectors.load_ledger(ROOT / vectors.DEFAULT_LEDGER)
    prepared = []
    for _, (validate, _, path) in vectors.BREADTH_PREPARED_AUDITS.items():
        prepared.extend(validate(ROOT / path, candidates, manifest, ledger))
    paths = vectors.current_core_paths()
    digest, lines = vectors.current_core_digest(paths)
    rendered = vectors.render_breadth_evidence(document, candidates, manifest, ledger, prepared,
                                               paths, digest, lines)
    return rendered, digest, lines


def breadth_evidence_report_pass():
    rendered, digest, lines = breadth_evidence_inputs()
    vectors.validate_breadth_evidence_text(rendered, rendered, digest, lines)
    final_record = (
        '\n## Final verification\n\n'
        '- Core SHA-256: `%s`; tracked Core line count: %d.\n'
        '- Full Release: PASS, 50 required tests; config `CMAKE_BUILD_TYPE=Release DREAMBLAST_TIER=full`; elapsed 1.00 s; source SHA-256 `%s`.\n'
        '- Clang sanitizer: PASS, 50 required tests; config `CMAKE_BUILD_TYPE=Debug CMAKE_C_COMPILER=clang DREAMBLAST_SANITIZERS=ON DREAMBLAST_TIER=full`; elapsed 1.00 s; source SHA-256 `%s`.\n'
        '- Offline result judgment: PASS, files=151 admitted=57897 excluded=17603; input-only census: files=16 admitted=4006 excluded=3994.\n'
        '- Final breadth evidence check on the tested Release harness: PASS; Phase 18 reserve: 50 lines; unresolved candidates: 0.\n' %
        (digest, lines, digest, digest))
    vectors.validate_breadth_evidence_text(rendered + final_record, rendered, digest, lines, require_final=True)
    assert rendered.count('| `') >= 276 and 'unresolved candidates: **0**' in rendered, \
        'the final report is missing candidate, file, or unresolved counts'
    print('CONTROL breadth-evidence-render-pass accepted')


def breadth_evidence_report_controls():
    rendered, digest, lines = breadth_evidence_inputs()
    count = 0

    def reject(label, edited):
        return refused(label, 'breadth_evidence_drift',
                       lambda: vectors.validate_breadth_evidence_text(edited, rendered, digest, lines))

    count_text = '| All manifest files, including input-only files | 167 files | 83500 |'
    assert rendered.count(count_text) == 1, 'the report has no unique combined count row'
    count += reject('breadth-evidence-count', rendered.replace(count_text,
                   '| All manifest files, including input-only files | 166 files | 83500 |', 1))

    rule_row = next(line for line in rendered.splitlines() if line.startswith('| address-in-user |'))
    count += reject('breadth-evidence-missing-rule', rendered.replace(rule_row + '\n', '', 1))
    count += reject('breadth-evidence-unused-rule', rendered.replace(
        rule_row, rule_row + '\n| unused-rule | 0 | 0 | 0 |', 1))

    candidate_row = next(line for line in rendered.splitlines() if line.startswith('| `clrt` |'))
    count += reject('breadth-evidence-missing-candidate', rendered.replace(candidate_row + '\n', '', 1))
    wrong_profile = candidate_row.replace('admit program; refuse diagnostic, scene',
                                           'admit diagnostic; refuse scene', 1)
    assert wrong_profile != candidate_row, 'the candidate profile row was not found'
    count += reject('breadth-evidence-wrong-profile', rendered.replace(candidate_row, wrong_profile, 1))

    unresolved = rendered.replace('unresolved candidates: **0**', 'unresolved candidates: **1**', 1)
    count += reject('breadth-evidence-unresolved', unresolved)
    count += refused('breadth-evidence-missing-final', 'breadth_evidence_final_missing',
                     lambda: vectors.validate_breadth_evidence_text(rendered, rendered, digest, lines,
                                                                     require_final=True))
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--harness', required=True)
    arguments = parser.parse_args()
    harness = arguments.harness
    positive_group(harness)
    count = control_group(harness)
    assert count == EXPECTED_CONTROLS, 'counted %d controls, expected %d' % (count, EXPECTED_CONTROLS)
    print('PASS: vector_contract controls=%d/%d rejected' % (count, EXPECTED_CONTROLS))


if __name__ == '__main__':
    main()
