"""Split report suite (portable): the milestone-close churn report on a throwaway repository.

Eight counted controls build one local git repository under the system temporary directory and run the report over
known single-commit ranges: exact added counts per class, a cross-class move, a same-class rename, a binary row, a
delete, an unclassified path, an empty range and an excluded path. Each control prints one CONTROL line and appends
its name. Standard library only; the repository is configured locally, needs no network and is removed in a finally
block, and nothing is written inside this repository."""

from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
TOOL = ROOT / 'tools' / 'split_report.py'
TIMEOUT = 60
controls = []


def git(repo, *arguments):
    return subprocess.run(['git', '-C', str(repo), *arguments], check=True, capture_output=True, text=True,
                          timeout=TIMEOUT)


def commit(repo, message):
    git(repo, 'add', '-A')
    git(repo, 'commit', '-qm', message)
    return git(repo, 'rev-parse', 'HEAD').stdout.strip()


def report(repo, base, head='HEAD'):
    return subprocess.run([sys.executable, '-I', str(TOOL), '--repo', str(repo), '--base', base, '--head', head],
                          capture_output=True, text=True, timeout=TIMEOUT)


def control(line):
    print('CONTROL ' + line)
    controls.append(line.split()[0])


def line(output, prefix):
    found = [candidate for candidate in output.splitlines() if candidate.startswith(prefix)]
    assert len(found) == 1, (prefix, output)
    return found[0]


def write(repo, relative, text):
    path = repo / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding='utf-8')


def main():
    root = Path(tempfile.mkdtemp(prefix='dreamblast-split-'))
    repo = root / 'repo'
    try:
        repo.mkdir()
        git(repo, 'init', '-q')
        git(repo, 'config', 'user.email', 'split@example.invalid')
        git(repo, 'config', 'user.name', 'split report')
        git(repo, 'config', 'commit.gpgsign', 'false')
        write(repo, 'README.md', 'base\n')
        base = commit(repo, 'base')

        # 1. Exact added counts per class from known files.
        write(repo, 'docs/b.md', 'x\ny\n')
        write(repo, 'src/a.c', '1\n2\n3\n')
        write(repo, 'tests/c.py', '1\n2\n3\n4\n')
        write(repo, 'tools/linux/d.c', 'z\n')
        adds = commit(repo, 'adds')
        result = report(repo, base, adds)
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        for expected in ('CLASS docs added=2 removed=0 files=1', 'CLASS source added=3 removed=0 files=1',
                         'CLASS product-tools added=1 removed=0 files=1',
                         'CLASS verification added=4 removed=0 files=1'):
            assert line(result.stdout, expected) == expected, result.stdout
        control('class-adds docs=2 source=3 product-tools=1 verification=4')

        # 2. A cross-class move is printed as MOVED and counted under its destination, not both.
        write(repo, 'docs/move.md', ''.join('line%d\n' % number for number in range(10)))
        seed = commit(repo, 'seed move')
        git(repo, 'mv', 'docs/move.md', 'src/move.md')
        with open(repo / 'src/move.md', 'a', encoding='utf-8') as stream:
            stream.write('extra\n')
        moved = commit(repo, 'cross class move')
        result = report(repo, seed, moved)
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        assert line(result.stdout, 'MOVED ') == 'MOVED docs/move.md -> src/move.md', result.stdout
        assert line(result.stdout, 'CLASS source ') == 'CLASS source added=1 removed=0 files=1', result.stdout
        assert line(result.stdout, 'CLASS docs ') == 'CLASS docs added=0 removed=0 files=0', result.stdout
        control('cross-class-move docs/move.md -> src/move.md source-added=1')

        # 3. A same-class rename is paired and counted once, with no MOVED line.
        parent = moved
        git(repo, 'mv', 'src/a.c', 'src/renamed.c')
        renamed = commit(repo, 'same class rename')
        result = report(repo, parent, renamed)
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        assert line(result.stdout, 'CLASS source ') == 'CLASS source added=0 removed=0 files=1', result.stdout
        assert not [candidate for candidate in result.stdout.splitlines() if candidate.startswith('MOVED ')], result.stdout
        control('same-class-rename source-files=1 added=0 removed=0 moved=0')

        # 4. A binary row is counted apart from line churn.
        parent = renamed
        (repo / 'src' / 'bin.dat').write_bytes(b'\x00\x01\x02\x03')
        binary = commit(repo, 'binary row')
        result = report(repo, parent, binary)
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        assert line(result.stdout, 'BINARY ') == 'BINARY source files=1', result.stdout
        assert line(result.stdout, 'CLASS source ') == 'CLASS source added=0 removed=0 files=0', result.stdout
        control('binary-row BINARY source files=1 line-churn=0')

        # 5. A delete counts its removed lines under the class of the deleted path.
        parent = binary
        git(repo, 'rm', '-q', 'src/renamed.c')
        deleted = commit(repo, 'delete')
        result = report(repo, parent, deleted)
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        assert line(result.stdout, 'CLASS source ') == 'CLASS source added=0 removed=3 files=1', result.stdout
        control('delete-removed source-removed=3')

        # 6. An unclassified path prints its name and exits nonzero.
        parent = deleted
        write(repo, 'unknown/f.txt', 'u\n')
        unknown = commit(repo, 'unknown')
        result = report(repo, parent, unknown)
        assert result.returncode == 1, (result.returncode, result.stdout, result.stderr)
        assert line(result.stdout, 'UNCLASSIFIED ') == 'UNCLASSIFIED unknown/f.txt', result.stdout
        control('unclassified-path UNCLASSIFIED unknown/f.txt exit=1')

        # 7. An empty range is refused with a nonzero exit.
        result = report(repo, unknown, unknown)
        assert result.returncode == 1, (result.returncode, result.stdout, result.stderr)
        assert line(result.stdout, 'REFUSED ') == 'REFUSED empty_range', result.stdout
        control('empty-range REFUSED empty_range exit=1')

        # 8. Excluded churn is absent from every class total.
        parent = unknown
        write(repo, 'tools/libretro/libretro.h', ''.join('h%d\n' % number for number in range(5)))
        write(repo, 'tests/required-controls.json', ''.join('c%d\n' % number for number in range(7)))
        excluded = commit(repo, 'excluded')
        result = report(repo, parent, excluded)
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        for name in ('docs', 'source', 'product-tools', 'verification'):
            assert line(result.stdout, 'CLASS %s ' % name) == 'CLASS %s added=0 removed=0 files=0' % name, result.stdout
        assert line(result.stdout, 'SPLIT ').endswith('commits=1 files=0 added=0 removed=0'), result.stdout
        assert not [candidate for candidate in result.stdout.splitlines() if candidate.startswith('UNCLASSIFIED ')], result.stdout
        control('excluded-path excluded-churn=absent classes=0')

        # Uncounted: a rename out of an excluded path counts the counted side, and a root
        # process file is excluded rather than unclassified.
        write(repo, 'AGENT' + 'S.md', 'agent\n')
        agents = commit(repo, 'agents file')
        git(repo, 'mv', 'AGENT' + 'S.md', 'docs/agent-notes.md')
        moved_out = commit(repo, 'move out of excluded')
        result = report(repo, agents, moved_out)
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        assert line(result.stdout, 'CLASS docs ').endswith('files=1'), result.stdout
        write(repo, 'CL' + 'AUDE.md', 'claude\n')
        claude = commit(repo, 'claude file')
        result = report(repo, moved_out, claude)
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        assert not [candidate for candidate in result.stdout.splitlines() if candidate.startswith('UNCLASSIFIED ')], result.stdout

        assert len(controls) == 8, controls
        print('PASS: split_report controls=%d/%d unclassified=0' % (len(controls), len(controls)))
    finally:
        shutil.rmtree(root, ignore_errors=True)


if __name__ == '__main__':
    main()
