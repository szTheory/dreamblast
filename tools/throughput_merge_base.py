"""Compare guest retired counts and the final-state hash with the merge base.

The head arm is the Release build directory produced by the existing build. A detached worktree of the merge base is
created under a temporary directory, the current driver source is copied over the base driver so both arms run the
same code, and only the throughput target is built there. Retired counts and the final-state hash are compared
exactly; wall seconds are reported and never gated. Standard library only."""
import argparse
import json
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
throughput = runpy.run_path(str(ROOT / 'tools/throughput.py'))
Refusal = throughput['Refusal']
encode_guest = throughput['encode_guest']
sample = throughput['sample']
write_atomic = throughput['write_atomic']
header_revision = throughput['_header_revision']
cmake_cache = throughput['_cmake_cache']
sha256_file = throughput['sha256_file']
WORKLOADS = throughput['WORKLOADS']

INSTRUCTIONS = 50000000
MIN_INSTRUCTIONS = 1000000
HASH = re.compile(r'[0-9a-f]{16}')
DRIVER = 'tools/throughput.c'


def _require(condition, reason):
    if not condition:
        raise Refusal(reason)


def _tail(result, limit=400):
    text = (result.stderr or result.stdout or '').strip()
    return text[-limit:]


def _run(command, label, timeout, cwd=ROOT):
    try:
        result = subprocess.run(command, cwd=cwd, capture_output=True, text=True, timeout=timeout)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise Refusal(label + ' failed: ' + str(error)) from error
    if result.returncode != 0:
        raise Refusal(label + ' failed: ' + (_tail(result) or 'exit ' + str(result.returncode)))
    return result.stdout


def _rev_parse(ref):
    result = subprocess.run(['git', 'rev-parse', '--verify', '--quiet', ref], cwd=ROOT,
                            capture_output=True, text=True, timeout=30)
    value = result.stdout.strip()
    return value if result.returncode == 0 and value else None


def _merge_base(ref):
    result = subprocess.run(['git', 'merge-base', ref, 'HEAD'], cwd=ROOT,
                            capture_output=True, text=True, timeout=60)
    value = result.stdout.strip()
    return value if result.returncode == 0 and value else None


def _commits_behind(commit):
    return int(_run(['git', 'rev-list', '--count', commit + '..HEAD'], 'counting commits behind', 60).strip())


def _head_parent(head):
    commit = _rev_parse('HEAD^')
    _require(commit is not None, 'HEAD has no parent commit to compare with')
    return commit


def resolve_base(base_ref):
    """Resolve the comparison base: an explicit ref, then origin/main, main and public/main, then HEAD^.

    A missing implicit ref is skipped; an empty merge base or one equal to HEAD selects HEAD^ and stops. When no
    explicit ref is given and origin/main is absent, a candidate more than one commit behind HEAD is skipped. Every
    skipped candidate and its distance is returned so the artifact records why the chosen base was used."""
    head = _rev_parse('HEAD')
    _require(head is not None, 'cannot read the head commit')
    explicit = base_ref is not None
    candidates = [base_ref] if explicit else ['origin/main', 'main', 'public/main']
    origin_present = explicit or _rev_parse('origin/main') is not None
    skipped = []
    for ref in candidates:
        commit = _rev_parse(ref)
        if commit is None:
            if explicit:
                raise Refusal('the requested base ref ' + ref + ' does not resolve')
            continue
        merge = _merge_base(ref)
        if merge is None or merge == head:
            return {'ref': 'HEAD^', 'commit': _head_parent(head), 'reason': 'head-parent',
                    'commits_behind': 1, 'skipped': skipped}
        behind = _commits_behind(merge)
        if not explicit and not origin_present and behind > 1:
            skipped.append({'ref': ref, 'commit': merge, 'commits_behind': behind})
            continue
        if behind > 1:
            print('merge-base: warning: base ' + merge + ' is ' + str(behind) + ' commits behind HEAD; ' +
                  'the retired and hash comparison is still exact', file=sys.stderr)
        return {'ref': ref, 'commit': merge, 'reason': 'merge-base', 'commits_behind': behind,
                'skipped': skipped}
    return {'ref': 'HEAD^', 'commit': _head_parent(head), 'reason': 'ref-missing',
            'commits_behind': 1, 'skipped': skipped}


def remove_base_worktree(repo, parent, worktree):
    subprocess.run(['git', 'worktree', 'remove', '--force', str(worktree)], cwd=repo,
                   capture_output=True, text=True, timeout=120)
    shutil.rmtree(parent, ignore_errors=True)


def base_has_driver(repo, commit):
    """Whether the base tree contains the throughput driver at all.

    A partial snapshot base (for example a spec-freeze root commit) has no driver and no
    comparable core, so the comparison is inapplicable rather than failing."""
    result = subprocess.run(['git', '-C', str(repo), 'cat-file', '-e', commit + ':' + DRIVER],
                            capture_output=True)
    return result.returncode == 0


def prepare_base_worktree(repo, base_commit, head_driver):
    """Create a detached worktree of the base commit and overlay the current driver on it.

    The overlay is asserted by its SHA-256 and the worktree status must name no other tracked path."""
    parent = Path(tempfile.mkdtemp(prefix='dreamblast-merge-base-'))
    worktree = parent / 'base'
    try:
        _run(['git', 'worktree', 'prune'], 'pruning worktrees', 60, cwd=repo)
        _run(['git', 'worktree', 'add', '--detach', str(worktree), base_commit],
             'creating the base worktree', 120, cwd=repo)
        target = worktree / DRIVER
        shutil.copyfile(head_driver, target)
        digest = sha256_file(target)
        _require(digest == sha256_file(head_driver), 'the overlaid driver does not match the head driver')
        status = _run(['git', 'status', '--porcelain', '--untracked-files=no'],
                      'reading the base worktree status', 60, cwd=worktree)
        lines = [line for line in status.splitlines() if line.strip()]
        if not lines:
            changed, reason = [], 'driver_already_matches'
        elif lines == [' M ' + DRIVER]:
            changed, reason = [DRIVER], 'overlaid'
        else:
            raise Refusal('the base worktree differs in more than the driver: ' + ', '.join(lines[:5]))
    except BaseException:
        remove_base_worktree(repo, parent, worktree)
        raise
    return {'directory': parent, 'worktree': worktree, 'changed': changed, 'reason': reason,
            'sha256': digest}


def build_base(worktree, build, compiler):
    """Configure the base tree like the head and build only the throughput target."""
    _require(isinstance(compiler, str) and compiler, 'the head build has no compiler path')
    _run(['cmake', '-S', str(worktree), '-B', str(build),
          '-DCMAKE_BUILD_TYPE=Release', '-DDREAMBLAST_SANITIZERS=OFF',
          '-DDREAMBLAST_PLAYER=OFF', '-DDREAMBLAST_LIBRETRO=OFF',
          '-DBUILD_TESTING=OFF', '-DCMAKE_C_COMPILER=' + compiler],
         'base build failed: configure', 600)
    _run(['cmake', '--build', str(build), '--target', 'dreamblast-throughput', '--parallel', '4'],
         'base build failed: build', 900)


def read_arm(build, source):
    """One arm: its throughput binary, build identity and API revision, read without the compile-database checks."""
    build = Path(build)
    targets = build / 'targets-Release.json'
    identity_path = build / 'identity-Release.txt'
    _require(targets.is_file(), 'the build has no targets-Release.json: ' + str(build))
    _require(identity_path.is_file(), 'the build has no identity-Release.txt: ' + str(build))
    metadata = json.loads(targets.read_text())
    _require(metadata.get('sanitizers') == 'OFF', 'the arm is not a sanitizers-off build')
    binary = Path(metadata.get('throughput', ''))
    _require(binary.is_file(), 'the throughput binary is missing; build the dreamblast-throughput target')
    identity = identity_path.read_text().strip()
    _require(identity.startswith('dreamblast-') and len(identity) == len('dreamblast-') + 64,
             'the build identity is malformed')
    return {'binary': binary, 'identity': identity, 'api_revision': header_revision(source)}


def compare_samples(base, head, instructions):
    """Require both arms to report the requested retired count and the same well-formed final-state hash.

    Wall seconds are never read here, so a time difference cannot change the outcome."""
    for label, record in (('base', base), ('head', head)):
        _require(isinstance(record, dict), label + ' sample is malformed')
        retired = record.get('retired')
        _require(type(retired) is int and retired == instructions,
                 label + ' retired count differs from the requested work')
        value = record.get('final_state_hash')
        _require(isinstance(value, str) and HASH.fullmatch(value) is not None,
                 label + ' final-state hash is missing or malformed')
        _require(value != '0000000000000000', label + ' final-state hash is the all-zero sentinel')
    _require(base['retired'] == head['retired'], 'retired counts differ between the base and head arms')
    _require(base['final_state_hash'] == head['final_state_hash'],
             'final-state hash differs between the base and head arms')
    return {'retired_match': True, 'hash_match': True}


def _matches(base, head, instructions):
    return {'retired_match': base.get('retired') == instructions == head.get('retired'),
            'hash_match': base.get('final_state_hash') == head.get('final_state_hash')}


def _sample_view(record):
    return {'seconds': record['seconds'], 'retired': record['retired'],
            'final_state_hash': record.get('final_state_hash')}


def measure(base_arm, head_arm, instructions):
    workloads = {}
    failure = None
    with tempfile.TemporaryDirectory(prefix='dreamblast-merge-base-guest-') as scratch:
        guest = encode_guest(scratch)
        for name in WORKLOADS:
            base_sample = sample(base_arm['binary'], base_arm['identity'], name, instructions, guest,
                                 base_arm['api_revision'], include_record=True, require_hash=True)
            head_sample = sample(head_arm['binary'], head_arm['identity'], name, instructions, guest,
                                 head_arm['api_revision'], include_record=True, require_hash=True)
            matched = _matches(base_sample, head_sample, instructions)
            try:
                compare_samples(base_sample, head_sample, instructions)
            except Refusal as error:
                if failure is None:
                    failure = str(error)
            workloads[name] = {'base': _sample_view(base_sample), 'head': _sample_view(head_sample),
                               'retired_match': matched['retired_match'], 'hash_match': matched['hash_match']}
    return workloads, failure


def _seconds(value):
    return '%.6f' % value


def append_summary(path, artifact):
    lines = ['## Throughput merge-base comparison', '',
             '| Field | Value |', '| --- | --- |',
             '| base | ' + artifact['base']['ref'] + ' ' + artifact['base']['commit'] + ' |',
             '| head | ' + artifact['head']['commit'] + ' |',
             '| driver sha256 | ' + artifact['overlay']['sha256'] + ' |',
             '| instructions | ' + str(artifact['instructions']) + ' |',
             '| outcome | ' + artifact['outcome'] + ' |', '',
             '| Workload | Base seconds | Head seconds | Retired | Hash match |',
             '| --- | --- | --- | --- | --- |']
    for name in WORKLOADS:
        row = artifact['workloads'][name]
        lines.append('| ' + name + ' | ' + _seconds(row['base']['seconds']) + ' | ' +
                     _seconds(row['head']['seconds']) + ' | ' + str(row['head']['retired']) + ' | ' +
                     ('yes' if row['hash_match'] else 'no') + ' |')
    lines.append('')
    if artifact['outcome'] == 'passed':
        lines.append('retired and hash matched; time is reported, never gated')
    else:
        lines.append('retired and hash did not match: ' + artifact.get('reason', 'unknown'))
    lines.append('')
    with Path(path).open('a', encoding='utf-8') as stream:
        stream.write('\n'.join(lines))


def run(args):
    head_build = Path(args.build_dir).resolve()
    _require(args.output is not None, '--output is required outside self-test mode')
    _require(args.instructions >= MIN_INSTRUCTIONS,
             'instructions must be at least ' + str(MIN_INSTRUCTIONS))
    head_arm = read_arm(head_build, ROOT)
    compiler = cmake_cache(head_build).get('CMAKE_C_COMPILER', '')
    head_commit = _rev_parse('HEAD')
    _require(head_commit is not None, 'cannot read the head commit')
    head_driver = ROOT / DRIVER
    base = resolve_base(args.base_ref)
    print('merge-base: base ' + base['commit'] + ' ref=' + base['ref'] + ' reason=' + base['reason'] +
          ' commits_behind=' + str(base['commits_behind']), file=sys.stderr)
    for skipped in base['skipped']:
        print('merge-base: skipped ' + skipped['ref'] + ' at ' + skipped['commit'] + ' (' +
              str(skipped['commits_behind']) + ' commits behind HEAD)', file=sys.stderr)
    if not base_has_driver(ROOT, base['commit']):
        artifact = {'schema': 1, 'instructions': args.instructions, 'outcome': 'skipped',
                    'reason': 'base_lacks_throughput_driver',
                    'base': {'ref': base['ref'], 'commit': base['commit'], 'reason': base['reason'],
                             'commits_behind': base['commits_behind'], 'skipped': base['skipped'],
                             'api_revision': None, 'build_identity': None, 'driver_sha256': None},
                    'head': {'commit': head_commit, 'api_revision': head_arm['api_revision'],
                             'build_identity': head_arm['identity']},
                    'overlay': {'changed': [], 'sha256': None, 'reason': 'base_lacks_driver'},
                    'workloads': {}}
        write_atomic(Path(args.output), json.dumps(artifact, sort_keys=True, indent=2) + '\n')
        if args.summary is not None:
            with Path(args.summary).open('a', encoding='utf-8') as stream:
                stream.write('\n| field | value |\n|---|---|\n| outcome | skipped |\n'
                             '| reason | the base tree has no throughput driver |\n'
                             '| base commit | ' + base['commit'] + ' |\n'
                             '| head commit | ' + head_commit + ' |\n')
        print('PASS: throughput merge-base outcome=skipped reason=base_lacks_throughput_driver')
        return
    prepared = prepare_base_worktree(ROOT, base['commit'], head_driver)
    try:
        base_build = prepared['directory'] / 'base-build'
        build_base(prepared['worktree'], base_build, compiler)
        base_arm = read_arm(base_build, prepared['worktree'])
        workloads, failure = measure(base_arm, head_arm, args.instructions)
    finally:
        remove_base_worktree(ROOT, prepared['directory'], prepared['worktree'])
    artifact = {'schema': 1, 'instructions': args.instructions,
                'outcome': 'passed' if failure is None else 'failed',
                'base': {'ref': base['ref'], 'commit': base['commit'], 'reason': base['reason'],
                         'commits_behind': base['commits_behind'], 'skipped': base['skipped'],
                         'api_revision': base_arm['api_revision'],
                         'build_identity': base_arm['identity'],
                         'driver_sha256': prepared['sha256']},
                'head': {'commit': head_commit, 'api_revision': head_arm['api_revision'],
                         'build_identity': head_arm['identity']},
                'overlay': {'changed': prepared['changed'], 'sha256': prepared['sha256'],
                            'reason': prepared['reason']},
                'workloads': workloads}
    if failure is not None:
        artifact['reason'] = failure
    write_atomic(Path(args.output), json.dumps(artifact, sort_keys=True, indent=2) + '\n')
    if args.summary is not None:
        append_summary(args.summary, artifact)
    if failure is not None:
        raise Refusal(failure)
    print('PASS: throughput merge-base outcome=passed workloads=%d instructions=%d' %
          (len(WORKLOADS), args.instructions))


def self_test():
    base = {'retired': INSTRUCTIONS, 'final_state_hash': '0123456789abcdef', 'seconds': 0.1}
    head = {'retired': INSTRUCTIONS, 'final_state_hash': '0123456789abcdef', 'seconds': 0.9}
    result = compare_samples(base, head, INSTRUCTIONS)
    _require(result['retired_match'] and result['hash_match'],
             'equal retired counts and hashes did not compare equal')
    refusals = {
        'a differing hash': {'retired': INSTRUCTIONS, 'final_state_hash': 'fedcba9876543210',
                             'seconds': 0.2},
        'a missing hash': {'retired': INSTRUCTIONS, 'seconds': 0.2},
        'a malformed hash': {'retired': INSTRUCTIONS, 'final_state_hash': 'not-a-hash',
                             'seconds': 0.2},
        'a differing retired count': {'retired': INSTRUCTIONS - 1,
                                      'final_state_hash': '0123456789abcdef', 'seconds': 0.2},
    }
    for label, record in refusals.items():
        try:
            compare_samples(base, record, INSTRUCTIONS)
        except Refusal:
            continue
        raise Refusal('the comparison accepted ' + label)
    print('PASS: throughput merge-base self-test')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base-ref')
    parser.add_argument('--build-dir', type=Path)
    parser.add_argument('--instructions', type=int, default=INSTRUCTIONS)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--summary', type=Path)
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args(argv)
    try:
        if args.self_test:
            self_test()
            return 0
        if args.build_dir is None:
            raise Refusal('--build-dir is required outside self-test mode')
        run(args)
        return 0
    except (OSError, ValueError, KeyError, TypeError, subprocess.TimeoutExpired) as error:
        print('merge-base: ' + str(error), file=sys.stderr)
        return 1


if __name__ == '__main__':
    raise SystemExit(main())
