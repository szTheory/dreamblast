"""Pure ranker: turn index-only probe rows into a counts-only ranked backlog.

rank() is a pure function of the per-image probe rows, the registry's ordered stage list and the
recorded breadth rule. It reads only index, stage and code from each row, takes the reason name from
the registry, and emits counts only: no path, title, serial, marker or hash can reach its output. The
CLI is path-silent: it prints one JSON object and names one token on a usage or rule error.

The registry is read for its ordered stage list rather than imported from the classifier, so this
module depends on the standard library alone and runs under python3 -I.
"""
import argparse
import json
from pathlib import Path
import sys

SCHEMA = 2
RULE_SCHEMA = 1
# The one-title arm is the operative breadth bar this milestone; the two-title arm is recorded for
# when a second disc is staged. The ranker refuses a rule whose operative arm is not the one-title arm.
OPERATIVE_ARM = 'one-title'
ONE_TITLE_MINIMUM = 1
TWO_TITLE_MINIMUM = 2


def load_rule(path):
    """Load and validate the recorded breadth rule; a malformed rule raises ValueError with one token."""
    try:
        with open(path, 'r', encoding='utf-8') as handle:
            rule = json.load(handle)
    except OSError:
        raise ValueError('rule_missing')
    validate_rule(rule)
    return rule


def validate_rule(rule):
    """Refuse a rule that is not schema 1, omits either arm, repeats an arm id or sets an operative arm other than one-title.

    Each refusal carries one stable token: rule_schema, rule_missing_arm, rule_duplicate_arm or rule_operative_arm."""
    if not isinstance(rule, dict) or rule.get('schema') != RULE_SCHEMA:
        raise ValueError('rule_schema')
    arms = rule.get('arms')
    if not isinstance(arms, list):
        raise ValueError('rule_missing_arm')
    by_id = {}
    for arm in arms:
        if not isinstance(arm, dict) or not isinstance(arm.get('id'), str):
            raise ValueError('rule_missing_arm')
        if arm['id'] in by_id:
            raise ValueError('rule_duplicate_arm')
        by_id[arm['id']] = arm
    one = by_id.get('one-title')
    two = by_id.get('two-title')
    if one is None or two is None:
        raise ValueError('rule_missing_arm')
    if one.get('minimum_titles') != ONE_TITLE_MINIMUM:
        raise ValueError('rule_missing_arm')
    if two.get('minimum_titles') != TWO_TITLE_MINIMUM:
        raise ValueError('rule_missing_arm')
    operative = [arm for arm in arms if arm.get('status') == 'operative']
    if len(operative) != 1 or operative[0].get('id') != OPERATIVE_ARM:
        raise ValueError('rule_operative_arm')
    return rule


def _reason_entry(code, name, count):
    return {'code': code, 'name': name, 'count': count}


def _stage_entry(stage, count, reasons):
    ordered = sorted(reasons.items(), key=lambda item: (-item[1][0], item[0]))
    return {'stage': stage, 'count': count,
            'reasons': [_reason_entry(code, name, seen) for code, (seen, name) in ordered]}


def rank(rows, registry, rule):
    """Rank the rows under the recorded rule; error rows are counted and never ranked.

    A pre-run refusal (a row whose stage is None) is not a blocking stage and not an error: it is
    counted in its own bucket and never ranked. The earliest blocking stage is the earliest stage in
    ladder order that any non-error, non-refusal row reached. It is listed first, then the remaining
    stages by row count descending with ladder order as the tiebreak. Within a stage the reasons are
    ordered by count descending then numeric code ascending.
    """
    validate_rule(rule)
    stages = registry.get('stages') if isinstance(registry, dict) else None
    if (not isinstance(stages, list) or not stages
            or not all(isinstance(name, str) for name in stages)):
        raise ValueError('registry_stages')
    order = {name: position for position, name in enumerate(stages)}
    entries = registry.get('entries')
    if not isinstance(entries, list):
        raise ValueError('registry_entries')
    by_code = {}
    for entry in entries:
        if (not isinstance(entry, dict) or type(entry.get('code')) is not int
                or not isinstance(entry.get('name'), str)):
            raise ValueError('registry_entries')
        by_code[entry['code']] = entry['name']
    total = len(rows)
    errors = 0
    refusals = 0
    stage_counts = {}
    # stage -> code -> [count, name]; a row that carries no known stage is an error row.
    reason_counts = {}
    for row in rows:
        if not isinstance(row, dict) or 'error' in row:
            errors += 1
            continue
        stage = row.get('stage')
        if stage is None:
            # A pre-run refusal carries no blocking stage and is not an error row.
            refusals += 1
            continue
        code = row.get('code')
        if not isinstance(stage, str) or stage not in order or type(code) is not int:
            errors += 1
            continue
        name = by_code.get(code)
        if name is None:
            errors += 1
            continue
        stage_counts[stage] = stage_counts.get(stage, 0) + 1
        stage_reasons = reason_counts.setdefault(stage, {})
        if code in stage_reasons:
            stage_reasons[code][0] += 1
        else:
            stage_reasons[code] = [1, name]
    if stage_counts:
        earliest = min(stage_counts, key=lambda name: order[name])
    else:
        earliest = None
    ranked = []
    if earliest is not None:
        ranked.append(_stage_entry(earliest, stage_counts[earliest], reason_counts[earliest]))
        rest = sorted((name for name in stage_counts if name != earliest),
                      key=lambda name: (-stage_counts[name], order[name]))
        ranked.extend(_stage_entry(name, stage_counts[name], reason_counts[name]) for name in rest)
    return {'schema': SCHEMA, 'total': total, 'errors': errors, 'refusals': refusals,
            'earliest_blocking_stage': earliest, 'ranked': ranked}


def _read_rows(directory):
    """Every probe-NNNN.json row in sorted file order; an unreadable row is an error row."""
    directory = Path(directory)
    if not directory.is_dir():
        raise ValueError('rows_missing')
    rows = []
    for path in sorted(directory.glob('probe-*.json')):
        try:
            row = json.loads(path.read_text(encoding='utf-8'))
        except (OSError, ValueError):
            rows.append({'error': 'unparseable'})
            continue
        rows.append(row)
    return rows


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rows', required=True)
    parser.add_argument('--registry', required=True)
    parser.add_argument('--rule', required=True)
    try:
        args = parser.parse_args(argv)
    except SystemExit as error:
        # Preserve argparse's own code: 0 for --help, 2 for a usage error.
        return error.code if isinstance(error.code, int) else 2
    try:
        try:
            registry_text = Path(args.registry).read_text(encoding='utf-8')
        except OSError:
            raise ValueError('registry_missing')
        registry = json.loads(registry_text)
        rule = load_rule(args.rule)
        rows = _read_rows(args.rows)
        result = rank(rows, registry, rule)
    except (OSError, TypeError, ValueError) as error:
        token = str(error) or 'usage'
        sys.stderr.write('probe_rank: %s\n' % token)
        return 2
    sys.stdout.write(json.dumps(result, sort_keys=True, separators=(',', ':')) + '\n')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
