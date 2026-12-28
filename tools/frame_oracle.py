"""Independent generated-frame oracle: the frozen pattern spec, its FNV-1a-64 native hash and the
pre-registered frame record.

The spec at tests/fixtures/frame/pattern.json declares the geometry, the display registers, the
clear value and the stripe. This module builds the raw scan-out buffer from the spec alone and
hashes the exact bytes. It never reads the driver, the frame guest source or an emulator output for
the native hash, so the hash is an independent pre-registration the probe lane compares against.

Two modes build and check the tracked record:

* ``--record`` derives geometry, native hash and the display registers from the spec, regenerates the
  generated frame BIOS and disc for the BIOS identity and media hash, and takes the retired count,
  stop reason and the remaining raw display words from a lane observation passed on the command
  line. Those fields are declared observation-sourced in the record.
* ``--check`` recomputes the spec-derived fields, the regenerated identities and the field-statement
  consistency from the record and exits nonzero on a mismatch.

The buffer is little-endian 32-bit pixels: the clear value repeated across the frame, then the
stripe overwritten at its byte offset. Non-uniform means at least two distinct 32-bit words.
"""
import argparse
import json
import sys
from pathlib import Path

FNV_OFFSET = 0xcbf29ce484222325
FNV_PRIME = 0x100000001b3
_TOOLS = Path(__file__).resolve().parent
# python3 -I does not put the script directory on sys.path; the generators live beside this file.
if str(_TOOLS) not in sys.path:
    sys.path.insert(0, str(_TOOLS))
SPEC = _TOOLS.parent / 'tests' / 'fixtures' / 'frame' / 'pattern.json'
RECORD_MAX_BYTES = 64 * 1024
SEED = 2026
PROFILE = 'dreamcast-bios-disc-boot'
READ_LBAS = tuple(range(45000, 45007)) + (45200,)
FORMAT = 'x8r8g8b8'
RECORD_KEYS = frozenset({
    'schema', 'version', 'kind', 'profile', 'build_identity', 'build_identity_source',
    'bios_identity', 'media_hash', 'frame_index', 'retired', 'native_hash', 'stop_reason',
    'width', 'height', 'bpp', 'format', 'non_uniform', 'uniform_value',
    'fb_r_ctrl', 'fb_r_cfg2', 'fb_r_sof1', 'fb_r_sof2', 'fb_w_sof1', 'fb_r_size',
    'spg_control', 'spg_load', 'fb_line_double', 'field_count', 'field_lines', 'field_basis',
})
STRING_FIELDS = frozenset({'kind', 'profile', 'build_identity', 'build_identity_source',
                           'bios_identity', 'media_hash', 'native_hash', 'stop_reason', 'format',
                           'field_basis'})
BOOL_FIELDS = frozenset({'non_uniform', 'fb_line_double'})


def fnv1a64(data, hash_value=FNV_OFFSET):
    """FNV-1a-64 over the exact bytes."""
    for byte in data:
        hash_value ^= byte
        hash_value = (hash_value * FNV_PRIME) & 0xFFFFFFFFFFFFFFFF
    return hash_value


def load(path=None):
    """The frozen pattern spec, strict JSON with no duplicate keys."""
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise ValueError('duplicate JSON key: ' + key)
            result[key] = value
        return result

    with open(path or SPEC, 'rb') as stream:
        return json.loads(stream.read().decode('utf-8'), object_pairs_hook=pairs)


def buffer_from_spec(spec):
    """The raw frame the spec describes: the clear value, then the stripe."""
    geometry = spec['geometry']
    length = geometry['bytes']
    if geometry['stride_bytes'] * geometry['height'] != length:
        raise ValueError('geometry bytes do not match stride times height')
    clear = spec['clear_value'].to_bytes(4, 'little')
    frame = bytearray(clear * (length // 4))
    stripe = spec['stripe']
    at = stripe['byte_offset']
    words = stripe['words']
    value = stripe['value'].to_bytes(4, 'little')
    if at + words * 4 > length:
        raise ValueError('the stripe runs past the frame')
    for index in range(words):
        frame[at + index * 4:at + index * 4 + 4] = value
    return bytes(frame)


def non_uniform(frame):
    """At least two distinct 32-bit words; the first word is the uniform value otherwise."""
    first = frame[0:4]
    for at in range(4, len(frame), 4):
        if frame[at:at + 4] != first:
            return True
    return False


def uniform_value(frame):
    return int.from_bytes(frame[0:4], 'little')


def expected_hash(spec=None):
    """The frozen FNV-1a-64 native hash of the spec's raw frame."""
    return fnv1a64(buffer_from_spec(spec or load()))


def media_hash(disc):
    """The read-content FNV-1a-64 over the user sectors the frame program reads, in read order."""
    value = FNV_OFFSET
    for lba in READ_LBAS:
        sector = disc.user_sector(lba)
        if sector is None:
            raise ValueError('frame media sector is not data')
        value = fnv1a64(sector, value)
    return value


def _strict_json(path, maximum):
    """Parse one bounded JSON file, refusing a duplicate key or a non-finite number."""
    with open(path, 'rb') as stream:
        payload = stream.read(maximum + 1)
    if len(payload) > maximum:
        raise ValueError('byte bound exceeded: %d bytes' % len(payload))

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


def load_record(path):
    """The tracked record, parsed strictly and validated against the exact key set and types."""
    record = _strict_json(path, RECORD_MAX_BYTES)
    validate_record(record)
    return record


def validate_record(record):
    """Schema, version, exact key set and types; raises ValueError with a named token."""
    if not isinstance(record, dict):
        raise ValueError('record is not an object')
    if set(record) != RECORD_KEYS:
        unknown = sorted(set(record) - RECORD_KEYS)
        missing = sorted(RECORD_KEYS - set(record))
        raise ValueError('record key set differs: unknown %s missing %s' % (unknown, missing))
    if type(record['schema']) is not int or record['schema'] != 1:
        raise ValueError('record schema is not 1')
    if type(record['version']) is not int or record['version'] != 1:
        raise ValueError('record version is not 1')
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


def _generated_media():
    """The default generated frame firmware and disc the record pins."""
    import bios_image
    import disc_image
    return bios_image.build(SEED, program='frame'), disc_image.build(SEED, 'f')


def check_record(record, spec=None, firmware=None, disc=None):
    """Recompute the spec-derived fields and identities; raise ValueError with a field token."""
    spec = spec or load()
    validate_record(record)
    geometry = spec['geometry']
    display = spec['display']
    frame = buffer_from_spec(spec)
    if firmware is None or disc is None:
        generated_firmware, generated_disc = _generated_media()
        firmware = firmware if firmware is not None else generated_firmware
        disc = disc if disc is not None else generated_disc
    checks = (
        ('profile', PROFILE),
        ('width', geometry['width']),
        ('height', geometry['height']),
        ('bpp', geometry['bpp']),
        ('format', FORMAT),
        ('native_hash', format(fnv1a64(frame), '016x')),
        ('frame_index', spec['frame_index']),
        ('stop_reason', spec['stop_reason']),
        ('non_uniform', non_uniform(frame)),
        ('uniform_value', None),
        ('fb_r_ctrl', display['control']),
        ('fb_r_sof1', display['sof1']),
        ('fb_r_sof2', display['sof2']),
        ('fb_r_size', display['size']),
        ('fb_line_double', display['line_double']),
        ('bios_identity', format(fnv1a64(firmware.bios), '016x')),
        ('media_hash', format(media_hash(disc), '016x')),
    )
    for key, value in checks:
        if record[key] != value:
            raise ValueError('record field differs: ' + key)
    # A generated record carries runtime provenance; an owner record pins the build it qualified.
    # validate_record has already refused a mixed pairing, so this checks the generated half only.
    if record['kind'] == 'generated' and (record['build_identity'] != 'runtime'
                                          or record['build_identity_source'] != 'observation'):
        raise ValueError('record field differs: build_identity')
    if record['field_count'] not in (1, 2):
        raise ValueError('record field differs: field_count')
    if record['field_lines'] * record['field_count'] != geometry['height']:
        raise ValueError('record field differs: field_lines')
    # The decoder's vocabulary: two distinct field addresses are two-fields; an equal pair is
    # two-fields-interleaved. The oracle must spell it the same way or an owner record for a
    # line-doubled frame can never pass this check.
    if record['field_count'] == 1:
        basis = 'one-field'
    elif display['sof2'] != display['sof1']:
        basis = 'two-fields'
    else:
        basis = 'two-fields-interleaved'
    if record['field_basis'] != basis:
        raise ValueError('record field differs: field_basis')
    return record


def observation_fields(payload):
    """The evidence fields from a probe report or a flat observation; never a path."""
    if not isinstance(payload, dict):
        raise ValueError('observation is not an object')
    frame = payload.get('frame')
    source = frame if isinstance(frame, dict) else payload
    fields = {}
    for key in ('bios_identity', 'media_hash', 'frame_index', 'native_hash', 'stop_reason',
                'width', 'height', 'bpp', 'format', 'non_uniform', 'uniform_value',
                'fb_r_ctrl', 'fb_r_cfg2', 'fb_r_sof1', 'fb_r_sof2', 'fb_w_sof1', 'fb_r_size',
                'spg_control', 'spg_load', 'fb_line_double', 'field_count', 'field_lines',
                'field_basis'):
        if key in source:
            fields[key] = source[key]
    retired = payload.get('retired')
    if retired is not None:
        fields['retired'] = retired
    return fields


def build_record(spec, observation, firmware, disc):
    """The tracked record: spec-derived fields plus the observation-sourced fields."""
    geometry = spec['geometry']
    display = spec['display']
    frame = buffer_from_spec(spec)
    observed = observation_fields(observation)
    for key in ('retired', 'stop_reason', 'fb_r_ctrl', 'fb_r_cfg2', 'fb_r_sof1', 'fb_r_sof2',
                'fb_w_sof1', 'fb_r_size', 'spg_control', 'spg_load', 'fb_line_double',
                'field_count', 'field_lines', 'field_basis'):
        if key not in observed:
            raise ValueError('observation lacks the field: ' + key)
    if observed['stop_reason'] != spec['stop_reason']:
        raise ValueError('observation stop_reason differs from the spec')
    if observed['frame_index'] != spec['frame_index']:
        raise ValueError('observation frame_index differs from the spec')
    record = {
        'schema': 1,
        'version': 1,
        'kind': 'generated',
        'profile': PROFILE,
        'build_identity': 'runtime',
        'build_identity_source': 'observation',
        'bios_identity': format(fnv1a64(firmware.bios), '016x'),
        'media_hash': format(media_hash(disc), '016x'),
        'frame_index': spec['frame_index'],
        'retired': observed['retired'],
        'native_hash': format(fnv1a64(frame), '016x'),
        'stop_reason': spec['stop_reason'],
        'width': geometry['width'],
        'height': geometry['height'],
        'bpp': geometry['bpp'],
        'format': FORMAT,
        'non_uniform': non_uniform(frame),
        'uniform_value': None,
        'fb_r_ctrl': observed['fb_r_ctrl'],
        'fb_r_cfg2': observed['fb_r_cfg2'],
        'fb_r_sof1': observed['fb_r_sof1'],
        'fb_r_sof2': observed['fb_r_sof2'],
        'fb_w_sof1': observed['fb_w_sof1'],
        'fb_r_size': observed['fb_r_size'],
        'spg_control': observed['spg_control'],
        'spg_load': observed['spg_load'],
        'fb_line_double': observed['fb_line_double'],
        'field_count': observed['field_count'],
        'field_lines': observed['field_lines'],
        'field_basis': observed['field_basis'],
    }
    validate_record(record)
    check_record(record, spec, firmware, disc)
    return record


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--spec', default=str(SPEC))
    parser.add_argument('--check', metavar='RECORD')
    parser.add_argument('--record', action='store_true')
    parser.add_argument('--observation')
    parser.add_argument('--output')
    options = parser.parse_args(arguments)
    spec = load(options.spec)
    try:
        if options.check:
            record = load_record(options.check)
            check_record(record, spec)
            print('PASS: frame record native_hash=%s retired=%d'
                  % (record['native_hash'], record['retired']))
            return 0
        if options.record:
            if not options.observation or not options.output:
                parser.error('--record needs --observation and --output')
            observation = _strict_json(options.observation, RECORD_MAX_BYTES)
            firmware, disc = _generated_media()
            record = build_record(spec, observation, firmware, disc)
            Path(options.output).write_text(json.dumps(record, indent=2, sort_keys=True) + '\n',
                                            encoding='utf-8')
            print('Wrote frame record: native_hash=%s retired=%d'
                  % (record['native_hash'], record['retired']))
            return 0
        parser.error('one of --check or --record is required')
    except (OSError, ValueError) as error:
        sys.stderr.write('frame record: ' + str(error) + '\n')
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
