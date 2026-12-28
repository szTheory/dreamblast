"""Encode original word listings without a cross-toolchain or external packages."""
from pathlib import Path
import sys

def encode(path):
    words = []
    for line in Path(path).read_text(encoding='utf-8').splitlines():
        token = line.split('#', 1)[0].strip()
        if not token:
            continue
        if len(token) != 4 or any(c not in '0123456789abcdefABCDEF' for c in token):
            raise ValueError('Expected one four-digit hexadecimal word per line')
        words.append(int(token, 16))
        if len(words) > 128:
            raise ValueError('Listing exceeds diagnostic RAM')
    if not words:
        raise ValueError('Empty listing')
    return b''.join(word.to_bytes(2, 'little') for word in words)

if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit('usage: encode_fixture.py INPUT.words OUTPUT.bin')
    Path(sys.argv[2]).write_bytes(encode(sys.argv[1]))
