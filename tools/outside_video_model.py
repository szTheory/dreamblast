#!/usr/bin/env python3
"""Independent expectation for the video example: the 640 by 480 16-bit memory image the program should leave.

Written from the program listing's behaviour, not from the host image: the glyph art is blitted directly, pixel by
pixel, with no packing into the 36-byte form. It reads only the literals file and the glyph art."""
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent
LITERALS = ROOT / 'tests/fixtures/sh4/outside_video_literals.json'
GLYPHS = ROOT / 'tests/fixtures/sh4/outside_video_glyphs.json'
CONTROLS = ('reversed-bit-order', 'off-by-one-character-cell', 'blank-at-287', 'ascii-minus-31',
            'coloured-ink-7fff', 'coloured-ink-7c00')


def literal(rows, name):
    return next(row['value'] for row in rows if row['id'] == name)


def render(reverse=False, shift=0, blank=None, base_offset=None, ink=None):
    rows = json.loads(LITERALS.read_text())['rows']
    art = json.loads(GLYPHS.read_text())
    width, height = literal(rows, 'screen-width'), literal(rows, 'screen-height')
    colour = literal(rows, 'ink-rgb') if ink is None else ink
    rule = literal(rows, 'index-rule')
    offset = rule['offset'] if base_offset is None else base_offset
    blank_index = literal(rows, 'blank-index') if blank is None else blank
    advance = literal(rows, 'glyph-advance')
    gw, gh = literal(rows, 'glyph-width'), literal(rows, 'glyph-height')
    screen = bytearray(literal(rows, 'background').to_bytes(2, 'little') * (width * height))
    x0, y0 = literal(rows, 'text-x'), literal(rows, 'text-y')
    for place, char in enumerate(literal(rows, 'greeting-text')):
        code = ord(char)
        index = code + offset if rule['first'] <= code <= rule['last'] else blank_index
        index += shift
        picture = art['glyphs'].get(str(index), art['decoy'])
        for y in range(gh):
            line = picture[y][::-1] if reverse else picture[y]
            for x in range(gw):
                if line[x] == '#':
                    at = 2 * ((y0 + y) * width + x0 + place * advance + x)
                    if at + 2 > len(screen):
                        raise ValueError('a glyph pixel lands past the end of the screen')
                    screen[at:at + 2] = colour.to_bytes(2, 'little')
    return bytes(screen)


def control(name):
    return {'reversed-bit-order': lambda: render(reverse=True),
            'off-by-one-character-cell': lambda: render(shift=1),
            'blank-at-287': lambda: render(blank=287),
            'ascii-minus-31': lambda: render(base_offset=-31),
            'coloured-ink-7fff': lambda: render(ink=0x7FFF),
            'coloured-ink-7c00': lambda: render(ink=0x7C00)}[name]()


def digest(data):
    return hashlib.sha256(data).hexdigest()


if __name__ == '__main__':
    print(digest(render()))
    sys.exit(0)
