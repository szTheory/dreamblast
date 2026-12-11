"""Run the admitted test card once to the frozen workpoint and compare every byte to the oracle.

The guest, the encoder and the C harness are admitted by the provenance suite. This suite
generates the oracle from the frozen pattern spec, encodes the admitted guest, runs the
already-built harness with ``--fixture``/``--oracle``/``--dump`` and independently compares
the copied frame to the oracle. Standard library only; nothing is written inside the
repository."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')

root = Path(__file__).resolve().parent.parent
manifest_path = root / 'tests/fixtures/sh4/pvr_test_card.json'
spec_path = root / 'tests/fixtures/sh4/test_card_pattern.json'
oracle_tool = root / 'tools/test_card_oracle.py'
encoder_tool = root / 'tools/encode_pvr_test_card.py'
source_path = root / 'tests/test_pvr_test_card.c'
CASE_NAME = 'case_pvr_test_card_words'
FRAME_BYTES = 153600
STRIDE_BYTES = 640
TIMEOUT = 30


def run_tool(arguments):
    """Run a bounded Python tool from the repository root and require a clean exit."""
    completed = subprocess.run([sys.executable, '-I'] + arguments, cwd=root,
                               capture_output=True, text=True, timeout=TIMEOUT)
    assert completed.returncode == 0, completed.stdout + completed.stderr
    return completed


def run_harness(executable, arguments, expected_status, expected_lines=()):
    """Run the built C harness and require its status and every exact output line."""
    completed = subprocess.run([str(executable)] + arguments, cwd=root,
                               capture_output=True, text=True, timeout=TIMEOUT)
    assert completed.returncode == expected_status, (
        'harness exited %d, expected %d: %s'
        % (completed.returncode, expected_status, completed.stdout + completed.stderr))
    combined = completed.stdout + completed.stderr
    for line in expected_lines:
        assert line in combined.splitlines(), 'missing expected line: ' + line
    return completed


def pixel_word(payload, offset):
    return payload[offset] | (payload[offset + 1] << 8)


def compare_dump(dump_bytes, oracle_bytes):
    """Compare every RGB565 word and report the first mismatch in the harness's own shape."""
    assert len(dump_bytes) == FRAME_BYTES, 'dump length %d differs' % len(dump_bytes)
    assert len(oracle_bytes) == FRAME_BYTES, 'oracle length %d differs' % len(oracle_bytes)
    for offset in range(0, FRAME_BYTES, 2):
        expected = pixel_word(oracle_bytes, offset)
        actual = pixel_word(dump_bytes, offset)
        if actual != expected:
            raise AssertionError(
                'pixel-mismatch offset=0x%08x row=%u column=%u expected=0x%04x actual=0x%04x'
                % (offset, offset // STRIDE_BYTES, (offset % STRIDE_BYTES) // 2, expected, actual))


def control(executable, label, arguments, reason, required=(), forbidden=()):
    """Require one control to fail with its exact reason and print the ledgered line."""
    completed = run_harness(executable, arguments, 1, [reason])
    combined = completed.stdout + completed.stderr
    for text in required:
        assert text in combined, 'control %s lacks %s' % (label, text)
    for text in forbidden:
        assert text not in combined, 'control %s must not report %s' % (label, text)
    print('CONTROL ' + label + ' reason=' + reason)


def main(argv):
    assert len(argv) == 2, 'usage: test_pvr_test_card_contract.py <db-pvr-testcard>'
    executable = Path(argv[1]).resolve()

    manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
    expectation = manifest['expectation']
    frame = expectation['frames'][0]
    mode = expectation['mode']
    work = frame['work']
    revision = frame['source_revision']
    vram_offset = frame['vram_offset']
    assert mode == {'width': 320, 'height': 240, 'stride_bytes': 640,
                    'format': 'RGB565 little-endian', 'frame_bytes': FRAME_BYTES}
    assert vram_offset == 0, 'the manifest must declare a zero vram offset'
    descriptor_line = (
        'descriptor width=320 height=240 stride=640 format=1 valid=1 length=153600'
        ' vram_offset=0x%08x source_revision=%d retired=%d'
        % (vram_offset, revision, work))

    with tempfile.TemporaryDirectory(prefix='dreamblast-test-card-contract-') as temporary:
        scratch = Path(temporary)
        oracle = scratch / 'oracle.bin'
        guest = scratch / 'guest.bin'
        dump = scratch / 'dump.bin'
        run_tool([str(oracle_tool), '--spec', str(spec_path), '--output', str(oracle)])
        run_tool([str(encoder_tool), '--source', 'tests/test_pvr_test_card.c',
                  '--case', CASE_NAME, '--output', str(guest)])
        assert len(guest.read_bytes()) == manifest['binary']['size']
        assert len(oracle.read_bytes()) == FRAME_BYTES
        run_harness(
            executable,
            ['--fixture', str(guest), '--oracle', str(oracle), '--dump', str(dump)],
            0,
            [descriptor_line,
             'PASS: original test card writes the declared RGB565 frame and four framebuffer registers'])
        compare_dump(dump.read_bytes(), oracle.read_bytes())

        control(executable, 'wrong-stride', ['--wrong-stride'],
                'descriptor-stride-mismatch expected=1280 actual=640')
        control(executable, 'wrong-pixel', ['--mutant-wrong-pixel', '--oracle', str(oracle)],
                'pixel-mismatch offset=0x00000000 row=0 column=0 expected=0xffff actual=0x0000',
                required=('pixel-mismatch',), forbidden=('fill-truncated',))
        control(executable, 'wrong-offset', ['--mutant-wrong-address'],
                'descriptor-offset-mismatch expected=0x00000000 actual=0x00000004')
        control(executable, 'truncated-fill', ['--mutant-truncated-fill', '--oracle', str(oracle)],
                'fill-truncated source_revision=38404 expected=38405',
                required=('fill-truncated',), forbidden=('pixel-mismatch',))
        control(executable, 'refused-tuple', ['--mutant-refused-tuple'],
                'register-tuple-refused status=2')
        control(executable, 'missing-output', ['--mutant-missing-output'],
                'no-output status=5')
        control(executable, 'guest-fault', ['--mutant-guest-fault'],
                'guest-fault stop=3 address=0xa5000001')

        short_oracle = scratch / 'short-oracle.bin'
        short_oracle.write_bytes(oracle.read_bytes()[:FRAME_BYTES - 1])
        control(executable, 'malformed-fixture', ['--oracle', str(short_oracle)],
                'fixture-identity expected=153600 actual=153599')

        mutant_oracle = scratch / 'mutant-oracle.bin'
        payload = bytearray(oracle.read_bytes())
        assert payload[153598] == 0x57
        payload[153598] = 0x56
        mutant_oracle.write_bytes(payload)
        control(executable, 'oracle-mutant', ['--oracle', str(mutant_oracle)],
                'pixel-mismatch offset=0x000257fe row=239 column=319 expected=0x7e56 actual=0x7e57')

    print('PASS: pvr_test_card_contract; full-frame oracle byte compare, descriptor including vram_offset, nine named negative controls')
    return 0


if __name__ == '__main__':
    raise SystemExit(main(sys.argv))
