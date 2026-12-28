"""Encode only bounded original scene word arrays; standard library only."""
import argparse
from pathlib import Path
import re

MAX_WORDS = 32768
MAX_SOURCE_BYTES = 1024 * 1024
SOURCE_PATH = 'tests/test_scene_framebuffer.c'
KNOWN_CASES = {'case_two_page_guest_words', 'case_pvr_setup_words'}
ARRAY_HEAD = re.compile(r'static\s+const\s+uint16_t\s+(case_[A-Za-z0-9_]+)\s*\[\]\s*=')
ARRAY = re.compile(
    r'static\s+const\s+uint16_t\s+(case_[A-Za-z0-9_]+)\s*\[\]\s*=\s*\{([^}]*)\}\s*;',
    re.DOTALL)
WORD = re.compile(r'UINT16_C\(0x([0-9a-fA-F]{4})\)')


def read_bounded(path, maximum=MAX_SOURCE_BYTES):
    with Path(path).open('rb') as stream:
        payload = stream.read(maximum + 1)
    if len(payload) > maximum:
        raise ValueError('Input exceeds the byte bound')
    return payload


def encode_source(source, case_name):
    """Return little-endian bytes for one exact, bounded uint16_t case array."""
    if not isinstance(source, str) or len(source) > MAX_SOURCE_BYTES or len(source.encode('utf-8')) > MAX_SOURCE_BYTES:
        raise ValueError('Source is not text or exceeds the 1 MiB input bound')
    if not re.fullmatch(r'case_[A-Za-z0-9_]+', case_name):
        raise ValueError('Unsupported case name')
    declarations = list(ARRAY_HEAD.finditer(source))
    arrays = list(ARRAY.finditer(source))
    if len(declarations) != len(arrays):
        raise ValueError('Malformed or unsupported case array declaration')
    cases = {}
    for match in arrays:
        name, body = match.groups()
        if name in cases:
            raise ValueError('Duplicate case name: ' + name)
        tokens = [token.strip() for token in body.split(',')]
        if not tokens or not all(WORD.fullmatch(token) for token in tokens):
            raise ValueError('Expected explicit UINT16_C four-digit hexadecimal words in ' + name)
        if len(tokens) > MAX_WORDS:
            raise ValueError('Case exceeds 32768 words')
        cases[name] = b''.join(int(WORD.fullmatch(token).group(1), 16).to_bytes(2, 'little')
                               for token in tokens)
    if not cases:
        raise ValueError('No supported original case arrays found')
    if set(cases) != KNOWN_CASES:
        raise ValueError('Source cases do not match the reviewed scene case names')
    if case_name not in cases:
        raise ValueError('Unknown case name: ' + case_name)
    return cases[case_name]


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True)
    parser.add_argument('--case', required=True)
    parser.add_argument('--output', required=True)
    options = parser.parse_args(arguments)
    if options.source != SOURCE_PATH:
        parser.error('source must be exactly ' + SOURCE_PATH)
    source_path = Path(options.source)
    try:
        source = read_bounded(source_path).decode('utf-8')
        payload = encode_source(source, options.case)
    except (OSError, UnicodeError, ValueError) as error:
        parser.error(str(error))
    output = Path(options.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(payload)
    print('Encoded {}: {} bytes'.format(options.case, len(payload)))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
