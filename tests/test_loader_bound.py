"""Check the separate loader line bound and validate recorded loader verdicts (stdlib only, run as python3 -I with asserts on).

Default mode: the tracked total of loader/ must not exceed 350 lines; above 315 a WARN line is printed, and the
public loader sentence in docs/compiled-guest.md must state the live total, stop 350, warning 315 and the header's
DBELF_API_REVISION. The same public file must carry the Direct-load ELF boot profile subsection with the FPSCR and
PR deviation phrases and a disposition row naming objcopy, each exactly once. The Core total is read live from
tools/linux_portable.py and recorded side by side, never as a
saving. Record mode (--record FILE --stage NAME [--live]) validates one
`LINE CHECK <stage>: (WITHIN|STOP) loader=N limit=350 core=M core_limit=3500` line; WITHIN only when the loader
total is at most 350; with --live the recorded totals must equal the freshly measured ones.
Four counted controls pin no-overlap, no-smuggling, no-dodge and no-stale-record, each rejecting its failure mode."""
import argparse
import os
from pathlib import Path
import re
import runpy
import subprocess
import sys

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
STOP = 350
WARN = 315
CORE_STOP = 3500
LIMITS = {'p25-gate': 350, 'p25-tracer': 350, 'p25-final': 350}
DOCS = ROOT / 'docs/compiled-guest.md'
HEADER = ROOT / 'loader/dreamblast_elf.h'
LOADER_C = ROOT / 'loader/dreamblast_elf.c'
MAX_FILE_BYTES = 4 * 1024 * 1024
SMUGGLED = ('DBELF_PHDR_SIZE', 'DBELF_E_PHOFF_OFFSET', 'DBELF_E_PHNUM_OFFSET', 'DBELF_E_ENTRY_OFFSET',
            'DBELF_PH_MAX', 'dbelf_plan', 'dbelf_seg')
SENTENCE = re.compile(r'The loader holds ([0-9,]+) lines in the loader tree against a stop of ([0-9,]+), '
                      r'a warning at ([0-9,]+), and a loader API revision of ([0-9]+)\.')
REVISION = re.compile(r'^#define DBELF_API_REVISION UINT32_C\(([0-9]+)\)$', re.M)
ELF_HEADING = 'Direct-load ELF boot profile'
ELF_DISPOSITION = '### Disposition'
ELF_PHRASES = ('round-to-nearest', 'DN=1', 'program-exit sentinel')
ELF_DOCS = ('### Direct-load ELF boot profile\n'
            'The profile boots with round-to-nearest and DN=1, and PR is the program-exit sentinel.\n'
            '### Disposition\n'
            '| Outside serial example | keeps its objcopy-produced flat binary |\n')


class BoundError(Exception):
    pass


def bounded(path):
    with open(path, 'rb') as stream:
        data = stream.read(MAX_FILE_BYTES + 1)
    if len(data) > MAX_FILE_BYTES:
        raise BoundError('input over its byte bound: ' + str(path))
    return data.decode('utf-8')


def tracked_names():
    result = subprocess.run(['git', 'ls-files', '-z'], cwd=str(ROOT), capture_output=True, check=True)
    return [os.fsdecode(name) for name in result.stdout.split(b'\0') if name]


def measure_loader():
    """Count the tracked loader tree with the Core newline rule, refusing symlinks and non-regular files."""
    result = subprocess.run(['git', 'ls-files', '-z', '--', 'loader'], cwd=str(ROOT), capture_output=True, check=True)
    names = [os.fsdecode(name) for name in result.stdout.split(b'\0') if name]
    total = 0
    for name in names:
        path = ROOT / name
        if path.is_symlink() or not path.is_file():
            raise BoundError('tracked loader input is not a regular file: ' + name)
        data = path.read_bytes()
        total += data.count(b'\n') + int(bool(data) and not data.endswith(b'\n'))
    return total, names


def measure_core():
    """Read the Core total live from the shared portable module; never predict it."""
    os.chdir(ROOT)
    module = runpy.run_path(str(ROOT / 'tools/linux_portable.py'))
    total, identities = module['tracked_core_lines']()
    return total, [item['path'] for item in identities]


def check_measured(total):
    if total <= 0:
        raise BoundError('measured no loader lines: the tracked tree is empty')


def check_total(total):
    """Return output lines; raise above the loader stop."""
    if total > STOP:
        raise BoundError('loader total %d exceeds the stop of %d' % (total, STOP))
    return ['WARN: loader total %d exceeds the warning of %d' % (total, WARN)] if total > WARN else []


def line_pattern(stage):
    return re.compile(r'^LINE CHECK ' + re.escape(stage) +
                      r': (WITHIN|STOP) loader=(\d+) limit=(\d+) core=(\d+) core_limit=(\d+)$', re.M)


def check_record(text, stage, live_loader=None, live_core=None):
    if stage not in LIMITS:
        raise BoundError('unknown stage ' + stage)
    found = line_pattern(stage).findall(text)
    if len(found) == 0:
        raise BoundError('no line for stage ' + stage)
    if len(found) != 1:
        raise BoundError('%d lines for stage %s, expected exactly one' % (len(found), stage))
    verdict, loader, limit, core, core_limit = (found[0][0], int(found[0][1]), int(found[0][2]),
                                                int(found[0][3]), int(found[0][4]))
    if limit != LIMITS[stage]:
        raise BoundError('limit %d differs from the table value %d' % (limit, LIMITS[stage]))
    if core_limit != CORE_STOP:
        raise BoundError('core limit %d differs from %d' % (core_limit, CORE_STOP))
    if verdict == 'WITHIN' and loader > limit:
        raise BoundError('WITHIN recorded but loader total %d exceeds limit %d' % (loader, limit))
    if verdict == 'STOP' and loader <= limit:
        raise BoundError('STOP recorded but loader total %d is within limit %d' % (loader, limit))
    if live_loader is not None and loader != live_loader:
        raise BoundError('stale loader total %d, measured %d' % (loader, live_loader))
    if live_core is not None and core != live_core:
        raise BoundError('stale core total %d, measured %d' % (core, live_core))
    return verdict, loader, limit, core, core_limit


def check_public(docs_text, header_text, loader_total):
    found = SENTENCE.findall(' '.join(docs_text.split()))
    if len(found) != 1:
        raise BoundError('%d public loader sentences, expected exactly one' % len(found))
    revisions = REVISION.findall(header_text)
    if len(revisions) != 1:
        raise BoundError('the loader header defines the API revision %d times, expected once' % len(revisions))
    stated, stop, warn, revision = (int(item.replace(',', '')) for item in found[0])
    if stated != loader_total:
        raise BoundError('public sentence states %d lines, measured %d' % (stated, loader_total))
    if stop != STOP or warn != WARN:
        raise BoundError('public sentence states stop %d and warning %d, expected %d and %d'
                         % (stop, warn, STOP, WARN))
    if revision != int(revisions[0]):
        raise BoundError('public sentence states loader API revision %d, the header defines %s' % (revision, revisions[0]))
    return stated, stop, warn, revision


def check_elf_docs(docs_text):
    """The public ELF boot-profile subsection and disposition row are asserted exactly once."""
    count = docs_text.count(ELF_HEADING)
    if count != 1:
        raise BoundError('elf docs: the %s subsection appears %d times, expected once' % (ELF_HEADING, count))
    count = docs_text.count(ELF_DISPOSITION)
    if count != 1:
        raise BoundError('elf docs: the disposition heading appears %d times, expected once' % count)
    for phrase in ELF_PHRASES:
        count = docs_text.count(phrase)
        if count != 1:
            raise BoundError('elf docs: the phrase %s appears %d times, expected once' % (phrase, count))
    count = docs_text.count('objcopy')
    if count != 1:
        raise BoundError('elf docs: the objcopy disposition row appears %d times, expected once' % count)


def elf_docs_controls():
    check_elf_docs(ELF_DOCS)
    expect_failure('elf-docs-no-heading', lambda: check_elf_docs(ELF_DOCS.replace(ELF_HEADING, 'ELF boot profile')),
                   'elf docs')
    expect_failure('elf-docs-two-headings', lambda: check_elf_docs(ELF_DOCS + ELF_HEADING + '\n'), 'elf docs')
    expect_failure('elf-docs-no-rounding',
                   lambda: check_elf_docs(ELF_DOCS.replace('round-to-nearest', 'round-to-zero')), 'elf docs')
    expect_failure('elf-docs-no-dn', lambda: check_elf_docs(ELF_DOCS.replace('DN=1', 'DN=0')), 'elf docs')
    expect_failure('elf-docs-no-sentinel',
                   lambda: check_elf_docs(ELF_DOCS.replace('program-exit sentinel', 'reset value')), 'elf docs')
    expect_failure('elf-docs-no-objcopy', lambda: check_elf_docs(ELF_DOCS.replace('objcopy', 'flatten')), 'elf docs')
    for label, phrase in (('elf-docs-twice-rounding', 'round-to-nearest'), ('elf-docs-twice-dn', 'DN=1'),
                          ('elf-docs-twice-sentinel', 'program-exit sentinel'), ('elf-docs-twice-objcopy', 'objcopy')):
        expect_failure(label, lambda phrase=phrase: check_elf_docs(ELF_DOCS + phrase + '\n'), 'elf docs')


def check_no_overlap(loader_names, core_names):
    for name in loader_names:
        if not name.startswith('loader/'):
            raise BoundError('loader list holds a file outside loader/: ' + name)
        if name in core_names:
            raise BoundError('loader/Core trees overlap: ' + name)
    for name in core_names:
        if not (name.startswith('src/') or name.startswith('include/')):
            raise BoundError('Core list holds a file outside src/ and include/: ' + name)
        if name in loader_names:
            raise BoundError('loader/Core trees overlap: ' + name)


def check_no_smuggling(loader_text, other_texts):
    definitions = len(re.findall(r'dbelf_status\s+dbelf_flatten\s*\(', loader_text))
    if definitions != 1:
        raise BoundError('dbelf_flatten is defined %d times in loader/, expected once' % definitions)
    for token in SMUGGLED:
        if token not in loader_text:
            raise BoundError('loader source does not own the decode token ' + token)
        for name, text in other_texts.items():
            if token in text:
                raise BoundError('smuggled loader decode token %s in %s' % (token, name))
    return definitions


def expect_failure(label, call, reason):
    try:
        call()
    except BoundError as error:
        if reason not in str(error):
            raise AssertionError('control %s rejected for the wrong reason: %s' % (label, error))
        return
    raise AssertionError('control accepted: ' + label)


def controls(loader_text, other_texts):
    expect_failure('351', lambda: check_total(351), 'exceeds the stop')
    assert check_total(350) and check_total(316) and not check_total(315)
    assert check_total(350)[0].endswith('exceeds the warning of 315')
    expect_failure('empty-tree', lambda: check_measured(0), 'tracked tree is empty')
    check_measured(314)
    good = 'LINE CHECK p25-gate: WITHIN loader=314 limit=350 core=3000 core_limit=3500\n'
    assert check_record(good, 'p25-gate') == ('WITHIN', 314, 350, 3000, 3500)
    assert check_record('LINE CHECK p25-final: STOP loader=351 limit=350 core=3000 core_limit=3500\n',
                        'p25-final') == ('STOP', 351, 350, 3000, 3500)
    expect_failure('within-over-limit',
                   lambda: check_record('LINE CHECK p25-gate: WITHIN loader=351 limit=350 core=3000 '
                                        'core_limit=3500\n', 'p25-gate'), 'WITHIN recorded but loader')
    expect_failure('stop-within-limit',
                   lambda: check_record('LINE CHECK p25-gate: STOP loader=314 limit=350 core=3000 '
                                        'core_limit=3500\n', 'p25-gate'), 'STOP recorded but loader')
    expect_failure('wrong-limit',
                   lambda: check_record('LINE CHECK p25-gate: WITHIN loader=314 limit=351 core=3000 '
                                        'core_limit=3500\n', 'p25-gate'), 'differs from the table value')
    expect_failure('wrong-core-limit',
                   lambda: check_record('LINE CHECK p25-gate: WITHIN loader=314 limit=350 core=3000 '
                                        'core_limit=3150\n', 'p25-gate'), 'core limit')
    expect_failure('two-lines', lambda: check_record(good + good, 'p25-gate'), 'expected exactly one')
    expect_failure('no-line', lambda: check_record('nothing here\n', 'p25-gate'), 'no line for stage')
    expect_failure('unknown-stage', lambda: check_record(good, 'p26-gate'), 'unknown stage')
    expect_failure('stale-loader-total', lambda: check_record(good, 'p25-gate', live_loader=315), 'stale loader total')
    expect_failure('stale-core-total', lambda: check_record(good, 'p25-gate', live_core=3001), 'stale core total')
    check_no_overlap(['loader/dreamblast_elf.c'], ['src/dreamblast.c'])
    expect_failure('loader-in-core', lambda: check_no_overlap(['loader/dreamblast_elf.c'],
                                                              ['src/dreamblast.c', 'loader/dreamblast_elf.c']),
                   'overlap')
    expect_failure('core-in-loader', lambda: check_no_overlap(['loader/dreamblast_elf.c', 'src/dreamblast.c'],
                                                              ['src/dreamblast.c']), 'outside loader/')
    check_no_smuggling(loader_text, other_texts)
    expect_failure('smuggled-token', lambda: check_no_smuggling(loader_text, {'src/x.c': 'DBELF_PHDR_SIZE'}),
                   'smuggled loader decode token')
    expect_failure('missing-definition', lambda: check_no_smuggling('int x;', {}), 'defined 0 times')
    sentence = ('The loader holds 314 lines in the loader tree against a stop of 350, a warning at 315, '
                'and a loader API revision of 1.\n')
    header = '#define DBELF_API_REVISION UINT32_C(1)\n'
    assert check_public(sentence, header, 314) == (314, 350, 315, 1)
    expect_failure('dodge-stale-total', lambda: check_public(sentence, header, 315), 'states 314 lines, measured 315')
    expect_failure('dodge-wrong-stop', lambda: check_public(sentence.replace('stop of 350', 'stop of 340'), header, 314),
                   'states stop 340')
    expect_failure('dodge-wrong-warning', lambda: check_public(sentence.replace('warning at 315', 'warning at 300'),
                                                               header, 314), 'warning 300')
    expect_failure('dodge-wrong-revision', lambda: check_public(sentence, '#define DBELF_API_REVISION UINT32_C(2)\n', 314),
                   'states loader API revision 1, the header defines 2')
    expect_failure('dodge-missing', lambda: check_public('nothing\n', header, 314), '0 public loader sentences')
    expect_failure('dodge-twice', lambda: check_public(sentence + sentence, header, 314), '2 public loader sentences')
    elf_docs_controls()


def other_source_texts():
    names = tracked_names()
    result = {}
    for name in names:
        if name.startswith(('src/', 'include/', 'tools/', 'docs/')):
            result[name] = bounded(ROOT / name)
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--record')
    parser.add_argument('--stage')
    parser.add_argument('--live', action='store_true')
    args = parser.parse_args()
    loader_total, loader_names = measure_loader()
    core_total, core_names = measure_core()
    check_measured(loader_total)
    loader_text = bounded(LOADER_C)
    controls(loader_text, other_source_texts())
    if args.record is None:
        docs_text = bounded(DOCS)
        check_public(docs_text, bounded(HEADER), loader_total)
        check_elf_docs(docs_text)
        check_no_overlap(loader_names, core_names)
        for line in check_total(loader_total):
            print(line)
        print('PASS: loader_bound lines=%d stop=%d warn=%d core=%d core_stop=%d'
              % (loader_total, STOP, WARN, core_total, CORE_STOP))
        return 0
    if args.stage is None:
        raise SystemExit('--record needs --stage')
    text = Path(args.record).read_text(encoding='utf-8')
    verdict, recorded, limit, recorded_core, core_limit = check_record(
        text, args.stage, loader_total if args.live else None, core_total if args.live else None)
    print('PASS: loader_bound record stage=%s loader=%d limit=%d core=%d core_limit=%d verdict=%s'
          % (args.stage, recorded, limit, recorded_core, core_limit, verdict))
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except BoundError as error:
        print('FAIL: loader_bound: ' + str(error))
        sys.exit(1)
