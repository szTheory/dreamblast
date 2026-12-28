"""Evidence contract (portable): the control ledger validator and the public text are held to their rules.

Group ledger: sixteen counted controls on a synthetic JUnit report, ledger and CTestCustom.cmake in a temporary directory,
each refused with its own reason, after a matching pair is accepted; the committed ledger is checked against the committed
inventory and against its pinned digest and entry count, and eight further counted controls refuse a deleted entry, a
changed byte, a stale earlier pin and each malformed pin history.
Group public: every public file is scanned for decision, finding and requirement identifiers, roadmap wording,
planning-directory paths and home-directory paths; the video fixtures are scanned for frame-rate figures; the required phrases of the Phase 14 section and the README and
the inventory sentence and GD-ROM evidence claims are checked against their fixtures; five counted controls
on temporary copies are each refused. README and the current release notes must state the project version and only
the current release tag in asset names; two changed copies are refused, uncounted. The patterns are built from fragments, so this file never matches its own scan.
Group release: the release content scanner is held to its rules on temporary trees and asset sets, including the
firmware-hash and game-name shapes, one counted control per rule beside clean positives, the asset set is proven equal
to its SHA256SUMS in both directions with one counted control per refusal, and the public file set and the committed
motion fixture are accepted.
Standard library only; nothing is written inside the repository, and the release group starts the notes generator as a child process on temporary files outside the repository."""
import argparse
import copy
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import re
import runpy
import subprocess
import tarfile
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
MAX_FILE_BYTES = 8 * 1024 * 1024
EXPECTED_LEDGER_CONTROLS = 16
EXPECTED_PIN_CONTROLS = 8
EXPECTED_PUBLIC_CONTROLS = 5
EXPECTED_RELEASE_CONTROLS = 55
OBSERVATION_PHRASES = ('Gaming Mode', 'not observed')
PUBLIC_ROOTS = ('README.md', 'docs', 'CMakeLists.txt', '.github/workflows', 'cmake', 'include', 'loader', 'disc', 'src', 'tests', 'tools', 'scripts')
# The video fixtures carry no frame-rate figure: a rate in hertz or frames per second, a 50 or 60 range number, a window name or the phrase.
VIDEO_FIXTURES = ('tests/fixtures/sh4/video_literals.json', 'tests/fixtures/sh4/compiled_video.json',
                  'tests/fixtures/sh4/outside_video.json', 'tests/fixtures/sh4/outside_video_literals.json',
                  'tests/fixtures/sh4/outside_video_glyphs.json')
FRAME_RATE = re.compile(r'\b(?:50|59|60)(?:\.[0-9]+)?\s?(?:hz|fps)\b|\b(?:59|60)\.[0-9]+\b|divisor_window|frame[ _-]?rate|refresh[ _-]?rate', re.IGNORECASE)
HEADING = '## Phase 14 compiled paced journey evidence'
GD_HEADING = '## GD-ROM call surface'
GD_EVIDENCE = 'project-authored agreement, not hardware evidence'
SECTION_PHRASES = ['16, 64 and 256 retired instructions', 'not cycle-accurate', 'author-derived', 'no second independent',
                   'hardware timing', 'Holly', 'ASIC', 'VBlank', 'KOS', 'retail software', 'FPU', 'physical output', 'SH7091',
                   'hosted CI', 'portable tier', 'local-toolchain tier', 'instruction budget per frame', 'not wall time', 'unavailable']
README_PHRASES = ['TRAPA', 'RTE', 'TMU0', 'paced', 'portable tier', 'local-toolchain tier', 'instruction budget per frame']
INVENTORY = re.compile(r'The current required inventory contains ([0-9]+) suites: ([0-9]+) portable and ([0-9]+) local-toolchain\.')
# Fragment-built so that this file does not match what it forbids.
FORBIDDEN = re.compile('|'.join([
    r'\b[A-Z]{2,8}-' + r'[0-9]{2}\b',
    r'\bD-' + r'[0-9]{2}-[0-9]{2}\b',
    'crit' + 'erion',
    'addend' + 'um',
    r'[.]plan' + 'ning',
    '/(Users|home)' + '/',
]))

verification = runpy.run_path(str(ROOT / 'tools/verification.py'))
control_ledger_errors = verification['control_ledger_errors']
validate_controls = verification['validate_controls']
validate_ctest_custom = verification['validate_ctest_custom']
MARKER = verification['TRUNCATION_MARKER']
project_version = verification['project_version']
release_tag = verification['release_tag']
# A three-part 0.x version is a package version wherever it is written; an asset name carries the release tag.
PACKAGE_VERSION = re.compile(r'(?<![0-9.])0\.[0-9]+\.[0-9]+')
ASSET_TAG = re.compile(r'dreamblast-(?:player-|libretro-)?(v[0-9]+(?:\.[0-9]+)*)-')


def strict_json(text):
    def pairs(items):
        result = {}
        for key, value in items:
            assert key not in result, 'duplicate JSON key: ' + key
            result[key] = value
        return result
    return json.loads(text, object_pairs_hook=pairs)


def bounded_text(path):
    with open(path, 'rb') as stream:
        data = stream.read(MAX_FILE_BYTES + 1)
    assert len(data) <= MAX_FILE_BYTES, 'public file over its byte bound: ' + str(path)
    return data.decode('utf-8', errors='replace')


# ---- ledger group ----------------------------------------------------------------------------
POLICY = {'schema': 2, 'required': ['alpha', 'beta'], 'portable': ['alpha'], 'local_toolchain': ['beta']}
LEDGER = {'schema': 1, 'entries': [
    {'suite': 'alpha', 'tiers': ['portable', 'full'], 'line': 'CONTROL first reason=stop:alpha-one pc=0x00000010'},
    {'suite': 'alpha', 'tiers': ['portable', 'full'], 'line': 'PASS: alpha controls=2/2'},
    {'suite': 'beta', 'tiers': ['full'], 'line': 'CONTROL second reason=mismatch:beta observed=0x00000002'},
]}
GOOD_OUTPUT = {'alpha': 'noise\nCONTROL first reason=stop:alpha-one pc=0x00000010\nPASS: alpha controls=2/2\n',
               'beta': 'CONTROL second reason=mismatch:beta observed=0x00000002\n'}


def write_junit(path, outputs):
    cases = ''.join('<testcase name="%s" status="run" time="0.01"><system-out>%s</system-out></testcase>' % (name, text.replace('&', '&amp;').replace('<', '&lt;'))
                    for name, text in outputs.items())
    Path(path).write_text('<testsuite tests="%d" failures="0" errors="0" disabled="0" skipped="0">%s</testsuite>' % (len(outputs), cases), encoding='utf-8')


def refused(label, fragment, errors):
    assert errors, 'control accepted: ' + label
    assert any(fragment in error for error in errors), 'control %s refused for the wrong reason: %s' % (label, errors)
    print('CONTROL %s refused: %s' % (label, errors[0][:96]))
    return 1


def ledger_group():
    with tempfile.TemporaryDirectory(prefix='dreamblast-evidence-') as scratch:
        junit = Path(scratch) / 'ctest.xml'

        def run(outputs, ledger=LEDGER, names=None, tier='full'):
            write_junit(junit, outputs)
            return control_ledger_errors(junit, ledger, list(outputs) if names is None else names, tier, POLICY)

        # Positive shapes first, so every control below fails for its one named reason.
        assert run(GOOD_OUTPUT) == [], run(GOOD_OUTPUT)
        assert run({'alpha': GOOD_OUTPUT['alpha']}, tier='portable') == [], 'portable tier applies only portable entries'
        write_junit(junit, GOOD_OUTPUT)
        assert validate_controls(junit, LEDGER, ['alpha', 'beta'], 'full', POLICY) == 3
        controls = 0
        controls += refused('missing-line', 'occurs 0 times', run({**GOOD_OUTPUT, 'alpha': 'noise\nPASS: alpha controls=2/2\n'}))
        controls += refused('duplicate-line', 'occurs 2 times', run({**GOOD_OUTPUT, 'alpha': GOOD_OUTPUT['alpha'] + 'PASS: alpha controls=2/2\n'}))
        controls += refused('changed-reason', 'occurs 0 times', run({**GOOD_OUTPUT, 'alpha': GOOD_OUTPUT['alpha'].replace('alpha-one', 'alpha-two')}))
        controls += refused('truncation-marker', 'truncated', run({**GOOD_OUTPUT, 'alpha': GOOD_OUTPUT['alpha'] + '[' + MARKER + ' since it exceeds the threshold.]\n'}))
        controls += refused('empty-output', 'empty', run({**GOOD_OUTPUT, 'beta': ''}))
        controls += refused('suite-absent-from-run', 'absent from the run', run({'alpha': GOOD_OUTPUT['alpha']}, tier='full'))
        local_in_portable = copy.deepcopy(LEDGER)
        local_in_portable['entries'][2]['tiers'] = ['portable', 'full']
        controls += refused('local-suite-in-portable-tier', 'full tier only', run(GOOD_OUTPUT, ledger=local_in_portable))
        unknown_tier = copy.deepcopy(LEDGER)
        unknown_tier['entries'][0]['tiers'] = ['portable', 'full', 'nightly']
        controls += refused('unknown-tier-name', 'tiers must be', run(GOOD_OUTPUT, ledger=unknown_tier))
        # The stated rule is an exact whole line: extra text on either side of a control line is not that line.
        controls += refused('line-extended-by-extra-text', 'occurs 0 times',
                            run({**GOOD_OUTPUT, 'alpha': GOOD_OUTPUT['alpha'].replace('alpha-one pc=0x00000010', 'alpha-one pc=0x00000010 and more')}))
        controls += refused('line-preceded-by-extra-text', 'occurs 0 times',
                            run({**GOOD_OUTPUT, 'alpha': GOOD_OUTPUT['alpha'].replace('PASS: alpha', 'not PASS: alpha')}))
        # Entry rules that no other control reaches first: each entry must name full, with distinct names, and one line.
        portable_only = copy.deepcopy(LEDGER)
        portable_only['entries'][0]['tiers'] = ['portable']
        controls += refused('entry-without-the-full-tier', 'includes full', run(GOOD_OUTPUT, ledger=portable_only))
        repeated_tier = copy.deepcopy(LEDGER)
        repeated_tier['entries'][0]['tiers'] = ['full', 'full']
        controls += refused('tier-named-twice', 'tiers must be', run(GOOD_OUTPUT, ledger=repeated_tier))
        two_lines = copy.deepcopy(LEDGER)
        two_lines['entries'][0]['line'] = 'CONTROL first reason=stop:alpha-one pc=0x00000010\nPASS: alpha controls=2/2'
        controls += refused('two-lines-in-one-entry', 'one-line control text', run(GOOD_OUTPUT, ledger=two_lines))
        # A suite that has output in the report but was not part of the run is absent from the run.
        write_junit(junit, GOOD_OUTPUT)
        controls += refused('suite-reported-but-not-run', 'absent from the run',
                            control_ledger_errors(junit, LEDGER, ['alpha'], 'full', POLICY))
        assert validate_controls(junit, LEDGER, ['alpha', 'beta'], 'portable', POLICY) == 2, 'only the portable entries apply to the portable tier'
        custom = Path(scratch) / 'CTestCustom.cmake'
        passed, failed = 'set(CTEST_CUSTOM_MAXIMUM_PASSED_TEST_OUTPUT_SIZE %d)\n', 'set(CTEST_CUSTOM_MAXIMUM_FAILED_TEST_OUTPUT_SIZE %d)\n'

        def cap_refused(label, text):
            custom.write_text(text, encoding='utf-8')
            try:
                validate_ctest_custom(custom)
            except ValueError as error:
                assert 'would be truncated' in str(error), (label, error)
                print('CONTROL %s refused: %s' % (label, str(error)[:96]))
                return 1
            raise AssertionError('control accepted: ' + label)
        controls += cap_refused('only-the-passed-cap-raised', passed % 262144 + failed % 1024)
        controls += cap_refused('cap-lowered-after-it-was-raised', passed % 262144 + failed % 262144 + passed % 1024)
        custom.write_text(passed % 1024 + passed % 262144 + failed % 262144, encoding='utf-8')
        assert validate_ctest_custom(custom) == 262144, 'a later set() replaces an earlier one, so the last value decides'
        assert controls == EXPECTED_LEDGER_CONTROLS, 'ran %d ledger controls, expected %d' % (controls, EXPECTED_LEDGER_CONTROLS)
        # Uncounted: schema shapes, the raising wrapper and the output cap are also refused.
        duplicate_entry = copy.deepcopy(LEDGER)
        duplicate_entry['entries'].append(dict(duplicate_entry['entries'][0]))
        assert any('duplicate ledger entry' in error for error in run(GOOD_OUTPUT, ledger=duplicate_entry))
        foreign_suite = copy.deepcopy(LEDGER)
        foreign_suite['entries'][0]['suite'] = 'gamma'
        assert any('not in the required inventory' in error for error in run(GOOD_OUTPUT, ledger=foreign_suite))
        assert any('schema must be 1' in error for error in run(GOOD_OUTPUT, ledger={'schema': 2, 'entries': LEDGER['entries']}))
        try:
            write_junit(junit, {**GOOD_OUTPUT, 'beta': ''})
            validate_controls(junit, LEDGER, ['alpha', 'beta'], 'full', POLICY)
        except ValueError as error:
            assert 'empty' in str(error)
        else:
            raise AssertionError('validate_controls accepted an empty output')
        for text in ('', 'set(CTEST_CUSTOM_MAXIMUM_PASSED_TEST_OUTPUT_SIZE 1024)\nset(CTEST_CUSTOM_MAXIMUM_FAILED_TEST_OUTPUT_SIZE 262144)\n'):
            custom.write_text(text, encoding='utf-8')
            try:
                validate_ctest_custom(custom)
            except ValueError as error:
                assert 'would be truncated' in str(error)
            else:
                raise AssertionError('a build directory without the raised output cap was accepted')
        try:
            validate_ctest_custom(Path(scratch) / 'absent.cmake')
        except ValueError as error:
            assert 'would be truncated' in str(error)
        else:
            raise AssertionError('a missing CTestCustom.cmake was accepted')
        custom.write_text('set(CTEST_CUSTOM_MAXIMUM_PASSED_TEST_OUTPUT_SIZE 262144)\nset(CTEST_CUSTOM_MAXIMUM_FAILED_TEST_OUTPUT_SIZE 262144)\n', encoding='utf-8')
        assert validate_ctest_custom(custom) == 262144
    # The committed ledger is structurally valid against the committed inventory: only the run-dependent errors remain.
    policy = strict_json((ROOT / 'tests/required-suites.json').read_text(encoding='utf-8'))
    committed = strict_json((ROOT / 'tests/required-controls.json').read_text(encoding='utf-8'))
    with tempfile.TemporaryDirectory(prefix='dreamblast-evidence-') as scratch:
        junit = Path(scratch) / 'ctest.xml'
        write_junit(junit, {name: 'x' for name in policy['required']})
        structural = [error for error in control_ledger_errors(junit, committed, policy['required'], 'full', policy)
                      if 'occurs' not in error]
        assert structural == [], structural
    pin_group()
    return controls


def pin_refused(label, word, action):
    """One pin control: the action must raise the pin error with its own reason word. The printed line holds the label only."""
    try:
        action()
    except ValueError as error:
        assert str(error).startswith('control ledger pin: ' + word), 'control %s refused for the wrong reason: %s' % (label, error)
        print('CONTROL %s refused' % label)
        return 1
    raise AssertionError('control accepted: ' + label)


def pin_group():
    """The committed ledger bytes and entry count match the last pin element; every refusal branch has one named control."""
    assert 'validate_ledger_pin' in verification and 'LEDGER_PINS' in verification, 'tools/verification.py has no ledger pin'
    validate_ledger_pin = verification['validate_ledger_pin']
    pins = verification['LEDGER_PINS']
    raw = (ROOT / 'tests/required-controls.json').read_bytes()
    committed = strict_json(raw.decode('utf-8'))
    count = len(committed['entries'])
    digest = hashlib.sha256(raw).hexdigest()
    assert validate_ledger_pin(raw, committed) == pins[-1][0] == digest, 'the committed ledger differs from the last pin element'
    assert pins[-1][1] == count, 'the committed entry count differs from the last pin element'
    controls = 0
    shorter = copy.deepcopy(committed)
    del shorter['entries'][0]
    controls += pin_refused('pin-deleted-entry', 'digest', lambda: validate_ledger_pin(json.dumps(shorter).encode('utf-8'), shorter))
    changed = raw.replace(b'\n', b' ', 1)
    assert changed != raw and len(changed) == len(raw)
    controls += pin_refused('pin-changed-byte', 'digest', lambda: validate_ledger_pin(changed, committed))
    earlier = ((digest, count, 'earlier'), (hashlib.sha256(b'later').hexdigest(), count + 1, 'later'))
    controls += pin_refused('pin-stale-earlier', 'digest', lambda: validate_ledger_pin(raw, committed, earlier))
    controls += pin_refused('pin-wrong-count', 'entry count', lambda: validate_ledger_pin(raw, committed, ((digest, count + 1, 'reason'),)))
    controls += pin_refused('pin-empty-history', 'history', lambda: validate_ledger_pin(raw, committed, ()))
    controls += pin_refused('pin-empty-reason', 'history', lambda: validate_ledger_pin(raw, committed, ((digest, count, ''),)))
    controls += pin_refused('pin-malformed-digest', 'history', lambda: validate_ledger_pin(raw, committed, ((digest[:63], count, 'reason'),)))
    controls += pin_refused('pin-nonpositive-count', 'history', lambda: validate_ledger_pin(raw, committed, ((digest, 0, 'reason'),)))
    # Uncounted: the other malformed shapes of a history element are refused for the same reason word.
    for element in ((digest.upper(), count, 'reason'), (digest, -1, 'reason'), (digest, True, 'reason'), (digest, '1', 'reason'),
                    (digest, count, None), (digest, count), [digest, count, 'reason', 'extra']):
        try:
            validate_ledger_pin(raw, committed, (element,))
        except ValueError as error:
            assert str(error).startswith('control ledger pin: history'), error
        else:
            raise AssertionError('a malformed pin element was accepted')
    assert controls == EXPECTED_PIN_CONTROLS, 'ran %d pin controls, expected %d' % (controls, EXPECTED_PIN_CONTROLS)
    return controls


# ---- public group ----------------------------------------------------------------------------
def public_files(root):
    """Every file a reader of the repository sees: the whole docs directory, not only the verification page."""
    paths = set()
    for relative in PUBLIC_ROOTS:
        candidate = Path(root) / relative
        if candidate.is_file():
            paths.add(candidate)
        elif candidate.is_dir():
            paths.update(path for path in candidate.rglob('*') if path.is_file())
    return [path for path in sorted(paths) if '__pycache__' not in path.parts and path.suffix != '.pyc' and path.name != '.DS_Store']


def scan(paths):
    hits = []
    for path in paths:
        for number, line in enumerate(bounded_text(path).splitlines(), 1):
            if FORBIDDEN.search(line):
                hits.append((str(path), number))
    return hits


def scan_frame_rate(paths):
    hits = []
    for path in paths:
        for number, line in enumerate(bounded_text(path).splitlines(), 1):
            if FRAME_RATE.search(line):
                hits.append((str(path), number))
    return hits


def check_phrases(docs_text, readme_text):
    assert docs_text.count(HEADING) == 1, 'the Phase 14 heading must appear exactly once'
    section = docs_text[docs_text.index(HEADING):]
    missing = [phrase for phrase in SECTION_PHRASES if phrase not in section]
    assert not missing, 'the Phase 14 section lacks: ' + ', '.join(missing)
    absent = [phrase for phrase in README_PHRASES if phrase not in readme_text]
    assert not absent, 'README lacks: ' + ', '.join(absent)


def gd_evidence_errors(docs_text, commit):
    if docs_text.count(GD_HEADING) != 1:
        return ['GD-ROM heading']
    section = docs_text.split(GD_HEADING, 1)[1].split('\n## ', 1)[0]
    errors = []
    if GD_EVIDENCE not in ' '.join(section.split()):
        errors.append('evidence scope')
    if not re.search(r'/tree/' + re.escape(commit) + r'(?=[/)])', section):
        errors.append('KallistiOS revision')
    return errors


def check_inventory(docs_text, policy):
    found = INVENTORY.findall(docs_text)
    expected = (str(len(policy['required'])), str(len(policy['portable'])), str(len(policy['local_toolchain'])))
    assert found == [expected], 'inventory sentence %s differs from tests/required-suites.json %s' % (found, expected)


ES_DE = 'docs/player/ES-DE.md'


def version_errors(version, tag, documents):
    """Where a document does not state the project version, states another one or names another release's asset."""
    errors = []
    for name, text in documents:
        stated = PACKAGE_VERSION.findall(text)
        # The ES-DE guide names the player directory of the release and no package version.
        if name != ES_DE and version not in stated:
            errors.append(name + ' does not state the project version')
        errors += ['%s states another version: %s' % (name, other) for other in sorted(set(stated) - {version})]
        errors += ['%s names an asset of another release: %s' % (name, other)
                   for other in sorted(set(ASSET_TAG.findall(text)) - {tag})]
    return errors


def observation_errors(notes_text):
    """Where the reviewed notes drop an observation phrase that must survive editing."""
    return [phrase for phrase in OBSERVATION_PHRASES if phrase not in notes_text]


def check_versions(readme_text):
    version, tag = project_version(ROOT), release_tag(ROOT)
    notes = 'docs/releases/%s.md' % tag
    documents = [('README.md', readme_text), (notes, bounded_text(ROOT / notes)), (ES_DE, bounded_text(ROOT / ES_DE))]
    errors = version_errors(version, tag, documents)
    assert not errors, 'written version differs: ' + '; '.join(errors)
    notes_text = documents[1][1]
    missing = observation_errors(notes_text)
    assert not missing, notes + ' lacks the observation phrase: ' + ', '.join(missing)
    changed = notes_text.replace('Gaming Mode', 'Gaming Console', 1)
    assert changed != notes_text, notes + ' holds nothing to change for the observation control'
    assert observation_errors(changed), 'a copy of ' + notes + ' without the observation phrase was accepted'
    for name, text in documents:
        changes = [('-%s-linux' % tag, '-v0.999-linux')]
        if name != ES_DE:
            changes.append((version, '0.999.0'))
        for old, new in changes:
            changed = text.replace(old, new, 1)
            assert changed != text, name + ' holds nothing to change for the control'
            assert version_errors(version, tag, [(name, changed)]), 'a changed copy of %s was accepted' % name


def public_group():
    paths = public_files(ROOT)
    assert len(paths) >= 50, 'the public file set is too small to be the repository'
    policy = strict_json((ROOT / 'tests/required-suites.json').read_text(encoding='utf-8'))
    docs_text = bounded_text(ROOT / 'docs/verification.md')
    readme_text = bounded_text(ROOT / 'README.md')
    hits = scan(paths)
    assert not hits, 'forbidden identifier, wording or path in public files: %s' % hits[:5]
    fixtures = [ROOT / relative for relative in VIDEO_FIXTURES]
    rates = scan_frame_rate(fixtures)
    assert not rates, 'frame-rate figure in a public video fixture: %s' % rates[:5]
    check_phrases(docs_text, readme_text)
    check_inventory(docs_text, policy)
    check_versions(readme_text)
    gd_abi = strict_json(bounded_text(ROOT / 'tests/fixtures/disc/gd_abi.json'))
    commit = gd_abi['commit']
    errors = gd_evidence_errors(docs_text, commit)
    assert not errors, 'GD-ROM guide lacks ' + ', '.join(errors)
    print('PUBLIC-FILES scanned=%d' % len(paths))
    controls = 0
    with tempfile.TemporaryDirectory(prefix='dreamblast-public-') as scratch:
        copy_root = Path(scratch)
        sample = copy_root / 'tools/sample.py'
        sample.parent.mkdir()
        sample.write_text('# a clean public file\n', encoding='utf-8')
        assert scan([sample]) == [], 'the clean sample must pass before the control'
        sample.write_text('# review ' + 'WR' + '-01 is a planning identifier\n', encoding='utf-8')
        found = scan([sample])
        assert found == [(str(sample), 1)], 'an injected identifier was not found'
        print('CONTROL injected-identifier refused: %s:%d' % (Path(found[0][0]).name, found[0][1]))
        controls += 1
        sample.write_text('{"window": [59.5, 60.5]}\n', encoding='utf-8')
        found = scan_frame_rate([sample])
        assert found == [(str(sample), 1)], 'an injected frame-rate figure was not found'
        sample.write_text('{"model_frame_retired": 3336667}\n', encoding='utf-8')
        assert scan_frame_rate([sample]) == [], 'a retired count was taken for a frame-rate figure'
        print('CONTROL injected-frame-rate refused: %s:%d' % (Path(found[0][0]).name, found[0][1]))
        controls += 1
        try:
            check_phrases(docs_text.replace('not cycle-accurate', 'cycle accurate', 1), readme_text)
        except AssertionError as error:
            assert 'lacks' in str(error) and 'not cycle-accurate' in str(error)
            print('CONTROL removed-required-phrase refused: ' + str(error)[:96])
            controls += 1
        else:
            raise AssertionError('a removed required phrase was accepted')
        wrong = docs_text.replace(' contains %d suites: ' % len(policy['required']), ' contains %d suites: ' % (len(policy['required']) + 1), 1)
        assert wrong != docs_text
        try:
            check_inventory(wrong, policy)
        except AssertionError as error:
            assert 'inventory sentence' in str(error)
            print('CONTROL wrong-inventory-number refused: ' + str(error)[:96])
            controls += 1
        else:
            raise AssertionError('a wrong inventory number was accepted')
        scope_pattern = r'\s+'.join(map(re.escape, GD_EVIDENCE.split()))
        scope_changed = re.sub(scope_pattern, 'hardware accuracy demonstrated', docs_text)
        assert gd_evidence_errors(scope_changed, commit) == ['evidence scope']
        wrong_commit = docs_text.replace('/tree/' + commit, '/tree/' + '0' * 40)
        assert gd_evidence_errors(wrong_commit, commit) == ['KallistiOS revision']
        print('CONTROL gd-evidence refused: missing evidence scope or pinned source revision')
        controls += 1
    assert controls == EXPECTED_PUBLIC_CONTROLS, 'ran %d public controls, expected %d' % (controls, EXPECTED_PUBLIC_CONTROLS)
    return controls


# ---- release group ---------------------------------------------------------------------------
TAG = 'v9.8'
LIBRARY = 'dreamblast-%s-linux-x86_64.tar.gz' % TAG
PLAYER = 'dreamblast-player-%s-linux-x86_64.tar.gz' % TAG
LIBRETRO = 'dreamblast-libretro-%s-prerelease-linux-x86_64.tar.gz' % TAG
ELF, AR = b'\x7fELF\x02\x01\x01\x00' + bytes(64), b'!<arch>\n\x00' + bytes(64)


def archive(members):
    """A gzip tar in memory. A value is file bytes, or a tar type code (itself bytes) for a member that carries none."""
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode='w:gz') as tar:
        for name, value in members:
            info = tarfile.TarInfo(name)
            if value not in (tarfile.DIRTYPE, tarfile.SYMTYPE, tarfile.LNKTYPE, tarfile.FIFOTYPE):
                info.size = len(value)
                tar.addfile(info, io.BytesIO(value))
            else:
                info.type, info.linkname = value, 'target'
                tar.addfile(info)
    return buffer.getvalue()


def raw_tar(members, **header):
    """An uncompressed tar of regular files; header fields are set on every member."""
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode='w', format=tarfile.PAX_FORMAT) as tar:
        for name, value in members:
            info = tarfile.TarInfo(name)
            info.size = len(value)
            for field, setting in header.items():
                setattr(info, field, setting)
            tar.addfile(info, io.BytesIO(value))
    return buffer.getvalue()


def asset_set(motion):
    player = 'dreamblast-player-%s-linux-x86_64/' % TAG
    return {
        LIBRARY: archive([('BUILD-INFO.txt', b'commit=0\n'), ('bin/', tarfile.DIRTYPE), ('bin/dreamblast-disc-boot', ELF),
                          ('lib/libdreamblast_core.a', AR), ('lib/libdreamblast_disc.a', AR), ('lib/libdreamblast_elf.a', AR)]),
        PLAYER: archive([(player, tarfile.DIRTYPE), (player + 'README.md', b'clean\n'), (player + 'dreamblast-player', ELF)]),
        LIBRETRO: archive([('dreamblast_libretro.so', ELF), ('test-motion.bin', motion)]),
        'BOOT-SCOPE.md': b'clean\n',
    }


def write_assets(root, files, sums=None):
    root.mkdir()
    for name, data in files.items():
        (root / name).write_bytes(data)
    listed = files if sums is None else sums
    (root / 'SHA256SUMS').write_text(''.join('%s  %s\n' % (hashlib.sha256(data).hexdigest(), name)
                                             for name, data in listed.items()), encoding='utf-8')


def release_group():
    scanner = runpy.run_path(str(ROOT / 'tools/release_scan.py'))
    scan_tree, scan_artifacts = scanner['scan_tree'], scanner['scan_artifacts']
    checker = runpy.run_path(str(ROOT / 'tools/release/check_assets.py'))
    check_assets = checker['check']
    motion = (ROOT / 'tests/fixtures/sh4/compiled_motion.bin').read_bytes()
    controls = []
    hardware = b'SEGA ' + b'SEGAKATANA '
    sentence = 'Produced By or Under ' + 'License From SEGA Enterprises, LTD.'
    with tempfile.TemporaryDirectory(prefix='dreamblast-release-') as scratch:
        scratch = Path(scratch)
        serial = [0]

        def tree(files, source_tree=False):
            serial[0] += 1
            root = scratch / ('tree%d' % serial[0])
            for name, data in files.items():
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_bytes(data)
            return scan_tree(root, source_tree=source_tree)

        def assets(files, sums=None):
            serial[0] += 1
            write_assets(scratch / ('assets%d' % serial[0]), files, sums)
            return scan_artifacts(scratch / ('assets%d' % serial[0]))

        def sums_text(files):
            return ''.join('%s  %s\n' % (hashlib.sha256(data).hexdigest(), name) for name, data in files.items())

        def set_check(files, sums=None, mutate=None):
            """An asset directory and its checksum file, optionally altered after the sums are written."""
            serial[0] += 1
            root = scratch / ('set%d' % serial[0])
            root.mkdir()
            for name, data in files.items():
                (root / name).write_bytes(data)
            (root / 'SHA256SUMS').write_text(sums_text(files) if sums is None else sums, encoding='utf-8')
            if mutate is not None:
                mutate(root)
            return check_assets(root)

        def set_refused(label, reason, findings):
            assert findings, 'control accepted: asset-' + label
            assert [found for found, _ in findings] == [reason], 'control asset-%s refused for the wrong reason: %s' % (label, findings)
            print('CONTROL asset-%s refused' % label)
            controls.append('asset-' + label)

        def refused_as(label, reason, findings):
            assert findings, 'control accepted: scan-' + label
            assert {found for found, _ in findings} == {reason}, 'control scan-%s refused for the wrong reason: %s' % (label, findings)
            print('CONTROL scan-%s refused' % label)
            controls.append(label)

        # Positives first, so every control below fails for its one named reason. The bare hardware id, a source
        # regex for a home path and the fixture at its listed path are all clean.
        clean = {'src/a.c': b'"' + hardware + b'"\n', 'docs/n.md': b'a clean file, /' + b'home/<user> and SEGA\n',
                 'tests/fixtures/sh4/compiled_motion.bin': motion, 'big.txt': b' ' * 0x20 + hardware + b'x' * 0x8000}
        assert tree(clean) == [], tree(clean)
        assert assets(asset_set(motion)) == [], assets(asset_set(motion))

        refused_as('license_text', 'license_text', tree({'a.txt': sentence.encode()}))
        refused_as('boot_sector_signature', 'boot_sector_signature', tree({'ip.dat': hardware + bytes(0x8000 - len(hardware))}))
        # Uncounted: the raw-sector offset is the same rule.
        assert tree({'ip.dat': bytes(16) + hardware + bytes(0x8000)}) == [('boot_sector_signature', 'ip.dat')]
        refused_as('firmware_name', 'firmware_name', tree({'x/DC_Boot.bin': b'text\n'}))
        for name in ('dc_flash.bin', 'dc_bios.bin', 'dc_nvmem.bin'):
            assert tree({name: b'text\n'}) == [('firmware_name', name)]
        refused_as('firmware_size-boot', 'firmware_size', tree({'a.dat': bytes(2097152)}))
        refused_as('firmware_size-flash', 'firmware_size', tree({'a.dat': bytes(131072)}))
        # The two data shapes the public bundle must never carry, planted as synthetic values built from fragments.
        refused_as('firmware_hash', 'firmware_hash',
                   tree({'a.json': ('{"bios_' + 'sha256": "' + 'a' * 64 + '"}\n').encode()}))
        refused_as('firmware_hash-yaml', 'firmware_hash',
                   tree({'a.md': ('bios_' + 'sha256: ' + 'a' * 64 + '\n').encode()}))
        refused_as('firmware_hash-space-key', 'firmware_hash',
                   tree({'a.json': ('{"bios ' + 'sha256": "' + 'a' * 64 + '"}\n').encode()}))
        refused_as('firmware_hash-prefixed', 'firmware_hash',
                   tree({'a.json': ('{"bios_' + 'sha256": "sha256:' + 'a' * 64 + '"}\n').encode()}))
        refused_as('firmware_hash-rom-key', 'firmware_hash',
                   tree({'a.json': ('{"rom_' + 'sha256": "' + 'a' * 64 + '"}\n').encode()}))
        refused_as('firmware_hash-image-img', 'firmware_hash',
                   tree({'a.md': ('dc_' + 'boot.img ' + 'a' * 64 + '\n').encode()}))
        refused_as('game_name', 'game_name',
                   tree({'a.json': ('{"game_' + 'title": "A Synthetic Title"}\n').encode()}))
        # Uncounted: the documented key list is exact, so a bare title or name key is out of scope.
        assert tree({'a.json': b'{"title": "A Synthetic Title"}\n'}) == []
        assert tree({'a.json': b'{"name": "A Synthetic Title"}\n'}) == []
        # Uncounted: keyed rules, so a lane value and a disc digest stay clean, and an image name without a digest does too.
        assert tree({'a.json': ('{"lane": "serial", "disc_' + 'sha256": "' + 'b' * 64 + '"}\n').encode()}) == []
        assert tree({'a.md': b'bios.bin and flash.bin, no digest here\n'}) == []
        # Uncounted: a word that only ends in boot is not a firmware image name.
        assert tree({'a.md': ('bootstrap.bin and reboot.bin ' + 'a' * 64 + '\n').encode()}) == []
        refused_as('disc_media', 'disc_media', tree({'a.GDI': b'1\n'}))
        for suffix in ('.cdi', '.chd', '.iso', '.cue'):
            assert tree({'a' + suffix: b'1\n'}) == [('disc_media', 'a' + suffix)]
        refused_as('unlisted_binary', 'unlisted_binary', tree({'a.dat': b'\x00\x01'}))
        refused_as('digest_mismatch', 'digest_mismatch', tree({'tests/fixtures/sh4/compiled_motion.bin': motion + b'\x00'}))
        locators = {'repository-name': 'dreamblast-' + 'planning', 'directory-name': '.plan' + 'ning',
                    'setup-script': 'setup-plan' + 'ning.sh', 'commit-script': 'planning-' + 'commit.sh',
                    'agents-file': 'AGENTS' + '.md', 'claude-file': 'CLAUDE' + '.md', 'editor-directory': '.clau' + 'de/'}
        for label, text in locators.items():
            refused_as('private_locator-' + label, 'private_locator', tree({'a.md': ('see %s here\n' % text).encode()}))
        refused_as('home_path', 'home_path', tree({'a.md': ('/' + 'Users/someone/x\n').encode()}))
        refused_as('home_path-non-ascii', 'home_path', tree({'a.md': ('/' + 'Users/\u00e9lise/x\n').encode()}))
        refused_as('home_path-root', 'home_path', tree({'a.md': ('at /' + 'root/x\n').encode()}))
        # Uncounted: a directory that only ends in the same word, or a placeholder, is no home path.
        assert tree({'a.md': ('build/' + 'root/x and /' + 'home/<user> and `/' + 'Users/`\n').encode()}) == []
        refused_as('home_path-temporary', 'home_path', tree({'a.md': ('/private/var/' + 'folders/ab/x\n').encode()}))
        refused_as('credential-token', 'credential', tree({'a.md': ('ghp_' + 'A' * 36 + '\n').encode()}))
        refused_as('credential-private-key', 'credential', tree({'a.md': ('-----BEGIN ' + 'RSA PRIVATE KEY-----\n').encode()}))
        # Current token shapes, one control each, built from fragments. The snapshot builder's pattern refuses them too.
        snapshot_builder = bounded_text(ROOT / 'tools/release/public-snapshot.sh')
        snapshot_pattern = re.search(r"^CRED_RE='([^']+)'$", snapshot_builder, re.MULTILINE).group(1)
        body = 'Ab1_-' * 8
        tokens = {'anthropic': 'sk-' + 'ant-api03-' + body, 'openai-project': 'sk-' + 'proj-' + body,
                  'openai-service': 'sk-' + 'svcacct-' + body, 'github-oauth': 'gh' + 'o_' + 'A' * 36,
                  'github-user': 'gh' + 'u_' + 'A' * 36, 'github-server': 'gh' + 's_' + 'A' * 36,
                  'github-refresh': 'gh' + 'r_' + 'A' * 36, 'aws-temporary': 'AS' + 'IA' + 'A' * 16,
                  'slack': 'xo' + 'xb-' + '1' * 12, 'google': 'AI' + 'za' + 'A' * 35}
        for label, token in tokens.items():
            refused_as('credential-' + label, 'credential', tree({'a.md': (token + '\n').encode()}))
            assert re.search(snapshot_pattern, token), 'the snapshot builder pattern misses ' + label
        # Uncounted: a binary's raw bytes get the text rules too, and only the locator rule bends for the source tree.
        assert ('license_text', 'a.dat') in tree({'a.dat': b'\x00' + sentence.encode()})
        excluded = {'AGENTS' + '.md': ('see .plan' + 'ning\n').encode(), '.gitignore': ('/.plan' + 'ning\n').encode()}
        assert tree(excluded, source_tree=True) == [], tree(excluded, source_tree=True)
        assert {reason for reason, _ in tree(excluded)} == {'private_locator'}
        assert tree({'AGENTS' + '.md': sentence.encode()}, source_tree=True) == [('license_text', 'AGENTS' + '.md')]

        refused_as('unexpected_asset', 'unexpected_asset', assets(dict(asset_set(motion), **{'notes.txt': b'x\n'})))
        refused_as('unexpected_asset-unlisted', 'unexpected_asset',
                   assets(asset_set(motion), {name: data for name, data in asset_set(motion).items() if name != PLAYER}))
        serial[0] += 1
        changed = scratch / 'changed'
        write_assets(changed, asset_set(motion))
        (changed / 'BOOT-SCOPE.md').write_bytes(b'cleaN\n')
        refused_as('checksum_mismatch', 'checksum_mismatch', scan_artifacts(changed))
        missing = asset_set(motion)
        del missing[PLAYER]
        refused_as('missing_asset', 'missing_asset', assets(missing))
        refused_as('unsafe_member', 'unsafe_member', assets(dict(asset_set(motion), **{LIBRETRO: archive([('../escape', b'x')])})))
        for member in (('/absolute', b'x'), ('link', tarfile.SYMTYPE), ('hard', tarfile.LNKTYPE), ('pipe', tarfile.FIFOTYPE)):
            found = assets(dict(asset_set(motion), **{LIBRETRO: archive([member])}))
            assert [reason for reason, _ in found] == ['unsafe_member'], (member, found)
        # Uncounted: members are scanned, a nested archive is a binary, and build outputs pass by name and magic only.
        nested = dict(asset_set(motion), **{LIBRETRO: archive([('inner.tar.gz', archive([('a', b'x')])),
                                                               ('dreamblast_libretro.so', b'\x00not an object')])})
        assert assets(nested) == [('unlisted_binary', LIBRETRO + '!inner.tar.gz'),
                                  ('unlisted_binary', LIBRETRO + '!dreamblast_libretro.so')], assets(nested)
        leaking = dict(asset_set(motion), **{LIBRETRO: archive([('RUNBOOK.md', sentence.encode())])})
        assert assets(leaking) == [('license_text', LIBRETRO + '!RUNBOOK.md')], assets(leaking)

        # A directory that cannot be listed stops the scan. The listing is patched so that the control also holds as root.
        (scratch / 'closed' / 'inner').mkdir(parents=True)
        (scratch / 'closed' / 'a.txt').write_bytes(b'clean\n')
        listing = os.scandir

        def denied(path):
            if os.fspath(path).endswith('inner'):
                raise PermissionError(13, 'Permission denied', os.fspath(path))
            return listing(path)

        os.scandir = denied
        try:
            scan_tree(scratch / 'closed')
        except PermissionError:
            print('CONTROL scan-unreadable_directory refused')
            controls.append('unreadable_directory')
        else:
            raise AssertionError('control accepted: scan-unreadable_directory')
        finally:
            os.scandir = listing

        # What an archive carries besides member bytes. Each archive below differs from a clean one in one way.
        def carrying(data):
            return assets(dict(asset_set(motion), **{LIBRETRO: data}))

        member = [('README.md', b'clean\n')]
        home = '/' + 'Users/someone/x'
        assert carrying(gzip.compress(raw_tar(member), mtime=0)) == []
        refused_as('archive-directory-name', 'private_locator', carrying(archive([('.plan' + 'ning/', tarfile.DIRTYPE)])))
        refused_as('archive-owner-name', 'home_path', carrying(gzip.compress(raw_tar(member, uname=home), mtime=0)))
        refused_as('archive-pax-comment', 'home_path',
                   carrying(gzip.compress(raw_tar(member, pax_headers={'comment': home}), mtime=0)))
        second = gzip.compress(raw_tar([('a.gdi', home.encode())]), mtime=0)
        refused_as('archive-second-stream', 'unsafe_member', carrying(gzip.compress(raw_tar(member), mtime=0) + second))
        refused_as('archive-trailing-data', 'unsafe_member',
                   carrying(gzip.compress(raw_tar(member) + raw_tar([('a.gdi', home.encode())]), mtime=0)))
        refused_as('archive-normalized-duplicate', 'unsafe_member',
                   carrying(archive([('a', b'x\n'), ('./a', b'y\n')])))
        named = bytearray(gzip.compress(raw_tar(member), mtime=0))
        named[3] |= 0x08
        named[10:10] = home.encode() + b'\0'
        refused_as('archive-gzip-field', 'unsafe_member', carrying(bytes(named)))

        # The asset set check: a clean directory passes first, then each refusal has one counted control.
        clean_set = {'one.txt': b'one\n', 'two.txt': b'two\n'}
        assert set_check(clean_set) == [], set_check(clean_set)
        set_refused('extra-file', 'unlisted_file',
                    set_check(clean_set, mutate=lambda root: (root / 'extra.txt').write_text('x\n')))
        set_refused('missing-file', 'missing_file', set_check({}, sums='%s  gone.txt\n' % ('0' * 64)))
        set_refused('duplicate-line', 'duplicate_line',
                    set_check({'one.txt': b'one\n'},
                              sums='%s  one.txt\n%s  one.txt\n' % ((hashlib.sha256(b'one\n').hexdigest(),) * 2)))
        set_refused('altered-digest', 'digest_mismatch',
                    set_check(clean_set, mutate=lambda root: (root / 'one.txt').write_bytes(b'ONE\n')))
        # Uncounted: the remaining refusals, each proven alone in a directory that holds only its sums file.
        assert [reason for reason, _ in set_check({}, sums='')] == ['empty_sums'], 'uncounted-empty-sums'
        assert [reason for reason, _ in set_check({}, sums='\n')] == ['malformed_line'], 'uncounted-blank-line'
        assert [reason for reason, _ in set_check({}, sums='abc  a.txt\n')] == ['malformed_line'], 'uncounted-short-digest'
        assert [reason for reason, _ in set_check({}, sums='%s  /abs\n' % ('0' * 64))] == ['unsafe_name'], 'uncounted-absolute-name'
        assert [reason for reason, _ in set_check({}, sums='%s  ../up\n' % ('0' * 64))] == ['unsafe_name'], 'uncounted-dotdot-name'
        assert [reason for reason, _ in set_check({}, sums='%s  a/b\n' % ('0' * 64))] == ['unsafe_name'], 'uncounted-slash-name'
        assert [reason for reason, _ in set_check({}, sums='%s  SHA256SUMS\n' % ('0' * 64))] == ['sums_lists_itself'], 'uncounted-self-listing'
        assert [reason for reason, _ in set_check({'one.txt': b'one\n'}, mutate=lambda root: os.symlink('one.txt', root / 'link'))] == ['unlisted_file'], 'uncounted-symlink'

        # Uncounted: the generator accepts the reviewed notes and refuses a copy that drops either
        # observation token, naming it. Both runs use temporary files outside the repository.
        reviewed = bounded_text(ROOT / ('docs/releases/%s.md' % release_tag(ROOT)))
        sums = scratch / 'SHA256SUMS'
        sums.write_text('%s  asset.tar.gz\n' % ('0' * 64), encoding='utf-8')

        def generate(body, name):
            source = scratch / name
            source.write_text(body, encoding='utf-8')
            return subprocess.run(['sh', str(ROOT / 'tools/release/release-notes.sh'),
                                   '--notes', str(source), '--sums', str(sums),
                                   '--output', str(scratch / (name + '.out'))],
                                  capture_output=True, text=True)

        accepted = generate(reviewed, 'reviewed.md')
        assert accepted.returncode == 0 and 'PASS: release notes with checksums' in accepted.stdout, accepted.stderr
        for token in OBSERVATION_PHRASES:
            refused = generate(reviewed.replace(token, 'omitted'), 'without.md')
            assert refused.returncode == 1 and token in refused.stderr, (token, refused.returncode, refused.stderr)

    # Every allowlisted digest is the one its rights record states.
    allowlist = strict_json((ROOT / 'tools/release/binary-allowlist.json').read_text(encoding='utf-8'))
    for entry in allowlist['entries']:
        record = (ROOT / entry['rights'].split('#')[0]).read_text(encoding='utf-8')
        assert entry['sha256'] in record and '"rights"' in record, 'no rights record states the digest of ' + entry['path']
    public = [path.relative_to(ROOT).as_posix() for path in public_files(ROOT)]
    public.append('tests/fixtures/sh4/compiled_motion.bin')
    found = scan_tree(ROOT, files=sorted(set(public)), source_tree=True)
    assert not found, 'the source tree is refused: %s' % found[:5]
    assert len(controls) == len(set(controls)) == EXPECTED_RELEASE_CONTROLS, 'ran %d release controls, expected %d' % (
        len(controls), EXPECTED_RELEASE_CONTROLS)
    print('PASS: release_scan controls=%d/%d' % (len(controls), EXPECTED_RELEASE_CONTROLS))
    return len(controls)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--group', choices=('all', 'ledger', 'public', 'release'), default='all')
    parsed = parser.parse_args()
    ledger_controls = public_controls = release_controls = None
    if parsed.group in ('all', 'ledger'):
        ledger_controls = ledger_group()
    if parsed.group in ('all', 'public'):
        public_controls = public_group()
    if parsed.group in ('all', 'release'):
        release_controls = release_group()
    if parsed.group == 'all':
        print('PASS: evidence_contract ledger-controls=%d/%d public-controls=%d/%d rejected public-files=clean' % (
            ledger_controls, EXPECTED_LEDGER_CONTROLS, public_controls, EXPECTED_PUBLIC_CONTROLS))
    else:
        counts = {'ledger': ledger_controls, 'public': public_controls, 'release': release_controls}
        print('GROUP %s pass controls=%d' % (parsed.group, counts[parsed.group]))
