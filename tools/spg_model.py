#!/usr/bin/env python3
"""Independent closed-form model of the declared video schedule (integers only, standard library only).

The model is a checking reference, never a source of results for the Core to copy. The Core steps its events forward
one at a time; this model computes every event straight from the frame index and the line index, so the two share no
loop. Clock, wrap and anchor constants are read from the one literal table and from nothing else. All arithmetic is on
Python integers with floor division on integers; there is no host real-number arithmetic anywhere in this file.
Offsets are retired-instruction counts measured from the anchor; absolute() adds the caller's own anchor."""
import json
from pathlib import Path

DEFAULT_TABLE = Path(__file__).resolve().parent.parent.joinpath('tests', 'fixtures', 'sh4', 'holly_literals.json')
BIT_IN = 3
BIT_OUT = 4
BITS = 0x18
INTEVT = {6: 0x320, 4: 0x360, 2: 0x3A0}


class Constants:
    """The five numbers the schedule needs; replace() builds an altered copy for a control."""

    def __init__(self, pixel_hz, iclk_hz, iclk_per_retired, wrap_extra, anchor_offset):
        self.pixel_hz = pixel_hz
        self.iclk_hz = iclk_hz
        self.iclk_per_retired = iclk_per_retired
        self.wrap_extra = wrap_extra
        self.anchor_offset = anchor_offset

    def replace(self, **changes):
        values = dict(pixel_hz=self.pixel_hz, iclk_hz=self.iclk_hz, iclk_per_retired=self.iclk_per_retired,
                      wrap_extra=self.wrap_extra, anchor_offset=self.anchor_offset)
        values.update(changes)
        return Constants(**values)


def table_constants(table):
    """Read the five rows from an already parsed table; an absent row or key raises KeyError."""
    rows = {row['id']: row['value'] for row in table['literals']}
    return Constants(rows['clock-pixel-27mhz']['hz'], rows['clock-iclk-200mhz']['hz'],
                     rows['retired-is-one-iclk']['iclk_per_retired'], rows['wrap-count-plus-one']['extra'],
                     rows['anchor-load-store-plus-one']['offset'])


def load_table(path=None):
    return table_constants(json.loads(Path(path or DEFAULT_TABLE).read_text(encoding='utf-8')))


def split_load(value):
    """SPG_LOAD word: horizontal count in bits 9..0, vertical count in bits 25..16."""
    return value & 0x3FF, (value >> 16) & 0x3FF


def split_vint(value):
    """SPG_VBLANK_INT word: (in line, out line) from bits 9..0 and bits 25..16."""
    return value & 0x3FF, (value >> 16) & 0x3FF


def line_pixels(c, hcount):
    return hcount + c.wrap_extra


def frame_pixels(c, hcount, vcount):
    return (hcount + c.wrap_extra) * (vcount + c.wrap_extra)


def event_offset(c, hcount, vcount, line, frame):
    """Ceiling of pixels times Iclk hertz over pixel hertz times Iclk per retired, as an offset from the anchor."""
    pixels = frame * frame_pixels(c, hcount, vcount) + line * line_pixels(c, hcount)
    return -((-(pixels * c.iclk_hz)) // (c.pixel_hz * c.iclk_per_retired))


def events(c, load, vint, frames, offset_fn=None):
    """Sorted list of (offset, bit) over frames 0 to frames minus 1; bit 3 at the in line, bit 4 at the out line."""
    offset_fn = offset_fn or event_offset
    hcount, vcount = split_load(load)
    in_line, out_line = split_vint(vint)
    found = []
    for frame in range(frames):
        found.append((offset_fn(c, hcount, vcount, in_line, frame), BIT_IN))
        found.append((offset_fn(c, hcount, vcount, out_line, frame), BIT_OUT))
    return sorted(found)


def absolute(c, store_retired, offset):
    """Retired count of an event when the load store itself retired at store_retired."""
    return store_retired + c.anchor_offset + offset


def status_line(c, load, offset):
    """Line field of the status word at an offset from the anchor; zero up to and including the anchor."""
    if offset <= 0:
        return 0
    hcount, vcount = split_load(load)
    pixel = (offset * c.pixel_hz) // (c.iclk_hz * c.iclk_per_retired)
    return (pixel // line_pixels(c, hcount)) % (vcount + c.wrap_extra)


def irl_level(ist, iml2, iml4, iml6):
    """Level of the highest mask word that matches a latched source; only bits 3 and 4 count."""
    for level, mask in ((6, iml6), (4, iml4), (2, iml2)):
        if ist & mask & BITS:
            return level
    return 0


def intevt_for(level):
    return INTEVT.get(level, 0)


def ist_clear(ist, value):
    """Write-one-clear over bits 3 and 4; every other bit of the written word is ignored."""
    return (ist & BITS) & ~value
