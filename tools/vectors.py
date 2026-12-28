#!/usr/bin/env python3
"""Hash-pinned third-party vector lane: fetch, verify, census and judge.

Only the fetch action touches the network. Corpus files are never executed or extracted, are read under
a byte cap, and receive their final name only after a size and SHA-256 check."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile
import urllib.parse
import urllib.request

ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('compiled_artifact', ROOT / 'tools/compiled_artifact.py')
common = importlib.util.module_from_spec(spec)
spec.loader.exec_module(common)

REPOSITORY = 'SingleStepTests/sh4'
COMMIT = '48975cb1a9569abb5a0cba587013ea54edf79100'
COMBINED_SHA256 = '9f498d4f5dad693281c4b380c8ad8b23c4ccf87222f18e25488f9cda8c7fb253'
COMBINED_FILES = 233
# Digest of the 167 manifest entries in combined_digest form. The full 233-file digest above cannot be recomputed
# from the manifest alone, so this pin is what binds each listed per-file digest to the reviewed value.
ENTRIES_SHA256 = '327b2816f49bfa456dbdc2d743862079ee41862d2e8c645f5da8e5b4a5929b35'
HTTPS_HOSTS = ('api.github.com', 'raw.githubusercontent.com')
FILE_BYTES = 394000
INTEGER_FILES = 167
FLOAT_FILES = 49
REFUSED_FILES = 6
EXCLUDED_PR1 = 11
# Digests of the 49 judged and the 6 refused-form entries in combined_digest form, computed from the one bootstrap fetch.
FLOAT_ENTRIES_SHA256 = 'a1370129ff225975c17cfd9d2330dc21075dcb2b214f6d46f59f33ca7fccedf1'
REFUSED_ENTRIES_SHA256 = 'eda867c6cdffed296c3afc7715638611ef148ba1799eb69aba589bde9bfbbf0c'
READ_CAP = FILE_BYTES + 1
LISTING_CAP = 1024 * 1024
JSON_CAP = 262144
TIMEOUT = 20
USER_AGENT = 'vector-fetch/1'
RIGHTS_BASIS = ('Files are fetched by the user from the pinned public commit and verified by hash; no corpus '
                'data is stored in or redistributed by this repository, and the repository notice is not '
                'assumed to settle the rights of every file.')
DEFAULT_CORPUS = 'build-vectors/sh4'
DEFAULT_MANIFEST = 'tests/fixtures/sh4/vector_manifest.json'
DEFAULT_FLOAT_MANIFEST = 'tests/fixtures/sh4/vector_float_manifest.json'
DEFAULT_LEDGER = 'tests/fixtures/sh4/vector_ledger.json'
DEFAULT_FLOAT_LEDGER = 'tests/fixtures/sh4/vector_float_ledger.json'
DEFAULT_FLOAT_PREDICTIONS = 'tests/fixtures/sh4/vector_float_predictions.json'
DEFAULT_HARNESS = 'build/db-vector-judge'
SAFE_NAME = re.compile(r'[01a-z]{16}_sz[01]_pr[01]\.json\.bin\Z')
SAFE_DIRECTORY = re.compile(r'[A-Za-z0-9_-]+(/[A-Za-z0-9_-]+)*\Z')
DIGEST = re.compile(r'[0-9a-f]{64}\Z')
NAME_SUFFIX = '.json.bin'


class VectorRefusal(ValueError):
    pass


# ---- names and files ---------------------------------------------------------------------------
def name_ok(name):
    """ASCII, no separator, no NUL, no leading dot; never normalised."""
    return isinstance(name, str) and name.isascii() and SAFE_NAME.match(name) is not None


def sha256_hex(data):
    return hashlib.sha256(data).hexdigest()


def combined_digest(pairs):
    """SHA-256 over name-sorted lines: file digest, two spaces, bare file name, newline."""
    lines = ''.join('%s  %s\n' % (digest, name) for name, digest in sorted(pairs))
    return sha256_hex(lines.encode('ascii'))


def strict_json(path):
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise VectorRefusal('invalid_manifest: duplicate key')
            result[key] = value
        return result

    def constant(_):
        raise VectorRefusal('invalid_manifest: non-finite number')
    try:
        data = common.bounded(path, JSON_CAP)
    except common.Refusal as error:
        raise VectorRefusal('invalid_manifest: ' + str(error)) from error
    try:
        return json.loads(data.decode('utf-8'), object_pairs_hook=pairs, parse_constant=constant)
    except (UnicodeError, json.JSONDecodeError) as error:
        raise VectorRefusal('invalid_manifest: JSON') from error


def load_manifest(path):
    manifest = strict_json(path)
    keys = {'schema', 'repository', 'commit', 'directory', 'file_bytes', 'combined_sha256', 'combined_files',
            'rights_basis', 'files'}
    if not isinstance(manifest, dict) or set(manifest) != keys:
        raise VectorRefusal('invalid_manifest: key inventory')
    if (manifest['schema'] != 1 or manifest['repository'] != REPOSITORY or manifest['commit'] != COMMIT or
            manifest['file_bytes'] != FILE_BYTES or manifest['combined_files'] != COMBINED_FILES):
        raise VectorRefusal('invalid_manifest: pinned fields')
    if manifest['combined_sha256'] != COMBINED_SHA256:
        raise VectorRefusal('invalid_manifest: combined digest')
    if (not isinstance(manifest['directory'], str) or
            (manifest['directory'] and not SAFE_DIRECTORY.match(manifest['directory']))):
        raise VectorRefusal('invalid_manifest: directory')
    if not isinstance(manifest['rights_basis'], str) or not manifest['rights_basis'].strip():
        raise VectorRefusal('invalid_manifest: rights basis')
    files = manifest['files']
    if not isinstance(files, list) or len(files) != INTEGER_FILES:
        raise VectorRefusal('invalid_manifest: file count')
    names = []
    for entry in files:
        if not isinstance(entry, dict) or set(entry) != {'name', 'size', 'sha256'}:
            raise VectorRefusal('invalid_manifest: entry keys')
        if not name_ok(entry['name']):
            raise VectorRefusal('invalid_manifest: file name')
        if type(entry['size']) is not int or entry['size'] != FILE_BYTES:
            raise VectorRefusal('invalid_manifest: file size')
        if not isinstance(entry['sha256'], str) or not DIGEST.match(entry['sha256']):
            raise VectorRefusal('invalid_manifest: file digest')
        names.append(entry['name'])
    if names != sorted(names) or len(set(names)) != len(names):
        raise VectorRefusal('invalid_manifest: order')
    if combined_digest([(entry['name'], entry['sha256']) for entry in files]) != ENTRIES_SHA256:
        raise VectorRefusal('invalid_manifest: file digests differ from the pinned entry digest')
    return manifest


def check_entries(entries, count, digest):
    """Shared entry checks: shape, name, size, digest, order and the pinned entry digest."""
    if not isinstance(entries, list) or len(entries) != count:
        raise VectorRefusal('invalid_manifest: file count')
    names = []
    for entry in entries:
        if not isinstance(entry, dict) or set(entry) != {'name', 'size', 'sha256'}:
            raise VectorRefusal('invalid_manifest: entry keys')
        if not name_ok(entry['name']):
            raise VectorRefusal('invalid_manifest: file name')
        if type(entry['size']) is not int or entry['size'] != FILE_BYTES:
            raise VectorRefusal('invalid_manifest: file size')
        if not isinstance(entry['sha256'], str) or not DIGEST.match(entry['sha256']):
            raise VectorRefusal('invalid_manifest: file digest')
        names.append(entry['name'])
    if names != sorted(names) or len(set(names)) != len(names):
        raise VectorRefusal('invalid_manifest: order')
    if combined_digest([(entry['name'], entry['sha256']) for entry in entries]) != digest:
        raise VectorRefusal('invalid_manifest: file digests differ from the pinned entry digest')
    return names


def load_float_manifest(path):
    """The float manifest: 49 judged entries, 6 separately pinned refused-form entries and the excluded count."""
    manifest = strict_json(path)
    keys = {'schema', 'lane', 'repository', 'commit', 'directory', 'file_bytes', 'combined_sha256', 'combined_files',
            'rights_basis', 'excluded_pr1', 'files', 'refused_files'}
    if not isinstance(manifest, dict) or set(manifest) != keys:
        raise VectorRefusal('invalid_manifest: key inventory')
    if (manifest['schema'] != 1 or manifest['lane'] != 'float' or manifest['repository'] != REPOSITORY or
            manifest['commit'] != COMMIT or manifest['file_bytes'] != FILE_BYTES or
            manifest['combined_files'] != COMBINED_FILES or manifest['excluded_pr1'] != EXCLUDED_PR1):
        raise VectorRefusal('invalid_manifest: pinned fields')
    if manifest['combined_sha256'] != COMBINED_SHA256:
        raise VectorRefusal('invalid_manifest: combined digest')
    if (not isinstance(manifest['directory'], str) or
            (manifest['directory'] and not SAFE_DIRECTORY.match(manifest['directory']))):
        raise VectorRefusal('invalid_manifest: directory')
    if not isinstance(manifest['rights_basis'], str) or not manifest['rights_basis'].strip():
        raise VectorRefusal('invalid_manifest: rights basis')
    judged = check_entries(manifest['files'], FLOAT_FILES, FLOAT_ENTRIES_SHA256)
    refused = check_entries(manifest['refused_files'], REFUSED_FILES, REFUSED_ENTRIES_SHA256)
    if any(not float_file(name) for name in judged) or any(not refused_form(name) for name in refused):
        raise VectorRefusal('invalid_manifest: selection predicate')
    return manifest


def absolute(path):
    path = Path(path)
    return path if path.is_absolute() else ROOT / path


# ---- network (fetch only) ---------------------------------------------------------------------------
class HttpsOnlyRedirects(urllib.request.HTTPRedirectHandler):
    """Refuses a redirect to a non-HTTPS URL or to a host outside the two pinned public hosts, before it is followed."""

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        parts = urllib.parse.urlsplit(newurl)
        if parts.scheme != 'https' or parts.hostname not in HTTPS_HOSTS:
            raise VectorRefusal('fetch_refused: redirect leaves the pinned HTTPS hosts')
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def https_get(url, cap):
    if not url.startswith('https://'):
        raise VectorRefusal('fetch_refused: not HTTPS')
    request = urllib.request.Request(url, headers={'User-Agent': USER_AGENT})
    try:
        with urllib.request.build_opener(HttpsOnlyRedirects).open(request, timeout=TIMEOUT) as response:
            if not response.geturl().startswith('https://'):
                raise VectorRefusal('fetch_refused: redirect left HTTPS')
            data = response.read(cap + 1)
    except VectorRefusal:
        raise
    except Exception as error:
        raise VectorRefusal('fetch_refused: ' + type(error).__name__) from error
    if len(data) > cap:
        raise VectorRefusal('fetch_refused: response over its byte cap')
    return data


def raw_url(directory, name):
    path = (directory + '/' if directory else '') + urllib.parse.quote(name, safe='')
    return 'https://raw.githubusercontent.com/%s/%s/%s' % (REPOSITORY, COMMIT, path)


def install_verified(data, destination, entry):
    """Writes a unique temporary file beside the destination, checks size and SHA-256 and only then gives
    the file its final name. The temporary file is removed on every failure."""
    destination = Path(destination)
    if destination.is_symlink() or (destination.exists() and not destination.is_file()):
        raise VectorRefusal('fetch_refused: destination is not a regular file')
    temporary = None
    try:
        descriptor, temporary = tempfile.mkstemp(prefix='.part-', dir=destination.parent)
        with os.fdopen(descriptor, 'wb') as stream:
            stream.write(data)
        written = Path(temporary).read_bytes()
        if len(written) != entry['size'] or sha256_hex(written) != entry['sha256']:
            raise VectorRefusal('fetch_refused: size or hash mismatch for ' + entry['name'])
        os.replace(temporary, destination)
        temporary = None
    finally:
        if temporary is not None:
            Path(temporary).unlink(missing_ok=True)


def check_file(corpus, entry):
    """Re-hashes one corpus file without following links. Returns None when it matches, else a reason."""
    path = corpus / entry['name']
    try:
        descriptor = os.open(path, os.O_RDONLY | getattr(os, 'O_NOFOLLOW', 0) | getattr(os, 'O_NONBLOCK', 0))
    except OSError:
        return 'missing_file'
    with os.fdopen(descriptor, 'rb') as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            return 'altered_file'
        data = stream.read(READ_CAP)
    if len(data) < entry['size']:
        return 'truncated_file'
    if len(data) != entry['size'] or sha256_hex(data) != entry['sha256']:
        return 'altered_file'
    return None


def corpus_directory(value):
    corpus = absolute(value)
    if corpus.is_symlink():
        raise VectorRefusal('missing_corpus: directory is a link')
    return corpus


def action_fetch(arguments):
    corpus = corpus_directory(arguments.corpus)
    if arguments.bootstrap:
        return bootstrap(arguments)
    manifest = load_manifest(absolute(arguments.manifest))
    corpus.mkdir(parents=True, exist_ok=True)
    fetched = kept = 0
    for entry in manifest['files']:
        destination = corpus / entry['name']
        if destination.is_symlink():
            raise VectorRefusal('fetch_refused: link at ' + entry['name'])
        if destination.exists() and check_file(corpus, entry) is None:
            kept += 1
            continue
        data = https_get(raw_url(manifest['directory'], entry['name']), READ_CAP)
        install_verified(data, destination, entry)
        fetched += 1
    print('PASS: vectors fetch files=%d fetched=%d kept=%d' % (len(manifest['files']), fetched, kept))
    return 0


# ---- the bootstrap: list the pinned commit, download all, check the combined digest ------------------
def listing():
    url = 'https://api.github.com/repos/%s/git/trees/%s?recursive=1' % (REPOSITORY, COMMIT)
    try:
        tree = json.loads(https_get(url, LISTING_CAP).decode('utf-8'))
    except (UnicodeError, json.JSONDecodeError) as error:
        raise VectorRefusal('fetch_refused: listing JSON') from error
    if not isinstance(tree, dict) or tree.get('truncated') is not False or not isinstance(tree.get('tree'), list):
        raise VectorRefusal('fetch_refused: listing shape')
    found = []
    for item in tree['tree']:
        path = item.get('path') if isinstance(item, dict) else None
        if isinstance(path, str) and path.endswith(NAME_SUFFIX) and item.get('type') == 'blob':
            found.append(path)
    return found


def split_listing(paths):
    directories = {path.rpartition('/')[0] for path in paths}
    if len(directories) != 1:
        raise VectorRefusal('fetch_refused: files are not in one directory')
    directory = next(iter(directories))
    if directory and not SAFE_DIRECTORY.match(directory):
        raise VectorRefusal('fetch_refused: directory pattern: ' + directory[:40])
    names = [path.rpartition('/')[2] for path in paths]
    for name in names:
        if not name_ok(name):
            raise VectorRefusal('fetch_refused: name pattern: ' + name[:40])
    if len(names) != COMBINED_FILES or len(set(names)) != len(names):
        raise VectorRefusal('fetch_refused: listing count %d' % len(names))
    return directories.pop(), sorted(names)


def fetch_all(directory, names):
    """Downloads every listed file into memory and checks the combined digest of the pinned listing."""
    held = {}
    transferred = 0
    for name in names:
        data = https_get(raw_url(directory, name), READ_CAP)
        if len(data) != FILE_BYTES:
            raise VectorRefusal('fetch_refused: unexpected size for ' + name)
        held[name] = data
        transferred += len(data)
    pairs = [(name, sha256_hex(data)) for name, data in held.items()]
    if combined_digest(pairs) != COMBINED_SHA256:
        raise VectorRefusal('fetch_refused: combined digest differs from the locked value')
    return held, transferred


def bootstrap(arguments):
    if getattr(arguments, 'lane', 'integer') == 'float':
        return bootstrap_float(arguments)
    directory, names = split_listing(listing())
    if arguments.list_only:
        print('directory=%r files=%d' % (directory, len(names)))
        for name in names:
            print(name)
        return 0
    held, _ = fetch_all(directory, names)
    chosen = [name for name in names if integer_file(name)]
    if len(chosen) != INTEGER_FILES:
        raise VectorRefusal('fetch_refused: integer selection %d' % len(chosen))
    files = [{'name': name, 'size': FILE_BYTES, 'sha256': sha256_hex(held[name])} for name in chosen]
    corpus = corpus_directory(arguments.corpus)
    corpus.mkdir(parents=True, exist_ok=True)
    for entry in files:
        install_verified(held[entry['name']], corpus / entry['name'], entry)
    manifest = {'schema': 1, 'repository': REPOSITORY, 'commit': COMMIT, 'directory': directory,
                'file_bytes': FILE_BYTES, 'combined_sha256': COMBINED_SHA256, 'combined_files': COMBINED_FILES,
                'rights_basis': RIGHTS_BASIS, 'files': files}
    common.write(absolute(arguments.manifest), manifest)
    print('PASS: vectors bootstrap files=%d of %d' % (len(files), COMBINED_FILES))
    return 0


def float_selection(names):
    """Name-only selection of the float lane; any count other than 49, 6 and 11 is a refusal that names it."""
    judged = [name for name in names if float_file(name)]
    refused = [name for name in names if refused_form(name)]
    excluded = [name for name in names if excluded_pr1(name)]
    pr0 = [name for name in names if word_pattern(name).startswith('1111') and name.endswith('_pr0' + NAME_SUFFIX)]
    transfers = [name for name in names if word_pattern(name) in FLOAT_TRANSFERS]
    for label, found, want in (('judged', judged, FLOAT_FILES), ('refused', refused, REFUSED_FILES),
                               ('excluded_pr1', excluded, EXCLUDED_PR1),
                               ('pr0_1111', pr0, FLOAT_FILES - len(FLOAT_TRANSFERS) + REFUSED_FILES)):
        if len(found) != want:
            raise VectorRefusal('fetch_refused: float selection count %s=%d expected %d' % (label, len(found), want))
    if len(transfers) != len(FLOAT_TRANSFERS):
        raise VectorRefusal('fetch_refused: float selection count transfers=%d expected %d' % (
            len(transfers), len(FLOAT_TRANSFERS)))
    return judged, refused, excluded


def bootstrap_float(arguments):
    directory, names = split_listing(listing())
    judged, refused, excluded = float_selection(names)
    print('float selection: listing=%d judged=%d refused=%d excluded_pr1=%d' % (
        len(names), len(judged), len(refused), len(excluded)))
    if arguments.list_only:
        return 0
    held, transferred = fetch_all(directory, names)
    corpus = corpus_directory(arguments.corpus)
    entries = {name: {'name': name, 'size': FILE_BYTES, 'sha256': sha256_hex(held[name])}
               for name in judged + refused}
    corpus.mkdir(parents=True, exist_ok=True)
    for name in judged + refused:
        install_verified(held[name], corpus / name, entries[name])
    manifest = {'schema': 1, 'lane': 'float', 'repository': REPOSITORY, 'commit': COMMIT, 'directory': directory,
                'file_bytes': FILE_BYTES, 'combined_sha256': COMBINED_SHA256, 'combined_files': COMBINED_FILES,
                'rights_basis': RIGHTS_BASIS, 'excluded_pr1': len(excluded),
                'files': [entries[name] for name in sorted(judged)],
                'refused_files': [entries[name] for name in sorted(refused)]}
    common.write(absolute(arguments.manifest), manifest)
    print('FETCH: listing=%d bytes_transferred=%d' % (len(names), transferred))
    print('FLOAT_ENTRIES_SHA256=' + combined_digest([(e['name'], e['sha256']) for e in manifest['files']]))
    print('REFUSED_ENTRIES_SHA256=' + combined_digest([(e['name'], e['sha256']) for e in manifest['refused_files']]))
    print('PASS: vectors bootstrap float judged=%d refused=%d excluded_pr1=%d' % (
        len(judged), len(refused), len(excluded)))
    return 0


# The eight FPUL and FPSCR transfer encodings: LDS, LDS.L, STS and STS.L with FPUL, then with FPSCR.
FLOAT_TRANSFERS = ('0100mmmm01011010', '0100mmmm01010110', '0000nnnn01011010', '0100nnnn01010010',
                   '0100mmmm01101010', '0100mmmm01100110', '0000nnnn01101010', '0100nnnn01100010')


def word_pattern(name):
    return name[:16]


def integer_file(name):
    pattern = word_pattern(name)
    return not pattern.startswith('1111') and pattern not in FLOAT_TRANSFERS


# The six PR=0 forms the float lane refuses by design, keyed by the low byte of the word and, for the two
# encodings that share a low byte, by bits 9 and 8: FIPR, FTRV, FSCA, FSRRA, FCNVSD and FCNVDS.
REFUSED_FORMS = (
    ('fipr', 0x00ff, 0x00ed), ('ftrv', 0x03ff, 0x01fd), ('fsca', 0x01ff, 0x00fd),
    ('fsrra', 0x00ff, 0x007d), ('fcnvsd', 0x00ff, 0x00ad), ('fcnvds', 0x00ff, 0x00bd),
)


def pattern_fixed_bits(pattern):
    """Fixed-bit mask and value of a 16-character word pattern: 0 and 1 are fixed, a letter is a free bit."""
    mask = sum(1 << (15 - i) for i, ch in enumerate(pattern) if ch in '01')
    value = sum(1 << (15 - i) for i, ch in enumerate(pattern) if ch == '1')
    return mask, value


def refused_form(name):
    """True for exactly the six refused-by-design single-precision forms."""
    if not name_ok(name) or not word_pattern(name).startswith('1111') or not name.endswith('_pr0' + NAME_SUFFIX):
        return False
    mask, value = pattern_fixed_bits(word_pattern(name))
    return any(mask & m == m and value & m == v for _, m, v in REFUSED_FORMS)


def float_file(name):
    """Judged float file: a single-precision 1111 file that is not a refused form, or one of the eight transfers."""
    if not name_ok(name):
        return False
    pattern = word_pattern(name)
    if pattern in FLOAT_TRANSFERS:
        return True
    return (pattern.startswith('1111') and name.endswith('_pr0' + NAME_SUFFIX) and not refused_form(name))


def excluded_pr1(name):
    """Double-precision 1111 files, excluded by name and only counted."""
    return name_ok(name) and word_pattern(name).startswith('1111') and name.endswith('_pr1' + NAME_SUFFIX)


# ---- verify -------------------------------------------------------------------------------------
def action_verify(arguments):
    if getattr(arguments, 'lane', 'integer') == 'float':
        return action_verify_float(arguments)
    manifest = load_manifest(absolute(arguments.manifest))
    corpus = corpus_directory(arguments.corpus)
    if not corpus.is_dir() or not any(corpus.iterdir()):
        raise VectorRefusal('missing_corpus: ' + str(arguments.corpus))
    verify_entries(corpus, manifest['files'])
    print('PASS: vectors verify files=%d' % len(manifest['files']))
    return 0


def action_verify_float(arguments):
    manifest = load_float_manifest(absolute(arguments.manifest))
    corpus = corpus_directory(arguments.corpus)
    if not corpus.is_dir() or not any(corpus.iterdir()):
        raise VectorRefusal('missing_corpus: ' + str(arguments.corpus))
    verify_entries(corpus, manifest['files'])
    print('PASS: vectors verify files=%d' % len(manifest['files']))
    verify_entries(corpus, manifest['refused_files'])
    print('PASS: vectors verify refused_pins=%d' % len(manifest['refused_files']))
    return 0


# ---- result-judged forms: label, word pattern ----------------------------------------------------------
FORMS = (
    ('mov-imm', '1110nnnniiiiiiii'), ('add-imm', '0111nnnniiiiiiii'), ('mov', '0110nnnnmmmm0011'),
    ('add', '0011nnnnmmmm1100'), ('tst', '0010nnnnmmmm1000'), ('tst-imm', '11001000iiiiiiii'),
    ('and-imm', '11001001iiiiiiii'), ('shld', '0100nnnnmmmm1101'),
    ('mov-b-store', '0010nnnnmmmm0000'), ('mov-w-store', '0010nnnnmmmm0001'),
    ('mov-l-store', '0010nnnnmmmm0010'), ('mov-l-store-disp', '0001nnnnmmmmdddd'),
    ('mov-l-store-predec', '0010nnnnmmmm0110'),
    ('mov-b-load', '0110nnnnmmmm0000'), ('mov-w-load', '0110nnnnmmmm0001'),
    ('mov-l-load', '0110nnnnmmmm0010'), ('mov-l-load-postinc', '0110nnnnmmmm0110'),
    ('extu-b', '0110nnnnmmmm1100'), ('extu-w', '0110nnnnmmmm1101'),
    ('mov-w-pcrel', '1001nnnndddddddd'), ('mov-l-pcrel', '1101nnnndddddddd'),
    ('dt', '0100nnnn00010000'), ('bf', '10001011dddddddd'), ('bt', '10001001dddddddd'),
    ('bf-s', '10001111dddddddd'), ('bra', '1010dddddddddddd'), ('jmp', '0100mmmm00101011'),
    ('nop', '0000000000001001'),
    ('ldc-sr', '0100mmmm00001110'), ('ldc-vbr', '0100mmmm00101110'),
    ('ldc-ssr', '0100mmmm00111110'), ('ldc-spc', '0100mmmm01001110'),
    ('ldc-l-sr', '0100mmmm00000111'), ('ldc-l-vbr', '0100mmmm00100111'),
    ('ldc-l-ssr', '0100mmmm00110111'), ('ldc-l-spc', '0100mmmm01000111'),
    ('stc-sr', '0000nnnn00000010'), ('stc-vbr', '0000nnnn00100010'), ('stc-ssr', '0000nnnn00110010'),
    ('stc-spc', '0000nnnn01000010'), ('stc-sgr', '0000nnnn00111010'),
    ('stc-l-sr', '0100nnnn00000011'), ('stc-l-vbr', '0100nnnn00100011'),
    ('stc-l-ssr', '0100nnnn00110011'), ('stc-l-spc', '0100nnnn01000011'),
    ('stc-l-sgr', '0100nnnn00110010'),
    ('trapa', '11000011iiiiiiii'), ('rte', '0000000000101011'),
    ('or-reg', '0010nnnnmmmm1011'), ('div0u', '0000000000011001'), ('div1', '0011nnnnmmmm0100'),
    ('shlr', '0100nnnn00000001'), ('shll16', '0100nnnn00101000'), ('rotcl', '0100nnnn00100100'),
    ('sts-pr', '0000nnnn00101010'), ('lds-pr', '0100mmmm00101010'),
    ('mov-b-postinc-load', '0110nnnnmmmm0100'), ('mov-b-disp-store', '10000000nnnndddd'),
    ('mov-w-disp-store', '10000001nnnndddd'), ('mov-w-disp-load', '10000101mmmmdddd'),
    ('mov-b-disp-load-r0', '10000100mmmmdddd'), ('jsr', '0100mmmm00001011'),
    ('sts-l-pr', '0100nnnn00100010'), ('lds-l-pr', '0100mmmm00100110'),
    ('bt-s', '10001101dddddddd'), ('braf', '0000mmmm00100011'), ('bsrf', '0000mmmm00000011'),
    ('mov-l-disp-load', '0101nnnnmmmmdddd'),
    ('mov-b-index-load', '0000nnnnmmmm1100'), ('mov-w-index-load', '0000nnnnmmmm1101'),
    ('mov-l-index-load', '0000nnnnmmmm1110'), ('mov-b-index-store', '0000nnnnmmmm0100'),
    ('mov-w-index-store', '0000nnnnmmmm0101'), ('mov-l-index-store', '0000nnnnmmmm0110'),
    ('mov-w-postinc-load', '0110nnnnmmmm0101'), ('mov-b-predec-store', '0010nnnnmmmm0100'),
    ('mov-w-predec-store', '0010nnnnmmmm0101'),
    ('cmp-eq-reg', '0011nnnnmmmm0000'), ('cmp-eq-imm', '10001000iiiiiiii'),
    ('cmp-hs', '0011nnnnmmmm0010'), ('cmp-ge', '0011nnnnmmmm0011'),
    ('cmp-hi', '0011nnnnmmmm0110'), ('cmp-gt', '0011nnnnmmmm0111'),
    ('cmp-pl', '0100nnnn00010101'), ('cmp-str', '0010nnnnmmmm1100'),
    ('cmp-pz', '0100nnnn00010001'), ('movt', '0000nnnn00101001'),
    ('clrt', '0000000000001000'), ('sett', '0000000000011000'),
    ('bsr', '1011dddddddddddd'), ('rts', '0000000000001011'), ('mova', '11000111dddddddd'),
    ('sub', '0011nnnnmmmm1000'), ('subc', '0011nnnnmmmm1010'), ('subv', '0011nnnnmmmm1011'),
    ('addc', '0011nnnnmmmm1110'), ('addv', '0011nnnnmmmm1111'),
    ('neg', '0110nnnnmmmm1011'), ('negc', '0110nnnnmmmm1010'), ('not', '0110nnnnmmmm0111'),
    ('and-reg', '0010nnnnmmmm1001'), ('xor-reg', '0010nnnnmmmm1010'),
    ('or-imm', '11001011iiiiiiii'), ('xor-imm', '11001010iiiiiiii'),
    ('xtrct', '0010nnnnmmmm1101'), ('swap-b', '0110nnnnmmmm1000'), ('swap-w', '0110nnnnmmmm1001'),
    ('exts-b', '0110nnnnmmmm1110'), ('exts-w', '0110nnnnmmmm1111'),
    ('shll', '0100nnnn00000000'), ('shll2', '0100nnnn00001000'), ('shll8', '0100nnnn00011000'),
    ('shlr2', '0100nnnn00001001'), ('shlr8', '0100nnnn00011001'), ('shlr16', '0100nnnn00101001'),
    ('shal', '0100nnnn00100000'), ('shar', '0100nnnn00100001'), ('shad', '0100nnnnmmmm1100'),
    ('rotl', '0100nnnn00000100'), ('rotr', '0100nnnn00000101'), ('rotcr', '0100nnnn00100101'),
    ('mul-l', '0000nnnnmmmm0111'), ('muls-w', '0010nnnnmmmm1111'), ('mulu-w', '0010nnnnmmmm1110'),
    ('dmuls-l', '0011nnnnmmmm1101'), ('dmulu-l', '0011nnnnmmmm0101'),
    ('clrmac', '0000000000101000'), ('div0s', '0010nnnnmmmm0111'),
    ('lds-mach', '0100mmmm00001010'), ('lds-macl', '0100mmmm00011010'),
    ('lds-l-mach', '0100mmmm00000110'), ('lds-l-macl', '0100mmmm00010110'),
    ('sts-l-mach', '0100nnnn00000010'), ('sts-l-macl', '0100nnnn00010010'),
    ('ldc-gbr', '0100mmmm00011110'), ('ldc-l-gbr', '0100mmmm00010111'),
    ('stc-gbr', '0000nnnn00010010'), ('stc-l-gbr', '0100nnnn00010011'),
    ('mov-b-gbr-load', '11000100dddddddd'), ('mov-w-gbr-load', '11000101dddddddd'),
    ('mov-l-gbr-load', '11000110dddddddd'), ('mov-b-gbr-store', '11000000dddddddd'),
    ('mov-w-gbr-store', '11000001dddddddd'), ('mov-l-gbr-store', '11000010dddddddd'),
    ('tst-b-gbr', '11001100iiiiiiii'), ('and-b-gbr', '11001101iiiiiiii'),
    ('xor-b-gbr', '11001110iiiiiiii'), ('or-b-gbr', '11001111iiiiiiii'),
    ('clrs', '0000000001001000'), ('sets', '0000000001011000'), ('tas-b', '0100nnnn00011011'),
    ('pref', '0000nnnn10000011'),
)
FORM_COUNT = 152
RECORDS = 500
HARNESS_TIMEOUT = 120
FILE_LINE = re.compile(r'FILE (\S+) total=(\d+) admitted=(\d+) excluded=(\d+) failed=(\d+)\Z')
RULE_LINE = re.compile(r'RULE ([a-z-]+) (\d+)\Z')
LITERAL_LINE = re.compile(r'LITERAL32 (\d+)\Z')
FAIL_LINE = re.compile(r'FAIL file=\S+ index=\d+ reason=[a-z_]+ field=\S+\Z')
LEDGER_KEYS = {'schema', 'commit', 'rules', 'files', 'unjudged'}


CONTROL_FORM = 'mov-l-load-postinc'
CONTROL_LINES = ('CONTROL wrong_register rejected', 'CONTROL missing_access rejected', 'CONTROL extra_access rejected')
WORDS_LINE = re.compile(r'WORDS( [0-9a-f]{4})+\Z')
DECODED_LINE = re.compile(r'DECODED (\d+)\Z')

BREADTH_PATH = 'tests/fixtures/sh4/vector_breadth.json'
B2_PREPARED_PATH = '.' + 'plan' + 'ning/milestones/v0.5-phases/17-integer-breadth/17-ORACLES.md'
B3_PREPARED_PATH = '.' + 'plan' + 'ning/milestones/v0.5-phases/17-integer-breadth/17-ORACLES.md'
B4_PREPARED_PATH = '.' + 'plan' + 'ning/milestones/v0.5-phases/17-integer-breadth/17-ORACLES.md'
B5_PREPARED_PATH = '.' + 'plan' + 'ning/milestones/v0.5-phases/17-integer-breadth/17-ORACLES.md'
B6_PREPARED_PATH = '.' + 'plan' + 'ning/milestones/v0.5-phases/17-integer-breadth/17-ORACLES.md'
B7_PREPARED_PATH = '.' + 'plan' + 'ning/milestones/v0.5-phases/17-integer-breadth/17-ORACLES.md'
B8_PREPARED_PATH = '.' + 'plan' + 'ning/milestones/v0.5-phases/17-integer-breadth/17-ORACLES.md'
B9_PREPARED_PATH = '.' + 'plan' + 'ning/milestones/v0.5-phases/17-integer-breadth/17-ORACLES.md'
BREADTH_FAMILY_COUNTS = {'B1': 17, 'B2': 12, 'B3': 17, 'B4': 12, 'B5': 7, 'B6': 8, 'B7': 14, 'B8': 13, 'B9': 9}
BREADTH_IDENTITY_SHA256 = '14a9bea3b342b81f94fa876d252206f0ec9d2d2e3d949191660bf3223179d18a'
BREADTH_MANUAL = {
    'pref': 'D-06 manual-cited RAM no-op; store-queue refusal',
    'sts-mach': 'D-04 manual oracle: all 500 STS vectors use the opposite MAC half',
    'sts-macl': 'D-04 manual oracle: all 500 STS vectors use the opposite MAC half',
}
BREADTH_NO_FILE = {
    '0000nnnn10000011', '0000nnnnmmmm1111', '0100nnnnmmmm1111',
    '0100mmmm00111010', '0100mmmm00110110',
}
BREADTH_UNSUPPORTED = {
    'ldc-dbr', 'ldc-l-dbr', 'stc-dbr', 'stc-l-dbr', 'ldc-rn-bank', 'ldc-l-rn-bank',
    'stc-rn-bank', 'stc-l-rn-bank', 'ldc-sgr', 'ldc-l-sgr', 'mac-l', 'mac-w', 'sleep',
    'ldtlb', 'movca-l', 'ocbi', 'ocbp', 'ocbwb',
}
CORE_ROW_PATTERN = re.compile(
    r'\{UINT16_C\(0x([0-9a-fA-F]{1,4})\),\s*UINT16_C\(0x([0-9a-fA-F]{1,4})\),'
    r'\s*([^,]+),\s*([01])U,\s*(DB_OP_[A-Za-z0-9_]+)\}'
)


def form_files(manifest, forms=FORMS):
    """Judged files by form, derived from the manifest names only: {label: name or None}."""
    names = {word_pattern(entry['name']): entry['name'] for entry in manifest['files']}
    return {label: names.get(pattern) for label, pattern in forms}


def derive_unjudged(names, forms=FORMS):
    """Forms with no vector file among the manifest names: a declared absence, not an exclusion rule."""
    patterns = {word_pattern(name) for name in names}
    return [{'form': label, 'pattern': pattern} for label, pattern in forms if pattern not in patterns]


def derived_unjudged(manifest, forms=FORMS):
    return derive_unjudged([entry['name'] for entry in manifest['files']], forms)


def pattern_words(pattern):
    """Every word a 16-character pattern covers: 0 and 1 are fixed bits, any letter is a free bit."""
    fixed = sum(1 << (15 - i) for i, ch in enumerate(pattern) if ch == '1')
    free = [15 - i for i, ch in enumerate(pattern) if ch not in '01']
    words = []
    for combination in range(1 << len(free)):
        word = fixed
        for index, bit in enumerate(free):
            if combination >> index & 1:
                word |= 1 << bit
        words.append(word)
    return words


def breadth_identity(candidates):
    fields = ('form', 'pattern', 'family', 'vector_filename', 'planned_route')
    inventory = [{key: item[key] for key in fields} for item in candidates]
    encoded = json.dumps(inventory, sort_keys=True, separators=(',', ':')).encode('utf-8')
    return sha256_hex(encoded)


def validate_breadth_inventory(document, manifest):
    """Validate the frozen candidate identities and their explicit evidence routes."""
    root_keys = {'schema', 'baseline', 'family_counts', 'candidate_identity_sha256', 'candidates',
                 'existing_scene_program_refusals'}
    if not isinstance(document, dict) or set(document) != root_keys or document.get('schema') != 1:
        raise VectorRefusal('breadth_inventory_shape: frozen inventory keys')
    candidates = document['candidates']
    if not isinstance(candidates, list):
        raise VectorRefusal('breadth_inventory_shape: candidates must be a list')
    if len(candidates) < sum(BREADTH_FAMILY_COUNTS.values()):
        raise VectorRefusal('breadth_inventory_missing: expected 109 candidates')
    if len(candidates) > sum(BREADTH_FAMILY_COUNTS.values()):
        raise VectorRefusal('breadth_inventory_extra: expected 109 candidates')
    if document['family_counts'] != BREADTH_FAMILY_COUNTS:
        raise VectorRefusal('breadth_family_count: frozen family counts differ')

    candidate_keys = {'form', 'pattern', 'mask', 'match', 'family', 'admitting_profiles', 'refusing_profiles',
                      'vector_filename', 'planned_route', 'starting_evidence_status'}
    seen_forms, seen_patterns, words_seen = set(), set(), set()
    family_counts = {family: 0 for family in BREADTH_FAMILY_COUNTS}
    unsupported_forms, manual_forms, no_file_patterns = set(), set(), set()
    manifest_patterns = {}
    for entry in manifest['files']:
        pattern = word_pattern(entry['name'])
        if pattern in manifest_patterns:
            raise VectorRefusal('breadth_manifest_overlap: duplicate manifest pattern ' + pattern)
        manifest_patterns[pattern] = entry['name']
    for item in candidates:
        if not isinstance(item, dict) or set(item) not in (candidate_keys, candidate_keys | {'disposition_basis'}):
            raise VectorRefusal('breadth_inventory_shape: candidate fields')
        form, pattern, family = item['form'], item['pattern'], item['family']
        if (not isinstance(form, str) or not form or form in seen_forms or
                not isinstance(pattern, str) or re.fullmatch(r'[01a-z]{16}', pattern) is None):
            raise VectorRefusal('breadth_inventory_duplicate: invalid or duplicate form/pattern')
        if pattern in seen_patterns:
            raise VectorRefusal('breadth_inventory_overlap: duplicate opcode pattern ' + pattern)
        if family not in BREADTH_FAMILY_COUNTS:
            raise VectorRefusal('breadth_inventory_extra: unknown family ' + str(family))
        expected_mask = sum(1 << (15 - i) for i, ch in enumerate(pattern) if ch in '01')
        expected_match = sum(1 << (15 - i) for i, ch in enumerate(pattern) if ch == '1')
        if item['mask'] != '0x%04x' % expected_mask or item['match'] != '0x%04x' % expected_match:
            raise VectorRefusal('breadth_inventory_identity: mask/match differs from pattern ' + pattern)
        route = item['planned_route']
        if route not in ('offline-vector-judgment', 'manual-oracle-before-core', 'tested-unsupported-stop'):
            raise VectorRefusal('breadth_unaudited_disposition: ' + form)
        if route == 'tested-unsupported-stop':
            if item['admitting_profiles'] != [] or item['refusing_profiles'] != ['diagnostic', 'scene', 'program']:
                raise VectorRefusal('breadth_unaudited_disposition: unsupported profile route ' + form)
            if form not in BREADTH_UNSUPPORTED or 'disposition_basis' not in item:
                raise VectorRefusal('breadth_unaudited_disposition: unsupported basis ' + form)
            unsupported_forms.add(form)
        else:
            if item['admitting_profiles'] != ['program'] or item['refusing_profiles'] != ['diagnostic', 'scene']:
                raise VectorRefusal('breadth_unaudited_disposition: program-only route ' + form)
        if route == 'manual-oracle-before-core':
            if form not in BREADTH_MANUAL or item.get('disposition_basis') != BREADTH_MANUAL.get(form):
                raise VectorRefusal('breadth_unaudited_disposition: manual route ' + form)
            manual_forms.add(form)
        elif route == 'offline-vector-judgment' and 'disposition_basis' in item:
            raise VectorRefusal('breadth_unaudited_disposition: unexpected basis ' + form)
        filename = item['vector_filename']
        expected_filename = manifest_patterns.get(pattern)
        if filename != expected_filename:
            raise VectorRefusal('breadth_manifest_mismatch: ' + form)
        if filename is None:
            no_file_patterns.add(pattern)
        if not isinstance(item['starting_evidence_status'], str) or not item['starting_evidence_status']:
            raise VectorRefusal('breadth_unaudited_disposition: missing starting status ' + form)
        item_words = set(pattern_words(pattern))
        if words_seen & item_words:
            raise VectorRefusal('breadth_inventory_overlap: opcode patterns overlap at ' + sample(words_seen & item_words))
        words_seen.update(item_words)
        seen_forms.add(form)
        seen_patterns.add(pattern)
        family_counts[family] += 1
    if family_counts != BREADTH_FAMILY_COUNTS:
        raise VectorRefusal('breadth_family_count: candidate counts differ')
    if unsupported_forms != BREADTH_UNSUPPORTED:
        raise VectorRefusal('breadth_unaudited_disposition: unsupported set differs')
    if manual_forms != set(BREADTH_MANUAL):
        raise VectorRefusal('breadth_unaudited_disposition: manual route set differs')
    if no_file_patterns != BREADTH_NO_FILE:
        raise VectorRefusal('breadth_inventory_identity: no-file set differs')
    identity = breadth_identity(candidates)
    if (document['candidate_identity_sha256'] != identity or identity != BREADTH_IDENTITY_SHA256):
        raise VectorRefusal('breadth_inventory_identity: frozen candidate identity differs')
    if len(document['existing_scene_program_refusals']) != 20:
        raise VectorRefusal('breadth_inventory_identity: existing scene refusal set differs')
    return candidates


def decode_rows(source, label):
    marker = 'static const db_row db_rows[] = {'
    if source.count(marker) != 1 or '\n};' not in source.split(marker, 1)[1]:
        raise VectorRefusal('breadth_row_table: missing or ambiguous ' + label + ' row table')
    body = source.split(marker, 1)[1].split('\n};', 1)[0]
    rows = []
    for match in CORE_ROW_PATTERN.finditer(body):
        mask, value = int(match.group(1), 16), int(match.group(2), 16)
        profiles = set(re.findall(r'DB_ROW_[A-Z]+', match.group(3)))
        if (mask > 0xffff or value > 0xffff or value & ~mask or not profiles or
                profiles - {'DB_ROW_DIAGNOSTIC', 'DB_ROW_SCENE', 'DB_ROW_PROGRAM'}):
            raise VectorRefusal('breadth_row_table: invalid row in ' + label)
        rows.append({'mask': mask, 'match': value, 'profiles': profiles, 'op': match.group(5)})
    if not rows or body.count('{') != len(rows):
        raise VectorRefusal('breadth_row_table: unparsed or missing row in ' + label)
    return rows


def decode_row_words(row):
    free_bits = ~row['mask'] & 0xffff
    subset = 0
    while True:
        yield row['match'] | subset
        subset = (subset - free_bits) & free_bits
        if subset == 0:
            break


def row_profile_coverage(rows, label):
    words = {profile: set() for profile in ('diagnostic', 'scene', 'program')}
    owners = {profile: {} for profile in words}
    for index, row in enumerate(rows):
        active = {
            'diagnostic': 'DB_ROW_DIAGNOSTIC' in row['profiles'],
            'scene': 'DB_ROW_SCENE' in row['profiles'],
            'program': 'DB_ROW_PROGRAM' in row['profiles'] or (
                'DB_ROW_SCENE' in row['profiles'] and row['op'] != 'DB_OP_SYSTEM'),
        }
        for profile, admitted in active.items():
            if not admitted:
                continue
            for word in decode_row_words(row):
                if word in owners[profile]:
                    raise VectorRefusal('breadth_row_overlap: %s word 0x%04x rows %d and %d' % (
                        profile, word, owners[profile][word], index))
                owners[profile][word] = index
                words[profile].add(word)
    return words, owners


def core_git_output(*args):
    try:
        result = subprocess.run(['git', *args], cwd=ROOT, stdout=subprocess.PIPE,
                                stderr=subprocess.PIPE, timeout=10, check=False)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise VectorRefusal('breadth_git_unavailable: ' + type(error).__name__) from error
    if result.returncode != 0:
        raise VectorRefusal('breadth_git_unavailable: ' + result.stderr.decode('utf-8', 'replace')[:160])
    return result.stdout


def baseline_core(revision, expected_files):
    paths = core_git_output('ls-tree', '-r', '--name-only', revision, '--', 'src', 'include').decode().splitlines()
    if paths != expected_files:
        raise VectorRefusal('breadth_baseline_identity: tracked Core file list differs')
    digest = hashlib.sha256()
    contents = {}
    for path in paths:
        data = core_git_output('show', revision + ':' + path)
        digest.update(path.encode('utf-8') + b'\0' + data + b'\0')
        try:
            contents[path] = data.decode('utf-8')
        except UnicodeDecodeError as error:
            raise VectorRefusal('breadth_baseline_identity: non-text Core file ' + path) from error
    return digest.hexdigest(), paths, contents


def current_core_paths():
    tracked = core_git_output('ls-files', '--', 'src', 'include').decode().splitlines()
    untracked = core_git_output('ls-files', '--others', '--exclude-standard', '--', 'src', 'include').decode().splitlines()
    return sorted(set(tracked) | set(untracked))


def current_core_digest(paths):
    digest = hashlib.sha256()
    line_count = 0
    for path in paths:
        data = (ROOT / path).read_bytes()
        digest.update(path.encode('utf-8') + b'\0' + data + b'\0')
        try:
            line_count += len(data.decode('utf-8').splitlines())
        except UnicodeDecodeError as error:
            raise VectorRefusal('breadth_core_identity: non-text Core file ' + path) from error
    return digest.hexdigest(), line_count


def handler_case_labels(source):
    return set(re.findall(r'\bcase\s+(DB_OP_[A-Z0-9_]+)\s*:', source))


def ceil_ratio(numerator, denominator):
    if denominator <= 0:
        raise VectorRefusal('breadth_budget_record: invalid density denominator')
    return (numerator + denominator - 1) // denominator


def check_breadth_budget_gates(early_total, early_with_reserve, post_stop_total, post_stop_with_reserve,
                               tripwire, hard_stop):
    if early_total > tripwire or early_with_reserve > hard_stop:
        raise VectorRefusal('breadth_budget_stop: early projection plus reserve does not fit')
    if post_stop_total > tripwire or post_stop_with_reserve > hard_stop:
        raise VectorRefusal('breadth_budget_stop: post-stop projection loses the Phase 18 reserve')


def load_breadth_budget(path):
    try:
        data = common.bounded(path, 65536).decode('utf-8')
    except (OSError, UnicodeError, common.Refusal) as error:
        raise VectorRefusal('breadth_budget_record: cannot read budget') from error
    blocks = re.findall(r'```budget-json\s*\n(.*?)\n```', data, re.DOTALL)
    if len(blocks) != 1:
        raise VectorRefusal('breadth_budget_record: expected one budget-json block')

    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise VectorRefusal('breadth_budget_record: duplicate key')
            result[key] = value
        return result

    def constant(_):
        raise VectorRefusal('breadth_budget_record: non-finite number')

    try:
        budget = json.loads(blocks[0], object_pairs_hook=pairs, parse_constant=constant)
    except (json.JSONDecodeError, UnicodeError) as error:
        raise VectorRefusal('breadth_budget_record: invalid JSON') from error
    if not isinstance(budget, dict):
        raise VectorRefusal('breadth_budget_record: expected object')
    return budget


def validate_breadth_budget(path, baseline, baseline_contents, current_sources, candidates, stage_key):
    """Check the recorded family measurement and remaining-work projection against live Core and inventory."""
    budget = load_breadth_budget(path)
    required_keys = {'schema', 'measured_stage', 'baseline_core_lines', 'baseline_row_count', 'baseline_handler_cases',
                     'current_core_lines', 'current_row_count', 'current_handler_cases', 'new_program_forms',
                     'new_decode_rows', 'new_handler_cases', 'public_api_lines_delta', 'per_file_lines', 'projection'}
    if set(budget) != required_keys or budget.get('schema') != 1 or budget.get('measured_stage') != stage_key:
        raise VectorRefusal('breadth_budget_record: schema or key inventory differs')

    base_source = baseline_contents.get('src/db_cpu.c')
    current_source = current_sources.get('src/db_cpu.c')
    if not isinstance(base_source, str) or not isinstance(current_source, str):
        raise VectorRefusal('breadth_budget_record: source snapshot missing')
    baseline_rows = decode_rows(base_source, 'budget baseline')
    current_rows = decode_rows(current_source, 'budget current')
    baseline_cases = handler_case_labels(base_source)
    current_cases = handler_case_labels(current_source)
    baseline_lines = baseline['core_line_count']
    current_lines = sum(len(current_sources[path].splitlines()) for path in baseline['core_files'])
    changed_paths = [path for path in baseline['core_files'] if current_sources[path] != baseline_contents[path]]
    public_delta = sum(len(current_sources[path].splitlines()) - len(baseline_contents[path].splitlines())
                       for path in baseline['core_files'] if path.startswith('include/'))

    family_number = int(stage_key[1:])
    b1_forms = sum(item['family'] == 'B1' for item in candidates)
    completed_program_forms = sum(
        int(item['family'][1:]) <= family_number and item['admitting_profiles'] == ['program']
        for item in candidates)
    early_forms = sum(
        family_number < int(item['family'][1:]) <= 5 for item in candidates)
    raw_tail_forms = sum(
        family_number < int(item['family'][1:]) <= 9 and int(item['family'][1:]) >= 6
        for item in candidates)
    allowed_stops = ('mac-l', 'mac-w', 'sleep', 'ldc-sgr', 'ldc-l-sgr')
    recorded_projection = budget.get('projection')
    if not isinstance(recorded_projection, dict):
        raise VectorRefusal('breadth_budget_record: projection missing')
    projection_keys = {'density', 'early_remaining_forms', 'early_remaining_upper_lines', 'early_phase_total',
                       'early_with_reserve', 'raw_tail_forms', 'raw_tail_upper_lines', 'raw_phase_total',
                       'raw_with_reserve', 'authorized_stops', 'post_stop_tail_forms', 'post_stop_tail_upper_lines',
                       'post_stop_phase_total', 'post_stop_with_reserve', 'phase17_tripwire', 'hard_stop',
                       'phase18_reserve'}
    if set(recorded_projection) != projection_keys:
        raise VectorRefusal('breadth_budget_record: projection key inventory differs')

    try:
        density = recorded_projection['density']
        if set(density) != {'mode', 'growth_lines', 'forms', 'basis_revision', 'basis_sha256'} or \
                density['mode'] != 'uniform-b1-density-ceil':
            raise ValueError('density shape')
        density_forms = b1_forms
        if (type(density['growth_lines']) is not int or type(density['forms']) is not int or
                not isinstance(density['basis_revision'], str) or
                not re.fullmatch(r'[0-9a-f]{40}', density['basis_revision']) or
                not isinstance(density['basis_sha256'], str) or
                not re.fullmatch(r'[0-9a-f]{64}', density['basis_sha256'])):
            raise ValueError('density types')
        density_digest, density_files, density_contents = baseline_core(
            density['basis_revision'], baseline['core_files'])
        density_lines = sum(len(source.splitlines()) for source in density_contents.values())
        density_source = density_contents['src/db_cpu.c']
        if (density_digest != density['basis_sha256'] or density_files != baseline['core_files'] or
                density_lines - baseline_lines != density['growth_lines'] or
                len(decode_rows(density_source, 'B1 density')) - len(baseline_rows) != density_forms or
                len(handler_case_labels(density_source) - baseline_cases) != density_forms):
            raise ValueError('density does not match pinned B1 source')
        early_remaining_upper = ceil_ratio(density['growth_lines'] * early_forms, density_forms)
        early_total = current_lines + early_remaining_upper
        early_with_reserve = early_total + baseline['projection']['phase18_reserve']
        raw_tail_upper = ceil_ratio(density['growth_lines'] * raw_tail_forms, density_forms)
        raw_total = early_total + raw_tail_upper
        raw_with_reserve = raw_total + baseline['projection']['phase18_reserve']
        stop_names = recorded_projection['authorized_stops']
        if not isinstance(stop_names, list) or tuple(stop_names) != allowed_stops:
            raise ValueError('stop list')
        candidate_by_name = {item['form']: item for item in candidates}
        if any(name not in candidate_by_name or candidate_by_name[name]['planned_route'] != 'tested-unsupported-stop'
               for name in allowed_stops):
            raise ValueError('stop route')
        if any(candidate_by_name[name]['family'] not in ('B6', 'B7', 'B8', 'B9') for name in allowed_stops):
            raise ValueError('stop family')
        if 'pref' in stop_names or candidate_by_name.get('pref', {}).get('planned_route') != 'manual-oracle-before-core':
            raise ValueError('PREF route')
        pending_stops = [name for name in allowed_stops
                         if int(candidate_by_name[name]['family'][1:]) > family_number]
        post_stop_tail_forms = raw_tail_forms - len(pending_stops)
        post_stop_tail_upper = ceil_ratio(density['growth_lines'] * post_stop_tail_forms, density_forms)
        phase_total = early_total + post_stop_tail_upper
        reserve = baseline['projection']['phase18_reserve']
        phase_with_reserve = phase_total + reserve
        expected = {
            'early_remaining_forms': early_forms,
            'early_remaining_upper_lines': early_remaining_upper,
            'early_phase_total': early_total,
            'early_with_reserve': early_with_reserve,
            'raw_tail_forms': raw_tail_forms,
            'raw_tail_upper_lines': raw_tail_upper,
            'raw_phase_total': raw_total,
            'raw_with_reserve': raw_with_reserve,
            'post_stop_tail_forms': post_stop_tail_forms,
            'post_stop_tail_upper_lines': post_stop_tail_upper,
            'post_stop_phase_total': phase_total,
            'post_stop_with_reserve': phase_with_reserve,
            'phase17_tripwire': baseline['projection']['phase17_tripwire'],
            'hard_stop': baseline['projection']['hard_stop'],
            'phase18_reserve': reserve,
        }
        for key, value in expected.items():
            if type(recorded_projection[key]) is not int or recorded_projection[key] != value:
                raise ValueError('projection arithmetic: ' + key)
        if density['forms'] != density_forms:
            raise ValueError('density form count differs from B1 inventory')
    except (KeyError, TypeError, ValueError, ZeroDivisionError) as error:
        raise VectorRefusal('breadth_budget_record: ' + str(error)) from error

    expected_files = []
    for path in baseline['core_files']:
        before = len(baseline_contents[path].splitlines())
        after = len(current_sources[path].splitlines())
        expected_files.append({'path': path, 'baseline': before, 'current': after, 'delta': after - before})
    observed = {
        'baseline_core_lines': baseline_lines,
        'baseline_row_count': len(baseline_rows),
        'baseline_handler_cases': len(baseline_cases),
        'current_core_lines': current_lines,
        'current_row_count': len(current_rows),
        'current_handler_cases': len(current_cases),
        'new_program_forms': completed_program_forms,
        'new_decode_rows': len(current_rows) - len(baseline_rows),
        'new_handler_cases': len(current_cases - baseline_cases),
        'public_api_lines_delta': public_delta,
        'per_file_lines': expected_files,
    }
    for key, value in observed.items():
        if budget.get(key) != value:
            raise VectorRefusal('breadth_budget_record: live source differs at ' + key)
    expected_changed_paths = ['src/db_cpu.c']
    if family_number >= 5:
        expected_changed_paths = ['src/db_cpu.c', 'src/db_internal.h', 'src/dreamblast.c']
    if changed_paths != expected_changed_paths or public_delta != 0:
        raise VectorRefusal('breadth_budget_record: unexpected test-facing Core or API change')

    tripwire = baseline['projection']['phase17_tripwire']
    hard_stop = baseline['projection']['hard_stop']
    check_breadth_budget_gates(early_total, early_with_reserve, phase_total, phase_with_reserve,
                               tripwire, hard_stop)
    return {
        'measured_stage': stage_key, 'current_growth': current_lines - baseline_lines,
        'completed_forms': completed_program_forms, 'b1_growth': density['growth_lines'],
        'b1_forms': density_forms, 'rows': len(current_rows),
        'handlers': len(current_cases), 'early_remaining_upper': early_remaining_upper,
        'early_total': early_total, 'early_with_reserve': early_with_reserve,
        'raw_tail_forms': raw_tail_forms, 'raw_tail_upper': raw_tail_upper,
        'raw_total': raw_total, 'raw_with_reserve': raw_with_reserve, 'stops': allowed_stops,
        'raw_pass': raw_total <= tripwire and raw_with_reserve <= hard_stop,
        'post_stop_total': phase_total, 'post_stop_with_reserve': phase_with_reserve,
        'tripwire': tripwire, 'hard_stop': hard_stop,
    }


def load_breadth_prepared(path, family):
    block_name = family.lower() + '-prepared-json'
    try:
        source = common.bounded(path, 65536).decode('utf-8')
    except (OSError, UnicodeError, common.Refusal) as error:
        raise VectorRefusal('breadth_prepared_record: cannot read ' + family + ' evidence') from error
    blocks = re.findall(r'```' + re.escape(block_name) + r'\s*\n(.*?)\n```', source, re.DOTALL)
    if len(blocks) != 1:
        raise VectorRefusal('breadth_prepared_record: expected one ' + block_name + ' block')

    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise VectorRefusal('breadth_prepared_record: duplicate key')
            result[key] = value
        return result

    def constant(_):
        raise VectorRefusal('breadth_prepared_record: non-finite number')

    try:
        data = json.loads(blocks[0], object_pairs_hook=pairs, parse_constant=constant)
    except (json.JSONDecodeError, UnicodeError) as error:
        raise VectorRefusal('breadth_prepared_record: invalid JSON') from error
    if not isinstance(data, dict):
        raise VectorRefusal('breadth_prepared_record: expected object')
    return data


def load_b2_prepared(path):
    return load_breadth_prepared(path, 'B2')


def load_b3_prepared(path):
    return load_breadth_prepared(path, 'B3')


def load_b4_prepared(path):
    return load_breadth_prepared(path, 'B4')


def load_b5_prepared(path):
    return load_breadth_prepared(path, 'B5')


def load_b6_prepared(path):
    return load_breadth_prepared(path, 'B6')


def load_b7_prepared(path):
    return load_breadth_prepared(path, 'B7')


def load_b8_prepared(path):
    return load_breadth_prepared(path, 'B8')


def load_b9_prepared(path):
    return load_breadth_prepared(path, 'B9')


def validate_breadth_prepared_record(path, candidates, manifest, ledger, family):
    """Check prepared family routes and input-census counts against the frozen inventory and staged ledger."""
    prepared = load_breadth_prepared(path, family)
    if set(prepared) != {'schema', 'status', 'forms'} or prepared.get('schema') != 1 or \
            prepared.get('status') != 'input-census-only' or not isinstance(prepared.get('forms'), list):
        raise VectorRefusal('breadth_prepared_record: schema or status differs')
    expected = [item for item in candidates if item['family'] == family]
    entries = prepared['forms']
    if len(entries) != BREADTH_FAMILY_COUNTS[family]:
        raise VectorRefusal('breadth_prepared_missing: expected all %d %s routes' % (
            BREADTH_FAMILY_COUNTS[family], family))
    names = {word_pattern(entry['name']): entry['name'] for entry in manifest['files']}
    ledger_by_form = {item['form']: item for item in ledger['files']}
    entry_keys = {'form', 'pattern', 'route', 'vector_filename', 'total', 'admitted', 'excluded'}
    validated = []
    for candidate, entry in zip(expected, entries):
        if not isinstance(entry, dict) or set(entry) != entry_keys:
            raise VectorRefusal('breadth_prepared_record: invalid ' + family + ' route fields')
        form = candidate['form']
        route = entry['route']
        if (entry['form'] != form or entry['pattern'] != candidate['pattern'] or
                route != candidate['planned_route'] or
                route not in ('offline-vector-judgment', 'manual-oracle-before-core', 'tested-unsupported-stop') or
                entry['vector_filename'] != candidate['vector_filename']):
            raise VectorRefusal('breadth_prepared_route: frozen ' + family + ' route differs for ' + form)
        total, admitted, excluded = entry['total'], entry['admitted'], entry['excluded']
        ledger_entry = ledger_by_form.get(form)
        vector_filename = candidate['vector_filename']
        if vector_filename is None:
            no_file_stop = route == 'tested-unsupported-stop'
            no_file_manual = route == 'manual-oracle-before-core' and form in BREADTH_MANUAL
            if (not (no_file_stop or no_file_manual) or entry['vector_filename'] is not None or total is not None or
                    admitted is not None or excluded != {} or ledger_entry is not None):
                raise VectorRefusal('breadth_prepared_route: no-file disposition evidence differs for ' + form)
            validated.append(entry)
            continue
        if (entry['vector_filename'] != names.get(candidate['pattern']) or type(total) is not int or
                total != RECORDS or type(admitted) is not int or admitted < 0 or
                not isinstance(excluded, dict) or any(not isinstance(name, str) or type(count) is not int or count < 0
                                                      for name, count in excluded.items()) or
                set(excluded) - {rule['name'] for rule in ledger['rules']} or
                admitted + sum(excluded.values()) != total):
            raise VectorRefusal('breadth_prepared_counts: invalid census totals for ' + form)
        if route == 'offline-vector-judgment':
            if (ledger_entry is None or ledger_entry['name'] != entry['vector_filename'] or
                    ledger_entry['total'] != total or ledger_entry['admitted'] != admitted or
                    ledger_entry['excluded'] != excluded):
                raise VectorRefusal('breadth_prepared_counts: census and staged ledger differ for ' + form)
        elif ledger_entry is not None:
            raise VectorRefusal('breadth_prepared_route: non-judged form is included in the result ledger ' + form)
        validated.append(entry)
    if [entry['form'] for entry in entries] != [item['form'] for item in expected]:
        raise VectorRefusal('breadth_prepared_route: ' + family + ' order differs from frozen inventory')
    if family in ('B5', 'B6', 'B7', 'B8', 'B9'):
        validate_breadth_prepared_table(path, expected, family)
    return validated


def validate_breadth_prepared_table(path, expected, family):
    """Require a prepared evidence table to account for every frozen form and route in order."""
    try:
        source = common.bounded(path, 65536).decode('utf-8')
    except (OSError, UnicodeError, common.Refusal) as error:
        raise VectorRefusal('breadth_prepared_table: cannot read ' + family + ' evidence') from error
    sections = re.findall(r'^## ' + re.escape(family) + r' prepared evidence\s*$(.*?)(?=^## |\Z)',
                          source, re.MULTILINE | re.DOTALL)
    if len(sections) != 1:
        raise VectorRefusal('breadth_prepared_table: expected one ' + family + ' evidence section')
    rows = [line for line in sections[0].splitlines() if line.startswith('|')]
    if len(rows) < 2:
        raise VectorRefusal('breadth_prepared_table: missing form table')
    actual = []
    for row in rows[2:]:
        cells = [cell.strip() for cell in row.strip().strip('|').split('|')]
        if len(cells) < 2:
            raise VectorRefusal('breadth_prepared_table: malformed form row')
        form = cells[0].strip('`')
        route = cells[1].split(';', 1)[0].strip().strip('`')
        actual.append((form, route))
    expected_routes = [(item['form'], item['planned_route']) for item in expected]
    if actual != expected_routes:
        raise VectorRefusal('breadth_prepared_table: forms or routes differ from the frozen inventory')


def validate_b2_prepared_record(path, candidates, manifest, ledger):
    return validate_breadth_prepared_record(path, candidates, manifest, ledger, 'B2')


def validate_b3_prepared_record(path, candidates, manifest, ledger):
    return validate_breadth_prepared_record(path, candidates, manifest, ledger, 'B3')


def validate_b4_prepared_record(path, candidates, manifest, ledger):
    return validate_breadth_prepared_record(path, candidates, manifest, ledger, 'B4')


def validate_b5_prepared_record(path, candidates, manifest, ledger):
    return validate_breadth_prepared_record(path, candidates, manifest, ledger, 'B5')


def validate_b6_prepared_record(path, candidates, manifest, ledger):
    return validate_breadth_prepared_record(path, candidates, manifest, ledger, 'B6')


def validate_b7_prepared_record(path, candidates, manifest, ledger):
    return validate_breadth_prepared_record(path, candidates, manifest, ledger, 'B7')


def validate_b8_prepared_record(path, candidates, manifest, ledger):
    return validate_breadth_prepared_record(path, candidates, manifest, ledger, 'B8')


def validate_b9_prepared_record(path, candidates, manifest, ledger):
    return validate_breadth_prepared_record(path, candidates, manifest, ledger, 'B9')


def verify_b2_prepared_census(entries, corpus, harness, ledger):
    """Re-run input-only classification; no Core execution or result judgment occurs here."""
    rule_names = [rule['name'] for rule in ledger['rules']]
    for item in entries:
        result = run_harness(harness, corpus / item['vector_filename'], item['vector_filename'], True)
        if result['failed'] != 0:
            raise VectorRefusal('breadth_prepared_census_failed: classifier reported a failure for ' + item['form'])
        check_result({'name': item['vector_filename'], 'total': item['total'], 'admitted': item['admitted'],
                      'excluded': item['excluded']}, result, rule_names)


def verify_b3_prepared_census(entries, corpus, harness, ledger):
    """Re-run B3's input-only classification before any B3 Core row exists."""
    rule_names = [rule['name'] for rule in ledger['rules']]
    for item in entries:
        result = run_harness(harness, corpus / item['vector_filename'], item['vector_filename'], True)
        if result['failed'] != 0:
            raise VectorRefusal('breadth_prepared_census_failed: classifier reported a failure for ' + item['form'])
        check_result({'name': item['vector_filename'], 'total': item['total'], 'admitted': item['admitted'],
                      'excluded': item['excluded']}, result, rule_names)


def verify_b4_prepared_census(entries, corpus, harness, ledger):
    """Re-run B4's input-only classification before any B4 Core row exists."""
    rule_names = [rule['name'] for rule in ledger['rules']]
    for item in entries:
        result = run_harness(harness, corpus / item['vector_filename'], item['vector_filename'], True)
        if result['failed'] != 0:
            raise VectorRefusal('breadth_prepared_census_failed: classifier reported a failure for ' + item['form'])
        check_result({'name': item['vector_filename'], 'total': item['total'], 'admitted': item['admitted'],
                      'excluded': item['excluded']}, result, rule_names)


def verify_b5_prepared_census(entries, corpus, harness, ledger):
    """Re-run B5's input-only classification independently of its result-judgment route."""
    rule_names = [rule['name'] for rule in ledger['rules']]
    for item in entries:
        result = run_harness(harness, corpus / item['vector_filename'], item['vector_filename'], True)
        if result['failed'] != 0:
            raise VectorRefusal('breadth_prepared_census_failed: classifier reported a failure for ' + item['form'])
        check_result({'name': item['vector_filename'], 'total': item['total'], 'admitted': item['admitted'],
                      'excluded': item['excluded']}, result, rule_names)


def verify_b6_prepared_census(entries, corpus, harness, ledger):
    """Re-run B6's input-only classification before any B6 Core row exists."""
    rule_names = [rule['name'] for rule in ledger['rules']]
    for item in entries:
        result = run_harness(harness, corpus / item['vector_filename'], item['vector_filename'], True)
        if result['failed'] != 0:
            raise VectorRefusal('breadth_prepared_census_failed: classifier reported a failure for ' + item['form'])
        check_result({'name': item['vector_filename'], 'total': item['total'], 'admitted': item['admitted'],
                      'excluded': item['excluded']}, result, rule_names)


def verify_b7_prepared_census(entries, corpus, harness, ledger):
    """Re-run B7's input-only classification before any B7 Core row exists."""
    rule_names = [rule['name'] for rule in ledger['rules']]
    for item in entries:
        result = run_harness(harness, corpus / item['vector_filename'], item['vector_filename'], True)
        if result['failed'] != 0:
            raise VectorRefusal('breadth_prepared_census_failed: classifier reported a failure for ' + item['form'])
        check_result({'name': item['vector_filename'], 'total': item['total'], 'admitted': item['admitted'],
                      'excluded': item['excluded']}, result, rule_names)


def verify_b8_prepared_census(entries, corpus, harness, ledger):
    """Re-run B8 input-only classification; unsupported forms remain outside result judgment."""
    rule_names = [rule['name'] for rule in ledger['rules']]
    for item in entries:
        if item['vector_filename'] is None:
            continue
        result = run_harness(harness, corpus / item['vector_filename'], item['vector_filename'], True)
        if result['failed'] != 0:
            raise VectorRefusal('breadth_prepared_census_failed: classifier reported a failure for ' + item['form'])
        check_result({'name': item['vector_filename'], 'total': item['total'], 'admitted': item['admitted'],
                      'excluded': item['excluded']}, result, rule_names)


def verify_b9_prepared_census(entries, corpus, harness, ledger):
    """Re-run B9's input-only classification; PREF and unsupported stops remain unjudged."""
    rule_names = [rule['name'] for rule in ledger['rules']]
    for item in entries:
        if item['vector_filename'] is None:
            continue
        result = run_harness(harness, corpus / item['vector_filename'], item['vector_filename'], True)
        if result['failed'] != 0:
            raise VectorRefusal('breadth_prepared_census_failed: classifier reported a failure for ' + item['form'])
        check_result({'name': item['vector_filename'], 'total': item['total'], 'admitted': item['admitted'],
                      'excluded': item['excluded']}, result, rule_names)


BREADTH_PREPARED_AUDITS = {
    'B2': (validate_b2_prepared_record, verify_b2_prepared_census, B2_PREPARED_PATH),
    'B3': (validate_b3_prepared_record, verify_b3_prepared_census, B3_PREPARED_PATH),
    'B4': (validate_b4_prepared_record, verify_b4_prepared_census, B4_PREPARED_PATH),
    'B5': (validate_b5_prepared_record, verify_b5_prepared_census, B5_PREPARED_PATH),
    'B6': (validate_b6_prepared_record, verify_b6_prepared_census, B6_PREPARED_PATH),
    'B7': (validate_b7_prepared_record, verify_b7_prepared_census, B7_PREPARED_PATH),
    'B8': (validate_b8_prepared_record, verify_b8_prepared_census, B8_PREPARED_PATH),
    'B9': (validate_b9_prepared_record, verify_b9_prepared_census, B9_PREPARED_PATH),
}


def validate_breadth_census(rows, manifest, candidates):
    _, owners = row_profile_coverage(rows, 'baseline')
    union_owners = {}
    for profile_owners in owners.values():
        for word, row in profile_owners.items():
            union_owners.setdefault(word, set()).add(row)
    covered, residual = set(), set()
    for entry in manifest['files']:
        pattern = word_pattern(entry['name'])
        words = set(pattern_words(pattern))
        found = {word for word in words if word in union_owners}
        if found and found != words:
            raise VectorRefusal('breadth_half_decoded_pattern: ' + pattern)
        if found:
            row_ids = set().union(*(union_owners[word] for word in words))
            if len(row_ids) != 1:
                raise VectorRefusal('breadth_ambiguous_ownership: ' + pattern)
            covered.add(pattern)
        else:
            residual.add(pattern)
    candidate_patterns = {item['pattern'] for item in candidates}
    existing_patterns = {pattern for _, pattern in FORMS} - candidate_patterns
    if covered != existing_patterns:
        raise VectorRefusal('breadth_baseline_form_mismatch: covered=%d expected=%d' % (
            len(covered), len(existing_patterns)))
    candidate_files = {item['pattern'] for item in candidates if item['vector_filename'] is not None}
    if residual != candidate_files:
        raise VectorRefusal('breadth_manifest_only_mismatch: residual=%d candidates=%d' % (
            len(residual), len(candidate_files)))
    if len(covered) != 63 or len(residual) != 104:
        raise VectorRefusal('breadth_census_count: existing=%d candidates=%d' % (len(covered), len(residual)))
    return len(covered), len(residual)


BREADTH_EVIDENCE_BEGIN = '<!-- BEGIN GENERATED BREADTH EVIDENCE -->'
BREADTH_EVIDENCE_END = '<!-- END GENERATED BREADTH EVIDENCE -->'
BREADTH_MANUAL_ORDER = {
    'sts-mach': ('4f9c1de4ad7bb30db8f83bb89790bb8f4a2de62e', 'b86e3ff0f5c850318987a0605cdaef2f21db50c7'),
    'sts-macl': ('4f9c1de4ad7bb30db8f83bb89790bb8f4a2de62e', 'b86e3ff0f5c850318987a0605cdaef2f21db50c7'),
    'pref': ('f4aa3ffcbe88007d8e8b1c760a81cea68699a698', 'e1d5c14fc33f9f2da00c5e4b7957a7dd0d25fc95'),
}
BREADTH_STOP_CONTROLS = {
    'B8': 'CONTROL breadth-b8-unsupported-stops held',
    'B9': 'CONTROL breadth-b9-unsupported-stops held',
}
BREADTH_MANUAL_CONTROLS = {
    'B5': 'CONTROL breadth-b5-manual-oracle forms=2',
    'B9': 'CONTROL breadth-b9-pref-ram-noop verified',
}


def read_required_control_lines(path):
    """Return the exact output lines registered by the pinned required-controls ledger."""
    controls = strict_json(path)
    if not isinstance(controls, dict) or set(controls) != {'schema', 'entries'} or controls['schema'] != 1 or \
            not isinstance(controls['entries'], list):
        raise VectorRefusal('breadth_runtime_evidence: required-control ledger shape differs')
    return [entry['line'] for entry in controls['entries'] if isinstance(entry, dict) and
            entry.get('suite') == 'serial_capture' and isinstance(entry.get('line'), str)]


def require_breadth_controls(control_lines, family):
    group = 'GROUP breadth-%s pass checks=' % family.lower()
    matches = [line for line in control_lines if line.startswith(group)]
    if len(matches) != 1 or re.fullmatch(r'GROUP breadth-%s pass checks=[1-9][0-9]*' % family.lower(),
                                         matches[0]) is None:
        raise VectorRefusal('breadth_runtime_evidence: missing or ambiguous latest runtime group ' + family)
    route_control = BREADTH_STOP_CONTROLS.get(family) or BREADTH_MANUAL_CONTROLS.get(family)
    if family in BREADTH_STOP_CONTROLS and BREADTH_STOP_CONTROLS[family] not in control_lines:
        raise VectorRefusal('breadth_runtime_evidence: unsupported-stop control missing ' + family)
    if family in BREADTH_MANUAL_CONTROLS and BREADTH_MANUAL_CONTROLS[family] not in control_lines:
        raise VectorRefusal('breadth_runtime_evidence: manual-oracle control missing ' + family)
    return matches[0], route_control


def is_ancestor(older, newer):
    """Require pre-Core manual evidence commits to precede their implementation commits."""
    try:
        result = subprocess.run(['git', 'merge-base', '--is-ancestor', older, newer], cwd=ROOT,
                                stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, check=False)
    except OSError as error:
        raise VectorRefusal('breadth_git_unavailable: ' + type(error).__name__) from error
    if result.returncode != 0:
        raise VectorRefusal('breadth_manual_order: oracle commit does not precede Core commit')


def breadth_record_totals(entries, rule_names):
    totals = {'files': len(entries), 'total': 0, 'admitted': 0}
    totals.update({name: 0 for name in rule_names})
    for entry in entries:
        if entry.get('total') is None:
            continue
        totals['total'] += entry['total']
        totals['admitted'] += entry['admitted']
        for rule, count in entry['excluded'].items():
            if rule not in rule_names:
                raise VectorRefusal('breadth_evidence_rule: unknown exclusion rule ' + str(rule))
            totals[rule] += count
    totals['excluded'] = totals['total'] - totals['admitted']
    return totals


def breadth_count_text(entry, rule_names):
    if entry is None:
        return 'no file'
    rules = ', '.join('%s=%d' % (name, entry['excluded'].get(name, 0))
                      for name in rule_names if entry['excluded'].get(name, 0))
    if not rules:
        rules = 'none'
    return '%d; admitted=%d; excluded=%d (%s)' % (
        entry['total'], entry['admitted'], entry['total'] - entry['admitted'], rules)


def render_breadth_evidence(document, candidates, manifest, ledger, prepared_entries, current_paths,
                            current_digest, current_lines):
    """Render the deterministic Phase 17 disposition and file accounting from pinned inputs."""
    control_path = ROOT / 'tests/required-controls.json'
    control_lines = read_required_control_lines(control_path)
    family_runtime = {family: require_breadth_controls(control_lines, family)
                      for family in BREADTH_FAMILY_COUNTS}
    for form, commits in BREADTH_MANUAL_ORDER.items():
        is_ancestor(*commits)

    rule_names = [rule['name'] for rule in ledger['rules']]
    result_by_form = {entry['form']: entry for entry in ledger['files']}
    result_by_name = {entry['name']: entry for entry in ledger['files']}
    prepared_by_form = {entry['form']: entry for entry in prepared_entries}
    prepared_by_name = {entry['vector_filename']: entry for entry in prepared_entries
                        if entry['vector_filename'] is not None and entry['route'] != 'offline-vector-judgment'}
    candidate_forms = {item['form'] for item in candidates}
    baseline_forms = set(result_by_form) - candidate_forms
    if (len(result_by_form) != len(ledger['files']) or set(result_by_name) !=
            {item['name'] for item in ledger['files']}):
        raise VectorRefusal('breadth_evidence_result: duplicate result-ledger form or file')
    if not candidate_forms <= set(result_by_form) | set(prepared_by_form):
        raise VectorRefusal('breadth_evidence_candidate: a frozen form has no final evidence')

    manifest_by_name = {entry['name']: entry for entry in manifest['files']}
    input_only_names = set(prepared_by_name)
    result_names = set(result_by_name)
    if result_names & input_only_names or result_names | input_only_names != set(manifest_by_name):
        raise VectorRefusal('breadth_evidence_files: manifest, result and input-only file sets differ')
    if len(manifest_by_name) != INTEGER_FILES:
        raise VectorRefusal('breadth_evidence_files: expected all pinned manifest files')

    family_entries = {}
    for family in BREADTH_FAMILY_COUNTS:
        family_entries[family] = [item for item in candidates if item['family'] == family]
        if len(family_entries[family]) != BREADTH_FAMILY_COUNTS[family]:
            raise VectorRefusal('breadth_evidence_family: candidate count differs ' + family)

    route_order = ('offline-vector-judgment', 'manual-oracle-before-core', 'tested-unsupported-stop')
    family_rows = []
    for family in BREADTH_FAMILY_COUNTS:
        items = family_entries[family]
        counts = {route: sum(item['planned_route'] == route for item in items) for route in route_order}
        family_rows.append('| %s | %d | %d | %d | %d | %s |' % (
            family, len(items), counts[route_order[0]], counts[route_order[1]], counts[route_order[2]],
            family_runtime[family][0]))

    route_counts = {route: sum(item['planned_route'] == route for item in candidates) for route in route_order}
    result_entries = list(ledger['files'])
    baseline_result_entries = [entry for entry in result_entries if entry['form'] in baseline_forms]
    candidate_result_entries = [entry for entry in result_entries if entry['form'] in candidate_forms]
    input_only_entries = [entry for entry in prepared_entries if entry['route'] != 'offline-vector-judgment' and
                          entry['vector_filename'] is not None]
    no_file_candidates = [item for item in candidates if item['vector_filename'] is None]
    if (len(baseline_result_entries) != 63 or len(candidate_result_entries) != 88 or
            len(input_only_entries) != 16 or len(no_file_candidates) != 5 or
            route_counts != {'offline-vector-judgment': 88, 'manual-oracle-before-core': 3,
                             'tested-unsupported-stop': 18}):
        raise VectorRefusal('breadth_evidence_routes: route totals differ from the frozen census')

    baseline_totals = breadth_record_totals(baseline_result_entries, rule_names)
    candidate_totals = breadth_record_totals(candidate_result_entries, rule_names)
    result_totals = breadth_record_totals(result_entries, rule_names)
    input_totals = breadth_record_totals(input_only_entries, rule_names)
    all_totals = breadth_record_totals(result_entries + input_only_entries, rule_names)
    if (result_totals['files'], result_totals['total'], result_totals['admitted'], result_totals['excluded']) != \
            (151, 75500, 57897, 17603) or \
            (input_totals['files'], input_totals['total'], input_totals['admitted'], input_totals['excluded']) != \
            (16, 8000, 4006, 3994) or \
            (all_totals['files'], all_totals['total'], all_totals['admitted'], all_totals['excluded']) != \
            (167, 83500, 61903, 21597):
        raise VectorRefusal('breadth_evidence_totals: final route totals differ from recorded controls')

    report_rows = []
    for candidate in candidates:
        form = candidate['form']
        route = candidate['planned_route']
        family = candidate['family']
        filename = candidate['vector_filename']
        result = result_by_form.get(form)
        prepared = prepared_by_form.get(form)
        if route == 'offline-vector-judgment':
            if result is None or result['name'] != filename or result['admitted'] <= 0:
                raise VectorRefusal('breadth_evidence_route: result judgment missing for ' + form)
            stats = result
            status = 'result-judged'
            evidence = '`integer_vectors` ledger result'
        elif filename is None:
            if result is not None or prepared is None or prepared['total'] is not None:
                raise VectorRefusal('breadth_evidence_route: no-file disposition differs for ' + form)
            stats = None
            status = 'no-file'
            evidence = 'no manifest file'
        else:
            if result is not None or prepared is None or prepared['vector_filename'] != filename:
                raise VectorRefusal('breadth_evidence_route: input-only route differs for ' + form)
            stats = prepared
            status = 'input-census-only'
            evidence = 'input census; no Core result judgment'
        runtime_group, runtime_route = family_runtime[family]
        if route == 'manual-oracle-before-core':
            before, core = BREADTH_MANUAL_ORDER[form]
            if runtime_route is None:
                raise VectorRefusal('breadth_runtime_evidence: manual route control missing ' + form)
            evidence += '; pre-Core oracle commit %s < Core commit %s; %s' % (before, core, runtime_route)
        elif route == 'tested-unsupported-stop':
            if runtime_route is None:
                raise VectorRefusal('breadth_runtime_evidence: stop control missing ' + form)
            evidence += '; ' + runtime_route
        report_rows.append('| `%s` | `%s` / `%s` | `%s` | %s | %s | %s | %s | %s |' % (
            form, candidate['mask'], candidate['match'], candidate['pattern'],
            ('admit ' + ', '.join(candidate['admitting_profiles']) + '; refuse ' +
             ', '.join(candidate['refusing_profiles'])) if candidate['admitting_profiles'] else
            'admit none; refuse ' + ', '.join(candidate['refusing_profiles']),
            route, ('`%s` — %s' % (filename, status)) if filename else status,
            breadth_count_text(stats, rule_names),
            '%s; %s' % (runtime_group, evidence)))

    file_rows = []
    for filename in sorted(manifest_by_name):
        result = result_by_name.get(filename)
        prepared = prepared_by_name.get(filename)
        if result is not None:
            form = result['form']
            origin = 'baseline result-judged' if form in baseline_forms else 'Phase 17 result-judged'
            source = result
        elif prepared is not None:
            form = prepared['form']
            origin = 'Phase 17 input-census-only'
            source = prepared
        else:
            raise VectorRefusal('breadth_evidence_files: unaccounted manifest file ' + filename)
        rule_counts = ', '.join('%s=%d' % (name, source['excluded'].get(name, 0))
                                for name in rule_names if source['excluded'].get(name, 0)) or 'none'
        file_rows.append('| `%s` | `%s` | %s | %d | %d | %d | %s |' % (
            filename, form, origin, source['total'], source['admitted'],
            source['total'] - source['admitted'], rule_counts))

    rule_rows = ['| %s | %d | %d | %d |' % (
        name, result_totals[name], input_totals[name], all_totals[name]) for name in rule_names]
    manual_forms = [item['form'] for item in candidates if item['planned_route'] == 'manual-oracle-before-core']
    unsupported_forms = [item['form'] for item in candidates if item['planned_route'] == 'tested-unsupported-stop']
    manifest_raw = (ROOT / DEFAULT_MANIFEST).read_bytes()
    ledger_raw = (ROOT / DEFAULT_LEDGER).read_bytes()
    breadth_raw = (ROOT / BREADTH_PATH).read_bytes()
    core_list = ', '.join('`%s`' % path for path in current_paths)
    controls_raw = control_path.read_bytes()
    evidence_sources = (
        'tools/vectors.py', 'tools/verification.py', 'tests/vector_judge.c',
        'tests/test_vectors.py', 'tests/serial_capture.c',
    )
    evidence_source_text = ', '.join('`%s` `%s`' % (
        path, sha256_hex((ROOT / path).read_bytes())) for path in evidence_sources)

    lines = [
        '# Phase 17 Integer Breadth Evidence', '', BREADTH_EVIDENCE_BEGIN, '',
        'This generated section reconciles the frozen 109-form census to the current decoder, the pinned vector manifest, the result ledger, and the required runtime-control ledger. It contains vector names and counts only; no downloaded vector records or guest programs are included.', '',
        '## Source identities', '',
        '- Frozen candidate identity: `%s`.' % document['candidate_identity_sha256'],
        '- Baseline Core: commit `%s`, SHA-256 `%s`, %d lines, %d decoder rows.' % (
            document['baseline']['core_revision'], document['baseline']['core_sha256'],
            document['baseline']['core_line_count'], document['baseline']['row_count']),
        '- Current Core inputs: %s; SHA-256 `%s`; %d lines.' % (core_list, current_digest, current_lines),
        '- Evidence implementation source SHA-256: %s.' % evidence_source_text,
        '- Pinned corpus: [`%s` at `%s`](https://github.com/%s/tree/%s); manifest bytes SHA-256 `%s`; listed-entry digest `%s` (%d listed entries).' % (
            manifest['repository'], manifest['commit'], manifest['repository'], manifest['commit'],
            sha256_hex(manifest_raw), ENTRIES_SHA256, len(manifest['files'])),
        '- Pinned full-upstream digest: `%s` across %d files.' % (
            manifest['combined_sha256'], manifest['combined_files']),
        '- Current vector result ledger bytes SHA-256 `%s` (%d result files).' % (
            sha256_hex(ledger_raw), len(ledger['files'])),
        '- Frozen inventory bytes SHA-256 `%s`.' % sha256_hex(breadth_raw),
        '- Runtime-control ledger bytes SHA-256 `%s` (%d registered controls).' % (
            sha256_hex(controls_raw), len(strict_json(control_path)['entries'])), '',
        '## Counted scope', '',
        '| Scope | Forms or files | Records | Admitted | Excluded |',
        '| --- | ---: | ---: | ---: | ---: |',
        '| Baseline result-judged forms | %d files | %d | %d | %d |' % (
            baseline_totals['files'], baseline_totals['total'], baseline_totals['admitted'], baseline_totals['excluded']),
        '| Phase 17 vector-route candidate forms | %d files | %d | %d | %d |' % (
            candidate_totals['files'], candidate_totals['total'], candidate_totals['admitted'], candidate_totals['excluded']),
        '| Phase 17 input-census-only files | %d files | %d | %d | %d |' % (
            input_totals['files'], input_totals['total'], input_totals['admitted'], input_totals['excluded']),
        '| All result-judged files | %d files | %d | %d | %d |' % (
            result_totals['files'], result_totals['total'], result_totals['admitted'], result_totals['excluded']),
        '| All manifest files, including input-only files | %d files | %d | %d | %d |' % (
            all_totals['files'], all_totals['total'], all_totals['admitted'], all_totals['excluded']), '',
        'The result-judged rows compare Core outcomes with the admitted subset. Input-census-only rows report the rule classifier and are not Core result judgments. The Phase 17 result-judged set adds 88 candidate files; 16 other candidate files retain input-only census counts. Five candidates have no manifest file: %s. The result ledger has one unjudged manifest form, `PREF`; its no-file gap is covered by the manual route and is not unresolved.' %
        ', '.join('`%s`' % item['form'] for item in no_file_candidates), '',
        '## Dispositions by family and route', '',
        '| Family | Candidates | Vector judged | Manual oracle | Unsupported stop | Latest required runtime group |',
        '| --- | ---: | ---: | ---: | ---: | --- |', *family_rows, '',
        'Across all families: 88 offline-vector judgments, 3 manual-oracle dispositions, 18 tested-unsupported stops; unresolved candidates: **0**.',
        'Manual-backed forms: %s. Unsupported forms: %s.' % (
            ', '.join('`%s`' % form for form in manual_forms),
            ', '.join('`%s`' % form for form in unsupported_forms)), '',
        '## Candidate outcomes (109)', '',
        '| Form | Mask / match | Pattern | Profiles | Final route | Vector-file status | Records and exclusions | Latest runtime and route evidence |',
        '| --- | --- | --- | --- | --- | --- | --- | --- |', *report_rows, '',
        '## Per-file outcomes (167)', '',
        '| Manifest file | Form | Route | Total | Admitted | Excluded | Nonzero exclusion-rule counts |',
        '| --- | --- | --- | ---: | ---: | ---: | --- |', *file_rows, '',
        '## Exclusion totals by named rule', '',
        '| Rule | Result-judged files | Input-only census | Combined manifest |',
        '| --- | ---: | ---: | ---: |', *rule_rows, '',
        '## Evidence limits', '',
        'This result establishes agreement only for the admitted subset of the emulator-generated SingleStepTests SH-4 corpus at the pinned revision. It does not establish Dreamcast hardware accuracy. Manual oracles and unsupported stops remain separate routes; input-census exclusions do not stand in for result judgment. The absent PREF vector file is a no-file input gap, not an unresolved form: its manual oracle and direct runtime behavior are recorded above.', '',
        BREADTH_EVIDENCE_END, ''
    ]
    return '\n'.join(lines)


def validate_breadth_evidence_text(actual, expected, current_digest, current_lines, require_final=False):
    """Compare the generated census exactly and, when present, bind the final-check appendix to this Core."""
    if not actual.startswith(expected):
        raise VectorRefusal('breadth_evidence_drift: rendered dispositions or counts differ')
    suffix = actual[len(expected):]
    if not suffix:
        if require_final:
            raise VectorRefusal('breadth_evidence_final_missing: final verification appendix is absent')
        return
    match = re.fullmatch(
        r'\n## Final verification\n\n'
        r'- Core SHA-256: `([0-9a-f]{64})`; tracked Core line count: (\d+)\.\n'
        r'- Full Release: PASS, 50 required tests; config `CMAKE_BUILD_TYPE=Release DREAMBLAST_TIER=full`; elapsed ([0-9]+\.[0-9]+) s; source SHA-256 `([0-9a-f]{64})`\.\n'
        r'- Clang sanitizer: PASS, 50 required tests; config `CMAKE_BUILD_TYPE=Debug CMAKE_C_COMPILER=clang DREAMBLAST_SANITIZERS=ON DREAMBLAST_TIER=full`; elapsed ([0-9]+\.[0-9]+) s; source SHA-256 `([0-9a-f]{64})`\.\n'
        r'- Offline result judgment: PASS, files=151 admitted=57897 excluded=17603; input-only census: files=16 admitted=4006 excluded=3994\.\n'
        r'- Final breadth evidence check on the tested Release harness: PASS; Phase 18 reserve: 50 lines; unresolved candidates: 0\.\n?',
        suffix)
    if match is None or match.group(1) != current_digest or int(match.group(2)) != current_lines or \
            match.group(4) != current_digest or match.group(6) != current_digest or \
            float(match.group(3)) <= 0 or float(match.group(5)) <= 0:
        raise VectorRefusal('breadth_evidence_drift: final verification appendix does not match this Core')


def verify_breadth_evidence_report(path, expected, current_digest, current_lines, require_final=False):
    try:
        actual = common.bounded(path, 1024 * 1024).decode('utf-8')
    except (OSError, UnicodeError, common.Refusal) as error:
        raise VectorRefusal('breadth_evidence_record: cannot read rendered evidence') from error
    validate_breadth_evidence_text(actual, expected, current_digest, current_lines, require_final=require_final)


def scene_program_refusals(rows):
    entries = []
    for index, row in enumerate(rows):
        if ('DB_ROW_SCENE' not in row['profiles'] or 'DB_ROW_PROGRAM' in row['profiles'] or
                row['op'] != 'DB_OP_SYSTEM'):
            continue
        pattern = ''.join(
            ('1' if row['match'] & (1 << (15 - bit)) else '0')
            if row['mask'] & (1 << (15 - bit)) else 'x'
            for bit in range(16))
        row_words = set(decode_row_words(row))
        labels = [form for form, form_pattern in FORMS if set(pattern_words(form_pattern)) == row_words]
        entries.append({
            'form': labels[0] if labels else 'scene-system-%04x' % row['match'],
            'pattern': pattern,
            'mask': '0x%04x' % row['mask'],
            'match': '0x%04x' % row['match'],
            'row_index': index,
            'op': row['op'],
            'admitting_profiles': ['scene'],
            'refusing_profiles': ['diagnostic', 'program'],
        })
    return entries


def action_breadth(arguments):
    stage = arguments.breadth_stage
    if stage is None:
        raise VectorRefusal('breadth_stage_required: use --breadth-stage pre-b1, B1-tracer, B2-prepared through B9-prepared or B1 through B9')
    stage_key = stage.upper()
    if stage.lower() == 'pre-b1':
        stage_key = 'PRE-B1'
    valid_stages = {'PRE-B1', 'B1-TRACER', 'B2-PREPARED', 'B3-PREPARED', 'B4-PREPARED', 'B5-PREPARED',
                    'B6-PREPARED', 'B7-PREPARED', 'B8-PREPARED', 'B9-PREPARED', *BREADTH_FAMILY_COUNTS}
    if stage_key not in valid_stages:
        raise VectorRefusal('breadth_stage_invalid: ' + stage)

    manifest = load_manifest(absolute(arguments.manifest))
    corpus = corpus_directory(arguments.corpus)
    verify_entries(corpus, manifest['files'])
    document = strict_json(absolute(BREADTH_PATH))
    candidates = validate_breadth_inventory(document, manifest)
    baseline = document['baseline']
    baseline_digest, baseline_files, baseline_contents = baseline_core(
        baseline['core_revision'], baseline['core_files'])
    if (baseline_digest != baseline['core_sha256'] or baseline_files != baseline['core_files']):
        raise VectorRefusal('breadth_baseline_identity: source digest differs')
    baseline_rows = decode_rows(baseline_contents['src/db_cpu.c'], 'baseline')
    baseline_coverage, _ = row_profile_coverage(baseline_rows, 'baseline')
    if {key: len(value) for key, value in baseline_coverage.items()} != baseline['profile_decoded_words']:
        raise VectorRefusal('breadth_baseline_identity: profile coverage differs')
    if len(baseline_rows) != baseline['row_count']:
        raise VectorRefusal('breadth_baseline_identity: row count differs')
    existing_refusals = scene_program_refusals(baseline_rows)
    if existing_refusals != document['existing_scene_program_refusals']:
        raise VectorRefusal('breadth_existing_refusal_mismatch: baseline scene refusals differ')
    existing_count, candidate_file_count = validate_breadth_census(baseline_rows, manifest, candidates)
    if candidate_file_count != 104 or len(candidates) != 109:
        raise VectorRefusal('breadth_census_count: expected 104 vector and 5 no-file candidates')

    paths = current_core_paths()
    current_digest, current_lines = current_core_digest(paths)
    current_sources = {path: (ROOT / path).read_text(encoding='utf-8') for path in paths}
    current_source = current_sources['src/db_cpu.c']
    current_rows = decode_rows(current_source, 'current')
    current_coverage, _ = row_profile_coverage(current_rows, 'current')
    budget_result = None
    if arguments.breadth_budget is not None:
        budget_result = validate_breadth_budget(absolute(arguments.breadth_budget), baseline, baseline_contents,
                                                current_sources, candidates, stage_key)
    if stage_key == 'PRE-B1':
        if paths != baseline_files or current_digest != baseline_digest or current_lines != baseline['core_line_count']:
            raise VectorRefusal('breadth_pre_b1_core_changed: expected byte-identical baseline Core')
        admitted = []
        projected = baseline['projection']['b1_b5']
        upper = projected['net_growth_lines']['high']
        reserve = baseline['projection']['phase18_reserve']
        if (baseline['core_line_count'] + upper > baseline['projection']['phase17_tripwire'] or
                baseline['core_line_count'] + upper + reserve > baseline['projection']['hard_stop'] or
                projected['projected_total_with_reserve'] != baseline['core_line_count'] + upper + reserve or
                projected['passes_hard_stop'] is not True):
            raise VectorRefusal('breadth_budget_stop: B1-B5 upper projection plus reserve does not fit')
    else:
        if current_lines + baseline['projection']['phase18_reserve'] > baseline['projection']['hard_stop']:
            raise VectorRefusal('breadth_budget_stop: 50-line Phase 18 reserve would be lost')
        if current_lines > baseline['projection']['hard_stop']:
            raise VectorRefusal('breadth_hard_stop: 2,517 Core line ceiling reached')
        if stage_key == 'B1-TRACER':
            admitted = [item for item in candidates if item['form'] == 'mov-b-disp-load-r0']
        elif stage_key == 'B2-PREPARED':
            admitted = [item for item in candidates if item['family'] == 'B1' and
                        item['admitting_profiles'] == ['program']]
        elif stage_key == 'B3-PREPARED':
            admitted = [item for item in candidates if item['family'] in ('B1', 'B2') and
                        item['admitting_profiles'] == ['program']]
        elif stage_key == 'B4-PREPARED':
            admitted = [item for item in candidates if item['family'] in ('B1', 'B2', 'B3') and
                        item['admitting_profiles'] == ['program']]
        elif stage_key == 'B5-PREPARED':
            admitted = [item for item in candidates if item['family'] in ('B1', 'B2', 'B3', 'B4') and
                        item['admitting_profiles'] == ['program']]
        elif stage_key == 'B6-PREPARED':
            admitted = [item for item in candidates if item['family'] in ('B1', 'B2', 'B3', 'B4', 'B5') and
                        item['admitting_profiles'] == ['program']]
        elif stage_key == 'B7-PREPARED':
            admitted = [item for item in candidates if item['family'] in ('B1', 'B2', 'B3', 'B4', 'B5', 'B6') and
                        item['admitting_profiles'] == ['program']]
        elif stage_key == 'B8-PREPARED':
            admitted = [item for item in candidates if item['family'] in ('B1', 'B2', 'B3', 'B4', 'B5', 'B6', 'B7') and
                        item['admitting_profiles'] == ['program']]
        elif stage_key == 'B9-PREPARED':
            admitted = [item for item in candidates if item['family'] in
                        ('B1', 'B2', 'B3', 'B4', 'B5', 'B6', 'B7', 'B8') and
                        item['admitting_profiles'] == ['program']]
        else:
            upto = int(stage_key[1:])
            admitted = [item for item in candidates if int(item['family'][1:]) <= upto]
            admitted = [item for item in admitted if item['admitting_profiles'] == ['program']]

    admitted_names = {item['form'] for item in admitted}
    for item in candidates:
        expected_admit = item['form'] in admitted_names
        expected_words = set(pattern_words(item['pattern']))
        hits = [row for row in current_rows if set(decode_row_words(row)) & expected_words]
        if expected_admit:
            exact = [row for row in hits if set(decode_row_words(row)) == expected_words]
            if (len(exact) != 1 or exact[0]['profiles'] != {'DB_ROW_PROGRAM'} or len(hits) != 1):
                raise VectorRefusal('breadth_admission_mismatch: %s stage=%s' % (item['form'], stage))
        elif hits:
            raise VectorRefusal('breadth_unexpected_admission: %s stage=%s' % (item['form'], stage))

    expected_coverage = {profile: set(words) for profile, words in baseline_coverage.items()}
    for item in admitted:
        if item['admitting_profiles'] == ['program']:
            expected_coverage['program'].update(pattern_words(item['pattern']))
    for profile in ('diagnostic', 'scene', 'program'):
        if current_coverage[profile] != expected_coverage[profile]:
            raise VectorRefusal('breadth_profile_coverage_mismatch: ' + profile)
    harness_words = harness_coverage(arguments.harness)
    current_union = set().union(*current_coverage.values())
    if harness_words != current_union:
        raise VectorRefusal('breadth_harness_coverage_mismatch: row table and judge differ')

    stage_forms = list(FORMS)
    stage_patterns = {pattern for _, pattern in stage_forms}
    for item in admitted:
        if item['planned_route'] == 'offline-vector-judgment' and item['pattern'] not in stage_patterns:
            stage_forms.append((item['form'], item['pattern']))
            stage_patterns.add(item['pattern'])
    ledger = load_ledger(absolute(arguments.ledger))
    names = [entry['name'] for entry in manifest['files']]
    check_ledger_files(ledger, names, stage_forms)
    if ledger['unjudged'] != derive_unjudged(names, stage_forms):
        raise VectorRefusal('breadth_registered_vector_mismatch: unjudged forms differ')
    b9_static_entries = validate_b9_prepared_record(absolute(B9_PREPARED_PATH), candidates, manifest, ledger)
    verify_b9_prepared_census(b9_static_entries, corpus, absolute(arguments.harness), ledger)
    check_ledger_static(ledger, b9_static_entries)
    if stage_key == 'B2-PREPARED':
        prepared_entries = validate_b2_prepared_record(absolute(B2_PREPARED_PATH), candidates, manifest, ledger)
        verify_b2_prepared_census(prepared_entries, corpus, absolute(arguments.harness), ledger)
    elif stage_key == 'B3-PREPARED':
        prepared_entries = validate_b3_prepared_record(absolute(B3_PREPARED_PATH), candidates, manifest, ledger)
        verify_b3_prepared_census(prepared_entries, corpus, absolute(arguments.harness), ledger)
    elif stage_key == 'B4-PREPARED':
        prepared_entries = validate_b4_prepared_record(absolute(B4_PREPARED_PATH), candidates, manifest, ledger)
        verify_b4_prepared_census(prepared_entries, corpus, absolute(arguments.harness), ledger)
    elif stage_key == 'B5-PREPARED':
        prepared_entries = validate_b5_prepared_record(absolute(B5_PREPARED_PATH), candidates, manifest, ledger)
        verify_b5_prepared_census(prepared_entries, corpus, absolute(arguments.harness), ledger)
    elif stage_key == 'B6-PREPARED':
        prepared_entries = validate_b6_prepared_record(absolute(B6_PREPARED_PATH), candidates, manifest, ledger)
        verify_b6_prepared_census(prepared_entries, corpus, absolute(arguments.harness), ledger)
    elif stage_key == 'B7-PREPARED':
        prepared_entries = validate_b7_prepared_record(absolute(B7_PREPARED_PATH), candidates, manifest, ledger)
        verify_b7_prepared_census(prepared_entries, corpus, absolute(arguments.harness), ledger)
    elif stage_key == 'B8-PREPARED':
        prepared_entries = validate_b8_prepared_record(absolute(B8_PREPARED_PATH), candidates, manifest, ledger)
        verify_b8_prepared_census(prepared_entries, corpus, absolute(arguments.harness), ledger)
    elif stage_key == 'B9-PREPARED':
        prepared_entries = b9_static_entries
    if arguments.breadth_evidence is not None:
        if stage_key != 'B9':
            raise VectorRefusal('breadth_evidence_stage: final evidence requires the B9 stage')
        all_prepared = []
        for family, (validate_record, verify_census, prepared_path) in BREADTH_PREPARED_AUDITS.items():
            entries = validate_record(absolute(prepared_path), candidates, manifest, ledger)
            verify_census(entries, corpus, absolute(arguments.harness), ledger)
            all_prepared.extend(entries)
        static_entries = [entry for entry in all_prepared if entry['route'] != 'offline-vector-judgment']
        check_ledger_static(ledger, static_entries)
        evidence = render_breadth_evidence(document, candidates, manifest, ledger, all_prepared,
                                           paths, current_digest, current_lines)
        verify_breadth_evidence_report(absolute(arguments.breadth_evidence), evidence,
                                       current_digest, current_lines,
                                       require_final=arguments.require_breadth_final)
        print('PASS: breadth evidence candidates=%d files=%d unresolved=0 core_lines=%d' % (
            len(candidates), len(manifest['files']), current_lines))
    elif arguments.require_breadth_final:
        raise VectorRefusal('breadth_evidence_final_missing: --require-breadth-final needs --breadth-evidence')
    print('PASS: breadth stage=%s candidates=%d existing=%d candidate_files=%d admitted=%d rows=%d words=%d lines=%d' % (
        stage, len(candidates), existing_count, candidate_file_count, len(admitted), len(current_rows),
        len(current_union), current_lines))
    if stage_key == 'PRE-B1':
        print('BUDGET: early-upper=%d reserve=%d projected-total=%d tripwire=%d hard-stop=%d' % (
            upper, reserve, baseline['projection']['b1_b5']['projected_total_with_reserve'],
            baseline['projection']['phase17_tripwire'], baseline['projection']['hard_stop']))
    if budget_result is not None:
        print('BUDGET: stage=%s measured-growth=%d implemented-forms=%d rows=%d handler-cases=%d' % (
            budget_result['measured_stage'], budget_result['current_growth'], budget_result['completed_forms'],
            budget_result['rows'], budget_result['handlers']))
        print('BUDGET: B1-density=%d/%d lines-per-form early-remaining=%d total=%d with-reserve=%d tripwire=%d hard-stop=%d PASS' % (
            budget_result['b1_growth'], budget_result['b1_forms'], budget_result['early_remaining_upper'],
            budget_result['early_total'], budget_result['early_with_reserve'], budget_result['tripwire'],
            budget_result['hard_stop']))
        print('BUDGET: raw-tail forms=%d upper=%d total=%d with-reserve=%d tripwire=%d hard-stop=%d %s' % (
            budget_result['raw_tail_forms'], budget_result['raw_tail_upper'], budget_result['raw_total'],
            budget_result['raw_with_reserve'], budget_result['tripwire'], budget_result['hard_stop'],
            'PASS' if budget_result['raw_pass'] else 'EXCEEDS'))
        print('BUDGET: retain explicit tested-unsupported stops=%s; PREF remains in scope' % ','.join(budget_result['stops']))
        print('BUDGET: after stops total=%d with-reserve=%d tripwire=%d hard-stop=%d PASS' % (
            budget_result['post_stop_total'], budget_result['post_stop_with_reserve'],
            budget_result['tripwire'], budget_result['hard_stop']))
    if stage_key == 'B2-PREPARED':
        print('PREPARED: B2 forms=%d input-census-only; Core execution is not certified' % len(prepared_entries))
    elif stage_key == 'B3-PREPARED':
        print('PREPARED: B3 forms=%d input-census-only; Core execution is not certified' % len(prepared_entries))
    elif stage_key == 'B4-PREPARED':
        print('PREPARED: B4 forms=%d input-census-only; Core execution is not certified' % len(prepared_entries))
    elif stage_key == 'B5-PREPARED':
        print('PREPARED: B5 forms=%d input-census-only; Core execution is not certified' % len(prepared_entries))
    elif stage_key == 'B6-PREPARED':
        print('PREPARED: B6 forms=%d input-census-only; Core execution is not certified' % len(prepared_entries))
    elif stage_key == 'B7-PREPARED':
        print('PREPARED: B7 forms=%d input-census-only; Core execution is not certified' % len(prepared_entries))
    elif stage_key == 'B8-PREPARED':
        vector_inputs = sum(entry['vector_filename'] is not None for entry in prepared_entries)
        print('PREPARED: B8 forms=%d vector_inputs=%d input-census-only; Core execution is not certified' % (
            len(prepared_entries), vector_inputs))
    elif stage_key == 'B9-PREPARED':
        vector_inputs = sum(entry['vector_filename'] is not None for entry in prepared_entries)
        print('PREPARED: B9 forms=%d vector_inputs=%d input-census-only; PREF manual route remains unjudged' % (
            len(prepared_entries), vector_inputs))
    return 0


def sample(words):
    return ' '.join('%04x' % word for word in sorted(words)[:3])


def check_coverage(decoded, names, unjudged, forms=FORMS, manual_forms=()):
    """Pure coverage rule: every decoded word is in exactly one manifest pattern or unjudged form; each pattern
    is wholly decoded under a result-judged or declared manual route, or wholly refused; unjudged forms derive from names."""
    derived = derive_unjudged(names, forms)
    if unjudged != derived:
        raise VectorRefusal('unjudged_mismatch: ledger lists %d, the manifest derives %d' % (len(unjudged), len(derived)))
    decoded = set(decoded)
    form_patterns = {pattern for _, pattern in forms}
    manual_patterns = {pattern for _, pattern in manual_forms}
    manifest_patterns = sorted({word_pattern(name) for name in names})
    unjudged_patterns = [entry['pattern'] for entry in unjudged]
    owners = {}
    for pattern in manifest_patterns + unjudged_patterns:
        words = set(pattern_words(pattern))
        found = len(words & decoded)
        if 0 < found < len(words):
            raise VectorRefusal('half_decoded_pattern: %s decodes %d of %d words' % (pattern, found, len(words)))
        if pattern in unjudged_patterns:
            if found == 0:
                raise VectorRefusal('unjudged_mismatch: unjudged form %s is not decoded' % pattern)
        elif pattern in form_patterns:
            if found == 0:
                raise VectorRefusal('unjudged_mismatch: judged pattern %s is refused' % pattern)
        elif pattern in manual_patterns:
            if found == 0:
                raise VectorRefusal('unjudged_mismatch: manual-route pattern %s is refused' % pattern)
        elif found:
            raise VectorRefusal('unjudged_mismatch: decoded pattern %s has no judged form' % pattern)
        for word in words:
            owners[word] = owners.get(word, 0) + 1
    unlisted = [word for word in decoded if word not in owners]
    if unlisted:
        raise VectorRefusal('unlisted_word: %d decoded word(s) match no pattern, first %s' % (len(unlisted), sample(unlisted)))
    ambiguous = [word for word in decoded if owners[word] > 1]
    if ambiguous:
        raise VectorRefusal('ambiguous_word: %d decoded word(s) match several patterns, first %s' % (len(ambiguous), sample(ambiguous)))


def load_ledger(path):
    ledger = strict_json(path)
    if not isinstance(ledger, dict) or set(ledger) != LEDGER_KEYS or ledger['schema'] != 1 or ledger['commit'] != COMMIT:
        raise VectorRefusal('invalid_manifest: ledger shape')
    names = []
    for rule in ledger['rules']:
        if (not isinstance(rule, dict) or set(rule) != {'name', 'fact', 'citation'} or
                not all(isinstance(rule[key], str) and rule[key].strip() for key in ('name', 'fact')) or
                not isinstance(rule['citation'], list) or not rule['citation']):
            raise VectorRefusal('invalid_manifest: rule entry')
        for item in rule['citation']:
            keys = {'document', 'revision', 'section', 'page'}
            if not isinstance(item, dict) or set(item) != keys or not all(
                    isinstance(item[key], str) and item[key].strip() for key in keys):
                raise VectorRefusal('invalid_manifest: rule citation')
        names.append(rule['name'])
    if len(set(names)) != len(names):
        raise VectorRefusal('invalid_manifest: duplicate rule')
    return ledger


def harness_failure(result, name):
    """Names the format reasons the harness prints before it exits with status 2."""
    found = re.search(r'reason=(bad_magic|bad_size)', result.stderr)
    if result.returncode == 2 and found:
        return VectorRefusal('%s: %s' % (found.group(1), name))
    return VectorRefusal('harness_error: exit %d for %s' % (result.returncode, name))


def run_harness(harness, path, name, census, profile=None, lane=None):
    command = [absolute(harness), '--file', path, '--name', name]
    if census:
        command.append('--census')
    if profile is not None:
        command.extend(['--only-profile', profile])
    if lane is not None:
        command.extend(['--lane', lane])
    result = common.execute(command, HARNESS_TIMEOUT)
    if result.returncode not in (0, 1):
        raise harness_failure(result, name)
    summary, rules, literal, failures = None, [], None, []
    for line in result.stdout.splitlines():
        found = FILE_LINE.match(line)
        if found:
            if summary is not None or found.group(1) != name:
                raise VectorRefusal('harness_error: summary line for ' + name)
            summary = tuple(int(found.group(i)) for i in range(2, 6))
        elif RULE_LINE.match(line):
            rules.append((RULE_LINE.match(line).group(1), int(RULE_LINE.match(line).group(2))))
        elif LITERAL_LINE.match(line):
            literal = int(LITERAL_LINE.match(line).group(1))
        elif FAIL_LINE.match(line):
            failures.append(line)
        else:
            raise VectorRefusal('harness_error: unexpected output for ' + name)
    if summary is None or literal is None:
        raise VectorRefusal('harness_error: incomplete output for ' + name)
    return {'returncode': result.returncode, 'total': summary[0], 'admitted': summary[1],
            'excluded': summary[2], 'failed': summary[3], 'rules': rules, 'literal32': literal,
            'failures': failures}


def harness_coverage(harness, lane=None):
    """The decoded words, as reported by the harness against a benign private state."""
    command = [absolute(harness), '--coverage'] + ([] if lane is None else ['--lane', lane])
    result = common.execute(command, HARNESS_TIMEOUT)
    if result.returncode != 0:
        raise harness_failure(result, 'coverage')
    words, count = set(), None
    for line in result.stdout.splitlines():
        if WORDS_LINE.match(line):
            for token in line.split()[1:]:
                if int(token, 16) in words:
                    raise VectorRefusal('harness_error: repeated word in the coverage report')
                words.add(int(token, 16))
        elif DECODED_LINE.match(line) and count is None:
            count = int(DECODED_LINE.match(line).group(1))
        else:
            raise VectorRefusal('harness_error: unexpected coverage output')
    if count is None or count != len(words):
        raise VectorRefusal('harness_error: coverage count')
    return words


def harness_controls(harness, path, name):
    """Runs the three wrong expectations on in-memory copies of one admitted load record."""
    result = common.execute([absolute(harness), '--reject-controls', '--file', path, '--name', name], HARNESS_TIMEOUT)
    if result.returncode != 0:
        raise harness_failure(result, name)
    if tuple(result.stdout.splitlines()) != CONTROL_LINES:
        raise VectorRefusal('harness_error: reject controls for ' + name)
    return CONTROL_LINES


def require_corpus(corpus):
    if not corpus.is_dir() or not any(corpus.iterdir()):
        raise VectorRefusal('missing_corpus: ' + corpus.name)


def verify_entries(corpus, entries):
    for entry in entries:
        reason = check_file(corpus, entry)
        if reason is not None:
            raise VectorRefusal('%s: %s' % (reason, entry['name']))


def checked_inputs(arguments):
    manifest = load_manifest(absolute(arguments.manifest))
    action_verify(arguments)
    return manifest


def check_ledger_static(ledger, additional_entries=()):
    """Check result-ledger sums and rule use, including any separately verified input-only evidence."""
    if not ledger['files']:
        raise VectorRefusal('empty_ledger: no judged file is listed')
    rule_names = [rule['name'] for rule in ledger['rules']]
    totals = {name: 0 for name in rule_names}
    for item in ledger['files']:
        name = str(item.get('name')) if isinstance(item, dict) else '?'
        if (not isinstance(item, dict) or set(item) != {'name', 'form', 'total', 'admitted', 'excluded'} or
                not isinstance(item['excluded'], dict) or
                any(type(item[key]) is not int or item[key] < 0 for key in ('total', 'admitted')) or
                any(type(value) is not int or value < 0 for value in item['excluded'].values())):
            raise VectorRefusal('invalid_manifest: ledger entry for ' + name)
        if set(item['excluded']) - set(rule_names):
            raise VectorRefusal('unknown_rule: ledger entry for %s names a rule the ledger does not define' % name)
        if item['admitted'] + sum(item['excluded'].values()) != item['total'] or item['total'] != RECORDS:
            raise VectorRefusal('bad_sum: admitted plus excluded differs from %d for %s' % (RECORDS, name))
        for rule, count in item['excluded'].items():
            totals[rule] += count
    for item in additional_entries:
        if item['total'] is None:
            continue
        for rule, count in item['excluded'].items():
            totals[rule] += count
    for rule, count in totals.items():
        if count == 0:
            raise VectorRefusal('unused_rule: rule %s matches no vector' % rule)


def check_result(item, result, rule_names):
    """The harness counts, rule names and rule order have to agree with one ledger entry."""
    if [name for name, _ in result['rules']] != rule_names:
        raise VectorRefusal('unknown_rule: harness and ledger rule names differ for ' + item['name'])
    reported = {name: count for name, count in result['rules'] if count}
    if (result['total'], result['admitted']) != (item['total'], item['admitted']) or reported != item['excluded']:
        raise VectorRefusal('count_drift: ' + item['name'])


def check_ledger_files(ledger, names, forms=FORMS):
    """The ledger lists exactly the files the manifest names provide for the decoded forms, in form order."""
    patterns = {word_pattern(name): name for name in names}
    expected = [(label, patterns[pattern]) for label, pattern in forms if pattern in patterns]
    if [(item.get('form'), item.get('name')) for item in ledger['files']] != expected:
        raise VectorRefusal('count_drift: ledger file list differs from the census-derived list')


def compare_ledger(ledger, manifest, results, additional_entries=()):
    """Counts, rule use, rule order and the unjudged list all have to agree with the committed ledger."""
    names = [entry['name'] for entry in manifest['files']]
    derived = derive_unjudged(names)
    if ledger['unjudged'] != derived:
        raise VectorRefusal('unjudged_mismatch: ledger lists %d, census derives %d' % (len(ledger['unjudged']), len(derived)))
    check_ledger_files(ledger, names)
    check_ledger_static(ledger, additional_entries)
    rule_names = [rule['name'] for rule in ledger['rules']]
    for item in ledger['files']:
        check_result(item, results[item['name']], rule_names)


def action_census(arguments):
    manifest = checked_inputs(arguments)
    corpus = corpus_directory(arguments.corpus)
    files = form_files(manifest)
    results, literal_total = {}, 0
    for label, name in files.items():
        if name is None:
            continue
        result = run_harness(arguments.harness, corpus / name, name, True)
        results[name] = result
        literal_total += result['literal32']
        print('FILE %s form=%s total=%d admitted=%d excluded=%d %s' % (
            name, label, result['total'], result['admitted'], result['excluded'],
            ' '.join('%s=%d' % pair for pair in result['rules'] if pair[1])))
    for label, pattern in FORMS:
        print('FORM %s pattern=%s files=%d' % (label, pattern, 0 if files[label] is None else 1))
    print('LITERAL32 total=%d' % literal_total)
    if literal_total:
        raise VectorRefusal('census_stop: a PC-relative literal address exceeds 32 bits in %d records' % literal_total)
    if arguments.print_only:
        return 0
    ledger = load_ledger(absolute(arguments.ledger))
    candidates = validate_breadth_inventory(strict_json(absolute(BREADTH_PATH)), manifest)
    b9_static_entries = validate_b9_prepared_record(absolute(B9_PREPARED_PATH), candidates, manifest, ledger)
    verify_b9_prepared_census(b9_static_entries, corpus, absolute(arguments.harness), ledger)
    compare_ledger(ledger, manifest, results, b9_static_entries)
    print('PASS: vectors census files=%d' % len(results))
    return 0


def judge_corpus(harness, corpus, manifest, ledger, forms=FORMS, only=(), decoded=None, manual_forms=(),
                 static_entries=()):
    """One judged run over a corpus directory: names, files, counts, rules, coverage and the reject controls.
    The pinned manifest check belongs to the caller; this function takes any manifest-shaped value."""
    entries = manifest['files']
    names = [entry['name'] for entry in entries]
    for name in names:
        if not name_ok(name):
            raise VectorRefusal('invalid_name: a manifest file name is not a plain vector name')
    require_corpus(corpus)
    labels = {label for label, _ in forms}
    if set(only) - labels:
        raise VectorRefusal('invalid_manifest: unknown form ' + ', '.join(sorted(set(only) - labels)))
    if ledger['unjudged'] != derive_unjudged(names, forms):
        raise VectorRefusal('unjudged_mismatch: ledger list differs from the manifest-derived list')
    check_ledger_files(ledger, names, forms)
    check_ledger_static(ledger, static_entries)
    rule_names = [rule['name'] for rule in ledger['rules']]
    by_name = {entry['name']: entry for entry in entries}
    judged = failed = 0
    for item in ledger['files']:
        if only and item['form'] not in only:
            continue
        verify_entries(corpus, [by_name[item['name']]])
        result = run_harness(harness, corpus / item['name'], item['name'], False)
        print('FILE %s form=%s total=%d admitted=%d excluded=%d failed=%d' % (
            item['name'], item['form'], result['total'], result['admitted'], result['excluded'], result['failed']))
        for line in result['failures']:
            print(line)
        check_result(item, result, rule_names)
        if result['returncode'] != 0 or result['failed'] != 0:
            failed += 1
        judged += 1
    if only and judged != len(set(only)):
        raise VectorRefusal('invalid_manifest: a requested form has no judged file')
    if failed:
        raise VectorRefusal('judge_failed: %d file(s) disagree' % failed)
    if only:
        print('PARTIAL: vectors judge files=%d coverage and reject controls not run' % judged)
        return 0
    check_coverage(harness_coverage(harness) if decoded is None else decoded, names, ledger['unjudged'], forms,
                   manual_forms=manual_forms)
    control = next((item for item in ledger['files'] if item['form'] == CONTROL_FORM), None)
    if control is None:
        raise VectorRefusal('invalid_manifest: no judged file for the reject controls')
    for line in harness_controls(harness, corpus / control['name'], control['name']):
        print(line)
    verify_entries(corpus, [by_name[control['name']]])
    admitted = sum(item['admitted'] for item in ledger['files'])
    excluded = sum(sum(item['excluded'].values()) for item in ledger['files'])
    print('PASS: integer_vectors files=%d admitted=%d excluded=%d unjudged=%d controls=3/3 rejected' % (
        judged, admitted, excluded, len(ledger['unjudged'])))
    manifest_patterns = {word_pattern(name) for name in names}
    manual_file_count = sum(pattern in manifest_patterns for _, pattern in manual_forms)
    if manual_file_count:
        print('MANUAL: vector result files=%d omitted from result judgment by declared route' % manual_file_count)
    return 0


FLOAT_TRANSFER_WORDS = frozenset(word for pattern in FLOAT_TRANSFERS for word in pattern_words(pattern))


def is_float_word(word):
    """A word the float lane owns: top nibble H'F, or one of the eight FPUL and FPSCR transfer encodings."""
    if word >> 12 == 0xF:
        return True
    return word in FLOAT_TRANSFER_WORDS


def integer_coverage(harness):
    """The harness decode set with every float word removed: the integer lane's coverage."""
    return {word for word in harness_coverage(harness) if not is_float_word(word)}


# ---- float lane --------------------------------------------------------------------------------------
# The forms the Core executes and this lane judges, as (label, word pattern). Every other form of the judged set
# stays pending until its stage judges it; the refused-by-design forms are listed with their reasons.
FLOAT_FORMS = (
    ('lds-fpscr', '0100mmmm01101010'),
    ('fmov-s-load', '1111nnnnmmmm1000'),
    ('fmov-s-store', '1111nnnnmmmm1010'),
    ('fadd', '1111nnnnmmmm0000'),
    ('fschg', '1111001111111101'),
    ('frchg', '1111101111111101'),
    ('fmov', '1111nnnnmmmm1100'),
    ('fmov-s-load-postinc', '1111nnnnmmmm1001'),
    ('fmov-s-store-predec', '1111nnnnmmmm1011'),
    ('fmov-s-load-indexed', '1111nnnnmmmm0110'),
    ('fmov-s-store-indexed', '1111nnnnmmmm0111'),
    ('pair-dr-from-dr', '1111nnn0mmm01100'),
    ('pair-dr-from-xd', '1111nnn0mmm11100'),
    ('pair-xd-from-dr', '1111nnn1mmm01100'),
    ('pair-xd-from-xd', '1111nnn1mmm11100'),
    ('pair-dr-load', '1111nnn0mmmm1000'),
    ('pair-dr-load-indexed', '1111nnn0mmmm0110'),
    ('pair-dr-load-postinc', '1111nnn0mmmm1001'),
    ('pair-xd-load', '1111nnn1mmmm1000'),
    ('pair-xd-load-indexed', '1111nnn1mmmm0110'),
    ('pair-xd-load-postinc', '1111nnn1mmmm1001'),
    ('pair-dr-store', '1111nnnnmmm01010'),
    ('pair-dr-store-indexed', '1111nnnnmmm00111'),
    ('pair-dr-store-predec', '1111nnnnmmm01011'),
    ('pair-xd-store', '1111nnnnmmm11010'),
    ('pair-xd-store-indexed', '1111nnnnmmm10111'),
    ('pair-xd-store-predec', '1111nnnnmmm11011'),
    ('lds-fpul', '0100mmmm01011010'),
    ('lds-l-fpul', '0100mmmm01010110'),
    ('sts-fpul', '0000nnnn01011010'),
    ('sts-l-fpul', '0100nnnn01010010'),
    ('lds-l-fpscr', '0100mmmm01100110'),
    ('sts-fpscr', '0000nnnn01101010'),
    ('sts-l-fpscr', '0100nnnn01100010'),
    ('fsub', '1111nnnnmmmm0001'),
    ('fmul', '1111nnnnmmmm0010'),
)
# The breadth forms by batch (label and word pattern). A batch is added to FLOAT_FORMS once its Core forms land;
# the files of the other batches stay refused with a reason until their batch is judged.
FLOAT_BREADTH_FORMS = {
    'A': (
        ('fcmp-eq', '1111nnnnmmmm0100'),
        ('fcmp-gt', '1111nnnnmmmm0101'),
        ('float', '1111nnnn00101101'),
        ('ftrc', '1111mmmm00111101'),
        ('fabs', '1111nnnn01011101'),
        ('fneg', '1111nnnn01001101'),
        ('fldi0', '1111nnnn10001101'),
        ('fldi1', '1111nnnn10011101'),
        ('flds', '1111mmmm00011101'),
        ('fsts', '1111nnnn00001101'),
    ),
    'B': (
        ('fdiv', '1111nnnnmmmm0011'),
        ('fsqrt', '1111nnnn01101101'),
    ),
    'C': (
        ('fmac', '1111nnnnmmmm1110'),
    ),
}
FLOAT_BREADTH_LANDED = ('A', 'B', 'C')
FLOAT_FORMS = FLOAT_FORMS + tuple(form for batch in FLOAT_BREADTH_LANDED for form in FLOAT_BREADTH_FORMS[batch])
FLOAT_TRANSFER_STAGE_FORMS = frozenset((
    'sts-fpul', 'sts-fpscr', 'lds-l-fpul', 'lds-fpul', 'lds-l-fpscr', 'sts-l-fpul', 'sts-l-fpscr', 'fsub', 'fmul'))
FLOAT_CONTROL_FORMS = ('fadd', 'fmov-s-load', 'ftrc', 'fcmp-gt', 'fdiv', 'fmac')
FLOAT_CONTROL_LINES = (
    ('CONTROL wrong_register rejected', 'CONTROL wrong_fpscr rejected', 'CONTROL wrong_result rejected'),
    ('CONTROL missing_access rejected', 'CONTROL extra_access rejected'),
    ('CONTROL ftrc_wrong_fpul rejected',),
    ('CONTROL fcmp_gt_wrong_t rejected',),
    ('CONTROL fdiv_wrong_fr rejected',),
    ('CONTROL fmac_wrong_fr rejected',),
)
FLOAT_LEDGER_KEYS = {'schema', 'lane', 'commit', 'core_commit', 'rules', 'judged', 'pending', 'refused'}
FLOAT_STAGES = ('moves', 'transfers')


def float_pending_stage(label):
    """The stage that will judge a pending float form: the data moves, or the transfers with FSUB and FMUL."""
    return 'transfers' if label in FLOAT_TRANSFER_STAGE_FORMS else 'moves'


def float_breadth_stage(predictions):
    """The breadth stage of the batches landed: its landed batch letters joined, as the predictions name it."""
    name = '+'.join(FLOAT_BREADTH_LANDED)
    stages = [stage for stage in predictions['breadth']['stages'] if stage['stage'] == name]
    if len(stages) != 1:
        raise VectorRefusal('invalid_manifest: no breadth stage ' + name)
    return stages[0]


def build_float_breadth_ledger(predictions, forms):
    """The breadth ledger: judged files of the Phase 19 forms and the landed batches, the files of the other
    batches refused with the batch that executes them. Built from the frozen predictions only."""
    labels = {label for label, _ in forms}
    breadth = predictions['breadth']
    judged = [{'name': item['name'], 'form': item['form'], 'total': item['total'],
               'admitted': item['admitted'], 'excluded': dict(item['excluded'])}
              for item in predictions['files'] if item['form'] in labels]
    refused = []
    for item in breadth['files']:
        if item['form'] in labels:
            judged.append({'name': item['name'], 'form': item['form'], 'total': item['total'],
                           'admitted': item['admitted'], 'excluded': dict(item['excluded'])})
        else:
            refused.append({'name': item['name'], 'form': item['form'],
                            'reason': 'not judged yet: the Core executes the %s form in batch %s, which is judged '
                                      'when that batch lands' % (item['form'].upper(), item['batch'])})
    if {item['form'] for item in judged} != labels:
        raise VectorRefusal('invalid_manifest: a judged float form has no predictions entry')
    rules = [{'name': name, 'fact': breadth['rule_facts'][name]} for name in breadth['rules']]
    return {'schema': 1, 'lane': 'float', 'commit': COMMIT, 'core_commit': breadth['breadth_core_commit'],
            'rules': rules, 'judged': judged, 'pending': [], 'refused': refused}


def build_float_ledger(predictions, forms=FLOAT_FORMS):
    """The float ledger written from the pre-recorded predictions only; no run result ever reaches it."""
    if 'breadth' in predictions:
        return build_float_breadth_ledger(predictions, forms)
    labels = {label for label, _ in forms}
    judged, pending = [], []
    for item in predictions['files']:
        if item['form'] in labels:
            judged.append({'name': item['name'], 'form': item['form'], 'total': item['total'],
                           'admitted': item['admitted'], 'excluded': dict(item['excluded'])})
        else:
            pending.append({'name': item['name'], 'form': item['form'], 'stage': float_pending_stage(item['form'])})
    if {item['form'] for item in judged} != labels:
        raise VectorRefusal('invalid_manifest: a judged float form has no predictions entry')
    refused = [{'name': item['name'], 'form': item['form'], 'reason': item['reason']}
               for item in predictions['refused_by_design_in_lane']]
    rules = [{'name': name, 'fact': predictions['rule_facts'][name]} for name in predictions['rules']]
    return {'schema': 1, 'lane': 'float', 'commit': COMMIT, 'core_commit': predictions['core_commit'],
            'rules': rules, 'judged': judged, 'pending': pending, 'refused': refused}


def action_float_ledger(arguments):
    predictions = strict_json(absolute(arguments.predictions))
    ledger = build_float_ledger(predictions)
    destination = absolute(arguments.out)
    destination.write_text(json.dumps(ledger, indent=2) + '\n', encoding='utf-8')
    print('PASS: vectors float-ledger judged=%d pending=%d refused=%d' % (
        len(ledger['judged']), len(ledger['pending']), len(ledger['refused'])))
    return 0


def load_float_ledger(path):
    ledger = strict_json(path)
    if not isinstance(ledger, dict) or set(ledger) != FLOAT_LEDGER_KEYS or ledger['schema'] != 1 or \
            ledger['lane'] != 'float' or ledger['commit'] != COMMIT:
        raise VectorRefusal('invalid_manifest: float ledger shape')
    for rule in ledger['rules']:
        if (not isinstance(rule, dict) or set(rule) != {'name', 'fact'} or
                not all(isinstance(rule[key], str) and rule[key].strip() for key in rule)):
            raise VectorRefusal('invalid_manifest: float rule entry')
    if len({rule['name'] for rule in ledger['rules']}) != len(ledger['rules']):
        raise VectorRefusal('invalid_manifest: duplicate rule')
    return ledger


def check_float_ledger(ledger, predictions, manifest, forms=FLOAT_FORMS):
    """Static agreement: the ledger is exactly what the predictions say, covers every manifest file once,
    and every rule it never uses is a declared absence. A judged file needs admitted records."""
    # Earlier files may admit nothing (an FPSCR load whose values are all refused); a breadth file may not.
    # Without a breadth key no file is a breadth file.
    breadth_names = {item['name'] for item in predictions['breadth']['files']} if 'breadth' in predictions else set()
    for item in ledger['judged']:
        if item['admitted'] == 0 and item['name'] in breadth_names:
            raise VectorRefusal('judged_without_records: %s has no admitted record and cannot be counted as judged' %
                                item['name'])
    if build_float_ledger(predictions, forms) != ledger:
        raise VectorRefusal('count_drift: float ledger differs from the predictions')
    names = [entry['name'] for entry in manifest['files']]
    listed = [item['name'] for key in ('judged', 'pending', 'refused') for item in ledger[key]]
    if len(listed) != len(set(listed)) or set(listed) != set(names):
        raise VectorRefusal('count_drift: float ledger file list differs from the manifest')
    rule_names = [rule['name'] for rule in ledger['rules']]
    totals = {name: 0 for name in rule_names}
    for item in ledger['judged']:
        if (item['admitted'] + sum(item['excluded'].values()) != item['total'] or item['total'] != RECORDS or
                set(item['excluded']) - set(rule_names)):
            raise VectorRefusal('bad_sum: admitted plus excluded differs from %d for %s' % (RECORDS, item['name']))
        for rule, count in item['excluded'].items():
            totals[rule] += count
    absent = set(predictions['unmatched_rules'])
    if 'breadth' in predictions:
        stage = float_breadth_stage(predictions)
        absent = set(stage['unmatched_rules'])
        if (len(ledger['judged']) != stage['judged_files'] or
                sum(item['admitted'] for item in ledger['judged']) != stage['admitted'] or totals != stage['excluded']):
            raise VectorRefusal('count_drift: float ledger totals differ from the breadth stage %s' % stage['stage'])
    for rule, count in totals.items():
        if count == 0 and rule not in absent:
            raise VectorRefusal('unused_rule: rule %s matches no vector' % rule)
    for item in ledger['pending']:
        if item['stage'] not in FLOAT_STAGES:
            raise VectorRefusal('invalid_manifest: pending stage for ' + item['name'])


def check_float_coverage(decoded, names, forms=FLOAT_FORMS):
    """Decoded float words against the manifest patterns: each judged pattern is wholly decoded, and no decoded
    word lies outside the judged patterns (a pending or refused form the Core already decodes is a stop)."""
    decoded = set(decoded)
    manifest_words = set()
    for name in names:
        manifest_words |= set(pattern_words(word_pattern(name)))
    judged_words = set()
    for _, pattern in forms:
        words = set(pattern_words(pattern))
        found = len(words & decoded)
        if found == 0:
            raise VectorRefusal('unjudged_mismatch: judged pattern %s is refused' % pattern)
        if found < len(words):
            raise VectorRefusal('half_decoded_pattern: %s decodes %d of %d words' % (pattern, found, len(words)))
        judged_words |= words
    unlisted = [word for word in decoded if word not in manifest_words]
    if unlisted:
        raise VectorRefusal('unlisted_word: %d decoded word(s) match no pattern, first %s' % (len(unlisted), sample(unlisted)))
    unjudged = [word for word in decoded if word not in judged_words]
    if unjudged:
        raise VectorRefusal('unjudged_mismatch: %d decoded word(s) have no judged form, first %s' % (len(unjudged), sample(unjudged)))


def check_float_closure(ledger, manifest, forms=FLOAT_FORMS, expected=None):
    """Closure rules of the float lane. Nothing is pending, a refused file is never judged, every refused file has
    a reason, and the manifest's files are accounted for once as judged files J plus in-lane refused-by-design
    files D. The pinned refused-form list and the excluded double-precision count are separate. The sums are read
    from the ledger and the manifest and must equal the pinned composition. Returns (J, D, pins, excluded)."""
    expected = (FLOAT_FILES, REFUSED_FILES, EXCLUDED_PR1) if expected is None else expected
    if ledger['pending']:
        raise VectorRefusal('closure_pending: %d file(s) are still pending, first %s' % (
            len(ledger['pending']), ledger['pending'][0]['name']))
    labels = {label for label, _ in forms}
    pins = {entry['name'] for entry in manifest['refused_files']}
    judged = [item['name'] for item in ledger['judged']]
    refused = [item['name'] for item in ledger['refused']]
    if (pins & set(judged + refused) or any(refused_form(name) for name in judged + refused) or
            any(item['form'] not in labels for item in ledger['judged']) or
            any(item['form'] in labels for item in ledger['refused'])):
        raise VectorRefusal('refused_judged: a refused file is listed as judged, or a judged file as refused')
    if any(not isinstance(item.get('reason'), str) or not item['reason'].strip() for item in ledger['refused']):
        raise VectorRefusal('refused_without_reason: a refused-by-design file has no manual reason')
    if sorted(judged + refused) != sorted(entry['name'] for entry in manifest['files']):
        raise VectorRefusal('count_drift: judged and refused files differ from the manifest files')
    composition = (len(judged) + len(refused), len(pins), manifest['excluded_pr1'])
    if composition != tuple(expected):
        raise VectorRefusal('closure_sum: files %d, refused-form pins %d, excluded %d differ from the pinned %s' % (
            composition + (tuple(expected),)))
    return len(judged), len(refused), len(pins), manifest['excluded_pr1']


def harness_float_controls(harness, path, name, expected):
    """Runs the float reject controls the harness picks from the first admitted record of one file."""
    result = common.execute([absolute(harness), '--lane', 'float', '--reject-controls', '--file', path, '--name', name],
                            HARNESS_TIMEOUT)
    if result.returncode != 0:
        raise harness_failure(result, name)
    if tuple(result.stdout.splitlines()) != expected:
        raise VectorRefusal('harness_error: float reject controls for ' + name)
    return expected


def judge_float_corpus(harness, corpus, manifest, ledger, decoded=None, forms=FLOAT_FORMS,
                       control_forms=FLOAT_CONTROL_FORMS, closure=False, expected=None):
    """One float-lane run: every manifest file is hash-checked, the judged files are run, pending and refused
    files are never counted as passed, then coverage and the reject controls. Closure mode also refuses any
    pending file and any composition that differs from the pinned one."""
    entries = manifest['files']
    names = [entry['name'] for entry in entries]
    require_corpus(corpus)
    verify_entries(corpus, entries)
    verify_entries(corpus, manifest['refused_files'])
    if closure:
        composition = check_float_closure(ledger, manifest, forms, expected)
        print('CLOSURE composition judged=%d refused_by_design=%d lane_files=%d refused_form_pins=%d '
              'excluded_double_precision=%d total=%d' % (composition[0], composition[1], composition[0] + composition[1],
                                                         composition[2], composition[3], sum(composition)))
    rule_names = [rule['name'] for rule in ledger['rules']]
    failed = 0
    for item in ledger['judged']:
        result = run_harness(harness, corpus / item['name'], item['name'], False, lane='float')
        print('FILE %s form=%s total=%d admitted=%d excluded=%d failed=%d' % (
            item['name'], item['form'], result['total'], result['admitted'], result['excluded'], result['failed']))
        for line in result['failures']:
            print(line)
        check_result(item, result, rule_names)
        if result['returncode'] != 0 or result['failed'] != 0:
            failed += 1
    if failed:
        raise VectorRefusal('judge_failed: %d file(s) disagree' % failed)
    words = harness_coverage(harness, 'float') if decoded is None else decoded
    check_float_coverage({word for word in words if is_float_word(word)}, names, forms)
    by_form = {item['form']: item for item in ledger['judged']}
    controls = 0
    for label, expected_lines in zip(control_forms, FLOAT_CONTROL_LINES):
        if label not in by_form:
            raise VectorRefusal('invalid_manifest: no judged file for the float reject controls')
        for line in harness_float_controls(harness, corpus / by_form[label]['name'], by_form[label]['name'], expected_lines):
            print(line)
        controls += len(expected_lines)
    admitted = sum(item['admitted'] for item in ledger['judged'])
    excluded = sum(sum(item['excluded'].values()) for item in ledger['judged'])
    print('PASS: float_vectors files=%d admitted=%d excluded=%d pending=%d refused=%d controls=%d/%d rejected' % (
        len(ledger['judged']), admitted, excluded, len(ledger['pending']), len(ledger['refused']), controls, controls))
    return 0


def action_judge_float(arguments):
    manifest = load_float_manifest(absolute(arguments.manifest))
    corpus = corpus_directory(arguments.corpus)
    ledger = load_float_ledger(absolute(arguments.ledger))
    check_float_ledger(ledger, strict_json(absolute(arguments.predictions)), manifest)
    return judge_float_corpus(arguments.harness, corpus, manifest, ledger, closure=arguments.closure)


def action_judge(arguments):
    if arguments.lane == 'float':
        return action_judge_float(arguments)
    manifest = checked_inputs(arguments)
    ledger = load_ledger(absolute(arguments.ledger))
    candidates = validate_breadth_inventory(strict_json(absolute(BREADTH_PATH)), manifest)
    manual_forms = [(item['form'], item['pattern']) for item in candidates
                    if item['planned_route'] == 'manual-oracle-before-core']
    b9_static_entries = validate_b9_prepared_record(absolute(B9_PREPARED_PATH), candidates, manifest, ledger)
    verify_b9_prepared_census(b9_static_entries, corpus_directory(arguments.corpus), absolute(arguments.harness), ledger)
    return judge_corpus(arguments.harness, corpus_directory(arguments.corpus), manifest, ledger,
                        only=arguments.only, manual_forms=manual_forms, static_entries=b9_static_entries,
                        decoded=integer_coverage(arguments.harness))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('fetch', 'verify', 'census', 'judge', 'breadth', 'float-ledger'))
    parser.add_argument('--bootstrap', action='store_true')
    parser.add_argument('--list-only', action='store_true')
    parser.add_argument('--corpus', default=DEFAULT_CORPUS)
    parser.add_argument('--lane', choices=('integer', 'float'), default='integer')
    parser.add_argument('--manifest', default=None)
    parser.add_argument('--ledger', default=None)
    parser.add_argument('--predictions', default=DEFAULT_FLOAT_PREDICTIONS)
    parser.add_argument('--out', default=DEFAULT_FLOAT_LEDGER)
    parser.add_argument('--harness', default=DEFAULT_HARNESS)
    parser.add_argument('--only', action='append', default=[])
    parser.add_argument('--breadth-stage')
    parser.add_argument('--breadth-budget')
    parser.add_argument('--breadth-evidence')
    parser.add_argument('--require-breadth-final', action='store_true')
    parser.add_argument('--closure', action='store_true')
    parser.add_argument('--print', dest='print_only', action='store_true')
    arguments = parser.parse_args(argv)
    if arguments.bootstrap and arguments.action != 'fetch':
        parser.error('--bootstrap belongs to fetch')
    if arguments.lane == 'float' and arguments.action == 'fetch' and not arguments.bootstrap:
        parser.error('fetch --lane float needs --bootstrap: the float files come from the full listing of the pinned commit')
    if arguments.closure and not (arguments.lane == 'float' and arguments.action == 'judge'):
        parser.error('--closure belongs to judge --lane float')
    if arguments.lane == 'float' and arguments.action not in ('fetch', 'verify', 'judge'):
        parser.error('the float lane has fetch, verify and judge only')
    if arguments.ledger is None:
        arguments.ledger = DEFAULT_FLOAT_LEDGER if arguments.lane == 'float' else DEFAULT_LEDGER
    if arguments.manifest is None:
        arguments.manifest = DEFAULT_FLOAT_MANIFEST if arguments.lane == 'float' else DEFAULT_MANIFEST
    try:
        return {'fetch': action_fetch, 'verify': action_verify, 'census': action_census,
                'judge': action_judge, 'breadth': action_breadth,
                'float-ledger': action_float_ledger}[arguments.action](arguments)
    except (VectorRefusal, common.Refusal, OSError, KeyError) as error:
        print('FAIL: ' + str(error), file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
