"""Compares disc layouts, sectors and the declared ABI with independent fixtures."""
import hashlib
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / 'tools'))
import disc_image  # noqa: E402

dump_program = Path(sys.argv[1]).resolve()
core_archive, disc_archive, nm_tool = Path(sys.argv[2]).resolve(), Path(sys.argv[3]).resolve(), sys.argv[4]
launches = 0
DENIED = frozenset('fopen fopen64 freopen fdopen fread fgets open open64 openat openat64 __open_2 '
                   '__open64_2 __openat_2 read pread pread64 __read_chk __pread_chk mmap mmap64 stat '
                   'stat64 lstat fstat fstat64 __fxstat __xstat opendir'.split())
LONG_LBAS = (549300, 4294967295)


def launch(*arguments):
    """One launch of the dump program; every launch counts toward the sanitizer budget."""
    global launches
    launches += 1
    return subprocess.run([str(dump_program), *arguments], capture_output=True, text=True, timeout=10)


def requests_for(disc):
    """Every LBA of every track in both forms, then the edges, then a too-small capacity."""
    found = []
    for track in disc.tracks:
        for lba in range(track['start'], track['start'] + track['count']):
            found += [(lba, 2048, None), (lba, 2352, None)]
    last = disc.tracks[-1]
    edges = {start for start, count in disc.gaps()} | {start + count - 1 for start, count in disc.gaps()}
    edges |= {t['start'] + t['count'] for t in disc.tracks} | {last['start'] + last['count']}
    for lba in sorted(edges) + list(LONG_LBAS):
        found += [(lba, 2048, None), (lba, 2352, None)]
    found += [(disc.tracks[0]['start'], 2048, 100), (disc.tracks[0]['start'], 2352, 2351)]
    return found


def argument(request):
    lba, form, capacity = request
    return '%d:%d' % (lba, form) + ('' if capacity is None else ':%d' % capacity)


def expected_line(disc, request):
    lba, form, capacity = request
    if capacity is not None and capacity < form:
        return 'S %d %d invalid_argument -' % (lba, form)
    status = disc.status(lba, form)
    if status != 'ok':
        return 'S %d %d %s -' % (lba, form, status)
    body = disc.user_sector(lba) if form == 2048 else disc.raw_sector(lba)
    if status == 'ok' and body is None:
        body = b''
    return 'S %d %d ok %s' % (lba, form, body.hex())


def problems(disc, lines, requests, files=None):
    """Differences between the dump program's lines and the generator; empty when they agree."""
    found = []
    table = ['T %d %d %d %d %d' % row for row in disc.table()]
    gaps = ['G %d %d' % gap for gap in disc.gaps()]
    if [line for line in lines if line.startswith('T ')] != table:
        found.append('track table')
    if [line for line in lines if line.startswith('G ')] != gaps:
        found.append('gap list')
    sectors = [line for line in lines if line.startswith('S ')]
    expected = [expected_line(disc, request) for request in requests]
    if len(sectors) != len(expected):
        found.append('sector line count')
    for want, got in zip(expected, sectors):
        if want != got:
            found.append('sector ' + want.split(' ')[1] + ' ' + want.split(' ')[2])
    if files is not None and [line for line in lines if line.startswith('F ')] != ['F %d %d' % row for row in files]:
        found.append('root file')
    return found


def abi_differences(handler, fixture):
    actual = {name: int(value, 0) for name, value in
              re.findall(r'^#define DB_GD_(\w+) (0x[0-9a-fA-F]+|[0-9]+)U$', handler, re.M)}
    expected = {name: entry['value'] for name, entry in fixture['constants'].items()}
    return sorted(name for name in actual.keys() | expected.keys() if actual.get(name) != expected.get(name))


def abi_citation_errors(fixture):
    errors = []
    for name, entry in fixture['constants'].items():
        source = entry['source']
        if entry['kind'] == 'project_declared':
            valid = source.get('decision') and entry.get('evidence') == 'project-authored agreement, not hardware evidence'
        elif 'file' in source:
            valid = source['file'] in fixture['files'] and source.get('symbol')
        else:
            iso_source = (fixture['repository'] + '/blob/' + fixture['commit'] +
                          '/kernel/arch/dreamcast/fs/fs_iso9660.c')
            valid = source.get('page') in (fixture['notes'], iso_source) and source.get('section')
        if not valid:
            errors.append(name)
    return sorted(errors)


def verify_abi():
    fixture = json.loads((root / 'tests/fixtures/disc/gd_abi.json').read_text())
    handler = (root / 'src/db_gd_sys.c').read_text()
    assert fixture['schema'] == 1 and len(fixture['files']) == 4
    assert not abi_differences(handler, fixture), abi_differences(handler, fixture)
    assert not abi_citation_errors(fixture), abi_citation_errors(fixture)
    print('CONTROL gd-abi: handler constants and citations agree with the fixture')
    altered = handler.replace('#define DB_GD_PIO_READ 16U', '#define DB_GD_PIO_READ 17U')
    assert abi_differences(altered, fixture) == ['PIO_READ']
    print('CONTROL gd-abi-value: a changed handler constant is detected by name')
    fixture['constants']['PIO_READ']['source']['file'] = 'kernel/arch/dreamcast/fs/syscalls.h'
    assert abi_citation_errors(fixture) == ['PIO_READ']
    print('CONTROL gd-abi-source: a wrong source path is detected by name')


def run_disc(disc, directory, requests, *extra):
    """disc is a generated disc or an image view of one; a view is passed as --iso or --raw PATH BASE."""
    target = disc.write(directory)
    leading = [str(target)] if not hasattr(disc, 'form') else ['--' + disc.form, str(target), str(disc.base)]
    result = launch(*leading, *[argument(request) for request in requests], *extra)
    assert result.returncode == 0, (result.returncode, result.stderr)
    return result.stdout.splitlines()


def refused(directory, gdi_text, files, expect):
    """Writes a disc folder by hand and checks the dump program refuses it with one reason."""
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    gdi = directory / 'disc.gdi'
    gdi.write_text(gdi_text)
    for name, make in files.items():
        make(directory / name)
    result = launch(str(gdi))
    assert result.returncode == 3, (result.returncode, result.stdout, result.stderr)
    assert result.stdout.splitlines() == ['R ' + expect], result.stdout
    assert str(directory) not in result.stdout + result.stderr


QUIRKS = {
    'bom': 'gdi_syntax',
    'case-mismatch': 'probe',
    'crlf': 'accepted',
    'quoted-space-name': 'accepted',
    'gdi-symlink': 'accepted',
    'name-256': 'file_name',
    'name-255': 'accepted',
}
# Quirks proven by a case elsewhere: quirk -> (reason, file, text that must still appear in that file).
EXISTING = {
    'symlinked-track': ('track_file_unreadable', 'tests/test_disc_oracle.py', "print('CONTROL " + "symlink:"),
    'gdi-too-large': ('gdi_too_large', 'tests/test_disc_boot.py', "add('gdi-too-large', 'gdi_too_large'"),
}
CASE_FOLDS = None


def folds_case(directory):
    """Probes the scratch filesystem: does a name differing only in case reach the same file?"""
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    (directory / 'x').write_bytes(b'')
    folded = (directory / 'X').exists()
    (directory / 'x').unlink()
    return folded


def expectation(name, table=QUIRKS):
    """The one place a quirk's expected outcome is read; the case probe resolves here."""
    expected = table[name]
    if expected == 'probe':
        assert CASE_FOLDS is not None, 'case probe has not run'
        return 'accepted' if CASE_FOLDS else 'track_file_unreadable'
    return expected


def observe(directory, gdi_bytes, files, link_gdi=False):
    """Writes a disc folder by hand and returns 'accepted' or the single refusal reason the dump program printed."""
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    gdi = directory / 'disc.gdi'
    if link_gdi:
        (directory / 'real.gdi').write_bytes(gdi_bytes)
        os.symlink('real.gdi', gdi)
    else:
        gdi.write_bytes(gdi_bytes)
    for name, make in files.items():
        make(directory / name)
    result = launch(str(gdi))
    assert str(directory) not in result.stdout + result.stderr, 'scratch path echoed'
    lines = result.stdout.splitlines()
    if result.returncode == 0:
        assert not any(line.startswith('R ') for line in lines), lines
        return 'accepted'
    assert result.returncode == 3 and len(lines) == 1 and lines[0].startswith('R '), (result.returncode, lines)
    return lines[0][2:]


def existing_problems(table, texts):
    """Names of existing: rows whose proving case is no longer in its file, so the table cannot drift."""
    return sorted(name for name, (reason, path, text) in table.items() if text not in texts[path])


def judge(name, observed, table=QUIRKS):
    assert observed == expectation(name, table), 'quirk %s: expected %s, observed %s' % (name, expectation(name, table), observed)


def check_rights(records, generator_digest, disc_digests):
    """Every record must carry the generator digest and its disc digest; the set of ids must be
    the four variants, the two image forms of the first variant, plus every entry of the generator's fault table."""
    wanted = {'dreamblast-disc-boot-%s-v1' % v for v in 'abcd'}
    wanted |= {'dreamblast-disc-boot-%s-%s-v1' % (v, f) for f, v in disc_image.FAULTS.items()}
    wanted |= {'dreamblast-disc-boot-a-%s-v1' % form for form in ('iso', 'raw')}
    ids = [record['fixture_id'] for record in records]
    assert len(ids) == len(set(ids)), 'duplicate fixture id'
    assert set(ids) == wanted, sorted(wanted ^ set(ids))
    for record in records:
        assert record['generator_sha256'] == generator_digest, record['fixture_id']
        assert record['disc_sha256'] == disc_digests[record['fixture_id']], record['fixture_id']
        assert record['external_assets'] == 'none' and record['recipe']['seed'] == 1
        assert record['rights']['redistribution'] == 'not-authorized-pending-owner-decision'


def refuses(function, *arguments):
    try:
        function(*arguments)
    except AssertionError:
        return True
    return False


def mutable_statics(sources):
    """Every line that starts a static object without const, as file:line; functions are not objects."""
    found = []
    for name, text in sorted(sources.items()):
        for number, line in enumerate(text.splitlines(), 1):
            if not line.lstrip().startswith('static '):
                continue
            statement = line.split(';')[0]
            if 'const' not in statement and '(' not in statement:
                found.append('%s:%d' % (name, number))
    return found


def check_statics(sources):
    """The disc unit holds only constant file-scope state, so two instances cannot share any."""
    found = mutable_statics(sources)
    assert not found, 'mutable static state in disc/: ' + ', '.join(found)


def undefined_by_member(nm_output):
    """Maps archive member to the symbols it imports, after stripping platform decoration."""
    members, current = {}, None
    for line in nm_output.splitlines():
        text = line.strip()
        if not text:
            continue
        if text.endswith(':'):
            current = text[:-1].split('(')[-1].rstrip(')')
            members[current] = set()
            continue
        name = text.split()[-1].split('@')[0].split('$')[0]
        if sys.platform == 'darwin' and name.startswith('_'):
            name = name[1:]
        members[current].add(name)
    return members


def archive_symbols(archive):
    result = subprocess.run([nm_tool, '-u', str(archive)], capture_output=True, text=True, timeout=10)
    assert result.returncode == 0, result.stderr
    return undefined_by_member(result.stdout)


def check_symbols(core, disc):
    for member, names in core.items():
        assert not names & DENIED, ('core member imports a file symbol', member, sorted(names & DENIED))
    for member in ('iso9660.c.o', 'boot.c.o'):
        assert member in disc and not disc[member] & DENIED, member
    assert disc['gdi.c.o'] & DENIED, 'the scan sees no file symbol in the gdi member'


def cross_check(directory):
    """Parses an ISO9660 image made by a tool the project did not write; not counted in launches."""
    tool = shutil.which('hdiutil')
    if tool is None:
        print('CROSSCHECK hdiutil: unavailable')
        return
    folder = directory / 'iso-source'
    folder.mkdir()
    source = secrets.token_bytes(5000)
    (folder / '1ST_READ.BIN').write_bytes(source)
    made = subprocess.run([tool, 'makehybrid', '-iso', '-o', str(directory / 'made'), str(folder)],
                          capture_output=True, text=True, timeout=10)
    assert made.returncode == 0, 'hdiutil failed'
    image = directory / 'made.iso'
    assert image.is_file(), 'hdiutil wrote no image'
    holder = directory / 'iso-disc'
    holder.mkdir()
    shutil.copy(image, holder / 'image.bin')
    (holder / 'disc.gdi').write_text('1\n1 0 4 2048 image.bin 0\n')
    result = subprocess.run([str(dump_program), str(holder / 'disc.gdi'), '--find', '1ST_READ.BIN', '0'],
                            capture_output=True, text=True, timeout=10)
    assert result.returncode == 0, ('cross-check parse failed', result.stdout)
    found = [line.split() for line in result.stdout.splitlines() if line.startswith('F ')]
    assert len(found) == 1, result.stdout
    lba, size = int(found[0][1]), int(found[0][2])
    data = image.read_bytes()[lba * 2048:lba * 2048 + size]
    assert size == len(source) and data == source, 'cross-check disagrees'
    print('CROSSCHECK hdiutil: agreed size=%d' % size)


seed = secrets.randbits(32)
try:
    with tempfile.TemporaryDirectory(prefix='dreamblast-oracle-') as temporary:
        temporary = Path(temporary)
        for variant in ('b', 'c'):
            disc = disc_image.build(seed, variant)
            requests = requests_for(disc)
            extra = ['--find', '1ST_READ.BIN', '45000']
            want = [(45200, disc_image.BOOT_FILE_BYTES[variant])]
            if variant == 'c':
                extra += ['--find', 'MARKER.BIN', '45000']
                want.append((disc_image.MARKER_LBA, disc_image.MARKER_FILE_BYTES))
            lines = run_disc(disc, temporary / variant, requests, *extra)
            assert problems(disc, lines, requests, want) == [], (variant, problems(disc, lines, requests, want))
            assert len(disc.gaps()) == (5 if variant == 'c' else 4) and 'G 45048 152' in lines
        assert disc.gaps() == [(8, 4), (20, 44980), (45032, 8), (45048, 152), (45208, 92)]
        pristine_requests, pristine_lines = requests, lines
        # Variant d has variant c's layout and files: the same sector and --find facts hold.
        g1_disc = disc_image.build(seed, 'd')
        g1_requests = requests_for(g1_disc)
        g1_want = [(45200, disc_image.BOOT_FILE_BYTES['d']), (disc_image.MARKER_LBA, disc_image.MARKER_FILE_BYTES)]
        g1_lines = run_disc(g1_disc, temporary / 'd', g1_requests, '--find', '1ST_READ.BIN', '45000',
                            '--find', 'MARKER.BIN', '45000')
        assert problems(g1_disc, g1_lines, g1_requests, g1_want) == [], problems(g1_disc, g1_lines, g1_requests, g1_want)
        assert g1_disc.gaps() == disc.gaps() and 'G 45048 152' in g1_lines
        # The generator's disc with one boot-file sector marked mode 2 reads as not data.
        faulty = disc_image.build(seed, 'a', 'bad_sector_mode')
        requests = [(lba, form, None) for lba in (45200, 45201, 45202) for form in (2048, 2352)]
        lines = run_disc(faulty, temporary / 'mode', requests)
        assert problems(faulty, lines, requests) == []
        assert 'S 45201 2048 not_data -' in lines and 'S 45200 2048 ok ' + faulty.user_sector(45200).hex() in lines
        assert faulty.status(45201, 2048) == 'not_data' and faulty.status(45201, 2352) == 'ok'

        requests, lines = pristine_requests, pristine_lines
        missing_gap = [line for line in lines if line != 'G 8 4']
        assert problems(disc, missing_gap, requests) == ['gap list']
        print('CONTROL missing-gap: a removed gap line is detected')
        missing_output = [line for line in lines if not line.startswith('S 45201 2048 ')]
        assert problems(disc, missing_output, requests)
        print('CONTROL missing-output: a removed sector line is detected')
        flipped = disc_image.build(seed, 'c')
        directory = temporary / 'flip'
        gdi = flipped.write(directory)
        data = bytearray((directory / 'track06.bin').read_bytes())
        data[2352 + 16 + 100] ^= 0x01
        (directory / 'track06.bin').write_bytes(bytes(data))
        probe = [(45301, 2048, None), (45301, 2352, None)]
        result = launch(str(gdi), *[argument(request) for request in probe])
        assert result.returncode == 0
        assert problems(flipped, result.stdout.splitlines(), probe) == ['sector 45301 2048', 'sector 45301 2352']
        print('CONTROL flipped-byte: one changed track byte is detected in both forms')
        plain = disc_image.build(seed, 'a')
        for view, extra in ((plain.image_view(44900, False), ('--find', '1ST_READ.BIN', '45000')),
                            (plain.image_view(45000, True), ())):
            wanted = requests_for(view)
            lines = run_disc(view, temporary / view.form, wanted, *extra)
            found = [(45200, disc_image.BOOT_FILE_BYTES['a'])] if extra else None
            assert problems(view, lines, wanted, found) == [], (view.form, problems(view, lines, wanted, found))
            assert ('G 0 44900' in lines) == (view.base == 44900), view.form
        print('CONTROL image-sectors: iso and raw images equal the oracle in both forms')
        raw_view = plain.image_view(45000, True)
        raw_path = raw_view.write(temporary / 'rawflip')
        data = bytearray(raw_path.read_bytes())
        data[(45201 - 45000) * 2352 + 16 + 100] ^= 0x01
        raw_path.write_bytes(bytes(data))
        probe = [(45201, 2048, None), (45201, 2352, None)]
        result = launch('--raw', str(raw_path), '45000', *[argument(request) for request in probe])
        assert result.returncode == 0
        assert problems(raw_view, result.stdout.splitlines(), probe) == ['sector 45201 2048', 'sector 45201 2352']
        print('CONTROL image-flipped-byte: one changed image byte is detected in both forms')

        def one_track(name):
            return '1\n1 0 4 2048 %s 0\n' % name

        def sector_file(path):
            path.write_bytes(bytes(2048))

        (temporary / 'escape').mkdir()
        (temporary / 'escape' / 'x').write_bytes(bytes(2048))
        refused(temporary / 'escape' / 'inner', one_track('../x'), {}, 'file_name')
        absolute = temporary / 'absolute-target.bin'
        absolute.write_bytes(bytes(2048))
        refused(temporary / 'absolute', one_track(str(absolute)), {}, 'file_name')
        print('CONTROL path-escape: a parent path and an absolute path in the gdi are refused as file_name')
        refused(temporary / 'link', one_track('link.bin'),
                {'target.bin': sector_file, 'link.bin': lambda path: os.symlink('target.bin', path)},
                'track_file_unreadable')
        print('CONTROL symlink: a symlinked track file is refused as track_file_unreadable')
        refused(temporary / 'fifo', one_track('pipe.bin'), {'pipe.bin': lambda path: os.mkfifo(path)},
                'track_file_not_regular')
        print('CONTROL fifo: a FIFO as a track file is refused as track_file_not_regular without hanging')

        bom = observe(temporary / 'bom', b'\xef\xbb\xbf' + one_track('track.bin').encode(), {'track.bin': sector_file})
        judge('bom', bom)
        print('CONTROL quirk-bom: a byte-order mark before the track count is refused as gdi_syntax and not stripped')
        CASE_FOLDS = folds_case(temporary / 'probe')
        mismatch = observe(temporary / 'case', one_track('TRACK03.BIN').encode(), {'track03.bin': sector_file})
        judge('case-mismatch', mismatch)
        print('CONTROL quirk-case-mismatch: the scratch filesystem %s case, so the expected outcome is %s'
              % ('folds' if CASE_FOLDS else 'preserves', expectation('case-mismatch')))
        def gdi_text(name):
            return one_track(name).encode()

        crlf = observe(temporary / 'crlf', gdi_text('track.bin').replace(b'\n', b'\r\n'), {'track.bin': sector_file})
        judge('crlf', crlf)
        print('CONTROL quirk-crlf: CRLF line endings are accepted')
        spaced = observe(temporary / 'spaced', gdi_text('"track 03.bin"'), {'track 03.bin': sector_file})
        judge('quoted-space-name', spaced)
        print('CONTROL quirk-quoted-space-name: a quoted track name containing a space is accepted')
        linked = observe(temporary / 'gdilink', gdi_text('track.bin'), {'track.bin': sector_file}, link_gdi=True)
        judge('gdi-symlink', linked)
        print('CONTROL quirk-gdi-symlink: a symlinked disc.gdi is accepted; only track files refuse links (asymmetry stated)')
        judge('name-256', observe(temporary / 'name256', gdi_text('n' * 252 + '.bin'), {}))
        print('CONTROL quirk-name-256: a 256-character track name is refused as file_name')
        long_name = 'n' * 251 + '.bin'
        assert len(long_name) == 255
        judge('name-255', observe(temporary / 'name255', gdi_text(long_name), {long_name: sector_file}))
        print('CONTROL quirk-name-255: a 255-character track name is accepted')
        texts = {path: (root / path).read_text() for _, path, _ in EXISTING.values()}
        assert existing_problems(EXISTING, texts) == [], existing_problems(EXISTING, texts)
        assert existing_problems(EXISTING, {path: '' for path in texts}) == sorted(EXISTING)
        print('CONTROL quirk-existing: the symlinked-track and gdi-too-large rows still point at their proving cases')
        assert refuses(judge, 'name-256', 'accepted') and refuses(judge, 'crlf', 'gdi_syntax')
        print('CONTROL quirk-wrong-outcome: a wrong observed outcome for any quirk fails by name')
        try:
            judge('bom', bom, dict(QUIRKS, bom='accepted'))
            raise SystemExit('planted wrong expectation passed')
        except AssertionError as error:
            assert 'quirk bom' in str(error) and 'expected accepted' in str(error), str(error)
            print('CONTROL quirk-planted-wrong: a BOM expected to boot fails by quirk name: %s' % error)

        generator_digest = hashlib.sha256((root / 'tools' / 'disc_image.py').read_bytes()).hexdigest()
        records = json.loads((root / 'tests' / 'fixtures' / 'disc' / 'rights.json').read_text())['fixtures']
        digests = {'dreamblast-disc-boot-%s-v1' % v: disc_image.build(1, v).digest() for v in 'abcd'}
        for form in ('iso', 'raw'):
            digests['dreamblast-disc-boot-a-%s-v1' % form] = disc_image.build(1, 'a').image_view(45000, form == 'raw').digest()
        for fault, variant in disc_image.FAULTS.items():
            digests['dreamblast-disc-boot-%s-%s-v1' % (variant, fault)] = disc_image.build(1, variant, fault).digest()
        try:
            disc_image.build(1, 'c').image_view(45000, False)
            raise AssertionError('variant c has no image view')
        except ValueError:
            pass
        try:
            disc_image.build(1, 'd').image_view(45000, False)
            raise AssertionError('variant d has no image view')
        except ValueError:
            pass
        check_rights(records, generator_digest, digests)
        changed = json.loads(json.dumps(records))
        changed[0]['disc_sha256'] = '0' * 64
        assert refuses(check_rights, changed, generator_digest, digests)
        print('CONTROL changed-digest: a record with a different disc digest is refused')
        assert refuses(check_rights, records[:-1], generator_digest, digests)
        print('CONTROL missing-fault-record: a fault disc without a rights record is refused')
        assert refuses(check_rights, [r for r in records if r['fixture_id'] != 'dreamblast-disc-boot-d-v1'],
                       generator_digest, digests)
        print('CONTROL missing-d-record: the G1 variant without a rights record is refused')
        core, disc_members = archive_symbols(core_archive), archive_symbols(disc_archive)
        check_symbols(core, disc_members)
        planted = undefined_by_member('gdi.c.o:\n' + ('_open\n' if sys.platform == 'darwin' else 'open\n'))
        assert refuses(check_symbols, planted, disc_members)
        print('CONTROL planted-open-symbol: a Core member importing open is refused')
        sources = {path.name: path.read_text() for path in sorted((root / 'disc').glob('*.c'))}
        assert len(sources) >= 3, sorted(sources)
        check_statics(sources)
        planted_source = dict(sources, **{'gdi.c': sources['gdi.c'] + '\nstatic int counter;\nint next(void) {\n    static unsigned calls = 0;\n    return (int)++calls;\n}\n'})
        assert len(mutable_statics(planted_source)) == 2, mutable_statics(planted_source)
        assert refuses(check_statics, planted_source)
        print('CONTROL planted-mutable-static: a file-scope static and a function-local static in disc/ are refused')
        verify_abi()
        cross_check(temporary)
except AssertionError:
    print('seed=%d' % seed, file=sys.stderr)
    raise
assert launches == 19, launches
print('PASS: disc_oracle; variants=b,c,d faults=%d launches=%d' % (len(disc_image.FAULTS), launches))
