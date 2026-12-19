"""Print the milestone-close split report over one git range.

Every path in the range is classified by the first matching rule in a tracked JSON file, so one definition decides
what counts as source, product tools, verification and docs churn. Churn is the sum of added and removed lines from
`git log --numstat -M`, never a working-tree or summary diff. Renames are paired; a cross-class rename is printed as
MOVED and counted under its destination; a binary row is counted apart from line churn; a delete counts its removed
lines. An unclassified path or an empty range exits nonzero, so the report cannot silently miscount.

The report is a prompt for questions, not a target. It reads git metadata in the named repository only, never the
private planning workspace, and writes nothing. Standard library only."""

import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
CLASSES = ('docs', 'source', 'product-tools', 'verification')
EXCLUDED = 'excluded'
KNOWN = CLASSES + (EXCLUDED,)


class UsageError(Exception):
    """A caller mistake: an unreadable rule file, an unknown class or a ref that does not resolve."""


def compile_glob(glob):
    """A rule glob where `*` and `?` stay inside one path segment and `**` crosses segments."""
    parts = []
    index = 0
    while index < len(glob):
        character = glob[index]
        if character == '*':
            if glob[index:index + 2] == '**':
                parts.append('.*')
                index += 2
                continue
            parts.append('[^/]*')
        elif character == '?':
            parts.append('[^/]')
        else:
            parts.append(re.escape(character))
        index += 1
    return re.compile('^' + ''.join(parts) + '$')


def load_rules(path):
    """The ordered (class, pattern) rules; every malformed shape is a usage error."""
    try:
        data = json.loads(path.read_text(encoding='utf-8'))
    except OSError as error:
        raise UsageError('cannot read the rule file: ' + type(error).__name__)
    except ValueError as error:
        raise UsageError('the rule file is not JSON: ' + str(error))
    if not isinstance(data, dict) or data.get('schema') != 1:
        raise UsageError('the rule file must carry schema 1')
    rules = data.get('rules')
    if not isinstance(rules, list) or not rules:
        raise UsageError('the rule file needs a nonempty rules list')
    compiled = []
    for rule in rules:
        if not isinstance(rule, dict) or set(rule) != {'class', 'glob'}:
            raise UsageError('every rule needs exactly a class and a glob')
        name, glob = rule['class'], rule['glob']
        if not isinstance(name, str) or name not in KNOWN:
            raise UsageError('unknown class in the rule file: ' + str(name))
        if not isinstance(glob, str) or not glob:
            raise UsageError('every rule needs a nonempty glob')
        compiled.append((name, compile_glob(glob)))
    return compiled


def classify(path, rules):
    """The first matching class, or None when no rule matches."""
    for name, pattern in rules:
        if pattern.match(path):
            return name
    return None


def resolve(repo, ref):
    """The full commit id a ref names; a ref that does not resolve is a usage error."""
    result = subprocess.run(['git', '-C', str(repo), 'rev-parse', '--verify', '--quiet', ref + '^{commit}'],
                            capture_output=True, text=True)
    value = result.stdout.strip()
    if result.returncode != 0 or re.fullmatch(r'[0-9a-f]{40}', value) is None:
        raise UsageError('ref does not resolve to a commit: ' + ref)
    return value


def count_commits(repo, base, head):
    result = subprocess.run(['git', '-C', str(repo), 'rev-list', '--count', base + '..' + head],
                            capture_output=True, text=True)
    if result.returncode != 0:
        raise UsageError('cannot count the range: ' + result.stderr.strip()[:120])
    return int(result.stdout.strip())


def read_numstat(repo, base, head):
    result = subprocess.run(['git', '-C', str(repo), 'log', '--numstat', '-M', '-z', '--format=',
                             base + '..' + head], capture_output=True)
    if result.returncode != 0:
        raise UsageError('cannot read the range churn: ' + result.stderr.decode('utf-8', 'replace').strip()[:120])
    return result.stdout


def textual_rename(path):
    """The old and new path of git's non-NUL `old => new` form, or None when the path is not a rename."""
    if '{' in path and '}' in path:
        prefix, rest = path.split('{', 1)
        inside, suffix = rest.split('}', 1)
        if ' => ' in inside:
            old, new = inside.split(' => ', 1)
            return prefix + old + suffix, prefix + new + suffix
    if ' => ' in path:
        return tuple(path.split(' => ', 1))
    return None


def parse_numstat(raw):
    """(added, removed, old, new) rows; new is None for a plain path, and a rename carries both paths."""
    rows = []
    tokens = raw.split(b'\0')
    index = 0
    while index < len(tokens):
        token = tokens[index]
        if not token:
            index += 1
            continue
        fields = token.decode('utf-8', 'replace').split('\t', 2)
        if len(fields) != 3:
            raise UsageError('unexpected numstat row: ' + token[:80].decode('utf-8', 'replace'))
        added, removed, path = fields
        if path == '':
            old = tokens[index + 1].decode('utf-8', 'replace') if index + 1 < len(tokens) else ''
            new = tokens[index + 2].decode('utf-8', 'replace') if index + 2 < len(tokens) else ''
            if not old or not new:
                raise UsageError('a rename row is missing a path')
            rows.append((added, removed, old, new))
            index += 3
            continue
        pair = textual_rename(path)
        rows.append((added, removed, pair[0], pair[1]) if pair else (added, removed, path, None))
        index += 1
    return rows


def summarize(rows, rules):
    """Per-class churn, binary counts, moves, unclassified paths and the file total."""
    counts = {name: {'added': 0, 'removed': 0, 'files': 0} for name in CLASSES}
    binary = {name: 0 for name in CLASSES}
    moved = []
    unclassified = set()
    files = 0
    for added, removed, old, new in rows:
        if new is None:
            targets = [(old, classify(old, rules))]
        else:
            targets = [(old, classify(old, rules)), (new, classify(new, rules))]
        for path, name in targets:
            if name is None:
                unclassified.add(path)
        names = [name for _, name in targets]
        if any(name is None for name in names):
            continue
        if EXCLUDED in names:
            counted = [(path, name) for path, name in targets if name != EXCLUDED]
            if len(counted) != 1:
                continue
            _, destination = counted[0]
            if added == '-' and removed == '-':
                binary[destination] += 1
                files += 1
                continue
            counts[destination]['added'] += int(added)
            counts[destination]['removed'] += int(removed)
            counts[destination]['files'] += 1
            files += 1
            continue
        destination = names[-1]
        if new is not None and names[0] != names[-1]:
            moved.append((old, new))
        if added == '-' and removed == '-':
            binary[destination] += 1
            files += 1
            continue
        counts[destination]['added'] += int(added)
        counts[destination]['removed'] += int(removed)
        counts[destination]['files'] += 1
        files += 1
    return counts, binary, moved, unclassified, files


def report(base, head, commits, counts, binary, moved, unclassified, files, visible):
    total_added = sum(counts[name]['added'] for name in CLASSES)
    total_removed = sum(counts[name]['removed'] for name in CLASSES)
    lines = ['SPLIT base=%s head=%s commits=%d files=%d added=%d removed=%d'
             % (base, head, commits, files, total_added, total_removed)]
    for name in CLASSES:
        lines.append('CLASS %s added=%d removed=%d files=%d'
                     % (name, counts[name]['added'], counts[name]['removed'], counts[name]['files']))
    for name in CLASSES:
        if binary[name]:
            lines.append('BINARY %s files=%d' % (name, binary[name]))
    for old, new in sorted(moved):
        lines.append('MOVED %s -> %s' % (old, new))
    source_churn = counts['source']['added'] + counts['source']['removed']
    verification_churn = counts['verification']['added'] + counts['verification']['removed']
    ratio = 'undefined' if source_churn == 0 else '%.2f' % (verification_churn / source_churn)
    lines.append('RATIO verification:source=%s' % ratio)
    product = counts['product-tools']['added'] + counts['product-tools']['removed']
    grand = sum(counts[name]['added'] + counts[name]['removed'] for name in CLASSES)
    share = 100.0 * product / grand if grand else 0.0
    lines.append('PRODUCT product-tools added=%d removed=%d total=%d share=%.1f%%'
                 % (counts['product-tools']['added'], counts['product-tools']['removed'], product, share))
    if visible is not None:
        lines.append('VISIBLE ' + visible)
    for path in sorted(unclassified):
        lines.append('UNCLASSIFIED ' + path)
    print('\n'.join(lines))
    return 1 if unclassified else 0


def main(argv=None):
    parser = argparse.ArgumentParser(prog='split_report', description='Print added and removed churn per class.')
    parser.add_argument('--repo', default=str(ROOT), help='the repository to read (default: this tool repository)')
    parser.add_argument('--base', required=True, help='the range base ref')
    parser.add_argument('--head', default='HEAD', help='the range head ref (default: HEAD)')
    parser.add_argument('--classes', default=str(ROOT / 'tests' / 'path-classes.json'),
                        help='the ordered classification rules (default: tests/path-classes.json)')
    parser.add_argument('--visible', help='the milestone record text for the VISIBLE line')
    arguments = parser.parse_args(argv)
    repo = Path(arguments.repo)
    try:
        rules = load_rules(Path(arguments.classes))
        base = resolve(repo, arguments.base)
        head = resolve(repo, arguments.head)
        commits = count_commits(repo, base, head)
        if commits == 0:
            print('REFUSED empty_range')
            return 1
        rows = parse_numstat(read_numstat(repo, base, head))
    except UsageError as error:
        print('split_report: ' + str(error), file=sys.stderr)
        return 2
    counts, binary, moved, unclassified, files = summarize(rows, rules)
    return report(base, head, commits, counts, binary, moved, unclassified, files, arguments.visible)


if __name__ == '__main__':
    sys.exit(main())
