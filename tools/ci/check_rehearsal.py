#!/usr/bin/env python3
"""Check the result of a hosted release rehearsal (a workflow_dispatch run of release.yml).

Input is the JSON printed by `gh run view RUN --json jobs`, from a file argument or stdin.
Exit 0 only when every job the release depends on succeeded and, in a rehearsal, the one
publishing step was skipped. With --expect-publication (a real v* tag run) that step must
have succeeded instead. Any other state fails with one named reason on stderr.

Job names are as GitHub documents them for called workflows ("<caller job> / <called job>",
with a matrix label in parentheses). They are confirmed only by the first hosted dispatch;
until then this script is exercised by canned input in tests/test_tier_contract.py.

Run with python3 -I. Standard library only.
"""
import json
import sys

PUBLISH_STEP = 'Create or update the GitHub release'
# A hosted matrix job is named with the whole matrix tuple, for example
# "required-fast (clang-sanitizers, clang, Debug, ON, OFF)", so match the cell name as a prefix.
SANITIZER = 'required-fast (clang-sanitizers'
GCC = 'required-fast (gcc-release'


class Refused(Exception):
    pass


def find(jobs, fragment, exact=False):
    hits = [job for job in jobs if (job.get('name') == fragment if exact else fragment in str(job.get('name', '')))]
    if not hits:
        raise Refused('no job named %s in the run' % fragment)
    return hits


def require_success(jobs, fragment, exact=False):
    for job in find(jobs, fragment, exact):
        conclusion = job.get('conclusion')
        if conclusion == 'skipped':
            raise Refused('job %s was skipped' % job.get('name'))
        if conclusion != 'success':
            raise Refused('job %s concluded %s' % (job.get('name'), conclusion))


def check(run, expect_publication=False):
    if not isinstance(run, dict) or not isinstance(run.get('jobs'), list):
        raise Refused('input has no jobs list')
    jobs = run['jobs']
    require_success(jobs, SANITIZER)
    require_success(jobs, GCC)
    require_success(jobs, 'ci-required')
    require_success(jobs, 'build', exact=True)
    require_success(jobs, 'platform-gate')
    require_success(jobs, 'publish', exact=True)
    publish = find(jobs, 'publish', exact=True)[0]
    steps = [step for step in publish.get('steps', []) if step.get('name') == PUBLISH_STEP]
    if len(steps) != 1:
        raise Refused('publish job has %d steps named %s' % (len(steps), PUBLISH_STEP))
    conclusion = steps[0].get('conclusion')
    wanted = 'success' if expect_publication else 'skipped'
    if conclusion != wanted:
        if expect_publication:
            raise Refused('publishing step concluded %s, a tag run must publish' % conclusion)
        raise Refused('publishing step concluded %s in a rehearsal, it must be skipped' % conclusion)


def main(argv):
    expect = '--expect-publication' in argv
    paths = [arg for arg in argv if not arg.startswith('--')]
    try:
        text = open(paths[0], encoding='utf-8').read() if paths else sys.stdin.read()
        check(json.loads(text), expect)
    except (Refused, ValueError, OSError) as error:
        print('rehearsal check failed: %s' % error, file=sys.stderr)
        return 1
    print('rehearsal check passed')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
