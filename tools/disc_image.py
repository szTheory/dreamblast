"""Deterministic GDI test-disc generator and sector oracle; standard library only.

Written from the format facts, independent of the C parser. Nothing here reads
a real disc: every byte comes from the seed and the layout below."""
import argparse
from functools import lru_cache
import hashlib
import json
from pathlib import Path
from struct import pack, unpack
import sys

_TOOLS = Path(__file__).resolve().parent
# python3 -I does not put the script directory on sys.path; the frame guest lives beside this file.
if str(_TOOLS) not in sys.path:
    sys.path.insert(0, str(_TOOLS))

import frame_guest

VOLUME_LBA = 45000
BOOT_NAME = b'1ST_READ.BIN'
MARKER_NAME = b'MARKER.BIN'
MARKER_LBA = 45300
MARKER_FILE_BYTES = 5000
# A project-authored 32-byte area block at IP.BIN offset 0x3700 (sector 6 of the 16-sector boot
# area) records the regions the disc claims. The default names all three area letters; a narrowed
# block is the negative control for the driver's region check. This is a synthetic disc convention,
# not the genuine BIOS byte-for-byte compare, which stays owner-local.
AREA_OFFSET = 0x3700
AREA_BYTES = 32
AREA_LETTERS = ('J', 'U', 'E')
DEFAULT_AREA_REGIONS = 'JUE'
BOOT_FILE_BYTES = {'a': 5001, 'b': 6144, 'c': 3072, 'd': 3072, 'e': 17 * 2048, 'f': 2048}
NONCE_OFFSET = 0x100
# Hand-encoded SH-4 guest, 24 words then 6 literals, little-endian. It jumps once through the
# uncached alias of its own next instruction, enables serial transmit, sends the 8 bytes at
# 0x8C008100 and then the 8 bytes at 0x8C010100, and returns through the exit sentinel.
GUEST_WORDS = ('D40B 442B 0009 D10B E030 2101 D10A E008 2101 D10A D20A E308 6024 2100 4310 8BFB '
               'D208 E308 6024 2100 4310 8BFB 000B 0009')
GUEST_LITERALS = (0xAC010006, 0xFFE80008, 0xFFE80018, 0xFFE8000C, 0x8C008100, 0x8C010100)
# Fault name -> the variant that carries it. bad_sector_mode needs a 2352 track under the boot file.
FAULTS = {'missing_file': 'b', 'bad_hardware_id': 'a', 'bad_boot_name': 'b', 'empty_file': 'a',
          'large_file': 'b', 'gap_extent': 'a', 'bad_sector_mode': 'a', 'bad_volume_descriptor': 'b'}
# Variant c: a table-driven interpreter guest for the BIOS-vector calls. Offsets inside the boot file
# (loaded at 0x8C010000): the code and its five literals first, the script at 0x100, parameter blocks
# at 0x800. A script entry is eight little-endian words: flags (bit value 1 marks the last entry, bit
# value 2 means no call), r4, r5, r6, r7, the guest address of the vector word to load, the dump
# pointer and the dump length. Per entry the guest prints the selector word (r7 | r6 << 8), the result
# r0 of the call (0 when no call is made), four bytes each little-endian, then the dump bytes.
TRACER_LOAD = 0x8C010000
TRACER_SCRIPT_OFFSET = 0x100
TRACER_PARAM_OFFSET = 0x800
TRACER_CODE = (
    ('D41B', 'mov.l @(lit0),r4: r4 = alias of word 3'),
    ('442B', 'jmp @r4'),
    ('0009', 'nop (slot)'),
    ('D11B', 'mov.l @(lit1),r1: r1 = serial control register'),
    ('E030', 'mov #0x30,r0'),
    ('2101', 'mov.w r0,@r1: enable transmit'),
    ('D11A', 'mov.l @(lit2),r1: r1 = FIFO control register'),
    ('E008', 'mov #8,r0'),
    ('2101', 'mov.w r0,@r1'),
    ('D81A', 'mov.l @(lit3),r8: r8 = transmit data register'),
    ('D91A', 'mov.l @(lit4),r9: r9 = script pointer'),
    ('0E2A', 'sts pr,r14: keep the incoming return address'),
    ('6096', 'loop: mov.l @r9+,r0: flags'),
    ('6B03', 'mov r0,r11'),
    ('6496', 'mov.l @r9+,r4'),
    ('6596', 'mov.l @r9+,r5'),
    ('6696', 'mov.l @r9+,r6'),
    ('6796', 'mov.l @r9+,r7'),
    ('6296', 'mov.l @r9+,r2: address of the vector word'),
    ('6C96', 'mov.l @r9+,r12: dump pointer'),
    ('6D96', 'mov.l @r9+,r13: dump length'),
    ('EA00', 'mov #0,r10: result when no call is made'),
    ('C802', 'tst #2,r0: T = a call is wanted'),
    ('8B03', 'bf skip: no call'),
    ('6222', 'mov.l @r2,r2: the vector word'),
    ('420B', 'jsr @r2'),
    ('0009', 'nop (slot)'),
    ('6A03', 'mov r0,r10: the call result'),
    ('6363', 'skip: mov r6,r3'),
    ('4318', 'shll8 r3'),
    ('237B', 'or r7,r3: selector word'),
    ('B00F', 'bsr putw'),
    ('0009', 'nop (slot)'),
    ('63A3', 'mov r10,r3'),
    ('B00C', 'bsr putw'),
    ('0009', 'nop (slot)'),
    ('2DD8', 'tst r13,r13: T = nothing to dump'),
    ('8903', 'bt after'),
    ('60C4', 'dump: mov.b @r12+,r0'),
    ('2800', 'mov.b r0,@r8'),
    ('4D10', 'dt r13'),
    ('8BFB', 'bf dump'),
    ('60B3', 'after: mov r11,r0'),
    ('C801', 'tst #1,r0: T = not the last entry'),
    ('89DE', 'bt loop'),
    ('4E2A', 'lds r14,pr'),
    ('000B', 'rts'),
    ('0009', 'nop (slot)'),
    ('E204', 'putw: mov #4,r2'),
    ('6033', 'mov r3,r0'),
    ('2800', 'mov.b r0,@r8'),
    ('4319', 'shlr8 r3'),
    ('4210', 'dt r2'),
    ('8BFA', 'bf back to mov r3,r0'),
    ('000B', 'rts'),
    ('0009', 'nop (slot)'),
)
TRACER_LITERALS = (0xAC010006, 0xFFE80008, 0xFFE80018, 0xFFE8000C, TRACER_LOAD + TRACER_SCRIPT_OFFSET)
VECTOR_STATUS = 0x8C0000BC
STATUS_BLOCK = TRACER_LOAD + TRACER_PARAM_OFFSET
END_BYTES = b'DONE'
MODE_QUERY = STATUS_BLOCK + 0x10
MODE_RAW = STATUS_BLOCK + 0x20
MODE_USER = STATUS_BLOCK + 0x30
TOC_ARGS = STATUS_BLOCK + 0x40
USER_ARGS = STATUS_BLOCK + 0x50
RAW_ARGS = STATUS_BLOCK + 0x60
NO_RAW_ARGS = STATUS_BLOCK + 0x70
GAP_ARGS = STATUS_BLOCK + 0x80
AUDIO_ARGS = STATUS_BLOCK + 0x90
TOC_DEST = TRACER_LOAD + 0x1000
USER_DEST = TRACER_LOAD + 0x2000
RAW_DEST = TRACER_LOAD + 0x4000
# The script of the first slice: drive status through the 0xBC vector, then a terminal no-call entry.
TRACER_SCRIPT = (
    {'flags': 0, 'r4': STATUS_BLOCK, 'r5': 0, 'r6': 0, 'r7': 4, 'vector': VECTOR_STATUS,
     'dump': (STATUS_BLOCK, 8)},
    {'flags': 3, 'r4': 0, 'r5': 0, 'r6': 0xFFFFFFFF, 'r7': 0, 'vector': 0,
     'dump': (STATUS_BLOCK + 8, len(END_BYTES))},
)
SCRIPT_FIELDS = ('flags', 'r4', 'r5', 'r6', 'r7', 'vector')
FUNCTION_FIELD = 4  # index of r7 among an entry's eight words


class TraceError(Exception):
    """A serial trace that does not fit its script; args[0] is one of the named reasons."""

# Variant d: the same disc layout as variant c (a second file at MARKER_LBA), but its guest drives the G1
# register interface directly instead of the BIOS vector. The boot file is 3072 bytes, as for variant c,
# so the directory records and tracks are identical: code and literals first (172 bytes of code, five
# literals), the script at 0x100. A script entry is four little-endian words: the operation, the guest
# address of a register, a value (a stored value, or the word count of the words operation) and a tag.
# Operations: 0 store.b and 1 store.w write the low byte or half-word of the value to the address; 2 load.b
# and 3 load.w read one byte or half-word and print the tag then the value; 4 poll reads the byte at the
# address until bit 0x80 clears, then prints the tag and the settled byte; 5 words reads value half-words
# from the address and prints the tag, then the first four and last two of them (a transfer of fewer than
# six prints each once); 6 ends the guest through the exit sentinel. Values print little endian.
G1_OPS = {'store_b': 0, 'store_w': 1, 'load_b': 2, 'load_w': 3, 'poll': 4, 'words': 5, 'end': 6}
G1_CODE = (
    ('D42A', 'mov.l @(lit0),r4: r4 = alias of word 3'),
    ('442B', 'jmp @r4'),
    ('0009', 'nop (slot)'),
    ('D12A', 'mov.l @(lit1),r1: r1 = serial control register'),
    ('E030', 'mov #0x30,r0'),
    ('2101', 'mov.w r0,@r1: enable transmit'),
    ('D129', 'mov.l @(lit2),r1: r1 = FIFO control register'),
    ('E008', 'mov #8,r0'),
    ('2101', 'mov.w r0,@r1'),
    ('D829', 'mov.l @(lit3),r8: r8 = transmit data register'),
    ('D929', 'mov.l @(lit4),r9: r9 = script pointer'),
    ('0E2A', 'sts pr,r14: keep the incoming return address'),
    ('6A96', 'loop: mov.l @r9+,r10: operation'),
    ('6B96', 'mov.l @r9+,r11: register address'),
    ('6C96', 'mov.l @r9+,r12: value'),
    ('6D96', 'mov.l @r9+,r13: tag'),
    ('60A3', 'mov r10,r0'),
    ('8800', 'cmp/eq #0,r0'),
    ('890C', 'bt store.b'),
    ('8801', 'cmp/eq #1,r0'),
    ('890D', 'bt store.w'),
    ('8802', 'cmp/eq #2,r0'),
    ('890E', 'bt load.b'),
    ('8803', 'cmp/eq #3,r0'),
    ('8913', 'bt load.w'),
    ('8804', 'cmp/eq #4,r0'),
    ('8918', 'bt poll'),
    ('8805', 'cmp/eq #5,r0'),
    ('8920', 'bt words'),
    ('4E2A', 'lds r14,pr'),
    ('000B', 'rts'),
    ('0009', 'nop (slot)'),
    ('2BC0', 'store.b: mov.b r12,@r11'),
    ('AFE9', 'bra loop'),
    ('0009', 'nop (slot)'),
    ('2BC1', 'store.w: mov.w r12,@r11'),
    ('AFE6', 'bra loop'),
    ('0009', 'nop (slot)'),
    ('61B0', 'load.b: mov.b @r11,r1'),
    ('60D3', 'mov r13,r0'),
    ('2800', 'mov.b r0,@r8: the tag'),
    ('6013', 'mov r1,r0'),
    ('2800', 'mov.b r0,@r8: the byte'),
    ('AFDF', 'bra loop'),
    ('0009', 'nop (slot)'),
    ('61B1', 'load.w: mov.w @r11,r1'),
    ('60D3', 'mov r13,r0'),
    ('2800', 'mov.b r0,@r8: the tag'),
    ('B01D', 'bsr putw'),
    ('0009', 'nop (slot)'),
    ('AFD8', 'bra loop'),
    ('0009', 'nop (slot)'),
    ('61B0', 'poll: mov.b @r11,r1'),
    ('6013', 'mov r1,r0'),
    ('C880', 'tst #0x80,r0: T = not busy'),
    ('8BFB', 'bf poll'),
    ('60D3', 'mov r13,r0'),
    ('2800', 'mov.b r0,@r8: the tag'),
    ('6013', 'mov r1,r0'),
    ('2800', 'mov.b r0,@r8: the settled byte'),
    ('AFCE', 'bra loop'),
    ('0009', 'nop (slot)'),
    ('62C3', 'words: mov r12,r2: half-words left'),
    ('64C3', 'mov r12,r4'),
    ('74FC', 'add #-4,r4: r2 > r4 holds for the first four'),
    ('E303', 'mov #3,r3: 3 > r2 holds for the last two'),
    ('60D3', 'mov r13,r0'),
    ('2800', 'mov.b r0,@r8: the tag'),
    ('61B1', 'each: mov.w @r11,r1'),
    ('3247', 'cmp/gt r4,r2'),
    ('8901', 'bt show'),
    ('3327', 'cmp/gt r2,r3'),
    ('8B01', 'bf next'),
    ('B004', 'show: bsr putw'),
    ('0009', 'nop (slot)'),
    ('4210', 'next: dt r2'),
    ('8BF6', 'bf each'),
    ('AFBD', 'bra loop'),
    ('0009', 'nop (slot)'),
    ('6013', 'putw: mov r1,r0'),
    ('2800', 'mov.b r0,@r8: low byte'),
    ('4119', 'shlr8 r1'),
    ('6013', 'mov r1,r0'),
    ('2800', 'mov.b r0,@r8: high byte'),
    ('000B', 'rts'),
    ('0009', 'nop (slot)'),
)
G1_BASE = 0xA05F7000
G1_REGS = {'ALT': 0x18, 'DATA': 0x80, 'ERROR': 0x84, 'REASON': 0x88, 'COUNT_LO': 0x90,
           'COUNT_HI': 0x94, 'STATUS': 0x9C}
G1_FAD_OFFSET = 150
G1_STATUS_BYTES = {'busy': 0xD0, 'failed': 0x51, 'idle': 0x50, 'data': 0x58}


def g1_packet_words(command, flags=0, fad=0, count=0, allocation=0):
    """Six 16-bit packet words, low byte first, of a 12-byte packet (FAD and count as big-endian 24-bit)."""
    raw = bytearray(12)
    raw[0], raw[1], raw[4] = command, flags, allocation
    if fad:
        raw[2:5] = fad.to_bytes(3, 'big')
    raw[8:11] = count.to_bytes(3, 'big')
    return [raw[2 * i] | raw[2 * i + 1] << 8 for i in range(6)]


def g1_script():
    """The register script of variant d: one data read at the marker sector, then a read of the gap sector
    just before it (as GAP_ARGS does) that fails, then REQ_ERROR for the sense data."""
    entries = []
    tags = iter(range(0x41, 0x80))

    def add(op, register, value=0, name=None):
        entries.append({'op': op, 'address': G1_BASE + G1_REGS[register], 'value': value,
                        'tag': next(tags) if name else 0, 'name': name})

    def packet(words):
        add('store_b', 'STATUS', 0xA0)
        for word in words:
            add('store_w', 'DATA', word)

    gap = MARKER_LBA - 1
    add('store_b', 'COUNT_LO', 0)
    add('store_b', 'COUNT_HI', 0)
    packet(g1_packet_words(0x30, 0x20, MARKER_LBA + G1_FAD_OFFSET, 1))
    add('poll', 'ALT', name='read_status')
    add('load_b', 'REASON', name='read_reason')
    add('load_b', 'COUNT_LO', name='read_count_lo')
    add('load_b', 'COUNT_HI', name='read_count_hi')
    add('words', 'DATA', 1024, name='read_words')
    add('load_b', 'ALT', name='read_final')
    packet(g1_packet_words(0x30, 0x20, gap + G1_FAD_OFFSET, 1))
    add('poll', 'ALT', name='gap_status')
    add('load_b', 'ERROR', name='gap_error')
    add('load_b', 'REASON', name='gap_reason')
    packet(g1_packet_words(0x13, allocation=10))
    add('poll', 'ALT', name='sense_status')
    add('load_b', 'REASON', name='sense_reason')
    add('words', 'DATA', 5, name='sense_words')
    add('load_b', 'ALT', name='sense_final')
    add('end', 'ALT')
    return tuple(entries)


G1_SCRIPT = g1_script()


def g1_file(script):
    """The 3072-byte boot file of variant d: code and literals, then the script table at 0x100."""
    out = bytearray(BOOT_FILE_BYTES['d'])
    for i, (word, _) in enumerate(G1_CODE):
        out[2 * i:2 * i + 2] = int(word, 16).to_bytes(2, 'little')
    pool = 2 * len(G1_CODE)
    assert pool % 4 == 0 and pool + 4 * len(TRACER_LITERALS) <= TRACER_SCRIPT_OFFSET
    for i, value in enumerate(TRACER_LITERALS):
        out[pool + 4 * i:pool + 4 * i + 4] = value.to_bytes(4, 'little')
    if TRACER_SCRIPT_OFFSET + 16 * len(script) > len(out):
        raise ValueError('too many script entries')
    for n, entry in enumerate(script):
        for k, value in enumerate((G1_OPS[entry['op']], entry['address'], entry['value'], entry['tag'])):
            at = TRACER_SCRIPT_OFFSET + 16 * n + 4 * k
            out[at:at + 4] = value.to_bytes(4, 'little')
    return bytes(out)


def g1_words_printed(count):
    return [i for i in range(count) if i < 4 or i >= count - 2]


def g1_payload_length(entry):
    op = entry['op']
    if op == 'load_w':
        return 2
    if op == 'words':
        return 2 * len(g1_words_printed(entry['value']))
    return 1 if op in ('load_b', 'poll') else 0


class G1Model:
    """The task file as the register facts describe it, driven by the script. It reads the generator's own
    sector function and does not look at the C: a packet of twelve bytes is executed when polled, a data
    transfer hands out two bytes per DATA read, and the status byte follows the phase."""

    def __init__(self, disc):
        self.disc, self.reads = disc, []
        self.phase, self.packet, self.reply, self.at = 'idle', bytearray(), b'', 0
        self.sense = self.asc = 0

    def status(self):
        return G1_STATUS_BYTES[{'idle': 'idle', 'data': 'data', 'failed': 'failed'}.get(self.phase, 'busy')]

    def fail(self, sense, asc):
        self.sense, self.asc, self.phase = sense, asc, 'failed'

    def execute(self):
        packet = bytes(self.packet)
        if packet[0] == 0x30 and packet[1] == 0x20:
            lba = int.from_bytes(packet[2:5], 'big') - G1_FAD_OFFSET
            count = int.from_bytes(packet[8:11], 'big')
            track = self.disc.track_of(lba)
            if track is None or self.disc.track_of(lba + count - 1) is not track:
                self.fail(5, 0x21)
                return
            parts = []
            for address in range(lba, lba + count):
                self.reads.append({'lba': address, 'form': 0, 'status': 0})
                parts.append(self.disc.user_sector(address))
            self.reply, self.at, self.phase = b''.join(parts), 0, 'data'
        elif packet[0] == 0x13:
            reply = bytes((0xF0, 0, self.sense, 0, 0, 0, 0, 0, self.asc, 0))
            self.sense = self.asc = 0
            self.reply, self.at, self.phase = reply[:packet[4]], 0, 'data'
        else:
            raise ValueError('the model has no behavior for this packet')

    def store(self, register, value, width):
        if register == 'STATUS' and value == 0xA0 and self.phase in ('idle', 'failed'):
            self.phase, self.packet = 'packet', bytearray()
        elif register == 'DATA' and self.phase == 'packet':
            assert width == 2
            self.packet += value.to_bytes(2, 'little')
            if len(self.packet) == 12:
                self.phase = 'busy'

    def load(self, register, width):
        if register == 'ALT':
            return self.status()
        if register == 'REASON':
            return {'packet': 1, 'data': 2}.get(self.phase, 3)
        if register == 'ERROR':
            return (self.sense << 4 | (4 if self.sense == 5 else 0)) if self.phase == 'failed' else 0
        if register in ('COUNT_LO', 'COUNT_HI'):
            left = len(self.reply) - self.at if self.phase == 'data' else 0
            return left & 0xFF if register == 'COUNT_LO' else left >> 8
        assert register == 'DATA' and width == 2 and self.phase == 'data'
        word = int.from_bytes(self.reply[self.at:self.at + 2], 'little')
        self.at += 2
        if self.at >= len(self.reply):
            self.phase = 'idle'
        return word

    def poll(self):
        if self.phase == 'busy':
            self.execute()
        return self.status()


def g1_expected_trace(disc, script):
    """Serial bytes and reader calls the guest of variant d must produce, from the register model."""
    model, trace = G1Model(disc), bytearray()
    names = {G1_BASE + offset: name for name, offset in G1_REGS.items()}
    for entry in script:
        op, register = entry['op'], names[entry['address']]
        if op in ('store_b', 'store_w'):
            model.store(register, entry['value'], 1 if op == 'store_b' else 2)
        elif op == 'poll':
            trace += bytes((entry['tag'], model.poll()))
        elif op == 'load_b':
            trace += bytes((entry['tag'], model.load(register, 1)))
        elif op == 'load_w':
            trace += bytes((entry['tag'],)) + model.load(register, 2).to_bytes(2, 'little')
        elif op == 'words':
            words = [model.load(register, 2) for _ in range(entry['value'])]
            trace += bytes((entry['tag'],)) + b''.join(words[i].to_bytes(2, 'little')
                                                       for i in g1_words_printed(entry['value']))
    assert len(trace) < 3500
    return bytes(trace), model.reads


def parse_g1_trace(trace, script):
    """Splits a serial trace along the script: one (name, payload) per printing entry, or TraceError."""
    at, found = 0, []
    for entry in script:
        length = g1_payload_length(entry)
        if not entry['name']:
            continue
        if at + 1 + length > len(trace):
            raise TraceError('truncated')
        if trace[at] != entry['tag']:
            raise TraceError('tag_mismatch')
        found.append((entry['name'], bytes(trace[at + 1:at + 1 + length])))
        at += 1 + length
    if at != len(trace):
        raise TraceError('trailing_bytes')
    return found

LARGE_FILE_BYTES = 4161537
GAP_EXTENT_LBA = 45100
BAD_MODE_LBA = 45201


def guest_code():
    code = b''.join(int(word, 16).to_bytes(2, 'little') for word in GUEST_WORDS.split())
    return code + b''.join(value.to_bytes(4, 'little') for value in GUEST_LITERALS)


def selector_of(entry):
    return (entry['r7'] | (entry['r6'] << 8)) & 0xFFFFFFFF


@lru_cache(maxsize=1)
def abi_constants():
    path = Path(__file__).resolve().parent.parent / 'tests' / 'fixtures' / 'disc' / 'gd_abi.json'
    return {name: record['value'] for name, record in json.loads(path.read_text())['constants'].items()}


def call_entry(function, r4=0, r5=0, dump=(0, 0), **annotations):
    return {'flags': 0, 'r4': r4, 'r5': r5, 'r6': 0, 'r7': function, 'vector': VECTOR_STATUS,
            'dump': dump, **annotations}


def dump_entry(pointer, length, **annotations):
    return {'flags': 3 if annotations.get('marker') else 2, 'r4': 0, 'r5': 0, 'r6': 0xFFFFFFFF,
            'r7': 0, 'vector': 0, 'dump': (pointer, length), **annotations}


def check_entry(request, **annotations):
    return call_entry(1, request, STATUS_BLOCK, (STATUS_BLOCK, 16), **annotations)


def request_entries(command, params, request, **annotations):
    return (call_entry(0, command, params), call_entry(2), check_entry(request, **annotations))


SCRIPT = (
    call_entry(3),
    call_entry(4, STATUS_BLOCK, dump=(STATUS_BLOCK, 8)),
    call_entry(10, MODE_QUERY, dump=(MODE_QUERY, 16)),
    call_entry(10, MODE_RAW), call_entry(10, MODE_USER),
    *request_entries(24, 0, 1),
    call_entry(0, 19, TOC_ARGS), check_entry(2), call_entry(2), check_entry(2), check_entry(2),
    dump_entry(TOC_DEST, 408, toc=True),
    *request_entries(16, USER_ARGS, 3),
    dump_entry(USER_DEST, 16),
    dump_entry(USER_DEST + 2040, 16),
    dump_entry(USER_DEST + 4088, 16),
    call_entry(10, MODE_RAW),
    *request_entries(16, RAW_ARGS, 4),
    dump_entry(RAW_DEST, 24),
    *request_entries(16, NO_RAW_ARGS, 5, refused='ERROR_NO_RAW'),
    dump_entry(RAW_DEST, 24, preserved=True),
    call_entry(10, MODE_USER),
    *request_entries(16, GAP_ARGS, 6, refused='ERROR_RANGE'),
    dump_entry(USER_DEST, 16, preserved=True),
    *request_entries(16, AUDIO_ARGS, 7, refused='ERROR_NOT_DATA'),
    dump_entry(USER_DEST, 16, preserved=True),
    call_entry(0, 24), call_entry(0, 24), call_entry(2), check_entry(8),
    dump_entry(USER_DEST, 16, marker=True),
)


def parameter_blocks():
    return {
        STATUS_BLOCK: b'\xaa' * 8 + END_BYTES,
        MODE_QUERY: pack('<4I', 1, 0, 0, 0),
        MODE_RAW: pack('<4I', 0, 0x1000, 0, 2352),
        MODE_USER: pack('<4I', 0, 0x2000, 0, 2048),
        TOC_ARGS: pack('<2I', 1, TOC_DEST),
        USER_ARGS: pack('<4I', MARKER_LBA + 150, 3, USER_DEST, 0),
        RAW_ARGS: pack('<4I', MARKER_LBA + 150, 1, RAW_DEST, 0),
        NO_RAW_ARGS: pack('<4I', VOLUME_LBA + 150, 1, RAW_DEST, 0),
        GAP_ARGS: pack('<4I', MARKER_LBA - 1 + 150, 1, USER_DEST, 0),
        AUDIO_ARGS: pack('<4I', 45040 + 150, 1, USER_DEST, 0),
    }


def tracer_file(script, patch=None):
    """The 3072-byte boot file of variant c: code and literals, the script table, the parameter blocks."""
    out = bytearray(BOOT_FILE_BYTES['c'])
    for i, (word, _) in enumerate(TRACER_CODE):
        out[2 * i:2 * i + 2] = int(word, 16).to_bytes(2, 'little')
    pool = 2 * len(TRACER_CODE)
    for i, value in enumerate(TRACER_LITERALS):
        out[pool + 4 * i:pool + 4 * i + 4] = value.to_bytes(4, 'little')
    if TRACER_SCRIPT_OFFSET + 32 * len(script) > TRACER_PARAM_OFFSET:
        raise ValueError('too many script entries')
    for n, entry in enumerate(script):
        words = [entry[f] for f in SCRIPT_FIELDS] + list(entry['dump'])
        for k, value in enumerate(words):
            at = TRACER_SCRIPT_OFFSET + 32 * n + 4 * k
            out[at:at + 4] = value.to_bytes(4, 'little')
    for pointer, data in parameter_blocks().items():
        offset = pointer - TRACER_LOAD
        out[offset:offset + len(data)] = data
    if patch == 'unsupported_function':
        at = TRACER_SCRIPT_OFFSET + 4 * FUNCTION_FIELD
        out[at:at + 4] = (5).to_bytes(4, 'little')
    elif patch == 'unsupported_vector':
        at = TRACER_SCRIPT_OFFSET + 4 * SCRIPT_FIELDS.index('vector')
        out[at:at + 4] = (0x8C0000B0).to_bytes(4, 'little')
    elif patch is not None:
        raise ValueError('unknown patch')
    return bytes(out)


def toc_bytes(disc, area):
    """Serialize the TOC from fixture geometry and the declared layout."""
    abi = abi_constants()
    tracks = [track for track in disc.table() if (track[1] >= abi['HIGH_AREA_START']) == bool(area)]
    entries = [abi['CHECK_FAILED']] * abi['TOC_WORDS']

    def flags(track):
        control = abi['TOC_DATA_CONTROL'] if track[3] == 4 else 0
        return (control << abi['TOC_CONTROL_SHIFT']) | (abi['TOC_ADDRESS'] << abi['TOC_ADDRESS_SHIFT'])

    for track in tracks:
        entries[track[0] - 1] = flags(track) | (track[1] + abi['FAD_OFFSET'])
    if tracks:
        first, last = tracks[0], tracks[-1]
        entries[abi['TOC_FIRST']] = flags(first) | (first[0] << abi['TOC_NUMBER_SHIFT'])
        entries[abi['TOC_LAST']] = flags(last) | (last[0] << abi['TOC_NUMBER_SHIFT'])
        entries[abi['TOC_LEADOUT']] = flags(last) | (last[1] + last[2] + abi['FAD_OFFSET'])
    return pack('<%dI' % len(entries), *entries)


class TraceModel:
    """Fixture-side model of the calls used by the generated guest."""

    def __init__(self, disc):
        self.disc = disc
        self.abi = abi_constants()
        self.ram = bytearray(0x5000)
        for pointer, data in parameter_blocks().items():
            self.write(pointer, data)
        self.reads = []
        self.request = None
        self.ready = False
        self.next_id = 1
        self.mode = (self.abi['MODE_DATA'], self.abi['TRACK_DEFAULT'], 2048)

    def write(self, pointer, data):
        offset = pointer - TRACER_LOAD
        assert 0 <= offset <= len(self.ram) - len(data)
        self.ram[offset:offset + len(data)] = data

    def window(self, pointer, length):
        if length == 0:
            return b''
        offset = pointer - TRACER_LOAD
        assert 0 <= offset <= len(self.ram) - length
        return self.ram[offset:offset + length]

    def execute(self, command, params):
        a = self.abi
        if command == a['INIT_COMMAND']:
            return 0, 0
        if command == a['GETTOC2']:
            area, destination = params
            result = toc_bytes(self.disc, area)
        else:
            fad, count, destination, is_test = params
            lba = fad - a['FAD_OFFSET']
            if is_test:
                return a['ERROR_COMMAND'], 0
            track = self.disc.track_of(lba)
            if not 1 <= count <= a['MAX_SECTORS'] or track is None or self.disc.track_of(lba + count - 1) != track:
                return a['ERROR_RANGE'], 0
            if track['type'] != 4:
                return a['ERROR_NOT_DATA'], 0
            size = self.mode[2]
            form = int(size == 2352)
            parts = []
            for address in range(lba, lba + count):
                status = self.disc.status(address, size)
                status_code = {'ok': 0, 'out_of_range': 2, 'not_data': 3, 'no_raw': 4}[status]
                self.reads.append({'lba': address, 'form': form, 'status': status_code})
                if status != 'ok':
                    return a['ERROR_' + ('RANGE' if status == 'out_of_range' else status.upper())], 0
                parts.append(self.disc.raw_sector(address) if form else self.disc.user_sector(address))
            result = b''.join(parts)
        self.write(destination, result)
        return 0, len(result)

    def call(self, entry):
        if entry['flags'] & 2:
            return 0
        a = self.abi
        fn, r4, r5 = entry['r7'], entry['r4'], entry['r5']
        if entry['vector'] != (0x8C000000 | a['VECTOR']) or entry['r6'] != a['SUPER']:
            raise ValueError('the model accepts only the declared GD-ROM calls')
        if fn == a['INIT']:
            self.ready, self.next_id, self.request = True, 1, None
            self.mode = (a['MODE_DATA'], a['TRACK_DEFAULT'], 2048)
        elif fn == a['DRIVE_STATUS']:
            self.write(r4, pack('<2I', a['STANDBY'], a['DISC_TYPE']))
        elif fn == a['SECTOR_MODE']:
            operation, *mode = unpack('<4I', self.window(r4, 16))
            if operation == a['MODE_GET']:
                self.write(r4 + 4, pack('<3I', *self.mode))
            else:
                assert operation == a['MODE_SET']
                self.mode = tuple(mode)
        elif fn == a['SEND']:
            if not self.ready or self.request is not None:
                return 0
            length = {a['GETTOC2']: 2, a['PIO_READ']: 4, a['INIT_COMMAND']: 0}[r4]
            params = unpack('<%dI' % length, self.window(r5, length * 4))
            self.request = (self.next_id, r4, params, None)
            self.next_id += 1
            return self.request[0]
        elif fn == a['SERVER']:
            if self.request is not None and self.request[3] is None:
                request_id, command, params, _ = self.request
                self.request = (request_id, command, params, self.execute(command, params))
        elif fn == a['CHECK']:
            error = size = 0
            result = a['CHECK_NOT_FOUND']
            if self.request is not None and r4 == self.request[0]:
                result = a['CHECK_PROCESSING']
                if self.request[3] is not None:
                    error, size = self.request[3]
                    self.request = None
                    result = a['CHECK_FAILED'] if error else a['CHECK_COMPLETED']
            self.write(r5, pack('<4I', error, 0, size, 0))
            return result
        else:
            raise ValueError('the model has no behavior for this call')
        return 0


def expected_trace(disc, script):
    """Compute bytes and reader calls from fixture data and the declared ABI."""
    model = TraceModel(disc)
    trace = bytearray()
    for entry in script:
        trace += pack('<2I', selector_of(entry), model.call(entry))
        trace += model.window(*entry['dump'])
    assert len(trace) < 3500
    return bytes(trace), model.reads


def parse_trace(trace, script):
    """Splits a serial trace along the script: one (selector, result, dump) per entry, or TraceError."""
    at, found = 0, []
    for entry in script:
        pointer, length = entry['dump']
        if entry.get('marker') and length != 16:
            raise TraceError('bad_marker_length')
        if at + 8 + length > len(trace):
            raise TraceError('truncated')
        selector = int.from_bytes(trace[at:at + 4], 'little')
        if selector != selector_of(entry):
            raise TraceError('selector_mismatch')
        found.append((selector, int.from_bytes(trace[at + 4:at + 8], 'little'), trace[at + 8:at + 8 + length]))
        at += 8 + length
    if at != len(trace):
        raise TraceError('trailing_bytes')
    return found


def payload_byte(track, lba, offset):
    """Non-structural payload: a function of the track, the sector address and the offset."""
    return (track * 37 + lba * 11 + (lba >> 8) * 5 + offset * 3 + (offset >> 8) * 7) & 0xff


def filler(track, lba, length=2048):
    return bytearray(payload_byte(track, lba, i) for i in range(length))


def marker_for(seed):
    digest = hashlib.sha256(b'dreamblast-disc-marker:' + str(seed).encode()).digest()
    return digest[:16]


def msf(lba):
    frames = lba + 150
    parts = (frames // 4500, (frames // 75) % 60, frames % 75)
    return bytes(((p // 10) << 4) | (p % 10) for p in parts)


def wrap_raw(lba, user, mode=b'\x01'):
    """The stored 2352-byte form of one data sector: sync, header, mode byte, user bytes, 288 pad bytes."""
    return b'\x00' + b'\xff' * 10 + b'\x00' + msf(lba) + mode + user + bytes(288)


def record(name, extent, size, flags, system_use=0):
    length = 33 + len(name)
    length += length % 2
    length += system_use
    out = bytearray(length)
    out[0] = length
    out[2:6] = extent.to_bytes(4, 'little')
    out[6:10] = extent.to_bytes(4, 'big')
    out[10:14] = size.to_bytes(4, 'little')
    out[14:18] = size.to_bytes(4, 'big')
    out[18:25] = bytes((126, 12, 15, 0, 0, 0, 0))
    out[25] = flags
    out[28:30] = (1).to_bytes(2, 'little')
    out[30:32] = (1).to_bytes(2, 'big')
    out[32] = len(name)
    out[33:33 + len(name)] = name
    for i in range(33 + len(name) + (len(name) + 1) % 2, length):
        out[i] = 0xa5
    return bytes(out)


class Disc:
    def __init__(self, seed, variant, fault, patch=None, area_regions=DEFAULT_AREA_REGIONS,
                 frame='positive'):
        self.seed, self.variant, self.fault, self.patch = seed, variant, fault, patch
        self.area_regions = area_regions
        self.frame = frame
        self.marker = marker_for(seed)
        self.tracks = []
        self._user = {}
        self._bad_mode = set()
        self._build()

    def _add(self, number, start, kind, size, count, name):
        self.tracks.append({'number': number, 'start': start, 'type': kind, 'sector_size': size,
                            'count': count, 'name': name})

    def _build(self):
        b = self.variant == 'b'
        fault = self.fault
        sizes = {1: 2048 if b else 2352, 3: 2352 if b else 2048, 5: 2048 if b else 2352}
        file_bytes = BOOT_FILE_BYTES[self.variant]
        boot_file = bytearray(file_bytes)
        for i in range(file_bytes):
            boot_file[i] = payload_byte(5, 45200 + i // 2048, i % 2048)
        if self.variant == 'c':
            boot_file = bytearray(tracer_file(SCRIPT, self.patch))
        elif self.variant == 'd':
            boot_file = bytearray(g1_file(G1_SCRIPT))
        elif self.variant == 'f':
            boot_file[0:2] = b'\xff\xff'  # the loaded 1ST_READ.BIN's first word is the terminal
        else:
            code = guest_code()
            boot_file[:len(code)] = code
            boot_file[NONCE_OFFSET:NONCE_OFFSET + 8] = self.marker[8:]
        self.boot_file = bytes(boot_file)
        assert len(self.boot_file) == file_bytes, 'boot file size must match its variant'
        boot = bytearray()
        for sector in range(16):
            boot += filler(3, VOLUME_LBA + sector)
        boot[0:16] = b'SEGA SEGAKATANX ' if fault == 'bad_hardware_id' else b'SEGA SEGAKATANA '
        stored_name = b'1ST/READ.BIN' if fault == 'bad_boot_name' else BOOT_NAME
        boot[0x60:0x70] = stored_name.ljust(16)
        boot[NONCE_OFFSET:NONCE_OFFSET + 8] = self.marker[:8]
        boot[AREA_OFFSET:AREA_OFFSET + AREA_BYTES] = self.area_regions.encode().ljust(AREA_BYTES, b' ')
        if self.variant == 'f':
            code = frame_guest.frame_bytes(self.frame)
            end = frame_guest.CODE_OFFSET + len(code)
            assert end <= AREA_OFFSET, 'the frame code must stay clear of the area block'
            boot[frame_guest.CODE_OFFSET:end] = code
        self.boot_sector = bytes(boot)
        # Track 1: low-density data, 8 sectors at LBA 0; track 2: audio after a gap.
        self._add(1, 0, 4, sizes[1], 8, 'track01.bin')
        for lba in range(8):
            self._user[lba] = bytes(filler(1, lba))
        self._add(2, 12, 0, 2352, 8, 'track02.raw')
        # Track 3: boot sector, volume descriptor, terminator and root directory.
        self._add(3, VOLUME_LBA, 4, sizes[3], 32, 'track 03.bin' if b else 'track03.bin')
        for lba in range(VOLUME_LBA, VOLUME_LBA + 32):
            self._user[lba] = bytes(filler(3, lba))
        for sector in range(16):
            start = sector * 2048
            self._user[VOLUME_LBA + sector] = self.boot_sector[start:start + 2048]
        root_lba, decoy_lba, file_lba = VOLUME_LBA + 20, 45204, 45200
        sub_lba = VOLUME_LBA + (22 if b else 21)
        root_size = 4096 if b else 2048
        pvd = bytearray(2048)
        pvd[0] = 1
        pvd[1:6] = b'CD002' if fault == 'bad_volume_descriptor' else b'CD001'
        pvd[6] = 1
        volume_end = MARKER_LBA + 8 if self.variant in ('c', 'd') else 45250
        pvd[80:84] = volume_end.to_bytes(4, 'little')
        pvd[84:88] = volume_end.to_bytes(4, 'big')
        pvd[128:130] = (2048).to_bytes(2, 'little')
        pvd[130:132] = (2048).to_bytes(2, 'big')
        pvd[156:190] = record(b'\x00', root_lba, root_size, 2)[:34]
        self._user[VOLUME_LBA + 16] = bytes(pvd)
        end = bytearray(2048)
        end[0] = 255
        end[1:6] = b'CD001'
        end[6] = 1
        self._user[VOLUME_LBA + 17] = bytes(end)
        declared = file_bytes
        if fault == 'empty_file':
            declared = 0
        elif fault == 'large_file':
            declared = LARGE_FILE_BYTES
        extent = GAP_EXTENT_LBA if fault == 'gap_extent' else file_lba
        boot_name = BOOT_NAME if b else BOOT_NAME + b';1'
        head = (record(b'\x00', root_lba, root_size, 2) + record(b'\x01', root_lba, root_size, 2) +
                record(b'DECOY.BIN;1', decoy_lba, 2048, 0) + record(b'SUBDIR', sub_lba, 2048, 2))
        entry = record(boot_name, extent, declared, 0)
        if self.variant in ('c', 'd'):
            entry += record(MARKER_NAME + b';1', MARKER_LBA, MARKER_FILE_BYTES, 0)
        if b:
            # The boot record sits in the second directory sector, behind records with system-use bytes.
            pad = b''.join(record(b'PAD%02d.DAT;1' % n, decoy_lba, 2048, 0, 200) for n in range(7))
            self._user[root_lba] = (head + pad).ljust(2048, b'\x00')
            self._user[root_lba + 1] = entry.ljust(2048, b'\x00')
        else:
            self._user[root_lba] = (head + entry).ljust(2048, b'\x00')
        sub = record(b'\x00', sub_lba, 2048, 2) + record(b'\x01', root_lba, root_size, 2)
        self._user[sub_lba] = sub.ljust(2048, b'\x00')
        self._add(4, 45040, 0, 2352, 8, 'track04.raw')
        # Track 5: the boot file and a decoy, on a later data track. Variant e's boot file is longer
        # than the default eight sectors, so the track grows to hold it.
        self._add(5, 45200, 4, sizes[5], max(8, (file_bytes + 2047) // 2048), 'track05.bin')
        for lba in range(45200, 45208):
            self._user[lba] = bytes(filler(5, lba))
        for sector in range((file_bytes + 2047) // 2048):
            chunk = self.boot_file[sector * 2048:(sector + 1) * 2048]
            self._user[45200 + sector] = chunk.ljust(2048, b'\x00')
        if self.variant in ('c', 'd'):
            self._add(6, MARKER_LBA, 4, 2352, 8, 'track06.bin')
            for lba in range(MARKER_LBA, MARKER_LBA + 8):
                self._user[lba] = bytes(filler(6, lba))
            first = self._user[MARKER_LBA]
            self._user[MARKER_LBA] = self.marker + first[len(self.marker):]
        if fault == 'bad_sector_mode':
            self._bad_mode.add(BAD_MODE_LBA)

    def track_of(self, lba):
        for track in self.tracks:
            if track['start'] <= lba < track['start'] + track['count']:
                return track
        return None

    def table(self):
        """One (number, start_lba, sector_count, type, sector_size) tuple per track."""
        return [(t['number'], t['start'], t['count'], t['type'], t['sector_size']) for t in self.tracks]

    def gaps(self):
        """(start_lba, sector_count) for each uncovered range before the first track or between tracks."""
        found, covered = [], 0
        for track in self.tracks:
            if track['start'] > covered:
                found.append((covered, track['start'] - covered))
            covered = track['start'] + track['count']
        return found

    def user_sector(self, lba):
        """The 2048 user bytes of a mode 1 data sector, or None (audio, gap, bad mode, no track)."""
        track = self.track_of(lba)
        if track is None or track['type'] != 4 or lba in self._bad_mode:
            return None
        return self._user[lba]

    def raw_sector(self, lba):
        """The stored 2352 bytes of a sector on a 2352-byte track, or None."""
        track = self.track_of(lba)
        if track is None or track['sector_size'] != 2352:
            return None
        if track['type'] == 0:
            return bytes(payload_byte(track['number'], lba, i) for i in range(2352))
        mode = b'\x02' if lba in self._bad_mode else b'\x01'
        return wrap_raw(lba, self._user[lba], mode)

    def status(self, lba, form):
        """The status name a reader must report: ok, out_of_range, not_data or no_raw."""
        track = self.track_of(lba)
        if track is None:
            return 'out_of_range'
        if track['type'] != 4:
            return 'not_data'
        if form == 2352:
            return 'ok' if track['sector_size'] == 2352 else 'no_raw'
        return 'not_data' if lba in self._bad_mode else 'ok'

    def image_view(self, base_lba, raw):
        """A plain ISO (raw false) or raw image (raw true) of this disc starting at base_lba."""
        if self.variant in ('c', 'd'):
            raise ValueError('variant %s has no image view' % self.variant)
        return ImageView(self, base_lba, raw)

    def files(self):
        """File name -> bytes for everything write() puts in the directory."""
        out = {}
        lines = [str(len(self.tracks))]
        for track in self.tracks:
            body = bytearray()
            for lba in range(track['start'], track['start'] + track['count']):
                body += self.raw_sector(lba) if track['sector_size'] == 2352 else self._user[lba]
            if not (self.fault == 'missing_file' and track['number'] == 5):
                out[track['name']] = bytes(body)
            quoted = track['number'] % 2 == 0 or ' ' in track['name']
            name = '"%s"' % track['name'] if quoted else track['name']
            lines.append('%d %d %d %d %s 0' % (track['number'], track['start'], track['type'],
                                               track['sector_size'], name))
        newline = '\r\n' if self.variant == 'b' else '\n'
        out['disc.gdi'] = (newline.join(lines) + newline).encode()
        return out

    def digest(self):
        """SHA-256 of the written files concatenated in name order."""
        files = self.files()
        return hashlib.sha256(b''.join(files[name] for name in sorted(files))).hexdigest()

    def write(self, directory):
        directory = Path(directory)
        directory.mkdir(parents=True, exist_ok=True)
        for name, body in self.files().items():
            (directory / name).write_bytes(body)
        return directory / 'disc.gdi'


class ImageView:
    """One mode 1 data track from base_lba through the last generated LBA, in the oracle's interface.

    An LBA the generator has no data sector for (a gap, audio) gets deterministic filler."""
    LAST_LBA = 45207

    def __init__(self, disc, base_lba, raw):
        if disc.fault is not None:
            raise ValueError('a fault disc has no image view')
        if not 0 <= base_lba <= self.LAST_LBA:
            raise ValueError('base beyond the last generated sector')
        self.disc, self.base, self.raw, self.form = disc, base_lba, bool(raw), 'raw' if raw else 'iso'
        size = 2352 if raw else 2048
        self.tracks = [{'number': 1, 'start': base_lba, 'type': 4, 'sector_size': size,
                        'count': self.LAST_LBA + 1 - base_lba, 'name': 'image.bin' if raw else 'image.iso'}]

    def table(self):
        t = self.tracks[0]
        return [(t['number'], t['start'], t['count'], t['type'], t['sector_size'])]

    def gaps(self):
        return [(0, self.base)] if self.base > 0 else []

    def _has(self, lba):
        return self.base <= lba <= self.LAST_LBA

    def user_sector(self, lba):
        if not self._has(lba):
            return None
        return self.disc._user.get(lba) or bytes(filler(9, lba))

    def raw_sector(self, lba):
        if not self.raw or not self._has(lba):
            return None
        return wrap_raw(lba, self.user_sector(lba))

    def status(self, lba, form):
        if not self._has(lba):
            return 'out_of_range'
        if form == 2352 and not self.raw:
            return 'no_raw'
        return 'ok'

    def files(self):
        lbas = range(self.base, self.LAST_LBA + 1)
        body = b''.join(self.raw_sector(l) if self.raw else self.user_sector(l) for l in lbas)
        return {self.tracks[0]['name']: body}

    def digest(self):
        files = self.files()
        return hashlib.sha256(b''.join(files[name] for name in sorted(files))).hexdigest()

    def write(self, directory):
        directory = Path(directory)
        directory.mkdir(parents=True, exist_ok=True)
        for name, body in self.files().items():
            (directory / name).write_bytes(body)
        return directory / self.tracks[0]['name']


def build(seed, variant='a', fault=None, patch=None, area_regions=DEFAULT_AREA_REGIONS,
          frame='positive'):
    if variant not in ('a', 'b', 'c', 'd', 'e', 'f'):
        raise ValueError('unknown variant')
    if variant in ('c', 'd') and fault is not None:
        raise ValueError('variant %s carries no fault' % variant)
    if patch is not None and variant != 'c':
        raise ValueError('a patch applies to variant c only')
    if fault is not None and fault not in FAULTS:
        raise ValueError('unknown fault')
    if fault == 'bad_sector_mode' and variant != 'a':
        raise ValueError('bad_sector_mode needs the variant with a 2352 boot-file track')
    if frame not in frame_guest.VARIANTS:
        raise ValueError('unknown frame variant')
    if variant != 'f' and frame != 'positive':
        raise ValueError('a frame variant applies to variant f only')
    if not area_regions or any(letter not in AREA_LETTERS for letter in area_regions):
        raise ValueError('area regions must be a nonempty string of J, U and E')
    return Disc(seed, variant, fault, patch, area_regions, frame)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', required=True)
    parser.add_argument('--seed', type=int, default=1)
    parser.add_argument('--variant', choices=('a', 'b', 'c', 'd', 'e', 'f'))
    parser.add_argument('--fault', choices=sorted(FAULTS))
    parser.add_argument('--form', choices=('gdi', 'iso', 'raw'), default='gdi')
    parser.add_argument('--base-lba', type=int)
    parser.add_argument('--expected-trace', action='store_true')
    parser.add_argument('--area-regions', default=DEFAULT_AREA_REGIONS,
                        help='the area letters the disc claims: a subset of J, U and E (default JUE)')
    parser.add_argument('--frame', choices=frame_guest.VARIANTS, default='positive',
                        help='the frame variant carried by variant f (default positive)')
    args = parser.parse_args()
    variant = args.variant or (FAULTS[args.fault] if args.fault else 'a')
    if args.expected_trace and (variant not in ('c', 'd') or args.form != 'gdi'):
        parser.error('--expected-trace requires variant c or d in GDI form')
    if not args.area_regions or any(letter not in AREA_LETTERS for letter in args.area_regions):
        parser.error('--area-regions must be a nonempty string of J, U and E')
    disc = build(args.seed, variant, args.fault, area_regions=args.area_regions, frame=args.frame)
    if args.form == 'gdi':
        if args.base_lba is not None:
            parser.error('--base-lba applies to the iso and raw forms only')
        path = disc.write(args.out)
        if args.expected_trace:
            trace, reads = (g1_expected_trace(disc, G1_SCRIPT) if variant == 'd'
                            else expected_trace(disc, SCRIPT))
            print(json.dumps({'disc': str(path), 'serial_hex': trace.hex(), 'reads': reads}))
        else:
            print(path)
    else:
        base = 45000 if args.base_lba is None else args.base_lba
        print(disc.image_view(base, args.form == 'raw').write(args.out))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
