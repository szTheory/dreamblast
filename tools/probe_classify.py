"""Pure classifier: map one probe observation to the furthest stage and one registry reason code.

The registry (docs/probe-reasons.json) is the single source of names and classes; this module never
hard-codes them. classify() is a pure ordered function of the observation dict and the registry: it
mutates neither, opens no file and reads no clock. load_registry() is the only I/O.

Branch order is the published precedence (V013-PROBE sections 2.4 and 3.3): harness failure, then a
pre-run refusal, then the most specific guest stop, then a frame or marker, then a bounded-time
outcome. The two concentrated-page budget branches precede the generic budget branch, or the inferred
codes would be unreachable.
"""
import json

REGISTRY_SCHEMA = 1

# Detail keys the classifier branch table reads or writes. Every one must be declared in the
# registry's detail-key vocabulary, so a future branch cannot silently use an undeclared key.
# tests/test_probe_classifier.py enforces the subset relation and asserts fpu is present.
BRANCH_READ_KEYS = frozenset({
    'stage', 'sub_reason', 'fpu', 'region', 'selector', 'core_stop', 'marker', 'inferred',
    'last_device_read', 'ist', 'iml', 'page', 'repeats', 'width', 'height', 'non_uniform',
    'security_state', 'security_computed', 'security_expected',
    'uniform_value', 'native_hash', 'record_match', 'mismatch_field', 'frame_index',
    'stop_reason', 'bpp', 'format',
})

# Regions whose read has no model; a load fault there is an unimplemented register read. Flash is
# guest memory (reads are modelled), so it is not in this set.
MODELLED_DEVICE_REGIONS = frozenset({'gd', 'g1', 'pvr', 'aica', 'maple', 'holly', 'tmu', 'intc',
                                     'scif', 'rtc', 'device'})


def load_registry(path):
    """Return the parsed registry; refuse a non-object or a schema other than 1."""
    with open(path, 'r', encoding='utf-8') as handle:
        registry = json.load(handle)
    if not isinstance(registry, dict):
        raise ValueError('registry is not an object')
    if registry.get('schema') != REGISTRY_SCHEMA:
        raise ValueError('registry schema is not %d' % REGISTRY_SCHEMA)
    return registry


def entry_for_code(registry, code):
    """The registry entry for one numeric code; a missing code is an error, never a default."""
    for entry in registry.get('entries', ()):
        if entry.get('code') == code:
            return entry
    raise KeyError('no registry entry for code %r' % (code,))


def code_for_name(registry, name):
    """The numeric code for one published name; a missing name is an error, never a default."""
    for entry in registry.get('entries', ()):
        if entry.get('name') == name:
            return entry['code']
    raise KeyError('no registry entry named %r' % (name,))


def _validate_stage(name, registry):
    stages = registry.get('stages') or ()
    if isinstance(name, dict):
        name = name.get('name')
    if not isinstance(name, str) or name not in stages:
        raise ValueError('unknown stage %r' % (name,))
    return name


def _stage_name(observation, registry):
    """Validate every stage name in the observation and return the furthest one.

    The top-level stage is the driver's furthest stage. Stage-history duplicates collapse to their
    first occurrence; an unknown stage name, or a non-list history, is refused."""
    top = observation.get('stage')
    top_name = _validate_stage(top, registry) if top is not None else None
    furthest = top_name
    history = observation.get('stage_history')
    if history is not None:
        if not isinstance(history, list):
            raise ValueError('stage_history is not a list')
        seen = []
        for item in history:
            name = item.get('stage') if isinstance(item, dict) else item
            name = _validate_stage(name, registry)
            if name not in seen:
                seen.append(name)
        if top_name is None and seen:
            furthest = seen[-1]
    return furthest


def _stop_name(observation):
    stop = observation.get('stop_name')
    if stop is None:
        stop = observation.get('stop')
    if isinstance(stop, dict):
        stop = stop.get('name')
    return stop if isinstance(stop, str) else None


def _has_marker(observation):
    marker = observation.get('marker')
    return isinstance(marker, str) and marker != ''


def _marker_matches(observation):
    if not _has_marker(observation):
        return False
    expected = observation.get('expected_marker')
    return expected is None or observation.get('marker') == expected


def _concentrated_page(observation):
    """The dominant pc page and its count when one page holds at least half the samples."""
    pages = observation.get('pc_pages')
    if not isinstance(pages, list) or not pages:
        return None, 0
    samples = [(page.get('page'), page.get('count')) for page in pages
               if isinstance(page, dict) and type(page.get('count')) is int]
    total = sum(count for _, count in samples if count > 0)
    if total <= 0:
        return None, 0
    page, count = max(samples, key=lambda item: item[1])
    if len(samples) == 1 or count * 2 >= total:
        return page, count
    return None, 0


def _device_read(observation):
    events = observation.get('events')
    if not isinstance(events, dict):
        return None
    value = events.get('last_device_read')
    return value if value not in (None, 0) else None


def _modelled_device(region):
    return isinstance(region, str) and region in MODELLED_DEVICE_REGIONS


def _verdict(registry, name, stage, detail):
    """The published verdict; detail keeps only the keys its registry entry declares.

    The driver's observation detail is raw evidence, so a key an entry does not declare (an extra
    pc on a store fault, seconds on a budget, or a reason on a harness failure) must never become
    published verdict detail."""
    entry = entry_for_code(registry, code_for_name(registry, name))
    allowed = set(entry.get('detail_keys') or ())
    kept = {key: value for key, value in detail.items() if key in allowed}
    return {'stage': stage, 'code': entry['code'], 'name': entry['name'], 'class': entry['class'],
            'detail': kept}


def classify(observation, registry):
    """Map one observation dict to {stage, code, name, class, detail}. First match wins."""
    if not isinstance(observation, dict):
        raise ValueError('observation is not an object')
    stage = _stage_name(observation, registry)
    status = observation.get('status')
    stop = _stop_name(observation)
    detail = dict(observation.get('detail') or {})

    def verdict(name, extra=None):
        merged = dict(detail)
        if extra:
            merged.update(extra)
        return _verdict(registry, name, stage, merged)

    if status == 'harness-failure':
        if 'stage' not in detail and stage is not None:
            detail['stage'] = stage
        return _verdict(registry, 'harness_failure', stage, detail)

    if status == 'refused':
        sub_reason = detail.get('sub_reason', observation.get('reason'))
        return verdict('refused', {'sub_reason': sub_reason} if sub_reason is not None else None)

    # A failed G1 checksum is the root cause of the terminal stop that follows it, so it precedes the
    # stop branches: the ATA window stayed blocked and the driver never reached a disc read. Only a
    # state of 2 selects it; an unarmed (0) or passed (3) check leaves the stop classification alone.
    security = observation.get('security')
    if isinstance(security, dict) and security.get('state') == 2:
        return verdict('security_mismatch', {
            'security_state': security.get('state'),
            'security_computed': security.get('computed'),
            'security_expected': security.get('expected')})

    # A captured frame is the primary verdict: the frame bar is checked before the guest stop, so a
    # uniform frame is named and a record mismatch is named even when the run also stopped on a
    # terminal word. The stop stays visible in the frame's own stop_reason detail.
    frame = observation.get('frame')
    if isinstance(frame, dict):
        if frame.get('non_uniform') is False:
            extra = {}
            for key in ('width', 'height', 'uniform_value', 'frame_index', 'stop_reason'):
                if key in frame:
                    extra[key] = frame[key]
            return verdict('uniform_frame', extra)
        if frame.get('record_match') is False:
            extra = {}
            for key in ('mismatch_field', 'native_hash', 'frame_index', 'stop_reason',
                        'uniform_value'):
                if key in frame:
                    extra[key] = frame[key]
            return verdict('frame_record_mismatch', extra)
        extra = {}
        for key in ('width', 'height', 'non_uniform'):
            if key in frame:
                extra[key] = frame[key]
        return verdict('frame', extra)

    if stop == 'unsupported_opcode':
        return verdict('unsupported_fpu_opcode' if detail.get('fpu') is True else 'unsupported_opcode')

    if stop == 'fetch_fault':
        return verdict('fetch_fault')

    if stop == 'store_fault':
        return verdict('flash_access_refused' if detail.get('region') == 'flash' else 'store_fault')

    if stop == 'load_fault':
        return verdict('unimplemented_register_read' if _modelled_device(detail.get('region'))
                       else 'load_fault')

    if stop == 'illegal_slot':
        return verdict('illegal_slot')

    if stop == 'maple_fault':
        return verdict('unimplemented_register_write', {'region': 'maple', 'core_stop': stop})

    if stop == 'aica_fault':
        return verdict('unimplemented_register_write', {'region': 'aica', 'core_stop': stop})

    if stop == 'bios_vector':
        return verdict('missing_syscall_function' if detail.get('selector') is not None
                       else 'missing_syscall_vector')

    if stop == 'serial_full':
        return verdict('harness_failure', {'core_stop': stop})

    if stop == 'bl1_exception':
        return verdict('bl1_exception')

    if stop == 'program_return':
        if _marker_matches(observation):
            return verdict('marker', {'marker': observation.get('marker')})
        # The driver reports a clean program return as exit 0 with status returned; that is the
        # declared exit sentinel, so it is success code 0, not a harness failure.
        if observation.get('status') == 'returned':
            return verdict('ok')
        return verdict('harness_failure', {'core_stop': stop})

    if status == 'returned':
        if _has_marker(observation):
            return verdict('marker', {'marker': observation.get('marker')})
        return verdict('harness_failure', {'core_stop': stop or 'returned'})

    frame = observation.get('frame')
    if status == 'frame' and not isinstance(frame, dict):
        return verdict('frame')

    if status == 'budget' or stop == 'budget':
        page, repeats = _concentrated_page(observation)
        device_read = _device_read(observation)
        if page is not None and device_read is not None:
            events = observation.get('events') if isinstance(observation.get('events'), dict) else {}
            extra = {'inferred': True, 'page': page, 'repeats': repeats,
                     'last_device_read': device_read}
            if 'ist' in events:
                extra['ist'] = events['ist']
            if 'iml' in events:
                extra['iml'] = events['iml']
            return verdict('interrupt_wait', extra)
        if page is not None:
            return verdict('infinite_loop', {'inferred': True, 'page': page, 'repeats': repeats})
        return verdict('budget', {'stage': stage})

    core_stop = detail.get('core_stop') or stop
    return verdict('harness_failure', {'core_stop': core_stop} if core_stop is not None else None)
