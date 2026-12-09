"""Mutation lane for the serial capture and program-profile Core text (stdlib only, run as python3 -I with asserts on).

Each mutant is an exact-once textual edit of a scratch copy of the Core (every Core source file and the internal
header), required to fail tests/serial_capture.c in the group meant to catch it. A baseline control shows the
unmutated copy passes every group, and four lane self-controls show that an anchor matching zero times, an anchor
matching twice, an edit that changes nothing and a comment-only edit are each judged correctly. Mutated copies are
compiled and run only inside private temporary directories; nothing is written in the repository and no network is
used. Semantic truth stays in the C suite; this file only shows that its groups depend on each guarded rule."""
import argparse
import concurrent.futures
import importlib.util
from pathlib import Path
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
CC_FLAGS = ['-std=c17', '-O1', '-Wall', '-Wextra', '-Wpedantic']
CHILD_TIMEOUT = 60
EXPECTED_SELF_CONTROLS = 4
HEADER = 'db_internal.h'

# (id, anchor text, replacement, group that must catch it). Every anchor must occur exactly once in the Core.
EXIT_TEST = 'machine->state.pending_branch == 0U && pc == DB_PROGRAM_EXIT'
CCR_RULE = 'if (value != UINT32_C(0x090d) || alias_view(machine, machine->state.pc) == machine->state.pc) return 0;'
GATE = 'if ((machine->serial_scscr & UINT32_C(0x20)) == 0U || (machine->serial_scfcr & UINT32_C(4)) != 0U) return 0;'
FULL = '            *fault = DB_STOP_SERIAL_FULL;\n            return 0;\n'
MUTATIONS = [
    ('boot-pr-wrong', 'machine->pr = machine->program != 0U ? DB_PROGRAM_EXIT : 0U;', 'machine->pr = 0U;', 'boot'),
    ('sentinel-ignores-pending', EXIT_TEST, 'pc == DB_PROGRAM_EXIT', 'exit'),
    ('sentinel-constant-wrong', '&& pc == DB_PROGRAM_EXIT) {', '&& pc == UINT32_C(0xfffffff2)) {', 'exit'),
    ('ccr-alias-rule-dropped', CCR_RULE, 'if (value != UINT32_C(0x090d)) return 0;', 'registers'),
    ('ccr-value-widened', CCR_RULE,
     'if (alias_view(machine, machine->state.pc) == machine->state.pc) return 0;', 'registers'),
    ('transmit-enable-gate-dropped', GATE, 'if ((machine->serial_scfcr & UINT32_C(4)) != 0U) return 0;', 'registers'),
    ('fifo-reset-gate-dropped', GATE, 'if ((machine->serial_scscr & UINT32_C(0x20)) == 0U) return 0;', 'registers'),
    ('full-buffer-drops-byte', FULL, '            return 1;\n', 'drain'),
    ('drain-keeps-bytes', 'machine->serial_pending -= copied;', 'machine->serial_pending -= 0U;', 'drain'),
    # The alias maps exactly the RAM view, so one address more at either end lands outside RAM and cannot be seen (the
    # extended edit survived, an equivalent mutant); the observable edit of the same boundary moves the end down one word.
    ('alias-range-end-moved-down', 'address <= UINT32_C(0xacffffff) ?', 'address <= UINT32_C(0xacfffffd) ?', 'alias'),
]
EXPECTED_MUTANTS = len(MUTATIONS)
COMMENT_ONLY = ('comment-only',
                '/* 0x090D only, from the uncached alias only; no cache is modelled, so nothing else changes. */',
                '/* 0x090D only, from the uncached alias only; no cache is modelled, so nothing more changes. */',
                'registers')


def bounded(path, maximum):
    with open(path, 'rb') as stream:
        data = stream.read(maximum + 1)
    assert len(data) <= maximum, 'input over its byte bound: ' + str(path)
    return data


def read_text(path, maximum):
    return bounded(path, maximum).decode('utf-8')


def module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


def absolute(path):
    path = Path(path)
    return path if path.is_absolute() else (ROOT / path)


def compile_and_run(artifact, cc, includes, directory, args):
    """Compiles the suite and every Core source file of a scratch tree; returns (compile result, run result)."""
    binary = directory / 'suite'
    command = [cc] + CC_FLAGS + ['-I' + str(includes[0]), '-I' + str(includes[1]), '-I' + str(directory / 'src'),
                                 str(directory / 'tests/serial_capture.c'),
                                 *[str(path) for path in sorted((directory / 'src').glob('*.c'))], '-o', str(binary)]
    built = artifact.execute(command, timeout=CHILD_TIMEOUT)
    if built.returncode != 0:
        return built, None
    return built, artifact.execute([binary] + args, timeout=CHILD_TIMEOUT)


def make_tree(parent, core_text, suite_text):
    tree = Path(tempfile.mkdtemp(prefix='mutant-', dir=parent))
    (tree / 'src').mkdir()
    (tree / 'tests').mkdir()
    for name, text in core_text.items():
        (tree / 'src' / name).write_text(text, encoding='utf-8')
    (tree / 'tests/serial_capture.c').write_text(suite_text, encoding='utf-8')
    return tree


def apply_mutation(core, old, new):
    """core maps each Core file name (sources and the internal header) to its text; the anchor must match exactly once."""
    assert new != old, 'mutation does not change the text'
    count = sum(text.count(old) for text in core.values())
    assert count == 1, 'mutation anchor matches %d times, not exactly once' % count
    return {name: text.replace(old, new) for name, text in core.items()}


def run_mutant(artifact, cc, includes, parent, core, suite, mutation):
    ident, old, new, group = mutation
    tree = make_tree(parent, apply_mutation(core, old, new), suite)
    built, ran = compile_and_run(artifact, cc, includes, tree, ['--group', group])
    assert built.returncode == 0, 'lane error: mutant %s did not compile: %s' % (ident, built.stderr[-300:])
    first = ran.stderr.splitlines()[0] if ran.stderr.splitlines() else ''
    if ran.returncode == 0:
        return 'survived', ''
    assert ran.returncode == 1 and first.startswith('FAIL group=' + group), \
        'lane error: mutant %s ended with exit %d and "%s" instead of a failure in group %s' % (ident, ran.returncode, first[:80], group)
    # The suite prints __FILE__, which is absolute inside the scratch tree; keep only the part that names the repository file.
    return 'killed', first.replace(str(tree) + '/', '')


def mutation_lane(args):
    artifact = module('compiled_artifact', ROOT / 'tools/compiled_artifact.py')
    cc = str(args.cc)
    includes = (absolute(args.include), absolute(args.generated))
    core = {Path(item).name: read_text(absolute(item), 262144) for item in args.core}
    assert HEADER not in core, 'the internal header is read by the lane, not passed as a source'
    core[HEADER] = read_text(ROOT / 'src' / HEADER, 262144)
    suite = read_text(absolute(args.suite), 1048576)
    assert len(core) >= 3, 'the Core source list is incomplete'
    assert len({item[0] for item in MUTATIONS}) == EXPECTED_MUTANTS, 'mutant ids are not unique'
    with tempfile.TemporaryDirectory(prefix='dreamblast-serial-lane-') as scratch:
        parent = Path(scratch)
        # baseline control: the unmutated copy compiles and passes every group, so a broken environment cannot look like kills
        tree = make_tree(parent, core, suite)
        built, ran = compile_and_run(artifact, cc, includes, tree, [])
        assert built.returncode == 0, 'baseline did not compile: ' + built.stderr[-400:]
        assert ran.returncode == 0 and 'PASS: serial_capture' in ran.stdout, 'baseline suite failed: ' + ran.stderr[-400:]
        print('BASELINE unmutated copy passes every serial_capture group')
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            outcomes = list(pool.map(lambda item: run_mutant(artifact, cc, includes, parent, core, suite, item), MUTATIONS))
        killed = sum(1 for outcome, _ in outcomes if outcome == 'killed')
        for item, (outcome, first) in zip(MUTATIONS, outcomes):
            assert str(parent) not in first, 'lane error: the first failing line of %s still names the scratch tree' % item[0]
            print('MUTANT %s %s by group %s' % (item[0], outcome, item[3]))
            print('FIRST-FAILURE %s %s' % (item[0], first))
        assert killed == EXPECTED_MUTANTS, 'survivors: ' + ', '.join(item[0] for item, (outcome, _) in zip(MUTATIONS, outcomes) if outcome != 'killed')
        # lane self-controls, counted: each is rejected for its own reason
        selfs = 0
        for label, fragment, action in (
                ('zero-matches', 'matches 0 times', lambda: apply_mutation(core, 'no such anchor in the core', 'x')),
                ('two-matches', 'matches 2 times', lambda: apply_mutation(core, 'tmu_refresh(machine);', 'tmu_refresh(machine); /* twice */')),
                ('unchanged', 'does not change the text', lambda: apply_mutation(core, CCR_RULE, CCR_RULE))):
            try:
                action()
            except AssertionError as error:
                assert fragment in str(error), 'self-control %s rejected for the wrong reason: %s' % (label, error)
                print('SELF-CONTROL %s rejected: %s' % (label, str(error)[:80]))
                selfs += 1
            else:
                raise RuntimeError('Lane accepted incorrect ' + label)
        assert run_mutant(artifact, cc, includes, parent, core, suite, COMMENT_ONLY)[0] == 'survived', \
            'a comment-only edit must be reported as survived'
        print('SELF-CONTROL comment-only reported as survived')
        selfs += 1
        assert selfs == EXPECTED_SELF_CONTROLS, 'ran %d self-controls, expected %d' % (selfs, EXPECTED_SELF_CONTROLS)
    print('PASS: serial_mutation_lane baseline=pass killed=%d/%d self-controls=%d/%d' % (killed, EXPECTED_MUTANTS, selfs, EXPECTED_SELF_CONTROLS))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', required=True)
    parser.add_argument('--include', required=True)
    parser.add_argument('--generated', required=True)
    parser.add_argument('--suite', required=True)
    parser.add_argument('--core', nargs='+', required=True)
    mutation_lane(parser.parse_args())
