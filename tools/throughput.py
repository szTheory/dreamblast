"""Interleaved two-arm throughput runner for the fixed-work workloads of dreamblast-throughput.

Each sample runs both arms in fresh processes, alternating which arm goes first. With one build directory
the arms are the same binary, which gives A/A pairs that show the noise floor. The record states what was
measured; it applies no pass threshold. Standard library only."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import re
import runpy
import statistics
import struct
import subprocess
import sys
import tempfile
import time

root = Path(__file__).resolve().parent.parent
helpers = runpy.run_path(str(root / 'tools/verification.py'))
MIN_INSTRUCTIONS = 500000000
MIN_SAMPLES = 9
CHILD_TIMEOUT = 120
BUDGET_CHUNK = 1000000
WORKLOADS = ('diagnostic-branch', 'interactive-neutral', 'system-forms')
QUALIFYING_PAIRS = 10
GUEST_BYTES = 484
GUEST_SHA256 = '0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007'
GUEST_SOURCE = 'tests/test_interactive_devices.c'
GUEST_CASE = 'case_interactive_guest_words'
DIAGNOSTIC_INPUT = bytes((0xfe, 0xaf, 0x09, 0x00))
SYSTEM_FORM_WORDS = (0x0102, 0x0222, 0x422e, 0x0332, 0x433e, 0x0442, 0x444e, 0x053a, 0xaff6, 0x0009)
WORKLOAD_INPUTS = {
    'diagnostic-branch': {'kind': 'embedded-program', 'bytes': len(DIAGNOSTIC_INPUT),
                          'sha256': hashlib.sha256(DIAGNOSTIC_INPUT).hexdigest()},
    'interactive-neutral': {'kind': 'encoded-source-case', 'source': GUEST_SOURCE, 'case': GUEST_CASE,
                            'bytes': GUEST_BYTES, 'sha256': GUEST_SHA256},
    'system-forms': {'kind': 'embedded-system-forms', 'bytes': len(SYSTEM_FORM_WORDS) * 2,
                     'sha256': hashlib.sha256(struct.pack('<10H', *SYSTEM_FORM_WORDS)).hexdigest()},
}
BASELINE_COMMIT = 'b66c819471b59fdcb64192fac05efcb418c8551b'
BASELINE_BUILD_IDENTITY = 'dreamblast-9270b099d35597a87b353909bebf1f3f016de6e713225982659f89ea0b27aa96'
MEASUREMENT_INTERPRETATION = 'changes below 5% are below the measurement band; no performance pass threshold'
GUEST_CLOCK_HZ = 200000000
SINGLE_ARM_MINIMUM_SAMPLES = 3
TIMING_SCOPE = ('wall seconds are process elapsed around each sample subprocess; they include process startup '
                'and JSON output, not pure core time')
CLEAN_SCOPE = ('src', 'include', 'disc', 'tools', 'tests', 'scripts', 'cmake', 'CMakeLists.txt')


class Refusal(ValueError):
    pass


def _record_require(condition, reason):
    if not condition:
        raise Refusal(reason)


def _finite_number(value, label, minimum=None):
    try:
        finite = type(value) in (int, float) and math.isfinite(value)
    except OverflowError:
        finite = False
    if not finite:
        raise Refusal(label + ' must be a finite number')
    if minimum is not None and value < minimum:
        raise Refusal(label + ' is outside its allowed range')
    return value


def _summary_from_pairs(pairs, instructions):
    baseline = [pair['samples']['baseline']['seconds'] for pair in pairs]
    final = [pair['samples']['final']['seconds'] for pair in pairs]
    ratios = [new / old for old, new in zip(baseline, final)]
    if any(not math.isfinite(ratio) or ratio <= 0 for ratio in ratios):
        raise Refusal('paired time ratio is not finite and positive')
    median_ratio = statistics.median(ratios)
    baseline_rate = instructions / statistics.median(baseline)
    final_rate = instructions / statistics.median(final)
    speedup = 1.0 / median_ratio
    if not all(math.isfinite(value) and value > 0 for value in (baseline_rate, final_rate, speedup)):
        raise Refusal('derived throughput summary is not finite and positive')
    return {
        'baseline': {'median_seconds': statistics.median(baseline), 'min_seconds': min(baseline),
                     'max_seconds': max(baseline),
                     'instructions_per_second': baseline_rate},
        'final': {'median_seconds': statistics.median(final), 'min_seconds': min(final),
                  'max_seconds': max(final),
                  'instructions_per_second': final_rate},
        'time_ratio_final_over_baseline': {'median': median_ratio, 'min': min(ratios), 'max': max(ratios)},
        'speedup_final_over_baseline': speedup,
    }


def _summary_matches(actual, expected):
    if isinstance(expected, dict):
        return isinstance(actual, dict) and set(actual) == set(expected) and all(
            _summary_matches(actual[key], value) for key, value in expected.items())
    if type(expected) is float:
        try:
            finite = type(actual) in (int, float) and math.isfinite(actual)
        except OverflowError:
            finite = False
        return finite and math.isclose(actual, expected, rel_tol=1e-12, abs_tol=0.0)
    return type(actual) is type(expected) and actual == expected


def _effective_optimization(argv):
    options = [arg for arg in argv if re.fullmatch(r'-O(?:[0-3]|s|z|fast|g)?', arg)]
    return options[-1] if options else None


def _validate_arm(arm_data, expected_revision, label):
    fields = {'api_revision', 'git_commit', 'build_identity', 'binary_sha256', 'compiler',
              'compiler_version', 'generator', 'configuration', 'sanitizers', 'throughput_source_sha256', 'core_sources',
              'effective_compile_options'}
    _record_require(isinstance(arm_data, dict) and set(arm_data) == fields,
                    label + ' arm fields differ from the closing schema')
    _record_require(type(arm_data['api_revision']) is int and arm_data['api_revision'] == expected_revision,
                    label + ' API revision mismatch')
    _record_require(isinstance(arm_data['git_commit'], str) and
                    len(arm_data['git_commit']) == 40 and
                    all(ch in '0123456789abcdef' for ch in arm_data['git_commit']),
                    label + ' Git commit is invalid')
    _record_require(isinstance(arm_data['build_identity'], str) and
                    arm_data['build_identity'].startswith('dreamblast-') and
                    len(arm_data['build_identity']) == len('dreamblast-') + 64 and
                    all(ch in '0123456789abcdef' for ch in arm_data['build_identity'][len('dreamblast-'):]),
                    label + ' build identity is invalid')
    _record_require(isinstance(arm_data['binary_sha256'], str) and
                    len(arm_data['binary_sha256']) == 64 and
                    all(ch in '0123456789abcdef' for ch in arm_data['binary_sha256']),
                    label + ' binary hash is invalid')
    _record_require(isinstance(arm_data['throughput_source_sha256'], str) and
                    len(arm_data['throughput_source_sha256']) == 64 and
                    all(ch in '0123456789abcdef' for ch in arm_data['throughput_source_sha256']),
                    label + ' throughput source hash is invalid')
    _record_require(isinstance(arm_data['compiler'], str) and arm_data['compiler'] and
                    isinstance(arm_data['compiler_version'], str) and arm_data['compiler_version'] and
                    isinstance(arm_data['generator'], str) and arm_data['generator'],
                    label + ' compiler or generator identity is missing')
    _record_require(arm_data['configuration'] == 'Release' and arm_data['sanitizers'] == 'OFF',
                    label + ' build configuration differs')
    sources = arm_data['core_sources']
    _record_require(isinstance(sources, list) and sources and sources == sorted(set(sources)) and
                    all(isinstance(path, str) and path.startswith('src/') and path.endswith('.c')
                        for path in sources), label + ' Core source inventory is invalid')
    options = arm_data['effective_compile_options']
    expected_paths = set(sources) | {'tools/throughput.c'}
    _record_require(isinstance(options, dict) and set(options) == expected_paths,
                    label + ' compile-command source coverage differs')
    _record_require(all(isinstance(argv, list) and argv and all(isinstance(arg, str) and arg
                        for arg in argv) for argv in options.values()),
                    label + ' effective compiler options are malformed')
    for argv in options.values():
        _record_require('-c' in argv and '<INPUT>' in argv and
                        any(arg in ('-o', '/Fo') and index + 1 < len(argv) and argv[index + 1] == '<OUTPUT>'
                            for index, arg in enumerate(argv)),
                        label + ' compile command omitted its normalized input or output position')
        _record_require('-std=c17' in argv and
                        _effective_optimization(argv) in ('-O', '-O1', '-O2', '-O3', '-Os', '-Oz', '-Ofast'),
                        label + ' compile options do not establish C17 Release optimization')
        _record_require(not any('fsanitize' in arg for arg in argv),
                        label + ' compile options contain sanitizer instrumentation')
        for index, arg in enumerate(argv):
            _record_require(re.search(r'(^|[=,])/(?!/)[^,=\s]+', arg) is None,
                            label + ' compile options expose an absolute path')
            path_value = arg
            for marker in ('-I', '-F', '-isystem', '-iquote', '-isysroot', '-include', '-idirafter', '-iframework'):
                if arg == marker and index + 1 < len(argv):
                    path_value = argv[index + 1]
                    break
                if arg.startswith(marker) and len(arg) > len(marker):
                    path_value = arg[len(marker):]
                    break
            _record_require(not os.path.isabs(path_value),
                            label + ' compile options expose an absolute path')
    _record_require(len({tuple(options[path]) for path in sources}) == 1,
                    label + ' Core compile options differ within the target')


def _validate_arm_pair(arms):
    _record_require(isinstance(arms, dict) and set(arms) == {'baseline', 'final'},
                    'arms must contain baseline and final')
    for label, revision in (('baseline', 5), ('final', 6)):
        _validate_arm(arms[label], revision, label)
    _record_require(arms['baseline']['compiler'] == arms['final']['compiler'] and
                    arms['baseline']['compiler_version'] == arms['final']['compiler_version'] and
                    arms['baseline']['generator'] == arms['final']['generator'],
                    'both arms must use the same compiler and generator')
    _record_require(arms['baseline']['effective_compile_options']['tools/throughput.c'] ==
                    arms['final']['effective_compile_options']['tools/throughput.c'],
                    'throughput compiler options differ between arms')
    _record_require(arms['baseline']['effective_compile_options'][arms['baseline']['core_sources'][0]] ==
                    arms['final']['effective_compile_options'][arms['final']['core_sources'][0]],
                    'Core compiler options differ between arms')
    _record_require(arms['baseline']['git_commit'] == BASELINE_COMMIT,
                    'baseline arm is not the pinned baseline commit')
    _record_require(arms['baseline']['build_identity'] == BASELINE_BUILD_IDENTITY,
                    'baseline arm is not the pinned baseline build identity')
    _record_require(arms['baseline']['git_commit'] != arms['final']['git_commit'] and
                    arms['baseline']['build_identity'] != arms['final']['build_identity'] and
                    arms['baseline']['binary_sha256'] != arms['final']['binary_sha256'],
                    'baseline and final provenance must identify distinct builds')
    _record_require(arms['baseline']['throughput_source_sha256'] == arms['final']['throughput_source_sha256'],
                    'throughput workload driver sources differ between arms')


def validate_comparison_record(record):
    """Validate a completed two-arm record and recompute its summaries from raw samples."""
    top_fields = {'schema', 'status', 'mode', 'configuration', 'minimum_pairs',
                  'minimum_instructions_per_sample', 'measurement_band_percent',
                  'measurement_interpretation', 'platform', 'loads', 'arms', 'workloads'}
    _record_require(isinstance(record, dict) and set(record) == top_fields,
                    'record fields differ from the closing schema')
    _record_require(record['schema'] == 2 and record['status'] == 'qualified' and record['mode'] == 'ab',
                    'trial or foreign record cannot be qualified')
    _record_require(record['configuration'] == 'Release' and record['minimum_pairs'] == QUALIFYING_PAIRS and
                    record['minimum_instructions_per_sample'] == MIN_INSTRUCTIONS and
                    record['measurement_band_percent'] == 5 and
                    record['measurement_interpretation'] == MEASUREMENT_INTERPRETATION,
                    'closing qualification limits differ')
    platform_data = record['platform']
    _record_require(isinstance(platform_data, dict) and set(platform_data) ==
                    {'name', 'architecture', 'translation'} and
                    all(isinstance(value, str) and value for value in platform_data.values()),
                    'platform and translation metadata are incomplete')
    loads = record['loads']
    _record_require(isinstance(loads, dict) and set(loads) == {'before', 'after'},
                    'load observations are incomplete')
    for moment in ('before', 'after'):
        value = loads[moment]
        _record_require(isinstance(value, list) and len(value) == 3,
                        moment + ' load average is malformed')
        for item in value:
            _finite_number(item, moment + ' load average', 0)
    _validate_arm_pair(record['arms'])
    workloads = record['workloads']
    _record_require(isinstance(workloads, dict) and set(workloads) == set(WORKLOADS),
                    'workload inventory differs')
    pair_counts = {}
    for name in WORKLOADS:
        workload = workloads[name]
        _record_require(isinstance(workload, dict) and set(workload) ==
                        {'input', 'instructions_per_sample', 'pair_count', 'pairs', 'summary'},
                        name + ' workload fields differ')
        _record_require(workload['input'] == WORKLOAD_INPUTS[name], name + ' workload input identity differs')
        instructions = workload['instructions_per_sample']
        pairs = workload['pairs']
        _record_require(type(instructions) is int and instructions >= MIN_INSTRUCTIONS,
                        name + ' work count is below the qualification minimum')
        _record_require(type(workload['pair_count']) is int and workload['pair_count'] >= QUALIFYING_PAIRS
                        and isinstance(pairs, list) and len(pairs) == workload['pair_count'],
                        name + ' pair count is below the qualification minimum or inconsistent')
        pair_counts[name] = workload['pair_count']
        expected_calls = (instructions + BUDGET_CHUNK - 1) // BUDGET_CHUNK
        for index, pair in enumerate(pairs):
            _record_require(isinstance(pair, dict) and set(pair) == {'index', 'order', 'samples'} and
                            type(pair['index']) is int and pair['index'] == index,
                            name + ' pair order or index is malformed')
            expected_order = ['baseline', 'final'] if index % 2 == 0 else ['final', 'baseline']
            _record_require(pair['order'] == expected_order,
                            name + ' pairs do not alternate baseline/final order')
            samples = pair['samples']
            _record_require(isinstance(samples, dict) and set(samples) == {'baseline', 'final'},
                            name + ' pair samples are incomplete')
            for label in ('baseline', 'final'):
                sample_data = samples[label]
                expected_sample_fields = {'workload', 'seconds', 'instructions', 'calls', 'retired',
                                          'api_revision', 'build_identity', 'binary_sha256'}
                _record_require(isinstance(sample_data, dict) and set(sample_data) == expected_sample_fields,
                                name + ' sample fields differ')
                _record_require(sample_data['workload'] == name, name + ' sample workload identity mismatch')
                seconds = _finite_number(sample_data['seconds'], name + ' sample duration', 0)
                _record_require(seconds > 0, name + ' sample duration must be positive')
                arm_data = record['arms'][label]
                _record_require(sample_data['instructions'] == instructions and
                                sample_data['retired'] == instructions and
                                sample_data['calls'] == expected_calls,
                                name + ' sample work count differs')
                _record_require(sample_data['api_revision'] == arm_data['api_revision'],
                                name + ' sample API revision mismatch')
                _record_require(sample_data['build_identity'] == arm_data['build_identity'],
                                name + ' sample build identity mismatch')
                _record_require(sample_data['binary_sha256'] == arm_data['binary_sha256'],
                                name + ' sample binary hash mismatch')
        expected_summary = _summary_from_pairs(pairs, instructions)
        _record_require(_summary_matches(workload['summary'], expected_summary),
                        name + ' summary does not match raw paired samples')
    return {'workloads': len(WORKLOADS), 'pairs_per_workload': pair_counts}


def _record_summary(samples, instructions, guest_clock_hz):
    """Per-workload summary recomputed from raw single-arm samples; time is reported, never gated."""
    seconds = [sample['seconds'] for sample in samples]
    real_time_factors = [sample['real_time_factor'] for sample in samples]
    cpu_seconds = [sample['cpu_seconds_per_guest_second'] for sample in samples]
    median_seconds = statistics.median(seconds)
    return {
        'median_seconds': median_seconds,
        'min_seconds': min(seconds),
        'max_seconds': max(seconds),
        'instructions_per_second': instructions / median_seconds,
        'median_real_time_factor': statistics.median(real_time_factors),
        'min_real_time_factor': min(real_time_factors),
        'max_real_time_factor': max(real_time_factors),
        'median_cpu_seconds_per_guest_second': statistics.median(cpu_seconds),
        'min_cpu_seconds_per_guest_second': min(cpu_seconds),
        'max_cpu_seconds_per_guest_second': max(cpu_seconds),
        'final_state_hash': samples[0]['final_state_hash'],
    }


def validate_single_arm_record(record):
    """Validate a schema-3 single-arm record and recompute its derived fields from raw samples."""
    top_fields = {'schema', 'status', 'mode', 'configuration', 'guest_clock_hz',
                  'minimum_instructions_per_sample', 'minimum_samples', 'measurement_band_percent',
                  'measurement_interpretation', 'timing_scope', 'platform', 'loads', 'arm', 'workloads'}
    _record_require(isinstance(record, dict) and set(record) == top_fields,
                    'record fields differ from the closing schema')
    _record_require(record['schema'] == 3 and record['status'] == 'qualified' and record['mode'] == 'single-arm',
                    'single-arm record fields differ')
    _record_require(record['configuration'] == 'Release' and
                    record['minimum_instructions_per_sample'] == MIN_INSTRUCTIONS and
                    record['minimum_samples'] == SINGLE_ARM_MINIMUM_SAMPLES and
                    record['measurement_band_percent'] == 5 and
                    record['measurement_interpretation'] == MEASUREMENT_INTERPRETATION and
                    record['timing_scope'] == TIMING_SCOPE,
                    'single-arm record limits differ')
    guest_clock_hz = record['guest_clock_hz']
    _record_require(type(guest_clock_hz) is int and guest_clock_hz == GUEST_CLOCK_HZ,
                    'guest_clock_hz differs from the declared 200 MHz model')
    platform_data = record['platform']
    _record_require(isinstance(platform_data, dict) and set(platform_data) ==
                    {'name', 'architecture', 'translation'} and
                    all(isinstance(value, str) and value for value in platform_data.values()),
                    'platform and translation metadata are incomplete')
    loads = record['loads']
    _record_require(isinstance(loads, dict) and set(loads) == {'before', 'after'},
                    'load observations are incomplete')
    for moment in ('before', 'after'):
        value = loads[moment]
        _record_require(isinstance(value, list) and len(value) == 3,
                        moment + ' load average is malformed')
        for item in value:
            _finite_number(item, moment + ' load average', 0)
    _validate_arm(record['arm'], helpers['API_REVISION'], 'arm')
    workloads = record['workloads']
    _record_require(isinstance(workloads, dict) and set(workloads) == set(WORKLOADS),
                    'workload inventory differs')
    sample_counts = {}
    expected_sample_fields = {'index', 'workload', 'seconds', 'instructions', 'calls', 'retired',
                              'api_revision', 'build_identity', 'binary_sha256', 'real_time_factor',
                              'cpu_seconds_per_guest_second', 'final_state_hash'}
    for name in WORKLOADS:
        workload = workloads[name]
        _record_require(isinstance(workload, dict) and set(workload) ==
                        {'input', 'instructions_per_sample', 'sample_count', 'samples', 'summary'},
                        name + ' workload fields differ')
        _record_require(workload['input'] == WORKLOAD_INPUTS[name], name + ' workload input identity differs')
        instructions = workload['instructions_per_sample']
        samples = workload['samples']
        _record_require(type(instructions) is int and instructions >= MIN_INSTRUCTIONS,
                        name + ' work count is below the qualification minimum')
        _record_require(type(workload['sample_count']) is int and
                        workload['sample_count'] >= SINGLE_ARM_MINIMUM_SAMPLES and
                        isinstance(samples, list) and len(samples) == workload['sample_count'],
                        name + ' sample count is below the qualification minimum or inconsistent')
        sample_counts[name] = workload['sample_count']
        expected_calls = (instructions + BUDGET_CHUNK - 1) // BUDGET_CHUNK
        for index, sample_data in enumerate(samples):
            _record_require(isinstance(sample_data, dict) and set(sample_data) == expected_sample_fields,
                            name + ' sample fields differ')
            _record_require(type(sample_data['index']) is int and sample_data['index'] == index,
                            name + ' sample index is malformed')
            _record_require(sample_data['workload'] == name, name + ' sample workload identity mismatch')
            _record_require(sample_data['instructions'] == instructions and
                            sample_data['retired'] == instructions and
                            sample_data['calls'] == expected_calls,
                            name + ' sample work count differs')
            arm_data = record['arm']
            _record_require(sample_data['api_revision'] == arm_data['api_revision'],
                            name + ' sample API revision mismatch')
            _record_require(sample_data['build_identity'] == arm_data['build_identity'],
                            name + ' sample build identity mismatch')
            _record_require(sample_data['binary_sha256'] == arm_data['binary_sha256'],
                            name + ' sample binary hash mismatch')
            seconds = _finite_number(sample_data['seconds'], name + ' sample duration', 0)
            _record_require(seconds > 0, name + ' sample duration must be positive')
            real_time_factor = _finite_number(sample_data['real_time_factor'], 'real_time_factor', 0)
            _record_require(real_time_factor > 0, 'real_time_factor is outside its allowed range')
            cpu_seconds = _finite_number(sample_data['cpu_seconds_per_guest_second'],
                                         'cpu_seconds_per_guest_second', 0)
            _record_require(cpu_seconds > 0, 'cpu_seconds_per_guest_second is outside its allowed range')
            guest_seconds = sample_data['retired'] / guest_clock_hz
            expected_rtf = guest_seconds / seconds
            expected_cpu = seconds / guest_seconds
            _record_require(math.isclose(real_time_factor, expected_rtf, rel_tol=1e-12, abs_tol=0.0),
                            'real_time_factor does not match retired and seconds')
            _record_require(math.isclose(cpu_seconds, expected_cpu, rel_tol=1e-12, abs_tol=0.0),
                            'cpu_seconds_per_guest_second does not match retired and seconds')
            hash_value = sample_data['final_state_hash']
            _record_require(isinstance(hash_value, str) and re.fullmatch(r'[0-9a-f]{16}', hash_value),
                            'final_state_hash is missing or malformed')
            _record_require(hash_value != '0000000000000000',
                            'final_state_hash is the all-zero sentinel')
        _record_require(len({sample_data['final_state_hash'] for sample_data in samples}) == 1,
                        'final_state_hash differs within a workload')
        expected_summary = _record_summary(samples, instructions, guest_clock_hz)
        _record_require(_summary_matches(workload['summary'], expected_summary),
                        name + ' summary does not match raw single-arm samples')
    return {'workloads': len(WORKLOADS), 'samples_per_workload': sample_counts}


def validate_record_command(path):
    with Path(path).open('rb') as stream:
        data = stream.read(8 * 1024 * 1024 + 1)
    if len(data) > 8 * 1024 * 1024:
        raise Refusal('throughput record exceeds its size bound')
    record = json.loads(data, object_pairs_hook=helpers['_pairs'], parse_constant=helpers['_bad_constant'])
    if not isinstance(record, dict):
        raise Refusal('record fields differ from the closing schema')
    if record.get('schema') == 3:
        result = validate_single_arm_record(record)
        print('PASS: throughput single-arm record workloads=%d samples_per_workload=%s; '
              'no performance pass threshold' %
              (result['workloads'], json.dumps(result['samples_per_workload'], sort_keys=True)))
        return
    result = validate_comparison_record(record)
    print('PASS: throughput qualification record workloads=%d pairs_per_workload=%s; no performance pass threshold' %
          (result['workloads'], json.dumps(result['pairs_per_workload'], sort_keys=True)))


def sha256_file(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def arm(build, config):
    """One arm: the throughput binary of a build directory, its build identity and its recorded configuration."""
    metadata = json.loads((build / ('targets-' + config + '.json')).read_text())
    if metadata.get('sanitizers') != 'OFF':
        raise Refusal('sanitizers must be OFF for a throughput record')
    binary = Path(metadata['throughput'])
    if not binary.is_file():
        raise Refusal('the throughput binary is missing; build the dreamblast-throughput target')
    identity = (build / ('identity-' + config + '.txt')).read_text().strip()
    cache = (build / 'CMakeCache.txt').read_text().splitlines()
    kind = next((line.split('=', 1)[1] for line in cache if line.startswith('CMAKE_BUILD_TYPE:STRING=')), '')
    if kind != config:
        raise Refusal('the build directory is configured as ' + (kind or 'an unknown type') + ', not ' + config)
    return {'binary': binary, 'identity': identity, 'before': sha256_file(binary), 'compiler': metadata['compiler'],
            'compiler_version': metadata['compiler_version']}


def _cmake_cache(build):
    values = {}
    for line in (build / 'CMakeCache.txt').read_text().splitlines():
        if ':' in line and '=' in line and not line.startswith('//'):
            key, value = line.split('=', 1)
            values[key.split(':', 1)[0]] = value
    return values


def _source_inventory(source):
    cmake = (source / 'CMakeLists.txt').read_text()
    variable = re.search(r'(?m)^\s*set\s*\(\s*DREAMBLAST_CORE_SOURCES\s+([^)]*)\)', cmake)
    if variable:
        declared = variable.group(1)
    else:
        target = re.search(r'add_library\s*\(\s*dreamblast_core\s+STATIC\s+([^)]*)\)', cmake)
        if not target:
            raise Refusal('cannot establish the declared Core translation units')
        declared = target.group(1)
    sources = sorted(set(Path(value).as_posix() for value in declared.split()
                          if value.endswith('.c')))
    if not sources or any(not value.startswith('src/') or not (source / value).is_file() for value in sources):
        raise Refusal('declared Core translation unit inventory is malformed')
    return sources


def _compile_argv(row):
    if isinstance(row.get('arguments'), list) and row['arguments'] and all(
            isinstance(arg, str) for arg in row['arguments']):
        return list(row['arguments'])
    if isinstance(row.get('command'), str):
        import shlex
        return shlex.split(row['command'])
    raise Refusal('compile database row has no command arguments')


def _output_from_argv(argv, row):
    if isinstance(row.get('output'), str):
        return row['output']
    for index, arg in enumerate(argv[:-1]):
        if arg in ('-o', '/Fo'):
            return argv[index + 1]
    return ''


def _normal_path(value, source, build):
    candidate = Path(value)
    if not candidate.is_absolute():
        return value
    candidate = candidate.resolve()
    # Build directories may live below the checkout; prefer their more specific root.
    for root_path, label in ((build.resolve(), '<BUILD_ROOT>'), (source.resolve(), '<SOURCE_ROOT>')):
        try:
            relative = candidate.relative_to(root_path).as_posix()
            return label if relative == '.' else label + '/' + relative
        except ValueError:
            continue
    raise Refusal('compile command contains an unrecognized absolute path')


def _normalize_embedded_paths(argument, source, build):
    normalized = argument
    for root_path, label in ((build.resolve(), '<BUILD_ROOT>'), (source.resolve(), '<SOURCE_ROOT>')):
        normalized = normalized.replace(str(root_path), label)
    if re.search(r'(^|[=,])/(?!/)[^,=\s]+', normalized):
        raise Refusal('compile command contains an absolute path in an option')
    return normalized


def _normalized_compile_options(row, source, build, source_file):
    argv = _compile_argv(row)
    if len(argv) < 2:
        raise Refusal('compile command is incomplete')
    result = ['<COMPILER>']
    paired_path_flags = {'-I', '-F', '-isystem', '-iquote', '-isysroot', '-include', '-idirafter', '-iframework'}
    path_placeholders = {'-o': '<OUTPUT>', '/Fo': '<OUTPUT>', '-MF': '<DEPENDENCY_FILE>',
                         '-dependency-file': '<DEPENDENCY_FILE>', '-MT': '<DEPENDENCY_TARGET>',
                         '-MQ': '<DEPENDENCY_TARGET>'}
    index = 1
    while index < len(argv):
        arg = argv[index]
        if arg in path_placeholders:
            if index + 1 >= len(argv):
                raise Refusal('compile command has an incomplete output/dependency option')
            result.extend((arg, path_placeholders[arg]))
            index += 2
            continue
        if arg in paired_path_flags:
            if index + 1 >= len(argv):
                raise Refusal('compile command has an incomplete include option')
            result.extend((arg, _normal_path(argv[index + 1], source, build)))
            index += 2
            continue
        candidates = [Path(arg)] if Path(arg).is_absolute() else [
            Path(row['directory']) / arg, source / arg]
        if any(candidate.resolve() == source_file.resolve() for candidate in candidates):
            result.append('<INPUT>')
            index += 1
            continue
        normalized = arg
        for marker in ('-isysroot', '-isystem', '-iquote', '-idirafter', '-iframework', '-include', '-I', '-F'):
            if arg.startswith(marker) and len(arg) > len(marker):
                normalized = marker + _normal_path(arg[len(marker):], source, build)
                break
        if normalized == arg and arg.startswith('--sysroot='):
            normalized = '--sysroot=' + _normal_path(arg.split('=', 1)[1], source, build)
        if os.path.isabs(normalized):
            normalized = _normal_path(normalized, source, build)
        normalized = _normalize_embedded_paths(normalized, source, build)
        result.append(normalized)
        index += 1
    return result


def _target_compile_options(source, build, target, expected_sources):
    database = json.loads((build / 'compile_commands.json').read_text(),
                          object_pairs_hook=helpers['_pairs'], parse_constant=helpers['_bad_constant'])
    if not isinstance(database, list):
        raise Refusal('compile database is malformed')
    by_source = {}
    for row in database:
        if not isinstance(row, dict) or not isinstance(row.get('directory'), str) or not isinstance(row.get('file'), str):
            raise Refusal('compile database row is malformed')
        argv = _compile_argv(row)
        output = _output_from_argv(argv, row)
        if target + '.dir/' not in output.replace('\\', '/'):
            continue
        file_path = Path(row['file'])
        if not file_path.is_absolute():
            file_path = Path(row['directory']) / file_path
        try:
            relative = file_path.resolve().relative_to(source.resolve()).as_posix()
        except ValueError:
            raise Refusal('a selected compile row is outside its declared source root')
        if relative in by_source:
            raise Refusal(target + ' compile database has a duplicate source row')
        by_source[relative] = _normalized_compile_options(row, source, build, file_path)
    if set(by_source) != set(expected_sources):
        raise Refusal(target + ' compile-command source coverage differs from the target inventory')
    options = {path: by_source[path] for path in sorted(by_source)}
    if len({tuple(argv) for argv in options.values()}) != 1:
        raise Refusal(target + ' effective compile options differ within the target')
    return options


def _header_revision(source):
    header = (source / 'include/dreamblast/dreamblast.h').read_text()
    match = re.search(r'^#define\s+DB_API_REVISION\s+UINT32_C\((\d+)\)', header, re.MULTILINE)
    if not match:
        raise Refusal('cannot read the arm API revision from its public header')
    return int(match.group(1))


def qualified_arm(build, expected_revision, expected_commit=None):
    cache = _cmake_cache(build)
    config = cache.get('CMAKE_BUILD_TYPE', '')
    if config != 'Release' or cache.get('DREAMBLAST_SANITIZERS') != 'OFF':
        raise Refusal('both comparison arms must be Release with sanitizers OFF')
    source = Path(cache.get('CMAKE_HOME_DIRECTORY', '')).resolve()
    if not source.is_dir():
        raise Refusal('the configured source root is unavailable')
    revision = _header_revision(source)
    if revision != expected_revision:
        raise Refusal('selected arm API revision does not match its declared revision')
    if expected_revision == 5 and expected_commit != BASELINE_COMMIT:
        raise Refusal('revision 5 must use the pinned Phase 15 baseline commit')
    commit = subprocess.run(['git', '-C', str(source), 'rev-parse', 'HEAD'], cwd=root,
                            capture_output=True, text=True, timeout=30)
    if commit.returncode != 0:
        raise Refusal('cannot establish the configured source Git commit')
    git_commit = commit.stdout.strip()
    if expected_commit is not None and expected_commit != git_commit:
        raise Refusal('configured source checkout is not at its declared Git commit')
    source_changes = subprocess.run(
        ['git', '-C', str(source), 'status', '--porcelain', '--untracked-files=normal', '--',
         'CMakeLists.txt', 'cmake', 'include', 'src', 'tests/test_interactive_devices.c',
         'tools/throughput.c', 'tools/throughput.py', 'tools/encode_interactive_fixture.py'],
        cwd=root, capture_output=True, text=True, timeout=30)
    if source_changes.returncode != 0 or source_changes.stdout:
        raise Refusal('the measured source inputs have uncommitted changes')
    metadata = json.loads((build / 'targets-Release.json').read_text(),
                          object_pairs_hook=helpers['_pairs'], parse_constant=helpers['_bad_constant'])
    if metadata.get('sanitizers') != 'OFF':
        raise Refusal('sanitizers must be OFF for a throughput record')
    binary = Path(metadata.get('throughput', ''))
    if not binary.is_file():
        raise Refusal('the throughput binary is missing; build the dreamblast-throughput target')
    identity = (build / 'identity-Release.txt').read_text().strip()
    if len(identity) != len('dreamblast-') + 64 or not identity.startswith('dreamblast-'):
        raise Refusal('the build identity is malformed')
    sources = _source_inventory(source)
    core_options = _target_compile_options(source, build, 'dreamblast_core', sources)
    throughput_options = _target_compile_options(source, build, 'dreamblast-throughput', ['tools/throughput.c'])
    compile_options = {**core_options, 'tools/throughput.c': throughput_options['tools/throughput.c']}
    compiler_path = Path(cache.get('CMAKE_C_COMPILER', '')).resolve()
    if not compiler_path.is_file():
        raise Refusal('configured compiler path is unavailable')
    if expected_revision == 5 and identity != BASELINE_BUILD_IDENTITY:
        raise Refusal('rebuilt revision 5 identity differs from the pinned Phase 15 baseline')
    return {'api_revision': revision, 'git_commit': git_commit, 'build_identity': identity,
            'binary_sha256': sha256_file(binary), 'compiler': metadata.get('compiler'),
            'compiler_version': metadata.get('compiler_version'), 'generator': cache.get('CMAKE_GENERATOR', ''),
            'configuration': config,
            'sanitizers': 'OFF', 'throughput_source_sha256': sha256_file(source / 'tools/throughput.c'),
            'core_sources': sources,
            'effective_compile_options': compile_options, 'binary': binary,
            'compiler_path': compiler_path,
            'source': source, 'system_name': cache.get('CMAKE_SYSTEM_NAME', ''),
            'system_processor': cache.get('CMAKE_SYSTEM_PROCESSOR', ''),
            'compiler_target': cache.get('CMAKE_C_COMPILER_TARGET', ''),
            'osx_architectures': cache.get('CMAKE_OSX_ARCHITECTURES', ''),
            'osx_sysroot': cache.get('CMAKE_OSX_SYSROOT', ''),
            'osx_deployment_target': cache.get('CMAKE_OSX_DEPLOYMENT_TARGET', '')}


def compare_build_options(baseline, final):
    if (baseline['compiler'] != final['compiler'] or
            baseline['compiler_version'] != final['compiler_version'] or
            baseline['compiler_path'] != final['compiler_path'] or
            baseline['generator'] != final['generator'] or
            baseline['system_name'] != final['system_name'] or
            baseline['system_processor'] != final['system_processor'] or
            baseline['compiler_target'] != final['compiler_target'] or
            baseline['osx_architectures'] != final['osx_architectures'] or
            baseline['osx_sysroot'] != final['osx_sysroot'] or
            baseline['osx_deployment_target'] != final['osx_deployment_target']):
        raise Refusal('both comparison arms must use the same compiler, generator and target platform')
    if baseline['throughput_source_sha256'] != final['throughput_source_sha256']:
        raise Refusal('throughput workload driver sources differ between arms')
    if baseline['effective_compile_options']['tools/throughput.c'] != final['effective_compile_options']['tools/throughput.c']:
        raise Refusal('throughput compiler options differ between arms')
    if baseline['effective_compile_options'][baseline['core_sources'][0]] != \
            final['effective_compile_options'][final['core_sources'][0]]:
        raise Refusal('Core compiler options differ between arms')


def encode_guest(directory):
    """The hand-written interactive guest, encoded into a temporary directory with the existing encoder."""
    target = Path(directory) / 'interactive.bin'
    # The encoder accepts only the repository-relative source name, so it runs from the repository root.
    result = subprocess.run([sys.executable, '-I', 'tools/encode_interactive_fixture.py', '--source', GUEST_SOURCE,
                             '--case', GUEST_CASE, '--output', str(target)],
                            cwd=root, capture_output=True, text=True, timeout=CHILD_TIMEOUT)
    if result.returncode != 0:
        raise Refusal('the interactive guest could not be encoded')
    data = target.read_bytes()
    if len(data) != GUEST_BYTES or hashlib.sha256(data).hexdigest() != GUEST_SHA256:
        raise Refusal('the encoded interactive guest is not the admitted 484-byte image')
    return target


def sample(binary, identity, workload, instructions, guest, api_revision=None, include_record=False,
           require_hash=False):
    command = [str(binary), '--workload', workload, '--instructions', str(instructions)]
    if workload == 'interactive-neutral':
        command += ['--guest', str(guest)]
    start = time.perf_counter_ns()
    result = subprocess.run(command, capture_output=True, text=True, timeout=CHILD_TIMEOUT)
    seconds = (time.perf_counter_ns() - start) / 1e9
    if result.returncode != 0 or result.stderr:
        raise Refusal('a ' + workload + ' sample process failed with exit ' + str(result.returncode))
    record = json.loads(result.stdout, object_pairs_hook=helpers['_pairs'], parse_constant=helpers['_bad_constant'])
    calls = (instructions + BUDGET_CHUNK - 1) // BUDGET_CHUNK
    if api_revision is None:
        api_revision = helpers['API_REVISION']
    schema = record.get('schema') if isinstance(record, dict) else None
    base_expected = {'workload': workload, 'build_identity': identity, 'api_revision': api_revision,
                     'instructions': instructions, 'calls': calls, 'retired': instructions}
    if require_hash:
        if schema != 2:
            raise Refusal('a ' + workload + ' sample did not report a final-state hash')
        expected = {'schema': 2, **base_expected}
        hash_value = record.get('final_state_hash')
        if (set(record) != set(expected) | {'final_state_hash'} or
                any(type(record[key]) is not type(value) or record[key] != value
                    for key, value in expected.items()) or
                not isinstance(hash_value, str) or re.fullmatch(r'[0-9a-f]{16}', hash_value) is None or
                hash_value == '0000000000000000'):
            raise Refusal('a ' + workload + ' sample reported a different identity or work than requested')
    elif schema == 2:
        expected = {'schema': 2, **base_expected}
        hash_value = record.get('final_state_hash')
        if (set(record) != set(expected) | {'final_state_hash'} or
                any(type(record[key]) is not type(value) or record[key] != value
                    for key, value in expected.items()) or
                not isinstance(hash_value, str) or re.fullmatch(r'[0-9a-f]{16}', hash_value) is None or
                hash_value == '0000000000000000'):
            raise Refusal('a ' + workload + ' sample reported a different identity or work than requested')
    else:
        expected = {'schema': 1, **base_expected}
        if (set(record) != set(expected) or
                any(type(record[key]) is not type(value) or record[key] != value
                    for key, value in expected.items())):
            raise Refusal('a ' + workload + ' sample reported a different identity or work than requested')
    if not math.isfinite(seconds) or seconds <= 0:
        raise Refusal('invalid sample duration')
    return {'seconds': seconds, **record} if include_record else seconds


def summarize(values, instructions):
    middle = statistics.median(values)
    return {'seconds': values, 'median': middle, 'min': min(values), 'max': max(values),
            'instructions_per_second': instructions / middle}


def git(*arguments):
    result = subprocess.run(['git', *arguments], cwd=root, capture_output=True, text=True, timeout=30)
    if result.returncode != 0:
        raise Refusal('git %s failed with status %d: %s' % (arguments[0] if arguments else '',
                                                              result.returncode, result.stderr.strip()[-200:]))
    return result.stdout.strip()


def write_atomic(output, text):
    """Write text to a temporary file beside the target and replace it, so no partial output is ever visible."""
    output = Path(output)
    output.parent.mkdir(parents=True, exist_ok=True)
    descriptor, temporary = tempfile.mkstemp(prefix='.' + output.name + '-', suffix='.tmp', dir=output.parent)
    try:
        with os.fdopen(descriptor, 'w') as stream:
            stream.write(text)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, output)
    finally:
        Path(temporary).unlink(missing_ok=True)


def run(build, other, config, instructions, samples, output):
    if config != 'Release':
        raise Refusal('only the Release configuration is recorded')
    if instructions < MIN_INSTRUCTIONS:
        raise Refusal('instructions per sample must be at least ' + str(MIN_INSTRUCTIONS))
    if samples < MIN_SAMPLES:
        raise Refusal('samples must be at least ' + str(MIN_SAMPLES))
    arm_a = arm(build, config)
    arm_b = arm_a if other == build else arm(other, config)
    if arm_a['compiler'] != arm_b['compiler'] or arm_a['compiler_version'] != arm_b['compiler_version']:
        raise Refusal('both arms must use the same compiler')
    load_before = list(os.getloadavg())
    times = {name: {'A': [], 'B': []} for name in WORKLOADS}
    with tempfile.TemporaryDirectory(prefix='dreamblast-throughput-') as scratch:
        guest = encode_guest(scratch)
        for index in range(samples):
            order = ('A', 'B') if index % 2 == 0 else ('B', 'A')
            for name in WORKLOADS:
                for label in order:
                    chosen = arm_a if label == 'A' else arm_b
                    times[name][label].append(sample(chosen['binary'], chosen['identity'], name, instructions, guest))
    load_after = list(os.getloadavg())
    for chosen in (arm_a, arm_b):
        if sha256_file(chosen['binary']) != chosen['before']:
            raise Refusal('a throughput binary changed during the run')
    workloads = {}
    for name in WORKLOADS:
        ratios = [b / a for a, b in zip(times[name]['A'], times[name]['B'])]
        workloads[name] = {'A': {'identity': arm_a['identity'], **summarize(times[name]['A'], instructions)},
                           'B': {'identity': arm_b['identity'], **summarize(times[name]['B'], instructions)},
                           'pair_ratios_b_over_a': {'ratios': ratios, 'median': statistics.median(ratios),
                                                    'min': min(ratios), 'max': max(ratios)}}
    status = git('status', '--porcelain', '--untracked-files=normal', '--', *CLEAN_SCOPE)
    report = {'schema': 1, 'configuration': config, 'compiler': arm_a['compiler'], 'compiler_version': arm_a['compiler_version'],
              'platform': platform.platform(), 'architecture': platform.machine(), 'load_before': load_before,
              'load_after': load_after, 'commit': git('rev-parse', 'HEAD'), 'clean': status == '',
              'clean_scope': list(CLEAN_SCOPE), 'same_binary_arms': arm_a is arm_b, 'instructions': instructions,
              'samples': samples, 'workloads': workloads}
    write_atomic(output, json.dumps(report, indent=2) + '\n')
    print('PASS: throughput record written; %d samples of %d instructions for %d workloads' % (samples, instructions, len(WORKLOADS)))


def _load_average():
    try:
        values = list(os.getloadavg())
    except (AttributeError, OSError) as error:
        raise Refusal('host load averages are unavailable') from error
    if len(values) != 3 or any(not math.isfinite(value) or value < 0 for value in values):
        raise Refusal('host load averages are malformed')
    return values


def _translation_mode():
    if sys.platform != 'darwin':
        return 'native'
    try:
        result = subprocess.run(['sysctl', '-in', 'sysctl.proc_translated'], capture_output=True,
                                text=True, timeout=5)
    except (OSError, subprocess.TimeoutExpired):
        return 'unknown'
    return 'rosetta' if result.returncode == 0 and result.stdout.strip() == '1' else 'native'


def _public_arm(arm_data):
    return {key: arm_data[key] for key in ('api_revision', 'git_commit', 'build_identity', 'binary_sha256',
                                           'compiler', 'compiler_version', 'generator', 'configuration', 'sanitizers',
                                           'throughput_source_sha256', 'core_sources', 'effective_compile_options')}


def run_comparison(baseline_build, final_build, baseline_revision, final_revision,
                   pairs, instructions, output, trial=False):
    # Historical milestone comparison: it pairs the two recorded runs (baseline revision 5, final revision 6) and
    # deliberately does not follow the header. Fresh samples take their revision from the header helper.
    if baseline_revision != 5 or final_revision != 6:
        raise Refusal('the closing comparison requires baseline revision 5 and final revision 6')
    if trial:
        if pairs != 1 or not 1 <= instructions <= 5000000:
            raise Refusal('a trial is bounded to one pair and at most 5,000,000 instructions')
    elif pairs < QUALIFYING_PAIRS or instructions < MIN_INSTRUCTIONS:
        raise Refusal('qualification requires at least 10 pairs and 500,000,000 instructions per sample')
    baseline = qualified_arm(baseline_build, baseline_revision, BASELINE_COMMIT)
    final = qualified_arm(final_build, final_revision)
    compare_build_options(baseline, final)
    _validate_arm_pair({'baseline': _public_arm(baseline), 'final': _public_arm(final)})
    load_before = _load_average()
    observations = {name: [] for name in WORKLOADS}
    arms = {'baseline': baseline, 'final': final}
    started = time.perf_counter()
    with tempfile.TemporaryDirectory(prefix='dreamblast-throughput-ab-') as scratch:
        guest = encode_guest(scratch)
        for index in range(pairs):
            order = ('baseline', 'final') if index % 2 == 0 else ('final', 'baseline')
            for name in WORKLOADS:
                samples_by_arm = {}
                for label in order:
                    chosen = arms[label]
                    samples_by_arm[label] = sample(chosen['binary'], chosen['build_identity'], name,
                                                   instructions, guest, chosen['api_revision'], include_record=True)
                observations[name].append({'index': index, 'order': list(order), 'samples': samples_by_arm})
    elapsed = time.perf_counter() - started
    load_after = _load_average()
    for chosen in (baseline, final):
        if sha256_file(chosen['binary']) != chosen['binary_sha256']:
            raise Refusal('a throughput binary changed during the comparison')
    workloads = {}
    for name in WORKLOADS:
        pairs_for_workload = []
        for pair in observations[name]:
            pair_samples = {}
            for label in ('baseline', 'final'):
                raw = pair['samples'][label]
                pair_samples[label] = {'workload': raw['workload']}
                pair_samples[label].update({key: raw[key] for key in ('seconds', 'instructions', 'calls', 'retired')})
                pair_samples[label].update({key: raw[key] for key in ('api_revision', 'build_identity')})
                pair_samples[label]['binary_sha256'] = arms[label]['binary_sha256']
            pairs_for_workload.append({'index': pair['index'], 'order': pair['order'], 'samples': pair_samples})
        workloads[name] = {'input': WORKLOAD_INPUTS[name], 'instructions_per_sample': instructions,
                           'pair_count': len(pairs_for_workload), 'pairs': pairs_for_workload,
                           'summary': _summary_from_pairs(pairs_for_workload, instructions)}
    record = {'schema': 2, 'status': 'trial' if trial else 'qualified', 'mode': 'ab',
              'configuration': 'Release', 'minimum_pairs': QUALIFYING_PAIRS,
              'minimum_instructions_per_sample': MIN_INSTRUCTIONS, 'measurement_band_percent': 5,
              'measurement_interpretation': MEASUREMENT_INTERPRETATION,
              'platform': {'name': platform.system() + ' ' + platform.release(),
                           'architecture': platform.machine(), 'translation': _translation_mode()},
              'loads': {'before': load_before, 'after': load_after},
              'arms': {'baseline': _public_arm(baseline), 'final': _public_arm(final)},
              'workloads': workloads}
    if not trial:
        validate_comparison_record(record)
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = output.with_suffix(output.suffix + '.tmp')
    temporary.write_text(json.dumps(record, indent=2, allow_nan=False) + '\n')
    temporary.replace(output)
    print('PASS: %s throughput trial written; %d paired samples of %d instructions for %d workloads in %.3f seconds' %
          ('bounded' if trial else 'qualified', pairs, instructions, len(WORKLOADS), elapsed))


def run_record(build, config, instructions, samples, output):
    """Write a schema-3 single-arm record at the current header revision; time is reported, never gated."""
    if config != 'Release':
        raise Refusal('only the Release configuration is recorded')
    if instructions < MIN_INSTRUCTIONS:
        raise Refusal('instructions per sample must be at least ' + str(MIN_INSTRUCTIONS))
    if samples < SINGLE_ARM_MINIMUM_SAMPLES:
        raise Refusal('samples must be at least ' + str(SINGLE_ARM_MINIMUM_SAMPLES))
    arm_data = qualified_arm(build, helpers['API_REVISION'])
    load_before = _load_average()
    with tempfile.TemporaryDirectory(prefix='dreamblast-throughput-single-') as scratch:
        guest = encode_guest(scratch)
        workloads = {}
        for name in WORKLOADS:
            raw_samples = []
            for index in range(samples):
                raw = sample(arm_data['binary'], arm_data['build_identity'], name, instructions, guest,
                             arm_data['api_revision'], include_record=True, require_hash=True)
                seconds = raw['seconds']
                guest_seconds = raw['retired'] / GUEST_CLOCK_HZ
                raw_samples.append({
                    'index': index,
                    'workload': name,
                    'seconds': seconds,
                    'instructions': raw['instructions'],
                    'calls': raw['calls'],
                    'retired': raw['retired'],
                    'api_revision': raw['api_revision'],
                    'build_identity': raw['build_identity'],
                    'binary_sha256': arm_data['binary_sha256'],
                    'real_time_factor': guest_seconds / seconds,
                    'cpu_seconds_per_guest_second': seconds / guest_seconds,
                    'final_state_hash': raw['final_state_hash'],
                })
            workloads[name] = {'input': WORKLOAD_INPUTS[name], 'instructions_per_sample': instructions,
                               'sample_count': samples, 'samples': raw_samples,
                               'summary': _record_summary(raw_samples, instructions, GUEST_CLOCK_HZ)}
    load_after = _load_average()
    if sha256_file(arm_data['binary']) != arm_data['binary_sha256']:
        raise Refusal('the throughput binary changed during the run')
    record = {'schema': 3, 'status': 'qualified', 'mode': 'single-arm', 'configuration': 'Release',
              'guest_clock_hz': GUEST_CLOCK_HZ,
              'minimum_instructions_per_sample': MIN_INSTRUCTIONS,
              'minimum_samples': SINGLE_ARM_MINIMUM_SAMPLES, 'measurement_band_percent': 5,
              'measurement_interpretation': MEASUREMENT_INTERPRETATION, 'timing_scope': TIMING_SCOPE,
              'platform': {'name': platform.system() + ' ' + platform.release(),
                           'architecture': platform.machine(), 'translation': _translation_mode()},
              'loads': {'before': load_before, 'after': load_after},
              'arm': _public_arm(arm_data), 'workloads': workloads}
    validate_single_arm_record(record)
    write_atomic(output, json.dumps(record, indent=2, allow_nan=False) + '\n')
    print('PASS: throughput single-arm record workloads=%d samples_per_workload=%s; '
          'no performance pass threshold' %
          (len(WORKLOADS), json.dumps({name: samples for name in WORKLOADS}, sort_keys=True)))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', type=Path, default=root / 'build')
    parser.add_argument('--other-build-dir', type=Path)
    parser.add_argument('--config', default='Release')
    parser.add_argument('--instructions', type=int)
    parser.add_argument('--samples', type=int,
                        help='A/A sample count, or A/B paired sample count when revisions are supplied')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--validate-record', type=Path)
    parser.add_argument('--record', action='store_true',
                        help='write a schema-3 single-arm record at the current header revision')
    parser.add_argument('--baseline-revision', type=int)
    parser.add_argument('--final-revision', type=int)
    parser.add_argument('--trial', action='store_true', help='write a bounded, non-qualifying one-pair A/B smoke record')
    args = parser.parse_args()
    try:
        if args.validate_record is not None:
            validate_record_command(args.validate_record)
            raise SystemExit(0)
        first = args.build_dir.resolve()
        if args.record:
            if args.baseline_revision is not None or args.final_revision is not None or args.trial:
                raise Refusal('--record cannot be combined with --baseline-revision, --final-revision or --trial')
            if args.output is None:
                raise Refusal('--record requires --output')
            instructions = MIN_INSTRUCTIONS if args.instructions is None else args.instructions
            samples = SINGLE_ARM_MINIMUM_SAMPLES if args.samples is None else args.samples
            run_record(first, args.config, instructions, samples, args.output.resolve())
        elif args.baseline_revision is not None or args.final_revision is not None:
            if args.baseline_revision is None or args.final_revision is None or args.other_build_dir is None:
                raise Refusal('A/B mode requires both revision arguments and --other-build-dir')
            pairs = 1 if args.trial and args.samples is None else (
                QUALIFYING_PAIRS if args.samples is None else args.samples)
            instructions = (1000000 if args.trial else MIN_INSTRUCTIONS) if args.instructions is None else args.instructions
            output = args.output.resolve() if args.output is not None else (root / 'build/throughput.json')
            run_comparison(first, args.other_build_dir.resolve(), args.baseline_revision, args.final_revision,
                           pairs, instructions, output, args.trial)
        else:
            if args.trial:
                raise Refusal('--trial is available only in explicit revision-checked A/B mode')
            instructions = MIN_INSTRUCTIONS if args.instructions is None else args.instructions
            samples = MIN_SAMPLES if args.samples is None else args.samples
            output = args.output.resolve() if args.output is not None else (root / 'build/throughput.json')
            run(first, first if args.other_build_dir is None else args.other_build_dir.resolve(), args.config,
                instructions, samples, output)
    except (OSError, ValueError, KeyError, TypeError, RecursionError, subprocess.TimeoutExpired) as error:
        print('Throughput refused: ' + str(error), file=sys.stderr)
        raise SystemExit(1)
