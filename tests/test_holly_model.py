"""Self-test of the closed-form video schedule model (stdlib only, run as python3 -I with asserts on).

Every expected value below is derived by hand in the comment above it (pixel arithmetic written out), never produced
by running the model. The model must agree with every literal, and eight named controls prove the literals cannot be
satisfied by accident: a wrap without the extra count, a floor instead of a ceiling, swapped line fields, swapped
bits, an anchor offset of zero, a perturbed pinned table, a symmetric pair that hides a swap and a rounding with 25 in place
of 26 (invisible at 858 columns) must each be refused with their own reason. run() prints and returns the counts so the provenance suite can call it."""
import hashlib
import importlib.util
import json
from pathlib import Path

if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('spg_model', ROOT / 'tools/spg_model.py')
sm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(sm)

LOAD = 0x020C0359       # vertical count 524, horizontal count 857
PAIR_A = 0x00150104     # in line 260 (low field), out line 21 (high field)
PAIR_B = 0x00150208     # in line 520, out line 21
SYMMETRIC = 0x00640064  # in 100, out 100
LOAD_859 = 0x020C035A   # vertical count 524, horizontal field 858: 859 columns
IN, OUT = 3, 4
# Digest of the canonical event table for pairs A and B over eight frames (see canonical_table).
PINNED_TABLE_SHA256 = 'd5823273aa4847e329b75aff6ea05bff4bd3d658896a6d3686707a0eed954db2'
EXPECTED_CONTROLS = 8


class Mismatch(Exception):
    """The message is the stable reason a check or control was refused."""


# Pixel arithmetic: a line is hcount 857 + 1 = 858 pixels, a frame is (857 + 1) * (524 + 1) = 858 * 525 = 450,450
# pixels. Pixel n of an event is frame * 450,450 + line * 858. Event offset = ceil(n * 200 / 27).
#
# Pair A, frame 0 (frame start pixel 0):
#   out line 21: n = 21 * 858 = 18,018. n * 200 = 3,603,600. 3,603,600 / 27 = 133,466 remainder 18 (27 * 133,466 =
#     3,603,582). Remainder nonzero, so ceiling = 133,467.
#   in line 260: n = 260 * 858 = 223,080. n * 200 = 44,616,000. 27 * 1,652,444 = 44,615,988, remainder 12, so
#     ceiling = 1,652,445.
# Frame 1 (frame start pixel 450,450):
#   out line 21: n = 450,450 + 18,018 = 468,468. n * 200 = 93,693,600. 27 * 3,470,133 = 93,693,591, remainder 9, so
#     ceiling = 3,470,134.
#   in line 260: n = 450,450 + 223,080 = 673,530. n * 200 = 134,706,000. 27 * 4,989,111 = 134,705,997, remainder 3,
#     so ceiling = 4,989,112.
# Frame 2 (frame start pixel 900,900):
#   out line 21: n = 900,900 + 18,018 = 918,918. n * 200 = 183,783,600. 27 * 6,806,800 = 183,783,600 exactly,
#     remainder 0, so the ceiling is the quotient itself = 6,806,800.
#   in line 260: n = 900,900 + 223,080 = 1,123,980. n * 200 = 224,796,000. 27 * 8,325,777 = 224,795,979, remainder 21,
#     so ceiling = 8,325,778.
# Sorted by offset, then bit (bit 3 in, bit 4 out).
EVENTS_A = [(133467, OUT), (1652445, IN), (3470134, OUT), (4989112, IN), (6806800, OUT), (8325778, IN)]
# Pair B: the out line 21 is the same as above, so the three out events repeat. The in line is 520.
#   frame 0: n = 520 * 858 = 446,160. n * 200 = 89,232,000. 27 * 3,304,888 = 89,231,976, remainder 24, so 3,304,889.
#   frame 1: n = 450,450 + 446,160 = 896,610. n * 200 = 179,322,000. 27 * 6,641,555 = 179,321,985, remainder 15, so
#     6,641,556.
#   frame 2: n = 900,900 + 446,160 = 1,347,060. n * 200 = 269,412,000. 27 * 9,978,222 = 269,411,994, remainder 6, so
#     9,978,223.
EVENTS_B = [(133467, OUT), (3304889, IN), (3470134, OUT), (6641556, IN), (6806800, OUT), (9978223, IN)]
# Symmetric trap: in = out = 100: n = 100 * 858 = 85,800. n * 200 = 17,160,000. 27 * 635,555 = 17,159,985, remainder
# 15, so ceiling = 635,556. Both bits fall at that one offset (sorted by bit: 3 then 4).
EVENTS_SYMMETRIC_FRAME0 = [(635556, IN), (635556, OUT)]
# Later frame spot check: pair A, frame 7, out line 21: n = 7 * 450,450 + 18,018 = 3,153,150 + 18,018 = 3,171,168.
# n * 200 = 634,233,600. 27 * 23,490,133 = 634,233,591, remainder 9, so ceiling = 23,490,134.
FRAME7_OUT_A = 23490134


def literal(label, got, want, counts):
    if got != want:
        raise Mismatch('%s: got %r, hand value %r' % (label, got, want))
    counts['literals'] += 1


def canonical_table(c, frames, events_fn=None):
    """Compact JSON text of the sorted [pair, frame, bit, offset] rows of pairs A and B over frames."""
    events_fn = events_fn or sm.events
    rows = []
    for name, vint in (('A', PAIR_A), ('B', PAIR_B)):
        # Both events of a frame fall before any event of the next frame, so sorted index // 2 is the frame.
        for index, (offset, bit) in enumerate(events_fn(c, LOAD, vint, frames)):
            rows.append([name, index // 2, bit, offset])
    rows.sort()
    return json.dumps(rows, separators=(',', ':'))


def check_decode(counts):
    # 0x020C0359: low field 0x359 = 3 * 256 + 5 * 16 + 9 = 857; high field (0x020C0359 >> 16) = 0x20C = 2 * 256 +
    # 12 = 524.
    literal('split_load', sm.split_load(LOAD), (857, 524), counts)
    # 0x00150104: low field 0x104 = 256 + 4 = 260; high field 0x15 = 21. 0x00150208: low 0x208 = 512 + 8 = 520.
    literal('split_vint pair A', sm.split_vint(PAIR_A), (260, 21), counts)
    literal('split_vint pair B', sm.split_vint(PAIR_B), (520, 21), counts)
    # 0x00640064: 0x64 = 100 in both fields.
    literal('split_vint symmetric', sm.split_vint(SYMMETRIC), (100, 100), counts)
    # Pixels per line and frame: 857 + 1 = 858 and 858 * 525 = 450,450.
    c = CONSTANTS
    literal('line pixels', sm.line_pixels(c, 857), 858, counts)
    literal('frame pixels', sm.frame_pixels(c, 857, 524), 450450, counts)


def check_events(c, counts, events_fn=None):
    events_fn = events_fn or sm.events
    literal('pair A events', events_fn(c, LOAD, PAIR_A, 3), EVENTS_A, counts)
    counts['literals'] += len(EVENTS_A) - 1  # the list is six hand values, counted one each
    literal('pair B events', events_fn(c, LOAD, PAIR_B, 3), EVENTS_B, counts)
    counts['literals'] += len(EVENTS_B) - 1
    literal('symmetric frame 0', events_fn(c, LOAD, SYMMETRIC, 1), EVENTS_SYMMETRIC_FRAME0, counts)
    counts['literals'] += 1
    literal('pair A frame 7 out', events_fn(c, LOAD, PAIR_A, 8)[-2][0], FRAME7_OUT_A, counts)


def check_distances(c, counts):
    # Out line 21 to in line 520 is 520 - 21 = 499 lines = 499 * 858 = 428,142 pixels in every frame, wrap-independent.
    # Out line 21 to in line 260 is 260 - 21 = 239 lines = 239 * 858 = 205,062 pixels.
    literal('distance pixels 499 lines', 499 * sm.line_pixels(c, 857), 428142, counts)
    literal('distance pixels 239 lines', 239 * sm.line_pixels(c, 857), 205062, counts)
    # Retired distance, frame 0: 3,304,889 - 133,467 = 3,171,422 for 499 lines; 1,652,445 - 133,467 = 1,518,978 for 239
    # lines. The ceiling can move a distance by one: 428,142 * 200 / 27 = 85,628,400 / 27 = 3,171,422.2, so every frame
    # sits at 3,171,422 or 3,171,423 (frame 2: 9,978,223 - 6,806,800 = 3,171,423).
    literal('distance retired frame 0 (499)', EVENTS_B[1][0] - EVENTS_B[0][0], 3171422, counts)
    literal('distance retired frame 0 (239)', EVENTS_A[1][0] - EVENTS_A[0][0], 1518978, counts)
    literal('distance retired frame 2 (499)', EVENTS_B[5][0] - EVENTS_B[4][0], 3171423, counts)
    got = events_pair_distance(c, PAIR_B, 8)
    literal('distance retired bounds (499)', all(3171422 <= d <= 3171423 for d in got), True, counts)


def events_pair_distance(c, vint, frames):
    found = sm.events(c, LOAD, vint, frames)
    outs = [offset for offset, bit in found if bit == OUT]
    ins = [offset for offset, bit in found if bit == IN]
    return [i - o for o, i in zip(outs, ins)]


def check_status(c, counts):
    # First line boundary: pixel 858 falls at offset ceil(858 * 200 / 27) = ceil(171,600 / 27); 27 * 6,355 =
    # 171,585, remainder 15, so the boundary offset is 6,356.
    # Offset 6,355: pixel = floor(6,355 * 27 / 200) = floor(171,585 / 200) = 857; line = 857 // 858 = 0.
    # Offset 6,356: floor(171,612 / 200) = 858; line = 858 // 858 = 1.
    literal('status before anchor', sm.status_line(c, LOAD, -5), 0, counts)
    literal('status at anchor', sm.status_line(c, LOAD, 0), 0, counts)
    literal('status one before boundary', sm.status_line(c, LOAD, 6355), 0, counts)
    literal('status at boundary', sm.status_line(c, LOAD, 6356), 1, counts)
    # Frame wrap: pixel 450,450 falls at ceil(450,450 * 200 / 27) = ceil(90,090,000 / 27); 27 * 3,336,666 =
    # 90,089,982, remainder 18, so the wrap offset is 3,336,667.
    # Offset 3,336,666: floor(3,336,666 * 27 / 200) = floor(90,089,982 / 200) = 450,449; 450,449 // 858 = 524
    # (858 * 524 = 449,592, remainder 857); 524 mod 525 = 524.
    # Offset 3,336,667: floor(90,090,009 / 200) = 450,450; 450,450 // 858 = 525 (858 * 525 = 450,450); 525 mod 525 = 0.
    literal('status one before wrap', sm.status_line(c, LOAD, 3336666), 524, counts)
    literal('status at wrap', sm.status_line(c, LOAD, 3336667), 0, counts)
    # The line field and the event time coincide. Out line 21 event offset 133,467:
    # offset 133,466: floor(3,603,582 / 200) = 18,017; 18,017 // 858 = 20 (858 * 21 = 18,018 is past it) so line 20.
    # offset 133,467: floor(3,603,609 / 200) = 18,018; 18,018 // 858 = 21.
    literal('status before out event', sm.status_line(c, LOAD, 133466), 20, counts)
    literal('status at out event', sm.status_line(c, LOAD, 133467), 21, counts)
    # In line 260 event offset 1,652,445: offset 1,652,444: floor(44,615,988 / 200) = 223,079; 223,079 // 858 = 259
    # (858 * 260 = 223,080 is past it). Offset 1,652,445: floor(44,616,015 / 200) = 223,080; // 858 = 260.
    literal('status before in event', sm.status_line(c, LOAD, 1652444), 259, counts)
    literal('status at in event', sm.status_line(c, LOAD, 1652445), 260, counts)
    literal('line change equals event (out)', sm.status_line(c, LOAD, EVENTS_A[0][0]) - sm.status_line(c, LOAD, EVENTS_A[0][0] - 1), 1, counts)
    literal('line change equals event (in)', sm.status_line(c, LOAD, EVENTS_A[1][0]) - sm.status_line(c, LOAD, EVENTS_A[1][0] - 1), 1, counts)


def check_rounding(c, counts):
    # 859 columns (field 858): out line 26 is pixel n = 26 * 859 = 22,334. n * 200 = 4,466,800. 27 * 165,437 =
    # 4,466,799, remainder 1, so the ceiling is 165,438 (a rounding that adds 25 before dividing gives 165,437).
    hcount, vcount = sm.split_load(LOAD_859)
    literal('859-column split_load', (hcount, vcount), (858, 524), counts)
    literal('859-column out line 26 offset', sm.event_offset(c, hcount, vcount, 26, 0), 165438, counts)
    # At 858 columns (field 857) the line length 858 satisfies 200 * 858 = 171,600 = 27 * 6,355 + 15, so the remainder of
    # 200 * (858 * k) is 15 * k modulo 27, a multiple of 3 for every k; both roundings divide the same quotient and agree.
    # The loop below applies both roundings to every line 0..524 of frames 0..2 and counts the agreements.
    agreed = 0
    for frame in range(3):
        for line in range(525):
            if sm.event_offset(c, 857, 524, line, frame) != plus_25_offset(c, 857, 524, line, frame):
                raise Mismatch('858-column roundings differ at frame %d line %d' % (frame, line))
            agreed += 1
    literal('858-column agreements', agreed, 3 * 525, counts)


def plus_25_offset(cc, hcount, vcount, line, frame):
    # The Core divides pixels * 200 by 27 (both clocks over one megahertz), so the 25 is added to that numerator.
    pixels = frame * sm.frame_pixels(cc, hcount, vcount) + line * sm.line_pixels(cc, hcount)
    assert cc.iclk_hz % 1000000 == 0 and cc.pixel_hz % 1000000 == 0
    return (pixels * (cc.iclk_hz // 1000000) + 25) // (cc.pixel_hz // 1000000 * cc.iclk_per_retired)


def check_delivery(c, counts):
    # Level 6 beats 4 beats 2; only bits 3 and 4 (0x18) count; INTEVT 0x320, 0x360, 0x3A0 are 800, 864, 928 decimal.
    literal('irl bit 3 at level 6', sm.irl_level(0x08, 0, 0, 0x08), 6, counts)
    literal('irl bit 3 at level 4', sm.irl_level(0x08, 0, 0x08, 0), 4, counts)
    literal('irl bit 4 at level 2', sm.irl_level(0x10, 0x10, 0, 0), 2, counts)
    # Both latched: iml6 holds bit 4 only, iml4 holds bit 3 only, so the highest matching word is level 6.
    literal('irl highest wins', sm.irl_level(0x18, 0, 0x08, 0x10), 6, counts)
    literal('irl all words match', sm.irl_level(0x18, 0x18, 0x18, 0x18), 6, counts)
    # A mask for the other bit does not match; no latched source gives level 0; bit 5 (0x20) is outside the model.
    literal('irl wrong bit masked', sm.irl_level(0x08, 0x10, 0x10, 0x10), 0, counts)
    literal('irl nothing latched', sm.irl_level(0, 0x18, 0x18, 0x18), 0, counts)
    literal('irl bit 5 ignored', sm.irl_level(0x28, 0, 0, 0x20), 0, counts)
    literal('irl unmasked', sm.irl_level(0x18, 0, 0, 0), 0, counts)
    literal('intevt level 6', sm.intevt_for(6), 0x320, counts)
    literal('intevt level 4', sm.intevt_for(4), 0x360, counts)
    literal('intevt level 2', sm.intevt_for(2), 0x3A0, counts)
    literal('intevt level 0', sm.intevt_for(0), 0, counts)
    # Write-one-clear over 0x18: clearing bit 3 leaves bit 4 (0x18 AND NOT 0x08 = 0x10); clearing bit 4 leaves bit 3;
    # a written 0 keeps both; clearing both gives 0; a write with other bits set (0x28 = bit 5 and bit 3) clears only
    # bit 3 (0x18 AND NOT 0x28 = 0x10) because bit 5 is outside the two bits.
    literal('clear bit 3', sm.ist_clear(0x18, 0x08), 0x10, counts)
    literal('clear bit 4', sm.ist_clear(0x18, 0x10), 0x08, counts)
    literal('write zero keeps', sm.ist_clear(0x18, 0x00), 0x18, counts)
    literal('clear both', sm.ist_clear(0x18, 0x18), 0x00, counts)
    literal('clear with other bits', sm.ist_clear(0x18, 0x28), 0x10, counts)
    literal('clear of unset bit', sm.ist_clear(0x10, 0x08), 0x10, counts)
    # The load store retired at 100: anchor = 100 + 1; first out event = 101 + 133,467 = 133,568.
    literal('absolute anchor', sm.absolute(c, 100, 133467), 133568, counts)


def check_pin(c, counts, text=None):
    text = text or canonical_table(c, 8)
    digest = hashlib.sha256(text.encode('ascii')).hexdigest()
    if digest != PINNED_TABLE_SHA256:
        raise Mismatch('pinned event table digest changed: %s' % digest)
    counts['literals'] += 1


def refuse(name, check, counts):
    try:
        check()
    except Mismatch as error:
        print('CONTROL model-%s refused: %s' % (name, error))
        counts['controls'] += 1
        return
    raise AssertionError('control accepted: ' + name)


def controls(c, counts):
    scratch = {'literals': 0}

    # wrap-no-extra: a model that does not add one to the counts makes the line 857 pixels and the frame 857 * 524.
    refuse('wrap-no-extra', lambda: check_events(c.replace(wrap_extra=0), scratch), counts)

    # floor-not-ceiling: the same arithmetic rounded down gives 133,466 instead of the hand value 133,467.
    def floor_offset(cc, hcount, vcount, line, frame):
        pixels = frame * sm.frame_pixels(cc, hcount, vcount) + line * sm.line_pixels(cc, hcount)
        return (pixels * cc.iclk_hz) // (cc.pixel_hz * cc.iclk_per_retired)
    refuse('floor-not-ceiling', lambda: check_events(
        c, scratch, lambda cc, load, vint, frames: sm.events(cc, load, vint, frames, offset_fn=floor_offset)), counts)

    # swapped-fields: a decode that takes the high field as the in line and the low field as the out line.
    def swapped_split(value):
        return (value >> 16) & 0x3FF, value & 0x3FF
    refuse('swapped-fields', lambda: literal('split_vint pair A', swapped_split(PAIR_A), (260, 21), scratch), counts)

    # swapped-bits: the in line reported as bit 4 and the out line as bit 3.
    def swapped_bits(cc, load, vint, frames):
        return sorted((offset, 7 - bit) for offset, bit in sm.events(cc, load, vint, frames))
    refuse('swapped-bits', lambda: check_events(c, scratch, swapped_bits), counts)

    # anchor-offset-zero: with the offset zero the first absolute event is 100 + 133,467 = 133,567, not 133,568.
    refuse('anchor-offset-zero', lambda: literal('absolute anchor', sm.absolute(c.replace(anchor_offset=0), 100, 133467), 133568, scratch), counts)

    # table-hash-perturbed: one offset of the pinned table moved by one retired instruction changes the digest.
    def perturbed():
        rows = json.loads(canonical_table(c, 8))
        rows[0][3] += 1
        check_pin(c, scratch, json.dumps(rows, separators=(',', ':')))
    refuse('table-hash-perturbed', perturbed, counts)

    # symmetric-trap: with in equal to out both bits fall at one offset, and swapping the fields or the bits changes
    # nothing, so a symmetric pair can never be used as evidence against a swap.
    def symmetric():
        plain = sm.events(c, LOAD, SYMMETRIC, 3)
        swapped = sorted((offset, 7 - bit) for offset, bit in plain)
        if plain == swapped:
            raise Mismatch('symmetric pair gives the same events with the bits swapped')
    refuse('symmetric-trap', symmetric, counts)

    # ceil-plus-25: the rounding with 25 gives 165,437 at 859 columns, one instruction early, where the hand value is 165,438.
    refuse('ceil-plus-25', lambda: literal('859-column out line 26 offset', plus_25_offset(c, 858, 524, 26, 0), 165438, scratch), counts)


CONSTANTS = None


def run(table=None):
    """Run the self-test; table is an optional parsed table (the provenance suite passes a planted copy)."""
    global CONSTANTS
    CONSTANTS = sm.table_constants(table) if table is not None else sm.load_table()
    c = CONSTANTS
    counts = {'literals': 0, 'controls': 0}
    check_decode(counts)
    check_events(c, counts)
    check_distances(c, counts)
    check_status(c, counts)
    check_rounding(c, counts)
    check_delivery(c, counts)
    check_pin(c, counts)
    controls(c, counts)
    assert counts['controls'] == EXPECTED_CONTROLS, counts
    print('PASS: holly_model literals=%d controls=%d' % (counts['literals'], counts['controls']))
    return counts


def main():
    try:
        run()
    except Mismatch as error:
        print('FAIL: holly_model: %s' % error)
        raise SystemExit(1)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
