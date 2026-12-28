"""Registry contract: codes 0-27 contiguous and unique, enum order equals JSON order, digest pinned.

Every mutation control prints one CONTROL line and the file ends with one PASS line. Run with
python3 -I (no site, no user path); the registry is public and carries no media data."""
import copy
import hashlib
import json
from pathlib import Path
import re

if not __debug__:
    raise RuntimeError('Tests must run with assertions enabled')

root = Path(__file__).resolve().parent.parent
REGISTRY = root / 'docs' / 'probe-reasons.json'
HEADER = root / 'tools' / 'probe_reasons.h'

EXPECTED_STAGES = ('firmware-mapped', 'BIOS-entry', 'disc-read', 'IP.BIN', '1ST_READ',
                   'PVR-init', 'license-screen', 'game-frame')
# Each element is (SHA-256 hex of the raw registry bytes, entry count, reason), in append order.
# The last element is the one enforced. An earlier element is history: never edit, reorder or remove
# one; append a new element in the same commit that changes the registry.
REGISTRY_PINS = (
    ('8b8c0c57cca1debc8c9fae0796244763b752bb5d7539aeda0b06675313069da0', 24,
     'initial registry: codes 0-23, eight stages, entry 23 detail keys'),
    ('d418823affa1b829e4a96abcba78c254381b439d3c3f39f89bfe3ec1a838413b', 24,
     'completed every entry detail_keys set and the branch-table vocabulary'),
    ('0167e5a6653d4e89d019fde7ce832b55b57c86a30dcd48360080c073e4e7d7f5', 25,
     'appended code 24 bl1_exception without renumbering'),
    ('1472aee009e34722e4822aebcec79e1fb26fea4b1e92d300496713b4f8ab205f', 26,
     'appended code 25 security_mismatch and the three security detail keys without renumbering'),
    ('8139511890c25314a3da993298f887f6d9d54df64c2ca191a5cddfd52128ca7f', 28,
     'appended codes 26 uniform_frame and 27 frame_record_mismatch and eight frame detail keys'),
)
controls = 0


def control(message):
    global controls
    controls += 1
    print('CONTROL ' + message)


def enumerators(header_text):
    block = re.search(r'typedef enum dbprobe_reason \{(.*?)\} dbprobe_reason;', header_text, re.S)
    assert block, 'no dbprobe_reason enum'
    return [name.lower() for name in re.findall(r'DBPROBE_([A-Z0-9_]+)', block.group(1))]


def registry_errors(registry, enum_names):
    """Every contract violation in a registry dict; empty means valid."""
    errors = []
    if not isinstance(registry, dict):
        return ['registry is not an object']
    if registry.get('schema') != 1:
        errors.append('schema is not 1')
    if registry.get('version') != 1:
        errors.append('version is not 1')
    stages = registry.get('stages')
    if not isinstance(stages, list) or not stages:
        errors.append('stages is not a non-empty list')
    else:
        if len(set(stages)) != len(stages):
            errors.append('duplicate stage name')
        if tuple(stages) != EXPECTED_STAGES:
            errors.append('stage names or order differ from the fixed ladder')
    entries = registry.get('entries')
    if not isinstance(entries, list) or not entries:
        errors.append('entries is not a non-empty list')
        return errors
    codes = [entry.get('code') for entry in entries]
    names = [entry.get('name') for entry in entries]
    if any(type(code) is not int for code in codes):
        errors.append('a code is not an integer')
    else:
        if codes != list(range(len(codes))):
            errors.append('codes are not contiguous from 0')
        if codes != list(range(28)):
            errors.append('codes are not exactly 0-27')
    if len(set(codes)) != len(codes):
        errors.append('duplicate code')
    if any(type(code) is int and (code < 0 or code > 27) for code in codes):
        errors.append('a code is outside 0-27')
    if len(set(names)) != len(names):
        errors.append('duplicate name')
    if names != enum_names:
        errors.append('enum and registry order differ')
    vocabulary = registry.get('detail_keys')
    if not isinstance(vocabulary, list) or not vocabulary:
        errors.append('detail_keys vocabulary is missing')
    else:
        vocabulary = set(vocabulary)
        for entry in entries:
            if not entry.get('class'):
                errors.append('missing class for %r' % entry.get('name'))
            if not entry.get('meaning'):
                errors.append('missing meaning for %r' % entry.get('name'))
            if not isinstance(entry.get('detail_keys'), list):
                errors.append('missing detail_keys for %r' % entry.get('name'))
            else:
                extra = set(entry['detail_keys']) - vocabulary
                if extra:
                    errors.append('entry %r reads undeclared detail keys %s'
                                  % (entry.get('name'), sorted(extra)))
    return errors


def pin_errors(raw, registry):
    """Differences between the raw registry and the last pin element; empty means pinned."""
    digest, count, _ = REGISTRY_PINS[-1]
    errors = []
    if hashlib.sha256(raw).hexdigest() != digest:
        errors.append('digest differs from the last pin element')
    if len(registry.get('entries') or ()) != count:
        errors.append('entry count differs from the last pin element')
    return errors


def main():
    header_text = HEADER.read_text(encoding='utf-8')
    raw = REGISTRY.read_bytes()
    registry = json.loads(raw)
    enum_names = enumerators(header_text)
    assert 'DBPROBE_REGISTRY_VERSION 1U' in header_text, 'registry version macro missing'
    assert len(enum_names) == 28, len(enum_names)
    control('enum: %d enumerators parsed from probe_reasons.h' % len(enum_names))
    errors = registry_errors(registry, enum_names)
    assert errors == [], errors
    control('registry: schema 1, version 1, codes 0-27, eight fixed stages')
    found = pin_errors(raw, registry)
    assert found == [], found
    control('pin: raw digest and entry count match the last REGISTRY_PINS element')

    def mutated(mutate):
        candidate = copy.deepcopy(registry)
        mutate(candidate)
        return registry_errors(candidate, enum_names)

    cases = (
        ('empty-entries', lambda r: r.__setitem__('entries', []), 'entries is not a non-empty list'),
        ('duplicate-code', lambda r: r['entries'][1].__setitem__('code', r['entries'][0]['code']),
         'duplicate code'),
        ('gap', lambda r: r['entries'].pop(5), 'codes are not contiguous from 0'),
        ('duplicate-name', lambda r: r['entries'][1].__setitem__('name', r['entries'][0]['name']),
         'duplicate name'),
        ('negative-code', lambda r: r['entries'][0].__setitem__('code', -1), 'a code is outside 0-27'),
        ('above-27', lambda r: r['entries'][-1].__setitem__('code', 28), 'a code is outside 0-27'),
        ('stage-order', lambda r: r['stages'].__setitem__(1, 'game-frame'),
         'stage names or order differ from the fixed ladder'),
        ('duplicate-stage', lambda r: r['stages'].append(r['stages'][0]), 'duplicate stage name'),
        ('undeclared-detail', lambda r: r['entries'][0]['detail_keys'].append('not_a_key'),
         'undeclared detail keys'),
        ('rename', lambda r: r['entries'][1].__setitem__('name', 'renamed'),
         'enum and registry order differ'),
    )
    for name, mutate, expected in cases:
        found = mutated(mutate)
        assert any(expected in error for error in found), (name, found)
        control('%s: refused (%s)' % (name, expected))

    wrong = bytearray(raw)
    wrong[-2] = ord(' ') if wrong[-2] != ord(' ') else ord('\n')
    found = pin_errors(bytes(wrong), registry)
    assert any('digest differs' in error for error in found), found
    control('digest: a changed byte is refused')

    print('PASS: probe_reasons entries=%d stages=%d controls=%d' % (
        len(registry['entries']), len(registry['stages']), controls))


main()
