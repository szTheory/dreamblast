"""The generated IP.BIN frame guest: hand-encoded SH-4 code, its literal pool and the pattern constants.

The code runs at 0x8C008300 (IP.BIN offset 0x300, loaded by the BIOS handoff) and programs the
display registers, clears a 640x480 32-bit buffer in VRAM and writes a stripe, then jumps to
0x8C010000. Every encoding is a form the boot profile decodes; the literal pool follows the code and
each PC-relative displacement is computed from the placement, so a moved instruction cannot leave a
stale displacement.

Variants: positive (non-uniform), black/white/gray (uniform clears), display-only (registers only)
and wrong-address (draws at 0x00200000 while the display reads 0x00400000).
"""
from pathlib import Path

IP_BASE = 0x8C008000
CODE_OFFSET = 0x300
CODE_ADDR = IP_BASE + CODE_OFFSET
ENTRY = 0x8C010000

FB_R_CTRL = 0xA05F8044
FB_R_SOF1 = 0xA05F8050
FB_R_SIZE = 0xA05F805C
DISPLAY_CONTROL = 0x0D
DISPLAY_SIZE = 0x00077E7F
VRAM_BASE = 0xA5200000
VRAM_END = 0xA532C000
FRAME_WORDS = 640 * 480
STRIPE_OFFSET = 0x10000
STRIPE_WORDS = 256
STRIPE_END = VRAM_BASE + STRIPE_OFFSET + STRIPE_WORDS * 4
CLEAR_GRAY = 0x00C0C0C0
CLEAR_BLACK = 0x00000000
CLEAR_WHITE = 0xFFFFFFFF

VARIANTS = ('positive', 'black', 'white', 'gray', 'display-only', 'wrong-address')
CLEAR_VALUES = {'positive': CLEAR_GRAY, 'black': CLEAR_BLACK, 'white': CLEAR_WHITE,
                'gray': CLEAR_GRAY, 'wrong-address': CLEAR_GRAY}


def _assemble(code, literals):
    """Place the literal pool after the code and fill each literal load's displacement."""
    if len(code) % 2 != 0:
        code.append(0x0009)  # keep the pool 4-byte aligned
    pool_start = len(code)
    for slot, (index, value, reg) in enumerate(literals):
        pc = CODE_OFFSET + 2 * index
        aligned = (pc + 4) & ~3
        target = CODE_OFFSET + 2 * (pool_start + 2 * slot)
        disp = (target - aligned) // 4
        if not 0 <= disp <= 0xFF or (target - aligned) % 4 != 0:
            raise ValueError('literal out of range')
        code[index] = 0xD000 | (reg << 8) | disp
    for _, value, _ in literals:
        code.append(value & 0xFFFF)
        code.append((value >> 16) & 0xFFFF)
    return tuple(code)


def frame_words(kind='positive'):
    """The frame guest's 16-bit words for one variant, code first then the literal pool."""
    if kind not in VARIANTS:
        raise ValueError('unknown frame variant: ' + str(kind))
    code = []
    literals = []

    def emit(word):
        code.append(word)

    def mov_imm(reg, value):
        emit(0xE000 | (reg << 8) | (value & 0xFF))

    def lit_load(reg, value):
        literals.append((len(code), value, reg))
        code.append(0xD000 | (reg << 8))  # the displacement is filled after the pool is placed

    def clear_loop(end, count, value):
        lit_load(4, end)
        lit_load(5, count)
        lit_load(0, value)
        emit(0x2406)  # mov.l r0,@-r4
        emit(0x4510)  # dt r5
        emit(0x8BFC)  # bf the store
        emit(0x0009)  # nop

    lit_load(1, FB_R_CTRL)
    mov_imm(0, DISPLAY_CONTROL)
    emit(0x2102)  # mov.l r0,@r1
    lit_load(2, FB_R_SOF1)
    lit_load(0, 0x00400000 if kind == 'wrong-address' else 0x00200000)
    emit(0x2202)  # mov.l r0,@r2
    lit_load(3, FB_R_SIZE)
    lit_load(0, DISPLAY_SIZE)
    emit(0x2302)  # mov.l r0,@r3

    if kind != 'display-only':
        clear_loop(VRAM_END, FRAME_WORDS, CLEAR_VALUES[kind])
    if kind in ('positive', 'wrong-address'):
        lit_load(4, STRIPE_END)
        lit_load(0, 0xFFFFFFFF)
        mov_imm(5, 1)
        emit(0x4518)  # shll8 r5: 1 << 8 = 256 words
        emit(0x2406)
        emit(0x4510)
        emit(0x8BFC)
        emit(0x0009)

    lit_load(4, ENTRY)
    emit(0x442B)  # jmp @r4
    emit(0x0009)  # nop (delay slot)
    return _assemble(code, literals)


def frame_bytes(kind='positive'):
    """The frame guest as little-endian bytes, ready to patch into the boot sector at 0x300."""
    return b''.join(word.to_bytes(2, 'little') for word in frame_words(kind))


def display_words(kind='positive'):
    """The display register values the variant programs: control, sof1 and size."""
    return {'control': DISPLAY_CONTROL, 'sof1': 0x00400000 if kind == 'wrong-address' else 0x00200000,
            'size': DISPLAY_SIZE}
