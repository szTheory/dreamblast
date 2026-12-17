"""Installed and relocated SDK journeys for the ELF-vs-flat consumer.

The harness verifies the admitted guest.elf and guest.bin hashes from the
compiled manifest before any consumer run, builds the consumer installed and
relocated with the original prefix hidden, and asserts the two positive PASS
lines are byte-identical. It then generates both malformed inputs from the
admitted ELF in private temporary files and requires the documented refusal
reason with the machine unchanged. No ELF or flat binary is committed.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')

ELF_FILE_MAX = 1 << 20
FLAT_FILE_MAX = 131072
MANIFEST_MAX = 65536
POSITIVE = re.compile(r'PASS: elf_consumer flat=[0-9a-f]{16} elf=[0-9a-f]{16} equal=1')
MALFORMED = 'PASS: elf_consumer malformed %s state=unchanged'


def run(args, env):
    return subprocess.run([str(value) for value in args], check=True, capture_output=True,
                          text=True, timeout=60, env=env)


def open_regular(path, maximum):
    descriptor = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    with os.fdopen(descriptor, 'rb') as stream:
        assert stat.S_ISREG(os.fstat(stream.fileno()).st_mode), 'not a regular file: ' + str(path)
        payload = stream.read(maximum + 1)
    assert len(payload) <= maximum, 'input exceeds its bound: ' + str(path)
    return payload


def strict_json(path, maximum):
    def pairs(items):
        result = {}
        for key, value in items:
            assert key not in result, 'duplicate manifest key'
            result[key] = value
        return result
    return json.loads(open_regular(path, maximum).decode('utf-8'), object_pairs_hook=pairs)


def read_pinned(path, maximum, digest):
    payload = open_regular(path, maximum)
    assert hashlib.sha256(payload).hexdigest() == digest, 'artifact hash mismatch: ' + str(path)
    return payload


def configure(root, source, build, selected, config, compiler, identity, env):
    shutil.copytree(root / 'tests/consumer', source)
    configs = list(selected.rglob('DreamblastConfig.cmake'))
    assert len(configs) == 1, (selected, configs)
    return run([
        'cmake', '-S', source, '-B', build, '-DCMAKE_C_COMPILER=' + compiler,
        '-DCMAKE_BUILD_TYPE=' + config, '-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF',
        '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF', '-DCMAKE_FIND_USE_PACKAGE_ROOT_PATH=OFF',
        '-DCMAKE_PREFIX_PATH=' + str(selected), '-DDreamblast_DIR=' + str(configs[0].parent),
        '-DDreamblast_EXPECTED_PREFIX=' + str(selected), '-DDreamblast_EXPECTED_BUILD_ID=' + identity,
    ], env)


def find_consumer(build):
    candidates = list(build.rglob('elf-consumer.exe' if os.name == 'nt' else 'elf-consumer'))
    assert len(candidates) == 1, candidates
    return candidates[0]


def invoke(executable, elf_path, flat_path, mode):
    return subprocess.run([str(executable), str(elf_path), str(flat_path), mode],
                          check=False, capture_output=True, text=True, timeout=45)


def positive_line(executable, elf_path, flat_path):
    result = invoke(executable, elf_path, flat_path, 'positive')
    assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
    assert not result.stderr, result.stderr
    line = result.stdout.strip()
    assert POSITIVE.fullmatch(line), line
    return line


def main():
    assert len(sys.argv) == 6, sys.argv
    root = Path(sys.argv[1]).resolve()
    build = Path(sys.argv[2]).resolve()
    config, compiler = sys.argv[3:5]
    manifest = Path(sys.argv[5]).resolve()
    manifest_data = strict_json(manifest, MANIFEST_MAX)
    artifacts = manifest_data['artifacts']
    guest_elf = manifest.parent / 'guest.elf'
    guest_bin = manifest.parent / 'guest.bin'
    elf_bytes = read_pinned(guest_elf, ELF_FILE_MAX, artifacts['guest.elf'])
    read_pinned(guest_bin, FLAT_FILE_MAX, artifacts['guest.bin'])

    env = os.environ.copy()
    for key in list(env):
        if key.lower().startswith(('dreamblast_dir', 'dreamblast_root', 'cmake_prefix_path')):
            env.pop(key)
    configuration = ['--config', config] if config else []
    identity = (build / ('identity-' + config + '.txt')).read_text(encoding='utf-8').strip()
    assert identity.startswith('dreamblast-')
    with tempfile.TemporaryDirectory(prefix='dreamblast-elf-consumer-') as temporary:
        work = Path(temporary)
        prefix = work / 'sdk'
        run(['cmake', '--install', build, '--prefix', prefix, *configuration], env)
        assert (prefix / 'include/dreamblast/dreamblast.h').is_file()
        assert (prefix / 'include/dreamblast/dreamblast_elf.h').is_file()
        installed_build = work / 'installed-build'
        configure(root, work / 'installed-source', installed_build, prefix, config, compiler, identity, env)
        run(['cmake', '--build', installed_build, *configuration], env)
        installed_consumer = find_consumer(installed_build)
        installed_line = positive_line(installed_consumer, guest_elf, guest_bin)
        print('JOURNEY elf installed: flat and ELF machine states equal')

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
            relocated_line = positive_line(relocated_consumer, guest_elf, guest_bin)
            assert installed_line == relocated_line, (installed_line, relocated_line)
            print('JOURNEY elf relocated: flat and ELF machine states equal')

            controls = [
                ('elf-bad-magic', bytearray(elf_bytes), 0, 'bad-magic', 'bad_magic'),
                ('elf-phdr-table', bytearray(elf_bytes[:68]), None, 'bad-phdr-table', 'bad_phdr_table'),
            ]
            for label, payload, offset, mode, reason in controls:
                if offset is not None:
                    payload[offset] = 0
                with tempfile.NamedTemporaryFile(prefix='dreamblast-elf-', delete=False) as handle:
                    handle.write(bytes(payload))
                    mutated = Path(handle.name)
                try:
                    result = invoke(relocated_consumer, mutated, guest_bin, mode)
                    assert result.returncode == 0, (label, result.returncode, result.stdout, result.stderr)
                    assert result.stdout.strip() == MALFORMED % reason, (label, result.stdout)
                    print('CONTROL %s rejected: %s state=unchanged' % (label, reason))
                finally:
                    mutated.unlink()
        finally:
            if not prefix.exists() and hidden.exists():
                hidden.rename(prefix)
        print('PASS: elf_consumer_contract installed and relocated consumers equal the flat path and both malformed reasons leave the machine unchanged')


try:
    main()
except Exception as error:
    print('FAIL: elf_consumer_contract %s' % (str(error) or type(error).__name__))
    raise
