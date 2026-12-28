#!/usr/bin/env python3
"""Run the portable tier in a bounded, offline Ubuntu 24.04 x86-64 container."""
import argparse
import base64
import datetime
import fnmatch
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import runpy
import selectors
import shutil
import signal
import stat
import subprocess
import sys
import tempfile
import time
import uuid
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent.parent
LOCK = ROOT / 'tools/sh4-toolchain.json'
DOCKERFILE = ROOT / 'tools/ubuntu24-portable.Dockerfile'
BASE_REF = 'ubuntu:24.04'
IMAGE_LABEL = 'org.dreamblast.phase18.portable'
MAX_ARCHIVE_BYTES = 188743680
MAX_BUNDLE_BYTES = 64 * 1024 * 1024
MAX_DOCKER_OUTPUT = 8 * 1024 * 1024
MAX_CHECK_BYTES = 2 * 1024 * 1024
MAX_JUNIT_BYTES = 4 * 1024 * 1024
MAX_LOG_TAIL = 16384
CORE_LIMIT = 3500
GD_LIMIT = 1200
DISC_LIMIT = 900
BOOT_LIMIT = 2000
# The translated container is slower than the host: its test stage may use up to 600 s (the check's own cap is 900 s),
# and the outer bound stays above configure, build and inventory at 180 s each plus that test bound.
CONTAINER_TESTS_TIMEOUT_SECONDS = 600
CONTAINER_BOUND_SECONDS = 1500
PORTABLE_POLICY = ROOT / 'tests/required-suites.json'
REASON_CODES = {
    'docker_daemon_unavailable', 'base_image_unavailable', 'image_build_failed',
    'container_timeout', 'invalid_runtime_evidence', 'evidence_output_exceeded', 'preflight_blocked', 'source_bundle_failed',
}


class Refusal(ValueError):
    def __init__(self, message='', reason_code=None):
        super().__init__(message)
        self.reason_code = reason_code


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def sha256_file(path, maximum=None):
    path = Path(path)
    fd = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    digest = hashlib.sha256()
    count = 0
    with os.fdopen(fd, 'rb') as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise Refusal('non-regular file: ' + path.name)
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            count += len(block)
            if maximum is not None and count > maximum:
                raise Refusal('file byte bound exceeded: ' + path.name)
            digest.update(block)
    return digest.hexdigest()


def digest_file(path, algorithm, maximum=None):
    try:
        digest = hashlib.new(algorithm)
    except ValueError as error:
        raise Refusal('unsupported retained digest algorithm') from error
    path = Path(path)
    fd = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    count = 0
    with os.fdopen(fd, 'rb') as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise Refusal('non-regular file: ' + path.name)
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            count += len(block)
            if maximum is not None and count > maximum:
                raise Refusal('file byte bound exceeded: ' + path.name)
            digest.update(block)
    return digest.hexdigest()


def read_json(path, maximum=1024 * 1024):
    path = Path(path)
    fd = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    with os.fdopen(fd, 'rb') as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise Refusal('non-regular JSON: ' + path.name)
        payload = stream.read(maximum + 1)
    if len(payload) > maximum:
        raise Refusal('JSON byte bound exceeded: ' + path.name)
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise Refusal('duplicate JSON key: ' + key)
            result[key] = value
        return result
    try:
        return json.loads(payload.decode('utf-8'), object_pairs_hook=pairs,
                          parse_constant=lambda _: (_ for _ in ()).throw(Refusal('invalid JSON number')))
    except (UnicodeError, json.JSONDecodeError) as error:
        raise Refusal('invalid JSON: ' + path.name) from error


def write_bytes(path, payload):
    path = Path(path)
    if path.exists() or path.is_symlink():
        info = path.lstat()
        if not stat.S_ISREG(info.st_mode) or info.st_nlink != 1:
            raise Refusal('output must be a singly-linked regular file: ' + path.name)
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix='.p18-', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(payload)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
    finally:
        Path(temporary).unlink(missing_ok=True)


def write_json(path, value):
    write_bytes(path, (json.dumps(value, indent=2, sort_keys=True) + '\n').encode('utf-8'))


def safe_scratch(value):
    supplied = Path(value)
    candidate = supplied if supplied.is_absolute() else ROOT / supplied
    anchor = ROOT / 'build-p18'
    if anchor.is_symlink() or candidate.is_symlink():
        raise Refusal('scratch path contains a symlink')
    resolved = candidate.resolve(strict=False)
    try:
        resolved.relative_to(anchor.resolve(strict=False))
    except ValueError as error:
        raise Refusal('scratch must be inside ignored build-p18') from error
    resolved.mkdir(parents=True, exist_ok=True)
    if not resolved.is_dir():
        raise Refusal('scratch is not a directory')
    return resolved


def bounded_process(argv, timeout, stdin=None, limit=MAX_DOCKER_OUTPUT, env=None):
    """Capture one process group with a hard output/time bound."""
    started = time.monotonic()
    process = None
    output = bytearray()
    try:
        process = subprocess.Popen([str(part) for part in argv], stdin=stdin,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                   start_new_session=True, bufsize=0, env=env)
        os.set_blocking(process.stdout.fileno(), False)
        with selectors.DefaultSelector() as selector:
            selector.register(process.stdout, selectors.EVENT_READ)
            while selector.get_map():
                remaining = timeout - (time.monotonic() - started)
                if remaining <= 0:
                    raise TimeoutError('process time limit exceeded')
                events = selector.select(min(0.25, remaining))
                if not events and process.poll() is not None:
                    # Drain EOF after the process exits.
                    events = [(key, selectors.EVENT_READ) for key in selector.get_map().values()]
                for key, _ in events:
                    chunk = os.read(key.fd, 65536)
                    if not chunk:
                        selector.unregister(key.fileobj)
                        continue
                    output.extend(chunk)
                    if len(output) > limit:
                        raise Refusal('process output exceeded bounded capture')
            return process.wait(timeout=max(0.1, timeout - (time.monotonic() - started))), bytes(output), time.monotonic() - started
    except (OSError, TimeoutError, subprocess.TimeoutExpired, Refusal):
        if process is not None and process.poll() is None:
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                process.wait(timeout=1)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                process.wait()
        raise
    finally:
        if process is not None and process.stdout:
            process.stdout.close()


def command_text(argv, timeout=15, env=None, reason_code=None):
    try:
        code, output, elapsed = bounded_process(argv, timeout, limit=1024 * 1024, env=env)
    except (OSError, TimeoutError, subprocess.TimeoutExpired, Refusal) as error:
        raise Refusal(str(error) or type(error).__name__, reason_code) from error
    text = output.decode('utf-8', errors='replace').strip()
    if code != 0:
        raise Refusal(text[-1000:] or ('command failed with status ' + str(code)), reason_code)
    return text, elapsed


def _tracked_lines(pathspecs, label, keep=None):
    code, output, _ = bounded_process(['git', 'ls-files', '-z', '--'] + list(pathspecs), 20, limit=4 * 1024 * 1024)
    if code != 0:
        raise Refusal('cannot enumerate tracked ' + label + ' inputs')
    names = [os.fsdecode(name) for name in output.split(b'\0') if name]
    total = 0
    identities = []
    for name in names:
        if keep is not None and not keep(name):
            continue
        path = ROOT / name
        if path.is_symlink() or not path.is_file():
            raise Refusal('tracked ' + label + ' input is not a regular file: ' + name)
        data = path.read_bytes()
        total += data.count(b'\n') + int(bool(data) and not data.endswith(b'\n'))
        identities.append({'path': name, 'bytes': len(data), 'sha256': sha256_bytes(data)})
    return total, identities


def _is_gd_source(name):
    return fnmatch.fnmatchcase(name, 'src/db_gd*.c')


def _is_boot_source(name):
    return fnmatch.fnmatchcase(name, 'src/db_boot.c')


def tracked_core_lines():
    return _tracked_lines(('src', 'include'), 'Core',
                          lambda name: not _is_gd_source(name) and not _is_boot_source(name))


def tracked_gd_lines():
    return _tracked_lines(('src',), 'GD-ROM', _is_gd_source)


def tracked_boot_lines():
    return _tracked_lines(('src',), 'boot', _is_boot_source)


def tracked_disc_lines():
    return _tracked_lines(('disc',), 'disc')


def _tool_version(path):
    code, output, _ = bounded_process([path, '--version'], 8, limit=65536)
    if code != 0:
        raise Refusal('retained tool version command failed: ' + Path(path).name)
    return output.decode('utf-8', errors='replace').splitlines()[0].strip()


def retained_inputs(toolchain):
    lock = read_json(LOCK)
    if lock.get('schema') != 1 or lock.get('target') != 'sh-elf' or lock.get('scratch_root') != 'build-phase9':
        raise Refusal('pinned SH-4 toolchain lock does not match retained route')
    gcc_spec = lock.get('archives', {}).get('gcc', {})
    archive = toolchain / 'archives' / gcc_spec.get('filename', '')
    if not archive.is_file() or archive.is_symlink():
        raise Refusal('retained pinned GCC archive is missing or unsafe')
    archive_size = archive.stat().st_size
    if not 0 < archive_size <= min(MAX_ARCHIVE_BYTES, gcc_spec.get('max_archive_bytes', 0)):
        raise Refusal('retained pinned GCC archive size is outside the lock bound')
    archive_hash = digest_file(archive, 'sha512', MAX_ARCHIVE_BYTES)
    if gcc_spec.get('checksum_algorithm') != 'sha512' or archive_hash != gcc_spec.get('checksum'):
        raise Refusal('retained pinned GCC archive SHA-512 differs from the lock')
    lock_hash = sha256_file(LOCK)
    bootstrap = read_json(toolchain / 'bootstrap.json', 2 * 1024 * 1024)
    if bootstrap.get('status') != 'complete' or bootstrap.get('lock_sha256') != lock_hash:
        raise Refusal('retained toolchain bootstrap record is incomplete or uses another lock')
    tool_records = bootstrap.get('tools')
    if not isinstance(tool_records, dict):
        raise Refusal('retained toolchain tool inventory is missing')
    prefix_bin = toolchain / 'prefix' / 'bin'
    retained_tools = {}
    for short, filename in (('gcc', 'sh-elf-gcc'), ('as', 'sh-elf-as'), ('ld', 'sh-elf-ld'),
                            ('objcopy', 'sh-elf-objcopy'), ('objdump', 'sh-elf-objdump'),
                            ('nm', 'sh-elf-nm'), ('readelf', 'sh-elf-readelf')):
        path = prefix_bin / filename
        if path.is_symlink() or not path.is_file() or not os.access(path, os.X_OK):
            raise Refusal('retained SH-4 tool is missing or not executable: ' + filename)
        version = _tool_version(str(path))
        old = tool_records.get(short)
        if isinstance(old, dict) and old.get('version') != version:
            raise Refusal('retained SH-4 tool version differs from bootstrap record: ' + filename)
        retained_tools[short] = {'version': version, 'sha256': sha256_file(path, 32 * 1024 * 1024)}
    marker = read_json(toolchain / '.dreamblast-bootstrap-root.json', 65536)
    if marker.get('schema') != 1:
        raise Refusal('retained toolchain owner marker is malformed')
    return {
        'lock_sha256': lock_hash,
        'gcc_archive': {'name': gcc_spec['filename'], 'bytes': archive_size, 'sha512': archive_hash},
        'toolchain_tools': retained_tools,
    }


def _retained_reviewed_inputs():
    paths = [
        'tests/fixtures/sh4/vector_manifest.json', 'tests/fixtures/sh4/vector_ledger.json',
        'tests/fixtures/sh4/outside_program.json', 'tests/fixtures/sh4/outside_program_literals.json',
        'build-outside-program/serial.s',
        'build-phase9/guest/manifest.json', 'build-phase9/guest/guest.bin',
        'build-phase10/guest/manifest.json', 'build-phase10/interactive-positive.json',
        'build-phase14/guest/manifest.json', 'build-phase14/qualification.json',
        'build-phase14/paced-positive.json', 'build-phase14/.paced-owner.json',
    ]
    result = []
    for relative in paths:
        path = ROOT / relative
        if path.is_symlink() or not path.is_file():
            raise Refusal('reviewed phase prerequisite is missing or unsafe: ' + relative)
        result.append({'path': relative, 'bytes': path.stat().st_size, 'sha256': sha256_file(path)})
    vector_manifest = read_json(ROOT / 'tests/fixtures/sh4/vector_manifest.json', 1024 * 1024)
    if len(vector_manifest.get('files', [])) != 167:
        raise Refusal('retained vector inventory does not contain the reviewed 167 entries')
    corpus = ROOT / 'build-vectors/sh4'
    if corpus.is_symlink() or not corpus.is_dir():
        raise Refusal('retained vector corpus directory is missing or unsafe')
    vector_count = sum(1 for path in corpus.iterdir() if path.is_file() and not path.is_symlink())
    if vector_count < 167:
        raise Refusal('retained vector corpus has fewer files than the reviewed inventory')
    return {'files': result, 'vector_entries': len(vector_manifest['files']), 'retained_vector_files': vector_count}


def preflight(ref, toolchain):
    if not re.fullmatch(r'[0-9a-f]{40}', ref):
        raise Refusal('phase entry ref must be a full lowercase commit ID')
    code, output, _ = bounded_process(['git', 'rev-parse', '--verify', ref + '^{commit}'], 15, limit=1024)
    if code != 0 or output.decode('ascii', errors='replace').strip() != ref:
        raise Refusal('phase entry ref is not available as the selected commit')
    started = time.monotonic()
    lines, source = tracked_core_lines()
    core_seconds = time.monotonic() - started
    if lines > CORE_LIMIT:
        raise Refusal('Core line hard stop exceeded: %d > %d' % (lines, CORE_LIMIT))
    for label, counter, limit in (('GD-ROM', tracked_gd_lines, GD_LIMIT), ('disc', tracked_disc_lines, DISC_LIMIT)):
        extra = counter()[0]
        if extra > limit:
            raise Refusal('%s line stop exceeded: %d > %d' % (label, extra, limit))
    started = time.monotonic()
    retained = retained_inputs(toolchain)
    retained_seconds = time.monotonic() - started
    started = time.monotonic()
    reviewed = _retained_reviewed_inputs()
    reviewed_seconds = time.monotonic() - started
    return {
        'schema': 1, 'phase_entry_ref': ref, 'created_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'core_lines': lines, 'core_line_limit': CORE_LIMIT, 'core_source_count': len(source),
        'core_inputs': source,
        'core_inputs_sha256': sha256_bytes(json.dumps(source, sort_keys=True, separators=(',', ':')).encode()),
        'retained_toolchain': retained, 'reviewed_inputs': reviewed,
        'durations_seconds': {'core_inventory': round(core_seconds, 3),
                              'toolchain_and_archive': round(retained_seconds, 3),
                              'reviewed_input_inventory': round(reviewed_seconds, 3)},
    }


def _preflight_markdown(data, result=None):
    diagnostic = 'pending' if result is None else str(result)
    diagnostic = diagnostic.replace(str(Path.home()), '<user-home>')
    diagnostic = re.sub(r'/(?:Users|home)/[^/\s|]+', '<user-home>', diagnostic)
    diagnostic = diagnostic.replace('|', '\\|').replace('\n', ' ')
    rows = [
        '# Phase 18 preflight', '',
        'This local record binds the first Linux attempt to the phase-entry source and retained inputs.', '',
        '| Input | Observation |', '|---|---|',
        '| Phase entry commit | `%s` |' % data.get('phase_entry_ref', 'unavailable'),
        '| Tracked `src/` + `include/` lines | %d / %d |' % (data.get('core_lines', 0), data.get('core_line_limit', CORE_LIMIT)),
        '| Tracked Core files | %d; manifest SHA-256 `%s` |' % (
            data.get('core_source_count', 0), data.get('core_inputs_sha256', 'not available')),
        '| GCC archive | `%s`, %d bytes, SHA-512 `%s` |' % (
            data.get('retained_toolchain', {}).get('gcc_archive', {}).get('name', 'unverified'),
            data.get('retained_toolchain', {}).get('gcc_archive', {}).get('bytes', 0),
            data.get('retained_toolchain', {}).get('gcc_archive', {}).get('sha512', 'unverified')),
        '| Retained SH-4 tools | %d version and binary identities recorded |' % len(data.get('retained_toolchain', {}).get('toolchain_tools', {})),
        '| Reviewed prerequisites | %d file identities; %d vector entries and %d retained vector files |' % (
            len(data.get('reviewed_inputs', {}).get('files', [])), data.get('reviewed_inputs', {}).get('vector_entries', 0),
            data.get('reviewed_inputs', {}).get('retained_vector_files', 0)),
        '| Cheap preflight elapsed | %s |' % json.dumps(data.get('durations_seconds', {}), sort_keys=True),
        '| Linux attempt | %s |' % diagnostic,
    ]
    rows.extend(['', '## Core inputs', '', '| Relative path | Bytes | SHA-256 |', '|---|---:|---|'])
    rows.extend('| `%s` | %d | `%s` |' % (item['path'], item['bytes'], item['sha256']) for item in data.get('core_inputs', []))
    rows.extend(['', '## Retained SH-4 tools', '', '| Tool | Version | SHA-256 |', '|---|---|---|'])
    rows.extend('| `%s` | %s | `%s` |' % (name, item['version'], item['sha256'])
                 for name, item in sorted(data.get('retained_toolchain', {}).get('toolchain_tools', {}).items()))
    rows.extend(['', '## Reviewed prerequisites', '', '| Relative path | Bytes | SHA-256 |', '|---|---:|---|'])
    rows.extend('| `%s` | %d | `%s` |' % (item['path'], item['bytes'], item['sha256'])
                 for item in data.get('reviewed_inputs', {}).get('files', []))
    rows.extend(['', 'Only relative repository paths and content identities are recorded; host-specific absolute paths are omitted.'])
    return '\n'.join(rows) + '\n'


def _image_inspect(reference, reason_code='image_build_failed'):
    text, _ = command_text(['docker', 'image', 'inspect', reference], timeout=20, reason_code=reason_code)
    try:
        value = json.loads(text)
        if not isinstance(value, list) or len(value) != 1 or not isinstance(value[0], dict):
            raise ValueError('shape')
        return value[0]
    except (ValueError, json.JSONDecodeError) as error:
        raise Refusal('Docker image inspect returned malformed data', reason_code) from error


def buildx_environment(scratch):
    config = Path(scratch) / 'buildx-config'
    config.mkdir(mode=0o700, parents=True, exist_ok=True)
    os.chmod(config, 0o700)
    environment = os.environ.copy()
    environment['BUILDX_CONFIG'] = str(config)
    return environment


def _digest_from_repos(repos):
    if not isinstance(repos, list):
        return None
    candidates = sorted(value for value in repos if isinstance(value, str) and
                        re.fullmatch(r'ubuntu@sha256:[0-9a-f]{64}', value))
    return candidates[0] if candidates else None


def _prepare_image(scratch, rebuild=False):
    """The recorded task image, or (only with rebuild) a rebuilt one.

    Without rebuild no pull or build command is ever issued. A rebuild after a cache miss keeps the recorded base
    digest: it pulls that digest, refuses any other content, and never overwrites the approved base identity."""
    identity_path = scratch / 'image.json'
    pinned = None
    if identity_path.exists():
        identity = read_json(identity_path, 65536)
        image_id = identity.get('image_id')
        if not isinstance(image_id, str) or not re.fullmatch(r'sha256:[0-9a-f]{64}', image_id):
            raise Refusal('task-owned image record lacks a valid content ID')
        try:
            info = _image_inspect(image_id)
        except Refusal as error:
            if 'no such image' not in str(error).lower():
                raise
            # The recorded image is gone: a cache miss, not an identity mismatch.
            if not rebuild:
                raise Refusal('recorded image is gone and a rebuild needs the network (rebuild is opt-in: --rebuild)',
                              'image_build_failed') from error
            info = None
        if info is not None:
            return _verify_recorded_image(identity, image_id, info)
        pinned = _pinned_base(identity)
    elif not rebuild:
        raise Refusal('no recorded task image and a first build needs the network (rebuild is opt-in: --rebuild)',
                      'image_build_failed')
    return _build_image(scratch, identity_path, pinned)


def _pinned_base(identity):
    """The approved base identity a rebuild must reproduce; refuses a record that does not carry one."""
    digest, base_id = identity.get('base_digest'), identity.get('base_id')
    if (identity.get('base_ref') != BASE_REF or not isinstance(digest, str)
            or not re.fullmatch(r'ubuntu@sha256:[0-9a-f]{64}', digest)
            or not isinstance(base_id, str) or not re.fullmatch(r'sha256:[0-9a-f]{64}', base_id)):
        raise Refusal('recorded image lacks the approved Ubuntu base identity to rebuild from', 'base_image_unavailable')
    return digest, base_id


def _verify_recorded_image(identity, image_id, info):
    if info.get('Id') != image_id or info.get('Os') != 'linux' or info.get('Architecture') != 'amd64':
        raise Refusal('task-owned image identity no longer matches its inspected content')
    if identity.get('base_ref') != BASE_REF or not re.fullmatch(r'ubuntu@sha256:[0-9a-f]{64}', identity.get('base_digest', '')):
        raise Refusal('task-owned image record lacks the approved Ubuntu base digest')
    if (not re.fullmatch(r'sha256:[0-9a-f]{64}', str(identity.get('base_id'))) or
            identity.get('platform') != 'linux/amd64' or
            identity.get('dockerfile_sha256') != sha256_file(DOCKERFILE)):
        raise Refusal('task-owned image record does not match the approved recipe identity')
    labels = (info.get('Config') or {}).get('Labels') or {}
    if (labels.get(IMAGE_LABEL) != 'ubuntu-24.04' or
            labels.get('org.dreamblast.phase18.base-digest') != identity.get('base_digest') or
            labels.get('org.dreamblast.phase18.base-image-id') != identity.get('base_id')):
        raise Refusal('task-owned image labels do not match the recorded Ubuntu base identity')
    return identity


def _build_image(scratch, identity_path, pinned=None):
    if pinned is None:
        # No approved identity exists yet: resolve and record the official multi-architecture tag for the target.
        command_text(['docker', 'pull', '--platform', 'linux/amd64', BASE_REF], timeout=300,
                     reason_code='base_image_unavailable')
        base = _image_inspect(BASE_REF, 'base_image_unavailable')
        base_digest = _digest_from_repos(base.get('RepoDigests'))
        base_id = base.get('Id')
    else:
        # A rebuild never re-resolves the mutable tag: it pulls the recorded digest and must find the same content.
        base_digest, base_id = pinned
        command_text(['docker', 'pull', '--platform', 'linux/amd64', base_digest], timeout=300,
                     reason_code='base_image_unavailable')
        base = _image_inspect(base_digest, 'base_image_unavailable')
        repos = base.get('RepoDigests')
        if not isinstance(repos, list) or base_digest not in repos or base.get('Id') != base_id:
            raise Refusal('pulled base content differs from the recorded approved digest; refusing to rebuild',
                          'base_image_unavailable')
        # The recipe starts from the tag, so the local tag must be that same content as well.
        tagged = _image_inspect(BASE_REF, 'base_image_unavailable')
        if tagged.get('Id') != base_id:
            raise Refusal('local ' + BASE_REF + ' is not the recorded approved base content; refusing to rebuild',
                          'base_image_unavailable')
    if (not base_digest or not isinstance(base_id, str) or
            not re.fullmatch(r'sha256:[0-9a-f]{64}', base_id) or
            base.get('Os') != 'linux' or base.get('Architecture') != 'amd64'):
        raise Refusal('official Ubuntu base identity or x86-64 variant is unavailable', 'base_image_unavailable')

    build_context = Path(tempfile.mkdtemp(prefix='image-context-', dir=scratch))
    build_environment = buildx_environment(scratch)
    try:
        shutil.copyfile(DOCKERFILE, build_context / 'Dockerfile')
        tag = 'dreamblast-phase18-portable:' + uuid.uuid4().hex
        command_text(['docker', 'build', '--platform', 'linux/amd64', '--pull=false', '--no-cache',
                      '--label', IMAGE_LABEL + '=ubuntu-24.04',
                      '--label', 'org.dreamblast.phase18.base-digest=' + base_digest,
                      '--label', 'org.dreamblast.phase18.base-image-id=' + base_id,
                      '--tag', tag,
                      '--file', str(build_context / 'Dockerfile'), str(build_context)], timeout=900,
                     env=build_environment, reason_code='image_build_failed')
        info = _image_inspect(tag)
        image_id = info.get('Id')
        if (not isinstance(image_id, str) or not re.fullmatch(r'sha256:[0-9a-f]{64}', image_id) or
                info.get('Os') != 'linux' or info.get('Architecture') != 'amd64'):
            raise Refusal('built image content ID or architecture is invalid')
        identity = {'schema': 1, 'image_id': image_id, 'image_tag': tag, 'base_ref': BASE_REF,
                    'base_digest': base_digest, 'base_id': base_id, 'platform': 'linux/amd64',
                    'dockerfile_sha256': sha256_file(DOCKERFILE), 'resolved_utc': datetime.datetime.now(datetime.timezone.utc).isoformat()}
        write_json(identity_path, identity)
        return identity
    finally:
        shutil.rmtree(build_context, ignore_errors=True)
        shutil.rmtree(build_environment['BUILDX_CONFIG'], ignore_errors=True)


def docker_run_argv(image_id, container_name, ref):
    return [
        'docker', 'run', '--rm', '-i', '--pull=never', '--platform', 'linux/amd64',
        '--network', 'none',
        '--user', '65532:65532', '--security-opt', 'no-new-privileges:true', '--cap-drop', 'ALL',
        '--pids-limit', '256', '--memory', '4g', '--cpus', '2', '--stop-timeout', '2',
        '--name', container_name, image_id, 'sh', '-c', _CONTAINER_SCRIPT, 'dreamblast-linux', ref,
    ]


_CONTAINER_SCRIPT = r'''set -eu
ref="$1"
cat > /tmp/source.bundle
git -c protocol.file.allow=always clone --quiet --no-checkout /tmp/source.bundle /tmp/source
git -C /tmp/source checkout --quiet --detach "$ref"
cd /tmp/source
actual=$(git rev-parse HEAD)
if [ "$actual" != "$ref" ]; then echo "source commit differs: $actual" >&2; exit 41; fi
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null
export DREAMBLAST_BUILD_DIR=/tmp/source/build-p18-linux
export DREAMBLAST_CONFIG=Release
export DREAMBLAST_TESTS_TIMEOUT_SECONDS=600
set +e
sh scripts/check.sh -DDREAMBLAST_TIER=portable > /tmp/check.stdout 2> /tmp/check.stderr
check_status=$?
set -e
python3 -c 'import base64,json,pathlib,platform,subprocess,sys
root=pathlib.Path("/tmp/source/build-p18-linux/evidence")
def read(name,limit):
 p=root/name
 if not p.is_file() or p.stat().st_size>limit: return None
 return base64.b64encode(p.read_bytes()).decode("ascii")
def version(args):
 try: return subprocess.run(args,capture_output=True,text=True,timeout=5).stdout.splitlines()[0]
 except Exception as e: return "unavailable: "+type(e).__name__
payload={"schema":1,"ref":subprocess.run(["git","rev-parse","HEAD"],capture_output=True,text=True,check=True).stdout.strip(),"platform":"linux/amd64","uname_machine":platform.machine(),"tools":{"gcc":version(["gcc","--version"]),"cmake":version(["cmake","--version"]),"python":version(["python3","--version"])},"exit_status":int(sys.argv[1]),"check_json_b64":read("check.json",2097152),"junit_b64":read("ctest.xml",4194304),"stdout_tail":pathlib.Path("/tmp/check.stdout").read_bytes()[-16384:].decode("utf-8","replace") if pathlib.Path("/tmp/check.stdout").exists() else "","stderr_tail":pathlib.Path("/tmp/check.stderr").read_bytes()[-16384:].decode("utf-8","replace") if pathlib.Path("/tmp/check.stderr").exists() else ""}
print("P18PORTABLE:"+base64.b64encode(json.dumps(payload,separators=(",",":")).encode()).decode())' "$check_status"
exit "$check_status"
'''


def _git_bundle(ref, path):
    root = Path(tempfile.mkdtemp(prefix='bundle-repo-', dir=path.parent))
    bare = root / 'selected.git'
    templates = root / 'templates'
    templates.mkdir()
    environment = os.environ.copy()
    environment['GIT_CONFIG_NOSYSTEM'] = '1'
    environment['GIT_CONFIG_GLOBAL'] = os.devnull
    for name in ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_COMMON_DIR', 'GIT_INDEX_FILE',
                 'GIT_OBJECT_DIRECTORY', 'GIT_ALTERNATE_OBJECT_DIRECTORIES'):
        environment.pop(name, None)
    try:
        code, output, _ = bounded_process(['git', 'init', '--bare', '--quiet', '--template', str(templates), str(bare)],
                                          20, limit=1024 * 1024, env=environment)
        if code != 0:
            raise Refusal('could not create isolated scratch repository for source bundle')
        code, object_output, _ = bounded_process(['git', '-C', str(ROOT), 'rev-parse', '--git-path', 'objects'], 15, limit=1024,
                                                 env=environment)
        if code != 0:
            raise Refusal('could not locate read-only source object store')
        object_directory = Path(object_output.decode('utf-8').strip())
        if not object_directory.is_absolute():
            object_directory = ROOT / object_directory
        object_directory = object_directory.resolve(strict=True)
        alternates = bare / 'objects/info/alternates'
        alternates.parent.mkdir(parents=True, exist_ok=True)
        alternates.write_text(str(object_directory) + '\n', encoding='utf-8')
        def git_bare(*arguments, timeout=30):
            return bounded_process(['git', '--git-dir', str(bare), *arguments], timeout,
                                   limit=1024 * 1024, env=environment)
        code, _, _ = git_bare('cat-file', '-e', ref + '^{commit}')
        if code != 0:
            raise Refusal('selected source commit is not available in the current repository object store')
        code, update_output, _ = git_bare('update-ref', 'refs/heads/p18-selected', ref)
        if code != 0:
            raise Refusal('could not stage selected commit in isolated source-bundle ref')
        code, head_output, _ = git_bare('symbolic-ref', 'HEAD', 'refs/heads/p18-selected')
        if code != 0:
            raise Refusal('could not set selected commit as isolated bundle HEAD')
        code, bundle_output, _ = git_bare('bundle', 'create', str(path), 'refs/heads/p18-selected', timeout=90)
        if code != 0 or not path.is_file():
            raise Refusal('could not create Git bundle from the isolated selected-commit ref: ' +
                          bundle_output.decode('utf-8', 'replace')[-500:])
        size = path.stat().st_size
        if size <= 0 or size > MAX_BUNDLE_BYTES:
            raise Refusal('selected source Git bundle exceeds its 64 MiB bound')
        code, verify_output, _ = git_bare('bundle', 'verify', str(path), timeout=30)
        if code != 0:
            raise Refusal('selected source Git bundle failed verification: ' + verify_output.decode('utf-8', 'replace')[-500:])
        code, heads_output, _ = git_bare('bundle', 'list-heads', str(path), timeout=15)
        expected_head = ref + ' refs/heads/p18-selected'
        if code != 0 or expected_head not in heads_output.decode('utf-8', 'replace').splitlines():
            raise Refusal('Git bundle head does not identify the selected source commit')
        return {'bytes': size, 'sha256': sha256_file(path, MAX_BUNDLE_BYTES), 'head': ref}
    finally:
        shutil.rmtree(root, ignore_errors=True)


def _parse_runtime_output(payload):
    lines = payload.decode('utf-8', errors='replace').splitlines()
    records = [line[len('P18PORTABLE:'):] for line in lines if line.startswith('P18PORTABLE:')]
    if len(records) != 1:
        tail = '\n'.join(lines)[-MAX_LOG_TAIL:]
        raise Refusal('container did not return exactly one bounded evidence envelope; output tail: ' + tail)
    try:
        decoded = base64.b64decode(records[0], validate=True)
        if len(decoded) > 6 * 1024 * 1024:
            raise Refusal('container evidence envelope exceeds bound')
        value = json.loads(decoded.decode('utf-8'))
    except (ValueError, UnicodeError, json.JSONDecodeError) as error:
        raise Refusal('container evidence envelope is malformed') from error
    if not isinstance(value, dict) or value.get('schema') != 1:
        raise Refusal('container evidence envelope schema is invalid')
    return value, '\n'.join(line for line in lines if not line.startswith('P18PORTABLE:'))[-MAX_LOG_TAIL:]


def _portable_names():
    policy = read_json(PORTABLE_POLICY, 1024 * 1024)
    names = policy.get('portable')
    if not isinstance(names, list) or not names or any(not isinstance(item, str) for item in names) or len(set(names)) != len(names):
        raise Refusal('portable suite policy inventory is malformed')
    return names


def _missing_evidence_reason(record_path, outputs):
    """The named reason when the container returned no complete evidence pair.

    A check report without its JUnit file means the test stage did not finish: a stage timeout is named as such,
    with the stage that failed, instead of the generic invalid evidence code."""
    generic = ('invalid_runtime_evidence', 'container exited without both bounded check.json and JUnit evidence')
    if 'check' not in outputs:
        return generic
    try:
        check = read_json(record_path.with_suffix('.check.json'), MAX_CHECK_BYTES)
    except (Refusal, OSError, ValueError):
        return generic
    stage = check.get('failure_stage') if isinstance(check, dict) else None
    error = check.get('error') if isinstance(check, dict) else None
    if not isinstance(stage, str) or not re.fullmatch(r'[a-z_-]{1,40}', stage):
        return generic
    bound = check.get('tests_timeout_seconds')
    detail = 'the container check stopped at stage ' + stage
    if isinstance(error, str) and 'TimeoutExpired' in error:
        if type(bound) is int:
            detail += ' after its %d s bound' % bound
        return 'container_timeout', detail + ' (stage timeout); no JUnit evidence was produced'
    return 'invalid_runtime_evidence', detail + '; no JUnit evidence was produced'


def _record_result_files(record_path, runtime, returncode):
    outputs = {}
    for label, encoded, suffix, maximum in (
        ('check', runtime.get('check_json_b64'), '.check.json', MAX_CHECK_BYTES),
        ('junit', runtime.get('junit_b64'), '.junit.xml', MAX_JUNIT_BYTES),
    ):
        if encoded is None:
            continue
        try:
            payload = base64.b64decode(encoded, validate=True)
        except (ValueError, TypeError) as error:
            raise Refusal('container returned malformed ' + label + ' bytes') from error
        if len(payload) > maximum:
            raise Refusal(label + ' evidence exceeds bounded size')
        path = record_path.with_suffix(suffix)
        write_bytes(path, payload)
        outputs[label] = {'file': path.name, 'sha256': sha256_bytes(payload), 'bytes': len(payload)}
    return outputs


_VERIFICATION = []


def _verification():
    """The shared evidence validators, loaded the way the check driver loads them."""
    if not _VERIFICATION:
        _VERIFICATION.append(runpy.run_path(str(Path(__file__).resolve().parent / 'verification.py')))
    return _VERIFICATION[0]


def _junit_summary(path, strict=True):
    """Counters for the report; strict also applies the shared validator to the portable inventory."""
    if strict:
        try:
            _verification()['validate_junit'](path, _portable_names())
        except (ValueError, TypeError, ET.ParseError, OSError) as error:
            raise Refusal('portable JUnit evidence is invalid: ' + str(error)) from error
    try:
        root = ET.parse(path).getroot()
    except (ET.ParseError, OSError) as error:
        raise Refusal('portable JUnit evidence is malformed') from error
    cases = root.findall('.//testcase')
    skipped = sum(case.find('skipped') is not None for case in cases)
    failures = sum(case.find('failure') is not None for case in cases)
    errors = sum(case.find('error') is not None for case in cases)
    return {'tests': len(cases), 'skipped': skipped, 'failures': failures, 'errors': errors}


def _check_identity(check, successful):
    if not isinstance(check, dict) or check.get('tier') != 'portable':
        raise Refusal('portable check evidence lacks the portable tier identity')
    if check.get('outcome') not in ('passed', 'failed'):
        raise Refusal('portable check evidence has no final outcome')
    executed = check.get('executed')
    if executed is not None:
        expected = _portable_names()
        if not isinstance(executed, list) or len(executed) != len(expected) or set(executed) != set(expected):
            raise Refusal('portable check evidence executed suites differ from the required portable inventory')
    elif successful:
        raise Refusal('portable check evidence has no executed suites')
    for key in ('compiled_guest', 'interactive_guest', 'paced_guest', 'float_guest'):
        if key in check:
            raise Refusal('portable check evidence contains full-tier claims')
    if 'tests_timeout_seconds' in check:
        # The raised bound limits wall time only; an arbitrary recorded bound is not evidence of a bounded run.
        try:
            _verification()['validate_tests_timeout'](check['tests_timeout_seconds'])
        except ValueError as error:
            raise Refusal('portable check evidence ' + str(error)) from error


def validate_record(record, ref, directory):
    if not isinstance(record, dict) or record.get('schema') != 1:
        raise Refusal('result record schema is invalid')
    if record.get('ref') != ref:
        raise Refusal('source commit differs from requested ref')
    if record.get('status') == 'unavailable':
        if record.get('reason_code') not in REASON_CODES or not isinstance(record.get('reason'), str) or not record['reason'].strip():
            raise Refusal('unavailable result lacks a named reason')
        return {'status': 'unavailable', 'reason_code': record['reason_code']}
    if record.get('status') != 'executed':
        raise Refusal('result status must be executed or unavailable')
    if record.get('platform') != 'linux/amd64' or record.get('uname_machine') not in ('x86_64', 'amd64'):
        raise Refusal('result target must be linux/amd64 with an x86-64 uname')
    if record.get('host_machine') not in ('arm64', 'aarch64'):
        raise Refusal('result host architecture must record the approved arm64 host')
    image = record.get('image')
    if not isinstance(image, dict) or not re.fullmatch(r'sha256:[0-9a-f]{64}', str(image.get('id', ''))):
        raise Refusal('image content ID is missing or malformed')
    if image.get('base_ref') != BASE_REF or not re.fullmatch(r'sha256:[0-9a-f]{64}', str(image.get('base_id', ''))):
        raise Refusal('Ubuntu base image identity is missing')
    if not re.fullmatch(r'ubuntu@sha256:[0-9a-f]{64}', str(image.get('base_digest', ''))):
        raise Refusal('Ubuntu base digest is missing')
    tools = record.get('tools')
    if not isinstance(tools, dict) or any(not isinstance(tools.get(name), str) or not tools[name].strip() or tools[name].startswith('unavailable:')
                                          for name in ('gcc', 'cmake', 'python')):
        raise Refusal('exact GCC, CMake and Python tool identity is missing')
    if type(record.get('elapsed_seconds')) not in (int, float) or record['elapsed_seconds'] < 0:
        raise Refusal('elapsed time is invalid')
    if type(record.get('bundle_bytes')) is not int or not 0 < record['bundle_bytes'] <= MAX_BUNDLE_BYTES or not re.fullmatch(r'[0-9a-f]{64}', str(record.get('bundle_sha256', ''))):
        raise Refusal('source bundle identity is missing or outside its bound')
    if type(record.get('exit_status')) is not int:
        raise Refusal('container exit status is missing')
    if not re.fullmatch(r'[0-9a-f]{64}', str(record.get('check_sha256', ''))) or not re.fullmatch(r'[0-9a-f]{64}', str(record.get('junit_sha256', ''))):
        raise Refusal('portable report hashes are missing')
    directory = Path(directory)
    check_file = record.get('check_file')
    junit_file = record.get('junit_file')
    if not isinstance(check_file, str) or Path(check_file).name != check_file or not check_file.endswith('.check.json'):
        raise Refusal('portable check report filename is unsafe')
    if not isinstance(junit_file, str) or Path(junit_file).name != junit_file or not junit_file.endswith('.junit.xml'):
        raise Refusal('portable JUnit filename is unsafe')
    check_path, junit_path = directory / check_file, directory / junit_file
    if sha256_file(check_path, MAX_CHECK_BYTES) != record['check_sha256']:
        raise Refusal('portable check report digest differs')
    if sha256_file(junit_path, MAX_JUNIT_BYTES) != record['junit_sha256']:
        raise Refusal('portable JUnit digest differs')
    check = read_json(check_path, MAX_CHECK_BYTES)
    successful = record['exit_status'] == 0
    _check_identity(check, successful)
    if successful and check.get('outcome') != 'passed':
        raise Refusal('zero exit status does not match passed check evidence')
    if not successful and check.get('outcome') != 'failed':
        raise Refusal('nonzero exit status does not match failed check evidence')
    summary = _junit_summary(junit_path, strict=successful)
    if successful and summary['tests'] == 0:
        raise Refusal('portable JUnit evidence contains no tests')
    if successful and (summary['skipped'] or summary['failures'] or summary['errors']):
        raise Refusal('portable JUnit contains skipped tests, failures or errors')
    if successful and summary['tests'] != len(check['executed']):
        raise Refusal('portable JUnit testcase count differs from the executed suite inventory')
    return {'status': 'executed', 'check_outcome': check['outcome'], 'junit': summary}


def check_record(path, ref):
    record_path = Path(path)
    if not record_path.is_absolute():
        record_path = ROOT / record_path
    record = read_json(record_path, 1024 * 1024)
    result = validate_record(record, ref, record_path.parent)
    return record, result


def _write_preflight(path, data, result=None):
    # The note lives in the task scratch, beside the record, never in a tracked path.
    write_bytes(path, _preflight_markdown(data, result).encode('utf-8'))


def exit_status(record):
    """Zero only for an executed record whose container check exited zero."""
    if record.get('status') == 'executed' and record.get('exit_status') == 0:
        return 0
    return 1


def run(ref, scratch_value, record_value, rebuild=False):
    record = _run(ref, scratch_value, record_value, rebuild)
    return record, exit_status(record)


def _run(ref, scratch_value, record_value, rebuild=False):
    started = time.monotonic()
    scratch = safe_scratch(scratch_value)
    record_path = Path(record_value)
    if not record_path.is_absolute():
        record_path = ROOT / record_path
    record_path = record_path.resolve(strict=False)
    try:
        record_path.relative_to(scratch)
    except ValueError as error:
        raise Refusal('record file must be inside its task-owned scratch') from error
    if record_path.exists() or record_path.is_symlink():
        raise Refusal('refusing to overwrite prior Linux evidence: ' + record_path.name)
    note_path = scratch / 'preflight.md'
    preflight_exists = note_path.exists() or note_path.is_symlink()
    if preflight_exists and record_path.name == 'first.json':
        raise Refusal('the first Linux attempt has already been recorded in this scratch preflight note')

    try:
        input_record = preflight(ref, ROOT / 'build-phase9')
    except (Refusal, OSError, subprocess.TimeoutExpired) as error:
        unavailable = {'schema': 1, 'status': 'unavailable', 'ref': ref,
                       'reason_code': 'preflight_blocked', 'reason': str(error)[:1000],
                       'elapsed_seconds': round(time.monotonic() - started, 3)}
        write_json(record_path, unavailable)
        if not preflight_exists:
            _write_preflight(note_path, {'phase_entry_ref': ref, 'core_line_limit': CORE_LIMIT},
                             'blocked before container attempt: ' + str(error))
        return unavailable
    if not preflight_exists:
        _write_preflight(note_path, input_record, 'attempt starting; phase-entry input preflight passed')

    try:
        # Daemon probe before any image mutation; failures are named and preserved.
        command_text(['docker', 'info', '--format', '{{.ServerVersion}}'], timeout=15,
                     reason_code='docker_daemon_unavailable')
        image = _prepare_image(scratch, rebuild)
    except Refusal as error:
        reason = str(error)
        reason_code = error.reason_code or 'image_build_failed'
        unavailable = {'schema': 1, 'status': 'unavailable', 'ref': ref, 'reason_code': reason_code,
                       'reason': reason[:1000], 'preflight': input_record,
                       'elapsed_seconds': round(time.monotonic() - started, 3)}
        write_json(record_path, unavailable)
        if not preflight_exists:
            _write_preflight(note_path, input_record, reason_code + ': ' + reason[:300])
        return unavailable

    bundle_path = scratch / ('source-' + uuid.uuid4().hex + '.bundle')
    container_name = 'dreamblast-p18-' + uuid.uuid4().hex[:20]
    try:
        bundle = _git_bundle(ref, bundle_path)
        run_argv = docker_run_argv(image['image_id'], container_name, ref)
        with bundle_path.open('rb') as bundle_stream:
            returncode, output, _ = bounded_process(run_argv, CONTAINER_BOUND_SECONDS, stdin=bundle_stream, limit=MAX_DOCKER_OUTPUT)
        runtime, docker_log = _parse_runtime_output(output)
        if runtime.get('ref') != ref:
            raise Refusal('container checkout commit differs from requested ref')
        if runtime.get('platform') != 'linux/amd64' or runtime.get('uname_machine') not in ('x86_64', 'amd64'):
            raise Refusal('x86-64 translation target did not report linux/amd64 and x86_64')
        outputs = _record_result_files(record_path, runtime, returncode)
        if 'check' not in outputs or 'junit' not in outputs:
            code, reason = _missing_evidence_reason(record_path, outputs)
            unavailable = {'schema': 1, 'status': 'unavailable', 'ref': ref,
                           'reason_code': code, 'reason': reason,
                           'image_id': image['image_id'], 'bundle': bundle,
                           'container_log_tail': docker_log[-MAX_LOG_TAIL:],
                           'elapsed_seconds': round(time.monotonic() - started, 3)}
            write_json(record_path, unavailable)
            if not preflight_exists:
                _write_preflight(note_path, input_record, code + ': ' + reason[:300])
            return unavailable
        record = {
            'schema': 1, 'status': 'executed', 'ref': ref, 'platform': runtime['platform'],
            'uname_machine': runtime['uname_machine'], 'host_machine': platform.machine().lower(),
            'image': {'id': image['image_id'], 'base_ref': image['base_ref'],
                      'base_id': image['base_id'], 'base_digest': image['base_digest']},
            'tools': runtime['tools'], 'elapsed_seconds': round(time.monotonic() - started, 3),
            'bundle_bytes': bundle['bytes'], 'bundle_sha256': bundle['sha256'],
            'exit_status': runtime['exit_status'], 'check_file': outputs['check']['file'],
            'check_sha256': outputs['check']['sha256'], 'junit_file': outputs['junit']['file'],
            'junit_sha256': outputs['junit']['sha256'], 'check_bytes': outputs['check']['bytes'],
            'junit_bytes': outputs['junit']['bytes'], 'check_stdout_tail': runtime.get('stdout_tail', '')[-MAX_LOG_TAIL:],
            'check_stderr_tail': runtime.get('stderr_tail', '')[-MAX_LOG_TAIL:],
            'container_log_tail': docker_log[-MAX_LOG_TAIL:], 'preflight': input_record,
        }
        write_json(record_path, record)
        validation = validate_record(record, ref, record_path.parent)
        note = 'executed portable tier: ' + validation['check_outcome']
        if not preflight_exists:
            _write_preflight(note_path, input_record, note)
        return record
    except (TimeoutError, subprocess.TimeoutExpired) as error:
        _cleanup_container(container_name)
        unavailable = {'schema': 1, 'status': 'unavailable', 'ref': ref,
                       'reason_code': 'container_timeout', 'reason': str(error)[:1000],
                       'image_id': image['image_id'], 'elapsed_seconds': round(time.monotonic() - started, 3)}
        write_json(record_path, unavailable)
        if not preflight_exists:
            _write_preflight(note_path, input_record, 'container_timeout: bounded execution time reached')
        return unavailable
    except Refusal as error:
        _cleanup_container(container_name)
        reason = str(error)
        if 'could not create git bundle' in reason.lower() or 'selected source commit' in reason.lower() or 'bundle head' in reason.lower():
            code = 'source_bundle_failed'
        elif 'output exceeded' in reason.lower() or 'output too large' in reason.lower():
            code = 'evidence_output_exceeded'
        else:
            code = 'invalid_runtime_evidence'
        unavailable = {'schema': 1, 'status': 'unavailable', 'ref': ref, 'reason_code': code,
                       'reason': reason[:1000], 'image_id': image['image_id'],
                       'elapsed_seconds': round(time.monotonic() - started, 3)}
        write_json(record_path, unavailable)
        if not preflight_exists:
            _write_preflight(note_path, input_record, code + ': ' + reason[:300])
        return unavailable
    finally:
        bundle_path.unlink(missing_ok=True)


def _cleanup_container(name):
    # UUID-scoped name; never inspect, stop or remove any other user's containers.
    try:
        bounded_process(['docker', 'stop', '--time', '1', name], 5, limit=65536)
    except Exception:
        pass
    try:
        bounded_process(['docker', 'rm', '--force', name], 5, limit=65536)
    except Exception:
        pass


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest='action', required=True)
    run_parser = actions.add_parser('run')
    run_parser.add_argument('--ref', required=True)
    run_parser.add_argument('--scratch', required=True)
    run_parser.add_argument('--record', required=True)
    run_parser.add_argument('--rebuild', action='store_true',
                            help='opt in to a pull and build when the recorded image is gone or absent; the default never pulls or '
                                 'builds, and a rebuild keeps the recorded approved base digest')
    run_parser.add_argument('--no-rebuild', action='store_true', help='the default; accepted for older command lines')
    check_parser = actions.add_parser('check-record')
    check_parser.add_argument('--record', required=True)
    check_parser.add_argument('--ref', required=True)
    arguments = parser.parse_args(argv)
    try:
        if arguments.action == 'run':
            record, status = run(arguments.ref, arguments.scratch, arguments.record,
                                 rebuild=arguments.rebuild and not arguments.no_rebuild)
            print(json.dumps({'status': record['status'], 'reason_code': record.get('reason_code'),
                              'elapsed_seconds': record.get('elapsed_seconds')}, sort_keys=True))
            return status
        record, result = check_record(arguments.record, arguments.ref)
        print(json.dumps(result, sort_keys=True))
        return 0
    except (Refusal, OSError, subprocess.SubprocessError) as error:
        print('linux portable refused: %s: %s' % (type(error).__name__, str(error)[:1000]), file=sys.stderr)
        return 1


if __name__ == '__main__':
    raise SystemExit(main())
