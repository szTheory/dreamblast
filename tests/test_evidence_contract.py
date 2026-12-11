"""Evidence contract (portable): the control ledger validator and the public text are held to their rules.

Group ledger: sixteen counted controls on a synthetic JUnit report, ledger and CTestCustom.cmake in a temporary directory,
each refused with its own reason, after a matching pair is accepted; the committed ledger is checked against the committed
inventory and against its pinned digest and entry count, and eight further counted controls refuse a deleted entry, a
changed byte, a stale earlier pin and each malformed pin history.
Group public: every public file is scanned for decision, finding and requirement identifiers, roadmap wording,
planning-directory paths and home-directory paths; the video fixtures are scanned for frame-rate figures; the required phrases of the Phase 14 section and the README and
the inventory sentence are compared with tests/required-suites.json; four counted controls on temporary copies are
each refused. The patterns are built from fragments, so this file never matches its own scan.
Standard library only; nothing is written inside the repository and no child process is started."""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import re
import runpy
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
MAX_FILE_BYTES = 8 * 1024 * 1024
EXPECTED_LEDGER_CONTROLS = 16
EXPECTED_PIN_CONTROLS = 8
EXPECTED_PUBLIC_CONTROLS = 4
PUBLIC_ROOTS = ('README.md', 'docs', 'CMakeLists.txt', '.github/workflows', 'cmake', 'include', 'loader', 'src', 'tests', 'tools', 'scripts')
# The video fixtures carry no frame-rate figure: a rate in hertz or frames per second, a 50 or 60 range number, a window name or the phrase.
VIDEO_FIXTURES = ('tests/fixtures/sh4/video_literals.json', 'tests/fixtures/sh4/compiled_video.json',
                  'tests/fixtures/sh4/outside_video.json', 'tests/fixtures/sh4/outside_video_literals.json',
                  'tests/fixtures/sh4/outside_video_glyphs.json')
FRAME_RATE = re.compile(r'\b(?:50|59|60)(?:\.[0-9]+)?\s?(?:hz|fps)\b|\b(?:59|60)\.[0-9]+\b|divisor_window|frame[ _-]?rate|refresh[ _-]?rate', re.IGNORECASE)
HEADING = '## Phase 14 compiled paced journey evidence'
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


def check_inventory(docs_text, policy):
    found = INVENTORY.findall(docs_text)
    expected = (str(len(policy['required'])), str(len(policy['portable'])), str(len(policy['local_toolchain'])))
    assert found == [expected], 'inventory sentence %s differs from tests/required-suites.json %s' % (found, expected)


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
    assert controls == EXPECTED_PUBLIC_CONTROLS, 'ran %d public controls, expected %d' % (controls, EXPECTED_PUBLIC_CONTROLS)
    return controls


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--group', choices=('all', 'ledger', 'public'), default='all')
    parsed = parser.parse_args()
    ledger_controls = public_controls = None
    if parsed.group in ('all', 'ledger'):
        ledger_controls = ledger_group()
    if parsed.group in ('all', 'public'):
        public_controls = public_group()
    if parsed.group == 'all':
        print('PASS: evidence_contract ledger-controls=%d/%d public-controls=%d/%d rejected public-files=clean' % (
            ledger_controls, EXPECTED_LEDGER_CONTROLS, public_controls, EXPECTED_PUBLIC_CONTROLS))
    else:
        print('GROUP %s pass controls=%d' % (parsed.group, ledger_controls if ledger_controls is not None else public_controls))
