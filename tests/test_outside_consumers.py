"""Installed and relocated SDK journeys for the outside program consumer."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')


def run(args, env):
    return subprocess.run([str(value) for value in args], check=True, capture_output=True,
                          text=True, timeout=60, env=env)


def expectation(entries, entry_id):
    matches = [entry['value'] for entry in entries if entry.get('id') == entry_id]
    assert len(matches) == 1, entry_id
    return matches[0]


def configure(root, source, build, selected, config, compiler, identity, env):
    shutil.copytree(root / 'tests/consumer', source)
    configs = list(selected.rglob('DreamblastConfig.cmake'))
    assert len(configs) == 1, (selected, configs)
    result = run([
        'cmake', '-S', source, '-B', build, '-DCMAKE_C_COMPILER=' + compiler,
        '-DCMAKE_BUILD_TYPE=' + config, '-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF',
        '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF', '-DCMAKE_FIND_USE_PACKAGE_ROOT_PATH=OFF',
        '-DCMAKE_PREFIX_PATH=' + str(selected), '-DDreamblast_DIR=' + str(configs[0].parent),
        '-DDreamblast_EXPECTED_PREFIX=' + str(selected), '-DDreamblast_EXPECTED_BUILD_ID=' + identity,
    ], env)
    return result


def find_consumer(build):
    candidates = list(build.rglob('outside-consumer.exe' if os.name == 'nt' else 'outside-consumer'))
    assert len(candidates) == 1, candidates
    return candidates[0]


def read_pinned_image(path, size, digest):
    if type(size) is not int or not 0 < size <= 65536:
        raise ValueError('image size is outside the consumer cap')
    descriptor = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    with os.fdopen(descriptor, 'rb') as stream:
        assert stat.S_ISREG(os.fstat(stream.fileno()).st_mode), 'image is not a regular file'
        payload = stream.read(size + 1)
    assert len(payload) == size and hashlib.sha256(payload).hexdigest() == digest, 'image-record-mismatch'
    return payload


def invoke(executable, image, image_size, greeting, retired, rate, mode, registers, check=True,
           image_bytes=None):
    arguments = [
        str(executable), str(image), str(image_size), greeting, str(retired), str(rate), mode,
        *registers,
    ]
    if image_bytes is None:
        result = subprocess.run(arguments, check=False, capture_output=True, text=True, timeout=45)
    elif os.name == 'nt':
        with tempfile.TemporaryDirectory(prefix='dreamblast-consumer-image-') as temporary:
            private_image = Path(temporary) / 'image.bin'
            private_image.write_bytes(image_bytes)
            arguments[1] = str(private_image)
            result = subprocess.run(arguments, check=False, capture_output=True, text=True, timeout=45)
    else:
        with tempfile.TemporaryFile() as image_file:
            image_file.write(image_bytes)
            image_file.flush()
            image_file.seek(0)
            descriptor = image_file.fileno()
            arguments[1] = '/dev/fd/%d' % descriptor
            result = subprocess.run(arguments, check=False, capture_output=True, text=True,
                                    timeout=45, pass_fds=(descriptor,))
    if check:
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        assert result.stdout.strip() == 'PASS: outside_program %d %d %d' % (retired, len(bytes.fromhex(greeting)), rate), result.stdout
    return result


def main():
    assert len(sys.argv) == 7, sys.argv
    root = Path(sys.argv[1]).resolve()
    build = Path(sys.argv[2]).resolve()
    config, compiler = sys.argv[3:5]
    outside = Path(sys.argv[5]).resolve()
    literals_path = Path(sys.argv[6]).resolve()
    literals = json.loads(literals_path.read_text(encoding='utf-8'))
    entries = literals['entries']
    greeting_hex = expectation(entries, 'm-greeting-bytes')
    retired = expectation(entries, 's-exit-retired')
    rate = expectation(entries, 'm-bit-rate-register')
    image_size = expectation(entries, 'm-text-size')
    image_digest = expectation(entries, 'm-text-sha256')
    final = expectation(entries, 's-final-registers')
    registers = [
        '0x%08x' % int(final[name], 0) if isinstance(final[name], str) else str(final[name])
        for name in ('R0', 'R1', 'R2', 'R4', 'R14', 'R15', 'T', 'PC', 'PR')
    ]
    image = outside / 'work' / 'text.bin'
    assert image.is_file(), 'missing-image: ' + str(image)
    payload = read_pinned_image(image, image_size, image_digest)
    assert len(bytes.fromhex(greeting_hex)) == expectation(entries, 'm-greeting-length')

    env = os.environ.copy()
    for key in list(env):
        if key.lower().startswith(('dreamblast_dir', 'dreamblast_root', 'cmake_prefix_path')):
            env.pop(key)
    configuration = ['--config', config] if config else []
    identity = (build / ('identity-' + config + '.txt')).read_text(encoding='utf-8').strip()
    assert identity.startswith('dreamblast-')
    with tempfile.TemporaryDirectory(prefix='dreamblast-outside-consumer-') as temporary:
        work = Path(temporary)
        prefix = work / 'sdk'
        run(['cmake', '--install', build, '--prefix', prefix, *configuration], env)
        assert (prefix / 'include/dreamblast/dreamblast.h').is_file()
        installed_build = work / 'installed-build'
        configure(root, work / 'installed-source', installed_build, prefix, config, compiler, identity, env)
        run(['cmake', '--build', installed_build, *configuration], env)
        installed_consumer = find_consumer(installed_build)
        # Replace the pathname after pinning. The consumer must receive the captured bytes, not
        # reopen whatever happens to be at the original path when it starts.
        decoy_image = work / 'replaced-image.bin'
        decoy_image.write_bytes(bytes(len(payload)))
        positive = invoke(installed_consumer, decoy_image, image_size, greeting_hex, retired, rate,
                          'positive', registers, image_bytes=payload)
        assert not positive.stderr, positive.stderr
        print('JOURNEY outside installed: 15 greeting bytes, split sweep, reset and two instances passed')

        relocated = work / 'relocated-sdk'
        hidden = work / 'hidden-original-sdk'
        shutil.copytree(prefix, relocated)
        prefix.rename(hidden)
        try:
            assert not prefix.exists()
            for metadata in relocated.rglob('*.cmake'):
                contents = metadata.read_text(encoding='utf-8')
                assert str(root) not in contents and str(build) not in contents and str(prefix) not in contents
            relocated_build = work / 'relocated-build'
            configure(root, work / 'relocated-source', relocated_build, relocated, config, compiler, identity, env)
            run(['cmake', '--build', relocated_build, *configuration], env)
            relocated_consumer = find_consumer(relocated_build)
            positive = invoke(relocated_consumer, image, image_size, greeting_hex, retired, rate,
                              'positive', registers, image_bytes=payload)
            assert not positive.stderr, positive.stderr
            print('JOURNEY outside relocated: 15 greeting bytes, split sweep, reset and two instances passed')

            wrong = bytearray.fromhex(greeting_hex)
            wrong[0] ^= 1
            controls = [
                ('consumer-wrong-byte', image, image_size, wrong.hex(), 'positive', 'mismatch:greeting'),
                ('consumer-missing-output', image, image_size, greeting_hex, 'no-drain', 'missing-output'),
                ('consumer-extra-byte', image, image_size, greeting_hex + '00', 'positive', 'mismatch:length'),
                ('consumer-image-size', image, image_size + 1, greeting_hex, 'positive', 'image-size'),
                ('consumer-image-path', work / 'missing-image.bin', image_size, greeting_hex, 'positive', 'image-path'),
            ]
            for label, selected_image, selected_size, selected_hex, mode, reason in controls:
                result = invoke(relocated_consumer, selected_image, selected_size, selected_hex,
                                retired, rate, mode, registers, check=False)
                lines = result.stdout.strip().splitlines()
                assert result.returncode != 0 and len(lines) == 1 and lines[0].startswith('FAIL: outside_program '), (
                    label, result.returncode, result.stdout, result.stderr)
                assert reason in lines[0], (label, reason, lines[0])
                print('CONTROL %s rejected' % label)
        finally:
            if not prefix.exists() and hidden.exists():
                hidden.rename(prefix)
        print('PASS: outside_program_consumers installed and relocated consumers received the greeting and every control failed for its own reason')


try:
    main()
except Exception as error:
    print('FAIL: outside_program_consumers %s' % (str(error) or type(error).__name__))
    raise
