"""Admit the original compiled video guest evidence (stdlib only, run as python3 -I with asserts on).

Group admission (local tier): the retained video guest build passes strict admission, the manifest schema, image digest,
symbols, pinned straight-line distances, timing fields and frame-model digest agree with the reviewed fixture and the literal
file, the linker script is byte-identical to the paced one, and each counted control on a temporary copy is refused with its
own reason. Semantic truth stays in the consumer and its controls; this file only admits what the consumer runs."""
import argparse
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
EXPECTED_ADMISSION_CONTROLS = 12


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


def refuses(label, fragment, action):
    try:
        action()
    except ValueError as error:  # the guest tools raise Refusal, a ValueError subclass
        assert fragment in str(error), 'control %s refused for the wrong reason: %s' % (label, error)
        print('CONTROL %s refused: %s' % (label, str(error)[:96]))
        return 1
    raise RuntimeError('Admission accepted incorrect ' + label)


def admission(manifest):
    video = module('dreamblast_video_guest', ROOT / 'tools/video_guest.py')
    common = video.common
    manifest = manifest if manifest.is_absolute() else ROOT / manifest
    assert manifest.is_file(), 'the retained video guest build is a prerequisite of this local suite: ' + str(manifest)
    root = video.workspace(manifest.parent.parent)
    tools = common.workspace('build-phase9')
    original = video.admit(root, tools, manifest)
    reviewed = video.fixture()
    start = reviewed['image']['load']
    # reviewed facts the manifest must carry
    assert original['schema'] == 1 and original['profile'] == 'dreamcast-direct-load-video'
    assert set(original['distances']) == set(video.DISTANCE_KEYS) and all(type(v) is int and v >= 1 for v in original['distances'].values())
    assert original['symbols'] == video.expected_symbols(reviewed) and original['image']['sha256'] == reviewed['image']['sha256']
    assert original['timing'] == video.timing() == reviewed['timing'], 'timing fields differ from the literal file'
    assert hashlib.sha256(video.frame_model(video.ORACLE, video.FRAMES)).hexdigest() == reviewed['frame_sha256']
    assert (ROOT / 'tests/fixtures/sh4/compiled_video.ld').read_bytes() == (ROOT / 'tests/fixtures/sh4/compiled_paced.ld').read_bytes(), \
        'the linker script is not the paced one'
    with tempfile.TemporaryDirectory(prefix='dreamblast-video-admit-') as scratch:
        work = Path(scratch).resolve()
        shutil.copytree(root / 'guest', work / 'guest')
        copied = work / 'guest/manifest.json'
        assert video.admit(work, tools, copied) == original, 'the temporary copy must admit before any control'
        image = (work / 'guest/guest.bin').read_bytes()
        listing = (work / 'guest/guest.dis').read_text()
        controls = 0

        def with_manifest(change):
            data = copy.deepcopy(original)
            change(data)
            copied.write_bytes(json.dumps(data).encode())
            try:
                video.admit(work, tools, copied)
            finally:
                copied.write_bytes(json.dumps(original).encode())

        def with_image(offset, mask):
            changed = bytearray(image)
            changed[offset] ^= mask
            return bytes(changed)

        def changed_image_byte():
            (work / 'guest/guest.bin').write_bytes(with_image(0x20, 0x01))
            try:
                video.admit(work, tools, copied)
            finally:
                (work / 'guest/guest.bin').write_bytes(image)

        def wrong_vector_symbol():
            with_manifest(lambda data: data['symbols'].__setitem__('_video_vector', data['symbols']['_video_vector'] + 4))

        def changed_source_digest():
            with_manifest(lambda data: data['sources'].__setitem__(next(iter(data['sources'])), '0' * 64))

        def rights_authorized():
            with_manifest(lambda data: data['rights'].__setitem__('redistribution', 'authorized'))

        def changed_distance():
            with_manifest(lambda data: data['distances'].__setitem__('tcnt_load_to_store', data['distances']['tcnt_load_to_store'] + 1))

        def changed_band():
            with_manifest(lambda data: data['timing'].__setitem__('band_high', data['timing']['band_high'] + 1))

        def changed_divisor():
            with_manifest(lambda data: data['timing'].__setitem__('divisor', 64))

        def one_pixel_model():
            frame = bytearray(video.frame_model(video.ORACLE, video.FRAMES))
            frame[0] ^= 1
            changed = hashlib.sha256(bytes(frame)).hexdigest()
            assert changed != reviewed['frame_sha256'], 'the pinned digest ignores a changed pixel'
            data = copy.deepcopy(reviewed)
            data['frame_sha256'] = changed
            path = work / 'fixture-pixel.json'
            path.write_bytes(json.dumps(data).encode())
            saved = video.FIXTURE
            video.FIXTURE = path
            try:
                video.fixture()
            finally:
                video.FIXTURE = saved

        def symlinked_manifest():
            link = work / 'guest/manifest-link.json'
            link.symlink_to(copied)
            try:
                video.admit(work, tools, link)
            finally:
                link.unlink()

        def duplicate_key():
            text = copied.read_text()
            copied.write_text(text.replace('"schema": 1', '"schema": 1, "schema": 1', 1) if '"schema": 1' in text
                              else text.replace('"schema":1', '"schema":1,"schema":1', 1))
            try:
                video.admit(work, tools, copied)
            finally:
                copied.write_bytes(json.dumps(original).encode())

        copied.write_bytes(json.dumps(original).encode())
        assert video.admit(work, tools, copied) == original
        controls += refuses('changed-image-byte', 'identity_mismatch: video artifact', changed_image_byte)
        controls += refuses('changed-trampoline-word', 'vector trampoline words',
                            lambda: video.check_image(with_image(0x600, 0x01), listing, reviewed))
        controls += refuses('wrong-vector-symbol', 'identity_mismatch: guest layout', wrong_vector_symbol)
        controls += refuses('changed-sr-literal-word', 'status register word',
                            lambda: video.check_image(with_image(reviewed['image']['sr_word'] - start, 0x01), listing, reviewed))
        controls += refuses('changed-source-digest', 'identity_mismatch: guest layout', changed_source_digest)
        controls += refuses('changed-pinned-distance', 'identity_mismatch: pinned path distances', changed_distance)
        controls += refuses('band-differs-from-literal-file', 'manifest timing fields differ', changed_band)
        controls += refuses('divisor-differs-from-literal-file', 'manifest timing fields differ', changed_divisor)
        controls += refuses('one-pixel-model-digest', 'frame digest', one_pixel_model)
        controls += refuses('symlinked-manifest', 'manifest path', symlinked_manifest)
        controls += refuses('duplicate-manifest-key', 'duplicate key', duplicate_key)
        controls += refuses('rights-authorized', 'profile/rights/runtime', rights_authorized)
        assert video.admit(work, tools, copied) == original, 'the copy must still admit after the controls'
    assert video.admit(root, tools, manifest) == original, 'the retained build changed during the controls'
    assert controls == EXPECTED_ADMISSION_CONTROLS, 'ran %d admission controls, expected %d' % (controls, EXPECTED_ADMISSION_CONTROLS)
    print('PASS: video_guest_admission controls=%d/%d rejected' % (controls, EXPECTED_ADMISSION_CONTROLS))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--group', choices=('admission',), required=True)
    parser.add_argument('--manifest', type=Path)
    parsed = parser.parse_args()
    admission(parsed.manifest if parsed.manifest is not None else ROOT / 'build-phase23/guest/manifest.json')
