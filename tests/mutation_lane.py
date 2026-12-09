"""Shared machinery of the named-mutant lanes (stdlib only, imported by path, never run on its own).

A lane holds a table of exact-once textual edits of a scratch copy of the Core. This module provides the generic
pieces: bounded reads, the scratch tree, the exact-once edit, the compile of the suite with every Core source of the
copy, and the judgement of one mutant (killed only by exit status 1 and a first stderr line `FAIL group=<g>` for the
group the table names, and, when the row carries a fifth element, ` case=<id> ` for the case it names). Everything is written inside a private temporary directory; nothing is written in the
repository and no network is used. The suite name, the group argument, the Core file list and the extra fixture files
are parameters, so one module serves every lane that uses it."""
import importlib.util
from pathlib import Path
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
CC_FLAGS = ['-std=c17', '-O1', '-Wall', '-Wextra', '-Wpedantic']
CHILD_TIMEOUT = 60
HEADER = 'db_internal.h'
CORE_BOUND = 262144
SUITE_BOUND = 1048576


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


def load_core(core_paths):
    """Core file name to text for the passed sources plus the internal header, which the lane reads itself."""
    core = {Path(item).name: read_text(absolute(item), CORE_BOUND) for item in core_paths}
    assert HEADER not in core, 'the internal header is read by the lane, not passed as a source'
    core[HEADER] = read_text(ROOT / 'src' / HEADER, CORE_BOUND)
    assert len(core) >= 3, 'the Core source list is incomplete'
    return core


def compile_and_run(artifact, cc, includes, directory, args, suite_name):
    """Compiles the suite and every Core source file of a scratch tree; returns (compile result, run result)."""
    binary = directory / 'suite'
    command = [cc] + CC_FLAGS + ['-I' + str(includes[0]), '-I' + str(includes[1]),
                                 '-I' + str(directory / 'tests'), '-I' + str(directory / 'tests/fixtures/sh4'),
                                 '-I' + str(directory / 'src'),
                                 str(directory / suite_name),
                                 *[str(path) for path in sorted((directory / 'src').glob('*.c'))], '-o', str(binary)]
    built = artifact.execute(command, timeout=CHILD_TIMEOUT)
    if built.returncode != 0:
        return built, None
    return built, artifact.execute([binary] + args, timeout=CHILD_TIMEOUT)


def make_tree(parent, core_text, suite_text, suite_name, extra_files=None):
    """Scratch tree: src/ holds the Core files, suite_name the suite, extra_files (relative path to text) the fixtures."""
    tree = Path(tempfile.mkdtemp(prefix='mutant-', dir=parent))
    (tree / 'src').mkdir()
    for name, text in core_text.items():
        (tree / 'src' / name).write_text(text, encoding='utf-8')
    for relative, text in [(suite_name, suite_text)] + sorted((extra_files or {}).items()):
        target = tree / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding='utf-8')
    return tree


def apply_mutation(core, old, new):
    """core maps each Core file name (sources and the internal header) to its text; the anchor must match exactly once."""
    assert new != old, 'mutation does not change the text'
    count = sum(text.count(old) for text in core.values())
    assert count == 1, 'mutation anchor matches %d times, not exactly once' % count
    return {name: text.replace(old, new) for name, text in core.items()}


def judge(artifact, cc, includes, parent, core, suite, ident, expected_group, run_group, suite_name, extra_files,
          expected_case=None):
    """Runs one already edited copy with --group run_group and requires a failure in expected_group.

    Returns ('survived', '') for a copy that passes and ('killed', first stderr line) for a failure in the expected
    group; a compile error or a failure anywhere else is a lane error. When expected_case is given, the first stderr
    line must also hold the text ` case=<id> ` (the case id that the suite prints for the failing literal)."""
    tree = make_tree(parent, core, suite, suite_name, extra_files)
    built, ran = compile_and_run(artifact, cc, includes, tree, ['--group', run_group], suite_name)
    assert built.returncode == 0, 'lane error: mutant %s did not compile: %s' % (ident, built.stderr[-300:])
    assert built.stderr.strip() == '', 'lane error: mutant %s compiled with a warning: %s' % (ident, built.stderr[-300:])
    first = ran.stderr.splitlines()[0] if ran.stderr.splitlines() else ''
    if ran.returncode == 0:
        return 'survived', ''
    assert ran.returncode == 1 and first.startswith('FAIL group=' + expected_group), \
        'lane error: mutant %s ended with exit %d and "%s" instead of a failure in group %s' % (ident, ran.returncode, first[:80], expected_group)
    assert expected_case is None or (' case=' + expected_case + ' ') in first, \
        'lane error: mutant %s was killed in group %s but not by case %s: "%s"' % (ident, expected_group, expected_case, first[:120])
    # The suite prints __FILE__, which is absolute inside the scratch tree; keep only the part that names the repository file.
    return 'killed', first.replace(str(tree) + '/', '')


def run_mutant(artifact, cc, includes, parent, core, suite, mutation, suite_name, extra_files, run_group=None):
    # A table row is (id, anchor, replacement, group) with an optional fifth element, the case id that must fire.
    assert len(mutation) in (4, 5), 'a mutation row has four or five elements'
    ident, old, new, group = mutation[:4]
    return judge(artifact, cc, includes, parent, apply_mutation(core, old, new), suite, ident, group,
                 group if run_group is None else run_group, suite_name, extra_files, mutation[4] if len(mutation) == 5 else None)
