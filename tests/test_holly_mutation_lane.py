"""Mutation lane for the Holly and SPG Core text (stdlib only, run as python3 -I with asserts on).

The mutants are read from tests/fixtures/sh4/holly_mutants.json: every row whose status is existing-code is an exact-once
textual edit of a scratch copy of the Core (every Core source file and the internal header). The copy is built with
tests/test_holly_state.c in a private temporary directory and run with `--group <g>` for the group the row names; the
mutant is killed only by exit status 1 and a first stderr line `FAIL group=<g> case=<id> ` for the group and the case the
row pins. A baseline control shows that the unmutated copy passes every group, so a broken environment cannot look like
kills. Rows that wait for code that later work adds are listed by id and never run, dropped rows are listed separately, and the
counts of the three kinds are asserted. Eight counted self-controls show that an anchor matching zero times, an anchor
matching twice, an edit that changes nothing, a comment-only edit, a one-wrong expected literal in the suite copy, a mutant
expected in the wrong group, a mutant expected under the wrong case and the isolation of the lane are each judged correctly.
The lane prints the wall time of every mutant and the projected time of the full lane at the worker count. Nothing is
written in the repository and no network is used. The generic functions live in tests/mutation_lane.py, loaded by path.
Semantic truth stays in the C suite; this file only shows that its groups and cases depend on each guarded rule.
Options: --only ID[,ID...] runs a subset, --workers N sets the pool (default 4); the compiler and path options default to
the C compiler of the environment and the include, generated and source directories of the repository."""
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
SUITE_NAME = 'tests/test_holly_state.c'
MUTANTS = 'tests/fixtures/sh4/holly_mutants.json'
EXPECTED_SELF_CONTROLS = 8
EXPECTED_MUTANTS = 45
EXPECTED_PENDING = 0
EXPECTED_DROPPED = 0
# The mutant that the mismatch controls run in a group or under a case other than the ones the table names.
CONTROL_ID = 'ceil-plus-25'
# An anchor of the Core that occurs twice, for the two-matches control. The device units now call
# holly_refresh directly, so that name is no longer a twice anchor; the wake field stays twice.
TWICE_ANCHOR = 'machine->holly.wake'
# A comment of the Core, edited for the comment-only control.
COMMENT_ANCHOR = '/* STATUS line: floor(floor((r - anchor) * 27 / 200) / (hcount + 1)) mod (vcount + 1); zero before the SPG runs. */'
COMMENT_EDIT = '/* STATUS line: floor(floor((r - anchor) * 27 / 200) / (hcount + 1)) modulo (vcount + 1); zero before the SPG runs. */'
# A suite-text edit: one expected STATUS read of the first-line row is made one wrong; the unmutated Core must fail it in its case.
LITERAL_EDIT = ('{"first-line", UINT32_C(0x810C), UINT32_C(3176), {0U, 0U, 1U}', '{"first-line", UINT32_C(0x810C), UINT32_C(3176), {0U, 0U, 2U}',
                'status', 'first-line')
# Names that the lane must never run: network and package tools, written in pieces so that this file does not contain them whole.
FORBIDDEN = ('cu' + 'rl', 'wg' + 'et', 'pi' + 'p ', 'np' + 'm ', 'ss' + 'h ')


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


def default_generated():
    """The generated build header directory of the newest local build tree that has one."""
    found = sorted(ROOT.glob('build*/generated/*/dreamblast_build.h'), key=lambda path: path.stat().st_mtime)
    assert found, 'no generated build header found: pass --generated'
    return found[-1].parent


def table_rows(only):
    """Rows (id, anchor, replacement, group, case) of every existing-code mutant, restricted to `only` when it is given."""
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
    return {status: [row['id'] for row in data['rows'] if row['status'] == status] for status in ('existing-code', 'pending-core', 'dropped')}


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


def holly_lane(args):
    lane = module('mutation_lane', ROOT / 'tests/mutation_lane.py')
    recorder = Recorder(module('compiled_artifact', ROOT / 'tools/compiled_artifact.py'))
    cc = str(args.cc)
    includes = (lane.absolute(args.include), lane.absolute(args.generated) if args.generated else default_generated())
    sources = args.core if args.core else sorted(str(path) for path in (ROOT / 'src').glob('*.c'))
    core = lane.load_core(sources)
    suite = lane.read_text(lane.absolute(args.suite), lane.SUITE_BOUND)
    only = args.only.split(',') if args.only else None
    rows = table_rows(only)
    assert rows, 'no mutant selected'
    kinds = table_counts()
    assert (len(kinds['existing-code']), len(kinds['pending-core']), len(kinds['dropped'])) == \
        (EXPECTED_MUTANTS, EXPECTED_PENDING, EXPECTED_DROPPED), 'mutant table counts differ: %s' % {key: len(value) for key, value in kinds.items()}
    for ident in kinds['pending-core']:
        print('PENDING %s waits for code that later work adds and is not run' % ident)
    for ident in kinds['dropped']:
        print('DROPPED %s is not run' % ident)
    assert args.workers >= 1, 'the worker count is at least one'
    for row in rows:
        assert core[Path(row[5]).name].count(row[1]) == 1, \
            'the anchor of %s is not exactly once in %s' % (row[0], row[5])
    with tempfile.TemporaryDirectory(prefix='dreamblast-holly-lane-') as scratch:
        parent = Path(scratch)
        tree = lane.make_tree(parent, core, suite, SUITE_NAME)
        built, ran = lane.compile_and_run(recorder, cc, includes, tree, [], SUITE_NAME)
        assert built.returncode == 0, 'baseline did not compile: ' + built.stderr[-400:]
        assert built.stderr.strip() == '', 'baseline compiled with a warning: ' + built.stderr[-400:]
        assert ran.returncode == 0 and 'PASS: holly_state' in ran.stdout, 'baseline suite failed: ' + ran.stderr[-400:]
        print('BASELINE unmutated copy passes every holly_state group')

        def mutant(row):
            started = time.monotonic()
            outcome = lane.run_mutant(recorder, cc, includes, parent, core, suite, row[:5], SUITE_NAME, {})
            return outcome, time.monotonic() - started

        began = time.monotonic()
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as pool:
            outcomes = list(pool.map(mutant, rows))
        wall = time.monotonic() - began
        killed = sum(1 for (outcome, _), _ in outcomes if outcome == 'killed')
        total = 0.0
        for row, ((outcome, first), seconds) in zip(rows, outcomes):
            assert str(parent) not in first, 'lane error: the first failing line of %s still names the scratch tree' % row[0]
            print('MUTANT %s %s by group %s case %s' % (row[0], outcome, row[3], row[4]))
            print('MUTANT-TIME %s %.1f s' % (row[0], seconds))
            print('FIRST-FAILURE %s %s' % (row[0], first))
            total += seconds
        assert killed == len(rows), 'survivors: ' + ', '.join(row[0] for row, ((outcome, _), _) in zip(rows, outcomes) if outcome != 'killed')
        average = total / len(rows)
        every = len(table_rows(None))
        print('TIMING mutants=%d workers=%d wall=%.1f s mean-per-mutant=%.1f s' % (len(rows), args.workers, wall, average))
        print('PROJECTED full lane mutants=%d workers=%d about %.0f s' % (every, args.workers, average * every / args.workers))
        selfs = 0
        first = next(row for row in table_rows(None) if row[0] == CONTROL_ID)
        for label, fragment, action in (
                ('zero-matches', 'matches 0 times', lambda: lane.apply_mutation(core, 'no such anchor in the core', 'x')),
                ('two-matches', 'matches 2 times', lambda: lane.apply_mutation(core, TWICE_ANCHOR, TWICE_ANCHOR + ' /* twice */')),
                ('unchanged-text', 'does not change the text', lambda: lane.apply_mutation(core, first[1], first[1]))):
            try:
                action()
            except AssertionError as error:
                assert fragment in str(error), 'self-control %s rejected for the wrong reason: %s' % (label, error)
                print('SELF-CONTROL %s rejected: %s' % (label, error))
                selfs += 1
            else:
                raise RuntimeError('Lane accepted incorrect ' + label)
        # a comment-only edit changes text and nothing else: the copy survives and is never counted as a kill
        comment = lane.run_mutant(recorder, cc, includes, parent, core, suite, ('comment-only', COMMENT_ANCHOR, COMMENT_EDIT, 'status'), SUITE_NAME, {})
        assert comment[0] == 'survived', 'a comment-only edit must be reported as survived'
        print('SELF-CONTROL comment-only rejected: the edit changes text only, the copy survives and is not counted as a kill')
        selfs += 1
        # a wrong expected literal in the suite copy: the unmutated Core must fail it in its own group and case
        wrong_suite = lane.apply_mutation({'suite': suite}, LITERAL_EDIT[0], LITERAL_EDIT[1])['suite']
        outcome, line = lane.judge(recorder, cc, includes, parent, core, wrong_suite, 'wrong-literal', LITERAL_EDIT[2], LITERAL_EDIT[2], SUITE_NAME, {},
                                   LITERAL_EDIT[3])
        assert outcome == 'killed' and 'group=%s case=%s ' % (LITERAL_EDIT[2], LITERAL_EDIT[3]) in line, 'a wrong literal must fail its group and case'
        print('SELF-CONTROL one-wrong-literal rejected: an expected literal that is wrong fails group %s case %s' % (LITERAL_EDIT[2], LITERAL_EDIT[3]))
        selfs += 1
        # group mismatch: the mutant fails in its own group, the table names another one
        try:
            lane.run_mutant(recorder, cc, includes, parent, core, suite, (first[0], first[1], first[2], 'schedule'), SUITE_NAME, {}, run_group=first[3])
        except AssertionError as error:
            assert 'instead of a failure in group schedule' in str(error), 'group-mismatch rejected for the wrong reason: %s' % error
            print('SELF-CONTROL group-mismatch rejected: a failure in group %s is a lane error when the table names group schedule' % first[3])
            selfs += 1
        else:
            raise RuntimeError('Lane accepted incorrect group-mismatch')
        # case mismatch: the mutant fails in its own group but under another case than the table names
        try:
            lane.run_mutant(recorder, cc, includes, parent, core, suite, (first[0], first[1], first[2], first[3], 'no-such-case'), SUITE_NAME, {})
        except AssertionError as error:
            assert 'but not by case no-such-case' in str(error), 'case-mismatch rejected for the wrong reason: %s' % error
            print('SELF-CONTROL case-mismatch rejected: a kill in group %s under another case is a lane error when the table names a case' % first[3])
            selfs += 1
        else:
            raise RuntimeError('Lane accepted incorrect case-mismatch')
        # isolation: none of the lane commands names a network or package tool, and the scan sees one when it is present
        assert isolation_errors(recorder.commands) == [], 'the lane runs a forbidden tool: %s' % isolation_errors(recorder.commands)
        planted = isolation_errors(['cu' + 'rl https://example.invalid'])
        assert planted == ['the command names ' + FORBIDDEN[0]], 'the isolation scan must see a planted network tool'
        print('SELF-CONTROL isolation rejected: a command line that names a network tool is refused, and none of the lane commands names one')
        selfs += 1
        assert selfs == EXPECTED_SELF_CONTROLS, 'ran %d self-controls, expected %d' % (selfs, EXPECTED_SELF_CONTROLS)
    print('PASS: holly_mutation_lane baseline=pass killed=%d/%d self-controls=%d/%d' % (killed, len(rows), selfs, EXPECTED_SELF_CONTROLS))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', default=os.environ.get('CC', 'cc'))
    parser.add_argument('--include', default='include')
    parser.add_argument('--generated', default=None)
    parser.add_argument('--suite', default=SUITE_NAME)
    parser.add_argument('--core', nargs='+', default=None)
    parser.add_argument('--only', default=None)
    parser.add_argument('--workers', type=int, default=4)
    holly_lane(parser.parse_args())
