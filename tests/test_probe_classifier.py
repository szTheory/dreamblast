"""Classifier suite: one synthetic observation per branch, expected codes from the registry.

Run with python3 -I. The registry supplies every name and class; no expected code is a literal, and
every detail key a branch reads or writes is checked against the registry vocabulary."""
import sys
from pathlib import Path

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')

root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / 'tools'))
import probe_classify  # noqa: E402

registry = probe_classify.load_registry(root / 'docs' / 'probe-reasons.json')
VOCABULARY = set(registry['detail_keys'])
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def code(name):
    return probe_classify.code_for_name(registry, name)


def classify_case(label, observation, expected_name):
    got = probe_classify.classify(observation, registry)
    assert got['code'] == code(expected_name), (label, got, expected_name)
    entry = probe_classify.entry_for_code(registry, got['code'])
    assert got['name'] == entry['name'] and got['class'] == entry['class'], (label, got, entry)
    assert set(got['detail']) <= set(entry['detail_keys']), (label, got['detail'], entry['detail_keys'])
    assert set(observation.get('detail') or {}) <= VOCABULARY, (label, observation['detail'])
    control('%s: code %d name=%s class=%s' % (label, got['code'], got['name'], got['class']))
    return got


# One fixture per classifier branch, in branch-table order. The expected value is a registry name;
# classify_case derives the numeric code from the registry.
FIXTURES = (
    ('harness-failure', {'status': 'harness-failure', 'stage': 'firmware-mapped',
                         'detail': {'stage': 'firmware-mapped'}}, 'harness_failure'),
    ('refused', {'status': 'refused', 'stage': 'firmware-mapped',
                 'detail': {'sub_reason': 'firmware_size'}}, 'refused'),
    ('security-mismatch', {'stop_name': 'unsupported_opcode', 'stage': 'BIOS-entry',
                           'security': {'state': 2, 'computed': 0xE51A, 'expected': 0x1AE5},
                           'detail': {'pc': 0xA000012C, 'opcode': 0xFFFF, 'fpu': True}},
     'security_mismatch'),
    ('unsupported-opcode', {'stop_name': 'unsupported_opcode', 'stage': 'BIOS-entry',
                            'detail': {'pc': 0xA0000100, 'opcode': 0xFFFF, 'fpu': False}},
     'unsupported_opcode'),
    ('unsupported-fpu-opcode', {'stop_name': 'unsupported_opcode', 'stage': 'BIOS-entry',
                                'detail': {'pc': 0xA0000100, 'opcode': 0xF00D, 'fpu': True}},
     'unsupported_fpu_opcode'),
    ('fetch-fault', {'stop_name': 'fetch_fault', 'stage': 'BIOS-entry',
                     'detail': {'fault_address': 0x8C010000, 'pc': 0x8C010000}}, 'fetch_fault'),
    ('store-fault-flash', {'stop_name': 'store_fault', 'stage': 'BIOS-entry',
                           'detail': {'fault_address': 0x00200010, 'region': 'flash', 'value': 0x1,
                                      'pc': 0xA0000100}},
     'flash_access_refused'),
    ('store-fault-ram', {'stop_name': 'store_fault', 'stage': 'BIOS-entry',
                         'detail': {'fault_address': 0x0C000000, 'region': 'ram', 'value': 0x1,
                                    'pc': 0xA0000100}},
     'store_fault'),
    ('load-fault-device', {'stop_name': 'load_fault', 'stage': 'disc-read',
                           'detail': {'fault_address': 0xA05F7000, 'region': 'gd',
                                      'register': 'status', 'pc': 0xA0000100}},
     'unimplemented_register_read'),
    ('load-fault-ram', {'stop_name': 'load_fault', 'stage': 'BIOS-entry',
                        'detail': {'fault_address': 0x0C000000, 'region': 'ram',
                                   'pc': 0xA0000200}}, 'load_fault'),
    ('illegal-slot', {'stop_name': 'illegal_slot', 'stage': 'BIOS-entry',
                      'detail': {'pc': 0xA0000300, 'opcode': 0x0000}}, 'illegal_slot'),
    ('maple-fault', {'stop_name': 'maple_fault', 'stage': 'BIOS-entry', 'detail': {}},
     'unimplemented_register_write'),
    ('aica-fault', {'stop_name': 'aica_fault', 'stage': 'BIOS-entry', 'detail': {}},
     'unimplemented_register_write'),
    ('bios-vector-selector', {'stop_name': 'bios_vector', 'stage': 'disc-read',
                              'detail': {'vector': 0xBC, 'selector': 0x02, 'pc': 0x8C00F400}},
     'missing_syscall_function'),
    ('bios-vector', {'stop_name': 'bios_vector', 'stage': 'disc-read',
                     'detail': {'vector': 0xB0, 'pc': 0x8C00F400}}, 'missing_syscall_vector'),
    ('serial-full', {'stop_name': 'serial_full', 'stage': 'game-frame', 'detail': {}},
     'harness_failure'),
    ('bl1-exception', {'stop_name': 'bl1_exception', 'stage': 'BIOS-entry',
                       'detail': {'vector': 0x160, 'pc': 0xA0000000, 'opcode': 0xC315}},
     'bl1_exception'),
    ('program-return-marker', {'stop_name': 'program_return', 'stage': 'game-frame',
                               'marker': 'abcd', 'expected_marker': 'abcd', 'detail': {}},
     'marker'),
    ('program-return', {'stop_name': 'program_return', 'stage': 'game-frame', 'detail': {}},
     'harness_failure'),
    ('program-return-clean', {'status': 'returned', 'stop_name': 'program_return',
                              'stage': 'game-frame', 'detail': {'core_stop': 'program_return'}},
     'ok'),
    ('returned-marker', {'status': 'returned', 'stage': 'game-frame',
                         'marker': 'abcd', 'expected_marker': 'abcd', 'detail': {}}, 'marker'),
    ('frame', {'status': 'frame', 'stage': 'game-frame',
               'frame': {'width': 640, 'height': 480, 'non_uniform': True}, 'detail': {}},
     'frame'),
    ('frame-uniform-black', {'status': 'frame', 'stage': 'license-screen',
                             'frame': {'width': 640, 'height': 480, 'non_uniform': False,
                                       'uniform_value': 0x00000000, 'frame_index': 0,
                                       'stop_reason': 'unsupported_opcode'}, 'detail': {}},
     'uniform_frame'),
    ('frame-uniform-white', {'status': 'frame', 'stage': 'license-screen',
                             'frame': {'width': 640, 'height': 480, 'non_uniform': False,
                                       'uniform_value': 0xFFFFFFFF, 'frame_index': 0,
                                       'stop_reason': 'unsupported_opcode'}, 'detail': {}},
     'uniform_frame'),
    ('frame-uniform-gray', {'status': 'frame', 'stage': 'license-screen',
                            'frame': {'width': 640, 'height': 480, 'non_uniform': False,
                                      'uniform_value': 0x00C0C0C0, 'frame_index': 0,
                                      'stop_reason': 'unsupported_opcode'}, 'detail': {}},
     'uniform_frame'),
    ('frame-uniform-mismatch', {'status': 'frame', 'stage': 'license-screen',
                                'frame': {'width': 640, 'height': 480, 'non_uniform': False,
                                          'uniform_value': 0x00C0C0C0, 'record_match': False,
                                          'mismatch_field': 'native_hash', 'frame_index': 0,
                                          'stop_reason': 'unsupported_opcode'}, 'detail': {}},
     'uniform_frame'),
    ('frame-record-mismatch', {'status': 'frame', 'stage': 'license-screen',
                               'frame': {'width': 640, 'height': 480, 'non_uniform': True,
                                         'record_match': False, 'mismatch_field': 'native_hash',
                                         'native_hash': '0000000000000000', 'frame_index': 0,
                                         'stop_reason': 'unsupported_opcode',
                                         'uniform_value': None}, 'detail': {}},
     'frame_record_mismatch'),
    ('interrupt-wait', {'status': 'budget', 'stage': 'license-screen',
                        'pc_pages': [{'page': 0x8C00F, 'count': 100}],
                        'events': {'last_device_read': 0xA05F8000, 'ist': 0x0001, 'iml': 0x0000},
                        'detail': {}}, 'interrupt_wait'),
    ('infinite-loop', {'status': 'budget', 'stage': 'BIOS-entry',
                       'pc_pages': [{'page': 0xA0000, 'count': 100}], 'events': {},
                       'detail': {}}, 'infinite_loop'),
    ('budget', {'status': 'budget', 'stage': 'disc-read',
                'pc_pages': [{'page': 0x8C010, 'count': 10}, {'page': 0x8C020, 'count': 10},
                             {'page': 0x8C030, 'count': 10}],
                'events': {}, 'detail': {'seconds': 0}}, 'budget'),
    ('otherwise', {'status': 'stopped', 'stop_name': 'mystery_stop', 'stage': 'BIOS-entry',
                   'detail': {}}, 'harness_failure'),
)


def fixtures_case():
    assert len(FIXTURES) == 31, 'one fixture per classifier branch and frame-bar variant, got %d' % len(FIXTURES)
    results = {}
    for label, observation, expected_name in FIXTURES:
        results[label] = classify_case(label, observation, expected_name)
    got = results['maple-fault']
    assert got['detail']['region'] == 'maple' and got['detail']['core_stop'] == 'maple_fault', got
    control('maple-fault detail: region maple and core_stop from stop_name')
    got = results['aica-fault']
    assert got['detail']['region'] == 'aica' and got['detail']['core_stop'] == 'aica_fault', got
    control('aica-fault detail: region aica and core_stop from stop_name')
    got = results['interrupt-wait']
    assert got['detail']['inferred'] is True and got['detail']['page'] == 0x8C00F, got
    control('interrupt-wait detail: inferred true with the concentrated page')
    got = results['infinite-loop']
    assert got['detail']['inferred'] is True and got['detail']['page'] == 0xA0000, got
    control('infinite-loop detail: inferred true with the concentrated page')
    got = results['budget']
    assert 'inferred' not in got['detail'], got
    control('budget detail: no inferred key for a spread pc')
    got = results['frame-uniform-black']
    assert got['detail']['uniform_value'] == 0 and got['detail']['stop_reason'] == 'unsupported_opcode', got
    control('uniform-frame detail: the uniform value and the frame stop reason are kept')
    got = results['frame-uniform-mismatch']
    assert got['name'] == 'uniform_frame' and got['detail']['uniform_value'] == 0x00C0C0C0, got
    control('uniform-frame precedence: a uniform frame wins over a record mismatch')
    got = results['frame-record-mismatch']
    assert got['detail']['mismatch_field'] == 'native_hash', got
    assert got['detail']['native_hash'] == '0000000000000000', got
    control('frame-record-mismatch detail: the named field and native hash are kept')
    # Driver-shaped detail: the classifier copies the observation's detail wholesale, so keys an
    # entry does not declare must be filtered out of the published verdict.
    assert 'pc' not in results['store-fault-ram']['detail'], results['store-fault-ram']
    assert 'pc' not in results['store-fault-flash']['detail'], results['store-fault-flash']
    assert 'pc' not in results['load-fault-device']['detail'], results['load-fault-device']
    assert 'seconds' not in results['budget']['detail'], results['budget']
    control('driver-shape: undeclared per-entry detail keys are filtered from the verdict')


def detail_contract_case():
    """A driver-shaped harness failure keeps core_stop and drops the undeclared reason key."""
    observation = {'status': 'harness-failure', 'stage': 'firmware-mapped',
                   'detail': {'stage': 'firmware-mapped', 'core_stop': 'nondeterministic',
                              'reason': 'nondeterministic'}}
    got = probe_classify.classify(observation, registry)
    entry = probe_classify.entry_for_code(registry, got['code'])
    assert got['name'] == entry['name'] == 'harness_failure', got
    assert set(got['detail']) <= set(entry['detail_keys']), got
    assert 'reason' not in got['detail'], got
    control('detail-contract: a nondeterministic harness failure drops the undeclared reason key')


def coverage_case():
    vocabulary = set(registry['detail_keys'])
    missing = probe_classify.BRANCH_READ_KEYS - vocabulary
    assert not missing, 'branch table reads undeclared detail keys %s' % sorted(missing)
    assert 'fpu' in probe_classify.BRANCH_READ_KEYS, 'fpu must be a branch-read key'
    control('coverage: every branch-read key is in the registry vocabulary, fpu present')
    for entry in registry['entries']:
        extra = set(entry['detail_keys']) - vocabulary
        assert not extra, (entry['name'], sorted(extra))
    control('coverage: every entry detail_keys value is in the vocabulary')


def stages_case():
    for stage in registry['stages']:
        observation = {'status': 'harness-failure', 'stage': stage, 'detail': {'stage': stage}}
        got = probe_classify.classify(observation, registry)
        assert got['stage'] == stage, (stage, got)
    control('stages: all eight registry stage names are accepted')
    for bad in ('unknown-stage', 0, 3):
        try:
            probe_classify.classify({'status': 'harness-failure', 'stage': bad, 'detail': {}},
                                    registry)
        except ValueError:
            pass
        else:
            raise AssertionError('stage %r was accepted' % (bad,))
    control('stages: an unknown name and a numeric index are refused')
    observation = {'status': 'harness-failure', 'stage': 'BIOS-entry',
                   'stage_history': [{'stage': 'firmware-mapped'}, {'stage': 'BIOS-entry'},
                                     {'stage': 'BIOS-entry'}], 'detail': {}}
    got = probe_classify.classify(observation, registry)
    assert got['stage'] == 'BIOS-entry', got
    control('stages: duplicate stage-history entries collapse without changing the furthest stage')
    try:
        probe_classify.classify({'status': 'harness-failure', 'stage_history': 'nope', 'detail': {}},
                                registry)
    except ValueError:
        control('stages: a non-list stage history is refused')
    else:
        raise AssertionError('a non-list stage history was accepted')


def planted_wrong_code_case():
    got = probe_classify.classify(FIXTURES[0][1], registry)
    try:
        assert got['code'] == code('refused')
    except AssertionError:
        control('negative: a planted wrong code (refused) is refused')
    else:
        raise AssertionError('the planted wrong code was accepted')


fixtures_case()
coverage_case()
stages_case()
planted_wrong_code_case()
detail_contract_case()
print('PASS: probe_classifier fixtures=%d controls=%d' % (len(FIXTURES), controls))
