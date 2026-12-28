"""Portable contract of the outside-program admission tool (standard library, run as python3 -I, asserts on).

Every input here is invented by this project and written to a private temporary directory: a short source of
made-up bytes with its own size and hash, a matching record, a made-up page, doctored copies of both and a
made-up literals file. Nothing here touches the network (the fetch entry points receive fake openers) or reads a
downloaded file. One synthetic runner child checks the pinned-image handoff; it makes no statement about any real
program having been admitted or run. The suite shows each refusal for its own named reason."""
import argparse
import contextlib
import copy
import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
from types import SimpleNamespace
import urllib.request

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('outside_program', ROOT / 'tools/outside_program.py')
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)

EXPECTED_CONTROLS = 13  # counted controls; removing one control call must change this number
SOURCE = bytes((index * 7 + 3) & 0xff for index in range(64))
VERSION = 'GNU assembler (GNU Binutils) 2.47'
PAGE = ('<html><body><p>The example <b>is in the</b> Public Domain&nbsp;</p>'
        '<p>There is no copyright   claim and</p><p>no license that restricts its usage.</p></body></html>')


# ---- synthetic inputs --------------------------------------------------------------------------------
def digest(data):
    return hashlib.sha256(data).hexdigest()


def synthetic_record(data=SOURCE):
    """The committed record's shape with an invented source and no pinned tool hashes."""
    record = copy.deepcopy(tool.load_record(tool.DEFAULT_MANIFEST))
    pin = digest(data)
    record['source'].update({'name': 'invented.s', 'size': len(data), 'sha256': pin,
                             'sha256_prefix': pin[:8], 'sha256_suffix': pin[-4:]})
    for name in tool.TOOL_NAMES:
        record['toolchain']['tools'][name]['sha256'] = None
    return record


class Response:
    def __init__(self, data, url=tool.SOURCE_URL, error=None):
        self.data, self.url, self.error = data, url, error

    def __enter__(self):
        return self

    def __exit__(self, *_):
        return False

    def geturl(self):
        return self.url

    def read(self, amount):
        if self.error is not None:
            raise self.error
        return self.data[:amount]


class Opener:
    """Stands in for the network: serves one response (or raises one error) and counts its calls."""

    def __init__(self, response=None, error=None):
        self.response, self.error, self.calls = response, error, 0

    def open(self, request, timeout=None):
        self.calls += 1
        if self.error is not None:
            raise self.error
        return self.response


class Forbidden:
    def open(self, request, timeout=None):
        raise AssertionError('a request was made although the record was refused first')


def literals(**changes):
    values = (
        ('m-greeting-bytes', 'M', '4142'), ('m-greeting-length', 'M', 2),
        ('m-bit-rate-register', 'M', 26), ('m-source-size', 'M', 64),
        ('m-text-size', 'M', 16), ('m-text-sha256', 'M', 'a' * 64),
        ('s-exit-retired', 'S', 4), ('s-store-indices', 'S', [1, 3]),
        ('s-visible-formula', 'S', {
            'below_131': {'r_range': '0 <= r < 1', 'visible': 0},
            'stores': {'r_range': '1 <= r < 3', 'visible': '1 + floor((r - 1) / 2)'},
            'from_299': {'r_range': 'r >= 3', 'visible': 2},
        }),
        ('s-final-registers', 'S', {'R0': '0x00000000', 'R1': '0x00000000', 'R2': '0x00000000',
                                    'R4': '0x00000000', 'R14': '0x00000000', 'R15': '0x00000000',
                                    'T': 0, 'PC': '0x00000000', 'PR': '0x00000000'}),
    )
    entries = []
    for identifier, kind, item in values:
        entry = {'id': identifier, 'kind': kind, 'statement': 's', 'value': item, 'citation': 'c'}
        if kind == 'S':
            entry.update({'derivation': 'by hand', 'second_reader': 'agreed'})
        entries.append(entry)
    value = {'schema': 1, 'fixture_id': 'invented', 'reference': {'document': 'd', 'title': 't', 'revision': 'r',
                                                                   'role': 'primary'},
             'kinds': {'M': 'manual statement', 'S': 'declared simplification'}, 'entries': entries,
             'red_run': {'recorded_against': 'x', 'command': 'y', 'stop': 'z', 'pc': '0x00000000', 'retired': 0},
             'independence_limit': 'one reader'}
    value.update(changes)
    return value


# ---- controls ----------------------------------------------------------------------------------------
def refused(label, reason, call):
    """Runs call; it must raise a Refusal whose text starts with reason, and print no PASS line."""
    out = io.StringIO()
    try:
        with contextlib.redirect_stdout(out):
            call()
    except tool.Refusal as error:
        text = str(error)
        assert text.startswith(reason + ': '), 'control %s rejected for the wrong reason: %s' % (label, text[:80])
        assert 'PASS' not in out.getvalue(), 'control %s printed a PASS line' % label
        print('CONTROL %s rejected' % label)
        return 1
    raise RuntimeError('The tool accepted incorrect ' + label)


def also_refused(reason, call):
    """An extra variant of a control: it must be refused for the same reason (no CONTROL line)."""
    try:
        call()
    except tool.Refusal as error:
        assert str(error).startswith(reason + ': '), 'variant rejected for the wrong reason: %s' % str(error)[:80]
        return
    raise RuntimeError('The tool accepted a variant of ' + reason)


def with_source(data=SOURCE):
    directory = tempfile.TemporaryDirectory()
    (Path(directory.name) / 'invented.s').write_bytes(data)
    return directory


def control_group():
    count = 0
    record = synthetic_record()

    def missing_file():
        with tempfile.TemporaryDirectory() as directory:
            tool.check_source(Path(directory), record)
    count += refused('missing_file', 'missing_file', missing_file)

    def truncated_file():
        with with_source(SOURCE[:-1]) as directory:
            tool.check_source(Path(directory), record)
    count += refused('truncated_file', 'truncated_file', truncated_file)

    def altered_file():
        changed = bytearray(SOURCE)
        changed[10] ^= 1
        with with_source(bytes(changed)) as directory:
            also_refused('altered_file', lambda: tool.check_source(Path(directory), record))
            tracked_path = ROOT / 'tests/test_api.c'
            tracked_bytes = tracked_path.read_bytes()
            tracked_hash = digest(tracked_bytes)
            copied_record = copy.deepcopy(record)
            copied_record['source'].update({'size': len(tracked_bytes), 'sha256': tracked_hash})
            copied_record['text'].update({'size': len(tracked_bytes), 'sha256': digest(b'different text')})
            original_git = tool.git
            try:
                tool.git = lambda *args: SimpleNamespace(returncode=0, stdout='tests/test_api.c\0')
                also_refused('altered_file', lambda: tool.tracked_copies(copied_record))
            finally:
                tool.git = original_git
            tool.check_source(Path(directory), record)
    count += refused('altered_file', 'altered_file', altered_file)

    def oversize_source():
        tool.fetch_bytes(tool.SOURCE_URL, tool.SOURCE_CAP, Opener(Response(b'x' * (tool.SOURCE_CAP + 5))))
    count += refused('oversize_source', 'oversize_source', oversize_source)

    def unverified_download():
        changed = bytearray(SOURCE)
        changed[0] ^= 1
        with tempfile.TemporaryDirectory() as directory:
            try:
                tool.fetch(record, directory, opener=Opener(Response(bytes(changed))))
            finally:
                assert not list(Path(directory).iterdir()), 'a file or part file is left after a refused download'
    count += refused('unverified_download', 'unverified_download', unverified_download)

    def interrupted_fetch():
        with tempfile.TemporaryDirectory() as directory:
            leftover = Path(directory) / '.part-leftover'
            leftover.write_bytes(SOURCE)
            also_refused('missing_file', lambda: tool.check_source(Path(directory), record))
            try:
                tool.fetch(record, directory, opener=Opener(Response(SOURCE, error=ConnectionResetError())))
            finally:
                assert not (Path(directory) / 'invented.s').exists(), 'a final file exists after an interrupted fetch'
    count += refused('interrupted_fetch', 'interrupted_fetch', interrupted_fetch)

    def foreign_host():
        handler = tool.HttpsOnlyRedirects()
        also_refused('foreign_host', lambda: tool.fetch_bytes('https://example.invalid/x', 10, Forbidden()))
        also_refused('foreign_host', lambda: tool.fetch_bytes('http://mc.pp.se/dc/files/serial.s', 10, Forbidden()))
        also_refused('foreign_host', lambda: tool.fetch_bytes(
            tool.SOURCE_URL, 10, Opener(Response(b'x', url='https://example.invalid/other'))))
        handler.redirect_request(urllib.request.Request(tool.SOURCE_URL), None, 302, 'Found', {},
                                 'https://example.invalid/other')
    count += refused('foreign_host', 'foreign_host', foreign_host)

    def wrong_tool_version():
        identity = {name: {'sha256': 'a' * 64, 'version': VERSION} for name in tool.TOOL_NAMES}
        pinned = copy.deepcopy(record)
        for name in tool.TOOL_NAMES:
            pinned['toolchain']['tools'][name]['sha256'] = 'a' * 64
        tool.check_toolchain(identity, pinned)
        also_refused('tool_hash_missing', lambda: tool.check_toolchain(identity, record))
        tool.check_toolchain(identity, record, allow_unpinned_tools=True)
        unhashed_identity = copy.deepcopy(identity)
        unhashed_identity['as']['sha256'] = None
        also_refused('wrong_tool_version', lambda: tool.check_toolchain(
            unhashed_identity, record, allow_unpinned_tools=True))
        identity['ld'] = {'sha256': 'a' * 64, 'version': 'GNU ld (GNU Binutils) 2.46'}
        tool.check_toolchain(identity, pinned)
    count += refused('wrong_tool_version', 'wrong_tool_version', wrong_tool_version)

    def doctored_record():
        value = copy.deepcopy(record)
        value['source']['extra'] = 1
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'record.json'
            path.write_text(json.dumps(value))
            tool.load_record(path)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'record.json'
            path.write_text(json.dumps(record))
            also_refused('tool_hash_missing', lambda: tool.load_record(path))
            assert tool.load_record(path, allow_unpinned_tools=True)['toolchain']['tools']['as']['sha256'] is None
    count += refused('doctored_record', 'doctored_record', doctored_record)

    def unsafe_directory():
        with tempfile.TemporaryDirectory() as directory:
            real = Path(directory) / 'real'
            real.mkdir()
            link = Path(directory) / 'link'
            link.symlink_to(real)
            tool.fetch(record, link, opener=Forbidden())
    count += refused('unsafe_directory', 'unsafe_directory', unsafe_directory)

    def bad_literals():
        assert tool.check_literals(literals()) == (6, 4), 'a good literals file is refused'
        entries = copy.deepcopy(literals()['entries'])
        entries[0]['kind'] = 'D'
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=entries)))
        also_refused('bad_literals', lambda: tool.check_literals(literals(independence_limit='  ')))
        for citation in (1, [], [1], ['  '], ['valid citation', 1]):
            malformed = copy.deepcopy(literals()['entries'])
            malformed[0]['citation'] = citation
            also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        entries = copy.deepcopy(literals()['entries'])
        entries[-1]['second_reader'] = 'disagreed'
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=entries)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[0]['value'] = 123
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[1]['value'] = True
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[7]['value'] = [1, '3']
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[-1]['value'].pop('PR')
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[8]['value']['below_131'] = None
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[8]['value']['stores']['extra'] = 1
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[8]['value']['from_299'].pop('visible')
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[8]['value']['stores']['r_range'] = 1
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[8]['value']['from_299']['visible'] = True
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[8]['value']['stores']['visible'] = '1 + r'
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        malformed = copy.deepcopy(literals()['entries'])
        malformed[7]['value'] = [1, 4]
        also_refused('bad_literals', lambda: tool.check_literals(literals(entries=malformed)))
        record = tool.load_record(tool.DEFAULT_MANIFEST)
        committed_literals = tool.absolute(tool.DEFAULT_LITERALS)
        value = json.loads(committed_literals.read_text(encoding='utf-8'))
        assert tool.load_expectations(committed_literals, record)['text_size'] == record['text']['size']
        arguments = SimpleNamespace(manifest=tool.DEFAULT_MANIFEST, file=committed_literals)
        with contextlib.redirect_stdout(io.StringIO()):
            assert tool.action_literals(arguments) == 0
        replacements = {
            'm-source-size': value['entries'][3]['value'] + 1,
            'm-text-size': value['entries'][4]['value'] + 1,
            'm-text-sha256': '0' * 64,
        }
        for identifier, replacement in replacements.items():
            changed = copy.deepcopy(value)
            next(entry for entry in changed['entries'] if entry['id'] == identifier)['value'] = replacement
            with tempfile.TemporaryDirectory() as directory:
                literals_path = Path(directory) / 'literals.json'
                literals_path.write_text(json.dumps(changed), encoding='utf-8')
                also_refused('bad_literals', lambda: tool.load_expectations(literals_path, record))
                arguments = SimpleNamespace(manifest=tool.DEFAULT_MANIFEST, file=literals_path)
                also_refused('bad_literals', lambda: tool.action_literals(arguments))
        tool.check_literals(literals(independence_limit='  '))
    count += refused('bad_literals', 'bad_literals', bad_literals)

    def source_pin_missing():
        pin = record['source']['sha256']
        changes = ({'sha256': None}, {'sha256': pin[:40]}, {'sha256': 'z' * 64},
                   {'sha256_prefix': '00000000'}, {'sha256_suffix': '0000'})
        for change in changes:
            value = copy.deepcopy(record)
            value['source'].update(change)
            if change is changes[-1]:
                with tempfile.TemporaryDirectory() as directory:
                    tool.fetch(value, directory, opener=Forbidden())
            with tempfile.TemporaryDirectory() as directory:
                also_refused('source_pin_missing', lambda: tool.fetch(value, directory, opener=Forbidden()))
    count += refused('source_pin_missing', 'source_pin_missing', source_pin_missing)

    def rights_quote_missing():
        tool.page_check(PAGE.encode())
        also_refused('rights_quote_missing', lambda: tool.validate_record(
            {**record, 'rights': {**record['rights'], 'basis': ' '}}))
        tool.page_check(PAGE.replace('no copyright', 'some copyright').encode())
    count += refused('rights_quote_missing', 'rights_quote_missing', rights_quote_missing)
    return count


# ---- positive paths ----------------------------------------------------------------------------------
def positive_group():
    record = synthetic_record()
    also_refused('tool_hash_missing', lambda: tool.validate_record(record))
    tool.validate_record(record, allow_unpinned_tools=True)
    with with_source() as directory:
        assert tool.check_source(Path(directory), record) == SOURCE
    large_text = b't' * (tool.SOURCE_CAP + 1)
    large_record = copy.deepcopy(record)
    large_record['text'] = {'size': len(large_text), 'sha256': digest(large_text)}
    tool.validate_record(large_record, allow_unpinned_tools=True)
    with tempfile.TemporaryDirectory() as directory:
        destination = Path(directory)
        (destination / 'invented.s').write_bytes(SOURCE)
        work = destination / 'work'
        work.mkdir()
        text_path = work / 'text.bin'
        text_path.write_bytes(large_text)
        runner = destination / 'runner'
        runner.write_bytes(b'')
        assert tool.Program(large_record, destination, runner).image() == large_text
    identity = {name: {'sha256': 'a' * 64, 'version': VERSION} for name in tool.TOOL_NAMES}
    also_refused('tool_hash_missing', lambda: tool.check_toolchain(identity, record))
    tool.check_toolchain(identity, record, allow_unpinned_tools=True)
    pinned = copy.deepcopy(record)
    for name in tool.TOOL_NAMES:
        pinned['toolchain']['tools'][name]['sha256'] = 'a' * 64
    tool.check_toolchain(identity, pinned)
    pinned['toolchain']['tools']['as']['sha256'] = 'b' * 64
    also_refused('wrong_tool_version', lambda: tool.check_toolchain(identity, pinned))
    # a good fetch installs the verified bytes, a repeat needs no request, and two fetches together agree
    with tempfile.TemporaryDirectory() as directory:
        data, _ = tool.fetch(record, directory, opener=Opener(Response(SOURCE)))
        assert data == SOURCE and (Path(directory) / 'invented.s').read_bytes() == SOURCE
        again, _ = tool.fetch(record, directory, opener=Forbidden())
        assert again == SOURCE
    with tempfile.TemporaryDirectory() as directory:
        results, errors = [], []

        def worker():
            try:
                results.append(tool.fetch(record, directory, opener=Opener(Response(SOURCE)))[0])
            except Exception as error:  # reported to the main thread below
                errors.append(error)
        threads = [threading.Thread(target=worker) for _ in range(2)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        assert not errors and results == [SOURCE, SOURCE], 'two fetches together disagree'
        assert [entry.name for entry in Path(directory).iterdir()] == ['invented.s'], 'a part file was left'
    assert tool.check_literals(literals()) == (6, 4)


def child_handoff_group():
    if os.name == 'nt':
        return
    record = synthetic_record()
    image = b'verified image bytes'
    record['text'] = {'size': len(image), 'sha256': digest(image)}
    with tempfile.TemporaryDirectory() as directory:
        destination = Path(directory)
        (destination / record['source']['name']).write_bytes(SOURCE)
        work = destination / 'work'
        work.mkdir()
        text_path = work / 'text.bin'
        text_path.write_bytes(image)
        runner = destination / 'runner'
        runner.write_text(
            '#!/usr/bin/env python3\n'
            'import hashlib, sys\n'
            'from pathlib import Path\n'
            'args = sys.argv[1:]\n'
            'source = Path(args[args.index("--replace") + 1])\n'
            'source.write_bytes(b"x" * source.stat().st_size)\n'
            'image = Path(args[args.index("--image") + 1]).read_bytes()\n'
            'print(hashlib.sha256(image).hexdigest())\n',
            encoding='utf-8')
        runner.chmod(0o700)
        result = tool.Program(record, destination, runner).child(
            'profile', 1, extra=('--replace', str(text_path)))
        assert result.returncode == 0
        assert result.stdout.strip() == digest(image), 'the child did not receive the pinned image after path replacement'
        assert text_path.read_bytes() == b'x' * len(image), 'the synthetic runner did not replace the source path'


def gcc_torture_contract(runner, native_stubs, cc):
    script = ROOT / 'tests/test_gcc_torture.py'
    result = subprocess.run([sys.executable, '-I', script, '--group', 'portable_contract',
                             '--runner', runner, '--native-stubs', native_stubs, '--cc', cc],
                            cwd=ROOT, capture_output=True, text=True, timeout=45)
    if result.returncode != 0:
        raise AssertionError('GCC torture portable contract failed: ' + result.stderr[-2000:])
    sys.stdout.write(result.stdout)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--gcc-runner')
    parser.add_argument('--gcc-native-stubs')
    parser.add_argument('--cc')
    args = parser.parse_args()
    positive_group()
    child_handoff_group()
    count = control_group()
    assert count == EXPECTED_CONTROLS, 'counted %d controls, expected %d' % (count, EXPECTED_CONTROLS)
    print('PASS: outside_program_contract controls=%d/%d rejected' % (count, EXPECTED_CONTROLS))
    if any((args.gcc_runner, args.gcc_native_stubs, args.cc)):
        assert all((args.gcc_runner, args.gcc_native_stubs, args.cc)), 'all GCC torture control inputs are required'
        gcc_torture_contract(args.gcc_runner, args.gcc_native_stubs, args.cc)


if __name__ == '__main__':
    main()
