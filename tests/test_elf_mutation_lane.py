"""Mutation lane for the bounded ELF32 loader (stdlib only, run as python3 -I with asserts on).

Every row of tests/fixtures/sh4/elf_mutants.json whose status is existing-code is an exact-once textual edit of
loader/dreamblast_elf.c in a scratch copy of the loader tree. The copy is built with tests/elf_loader_mutant_harness.c
by plain cc -O1 -Wall -Wextra -Wpedantic: no Core source, no private Core header and no sanitizer. It is run with
`--group <g>` for the group the row names, and the mutant is killed only by exit status 1 and a first stderr line
`FAIL group=<g> case=<id> ` for the group and the case the row pins. A baseline control runs the unmutated copy with
every group first, so a broken environment cannot look like a kill. Eight counted self-controls show that an anchor
matching zero times, an anchor matching twice, an edit that changes nothing, a comment-only edit, a one-wrong expected
literal in the harness copy, a mutant expected in the wrong group, a mutant expected under the wrong case and the
isolation of the lane are each judged correctly. Nothing is written in the repository and no network or package tool is
run. The generic primitives live in tests/mutation_lane.py, loaded by path; semantic truth stays in the harness, and
this file only shows that its groups and cases depend on each guarded rule.
Options: --only ID[,ID...] runs a subset, --workers N sets the pool (default 4), --cc names the compiler (default cc)
and --loader names the loader source directory (default loader)."""
import argparse
import concurrent.futures
import importlib.util
import json
import os
from pathlib import Path
import tempfile
import time

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
SUITE_NAME = 'tests/elf_loader_mutant_harness.c'
MUTANTS = 'tests/fixtures/sh4/elf_mutants.json'
EXPECTED_SELF_CONTROLS = 8
EXPECTED_MUTANTS = 14
EXPECTED_PENDING = 0
EXPECTED_DROPPED = 0
# The mutant that the mismatch controls run in a group or under a case other than the ones the table names.
CONTROL_ID = 'section-headers-trusted'
# An anchor of the loader that occurs twice, for the two-matches control.
TWICE_ANCHOR = 'return refuse(info, DBELF_OUTSIDE_RAM, record);'
# A comment of the loader, edited for the comment-only control.
COMMENT_ANCHOR = '/* Spare slots beyond the enforced header count so a bound-off-by-one mutant'
COMMENT_EDIT = '/* spare slots beyond the enforced header count so a bound-off-by-one mutant'
# A harness-text edit: one accepted-image length is made wrong; the unmutated loader must fail its case.
LITERAL_EDIT = ('return check_ok("single", file, length, (size_t)ELF_CASE_IMAGE_LENGTH);',
                'return check_ok("single", file, length, (size_t)ELF_CASE_IMAGE_LENGTH + 2U);',
                'arithmetic', 'single')
# Names that the lane must never run: network and package tools, written in pieces so that this file does not contain them whole.
FORBIDDEN = ('cu' + 'rl', 'wg' + 'et', 'pi' + 'p ', 'np' + 'm ', 'ss' + 'h ')


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


def table_rows(only):
    """Rows (id, anchor, replacement, group, case, file) of every existing-code mutant, restricted to `only`."""
    data = json.loads((ROOT / MUTANTS).read_text(encoding='utf-8'))
    rows = [row for row in data['rows'] if row['status'] == 'existing-code']
    if only is not None:
        names = {row['id'] for row in rows}
        assert set(only) <= names, 'unknown or non-existing-code mutant: ' + ', '.join(sorted(set(only) - names))
        rows = [row for row in rows if row['id'] in only]
    return [(row['id'], row['anchor'], row['replacement'], row['group'], row['case'], row['file']) for row in rows]


def table_counts():
    """Number of rows of each status in the mutant table."""
    data = json.loads((ROOT / MUTANTS).read_text(encoding='utf-8'))
    return {status: [row['id'] for row in data['rows'] if row['status'] == status]
            for status in ('existing-code', 'pending-core', 'dropped')}


class Recorder:
    """Wraps the artifact helper and keeps every command line that the lane runs."""

    def __init__(self, artifact):
        self.artifact = artifact
        self.commands = []

    def execute(self, command, timeout):
        self.commands.append(' '.join(str(part) for part in command))
        return self.artifact.execute(command, timeout=timeout)


def isolation_errors(commands):
    """Names of a network or package tool found in a command line, as error strings."""
    return ['the command names %s' % name for line in commands for name in FORBIDDEN if name in line]


def load_loader(lane, loader_dir):
    """Loader file name to text for every header and source in the loader directory, sorted."""
    names = sorted(path.name for path in loader_dir.iterdir()
                   if path.is_file() and path.suffix in ('.c', '.h'))
    assert names, 'the loader directory holds no source files: ' + str(loader_dir)
    assert any(name.endswith('.c') for name in names), 'the loader directory holds no C source'
    return {name: lane.read_text(loader_dir / name, lane.SUITE_BOUND) for name in names}


def make_tree(lane, parent, loader_text, harness_text):
    """Scratch tree: loader/ holds the loader files, tests/ the harness and its shared fixture header."""
    tree = Path(tempfile.mkdtemp(prefix='elf-mutant-', dir=parent))
    (tree / 'loader').mkdir()
    (tree / 'tests').mkdir()
    for name, text in loader_text.items():
        (tree / 'loader' / name).write_text(text, encoding='utf-8')
    (tree / 'tests' / 'elf_loader_cases.h').write_text(
        lane.read_text(ROOT / 'tests/elf_loader_cases.h', lane.SUITE_BOUND), encoding='utf-8')
    (tree / SUITE_NAME).write_text(harness_text, encoding='utf-8')
    return tree


def compile_and_run(lane, artifact, cc, tree, args):
    """Compiles the loader sources plus the harness with plain cc -O1; returns (compile result, run result)."""
    binary = tree / 'harness'
    command = [cc] + lane.CC_FLAGS + ['-I' + str(tree / 'loader'), '-I' + str(tree / 'tests'),
                                      str(tree / SUITE_NAME),
                                      *[str(path) for path in sorted((tree / 'loader').glob('*.c'))],
                                      '-o', str(binary)]
    built = artifact.execute(command, timeout=lane.CHILD_TIMEOUT)
    if built.returncode != 0:
        return built, None
    return built, artifact.execute([binary] + args, timeout=lane.CHILD_TIMEOUT)


def judge(lane, artifact, cc, parent, loader_text, harness_text, ident, expected_group, run_group,
          expected_case=None):
    """Runs one already edited loader copy with --group run_group and requires a failure in expected_group."""
    tree = make_tree(lane, parent, loader_text, harness_text)
    built, ran = compile_and_run(lane, artifact, cc, tree, ['--group', run_group])
    assert built.returncode == 0, 'lane error: mutant %s did not compile: %s' % (ident, built.stderr[-300:])
    assert built.stderr.strip() == '', \
        'lane error: mutant %s compiled with a warning: %s' % (ident, built.stderr[-300:])
    first = ran.stderr.splitlines()[0] if ran.stderr.splitlines() else ''
    if ran.returncode == 0:
        return 'survived', ''
    assert ran.returncode == 1 and first.startswith('FAIL group=' + expected_group), \
        'lane error: mutant %s ended with exit %d and "%s" instead of a failure in group %s' % \
        (ident, ran.returncode, first[:80], expected_group)
    assert expected_case is None or (' case=' + expected_case + ' ') in first, \
        'lane error: mutant %s was killed in group %s but not by case %s: "%s"' % \
        (ident, expected_group, expected_case, first[:120])
    # The harness prints __FILE__, absolute inside the scratch tree; keep only the part that names the repository file.
    return 'killed', first.replace(str(tree) + '/', '')


def run_mutant(lane, artifact, cc, parent, loader_text, harness_text, mutation, run_group=None):
    # A table row is (id, anchor, replacement, group) with an optional fifth element, the case id that must fire.
    assert len(mutation) in (4, 5), 'a mutation row has four or five elements'
    ident, old, new, group = mutation[:4]
    return judge(lane, artifact, cc, parent, lane.apply_mutation(loader_text, old, new), harness_text, ident,
                 group, group if run_group is None else run_group,
                 mutation[4] if len(mutation) == 5 else None)


def elf_lane(args):
    lane = module('mutation_lane', ROOT / 'tests/mutation_lane.py')
    recorder = Recorder(module('compiled_artifact', ROOT / 'tools/compiled_artifact.py'))
    cc = str(args.cc)
    loader_text = load_loader(lane, lane.absolute(args.loader))
    harness_text = lane.read_text(lane.absolute(SUITE_NAME), lane.SUITE_BOUND)
    only = args.only.split(',') if args.only else None
    rows = table_rows(only)
    assert rows, 'no mutant selected'
    kinds = table_counts()
    assert (len(kinds['existing-code']), len(kinds['pending-core']), len(kinds['dropped'])) == \
        (EXPECTED_MUTANTS, EXPECTED_PENDING, EXPECTED_DROPPED), \
        'mutant table counts differ: %s' % {key: len(value) for key, value in kinds.items()}
    for ident in kinds['pending-core']:
        print('PENDING %s waits for code that later work adds and is not run' % ident)
    for ident in kinds['dropped']:
        print('DROPPED %s is not run' % ident)
    assert args.workers >= 1, 'the worker count is at least one'
    for row in rows:
        assert row[5] == 'loader/dreamblast_elf.c', 'a mutant row names another file: ' + row[5]
        assert loader_text[Path(row[5]).name].count(row[1]) == 1, \
            'the anchor of %s is not exactly once in %s' % (row[0], row[5])
    with tempfile.TemporaryDirectory(prefix='dreamblast-elf-lane-') as scratch:
        parent = Path(scratch)
        tree = make_tree(lane, parent, loader_text, harness_text)
        built, ran = compile_and_run(lane, recorder, cc, tree, [])
        assert built.returncode == 0, 'baseline did not compile: ' + built.stderr[-400:]
        assert built.stderr.strip() == '', 'baseline compiled with a warning: ' + built.stderr[-400:]
        assert ran.returncode == 0 and 'PASS: elf_mutation_lane_harness' in ran.stdout, \
            'baseline harness failed: ' + ran.stderr[-400:]
        print('BASELINE unmutated loader copy passes every harness group')

        def mutant(row):
            started = time.monotonic()
            outcome = run_mutant(lane, recorder, cc, parent, loader_text, harness_text, row[:5])
            return outcome, time.monotonic() - started

        began = time.monotonic()
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as pool:
            outcomes = list(pool.map(mutant, rows))
        wall = time.monotonic() - began
        killed = sum(1 for (outcome, _), _ in outcomes if outcome == 'killed')
        total = 0.0
        for row, ((outcome, first), seconds) in zip(rows, outcomes):
            assert str(parent) not in first, \
                'lane error: the first failing line of %s still names the scratch tree' % row[0]
            print('MUTANT %s %s by group %s case %s' % (row[0], outcome, row[3], row[4]))
            print('MUTANT-TIME %s %.1f s' % (row[0], seconds))
            print('FIRST-FAILURE %s %s' % (row[0], first))
            total += seconds
        assert killed == len(rows), 'survivors: ' + ', '.join(
            row[0] for row, ((outcome, _), _) in zip(rows, outcomes) if outcome != 'killed')
        average = total / len(rows)
        every = len(table_rows(None))
        print('TIMING mutants=%d workers=%d wall=%.1f s mean-per-mutant=%.1f s' %
              (len(rows), args.workers, wall, average))
        print('PROJECTED full lane mutants=%d workers=%d about %.0f s' %
              (every, args.workers, average * every / args.workers))
        selfs = 0
        first = next(row for row in table_rows(None) if row[0] == CONTROL_ID)
        for label, fragment, action in (
                ('zero-matches', 'matches 0 times',
                 lambda: lane.apply_mutation(loader_text, 'no such anchor in the loader', 'x')),
                ('two-matches', 'matches 2 times',
                 lambda: lane.apply_mutation(loader_text, TWICE_ANCHOR, TWICE_ANCHOR + ' /* twice */')),
                ('unchanged-text', 'does not change the text',
                 lambda: lane.apply_mutation(loader_text, first[1], first[1]))):
            try:
                action()
            except AssertionError as error:
                assert fragment in str(error), 'self-control %s rejected for the wrong reason: %s' % (label, error)
                print('SELF-CONTROL %s rejected: %s' % (label, error))
                selfs += 1
            else:
                raise RuntimeError('Lane accepted incorrect ' + label)
        # a comment-only edit changes text and nothing else: the copy survives and is never counted as a kill
        comment = run_mutant(lane, recorder, cc, parent, loader_text, harness_text,
                             ('comment-only', COMMENT_ANCHOR, COMMENT_EDIT, 'header'))
        assert comment[0] == 'survived', 'a comment-only edit must be reported as survived'
        print('SELF-CONTROL comment-only rejected: the edit changes text only, the copy survives and is not counted as a kill')
        selfs += 1
        # a wrong expected literal in the harness copy: the unmutated loader must fail it in its own group and case
        wrong_harness = lane.apply_mutation({'harness': harness_text}, LITERAL_EDIT[0], LITERAL_EDIT[1])['harness']
        outcome, line = judge(lane, recorder, cc, parent, loader_text, wrong_harness, 'wrong-literal',
                              LITERAL_EDIT[2], LITERAL_EDIT[2], LITERAL_EDIT[3])
        assert outcome == 'killed' and 'group=%s case=%s ' % (LITERAL_EDIT[2], LITERAL_EDIT[3]) in line, \
            'a wrong literal must fail its group and case'
        print('SELF-CONTROL one-wrong-literal rejected: an expected literal that is wrong fails group %s case %s' %
              (LITERAL_EDIT[2], LITERAL_EDIT[3]))
        selfs += 1
        # group mismatch: the mutant fails in its own group, the table names another one
        try:
            run_mutant(lane, recorder, cc, parent, loader_text, harness_text,
                       (first[0], first[1], first[2], 'schedule'), run_group=first[3])
        except AssertionError as error:
            assert 'instead of a failure in group schedule' in str(error), \
                'group-mismatch rejected for the wrong reason: %s' % error
            print('SELF-CONTROL group-mismatch rejected: a failure in group %s is a lane error when the table names group schedule'
                  % first[3])
            selfs += 1
        else:
            raise RuntimeError('Lane accepted incorrect group-mismatch')
        # case mismatch: the mutant fails in its own group but under another case than the table names
        try:
            run_mutant(lane, recorder, cc, parent, loader_text, harness_text,
                       (first[0], first[1], first[2], first[3], 'no-such-case'))
        except AssertionError as error:
            assert 'but not by case no-such-case' in str(error), \
                'case-mismatch rejected for the wrong reason: %s' % error
            print('SELF-CONTROL case-mismatch rejected: a kill in group %s under another case is a lane error when the table names a case'
                  % first[3])
            selfs += 1
        else:
            raise RuntimeError('Lane accepted incorrect case-mismatch')
        # isolation: none of the lane commands names a network or package tool, and the scan sees one when it is present
        assert isolation_errors(recorder.commands) == [], \
            'the lane runs a forbidden tool: %s' % isolation_errors(recorder.commands)
        planted = isolation_errors(['cu' + 'rl https://example.invalid'])
        assert planted == ['the command names ' + FORBIDDEN[0]], \
            'the isolation scan must see a planted network tool'
        print('SELF-CONTROL isolation rejected: a command line that names a network tool is refused, and none of the lane commands names one')
        selfs += 1
        assert selfs == EXPECTED_SELF_CONTROLS, 'ran %d self-controls, expected %d' % (selfs, EXPECTED_SELF_CONTROLS)
    print('PASS: elf_mutation_lane baseline=pass killed=%d/%d self-controls=%d/%d' %
          (killed, len(rows), selfs, EXPECTED_SELF_CONTROLS))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', default=os.environ.get('CC', 'cc'))
    parser.add_argument('--loader', default='loader')
    parser.add_argument('--only', default=None)
    parser.add_argument('--workers', type=int, default=4)
    elf_lane(parser.parse_args())
