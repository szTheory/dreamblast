"""Generate the expected RGB565 frame from the frozen pattern spec; standard library only."""
import argparse
import hashlib
import json
from pathlib import Path
import re

MAX_SPEC_BYTES = 1024 * 1024
SCHEMA = 1
WIDTH = 320
HEIGHT = 240
STRIDE_BYTES = 640
FRAME_BYTES = 153600
FORMAT = 'RGB565 little-endian'
VRAM_OFFSET = 0
BAR_NAMES = ('white', 'yellow', 'cyan', 'green', 'magenta', 'red', 'blue', 'black')
BAR_ROWS = 30
WORD = re.compile(r'0x[0-9a-f]{4}')


def read_bounded(path, maximum=MAX_SPEC_BYTES):
    with Path(path).open('rb') as stream:
        payload = stream.read(maximum + 1)
    if len(payload) > maximum:
        raise ValueError('Input exceeds the byte bound')
    return payload


def unique_pairs(pairs):
    record = {}
    for key, value in pairs:
        if key in record:
            raise ValueError('Duplicate spec key: ' + key)
        record[key] = value
    return record


def bad_constant(value):
    raise ValueError('Non-finite spec number: ' + value)


def parse_spec(text):
    record = json.loads(text, object_pairs_hook=unique_pairs, parse_constant=bad_constant)
    if not isinstance(record, dict):
        raise ValueError('Spec must be an object')
    return record


def _integer(value):
    return isinstance(value, int) and not isinstance(value, bool)


def validate_spec(spec):
    if not isinstance(spec, dict):
        raise ValueError('Spec must be an object')
    if not _integer(spec.get('schema')) or spec.get('schema') != SCHEMA:
        raise ValueError('Unsupported spec schema')
    if not _integer(spec.get('width')) or spec.get('width') != WIDTH or \
            not _integer(spec.get('height')) or spec.get('height') != HEIGHT:
        raise ValueError('Spec dimensions differ from the declared frame mode')
    if not _integer(spec.get('stride_bytes')) or spec.get('stride_bytes') != STRIDE_BYTES:
        raise ValueError('Spec stride differs from the declared frame mode')
    if spec.get('format') != FORMAT:
        raise ValueError('Spec format differs from the declared frame mode')
    if not _integer(spec.get('frame_bytes')) or spec.get('frame_bytes') != FRAME_BYTES:
        raise ValueError('Spec frame length differs from the declared frame mode')
    if not _integer(spec.get('vram_offset')) or spec.get('vram_offset') != VRAM_OFFSET:
        raise ValueError('Spec vram offset must be zero')
    bars = spec.get('bars')
    if not isinstance(bars, list) or len(bars) != len(BAR_NAMES):
        raise ValueError('Spec must declare exactly eight bars')
    total_rows = 0
    for bar, name in zip(bars, BAR_NAMES):
        if not isinstance(bar, dict):
            raise ValueError('Spec bar must be an object')
        if bar.get('name') != name:
            raise ValueError('Spec bars are not in the locked order')
        word = bar.get('word')
        if not isinstance(word, str) or WORD.fullmatch(word) is None:
            raise ValueError('Spec bar word must be four lowercase hex digits after 0x')
        if not _integer(bar.get('rows')) or bar.get('rows') != BAR_ROWS:
            raise ValueError('Spec bar rows must be 30')
        total_rows += BAR_ROWS
    if total_rows != HEIGHT:
        raise ValueError('Spec bar rows must sum to the frame height')
    sentinel = spec.get('sentinel')
    if not isinstance(sentinel, dict):
        raise ValueError('Spec must declare a sentinel')
    if sentinel.get('written_last') is not True:
        raise ValueError('Spec sentinel must be written last')
    x = sentinel.get('x')
    y = sentinel.get('y')
    if not isinstance(x, int) or isinstance(x, bool) or not isinstance(y, int) or isinstance(y, bool):
        raise ValueError('Spec sentinel coordinates must be integers')
    if not 0 <= x < WIDTH or not 0 <= y < HEIGHT:
        raise ValueError('Spec sentinel is outside the frame')
    word = sentinel.get('word')
    if not isinstance(word, str) or WORD.fullmatch(word) is None:
        raise ValueError('Spec sentinel word must be four lowercase hex digits after 0x')
    return spec


def build_frame(spec):
    frame = bytearray()
    for bar in spec['bars']:
        row = int(bar['word'], 16).to_bytes(2, 'little') * (STRIDE_BYTES // 2)
        frame.extend(row * BAR_ROWS)
    sentinel = spec['sentinel']
    offset = sentinel['y'] * STRIDE_BYTES + sentinel['x'] * 2
    frame[offset:offset + 2] = int(sentinel['word'], 16).to_bytes(2, 'little')
    if len(frame) != FRAME_BYTES:
        raise ValueError('Generated frame length differs from the declared frame mode')
    return bytes(frame)


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--spec', required=True)
    parser.add_argument('--output', required=True)
    options = parser.parse_args(arguments)
    try:
        spec = parse_spec(read_bounded(options.spec).decode('utf-8'))
        validate_spec(spec)
        payload = build_frame(spec)
    except (OSError, UnicodeError, ValueError) as error:
        parser.error(str(error))
    output = Path(options.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(payload)
    print('Wrote {}: {} bytes sha256={}'.format(
        output, len(payload), hashlib.sha256(payload).hexdigest()))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
