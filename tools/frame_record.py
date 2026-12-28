"""Strict comparator between the pre-registered frame record and a probe observation.

The record is untrusted input: a duplicate key, an oversized file, a non-finite number, an unknown
key or a wrong type is refused before any comparison. The observation is a driver report (schema 2
with a frame object) or a flat evidence object; it supplies the evidence fields in a fixed order.
The first differing field is named as mismatch_field.

The build identity is provenance for a generated record (build_identity_source observation): it is
reported and never a mismatch. For an owner record (build_identity_source pinned) it is a compared
field, because the owner lane pins the build it qualified. The CLI never prints a path.
"""
import argparse
import copy
import json
import sys

MAX_BYTES = 64 * 1024
RECORD_SCHEMA = 1
RECORD_VERSION = 1
PROFILE = 'dreamcast-bios-disc-boot'
EVIDENCE_FIELDS = (
    'bios_identity', 'media_hash', 'frame_index', 'retired', 'native_hash', 'stop_reason',
    'width', 'height', 'bpp', 'format', 'non_uniform', 'uniform_value',
    'fb_r_ctrl', 'fb_r_cfg2', 'fb_r_sof1', 'fb_r_sof2', 'fb_w_sof1', 'fb_r_size',
    'spg_control', 'spg_load', 'fb_line_double', 'field_count', 'field_lines', 'field_basis',
)
RECORD_KEYS = frozenset({
    'schema', 'version', 'kind', 'profile', 'build_identity', 'build_identity_source',
}) | frozenset(EVIDENCE_FIELDS)
STRING_FIELDS = frozenset({'kind', 'profile', 'build_identity', 'build_identity_source',
                           'bios_identity', 'media_hash', 'native_hash', 'stop_reason', 'format',
                           'field_basis'})
BOOL_FIELDS = frozenset({'non_uniform', 'fb_line_double'})


def _strict_json(path):
    """Parse one bounded JSON file, refusing a duplicate key or a non-finite number."""
    with open(path, 'rb') as stream:
        payload = stream.read(MAX_BYTES + 1)
    if len(payload) > MAX_BYTES:
        raise ValueError('byte bound exceeded')

    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise ValueError('duplicate JSON key: ' + key)
            result[key] = value
        return result

    def bad(value):
        raise ValueError('non-finite JSON number: ' + value)

    return json.loads(payload.decode('utf-8'), object_pairs_hook=pairs, parse_constant=bad)


def validate_record(record):
    """Schema, version, exact key set and types; raises ValueError with a named token."""
    if not isinstance(record, dict):
        raise ValueError('record is not an object')
    if set(record) != RECORD_KEYS:
        unknown = sorted(set(record) - RECORD_KEYS)
        missing = sorted(RECORD_KEYS - set(record))
        raise ValueError('record key set differs: unknown %s missing %s' % (unknown, missing))
    if type(record['schema']) is not int or record['schema'] != RECORD_SCHEMA:
        raise ValueError('record schema is not %d' % RECORD_SCHEMA)
    if type(record['version']) is not int or record['version'] != RECORD_VERSION:
        raise ValueError('record version is not %d' % RECORD_VERSION)
    if record['kind'] not in ('generated', 'owner'):
        raise ValueError('record kind is unknown')
    for key in STRING_FIELDS:
        if not isinstance(record[key], str) or not record[key]:
            raise ValueError('record field is not a string: ' + key)
    for key in BOOL_FIELDS:
        if type(record[key]) is not bool:
            raise ValueError('record field is not a bool: ' + key)
    for key in RECORD_KEYS - STRING_FIELDS - BOOL_FIELDS - {'uniform_value'}:
        if type(record[key]) is not int or record[key] < 0:
            raise ValueError('record field is not a non-negative integer: ' + key)
    if record['uniform_value'] is not None and (type(record['uniform_value']) is not int
                                                or record['uniform_value'] < 0):
        raise ValueError('record field is not an integer or null: uniform_value')
    for key in ('bios_identity', 'media_hash', 'native_hash'):
        value = record[key]
        if len(value) != 16 or any(char not in '0123456789abcdef' for char in value):
            raise ValueError('record field is not 16 lowercase hex: ' + key)
    if record['build_identity_source'] == 'observation':
        if record['build_identity'] != 'runtime':
            raise ValueError('an observation record must declare runtime build identity')
    elif record['build_identity_source'] == 'pinned':
        if record['build_identity'] == 'runtime':
            raise ValueError('a pinned record must carry a concrete build identity')
    else:
        raise ValueError('record build_identity_source is unknown')
    # An owner record exists to pin the build it qualified; an observed build identity would let it
    # bypass the pinned-build comparison. A record for another profile is not a boot record.
    if record['kind'] == 'owner' and record['build_identity_source'] != 'pinned':
        raise ValueError('an owner record must pin the build identity')
    if record['kind'] == 'generated' and record['build_identity_source'] != 'observation':
        raise ValueError('a generated record must declare observed build identity')
    if record['profile'] != PROFILE:
        raise ValueError('record profile is not the boot profile')
    return record


def load_record(path):
    """The record, parsed strictly and validated."""
    return validate_record(_strict_json(path))


def observation_fields(payload):
    """The evidence fields from a driver report or a flat observation, with type checks."""
    if not isinstance(payload, dict):
        raise ValueError('observation is not an object')
    fields = {}
    if 'frame' in payload:
        if type(payload.get('schema')) is not int or payload.get('schema') != 2:
            raise ValueError('observation schema is not 2')
        frame = payload['frame']
        if not isinstance(frame, dict):
            raise ValueError('observation frame is not an object')
        fields.update(frame)
        for key in ('retired', 'build_identity'):
            if key in payload:
                fields[key] = payload[key]
    else:
        fields.update(payload)
    for key in EVIDENCE_FIELDS:
        if key not in fields:
            raise ValueError('observation lacks the field: ' + key)
    for key in STRING_FIELDS - {'kind', 'profile', 'build_identity_source'}:
        if key in EVIDENCE_FIELDS and not isinstance(fields[key], str):
            raise ValueError('observation field is not a string: ' + key)
    for key in BOOL_FIELDS:
        if type(fields[key]) is not bool:
            raise ValueError('observation field is not a bool: ' + key)
    for key in EVIDENCE_FIELDS:
        if key in STRING_FIELDS or key in BOOL_FIELDS or key == 'uniform_value':
            continue
        if type(fields[key]) is not int or fields[key] < 0:
            raise ValueError('observation field is not a non-negative integer: ' + key)
    if fields['uniform_value'] is not None and (type(fields['uniform_value']) is not int
                                                or fields['uniform_value'] < 0):
        raise ValueError('observation field is not an integer or null: uniform_value')
    return fields


def load_observation(path):
    """The observation file, parsed strictly."""
    return observation_fields(_strict_json(path))


def annotate(record, observation):
    """Return a copy of the observation with the comparison merged into its frame object.

    The classifier reads frame.record_match and frame.mismatch_field, but the driver never sees the
    pre-registered record, so the lane runner supplies it: this is that merge. Without it a raw
    non-uniform report cannot express a mismatch and classifies as a frame. The input is not
    mutated."""
    outcome = compare(record, observation)
    merged = copy.deepcopy(observation)
    frame = merged.get('frame')
    if not isinstance(frame, dict):
        raise ValueError('observation has no frame object to annotate')
    frame['record_match'] = outcome['record_match']
    frame['mismatch_field'] = outcome['mismatch_field']
    return merged


def compare(record, observation):
    """Compare the evidence fields in fixed order; name the first difference.

    The build identity is checked first for a pinned owner record, then reported for a generated
    record and never a mismatch."""
    validate_record(record)
    fields = observation_fields(observation)
    observed_build = fields.get('build_identity')
    source = record['build_identity_source']

    def result(match, mismatch):
        return {'record_match': match, 'mismatch_field': mismatch,
                'build_identity': observed_build, 'build_identity_source': source}

    if source == 'pinned' and observed_build != record['build_identity']:
        return result(False, 'build_identity')
    for key in EVIDENCE_FIELDS:
        if record[key] != fields[key]:
            return result(False, key)
    return result(True, None)


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='command', required=True)
    check = sub.add_parser('check')
    check.add_argument('--record', required=True)
    check.add_argument('--observation', required=True)
    options = parser.parse_args(arguments)
    try:
        record = load_record(options.record)
        observation = load_observation(options.observation)
    except (OSError, ValueError):
        print(json.dumps({'malformed': True}))
        return 3
    outcome = compare(record, observation)
    print(json.dumps(outcome))
    return 0 if outcome['record_match'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
