"""Deterministic Dreamcast firmware generator: a 2 MiB BIOS and a 128 KiB flash; standard library only.

Every byte is project-authored and regenerable from the seed, the region and, for a fault image, the
fault name. Nothing here reads a real BIOS or flash, and no owner image or path enters this module:
the owner-local firmware stays in the private tree. The two spans are exactly the sizes the boot
profile declares, DB_BIOS_BYTES (2,097,152) and DB_FLASH_BYTES (131,072), so the generated lane
proves the firmware boundary without any real firmware.

ROM offset 0 holds a fixed hand-encoded executable program: it loads SR with BL clear, loads VBR,
reads SR back, takes TRAPA #0x15, returns through the RTE handler at offset 0x100 and stops on an
explicit unsupported 0xFFFF word. The literal pool follows the entry words. The rest of the 2 MiB
ROM is deterministic filler. Each fault name patches a non-overlapping word range at a declared
offset, so every fault image is distinct and regenerable from the seed and the name alone. The
bl1_exception variant replaces the BL-clear LDC with NOP, leaving the reset SR.BL set, so the same
TRAPA is accepted while the block bit is set and the boot profile names the stop.

The last two bytes of the ROM are the G1 security trailer: the byte-wise 16-bit sum with the sticky
0x1104 fold over the first 0x1FFFFE bytes, stored little-endian at 0x1FFFFE. The corrupt_trailer
variant keeps the same ROM and writes the complement, so the pass and corrupt fixtures differ only
in the trailer. The flash carries the factory record at 0x1A000 and its mirror at 0x1A0A0, a valid
64-byte partition header for the three block-allocated partitions, and the project's chosen
machine_version 0xFE (VA1) among the unresolved VA values.

The default `terminal` program exercises the SH-4 system forms and stops at `BIOS-entry`. The
`g1` program additionally drives the G1 path end to end: it arms `SB_SECUR_EADR` with `0x1FFFFF`,
reads the whole 2 MiB ROM as guest data in address order so the checksum reaches state 3, then sets
up a seven-sector IP-area DMA at LBA 45000, checks the 16-byte `SEGA SEGAKATANA ` header, and reads
the nine-sector bootstrap at LBA 45007 before stopping on a terminal word. Every constant is loaded
from the literal pool before the arm and the scan pointer is built with `ADD`, so no literal load
feeds the accumulator out of order. A header mismatch branches to a distinct terminal word; a
security mismatch branches to a third. The program is project-authored, not a hardware trace.
"""
import argparse
import hashlib
from pathlib import Path

BIOS_BYTES = 0x00200000
FLASH_BYTES = 0x00020000

# The generated flash region. The country byte is ASCII '0'+index; the language is Japanese only for
# jp; the broadcast is PAL only for eu. The region changes the record and therefore the digest.
FLASH_REGIONS = ('jp', 'us', 'eu')
REGION_INDEX = {'jp': 0, 'us': 1, 'eu': 2}

# The reset vector is ROM P2. The handler sits at ROM offset 0x100 and VBR is the same 2 MiB window,
# so the general exception entry at VBR + 0x100 is the handler word.
ENTRY_PC = 0xA0000000
TRAPA_PC = ENTRY_PC + 10      # word 5: TRAPA #0x15
STOP_PC = ENTRY_PC + 14       # word 7: the explicit 0xFFFF terminal word
HANDLER_PC = ENTRY_PC + 0x100

# Hand-encoded SH-4 words at ROM offset 0. Encodings follow src/db_cpu.c's row table.
PROGRAM_WORDS = (
    0xD103,  # MOV.L @(3,PC),R1  ; literal at word 8 = 0x600000F0
    0x410E,  # LDC R1,SR         ; MD set, BL clear
    0xD203,  # MOV.L @(3,PC),R2  ; literal at word 10 = 0xA0000000
    0x422E,  # LDC R2,VBR
    0x0302,  # STC SR,R3
    0xC315,  # TRAPA #0x15       ; EXPEVT 0x160, vector VBR+0x100
    0x0009,  # NOP               ; the RTE return point
    0xFFFF,  # explicit terminal stop
)
PROGRAM_LITERALS = (
    (8, (0x00F0, 0x6000)),   # 0x600000F0: MD and RB set, BL clear
    (10, (0x0000, 0xA000)),  # 0xA0000000: the ROM P2 window, also VBR
)
HANDLER_WORDS = (
    0x002B,  # RTE  ; restores SR, the R0-R7 bank and the PC from SSR, SGR and SPC
    0x0009,  # NOP  ; the defined RTE delay slot
)
HANDLER_WORD_OFFSET = 0x100 // 2

# The G1-driving program, hand-encoded from the same SH-4 row table as PROGRAM_WORDS. It runs at the
# reset PC. Words 0-17 load every constant it needs from the literal pool at words 152-183 *before*
# the arm, so no PC-relative literal load can feed the checksum accumulator out of order. Word 18
# writes SB_SECUR_EADR = 0x1FFFFF. Words 19-22 read the whole 2 MiB ROM as guest data in address
# order (the post-increment pointer is register arithmetic). Words 23-27 read SB_SECUR_STATE and
# branch to the security terminal unless it is 3. Words 28-77 set SB_GDAPRO/STAR/LEN/DIR/EN, send a
# seven-sector IP-area CD_READ at LBA 45000, poll G1_STATUS until BSY clears (so the drive has
# recorded the FAD/count in the DMA state), write SB_GDST, and compare the delivered 16-byte
# "SEGA SEGAKATANA " header word by word. A mismatch branches to word 149, before any bootstrap
# read. Words 95-147 repeat the setup for the nine-sector bootstrap at LBA 45007, read SB_GDLEND
# and fall into the main terminal at word 148. All three terminal words are 0xFFFF so the probe
# names unsupported_opcode; the distinct addresses make the mismatch and security paths observable.
G1_PROGRAM_WORDS = (
    0xD14B, 0x410E, 0xD24B, 0x422E,  # mov.l @(lit:SR),r1 ; ldc r1,sr ; mov.l @(lit:VBR),r2 ; ldc r2,vbr
    0xD14B, 0xD24C, 0xD34C, 0xD44D,  # r1=SB_SECUR_EADR r2=0x1FFFFF r3=0xA0000000 r4=0xA0200000
    0xD54D, 0xD64E, 0xD74E, 0xD84F,  # r5=dest r6=DMA base r7=SB_GDAPRO r8=0x8843407F
    0xD94F, 0xDA50, 0xDB50, 0xDC51,  # r9=G1 base r10=SB_SECUR_STATE r11-r12=magic words 0-1
    0xDD51, 0xDE52,                   # r13-r14=magic words 2-3
    0x2122,                           # mov.l r2,@r1: arm SB_SECUR_EADR = 0x1FFFFF
    0x6036, 0x3342, 0x8BFC, 0x0009,   # scan: mov.l @r3+,r0 ; cmp/hs r4,r3 ; bf scan ; nop
    0x60A2, 0x8803, 0x8901, 0xA07A, 0x0009,  # state==3? bt ok ; bra sec_fail ; nop
    0x2782,                           # SB_GDAPRO = 0x8843407F
    0x6F63, 0x7F04, 0x2F52,           # SB_GDSTAR = dest
    0x6F63, 0x7F08, 0xE038, 0x4018, 0x2F02,  # SB_GDLEN = 7*2048 = 0x3800
    0x6F63, 0x7F0C, 0xE001, 0x2F02,  # SB_GDDIR = 1
    0x6F63, 0x7F14, 0xE001, 0x2F02,  # SB_GDEN = 1
    0x6F93, 0x7F7F, 0x7F1D, 0xE0A0, 0x2F00,  # ATA PACKET at G1_STATUS
    0x6F93, 0x7F7F, 0x7F01,           # G1_DATA pointer
    0xE020, 0x4018, 0x7030, 0x2F01,  # packet 0x2030
    0xE0B0, 0x4018, 0x2F01,          # packet 0xB000 (FAD mid)
    0xE05E, 0x2F01,                  # packet 0x005E (FAD low)
    0xE000, 0x2F01, 0x2F01,          # packet 0x0000, 0x0000
    0xE007, 0x2F01,                  # packet 0x0007: seven IP sectors
    0x6F93, 0x7F7F, 0x7F1D,           # G1_STATUS pointer
    0x60F0, 0xC880, 0x8BFC, 0x0009,  # poll: mov.b @r15,r0 ; tst #0x80,r0 ; bf poll ; nop
    0x6F63, 0x7F18, 0xE001, 0x2F02,  # SB_GDST = 1
    0x6F53,                           # r15 = destination
    0x60F6, 0x30B0, 0x8B42, 0x0009,  # header word 0: mov.l @r15+,r0 ; cmp/eq r11 ; bf mismatch
    0x60F6, 0x30C0, 0x8B3E, 0x0009,  # header word 1
    0x60F6, 0x30D0, 0x8B3A, 0x0009,  # header word 2
    0x60F6, 0x30E0, 0x8B36, 0x0009,  # header word 3
    0x6F63, 0x7F04, 0x2F52,           # second SB_GDSTAR = dest
    0x6F63, 0x7F08, 0xE048, 0x4018, 0x2F02,  # SB_GDLEN = 9*2048 = 0x4800
    0x6F63, 0x7F0C, 0xE001, 0x2F02,  # SB_GDDIR = 1
    0x6F63, 0x7F14, 0xE001, 0x2F02,  # SB_GDEN = 1
    0x6F93, 0x7F7F, 0x7F1D, 0xE0A0, 0x2F00,  # ATA PACKET
    0x6F93, 0x7F7F, 0x7F01,           # G1_DATA pointer
    0xE020, 0x4018, 0x7030, 0x2F01,  # packet 0x2030
    0xE0B0, 0x4018, 0x2F01,          # packet 0xB000
    0xE065, 0x2F01,                  # packet 0x0065 (bootstrap FAD 0xB065)
    0xE000, 0x2F01, 0x2F01,          # packet 0x0000, 0x0000
    0xE009, 0x2F01,                  # packet 0x0009: nine bootstrap sectors
    0x6F93, 0x7F7F, 0x7F1D,           # G1_STATUS pointer
    0x60F0, 0xC880, 0x8BFC, 0x0009,  # poll
    0x6F63, 0x7F18, 0xE001, 0x2F02,  # second SB_GDST = 1
    0x6F63, 0x7F7F, 0x7F79, 0x60F2,  # read SB_GDLEND
    0xFFFF,                           # main terminal (good run)
    0xFFFF,                           # IP header mismatch terminal
    0xFFFF,                           # security mismatch terminal
    0x0009,                           # pool alignment nop
    # Literal pool: 16 little-endian 32-bit values, word 152 onward.
    0x00F0, 0x6000,  # 0x600000F0: MD and RB set, BL clear
    0x0000, 0xA000,  # 0xA0000000: ROM P2 and VBR
    0x74E4, 0xA05F,  # 0xA05F74E4: SB_SECUR_EADR
    0xFFFF, 0x001F,  # 0x001FFFFF: EADR
    0x0000, 0xA000,  # 0xA0000000: scan base
    0x0000, 0xA020,  # 0xA0200000: scan end
    0x0000, 0x8C00,  # 0x8C000000: DMA destination
    0x7400, 0xA05F,  # 0xA05F7400: GD-DMA register base
    0x74B8, 0xA05F,  # 0xA05F74B8: SB_GDAPRO
    0x407F, 0x8843,  # 0x8843407F: SB_GDAPRO value
    0x7000, 0xA05F,  # 0xA05F7000: G1 task-file base
    0x74EC, 0xA05F,  # 0xA05F74EC: SB_SECUR_STATE
    0x4553, 0x4147,  # 0x41474553: "SEGA"
    0x5320, 0x4745,  # 0x47455320: " SEG"
    0x4B41, 0x5441,  # 0x54414B41: "AKAT"
    0x4E41, 0x2041,  # 0x20414E41: "ANA "
)
G1_MAIN_TERMINAL_PC = ENTRY_PC + 2 * 148
G1_MISMATCH_TERMINAL_PC = ENTRY_PC + 2 * 149
G1_SECURITY_TERMINAL_PC = ENTRY_PC + 2 * 150

# The frame program reuses the G1 prefix exactly (words 0-94: the security arm, the ROM scan, the
# seven-sector IP-area DMA and the header compare) and replaces the bootstrap read with a
# one-sector boot-file DMA at LBA 45200 into 0x8C010000, then jumps to the IP.BIN entry at
# 0x8C008300. The literal pool stays at word 152, so the prefix displacements remain valid; the DMA
# destination literal at word 164 becomes 0x8C008000 and two literals are appended at words 184-187.
FRAME_ENTRY = 0x8C008300
FRAME_BOOT_DEST = 0x8C010000
_FRAME_BODY = (
    0xD52C,  # mov.l @(lit:0x8C010000),r5
    0x6F63, 0x7F04, 0x2F52,  # SB_GDSTAR = r5
    0x6F63, 0x7F08, 0xE008, 0x4018, 0x2F02,  # SB_GDLEN = 0x800
    0x6F63, 0x7F0C, 0xE001, 0x2F02,  # SB_GDDIR = 1
    0x6F63, 0x7F14, 0xE001, 0x2F02,  # SB_GDEN = 1
    0x6F93, 0x7F7F, 0x7F1D, 0xE0A0, 0x2F00,  # ATA PACKET at G1_STATUS
    0x6F93, 0x7F7F, 0x7F01,  # G1_DATA pointer
    0xE020, 0x4018, 0x7030, 0x2F01,  # packet 0x2030
    0xE0B1, 0x4018, 0x2F01,  # packet 0xB100 (FAD 0xB126, LBA 45200)
    0xE026, 0x2F01,  # packet 0x0026
    0xE000, 0x2F01, 0x2F01,  # packet 0x0000, 0x0000
    0xE001, 0x2F01,  # packet 0x0001: one boot sector
    0x6F93, 0x7F7F, 0x7F1D,  # G1_STATUS pointer
    0x60F0, 0xC880, 0x8BFC, 0x0009,  # poll
    0x6F63, 0x7F18, 0xE001, 0x2F02,  # SB_GDST = 1
    0xD414, 0x442B, 0x0009,  # jmp 0x8C008300
)
FRAME_PROGRAM_WORDS = (G1_PROGRAM_WORDS[:95] + _FRAME_BODY +
                       (0xFFFF, 0xFFFF, 0xFFFF, 0x0009) +
                       (G1_PROGRAM_WORDS[152:164] + (0x8000, 0x8C00) + G1_PROGRAM_WORDS[166:184]) +
                       (0x0000, 0x8C01, 0x8300, 0x8C00))
PROGRAMS = ('terminal', 'g1', 'frame')

# One named, non-overlapping word patch per plantable guest-stop branch. The offset and words are
# fixed, so a new fault cannot silently reuse another fault's bytes and every image stays distinct.
# bl1_exception replaces the BL-clear LDC at word 1 with NOP, so the reset SR.BL stays set and the
# same TRAPA #0x15 is accepted while the block bit is set.
FAULT_NAMES = ('unsupported_opcode', 'unsupported_fpu_opcode', 'unimplemented_system_instruction',
               'load_fault', 'store_fault', 'fetch_fault', 'illegal_slot', 'missing_syscall_vector',
               'missing_syscall_function', 'flash_access_refused', 'infinite_loop')
FAULTS = {name: (32 + index * 8, (0xFFFF, 0x0009)) for index, name in enumerate(FAULT_NAMES)}
BL1_LDC_WORD_OFFSET = 1
FAULTS['bl1_exception'] = (BL1_LDC_WORD_OFFSET, (0x0009,))
BL1_TRAPA_PC = TRAPA_PC
BL1_TRAPA_OPCODE = 0xC315

# A fault whose word is computed after the trailer, not a fixed patch: the pass image with the
# stored trailer complemented, so only the last two bytes differ from the pass image.
COMPUTED_FAULTS = ('corrupt_trailer',)

# The factory record is 0x60 bytes at 0x1A000 and mirrored at 0x1A0A0. The block-allocated
# partitions get a valid 64-byte header (magic, number, version 0, 46 bytes erased).
FACTORY_RECORD_OFFSET = 0x1A000
FACTORY_MIRROR_OFFSET = 0x1A0A0
PARTITION_HEADERS = ((0x00000, 4), (0x10000, 3), (0x1C000, 2))


def _keystream(material, length):
    """A deterministic byte stream of exactly length bytes, from one SHA-256 counter stream."""
    out = bytearray()
    counter = 0
    while len(out) < length:
        out += hashlib.sha256(material + counter.to_bytes(4, 'little')).digest()
        counter += 1
    return bytes(out[:length])


def _patch_words(image, word_offset, words):
    """Write little-endian words at a word offset; the image is a mutable bytearray."""
    for index, word in enumerate(words):
        at = (word_offset + index) * 2
        image[at] = word & 0xFF
        image[at + 1] = word >> 8


def _spread(byte):
    """Morton bit spread: bit m becomes bit 2m, so 0xFF spreads to 0x5555."""
    out = 0
    for m in range(8):
        if byte & (1 << m):
            out |= 1 << (2 * m)
    return out


def g1_checksum(data):
    """The byte-wise 16-bit sum with the sticky 0x1104 fold over data (HOLLY's G1 unit)."""
    accumulator = 0
    fold = 0
    for byte in data:
        accumulator += _spread(byte) ^ fold
        if accumulator > 0xFFFF:
            accumulator &= 0xFFFF
            fold ^= 0x1104
    return accumulator & 0xFFFF


def _factory_record(region, seed):
    """The 0x60-byte factory record: retail codes, region digits, name, console ID and the sums."""
    record = bytearray(b'\xff' * 0x60)
    record[0x00] = ord('0')
    record[0x01] = ord('0')
    record[0x02] = ord('0') + REGION_INDEX[region]
    record[0x03] = ord('0') if region == 'jp' else ord('1')
    record[0x04] = ord('1') if region == 'eu' else ord('0')
    record[0x05:0x25] = b'Dreamcast'.ljust(32, b' ')
    record[0x5E] = 0xFF  # machine_type: Dreamcast
    record[0x5F] = 0xFE  # machine_version: the project's choice (VA1) among the unresolved VA values
    console_id = _keystream(('dreamblast-console:%d' % seed).encode(), 6)
    record[0x58:0x5E] = console_id
    id_sum = sum(console_id) & 0xFF
    record[0x57] = id_sum
    record[0x56] = (~id_sum) & 0xFF
    record[0x55] = sum(record[0x00:0x55]) & 0xFF
    return bytes(record)


def _flash_image(region, seed):
    """A 128 KiB erased flash with the factory record, its mirror and three partition headers."""
    flash = bytearray(b'\xff' * FLASH_BYTES)
    record = _factory_record(region, seed)
    flash[FACTORY_RECORD_OFFSET:FACTORY_RECORD_OFFSET + 0x60] = record
    flash[FACTORY_MIRROR_OFFSET:FACTORY_MIRROR_OFFSET + 0x60] = record
    for at, number in PARTITION_HEADERS:
        header = bytearray(b'\xff' * 64)
        header[0:16] = b'KATANA_FLASH____'
        header[0x10] = number
        header[0x11] = 0
        flash[at:at + 64] = header
    return bytes(flash)


class Firmware:
    """One generated BIOS and flash pair, derived only from the seed, the region, the program and the fault name."""

    def __init__(self, seed, fault, region='jp', program='terminal'):
        if type(seed) is not int or seed < 0:
            raise ValueError('seed must be a non-negative integer')
        if region not in FLASH_REGIONS:
            raise ValueError('unknown region')
        if program not in PROGRAMS:
            raise ValueError('unknown program')
        computed = fault == 'corrupt_trailer'
        if fault is not None and not computed and fault not in FAULTS:
            raise ValueError('unknown fault')
        # A patching fault rewrites words inside the program body, so it is refused for the larger G1
        # and frame programs; the computed trailer fault keeps the body and is allowed for both.
        if program in ('g1', 'frame') and fault is not None and not computed:
            raise ValueError('the G1 and frame programs carry no patching fault')
        self.seed = seed
        self.fault = fault
        self.region = region
        self.program = program
        # A computed fault keeps the pass image; only the trailer below differs.
        material = ('dreamblast-bios:%d:%s' % (seed, None if computed else fault)).encode()
        rom = bytearray(_keystream(material, BIOS_BYTES))
        if program == 'g1':
            _patch_words(rom, 0, G1_PROGRAM_WORDS)
        elif program == 'frame':
            _patch_words(rom, 0, FRAME_PROGRAM_WORDS)
        else:
            _patch_words(rom, 0, PROGRAM_WORDS)
            for word_offset, words in PROGRAM_LITERALS:
                _patch_words(rom, word_offset, words)
            _patch_words(rom, HANDLER_WORD_OFFSET, HANDLER_WORDS)
        if not computed and fault is not None:
            word_offset, words = FAULTS[fault]
            _patch_words(rom, word_offset, words)
        trailer = g1_checksum(rom[:BIOS_BYTES - 2])
        if computed:
            trailer ^= 0xFFFF
        rom[BIOS_BYTES - 2] = trailer & 0xFF
        rom[BIOS_BYTES - 1] = trailer >> 8
        self.bios = bytes(rom)
        self.flash = _flash_image(region, seed)

    def write(self, directory):
        """Write bios.bin and flash.bin under directory and return both paths."""
        directory = Path(directory)
        directory.mkdir(parents=True, exist_ok=True)
        bios_path = directory / 'bios.bin'
        flash_path = directory / 'flash.bin'
        bios_path.write_bytes(self.bios)
        flash_path.write_bytes(self.flash)
        return bios_path, flash_path

    def digest(self):
        """SHA-256 of the BIOS followed by the flash, for a deterministic identity."""
        return hashlib.sha256(self.bios + self.flash).hexdigest()


def build(seed, fault=None, region='jp', program='terminal'):
    """The generated firmware for one seed, region, program and optional fault name; sizes are asserted here."""
    firmware = Firmware(seed, fault, region, program)
    assert len(firmware.bios) == BIOS_BYTES and len(firmware.flash) == FLASH_BYTES
    return firmware


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', required=True)
    parser.add_argument('--seed', type=int, default=1)
    parser.add_argument('--flash-region', choices=FLASH_REGIONS, default='jp')
    parser.add_argument('--program', choices=PROGRAMS, default='terminal')
    parser.add_argument('--fault', choices=sorted(FAULTS) + list(COMPUTED_FAULTS))
    args = parser.parse_args()
    bios_path, flash_path = build(args.seed, args.fault, args.flash_region,
                                  args.program).write(args.out)
    print(bios_path)
    print(flash_path)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
