"""Independent semantic and fixture checks through the real public-API runner."""
import copy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')
root = Path(__file__).resolve().parent.parent
runner = Path(sys.argv[1]).resolve()
fixture_dir = root / 'tests/fixtures/sh4'
manifest_bytes = (fixture_dir / 'mailbox.json').read_bytes()
assert hashlib.sha256(manifest_bytes).hexdigest() == '1f30e03abe6121b3b72b916bbfa88212fdfc53b1e34549f05aed7e14dbbb31d8', 'Fixture admission record changed; review rights/provenance before repinning'
manifest = json.loads(manifest_bytes)
assert manifest['fixture_id'] == 'dreamblast-sh4-mailbox-v1'
assert manifest['source']['sha256'] == hashlib.sha256((fixture_dir / 'mailbox.words').read_bytes()).hexdigest()
assert manifest['recipe']['encoder_sha256'] == hashlib.sha256((root / 'tools/encode_fixture.py').read_bytes()).hexdigest()
assert manifest['expected']['mailbox_u32_le'] == 42 and manifest['expected']['source']
assert manifest['profile'] == {'id': 'dreamcast-direct-load-diagnostic', 'entry': 0x8c010000, 'mailbox': 0x8c010014, 'budget': 6}
def admit(record):
    assert record['recipe']['command'] == 'python3 tools/encode_fixture.py tests/fixtures/sh4/mailbox.words build/mailbox.bin'
    assert record['recipe']['runtime'] == 'Python 3.9 or newer; standard library only'
    assert sys.version_info >= (3, 9)
    assert record['recipe']['cross_toolchain'] == 'not used'
    assert record['rights_status'] == {
        'code': 'original-local-authorized', 'assets': 'none',
        'generated_binary': 'original-local-authorized',
        'redistribution': 'not-authorized-pending-owner-decision'}
admit(manifest)
for section, field, wrong in [
    ('recipe', 'command', 'invented-build-command'),
    ('recipe', 'runtime', 'unrecorded-toolchain'),
    ('rights_status', 'redistribution', 'authorized')]:
    changed_metadata = copy.deepcopy(manifest); changed_metadata[section][field] = wrong
    try:
        admit(changed_metadata)
    except AssertionError:
        pass
    else:
        raise RuntimeError('Admission accepted incorrect ' + section + '/' + field)
for field in ('code', 'assets', 'generated_binary', 'redistribution'):
    assert isinstance(manifest['rights'][field], str) and manifest['rights'][field].strip()

def invoke(path, expected, budget, exit_code, observed, retired, stop=0):
    result = subprocess.run([str(runner), '--fixture', str(path), '--expect', str(expected), '--budget', str(budget)], capture_output=True, text=True, timeout=10)
    assert result.returncode == exit_code, (result.returncode, result.stdout, result.stderr)
    report = json.loads(result.stdout)
    assert report['mailbox'] == observed and report['retired'] == retired, report
    assert report['stop'] == stop and report['expected'] == expected, report
    assert report['fixture'] == str(path), 'Fixture path report did not round-trip'
    assert report['profile'] == manifest['profile']['id'] and report['expected_source'] == 'host-argument'
    return report

with tempfile.TemporaryDirectory() as tmp:
    fixture = Path(tmp) / 'café 路径 \"mailbox\".bin'
    subprocess.run([sys.executable, '-I', str(root / 'tools/encode_fixture.py'), str(fixture_dir / 'mailbox.words'), str(fixture)], check=True, capture_output=True, timeout=10)
    original = fixture.read_bytes()
    assert original == bytes.fromhex('14 e1 16 e2 13 63 2c 33 32 20 09 00')
    assert len(original) == manifest['binary']['size'] == 12
    digest = hashlib.sha256(original).hexdigest()
    assert digest == manifest['binary']['sha256']
    report = invoke(fixture, 42, 6, 0, 42, 6)
    assert report['r3'] == 42 and report['pc'] == 0x8c01000c
    invoke(fixture, 43, 6, 2, 42, 6)
    print('CONTROL wrong-result: rejected observed42 expected43')
    changed = bytearray(original); changed[2] = 23; fixture.write_bytes(changed)
    invoke(fixture, 42, 6, 2, 43, 6)
    print('CONTROL changed-guest: rejected observed43 expected42')
    fixture.write_bytes(original)
    invoke(fixture, 42, 4, 2, 0, 4)
    print('CONTROL missing-output: rejected observed0 expected42 before store')
    fixture.write_bytes(bytes.fromhex('ff ff'))
    fault = invoke(fixture, 0, 1, 4, 0, 0, stop=1)
    assert fault['pc'] == 0x8c010000
print('PASS: guest_semantics; fixture=' + manifest['fixture_id'] + ' sha256=' + digest)
