"""Private-guard negative control: the pre-commit refusal, the workflows and the tracked tree.

The suite copies the repository's .gitignore into a temporary git repository at runtime,
stages one private path and one clean path there, and runs scripts/hooks/pre-commit in that
repository, so the ignore rules are enforced from the live file and are never restated here.
It then scans every tracked text file for an owner media path and every tracked JSON file for
a media identity key, comparing each match with one pinned allowlist.

The identity class covers tracked JSON only because the same key names occur as ordinary
identifiers in Python and Objective-C sources, so a title or serial embedded in prose or a
non-JSON source is outside this scan. The Phase 46 release content scan adds the firmware-hash
and game-name rules and remains the wider gate. Every case prints one CONTROL line and the
file ends with one PASS line. Standard library only, run as python3 -I; nothing is written
inside the repository.
"""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
HOOK = ROOT / 'scripts' / 'hooks' / 'pre-commit'
WORKFLOWS = ROOT / '.github' / 'workflows'
READ_LIMIT = 8 * 1024 * 1024
BINARY_SNIFF = 8192
GIT_VARIABLES = ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_INDEX_FILE', 'GIT_OBJECT_DIRECTORY',
                 'GIT_ALTERNATE_OBJECT_DIRECTORIES')

# Composed from fragments so this file never matches its own scan and the evidence contract's
# path pattern; the real scan also skips this file by name.
LOCAL_DOT = '.' + 'local/'
LOCAL_RETAIL = 'local/' + 'retail'
OWNER_HOME = '/' + 'Users' + '/'
SHARED_HOME = '/' + 'home' + '/'
DRIVE_PATH = 'C:' + chr(92)
PATH_LITERALS = (LOCAL_DOT, LOCAL_RETAIL, OWNER_HOME, SHARED_HOME, DRIVE_PATH)

IDENTITY_KEYS = ('title', 'serial', 'disc_title', 'game_title', 'serial_number')
HASH_KEYS = ('disc_sha256', 'media_sha256', 'image_sha256')
IDENTITY_LITERALS = IDENTITY_KEYS + HASH_KEYS

# (path, class) -> the most literals that file may carry. Append-only: a match outside the
# permitted set fails, and every permitted path must still exist.
ALLOWLIST = {
    ('.gitignore', 'path'): frozenset({LOCAL_DOT}),
    ('scripts/hooks/pre-commit', 'path'): frozenset({LOCAL_DOT}),
    ('tools/disc_sweep.py', 'path'): frozenset({LOCAL_DOT, LOCAL_RETAIL}),
    ('tests/fixtures/sh4/holly_literals.json', 'identity'): frozenset({'title'}),
    ('tests/fixtures/sh4/outside_program_literals.json', 'identity'): frozenset({'title'}),
    ('tests/fixtures/sh4/paced_literals.json', 'identity'): frozenset({'title', 'image_sha256'}),
    ('tests/fixtures/sh4/dormant_equivalence.json', 'identity'): frozenset({'image_sha256'}),
    ('tests/fixtures/disc/rights.json', 'identity'): frozenset({'disc_sha256'}),
}
ALLOWLIST_PATHS = tuple(sorted({path for path, _ in ALLOWLIST}))
# These carry the patterns as literals; the real scan skips them and the planted sentinels
# prove the same rules below.
SCAN_EXCLUDED = {'tests/test_private_guard.py', 'tests/test_probe_sweep.py'}

FORBIDDEN_WORKFLOW = ('--bios', LOCAL_RETAIL, LOCAL_DOT)
PROBE_TOKEN = 'DREAMBLAST_ENABLE_RETAIL_PROBE'
PROBE_ALLOWED = (WORKFLOWS / 'check.yml',)

IDENTITY_PATTERN = re.compile(r'"(title|serial|disc_title|game_title|serial_number)"\s*:\s*"([^"]*)"')
HASH_PATTERN = re.compile(r'"(disc_sha256|media_sha256|image_sha256)"\s*:\s*"([0-9a-fA-F]+)"')
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def clean_environment():
    environment = os.environ.copy()
    for name in GIT_VARIABLES:
        environment.pop(name, None)
    return environment


def read_text(path):
    data = Path(path).read_bytes()
    return data[:READ_LIMIT].decode('utf-8', 'replace')


def is_binary(path):
    with open(path, 'rb') as stream:
        return b'\0' in stream.read(BINARY_SNIFF)


def path_hits(text):
    return {literal for literal in PATH_LITERALS if literal in text}


def identity_hits(text):
    hits = set()
    for match in IDENTITY_PATTERN.finditer(text):
        if match.group(2).strip():
            hits.add(match.group(1))
    for match in HASH_PATTERN.finditer(text):
        hits.add(match.group(1))
    return hits


def allowlist_errors(relative, kind, literals):
    permitted = ALLOWLIST.get((relative, kind))
    if permitted is None:
        return ['%s: %s %s' % (relative, kind, ','.join(sorted(literals)))]
    extra = literals - permitted
    return ['%s: %s %s not permitted' % (relative, kind, ','.join(sorted(extra)))] if extra else []


def tracked_files():
    done = subprocess.run(['git', '-C', str(ROOT), 'ls-files', '-z'], capture_output=True,
                          timeout=60, env=clean_environment())
    assert done.returncode == 0, done.stderr
    return [name.decode('utf-8') for name in done.stdout.split(b'\0') if name]


def tree_errors(files, kind):
    errors = []
    for relative in files:
        if relative in SCAN_EXCLUDED:
            continue
        full = ROOT / relative
        if not full.is_file() or is_binary(full):
            continue
        text = read_text(full)
        if kind == 'path':
            literals = path_hits(text)
        elif relative.endswith('.json'):
            literals = identity_hits(text)
        else:
            continue
        if literals:
            errors.extend(allowlist_errors(relative, kind, literals))
    return errors


def git(repo, *arguments, environment):
    return subprocess.run(['git', '-C', str(repo)] + list(arguments), capture_output=True,
                          text=True, timeout=60, env=environment)


def hook_case(temporary):
    repo = Path(temporary) / 'hook-repo'
    repo.mkdir()
    environment = clean_environment()
    assert git(repo, 'init', '-q', environment=environment).returncode == 0
    (repo / '.gitignore').write_text((ROOT / '.gitignore').read_text(encoding='utf-8'), encoding='utf-8')
    for relative in (LOCAL_DOT + 'retail', 'local/retail'):
        (repo / relative).mkdir(parents=True)
    (repo / LOCAL_DOT / 'retail' / 'index.tsv').write_text('index\n', encoding='utf-8')
    (repo / 'local' / 'retail' / 'disc-0001.json').write_text('{}\n', encoding='utf-8')
    clean = repo / 'src' / 'clean.c'
    clean.parent.mkdir()
    clean.write_text('int clean(void) { return 0; }\n', encoding='utf-8')
    refusal = 'belongs in the private planning repo or the ignored local/ directory'
    for name, relative in (('private-dot', LOCAL_DOT + 'retail/index.tsv'),
                           ('private-local', 'local/retail/disc-0001.json')):
        staged = git(repo, 'add', '-f', relative, environment=environment)
        assert staged.returncode == 0, staged.stderr
        done = subprocess.run(['sh', str(HOOK)], cwd=str(repo), capture_output=True, text=True,
                              timeout=30, env=environment)
        assert done.returncode == 1, (name, done.returncode, done.stderr)
        assert refusal in done.stderr, (name, done.stderr)
        control('hook-%s: a staged %s path exits 1 with the refusal text' % (name, relative.split('/')[0]))
        assert git(repo, 'reset', '-q', environment=environment).returncode == 0
    staged = git(repo, 'add', 'src/clean.c', environment=environment)
    assert staged.returncode == 0, staged.stderr
    done = subprocess.run(['sh', str(HOOK)], cwd=str(repo), capture_output=True, text=True,
                          timeout=30, env=environment)
    assert done.returncode == 0, (done.returncode, done.stderr)
    assert refusal not in done.stderr, done.stderr
    control('hook-clean: a staged src/clean.c exits 0')

    ignored = lambda relative: git(repo, 'check-ignore', '-q', relative, environment=environment).returncode == 0
    assert ignored(LOCAL_DOT + 'retail/index.tsv') and ignored('local/retail/index.tsv')
    control('ignore-private: check-ignore accepts both private paths')
    assert not ignored('src/clean.c')
    control('ignore-clean: check-ignore rejects src/clean.c')


def workflow_errors(paths):
    errors = []
    for path in paths:
        text = read_text(path)
        for token in FORBIDDEN_WORKFLOW:
            if token in text:
                errors.append((Path(path).name, token))
    return errors


def probe_errors(paths):
    errors = []
    for path in paths:
        if PROBE_TOKEN in read_text(path) and Path(path) not in PROBE_ALLOWED:
            errors.append((Path(path).name, PROBE_TOKEN))
    return errors


def workflow_case(temporary):
    workflows = sorted(WORKFLOWS.glob('*.yml'))
    assert workflows, 'no workflows to scan'
    assert workflow_errors(workflows) == [], workflow_errors(workflows)
    control('workflow-clean: no workflow names --bios, the retail path or the ignored directory')
    assert probe_errors(workflows) == [], probe_errors(workflows)
    control('workflow-probe: the retail-probe option is absent or confined to check.yml')
    planted = Path(temporary) / 'planted.yml'
    planted.write_text('jobs:\n  probe:\n    steps:\n      - run: driver --bios rom.bin\n', encoding='utf-8')
    assert workflow_errors([planted]) == [('planted.yml', '--bios')], workflow_errors([planted])
    planted_probe = Path(temporary) / 'planted-probe.yml'
    planted_probe.write_text('jobs:\n  probe:\n    env:\n      ' + PROBE_TOKEN + ': ON\n', encoding='utf-8')
    assert probe_errors([planted_probe]) == [('planted-probe.yml', PROBE_TOKEN)], probe_errors([planted_probe])
    control('workflow-mutation: a planted --bios and a planted probe option are refused')


def scan_case(temporary):
    sentinel = Path(temporary) / 'sentinel.txt'
    sentinel.write_text('owner media at ' + LOCAL_RETAIL + '/index.tsv\n', encoding='utf-8')
    assert path_hits(read_text(sentinel)) == {LOCAL_RETAIL}, path_hits(read_text(sentinel))
    control('scan-path: a planted owner media path is flagged')

    title = Path(temporary) / 'title.json'
    title.write_text('{"title": "A Retail Title"}\n', encoding='utf-8')
    assert identity_hits(read_text(title)) == {'title'}, identity_hits(read_text(title))
    assert allowlist_errors(str(title), 'identity', identity_hits(read_text(title)))
    control('scan-title: a planted title in an unlisted JSON file is flagged')

    serial = Path(temporary) / 'serial.json'
    serial.write_text('{"serial_' + 'number": "T-' + '12345N"}\n', encoding='utf-8')
    assert identity_hits(read_text(serial)) == {'serial_number'}, identity_hits(read_text(serial))
    control('scan-serial: a planted serial key is flagged')

    digest = Path(temporary) / 'hash.json'
    digest.write_text('{"disc_sha256": "' + 'a' * 64 + '"}\n', encoding='utf-8')
    assert identity_hits(read_text(digest)) == {'disc_sha256'}, identity_hits(read_text(digest))
    control('scan-hash: a planted media hash key is flagged')

    rights = 'tests/fixtures/disc/rights.json'
    found = identity_hits(read_text(ROOT / rights))
    assert found == {'disc_sha256'}, found
    assert allowlist_errors(rights, 'identity', found) == [], allowlist_errors(rights, 'identity', found)
    control('scan-allowlisted: the provenance fixture matches its permitted literals')


def allowlist_case(files):
    expected = {
        ('.gitignore', 'path'), ('scripts/hooks/pre-commit', 'path'), ('tools/disc_sweep.py', 'path'),
        ('tests/fixtures/sh4/holly_literals.json', 'identity'),
        ('tests/fixtures/sh4/outside_program_literals.json', 'identity'),
        ('tests/fixtures/sh4/paced_literals.json', 'identity'),
        ('tests/fixtures/sh4/dormant_equivalence.json', 'identity'),
        ('tests/fixtures/disc/rights.json', 'identity'),
    }
    assert set(ALLOWLIST) == expected, sorted(set(ALLOWLIST) ^ expected)
    control('allowlist-names: exactly the three rule files and five provenance fixtures')
    assert all((ROOT / path).exists() for path in ALLOWLIST_PATHS), 'an allowlist path is missing'
    control('allowlist-exists: every allowlist path still exists')
    assert allowlist_errors('tests/fixtures/sh4/holly_literals.json', 'identity', {'title', 'serial'})
    control('allowlist-new-literal: a new literal in an allowlisted file still fails')


try:
    with tempfile.TemporaryDirectory(prefix='dreamblast-private-guard-') as temporary:
        hook_case(temporary)
        workflow_case(temporary)
        scan_case(temporary)
        files = tracked_files()
        assert tree_errors(files, 'path') == [], tree_errors(files, 'path')
        control('tracked-tree-path: no tracked file carries an owner media path')
        assert tree_errors(files, 'identity') == [], tree_errors(files, 'identity')
        control('tracked-tree-identity: tracked JSON identity keys match the pinned allowlist')
        allowlist_case(files)
except AssertionError:
    raise
assert controls == 18, controls
print('PASS: private_guard controls=%d' % controls)
