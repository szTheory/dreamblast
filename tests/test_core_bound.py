"""Check the Core size bound and validate recorded line verdicts (stdlib only, run as python3 -I with asserts on).

Default mode: the tracked total of src/ and include/ (excluding the GD-ROM sources src/db_gd*.c and the boot unit
src/db_boot.c) must not exceed 3500 lines; above 3150 a WARN line is printed. The GD-ROM sources src/db_gd*.c have their
own stop of 900 lines and the host disc unit under disc/ has a stop of 900 lines; a total of zero is accepted for the
GD-ROM unit (no such source exists yet) and refused for the disc unit, whose enumeration must not be empty. The boot unit
src/db_boot.c has its own stop of 2000 lines and a warning at 1700, and zero is accepted until the file exists.
Record mode (--record FILE --stage NAME [--live]): the record must hold exactly one verdict line for the stage,
whose limit equals the table value, whose verdict follows the integer rule (WITHIN only when total <= limit),
and with --live whose total equals the freshly measured total.
Stage limit = 3150 - 500 reserved lines for later work - projected remaining lines of the current one.
The float-breadth stages (p20-fd, p20-a, p20-b, p20-c, p20-final) use one integer rule: a stage is WITHIN when the measured total
plus the projected remaining lines plus a 100-line reserve for the next phase is at most 3150.
The closing stages p21-freeze and p21-final have the stop itself as their limit: WITHIN when the total is at most 3150,
STOP otherwise, no reserve and no projection.
The stages p22-gate, p22-tracer and p22-final use the same integer rule against their own limit: WITHIN when the total is
at most the limit, STOP otherwise, no projection (limits 2767, 3117 and 3117).
The stages p23-gate, p23-stops, p23-scanout and p23-final do the same with limits 2938, 3010, 3150 and 3150.
The stages p24-gate, p24-freeze and p24-final do the same with limits 3060, 3150 and 3150.
Every run compares the two copies of the Core line limit kept in this file with the limit owned by tools/linux_portable.py
and fails when either differs.
The stages above ending in 3150 and 2835 keep their frozen numbers; the live bound is 3500 with a warning at 3150.
The module constants STOP, HARD_LIMIT, WARN22 and the stage tables are frozen historical records; the live limits are STOP22, GD_STOP, DISC_STOP and BOOT_STOP.
Default mode also reads the one public sentence that states the Core total, the stop, the warning and the API revision
(docs/verification.md) and compares each number with the live measurement, the constants and the public header.
With --projection (stages p20-a, p20-b, p20-c only) the record must also hold exactly one
`PROJECTION <stage>: (WITHIN|STOP) total=T limit=3050` line, where T is the stage total plus the stage's remaining projection."""
import argparse
import os
from pathlib import Path
import re
import runpy
import sys

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
STOP = 3150
WARN = 2835
RESERVE = 500
REMAINING = {'tracer': 180, 'moves': 110, 'transfers': 20, 'refusals': 0, 'final': 0}
LIMITS = {name: STOP - RESERVE - left for name, left in REMAINING.items()}
assert LIMITS == {'tracer': 2470, 'moves': 2540, 'transfers': 2630, 'refusals': 2650, 'final': 2650}
RESERVE20 = 100
REMAINING20 = {'p20-fd': 230, 'p20-a': 165, 'p20-b': 100, 'p20-c': 40, 'p20-final': 0}
LIMITS20 = {name: STOP - RESERVE20 - left for name, left in REMAINING20.items()}
assert LIMITS20 == {'p20-fd': 2820, 'p20-a': 2885, 'p20-b': 2950, 'p20-c': 3010, 'p20-final': 3050}
LIMITS.update(LIMITS20)
LIMITS21 = {'p21-freeze': STOP, 'p21-final': STOP}
LIMITS.update(LIMITS21)
STOP22 = 3500
WARN22 = 3150
GD_STOP = 1200
GD_WARN = 1050
DISC_STOP = 900
BOOT_STOP = 2000
BOOT_WARN = 1700
HOLLY_BASE = 2767
HOLLY_STOP_RULE = 350
LIMITS22 = {'p22-gate': HOLLY_BASE, 'p22-tracer': HOLLY_BASE + HOLLY_STOP_RULE, 'p22-final': HOLLY_BASE + HOLLY_STOP_RULE}
assert LIMITS22 == {'p22-gate': 2767, 'p22-tracer': 3117, 'p22-final': 3117}
LIMITS.update(LIMITS22)
# The retired hard limit, kept only as a frozen historical record for the stage tables.
HARD_LIMIT = 3150
LIMITS23 = {'p23-gate': 2938, 'p23-stops': 3010, 'p23-scanout': HARD_LIMIT, 'p23-final': HARD_LIMIT}
assert LIMITS23 == {'p23-gate': 2938, 'p23-stops': 3010, 'p23-scanout': 3150, 'p23-final': 3150}
LIMITS.update(LIMITS23)
LIMITS24 = {'p24-gate': 3060, 'p24-freeze': HARD_LIMIT, 'p24-final': HARD_LIMIT}
assert LIMITS24 == {'p24-gate': 3060, 'p24-freeze': 3150, 'p24-final': 3150}
LIMITS.update(LIMITS24)
DOCS = 'docs/verification.md'
HEADER = 'include/dreamblast/dreamblast.h'
READ_BOUND = 1048576
SENTENCE = re.compile(r'The Core holds ([0-9,]+) lines in src and include against a stop of ([0-9,]+) and a warning at ([0-9,]+); '
                      r'the public API revision is ([0-9]+)\.')
REVISION = re.compile(r'^#define DB_API_REVISION UINT32_C\(([0-9]+)\)$', re.M)
PROJECTION_LIMIT = STOP - RESERVE20
PROJECTION_STAGES = ('p20-a', 'p20-b', 'p20-c')


class BoundError(Exception):
    pass


def check_total(total):
    """Return a list of output lines; raise BoundError above the stop."""
    if total > STOP22:
        raise BoundError('core total %d exceeds the stop of %d' % (total, STOP22))
    return ['WARN: core total %d exceeds the warning of %d' % (total, WARN22)] if total > WARN22 else []


def check_unit(label, total, stop, allow_zero=False):
    """A unit with its own stop fails when the total is greater than the stop; zero fails unless the caller allows it."""
    if total > stop:
        raise BoundError('%s total %d exceeds the stop of %d' % (label, total, stop))
    if total == 0 and not allow_zero:
        raise BoundError('%s total is zero: no lines were counted' % label)


def check_warning(label, total, warn):
    """Return one warning line above the unit's warning; a total at or below it is clean."""
    return ['WARN: %s total %d exceeds the warning of %d' % (label, total, warn)] if total > warn else []


def check_limit_copies(owned, copies):
    """The Core line limit copied into this file must equal the one owned by tools/linux_portable.py."""
    for copy in copies:
        if copy != owned:
            raise BoundError('Core line limit copy %d differs from the owned limit %d' % (copy, owned))


def measure():
    # git lists the tracked files relative to the working directory, and ctest runs from the build directory
    os.chdir(ROOT)
    module = runpy.run_path(str(ROOT / 'tools/linux_portable.py'))
    check_limit_copies(module['CORE_LIMIT'], (STOP22,))
    check_limit_copies(module['GD_LIMIT'], (GD_STOP,))
    check_limit_copies(module['DISC_LIMIT'], (DISC_STOP,))
    check_limit_copies(module['BOOT_LIMIT'], (BOOT_STOP,))
    total = module['tracked_core_lines']()[0]
    if total <= 0:
        raise BoundError('measured no Core lines: the tracked file list is empty')
    disc = module['tracked_disc_lines']()
    if not disc[1]:
        raise BoundError('measured no disc lines: the tracked disc file list is empty')
    return total, module['tracked_gd_lines']()[0], disc[0], module['tracked_boot_lines']()[0]


def read_bounded(path):
    with open(path, 'rb') as stream:
        data = stream.read(READ_BOUND + 1)
    assert len(data) <= READ_BOUND, 'input over its byte bound: ' + str(path)
    return data.decode('utf-8')


GD_LANES = ('tools/linux_portable.py', 'tools/check_package.py', 'tools/check_libretro.py', 'tools/check_player.py')
OLD_FILTERS = ('startswith("db_gd")', "startswith('db_gd')")


def predicate_errors(texts):
    """Differences between the lane texts and the one shared GD-ROM filter: the path pattern with fnmatchcase, no basename test."""
    errors = []
    for name, text in texts.items():
        if 'fnmatch.fnmatchcase(' not in text or "src/db_gd*.c" not in text:
            errors.append('%s does not use fnmatch.fnmatchcase with src/db_gd*.c' % name)
        if any(old in text for old in OLD_FILTERS):
            errors.append('%s still uses the older basename test' % name)
    return errors


def check_predicate_alignment():
    texts = {name: read_bounded(ROOT / name) for name in GD_LANES}
    errors = predicate_errors(texts)
    if errors:
        raise BoundError('GD-ROM filter differs between lanes: ' + '; '.join(errors))
    planted = dict(texts)
    planted['tools/check_player.py'] += '\n    keep = not path.name.startswith("db_gd")\n'
    found = predicate_errors(planted)
    assert len(found) == 1 and 'check_player.py' in found[0] and 'older basename test' in found[0], found
    stripped = dict(texts)
    stripped['tools/check_package.py'] = texts['tools/check_package.py'].replace('fnmatch.fnmatchcase(', 'match(')
    assert any('check_package.py' in item for item in predicate_errors(stripped)), 'a lane without the predicate was accepted'


def check_public(docs_text, header_text, total):
    """The one public sentence must state the live total, the stop, the warning and the header's API revision."""
    found = SENTENCE.findall(' '.join(docs_text.split()))
    if len(found) != 1:
        raise BoundError('%d public bound sentences, expected exactly one' % len(found))
    revisions = REVISION.findall(header_text)
    if len(revisions) != 1:
        raise BoundError('the public header defines the API revision %d times, expected once' % len(revisions))
    stated_total, stop, warn, revision = (int(item.replace(',', '')) for item in found[0])
    if stated_total != total:
        raise BoundError('public sentence states %d lines, measured %d' % (stated_total, total))
    if stop != STOP22 or warn != WARN22:
        raise BoundError('public sentence states stop %d and warning %d, expected %d and %d' % (stop, warn, STOP22, WARN22))
    if revision != int(revisions[0]):
        raise BoundError('public sentence states API revision %d, the header defines %s' % (revision, revisions[0]))
    return stated_total, revision


def line_pattern(stage):
    if stage == 'tracer':
        return re.compile(r'^LINE VERDICT: (WITHIN|STOP) total=(\d+) limit=(\d+)$', re.M)
    return re.compile(r'^LINE CHECK ' + re.escape(stage) + r': (WITHIN|STOP) total=(\d+) limit=(\d+)$', re.M)


def check_record(text, stage, live_total=None):
    if stage not in LIMITS:
        raise BoundError('unknown stage ' + stage)
    found = line_pattern(stage).findall(text)
    if len(found) == 0:
        raise BoundError('no line for stage ' + stage)
    if len(found) != 1:
        raise BoundError('%d lines for stage %s, expected exactly one' % (len(found), stage))
    verdict, total, limit = found[0][0], int(found[0][1]), int(found[0][2])
    if limit != LIMITS[stage]:
        raise BoundError('limit %d differs from the table value %d' % (limit, LIMITS[stage]))
    if verdict == 'WITHIN' and total > limit:
        raise BoundError('WITHIN recorded but total %d exceeds limit %d' % (total, limit))
    if verdict == 'STOP' and total <= limit:
        raise BoundError('STOP recorded but total %d is within limit %d' % (total, limit))
    if live_total is not None and total != live_total:
        raise BoundError('stale total %d, measured %d' % (total, live_total))
    return verdict, total, limit


def check_projection(text, stage, stage_total):
    if stage not in PROJECTION_STAGES:
        raise BoundError('projection is not defined for stage ' + stage)
    pattern = re.compile(r'^PROJECTION ' + re.escape(stage) + r': (WITHIN|STOP) total=(\d+) limit=(\d+)$', re.M)
    found = pattern.findall(text)
    if len(found) == 0:
        raise BoundError('no projection line for stage ' + stage)
    if len(found) != 1:
        raise BoundError('%d projection lines for stage %s, expected exactly one' % (len(found), stage))
    verdict, total, limit = found[0][0], int(found[0][1]), int(found[0][2])
    if limit != PROJECTION_LIMIT:
        raise BoundError('projection limit %d differs from %d' % (limit, PROJECTION_LIMIT))
    if total != stage_total + REMAINING20[stage]:
        raise BoundError('projection total %d is not stage total %d plus remaining %d'
                         % (total, stage_total, REMAINING20[stage]))
    if verdict == 'WITHIN' and total > limit:
        raise BoundError('projection WITHIN recorded but total %d exceeds limit %d' % (total, limit))
    if verdict == 'STOP' and total <= limit:
        raise BoundError('projection STOP recorded but total %d is within limit %d' % (total, limit))
    return verdict, total, limit


def expect_failure(label, call, reason):
    try:
        call()
    except BoundError as error:
        assert reason in str(error), (label, str(error))
        return
    raise AssertionError('control accepted: ' + label)


def controls():
    expect_failure('3501', lambda: check_total(3501), 'exceeds the stop')
    assert check_total(3500) and check_total(3151) and not check_total(3150)
    assert check_total(3500)[0].endswith('exceeds the warning of 3150')
    good = 'LINE VERDICT: WITHIN total=2400 limit=2470\n'
    assert check_record(good, 'tracer') == ('WITHIN', 2400, 2470)
    assert check_record('LINE CHECK moves: STOP total=2600 limit=2540\n', 'moves') == ('STOP', 2600, 2540)
    expect_failure('within-over-limit', lambda: check_record('LINE VERDICT: WITHIN total=2500 limit=2470\n', 'tracer'),
                   'WITHIN recorded but total')
    expect_failure('wrong-limit', lambda: check_record('LINE VERDICT: WITHIN total=2400 limit=2500\n', 'tracer'),
                   'differs from the table value')
    expect_failure('two-lines', lambda: check_record(good + good, 'tracer'), 'expected exactly one')
    expect_failure('no-line', lambda: check_record('nothing here\n', 'tracer'), 'no line for stage')
    expect_failure('stale-total', lambda: check_record(good, 'tracer', live_total=2401), 'stale total')
    expect_failure('stop-within-limit', lambda: check_record('LINE VERDICT: STOP total=2400 limit=2470\n', 'tracer'),
                   'STOP recorded but total')
    stage_line = 'LINE CHECK p20-a: WITHIN total=2800 limit=2885\n'
    proj_line = 'PROJECTION p20-a: WITHIN total=2965 limit=3050\n'
    assert check_record(stage_line, 'p20-a') == ('WITHIN', 2800, 2885)
    assert check_projection(stage_line + proj_line, 'p20-a', 2800) == ('WITHIN', 2965, 3050)
    assert check_projection('PROJECTION p20-b: STOP total=3060 limit=3050\n', 'p20-b', 2960) == ('STOP', 3060, 3050)
    expect_failure('p20-within-over-limit', lambda: check_record('LINE CHECK p20-a: WITHIN total=2890 limit=2885\n', 'p20-a'),
                   'WITHIN recorded but total')
    expect_failure('p20-wrong-limit', lambda: check_record('LINE CHECK p20-a: WITHIN total=2800 limit=2886\n', 'p20-a'),
                   'differs from the table value')
    expect_failure('projection-wrong-sum', lambda: check_projection('PROJECTION p20-a: WITHIN total=2900 limit=3050\n', 'p20-a', 2800),
                   'is not stage total')
    expect_failure('projection-missing', lambda: check_projection(stage_line, 'p20-a', 2800), 'no projection line')
    expect_failure('projection-twice', lambda: check_projection(proj_line + proj_line, 'p20-a', 2800), 'expected exactly one')
    expect_failure('projection-wrong-stage', lambda: check_projection(proj_line, 'p20-fd', 2800), 'not defined for stage')
    expect_failure('p20-stale-total', lambda: check_record(stage_line, 'p20-a', live_total=2801), 'stale total')
    freeze = 'LINE CHECK p21-freeze: WITHIN total=3150 limit=3150\n'
    assert check_record(freeze, 'p21-freeze') == ('WITHIN', 3150, 3150)
    assert check_record('LINE CHECK p21-final: STOP total=3151 limit=3150\n', 'p21-final') == ('STOP', 3151, 3150)
    expect_failure('p21-within-at-3151', lambda: check_record('LINE CHECK p21-freeze: WITHIN total=3151 limit=3150\n', 'p21-freeze'),
                   'WITHIN recorded but total')
    expect_failure('p21-wrong-limit', lambda: check_record('LINE CHECK p21-freeze: WITHIN total=2767 limit=3050\n', 'p21-freeze'),
                   'differs from the table value')
    expect_failure('p21-stale-total', lambda: check_record(freeze, 'p21-freeze', live_total=2767), 'stale total')
    expect_failure('p21-two-lines', lambda: check_record(freeze + freeze, 'p21-freeze'), 'expected exactly one')
    expect_failure('p21-projection-refused', lambda: check_projection(freeze, 'p21-freeze', 3150), 'not defined for stage')
    p22 = 'LINE CHECK p22-gate: WITHIN total=2767 limit=2767\n'
    assert check_record(p22, 'p22-gate') == ('WITHIN', 2767, 2767)
    assert check_record('LINE CHECK p22-gate: STOP total=2768 limit=2767\n', 'p22-gate') == ('STOP', 2768, 2767)
    expect_failure('p22-gate-within-at-2768', lambda: check_record('LINE CHECK p22-gate: WITHIN total=2768 limit=2767\n', 'p22-gate'),
                   'WITHIN recorded but total')
    expect_failure('p22-gate-stop-at-2767', lambda: check_record('LINE CHECK p22-gate: STOP total=2767 limit=2767\n', 'p22-gate'),
                   'STOP recorded but total')
    assert check_record('LINE CHECK p22-tracer: WITHIN total=3117 limit=3117\n', 'p22-tracer') == ('WITHIN', 3117, 3117)
    assert check_record('LINE CHECK p22-tracer: STOP total=3118 limit=3117\n', 'p22-tracer') == ('STOP', 3118, 3117)
    assert check_record('LINE CHECK p22-final: WITHIN total=3000 limit=3117\n', 'p22-final') == ('WITHIN', 3000, 3117)
    expect_failure('p22-tracer-within-at-3118', lambda: check_record('LINE CHECK p22-tracer: WITHIN total=3118 limit=3117\n', 'p22-tracer'),
                   'WITHIN recorded but total')
    expect_failure('p22-final-within-at-3118', lambda: check_record('LINE CHECK p22-final: WITHIN total=3118 limit=3117\n', 'p22-final'),
                   'WITHIN recorded but total')
    expect_failure('p22-wrong-limit', lambda: check_record('LINE CHECK p22-tracer: WITHIN total=3000 limit=3150\n', 'p22-tracer'),
                   'differs from the table value')
    expect_failure('p22-stale-total', lambda: check_record(p22, 'p22-gate', live_total=2768), 'stale total')
    expect_failure('p22-projection-refused', lambda: check_projection(p22, 'p22-gate', 2767), 'not defined for stage')
    p23 = 'LINE CHECK p23-gate: WITHIN total=2938 limit=2938\n'
    assert check_record(p23, 'p23-gate') == ('WITHIN', 2938, 2938)
    assert check_record('LINE CHECK p23-gate: STOP total=2939 limit=2938\n', 'p23-gate') == ('STOP', 2939, 2938)
    expect_failure('p23-gate-within-at-2939', lambda: check_record('LINE CHECK p23-gate: WITHIN total=2939 limit=2938\n', 'p23-gate'),
                   'WITHIN recorded but total')
    expect_failure('p23-gate-stop-at-2938', lambda: check_record('LINE CHECK p23-gate: STOP total=2938 limit=2938\n', 'p23-gate'),
                   'STOP recorded but total')
    assert check_record('LINE CHECK p23-stops: WITHIN total=3010 limit=3010\n', 'p23-stops') == ('WITHIN', 3010, 3010)
    assert check_record('LINE CHECK p23-stops: STOP total=3011 limit=3010\n', 'p23-stops') == ('STOP', 3011, 3010)
    expect_failure('p23-stops-within-at-3011', lambda: check_record('LINE CHECK p23-stops: WITHIN total=3011 limit=3010\n', 'p23-stops'),
                   'WITHIN recorded but total')
    for stage in ('p23-scanout', 'p23-final'):
        assert check_record('LINE CHECK %s: WITHIN total=3150 limit=3150\n' % stage, stage) == ('WITHIN', 3150, 3150)
        assert check_record('LINE CHECK %s: STOP total=3151 limit=3150\n' % stage, stage) == ('STOP', 3151, 3150)
        expect_failure(stage + '-within-at-3151', lambda: check_record('LINE CHECK %s: WITHIN total=3151 limit=3150\n' % stage, stage),
                       'WITHIN recorded but total')
    expect_failure('p23-wrong-limit', lambda: check_record('LINE CHECK p23-stops: WITHIN total=3000 limit=3150\n', 'p23-stops'),
                   'differs from the table value')
    expect_failure('p23-stale-total', lambda: check_record(p23, 'p23-gate', live_total=2939), 'stale total')
    expect_failure('p23-projection-refused', lambda: check_projection(p23, 'p23-gate', 2938), 'not defined for stage')
    p24 = 'LINE CHECK p24-gate: WITHIN total=3060 limit=3060\n'
    assert check_record(p24, 'p24-gate') == ('WITHIN', 3060, 3060)
    assert check_record('LINE CHECK p24-gate: STOP total=3061 limit=3060\n', 'p24-gate') == ('STOP', 3061, 3060)
    expect_failure('p24-gate-within-at-3061', lambda: check_record('LINE CHECK p24-gate: WITHIN total=3061 limit=3060\n', 'p24-gate'),
                   'WITHIN recorded but total')
    expect_failure('p24-gate-stop-at-3060', lambda: check_record('LINE CHECK p24-gate: STOP total=3060 limit=3060\n', 'p24-gate'),
                   'STOP recorded but total')
    expect_failure('p24-gate-wrong-limit', lambda: check_record('LINE CHECK p24-gate: WITHIN total=3000 limit=3150\n', 'p24-gate'),
                   'differs from the table value')
    for stage in ('p24-freeze', 'p24-final'):
        assert check_record('LINE CHECK %s: WITHIN total=3150 limit=3150\n' % stage, stage) == ('WITHIN', 3150, 3150)
        assert check_record('LINE CHECK %s: STOP total=3151 limit=3150\n' % stage, stage) == ('STOP', 3151, 3150)
        expect_failure(stage + '-within-at-3151', lambda: check_record('LINE CHECK %s: WITHIN total=3151 limit=3150\n' % stage, stage),
                       'WITHIN recorded but total')
    expect_failure('p24-stale-total', lambda: check_record(p24, 'p24-gate', live_total=3061), 'stale total')
    expect_failure('p24-projection-refused', lambda: check_projection(p24, 'p24-gate', 3060), 'not defined for stage')
    check_limit_copies(3500, (3500,))
    expect_failure('limit-copy-differs', lambda: check_limit_copies(3500, (3500, 3501)), 'differs from')
    expect_failure('limit-copy-differs-first', lambda: check_limit_copies(3500, (3499, 3500)), 'differs from')
    expect_failure('disc-901', lambda: check_unit('disc', 901, DISC_STOP), 'exceeds the stop of 900')
    check_unit('disc', 900, DISC_STOP)
    expect_failure('gd-1201', lambda: check_unit('GD-ROM', 1201, GD_STOP), 'exceeds the stop of 1200')
    check_unit('GD-ROM', 1200, GD_STOP, allow_zero=True)
    assert check_warning('GD-ROM', 1051, GD_WARN) == ['WARN: GD-ROM total 1051 exceeds the warning of 1050']
    assert check_warning('GD-ROM', 1050, GD_WARN) == []
    expect_failure('disc-zero', lambda: check_unit('disc', 0, DISC_STOP), 'no lines were counted')
    expect_failure('gd-zero-without-allowance', lambda: check_unit('GD-ROM', 0, GD_STOP), 'no lines were counted')
    check_unit('GD-ROM', 0, GD_STOP, allow_zero=True)
    expect_failure('boot-2001', lambda: check_unit('boot', 2001, BOOT_STOP), 'exceeds the stop of 2000')
    check_unit('boot', 2000, BOOT_STOP)
    expect_failure('boot-zero-without-allowance', lambda: check_unit('boot', 0, BOOT_STOP), 'no lines were counted')
    check_unit('boot', 0, BOOT_STOP, allow_zero=True)
    assert check_warning('boot', 1701, BOOT_WARN) == ['WARN: boot total 1701 exceeds the warning of 1700']
    assert check_warning('boot', 1700, BOOT_WARN) == []
    check_predicate_alignment()
    sentence = ('The Core holds 2,767 lines in src and include against a stop of 3,500 and a warning at 3,150;\n'
                'the public API revision is 6.\n')
    header = '#define DB_API_REVISION UINT32_C(6)\n'
    assert check_public(sentence, header, 2767) == (2767, 6)
    expect_failure('public-stale-total', lambda: check_public(sentence, header, 2768), 'states 2767 lines, measured 2768')
    expect_failure('public-wrong-stop', lambda: check_public(sentence.replace('3,500', '3,100'), header, 2767), 'states stop 3100')
    expect_failure('public-wrong-warning', lambda: check_public(sentence.replace('3,150', '2,800'), header, 2767), 'warning 2800')
    expect_failure('public-wrong-revision', lambda: check_public(sentence, '#define DB_API_REVISION UINT32_C(7)\n', 2767),
                   'states API revision 6, the header defines 7')
    expect_failure('public-sentence-missing', lambda: check_public('nothing\n', header, 2767), '0 public bound sentences')
    expect_failure('public-sentence-twice', lambda: check_public(sentence + sentence, header, 2767), '2 public bound sentences')
    expect_failure('public-header-without-revision', lambda: check_public(sentence, '', 2767), 'defines the API revision 0 times')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--record')
    parser.add_argument('--stage')
    parser.add_argument('--live', action='store_true')
    parser.add_argument('--projection', action='store_true')
    args = parser.parse_args()
    controls()
    total, gd_total, disc_total, boot_total = measure()
    if args.record is None:
        check_unit('GD-ROM', gd_total, GD_STOP, allow_zero=True)
        check_unit('disc', disc_total, DISC_STOP)
        check_unit('boot', boot_total, BOOT_STOP, allow_zero=True)
        check_public(read_bounded(ROOT / DOCS), read_bounded(ROOT / HEADER), total)
        for line in check_total(total):
            print(line)
        for line in check_warning('boot', boot_total, BOOT_WARN):
            print(line)
        for line in check_warning('GD-ROM', gd_total, GD_WARN):
            print(line)
        print('PASS: core_bound lines=%d stop=%d warn=%d disc=%d disc_stop=%d gd=%d gd_stop=%d boot=%d boot_stop=%d boot_warn=%d'
              % (total, STOP22, WARN22, disc_total, DISC_STOP, gd_total, GD_STOP,
                 boot_total, BOOT_STOP, BOOT_WARN))
        return 0
    if args.stage is None:
        raise SystemExit('--record needs --stage')
    if args.projection and args.stage not in PROJECTION_STAGES:
        raise BoundError('--projection is accepted only with ' + ', '.join(PROJECTION_STAGES))
    text = Path(args.record).read_text(encoding='utf-8')
    verdict, recorded, limit = check_record(text, args.stage, total if args.live else None)
    print('PASS: core_bound record stage=%s total=%d limit=%d verdict=%s' % (args.stage, recorded, limit, verdict))
    if args.projection:
        pverdict, ptotal, plimit = check_projection(text, args.stage, recorded)
        print('PASS: core_bound projection stage=%s total=%d limit=%d verdict=%s' % (args.stage, ptotal, plimit, pverdict))
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except BoundError as error:
        print('FAIL: core_bound: ' + str(error))
        sys.exit(1)
