"""Admit exact original CPU case source/encodings/policy; semantic truth is in C."""
import copy
import hashlib
import json
from pathlib import Path
import re
if not __debug__:
    raise RuntimeError('Assertions must be enabled')
root = Path(__file__).resolve().parent.parent
source = (root / 'tests/test_cpu.c').read_bytes()
manifest = json.loads((root / 'tests/fixtures/sh4/cpu.json').read_text())
reviewed_pin = 'a8687c9e89f0dfbb65c9812e3d893dc34f5cdfbccaff6bfc5a504293f419ed50'
cases = {}
for name, body in re.findall(r'static const uint16_t (case_\w+)\[\] = \{([^}]+)\};', source.decode()):
    tokens = [x.strip() for x in body.split(',')]
    assert all(re.fullmatch(r'0x[0-9a-fA-F]{4}', x) for x in tokens)
    assert name not in cases
    cases[name] = b''.join(int(x, 16).to_bytes(2, 'little') for x in tokens)
assert cases

def admit(record):
    assert hashlib.sha256(json.dumps(record, sort_keys=True, separators=(',', ':')).encode()).hexdigest() == reviewed_pin, 'Reviewed CPU fixture policy/expectations changed'
    assert record['source']['path'] == 'tests/test_cpu.c'
    assert record['source']['sha256'] == hashlib.sha256(source).hexdigest()
    assert record['profile'] == 'dreamcast-direct-load-diagnostic'
    assert record['recipe']['command'] == 'sh scripts/check.sh' and record['recipe']['cross_toolchain'] == 'not used'
    assert record['rights_status'] == {
        'code': 'original-local-authorized', 'assets': 'none',
        'generated_binary': 'original-local-authorized',
        'redistribution': 'not-authorized-pending-owner-decision'}
    assert {x['id'] for x in record['cases']} == set(cases)
    assert len(record['cases']) == len(cases)
    for case in record['cases']:
        payload = cases[case['id']]
        assert case['size'] == len(payload) and case['sha256'] == hashlib.sha256(payload).hexdigest()
        assert case['expected'] and 0 < case['budget'] <= 1000000
admit(manifest)
for kind in ('digest', 'missing-case', 'rights', 'expected-result'):
    changed = copy.deepcopy(manifest)
    if kind == 'digest': changed['cases'][0]['sha256'] = '0' * 64
    elif kind == 'missing-case': changed['cases'].pop()
    elif kind == 'rights': changed['rights_status']['redistribution'] = 'authorized'
    else: changed['cases'][0]['expected']['r2'] = 999
    try:
        admit(changed)
    except AssertionError:
        pass
    else:
        raise RuntimeError('Admission accepted incorrect ' + kind)
print('PASS: cpu_provenance; exact original cases, expected literals, source/encoding identity and rights policy; mutation controls executed')
