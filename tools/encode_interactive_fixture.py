"""Encode the one bounded original interactive guest word array."""
import argparse
from pathlib import Path
import re

MAX_WORDS = 32768
MAX_SOURCE_BYTES = 1024 * 1024
MAX_IMAGE_BYTES = 65536
SOURCE_PATH = 'tests/test_interactive_devices.c'
KNOWN_CASES = {'case_interactive_guest_words'}
CASE_ANY_HEAD = re.compile(r'\bcase_[A-Za-z0-9_]+\s*\[\s*\]\s*=')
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
    """Extract one exact reviewed case and serialize explicit words as LE bytes."""
    if not isinstance(source, str):
        raise ValueError('Source must be UTF-8 text')
    try:
        encoded_source = source.encode('utf-8')
    except UnicodeError as error:
        raise ValueError('Source is not valid UTF-8 text') from error
    if len(encoded_source) > MAX_SOURCE_BYTES:
        raise ValueError('Source exceeds the 1 MiB byte bound')
    if case_name not in KNOWN_CASES:
        raise ValueError('Unsupported case name')
    any_declarations = list(CASE_ANY_HEAD.finditer(source))
    declarations = list(ARRAY_HEAD.finditer(source))
    arrays = list(ARRAY.finditer(source))
    if len(any_declarations) != len(declarations) or len(declarations) != len(arrays):
        raise ValueError('Malformed or unsupported case array declaration')
    cases = {}
    for match in arrays:
        name, body = match.groups()
        if name in cases:
            raise ValueError('Duplicate case name: ' + name)
        tokens = [token.strip() for token in body.split(',')]
        if tokens and not tokens[-1]:
            tokens.pop()  # A single C trailing comma is valid in an initializer.
        if not tokens or any(not token for token in tokens):
            raise ValueError('Empty or malformed word list in ' + name)
        words = []
        for token in tokens:
            word = WORD.fullmatch(token)
            if word is None:
                raise ValueError('Expected explicit UINT16_C four-digit words in ' + name)
            words.append(int(word.group(1), 16))
        if not words:
            raise ValueError('Empty word list in ' + name)
        if len(words) > MAX_WORDS:
            raise ValueError('Case exceeds 32768 words')
        cases[name] = b''.join(word.to_bytes(2, 'little') for word in words)
    if set(cases) != KNOWN_CASES:
        raise ValueError('Source case inventory differs from the reviewed original')
    payload = cases[case_name]
    if not payload or len(payload) > MAX_IMAGE_BYTES:
        raise ValueError('Encoded image is empty or exceeds the scene image bound')
    return payload


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True)
    parser.add_argument('--case', required=True)
    parser.add_argument('--output', required=True)
    options = parser.parse_args(arguments)
    if options.source != SOURCE_PATH:
        parser.error('source must be exactly ' + SOURCE_PATH)
    try:
        source = read_bounded(options.source).decode('utf-8', errors='strict')
        payload = encode_source(source, options.case)
    except (OSError, UnicodeError, ValueError) as error:
        parser.error(str(error))
    try:
        Path(options.output).write_bytes(payload)
    except OSError as error:
        parser.error('could not write encoded output: ' + str(error))
    print('Encoded {}: {} bytes'.format(options.case, len(payload)))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
