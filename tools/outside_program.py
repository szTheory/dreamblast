#!/usr/bin/env python3
"""Fetch, assemble and admit one public-domain serial example that this project did not write.

Only the fetch action touches the network. Downloaded bytes are data: they are read under a byte cap, checked
against a pinned size and SHA-256, and only then receive their final name. Neither the downloaded source nor
anything assembled from it is ever executed; the assembler runs under the owned process group, output cap and
deadline of the guest-build helper. Nothing downloaded or assembled is committed: the record holds only the
URL, size, hashes, a short quotation of the author's statement, the tool identity and the recipe."""
import argparse
import html
import json
import importlib.util
import os
from pathlib import Path
import re
import stat
import sys
import tempfile
import urllib.parse
import urllib.request

ROOT = Path(__file__).resolve().parent.parent


def load(name, relative):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


common = load('compiled_artifact', 'tools/compiled_artifact.py')
vectors = load('vectors', 'tools/vectors.py')
Refusal = common.Refusal

SOURCE_URL = 'https://mc.pp.se/dc/files/serial.s'
PAGE_URL = 'https://mc.pp.se/dc/sw.html'
HTTPS_HOSTS = ('mc.pp.se',)
SOURCE_CAP = 16384
PAGE_CAP = 262144
TEXT_CAP = 65536
TIMEOUT = 20
TOOL_TIMEOUT = 60
USER_AGENT = 'outside-program-fetch/1'
DEFAULT_DEST = 'build-outside-program'
DEFAULT_TOOLCHAIN = 'build-phase9'
DEFAULT_MANIFEST = 'tests/fixtures/sh4/outside_program.json'
DEFAULT_LITERALS = 'tests/fixtures/sh4/outside_program_literals.json'
BINUTILS_VERSION = '2.47'
PHRASES = ('is in the Public Domain', 'no copyright claim', 'no license that restricts its usage')
LEGAL_EFFECT = 'unknown in every jurisdiction'
PROGRAM_PROFILE = 'dreamcast-direct-load-program'
SCENE_PROFILE = 'dreamcast-direct-load-scene'
LOAD_ADDRESS = '0x8c010000'
RUN_DEADLINE = 30
SPLIT_POINT = 200
STOP_BUDGET, STOP_RETURN = 0, 8
REGISTER_ROWS = (('R0', 0), ('R1', 1), ('R2', 2), ('R4', 4), ('R14', 14), ('R15', 15))
LITERAL_KINDS = {
    'm-greeting-bytes': 'M', 'm-greeting-length': 'M', 'm-bit-rate-register': 'M',
    'm-source-size': 'M', 'm-text-size': 'M', 'm-text-sha256': 'M',
    's-exit-retired': 'S', 's-store-indices': 'S', 's-visible-formula': 'S', 's-final-registers': 'S',
}
FINAL_REGISTER_NAMES = ('R0', 'R1', 'R2', 'R4', 'R14', 'R15', 'T', 'PC', 'PR')
RECIPE = {'as_flags': ['-little'], 'ld_flags': ['-EL', '-Ttext', '0x8c010000'],
          'objcopy_flags': ['-O', 'binary', '-j', '.text']}
TOOL_NAMES = ('as', 'ld', 'objcopy')
HEX64 = re.compile(r'[0-9a-f]{64}\Z')
SOURCE_NAME = re.compile(r'[a-z0-9_]+\.s\Z')
SAFE_NAME = re.compile(r'[A-Za-z0-9_-]+\Z')
REASONS = ('missing_file', 'truncated_file', 'altered_file', 'oversize_source', 'unverified_download',
           'interrupted_fetch', 'foreign_host', 'wrong_tool_version', 'doctored_record', 'unsafe_directory',
           'bad_literals', 'source_pin_missing', 'rights_quote_missing')


def refuse(reason, detail):
    return Refusal('%s: %s' % (reason, detail))


def sha256_hex(data):
    return vectors.sha256_hex(data)


def absolute(path):
    path = Path(path)
    return path if path.is_absolute() else ROOT / path


# ---- the record --------------------------------------------------------------------------------------
def read_json(path, reason):
    """Strict JSON under the shared size cap; a missing file is reported as such, anything else as reason."""
    try:
        return common.strict(path)
    except Refusal as error:
        if str(error).startswith('missing_artifact'):
            raise refuse('missing_file', Path(path).name) from error
        raise refuse(reason, str(error)) from error


def keys_exact(value, keys, where):
    if not isinstance(value, dict) or set(value) != set(keys):
        raise refuse('doctored_record', 'key inventory of ' + where)


def is_digest(value):
    return isinstance(value, str) and HEX64.match(value) is not None


def check_pin(source):
    """The full source hash has to be committed in the record: there is no first-use trust for the source."""
    pin = source.get('sha256')
    if not is_digest(pin):
        raise refuse('source_pin_missing', 'the record holds no 64-hex source hash')
    prefix, suffix = source.get('sha256_prefix'), source.get('sha256_suffix')
    if not isinstance(prefix, str) or not isinstance(suffix, str) or pin[:8] != prefix or pin[-4:] != suffix:
        raise refuse('source_pin_missing', 'the source hash disagrees with its prefix and suffix')


def validate_record(record, allow_unpinned_tools=False):
    keys_exact(record, ('schema', 'id', 'source', 'page', 'rights', 'toolchain', 'recipe', 'text'), 'record')
    source = record['source']
    keys_exact(source, ('name', 'url', 'size', 'sha256_prefix', 'sha256_suffix', 'sha256'), 'source')
    check_pin(source)
    if type(record['schema']) is not int or record['schema'] != 1 or not isinstance(record['id'], str) \
            or not record['id'].strip():
        raise refuse('doctored_record', 'schema or id')
    if not isinstance(source['name'], str) or SOURCE_NAME.match(source['name']) is None:
        raise refuse('doctored_record', 'source name')
    if not isinstance(source['url'], str) or not source['url'].startswith('https://'):
        raise refuse('doctored_record', 'source url')
    if type(source['size']) is not int or not 0 < source['size'] <= SOURCE_CAP:
        raise refuse('doctored_record', 'source size')
    page = record['page']
    keys_exact(page, ('url', 'observed_sha256', 'observed_date', 'required_phrases'), 'page')
    if not isinstance(page['url'], str) or not page['url'].startswith('https://') or not is_digest(
            page['observed_sha256']) or not isinstance(page['observed_date'], str):
        raise refuse('doctored_record', 'page')
    rights = record['rights']
    keys_exact(rights, ('basis', 'observed_date', 'owner_approval_date', 'legal_effect', 'committed_content'),
               'rights')
    if not all(isinstance(rights[key], str) for key in rights):
        raise refuse('doctored_record', 'rights')
    if not rights['basis'].strip() or page['required_phrases'] != list(PHRASES):
        raise refuse('rights_quote_missing', 'the rights basis or the quoted phrases are absent')
    if rights['legal_effect'] != LEGAL_EFFECT or not rights['observed_date'] or not rights['owner_approval_date']:
        raise refuse('doctored_record', 'rights statement')
    toolchain = record['toolchain']
    keys_exact(toolchain, ('target', 'binutils_version', 'tools'), 'toolchain')
    if toolchain['target'] != 'sh-elf' or toolchain['binutils_version'] != BINUTILS_VERSION:
        raise refuse('doctored_record', 'toolchain identity')
    keys_exact(toolchain['tools'], TOOL_NAMES, 'tools')
    for name in TOOL_NAMES:
        keys_exact(toolchain['tools'][name], ('sha256',), 'tool ' + name)
        digest = toolchain['tools'][name]['sha256']
        if digest is None and not allow_unpinned_tools:
            raise refuse('tool_hash_missing', name + ' has no recorded tool hash')
        if digest is not None and not is_digest(digest):
            raise refuse('doctored_record', 'tool hash')
    if record['recipe'] != RECIPE:
        raise refuse('doctored_record', 'recipe')
    keys_exact(record['text'], ('size', 'sha256'), 'text')
    if type(record['text']['size']) is not int or not 0 < record['text']['size'] <= TEXT_CAP or not is_digest(
            record['text']['sha256']):
        raise refuse('doctored_record', 'text')
    return record


def load_record(path, allow_unpinned_tools=False):
    return validate_record(read_json(absolute(path), 'doctored_record'), allow_unpinned_tools)


# ---- files -------------------------------------------------------------------------------------------
def safe_dest(value):
    dest = absolute(value)
    if dest.is_symlink() or (dest.exists() and not dest.is_dir()):
        raise refuse('unsafe_directory', 'the destination is a link or not a directory')
    return dest


def read_pinned(path, size, digest, label, max_size):
    """Re-reads one file without following links; missing, truncated and altered files are told apart."""
    if type(size) is not int or not 0 < size <= max_size:
        raise refuse('altered_file', label + ' exceeds its allowed size')
    try:
        descriptor = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    except OSError as error:
        raise refuse('missing_file', label) from error
    with os.fdopen(descriptor, 'rb') as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise refuse('altered_file', label + ' is not a regular file')
        data = stream.read(max_size + 1)
    if len(data) < size:
        raise refuse('truncated_file', label)
    if len(data) != size or sha256_hex(data) != digest:
        raise refuse('altered_file', label)
    return data


def check_source(dest, record):
    source = record['source']
    return read_pinned(dest / source['name'], source['size'], source['sha256'], source['name'], SOURCE_CAP)


# ---- network (fetch only) ----------------------------------------------------------------------------
def check_host(url):
    parts = urllib.parse.urlsplit(url)
    if parts.scheme != 'https' or parts.netloc.lower() not in HTTPS_HOSTS:
        raise refuse('foreign_host', 'the address leaves the pinned HTTPS host')


class HttpsOnlyRedirects(urllib.request.HTTPRedirectHandler):
    """Refuses a redirect to a non-HTTPS address or to a host outside the pinned host, before it is followed."""

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        check_host(newurl)
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def fetch_bytes(url, cap, opener=None):
    check_host(url)
    request = urllib.request.Request(url, headers={'User-Agent': USER_AGENT})
    opener = opener if opener is not None else urllib.request.build_opener(HttpsOnlyRedirects)
    try:
        with opener.open(request, timeout=TIMEOUT) as response:
            check_host(response.geturl())
            data = response.read(cap + 1)
    except Refusal:
        raise
    except Exception as error:
        raise refuse('interrupted_fetch', type(error).__name__) from error
    if len(data) > cap:
        raise refuse('oversize_source', 'the response is over its byte cap')
    return data


def install(data, destination, entry):
    """Hash before rename: a unique part file beside the destination, checked, then renamed."""
    try:
        vectors.install_verified(data, destination, entry)
    except vectors.VectorRefusal as error:
        raise refuse('unverified_download', str(error)) from error


def page_check(data):
    text = re.sub(r'<[^>]*>', ' ', data.decode('utf-8', errors='replace'))
    text = ' '.join(html.unescape(text).split())
    missing = [phrase for phrase in PHRASES if phrase not in text]
    if missing:
        raise refuse('rights_quote_missing', 'the page lacks %d quoted phrase(s)' % len(missing))


def fetch(record, dest, with_page=False, opener=None):
    """Returns (source bytes, page observation or None). The pin is checked before any request is made."""
    check_pin(record['source'])
    source = record['source']
    dest = safe_dest(dest)
    dest.mkdir(parents=True, exist_ok=True)
    destination = dest / source['name']
    try:
        data = check_source(dest, record)
    except Refusal:
        data = None
    if data is None:
        data = fetch_bytes(source['url'], SOURCE_CAP, opener)
        install(data, destination, {'name': source['name'], 'size': source['size'], 'sha256': source['sha256']})
        data = check_source(dest, record)
    observation = None
    if with_page:
        page = fetch_bytes(record['page']['url'], PAGE_CAP, opener)
        page_check(page)
        observed = sha256_hex(page)
        observation = (observed, observed == record['page']['observed_sha256'])
    return data, observation


# ---- toolchain and assembly --------------------------------------------------------------------------
def check_toolchain(identity, record, allow_unpinned_tools=False):
    """Checks binutils 2.47 and recorded hashes; only enrollment may temporarily omit hashes."""
    pattern = r'\b' + re.escape(record['toolchain']['binutils_version']) + r'(?:\.|\s|$)'
    for name in TOOL_NAMES:
        item = identity.get(name) if isinstance(identity, dict) else None
        if not isinstance(item, dict) or not isinstance(item.get('version'), str) \
                or re.search(pattern, item['version']) is None:
            raise refuse('wrong_tool_version', name + ' is not binutils ' + record['toolchain']['binutils_version'])
        installed_hash = item.get('sha256')
        if not is_digest(installed_hash):
            raise refuse('wrong_tool_version', name + ' has no valid installed tool hash')
        pinned = record['toolchain']['tools'][name]['sha256']
        if pinned is None and not allow_unpinned_tools:
            raise refuse('tool_hash_missing', name + ' has no recorded tool hash')
        if pinned is not None and installed_hash != pinned:
            raise refuse('wrong_tool_version', name + ' differs from the pinned tool hash')


def assemble(root, source, outdir, record, allow_unpinned_tools=False):
    """Runs the pinned assembler, linker and objcopy on the source; returns (text bytes, tool identity)."""
    identity = common.tool_id(root, TOOL_TIMEOUT)
    check_toolchain(identity, record, allow_unpinned_tools)
    tools = common.tool_paths(root)
    recipe = record['recipe']
    objectfile, linked, image = outdir / 'serial.o', outdir / 'serial.elf', outdir / 'text.bin'
    common.checked([tools['as'], *recipe['as_flags'], '-o', objectfile, source], TOOL_TIMEOUT)
    common.checked([tools['ld'], *recipe['ld_flags'], '-o', linked, objectfile], TOOL_TIMEOUT)
    common.checked([tools['objcopy'], *recipe['objcopy_flags'], linked, image], TOOL_TIMEOUT)
    data = common.bounded(image, TEXT_CAP)
    if len(data) != record['text']['size'] or sha256_hex(data) != record['text']['sha256']:
        raise refuse('altered_file', 'text_mismatch')
    return data, identity


def work_directory(dest):
    work = dest / 'work'
    if work.is_symlink() or (work.exists() and not work.is_dir()):
        raise refuse('unsafe_directory', 'the work directory is a link or not a directory')
    return work


def build(record, dest, toolchain, record_tools=False, manifest=None):
    dest = safe_dest(dest)
    check_source(dest, record)
    root = common.workspace(toolchain)
    work = work_directory(dest)
    work.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.build-', dir=work) as temporary:
        data, identity = assemble(root, dest / record['source']['name'], Path(temporary), record, record_tools)
        os.replace(Path(temporary) / 'text.bin', work / 'text.bin')
    if record_tools:
        for name in TOOL_NAMES:
            record['toolchain']['tools'][name]['sha256'] = identity[name]['sha256']
        common.write(absolute(manifest), record)
    return data


# ---- admission ---------------------------------------------------------------------------------------
def git(*arguments):
    return common.execute(['git', '-C', ROOT, *arguments], 60)


def tracked_copies(record):
    """Counts tracked files that equal the source or the assembled text; admission refuses any."""
    result = git('ls-files', '-z')
    if result.returncode != 0:
        raise refuse('unsafe_directory', 'the tracked file list could not be read')
    wanted = {(record['source']['size'], record['source']['sha256']),
              (record['text']['size'], record['text']['sha256'])}
    wanted_sizes = {size for size, _ in wanted}
    count = 0
    for name in filter(None, result.stdout.split('\0')):
        path = ROOT / name
        try:
            info = path.lstat()
        except OSError:
            continue
        if stat.S_ISREG(info.st_mode) and info.st_size in wanted_sizes \
                and (info.st_size, sha256_hex(path.read_bytes())) in wanted:
            count += 1
    if count:
        raise refuse('altered_file', 'tracked_copy')
    return count


def admit(record, dest, toolchain=None):
    dest = safe_dest(dest)
    source = check_source(dest, record)
    text = read_pinned(work_directory(dest) / 'text.bin', record['text']['size'], record['text']['sha256'],
                       'text.bin', TEXT_CAP)
    rebuilt = 0
    if toolchain is not None:
        root = common.workspace(toolchain)
        with tempfile.TemporaryDirectory(prefix='.admit-') as temporary:
            data, _ = assemble(root, dest / record['source']['name'], Path(temporary), record)
        if data != text:
            raise refuse('altered_file', 'text_mismatch')
        rebuilt = 1
    try:
        relative = (dest / record['source']['name']).relative_to(ROOT)
    except ValueError as error:
        raise refuse('unsafe_directory', 'the destination is outside the repository') from error
    if git('check-ignore', '-q', '--', str(relative)).returncode != 0:
        raise refuse('unsafe_directory', 'the destination is not ignored by the repository')
    copies = tracked_copies(record)
    return len(source), len(text), rebuilt, copies


# ---- the literals file -------------------------------------------------------------------------------
def nonempty(value):
    return isinstance(value, str) and bool(value.strip())


def valid_citation(value):
    return nonempty(value) or (
        isinstance(value, list) and bool(value) and all(nonempty(item) for item in value))


def check_literals(value):
    """Counts (M, S) entries of a literals file; any violation is bad_literals."""
    def bad(detail):
        return refuse('bad_literals', detail)
    if not isinstance(value, dict) or set(value) != {'schema', 'fixture_id', 'reference', 'kinds', 'entries',
                                                     'red_run', 'independence_limit'}:
        raise bad('key inventory')
    if type(value['schema']) is not int or value['schema'] != 1 or not nonempty(value['fixture_id']):
        raise bad('schema or fixture id')
    reference = value['reference']
    if not isinstance(reference, dict) or set(reference) != {'document', 'title', 'revision', 'role'} \
            or not all(nonempty(reference[key]) for key in reference):
        raise bad('reference')
    kinds = value['kinds']
    if not isinstance(kinds, dict) or set(kinds) != {'M', 'S'} or not all(nonempty(text) for text in kinds.values()):
        raise bad('kinds')
    if not isinstance(value['entries'], list) or not value['entries']:
        raise bad('entries')
    seen, counts = set(), {'M': 0, 'S': 0}
    values = {}
    for entry in value['entries']:
        if not isinstance(entry, dict) or entry.get('kind') not in ('M', 'S'):
            raise bad('entry class')
        base = {'id', 'kind', 'statement', 'value', 'citation'}
        if set(entry) != (base | {'derivation', 'second_reader'} if entry['kind'] == 'S' else base):
            raise bad('entry keys')
        if not nonempty(entry['id']) or entry['id'] in seen or not nonempty(entry['statement']) \
                or entry['value'] is None or not valid_citation(entry['citation']):
            raise bad('entry fields')
        seen.add(entry['id'])
        values[entry['id']] = entry['value']
        if entry['kind'] == 'S' and (not nonempty(entry['derivation']) or entry['second_reader'] != 'agreed'):
            raise bad('second reader not agreed for ' + entry['id'])
        counts[entry['kind']] += 1
    if seen != set(LITERAL_KINDS) or any(
            entry['kind'] != LITERAL_KINDS[entry['id']] for entry in value['entries']):
        raise bad('expected entry inventory')
    greeting, length = values['m-greeting-bytes'], values['m-greeting-length']
    rate, source_size = values['m-bit-rate-register'], values['m-source-size']
    text_size, text_hash = values['m-text-size'], values['m-text-sha256']
    retired, stores, registers = values['s-exit-retired'], values['s-store-indices'], values['s-final-registers']
    if not isinstance(greeting, str) or re.fullmatch(r'(?:[0-9a-f]{2})+', greeting) is None:
        raise bad('greeting bytes')
    if type(length) is not int or not 0 < length <= 65536 or len(greeting) != 2 * length:
        raise bad('greeting length')
    if type(rate) is not int or not 0 <= rate <= 255:
        raise bad('bit rate register')
    if type(source_size) is not int or not 0 < source_size <= SOURCE_CAP:
        raise bad('source size')
    if type(text_size) is not int or not 0 < text_size <= 65536 or not is_digest(text_hash):
        raise bad('text image identity')
    if type(retired) is not int or not 0 < retired <= 0xffffffff:
        raise bad('retired count')
    if not isinstance(stores, list) or len(stores) != length or any(
            type(index) is not int or not 0 < index <= retired for index in stores) \
            or any(left >= right for left, right in zip(stores, stores[1:])):
        raise bad('store indices')
    if not isinstance(registers, dict) or set(registers) != set(FINAL_REGISTER_NAMES):
        raise bad('final register map')
    if any(not isinstance(registers[name], str) or
           re.fullmatch(r'0x[0-9a-fA-F]{8}', registers[name]) is None
           for name in FINAL_REGISTER_NAMES if name != 'T'):
        raise bad('final register value')
    if type(registers['T']) is not int or registers['T'] not in (0, 1):
        raise bad('final T register')
    formula = values['s-visible-formula']
    if not isinstance(formula, dict) or set(formula) != {'below_131', 'stores', 'from_299'}:
        raise bad('visible formula')
    if any(not isinstance(formula[name], dict) or set(formula[name]) != {'r_range', 'visible'}
           for name in ('below_131', 'stores', 'from_299')):
        raise bad('visible formula fields')
    if any(not isinstance(formula[name]['r_range'], str)
           for name in ('below_131', 'stores', 'from_299')):
        raise bad('visible formula ranges')
    if type(formula['below_131']['visible']) is not int or not isinstance(formula['stores']['visible'], str) \
            or type(formula['from_299']['visible']) is not int:
        raise bad('visible formula values')
    if len(stores) == 1:
        store_formula = '1'
    else:
        stride = stores[1] - stores[0]
        if any(right - left != stride for left, right in zip(stores, stores[1:])):
            raise bad('visible formula store spacing')
        store_formula = '1 + floor((r - %d) / %d)' % (stores[0], stride)
    first, last = stores[0], stores[-1]
    expected_formula = {
        'below_131': {'r_range': '0 <= r < %d' % first, 'visible': 0},
        'stores': {'r_range': '%d <= r < %d' % (first, last), 'visible': store_formula},
        'from_299': {'r_range': 'r >= %d' % last, 'visible': len(stores)},
    }
    if formula != expected_formula:
        raise bad('visible formula disagrees with store indices')
    red = value['red_run']
    if not isinstance(red, dict) or set(red) != {'recorded_against', 'command', 'stop', 'pc', 'retired'}:
        raise bad('red run')
    if not all(nonempty(red[key]) for key in ('recorded_against', 'command', 'stop')) \
            or not isinstance(red['pc'], str) or re.fullmatch(r'0x[0-9A-Fa-f]{8}', red['pc']) is None \
            or type(red['retired']) is not int or not 0 <= red['retired'] <= 0xffffffff:
        raise bad('red run values')
    if not nonempty(value['independence_limit']):
        raise bad('independence limit')
    return counts['M'], counts['S']


# ---- the program run ---------------------------------------------------------------------------------
def check_record_literals(literals, record):
    """Reject copied literal metadata that disagrees with its admission record."""
    entries = {entry['id']: entry['value'] for entry in literals['entries']}
    expected = {
        'm-source-size': record['source']['size'],
        'm-text-size': record['text']['size'],
        'm-text-sha256': record['text']['sha256'],
    }
    for identifier, value in expected.items():
        if entries[identifier] != value:
            raise refuse('bad_literals', identifier + ' disagrees with the record')


def expectations(literals):
    """Every expected value of a run, read from the committed literals file and nowhere else."""
    entries = {entry['id']: entry['value'] for entry in literals['entries']}
    try:
        registers = entries['s-final-registers']
        expect = {'hex': entries['m-greeting-bytes'], 'length': entries['m-greeting-length'],
                  'bit_rate': entries['m-bit-rate-register'], 'retired': entries['s-exit-retired'],
                  'stores': entries['s-store-indices'], 'text_size': entries['m-text-size'],
                  'pc': int(registers['PC'], 16), 't': registers['T'],
                  'registers': {name: int(registers[name], 16) for name, _ in REGISTER_ROWS}}
    except (KeyError, ValueError, TypeError) as error:
        raise refuse('bad_literals', 'an expected value is missing') from error
    return expect


def load_expectations(path, record):
    literals = read_json(absolute(path), 'bad_literals')
    check_literals(literals)
    check_record_literals(literals, record)
    return expectations(literals)


def judge(report, expect, stop, profile=PROGRAM_PROFILE):
    """Compares one runner report with the expectations; returns [(reason, observed)], empty when all agree.

    The first reason is the verdict's name. A return alone is never enough: the greeting, the retired count, the
    bit rate, the offsets and the final registers are each compared."""
    found = []

    def differ(reason, observed):
        found.append((reason, observed))
    if report.get('profile') != profile:
        differ('wrong_profile', report.get('profile'))
    if report.get('stop') != stop:
        differ('wrong_stop', report.get('stop'))
    if report.get('pc') != expect['pc']:
        differ('wrong_pc', report.get('pc'))
    if report.get('cumulative_retired') != expect['retired']:
        differ('wrong_retired', report.get('cumulative_retired'))
    text = report.get('serial_hex')
    if not isinstance(text, str) or text == 'unsupported':
        differ('missing_output', text)
    elif text == '':
        differ('return_alone', 'no bytes')
    elif text != expect['hex']:
        if text.startswith(expect['hex']):
            differ('extra_byte', text)
        elif expect['hex'].startswith(text):
            differ('short_output', text)
        else:
            differ('wrong_byte', text)
    if report.get('bit_rate') != expect['bit_rate']:
        differ('wrong_bit_rate', report.get('bit_rate'))
    if (report.get('serial_pending'), report.get('serial_start'), report.get('serial_end')) != (
            expect['length'], 0, expect['length']):
        differ('wrong_offsets', (report.get('serial_pending'), report.get('serial_start'), report.get('serial_end')))
    gpr = report.get('gpr')
    for name, index in REGISTER_ROWS:
        value = gpr[index] if isinstance(gpr, list) and len(gpr) == 16 else None
        if value != expect['registers'][name]:
            differ('wrong_final_register', '%s=%s' % (name, value))
    if report.get('t') != expect['t']:
        differ('wrong_final_register', 'T=%s' % report.get('t'))
    return found


class Program:
    """The verified image and the runner: each child run re-reads the image against its recorded size and hash."""

    def __init__(self, record, dest, runner):
        self.record, self.dest = record, absolute(dest)
        self.runner = absolute(runner) if runner is not None else None
        self.size = record['text']['size']

    def image(self):
        if self.runner is None or not self.runner.is_file():
            raise refuse('missing_file', 'the runner')
        check_source(self.dest, self.record)
        text = self.dest / 'work' / 'text.bin'
        return read_pinned(text, self.size, self.record['text']['sha256'], 'text.bin', TEXT_CAP)

    def child(self, profile, budget, extra=(), deadline=RUN_DEADLINE):
        image = self.image()
        handoff = (tempfile.TemporaryDirectory(prefix='dreamblast-image-') if os.name == 'nt'
                   else tempfile.TemporaryFile())
        with handoff as image_file:
            if os.name == 'nt':
                image_path = Path(image_file) / 'text.bin'
                image_path.write_bytes(image)
                pass_fds = ()
            else:
                image_file.write(image)
                image_file.flush()
                image_file.seek(0)
                descriptor = image_file.fileno()
                image_path = '/dev/fd/%d' % descriptor
                pass_fds = (descriptor,)
            argv = [self.runner, '--profile', profile, '--image', image_path,
                    '--size', self.size, '--load', LOAD_ADDRESS, '--entry', LOAD_ADDRESS,
                    '--budget', budget, *extra]
            try:
                result = common.execute(argv, deadline, pass_fds=pass_fds)
            except Refusal as error:
                raise refuse('harness_error', 'the runner child: ' + str(error)) from error
        return result

    def report(self, profile, budget, then=None):
        extra = ('--then', then) if then is not None else ()
        result = self.child(profile, budget, extra)
        lines = result.stdout.splitlines()
        try:
            report = json.loads(lines[0]) if len(lines) == 1 else None
        except ValueError:
            report = None
        if not isinstance(report, dict):
            raise refuse('harness_error', 'the runner printed no single JSON line')
        return report

    def mode(self, name, budget):
        result = self.child(PROGRAM_PROFILE, budget, ('--mode', name, '--split', SPLIT_POINT), 60)
        return result.returncode, result.stdout.strip()


def greeting_mismatches(program, expect):
    """The three runs of the greeting check; returns the mismatches as [(reason, observed)]."""
    found = []
    budget = expect['retired']
    first = program.report(PROGRAM_PROFILE, budget, 1)
    found += judge(first, expect, STOP_BUDGET)
    if (first.get('second_stop'), first.get('second_retired')) != (STOP_RETURN, 0):
        found.append(('wrong_second_call', (first.get('second_stop'), first.get('second_retired'))))
    if first.get('pending_branch') != 0:
        found.append(('wrong_pending_branch', first.get('pending_branch')))
    whole = program.report(PROGRAM_PROFILE, 1000)
    found += judge(whole, expect, STOP_RETURN)
    if whole.get('retired') != budget:
        found.append(('wrong_retired', whole.get('retired')))
    third = program.report(PROGRAM_PROFILE, budget - 1, 2)
    if (third.get('stop'), third.get('cumulative_retired')) != (STOP_BUDGET, budget - 1) or third.get(
            'pending_branch') == 0 or third.get('pc') == expect['pc']:
        found.append(('wrong_slot_stop', (third.get('stop'), third.get('cumulative_retired'), third.get('pc'))))
    if (third.get('second_stop'), third.get('second_retired')) != (STOP_RETURN, 1):
        found.append(('wrong_second_call', (third.get('second_stop'), third.get('second_retired'))))
    if third.get('serial_hex') != expect['hex']:
        found.append(('wrong_byte', third.get('serial_hex')))
    return found


def visible_after(expect, retired):
    """Bytes visible to the host after the given number of retired instructions, from the committed store indices."""
    return sum(1 for index in expect['stores'] if index <= retired)


def visible_mismatches(program, expect):
    found = []
    for retired in sorted({0, expect['stores'][0] - 1, *expect['stores'][:3], expect['stores'][-1] - 1,
                           expect['stores'][-1], expect['retired'] - 1, 200}):
        report = program.report(PROGRAM_PROFILE, retired)
        want = visible_after(expect, retired)
        if report.get('serial_pending') != want or report.get('serial_hex') != expect['hex'][:2 * want]:
            found.append(('wrong_visible', (retired, report.get('serial_pending'))))
    return found


def mode_mismatches(program, expect):
    """Runs the split, reset and two-instance modes; returns ([lines], [mismatches])."""
    lines, found = [], []
    splits = expect['retired'] + 1
    wanted = {'sweep': 'SWEEP splits=%d drains=0,1,15 identical' % splits, 'reset': 'RESET mid-output identical',
              'interleave': 'INTERLEAVE two-instances identical'}
    code, text = program.mode('sweep', 2)
    if code != 0 or text != 'SWEEP splits=3 drains=0,1,15 identical':
        found.append(('mode_sweep_small_budget', 'exit=%d %s' % (code, text)))
    for name in ('sweep', 'reset', 'interleave'):
        code, text = program.mode(name, expect['retired'])
        lines.append(text)
        if code != 0 or text != wanted[name]:
            found.append(('mode_' + name, 'exit=%d %s' % (code, text)))
    return lines, found


def controls(program, expect):
    """Eight wrong outputs, each doctored in memory from the real report and rejected for its own reason."""
    real = program.report(PROGRAM_PROFILE, 1000)
    if judge(real, expect, STOP_RETURN):
        raise refuse('harness_error', 'the real report does not pass before it is doctored')
    hexed = expect['hex']
    cases = []

    def doctor(label, **changes):
        copy = json.loads(json.dumps(real))
        for key, value in changes.items():
            if value is None:
                copy.pop(key, None)
            else:
                copy[key] = value
        cases.append((label, copy, PROGRAM_PROFILE))
    altered = hexed[:2] + '%02x' % (int(hexed[2:4], 16) ^ 1) + hexed[4:]
    doctor('wrong_byte', serial_hex=altered)
    doctor('missing_output', serial_hex=None)
    doctor('extra_byte', serial_hex=hexed + '21', serial_pending=expect['length'] + 1,
           serial_end=expect['length'] + 1)
    doctor('wrong_retired', cumulative_retired=expect['retired'] - 1, retired=expect['retired'] - 1)
    doctor('wrong_bit_rate', bit_rate=expect['bit_rate'] + 1)
    gpr = list(real['gpr'])
    gpr[0] = 0x21
    doctor('wrong_final_register', gpr=gpr)
    doctor('return_alone', serial_hex='', serial_pending=0, serial_start=0, serial_end=0)
    cases.append(('wrong_profile', program.report(SCENE_PROFILE, 1000), SCENE_PROFILE))
    lines, seen = [], set()
    for label, report, _ in cases:
        reasons = judge(report, expect, STOP_RETURN)
        if not reasons or reasons[0][0] != label or label in seen:
            raise refuse('control_failed', '%s was judged %s' % (label, reasons[0][0] if reasons else 'accepted'))
        seen.add(label)
        lines.append('CONTROL %s rejected' % label)
    return lines


def greeting_line(expect):
    return 'bytes=%d retired=%d bit_rate=%d' % (expect['length'], expect['retired'], expect['bit_rate'])


# ---- command line ------------------------------------------------------------------------------------
def action_fetch(arguments):
    record = load_record(arguments.manifest)
    data, observation = fetch(record, arguments.dest, arguments.with_page)
    if observation is not None:
        print('page sha256=%s %s the recorded page hash' % (observation[0], 'equals' if observation[1]
                                                            else 'DIFFERS from (phrases still present)'))
    print('PASS: outside_program_fetch source_bytes=%d sha256=%s' % (len(data), sha256_hex(data)))
    return 0


def action_build(arguments):
    record = load_record(arguments.manifest, allow_unpinned_tools=arguments.record_tools)
    data = build(record, arguments.dest, arguments.toolchain, arguments.record_tools, arguments.manifest)
    print('PASS: outside_program_build text_bytes=%d sha256=%s' % (len(data), sha256_hex(data)))
    return 0


def action_admit(arguments):
    record = load_record(arguments.manifest)
    source, text, rebuilt, copies = admit(record, arguments.dest, arguments.toolchain)
    print('PASS: outside_program_admission source_bytes=%d text_bytes=%d rebuilt=%d tracked_copies=%d' % (
        source, text, rebuilt, copies))
    return 0


def action_literals(arguments):
    if arguments.file is None:
        raise refuse('bad_literals', 'no literals file named')
    record = load_record(arguments.manifest)
    literals = read_json(absolute(arguments.file), 'bad_literals')
    m, s = check_literals(literals)
    check_record_literals(literals, record)
    print('PASS: outside_program_literals m=%d s=%d' % (m, s))
    return 0


def prepare(arguments):
    record = load_record(arguments.manifest)
    expect = load_expectations(arguments.literals, record)
    return Program(record, arguments.dest, arguments.runner), expect


def action_greeting(arguments):
    program, expect = prepare(arguments)
    found = greeting_mismatches(program, expect)
    for reason, observed in found:
        print('FAIL: mismatch:%s observed=%s' % (reason, observed))
    if found:
        return 1
    print('PASS: outside_program_greeting ' + greeting_line(expect))
    return 0


def action_run(arguments):
    program, expect = prepare(arguments)
    found = greeting_mismatches(program, expect) + visible_mismatches(program, expect)
    lines = []
    if not found:
        lines, more = mode_mismatches(program, expect)
        found += more
    for reason, observed in found:
        print('FAIL: mismatch:%s observed=%s' % (reason, observed))
    if found:
        return 1
    for line in controls(program, expect) + lines:
        print(line)
    print('PASS: outside_program_run %s stop=program-return' % greeting_line(expect))
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('fetch', 'build', 'admit', 'literals', 'greeting', 'run'))
    parser.add_argument('--manifest', default=DEFAULT_MANIFEST)
    parser.add_argument('--dest', default=DEFAULT_DEST)
    parser.add_argument('--toolchain', default=None)
    parser.add_argument('--with-page', action='store_true')
    parser.add_argument('--record-tools', action='store_true')
    parser.add_argument('--file', default=None)
    parser.add_argument('--runner', default=None)
    parser.add_argument('--literals', default=DEFAULT_LITERALS)
    arguments = parser.parse_args(argv)
    if arguments.action == 'build' and arguments.toolchain is None:
        arguments.toolchain = DEFAULT_TOOLCHAIN
    try:
        return {'fetch': action_fetch, 'build': action_build, 'admit': action_admit,
                'literals': action_literals, 'greeting': action_greeting, 'run': action_run}[arguments.action](arguments)
    except (Refusal, vectors.VectorRefusal, OSError) as error:
        print(str(error), file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
