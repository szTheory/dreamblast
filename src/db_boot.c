#include "db_internal.h"

#include <string.h>

/* Probe-only observation of the saved PR. The public header is at its Core stop, so the probe
 * driver declares this one accessor itself; the boot unit owns the register and changes nothing.
 * The only caller is the probe driver, which passes the machine db_create returned and checked. */
uint32_t db_boot_probe_pr(const db_machine *machine) {
    return machine->pr;
}

/* The firmware boundary and the universal memory map: the host-supplied BIOS and flash spans, every
 * ROM, flash, RAM and VRAM alias, the area-7/P4 mirror, the declared open bus, the accepted-but-
 * unmodelled stub windows and the read-only probe counters. The Core copies bytes and never receives
 * a path. */

/* The three P0/P1/P2 forms of the same physical range share the low 29 bits; the top three bits name
 * the region. P0 repeats at 0x20000000, 0x40000000 and 0x60000000; P3 (0xC0000000) resolves only its
 * RAM and VRAM subranges; P4 (0xE0000000) uses the address itself, and physical area 7 mirrors the top
 * 64 MiB of P4. */
#define DB_BOOT_PHYSICAL_MASK UINT32_C(0x1fffffff)
#define DB_BOOT_REGION_MASK UINT32_C(0xe0000000)
#define DB_BOOT_REGION_P3 UINT32_C(0xc0000000)
#define DB_BOOT_REGION_P4 UINT32_C(0xe0000000)
#define DB_BOOT_AREA7_BASE UINT32_C(0x1c000000)
#define DB_BOOT_AREA7_P4 UINT32_C(0xe0000000)

#define DB_BOOT_VRAM_PHYSICAL UINT32_C(0x04000000)
#define DB_BOOT_VRAM_STRIDE UINT32_C(0x01000000)
#define DB_BOOT_VRAM_SIZE UINT32_C(0x00800000)
#define DB_BOOT_RAM_PHYSICAL UINT32_C(0x0c000000)
#define DB_BOOT_RAM_SIZE UINT32_C(0x01000000)

/* The boot-only functional windows. Their ids are local to this file because src/db_internal.h is
 * Core-counted and frozen at the 3,500-line stop; the boot unit owns the encoding. */
#define DB_BOOT_WINDOW_PVR_LOCAL UINT32_C(17)
#define DB_BOOT_WINDOW_TA_LOCAL UINT32_C(18)
#define DB_BOOT_PVR_PHYSICAL UINT32_C(0x005f8000)
#define DB_BOOT_PVR_SIZE UINT32_C(0x00002000)
#define DB_BOOT_TA_PHYSICAL UINT32_C(0x10000000)
#define DB_BOOT_TA_SIZE UINT32_C(0x00800000)

/* The accepted-but-unmodelled windows: one runtime row per window. Row 0 is the declared open-bus
 * wildcard and is the resolver's fallback rather than a span; every other row is matched with
 * span_contains before it is returned, so each row names a window the resolver can actually reach.
 * The RTC row precedes the broader P4 row so its fixed values win. The rows are a flat literal
 * because tests/test_boot_ledger.py parses them; keep one row per line and no comma inside a quoted
 * scope. */
#define DB_BOOT_STUB_READ UINT32_C(1)
#define DB_BOOT_STUB_WRITE UINT32_C(2)
#define DB_BOOT_STUB_OPEN_BUS 0U
#define DB_BOOT_STUB_RTC 4U
#define DB_BOOT_STUB_SQ 6U
#define DB_BOOT_STUB_CACHE 7U

typedef struct db_boot_stub {
    uint32_t address;     /* physical address of the window */
    uint32_t size;        /* window size in bytes; 0 only for the open-bus wildcard */
    uint8_t width;        /* 1, 2 or 4; 0 = any width */
    uint8_t access;       /* DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE */
    const char *evidence; /* the published evidence label */
    const char *scope;    /* names the device and the later phase that will model it */
} db_boot_stub;

static const db_boot_stub boot_stubs[] = {
    { UINT32_C(0x00000000), UINT32_C(0x00000000), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "open-bus-declared", "unmapped data window; the declared open-bus value 0 is accepted and recorded and is not a hardware claim" },
    { UINT32_C(0x005f6800), UINT32_C(0x00003800), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "accepted-and-recorded", "Holly PVR G1 and Maple register window; the G1 task file security DMA and Holly INTC are modeled in Phase 44; the PVR range is modeled in Phase 45 and unknown PVR offsets are recorded in counters.last_device_write; Maple and the remaining registers are accepted and recorded" },
    { UINT32_C(0x00700000), UINT32_C(0x00002801), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "accepted-and-recorded", "AICA register window; accepted and recorded in Phase 43 and modeled in a later audio phase" },
    { UINT32_C(0x00800000), UINT32_C(0x00200000), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "accepted-and-recorded", "AICA sound RAM window; accepted and recorded in Phase 43 and modeled in a later audio phase" },
    { UINT32_C(0xffc80000), UINT32_C(0x0000002c), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "fixed-synthetic-rtc", "SH-4 RTC block; fixed synthetic values are accepted and recorded in Phase 43 and a real clock is not modeled" },
    { UINT32_C(0xff000000), UINT32_C(0x01000000), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "accepted-and-recorded", "SH-4 on-chip peripheral window; TMU1 and TMU2 are modeled in Phase 44 and the remaining on-chip peripherals are accepted and recorded" },
    { UINT32_C(0xe0000000), UINT32_C(0x04000000), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "sq-accepted", "store-queue window; every address aliases two 32-byte queues and no cache-hit or write-back semantics are claimed" },
    { UINT32_C(0xf0000000), UINT32_C(0x01000000), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "cache-array-accepted", "instruction cache address array; accepts and records writes only and no cache-hit invalidation or write-back semantics are claimed" },
    { UINT32_C(0xf1000000), UINT32_C(0x01000000), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "cache-array-accepted", "instruction cache data array; accepts and records writes only and no cache-hit invalidation or write-back semantics are claimed" },
    { UINT32_C(0xf4000000), UINT32_C(0x01000000), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "cache-array-accepted", "operand cache address array; accepts and records writes only and no cache-hit invalidation or write-back semantics are claimed" },
    { UINT32_C(0xf5000000), UINT32_C(0x01000000), 0U, DB_BOOT_STUB_READ | DB_BOOT_STUB_WRITE, "cache-array-accepted", "operand cache data array; accepts and records writes only and no cache-hit invalidation or write-back semantics are claimed" },
};
#define DB_BOOT_STUB_COUNT (sizeof(boot_stubs) / sizeof(boot_stubs[0]))

/* The boot profile's declared SR is 0x700000F0; initialize replays the declared registers and
 * clears the probe counters so reset and re-attach are deterministic. */

db_status db_set_firmware(db_machine *machine, const uint8_t *bios, const uint8_t *flash) {
    if (machine == NULL || machine->firmware_attach != 0U) return DB_INVALID_ARGUMENT;
    if (machine->boot == 0U) return DB_UNSUPPORTED;
    if ((bios == NULL) != (flash == NULL)) return DB_INVALID_ARGUMENT;
    machine->firmware_attach = 1U;
    if (bios == NULL) {
        machine->firmware_present = 0U;
        machine->state.loaded = 0U;
        machine->firmware_attach = 0U;
        return DB_OK;
    }
    /* The one setup call: initialize replays the declared boot registers and clears the counters,
     * then both spans are copied together and the machine is marked loaded at the reset vector. */
    initialize(machine);
    memcpy(machine->bios, bios, DB_BIOS_BYTES);
    memcpy(machine->flash, flash, DB_FLASH_BYTES);
    machine->firmware_present = 1U;
    machine->state.loaded = 1U;
    machine->state.pc = DB_BOOT_RESET_PC;
    machine->firmware_attach = 0U;
    return DB_OK;
}

db_status db_get_probe_counters(const db_machine *machine, db_probe_counters *out) {
    if (machine == NULL || out == NULL) return DB_INVALID_ARGUMENT;
    if (machine->boot == 0U) return DB_UNSUPPORTED;
    /* dma_starts and dma_completions stay zero until DMA is Phase 44; ta_writes counts accepted
     * TA-window stores and PREF drains from Phase 45 and no command is parsed. */
    *out = machine->counters;
    return DB_OK;
}

/* The declared open-bus window: an unmapped data access reads 0 and a write is accepted and
 * recorded. Instruction fetch never resolves through it; the CPU unit keeps the fetch fault. */
static db_memory_kind boot_open_bus(uint32_t *offset) {
    *offset = DB_BOOT_INDEX(DB_BOOT_WINDOW_OPEN_BUS, 0U);
    return DB_MEMORY_BOOT;
}

static db_memory_kind boot_window(uint32_t window, uint32_t offset, uint32_t *out) {
    *out = DB_BOOT_INDEX(window, offset);
    return DB_MEMORY_BOOT;
}

static uint32_t boot_tmu_read(const db_machine *machine, int index);
static int boot_tmu_write(db_machine *machine, int index, uint32_t value);
static uint32_t boot_dmac_read(const db_machine *machine, uint32_t offset, unsigned width);
static void boot_dmac_write(db_machine *machine, uint32_t offset, unsigned width, uint32_t value);
static int boot_maple_index(uint32_t physical, size_t length);
static uint32_t boot_maple_read(const db_machine *machine, int index);
static void boot_maple_write(db_machine *machine, int index, uint32_t value);
static int boot_bsc_offset(uint32_t physical, size_t length);
static uint32_t boot_bsc_read(const db_machine *machine, uint32_t offset, unsigned width);
static void boot_bsc_write(db_machine *machine, uint32_t offset, unsigned width, uint32_t value);

/* The GD-DMA register block inside HOLLY's G1 interface (System Architecture §2.6.3 and §8.4.1.3).
 * The engine state lives in the GD unit; this maps the physical address to its register index. */
static int gd_dma_register(uint32_t physical) {
    switch (physical) {
    case UINT32_C(0x005f74a0): return DB_GD_DMA_GDRC;
    case UINT32_C(0x005f74b8): return DB_GD_DMA_APRO;
    case UINT32_C(0x005f7404): return DB_GD_DMA_STAR;
    case UINT32_C(0x005f7408): return DB_GD_DMA_LEN;
    case UINT32_C(0x005f740c): return DB_GD_DMA_DIR;
    case UINT32_C(0x005f7414): return DB_GD_DMA_EN;
    case UINT32_C(0x005f7418): return DB_GD_DMA_ST;
    case UINT32_C(0x005f74f4): return DB_GD_DMA_STARD;
    case UINT32_C(0x005f74f8): return DB_GD_DMA_LEND;
    default: return -1;
    }
}

/* The SH-4 TMU register file (manual §12.2): TSTR, the three channels' TCOR/TCNT/TCR and IPRA. The
 * width is part of the match, so a narrower access falls through to the stub row. */
enum db_tmu_register {
    DB_TMU_TSTR = 0, DB_TMU_TCOR0, DB_TMU_TCNT0, DB_TMU_TCR0,
    DB_TMU_TCOR1, DB_TMU_TCNT1, DB_TMU_TCR1, DB_TMU_TCOR2, DB_TMU_TCNT2, DB_TMU_TCR2, DB_TMU_IPRA, DB_TMU_ICR
};

static int boot_tmu_index(uint32_t physical, size_t width) {
    if (width == 1U && physical == UINT32_C(0xffd80004)) return DB_TMU_TSTR;
    if (width == 4U) {
        switch (physical) {
        case UINT32_C(0xffd80008): return DB_TMU_TCOR0;
        case UINT32_C(0xffd8000c): return DB_TMU_TCNT0;
        case UINT32_C(0xffd80014): return DB_TMU_TCOR1;
        case UINT32_C(0xffd80018): return DB_TMU_TCNT1;
        case UINT32_C(0xffd80020): return DB_TMU_TCOR2;
        case UINT32_C(0xffd80024): return DB_TMU_TCNT2;
        default: break;
        }
    }
    if (width == 2U) {
        switch (physical) {
        case UINT32_C(0xffd80010): return DB_TMU_TCR0;
        case UINT32_C(0xffd8001c): return DB_TMU_TCR1;
        case UINT32_C(0xffd80028): return DB_TMU_TCR2;
        case UINT32_C(0xffd00004): return DB_TMU_IPRA;
        case UINT32_C(0xffd00000): return DB_TMU_ICR;
        default: break;
        }
    }
    return -1;
}

/* The SH-4 on-chip DMAC register file at 0xFF800000: three SAR/DAR/DMATCR/CHCR channels and DMAOR.
 * The boot chain writes the 32-bit registers as 16-bit halves, so the window matches any 1, 2 or
 * 4-byte access that stays inside one register and returns the physical offset (register base plus
 * byte lane); the read and write arms merge or extract the lane. */
enum db_dmac_register {
    DB_DMAC_SAR0 = 0, DB_DMAC_DAR0, DB_DMAC_DMATCR0, DB_DMAC_CHCR0,
    DB_DMAC_SAR1, DB_DMAC_DAR1, DB_DMAC_DMATCR1, DB_DMAC_CHCR1,
    DB_DMAC_SAR2, DB_DMAC_DAR2, DB_DMAC_DMATCR2, DB_DMAC_CHCR2, DB_DMAC_DMAOR
};

static int boot_dmac_offset(uint32_t physical, size_t length) {
    if (length == 0U || physical < UINT32_C(0xffa00000)) return -1;
    const uint32_t offset = physical - UINT32_C(0xffa00000);
    if (offset + (uint32_t)length > UINT32_C(0x44)) return -1;
    if ((offset & ~UINT32_C(3)) != ((offset + (uint32_t)length - 1U) & ~UINT32_C(3))) return -1;
    const uint32_t base = offset & ~UINT32_C(3);
    if (base == UINT32_C(0x40)) return (int)offset;
    if (base > UINT32_C(0x2c)) return -1;
    return (int)offset;
}

/* The SH-4 Bus State Controller block at 0xFF800000: the BIOS configures the bus and bit-bangs the
 * GPIO port A/B control and data registers. The whole 0x50-byte block is plain storage with byte-lane
 * merge, except port B's data register (PDTRA, 0xFF800030), which samples pins. The DMAC is at
 * 0xFFA00000, not here. */
static int boot_bsc_offset(uint32_t physical, size_t length) {
    if (length == 0U || physical < UINT32_C(0xff800000)) return -1;
    const uint32_t offset = physical - UINT32_C(0xff800000);
    if (offset + (uint32_t)length > UINT32_C(0x50)) return -1;
    if ((offset & ~UINT32_C(3)) != ((offset + (uint32_t)length - 1U) & ~UINT32_C(3))) return -1;
    return (int)offset;
}

/* Port B's data register is not an echo of its latch. PCTRA (0xFF80002C) holds two control bits per
 * pin: bit 2n = PBnIO (1 = output) and bit 2n+1 = PBnPUP (1 = pull-up off). An output pin reads the
 * bit written to its latch; an input pin reads the external level. PB8/PB9 are the AV-connector cable
 * ID on bits 9:8, declared composite here (3). PB0/PB1 are a tied loopback pair the boot ROM's
 * self-test exercises: driving either pin low makes the other input read low too. */
static uint32_t boot_bsc_pdtra(const db_machine *machine) {
    const uint32_t pctra = machine->bsc[UINT32_C(0x2c) / 4U];
    const uint32_t latch = machine->bsc[UINT32_C(0x30) / 4U] & UINT32_C(0xffff);
    const unsigned pb0_out = (unsigned)(pctra & 1U);
    const unsigned pb1_out = (unsigned)((pctra >> 2U) & 1U);
    unsigned node; /* the tied PB0/PB1 net: a driven latch, else pulled up while either input may pull */
    if (pb0_out != 0U) node = (unsigned)(latch & 1U);
    else if (pb1_out != 0U) node = (unsigned)((latch >> 1U) & 1U);
    else node = ((pctra >> 1U) & 1U) == 0U || ((pctra >> 3U) & 1U) == 0U ? 1U : 0U;
    uint32_t value = 0U;
    for (unsigned pin = 0U; pin < 16U; ++pin) {
        const unsigned io = (unsigned)((pctra >> (2U * pin)) & 1U);
        const unsigned pup = (unsigned)((pctra >> (2U * pin + 1U)) & 1U);
        unsigned level;
        if (io != 0U) level = (unsigned)((latch >> pin) & 1U);
        else if (pin < 2U) level = node;
        else if (pin == 8U || pin == 9U) level = (3U >> (pin - 8U)) & 1U;
        else level = pup == 0U ? 1U : 0U; /* pulled up, else floating low */
        value |= (uint32_t)level << pin;
    }
    return value;
}

static uint32_t boot_bsc_read(const db_machine *machine, uint32_t offset, unsigned width) {
    uint32_t value = machine->bsc[offset / 4U];
    /* PDTRA samples its pins; the rest of the block returns the stored bytes. */
    if ((offset & ~UINT32_C(3)) == UINT32_C(0x30))
        value = (value & UINT32_C(0xffff0000)) | boot_bsc_pdtra(machine);
    const unsigned lane = offset & 3U;
    const uint32_t mask = width >= 4U ? UINT32_C(0xffffffff) : (UINT32_C(1) << (8U * width)) - 1U;
    return (value >> (8U * lane)) & mask;
}

static void boot_bsc_write(db_machine *machine, uint32_t offset, unsigned width, uint32_t value) {
    const unsigned lane = offset & 3U;
    const uint32_t mask = (width >= 4U ? UINT32_C(0xffffffff) : (UINT32_C(1) << (8U * width)) - 1U) << (8U * lane);
    machine->bsc[offset / 4U] = (machine->bsc[offset / 4U] & ~mask) | ((value << (8U * lane)) & mask);
}

/* The physical table. Every row is bounded with span_contains before it is returned, so an access
 * that crosses a window edge falls through to the open bus and is never a partial access. With p3
 * set only the VRAM and RAM rows exist: every other P3 address, including the ROM/flash/register
 * subrange 0xC0000000-0xC3FFFFFF, is open bus for data. The CCR register is checked before the
 * broader P4 stub row so the functional read-back wins, and OCRAM exists only while CCR.ORA is set. */
static db_memory_kind boot_lookup(const db_machine *machine, uint32_t physical, size_t length, int p3,
                                  uint32_t *offset) {
    if (p3 == 0) {
        if (span_contains(physical, length, UINT32_C(0), DB_BIOS_BYTES)) {
            *offset = physical;
            return DB_MEMORY_ROM;
        }
        if (span_contains(physical, length, DB_FLASH_BASE, DB_FLASH_BYTES)) {
            *offset = physical - DB_FLASH_BASE;
            return DB_MEMORY_FLASH;
        }
        if (length == 4U && physical == UINT32_C(0xff00001c))
            return boot_window(DB_BOOT_WINDOW_CCR, 0U, offset);
        if (length == 4U && physical == UINT32_C(0xff000038))
            return boot_window(DB_BOOT_WINDOW_QACR, 0U, offset);
        if (length == 4U && physical == UINT32_C(0xff00003c))
            return boot_window(DB_BOOT_WINDOW_QACR, 1U, offset);
        /* TRA, EXPEVT and INTEVT are live machine state, indices 0 to 2; they win over the on-chip stub row. */
        if (length == 4U && (physical == UINT32_C(0xff000020) || physical == UINT32_C(0xff000024) ||
                             physical == UINT32_C(0xff000028))) {
            *offset = (physical - UINT32_C(0xff000020)) / 4U;
            return DB_MEMORY_SYSTEM;
        }
        if (span_contains(physical, length, UINT32_C(0x005f7000), UINT32_C(0x100)) &&
            db_gd_drive_register(physical | UINT32_C(0xa0000000), (unsigned)length)) {
            *offset = physical | UINT32_C(0xa0000000);
            return DB_MEMORY_G1;
        }
        if (length == 4U && physical == UINT32_C(0x005f74e4))
            return boot_window(DB_BOOT_WINDOW_SECURITY, 0U, offset);
        if (length == 4U && physical == UINT32_C(0x005f74ec))
            return boot_window(DB_BOOT_WINDOW_SECURITY, 1U, offset);
        if (length == 4U) {
            const int dma = gd_dma_register(physical);
            if (dma >= 0) return boot_window(DB_BOOT_WINDOW_GD_DMA, (uint32_t)dma, offset);
            /* The boot chain's own IML/SPG stores reach the Holly model through this window, before the
             * broad 0x005f6800 stub row; the video profile never resolves here. */
            const int intc = holly_register(machine, physical | UINT32_C(0xa0000000));
            if (intc >= 0) return boot_window(DB_BOOT_WINDOW_INTC, (uint32_t)intc, offset);
        }
        /* The boot-only PVR window: the Holly check above keeps an SPG word on its own model, and
         * every other access in the range is accepted and recorded by db_boot_write. */
        if (span_contains(physical, length, DB_BOOT_PVR_PHYSICAL, DB_BOOT_PVR_SIZE))
            return boot_window(DB_BOOT_WINDOW_PVR_LOCAL, physical - DB_BOOT_PVR_PHYSICAL, offset);
        /* The TA FIFO window: direct stores and PREF drains are accepted and counted; no command is parsed. */
        if (span_contains(physical, length, DB_BOOT_TA_PHYSICAL, DB_BOOT_TA_SIZE))
            return boot_window(DB_BOOT_WINDOW_TA_LOCAL, physical - DB_BOOT_TA_PHYSICAL, offset);
        const int dmac = boot_dmac_offset(physical, length);
        if (dmac >= 0) return boot_window(DB_BOOT_WINDOW_DMAC, (uint32_t)dmac, offset);
        const int bsc = boot_bsc_offset(physical, length);
        if (bsc >= 0) return boot_window(DB_BOOT_WINDOW_BSC, (uint32_t)bsc, offset);
        const int maple = boot_maple_index(physical, length);
        if (maple >= 0) return boot_window(DB_BOOT_WINDOW_MAPLE, (uint32_t)maple, offset);
        const int tmu = boot_tmu_index(physical, length);
        if (tmu >= 0) return boot_window(DB_BOOT_WINDOW_TMU, (uint32_t)tmu, offset);
    }
    for (uint32_t i = 0U; i < 4U; ++i) {
        const uint32_t base = DB_BOOT_VRAM_PHYSICAL + i * DB_BOOT_VRAM_STRIDE;
        if (span_contains(physical, length, base, DB_BOOT_VRAM_SIZE))
            return boot_window(DB_BOOT_WINDOW_VRAM, physical - base, offset);
    }
    if (span_contains(physical, length, DB_BOOT_RAM_PHYSICAL, DB_BOOT_RAM_SIZE))
        return boot_window(DB_BOOT_WINDOW_RAM, physical - DB_BOOT_RAM_PHYSICAL, offset);
    if (p3 == 0 && (machine->boot_ccr & UINT32_C(0x20)) != 0U &&
        span_contains(physical, length, UINT32_C(0xfc000000), UINT32_C(0x2000)))
        return boot_window(DB_BOOT_WINDOW_OCRAM, physical - UINT32_C(0xfc000000), offset);
    if (p3 == 0) {
        for (uint32_t i = 1U; i < DB_BOOT_STUB_COUNT; ++i) {
            if (!span_contains(physical, length, boot_stubs[i].address, boot_stubs[i].size)) continue;
            if (i == DB_BOOT_STUB_RTC)
                return boot_window(DB_BOOT_WINDOW_RTC, physical - boot_stubs[i].address, offset);
            if (i == DB_BOOT_STUB_SQ)
                return boot_window(DB_BOOT_WINDOW_SQ, physical & UINT32_C(0x3f), offset);
            if (i >= DB_BOOT_STUB_CACHE)
                return boot_window(DB_BOOT_WINDOW_CACHE, i - DB_BOOT_STUB_CACHE, offset);
            return boot_window(DB_BOOT_WINDOW_STUB, i, offset);
        }
    }
    return boot_open_bus(offset);
}

/* Maps the firmware and every boot window. Only the boot profile with attached firmware resolves;
 * every other machine returns DB_MEMORY_INVALID, and an attached boot machine never returns it.
 * offset carries a firmware byte offset or the encoded boot window index. */
db_memory_kind db_boot_resolve(const db_machine *machine, uint32_t address, size_t length,
                               uint32_t *offset) {
    if (machine->boot == 0U || machine->firmware_present == 0U) return DB_MEMORY_INVALID;
    const uint32_t region = address & DB_BOOT_REGION_MASK;
    if (region == DB_BOOT_REGION_P4) return boot_lookup(machine, address, length, 0, offset);
    uint32_t physical = address & DB_BOOT_PHYSICAL_MASK;
    if (region == DB_BOOT_REGION_P3) return boot_lookup(machine, physical, length, 1, offset);
    if (physical >= DB_BOOT_AREA7_BASE) physical += DB_BOOT_AREA7_P4;
    return boot_lookup(machine, physical, length, 0, offset);
}

/* The fixed synthetic RTC register bytes: RWKCNT 6, RDAYCNT 1, RMONCNT 1 and RYRCNT 0x2000 at its
 * two-byte offset; every other byte, including the alarm registers, is zero. The host clock is never
 * read, so a repeat run reads the same values. */
static uint8_t boot_rtc_byte(uint32_t offset) {
    switch (offset) {
        case UINT32_C(0x10): return 6U;
        case UINT32_C(0x14): return 1U;
        case UINT32_C(0x18): return 1U;
        case UINT32_C(0x1d): return 0x20U;
        default: return 0U;
    }
}

/* The boot Holly read adds VSYNC (bit 13) to SPG_STATUS (index 8): set from the SPG_VBLANK start line up to
 * its end line, wrapping past the last line. The interval is a model value, not measured retail timing. */
static uint32_t boot_holly_read(const db_machine *machine, int index) {
    const uint32_t value = holly_read(machine, index);
    if (index != 8) return value;
    const uint32_t start = machine->boot_spg_vblank & UINT32_C(0x3ff);
    const uint32_t end = (machine->boot_spg_vblank >> 16U) & UINT32_C(0x3ff);
    const uint32_t line = value & UINT32_C(0x3ff);
    const int inside = start <= end ? line >= start && line < end : line >= start || line < end;
    return value | (inside ? UINT32_C(0x2000) : 0U);
}

/* The read-only PVR identification (offset 0) and revision (offset 4), by byte lane. */
static uint32_t boot_pvr_identity(uint32_t offset, unsigned width) {
    const uint32_t value = (offset < 4U ? UINT32_C(0x17fd11db) : UINT32_C(0x11)) >> (8U * (offset & 3U));
    return width >= 4U ? value : value & ((UINT32_C(1) << (8U * width)) - 1U);
}

/* A boot window read: RAM, VRAM and OCRAM bytes, the functional CCR read-back, the fixed synthetic
 * RTC values, and zero for the declared open bus and every other stub window. A device or register
 * read records its address; a plain memory read does not. */
uint32_t db_boot_read(db_machine *machine, uint32_t address, unsigned width, int index) {
    const uint32_t window = DB_BOOT_WINDOW((uint32_t)index);
    const uint32_t offset = DB_BOOT_OFFSET((uint32_t)index);
    const uint8_t *source = window == DB_BOOT_WINDOW_RAM ? machine->scene_ram :
        window == DB_BOOT_WINDOW_VRAM ? machine->scene_vram :
        window == DB_BOOT_WINDOW_OCRAM ? machine->boot_ocram : NULL;
    uint32_t value = 0U;
    if (source != NULL) {
        for (unsigned i = 0U; i < width; ++i) value |= (uint32_t)source[(size_t)offset + i] << (8U * i);
        if (window == DB_BOOT_WINDOW_OCRAM) machine->counters.last_device_read = address;
    } else if (window == DB_BOOT_WINDOW_CCR) {
        machine->counters.last_device_read = address;
        value = machine->boot_ccr & ~UINT32_C(0x00000808);
    } else if (window == DB_BOOT_WINDOW_QACR) {
        machine->counters.last_device_read = address;
        value = machine->boot_qacr[offset];
    } else if (window == DB_BOOT_WINDOW_SQ || window == DB_BOOT_WINDOW_CACHE) {
        machine->counters.last_device_read = address;
    } else if (window == DB_BOOT_WINDOW_RTC) {
        machine->counters.last_device_read = address;
        for (unsigned i = 0U; i < width; ++i)
            value |= (uint32_t)boot_rtc_byte(offset + i) << (8U * i);
    } else if (window == DB_BOOT_WINDOW_SECURITY) {
        machine->counters.last_device_read = address;
        value = offset == 1U ? db_gd_security_state(machine) : 0U;
    } else if (window == DB_BOOT_WINDOW_GD_DMA) {
        machine->counters.last_device_read = address;
        value = db_gd_dma_read(machine, (int)offset);
    } else if (window == DB_BOOT_WINDOW_INTC) {
        machine->counters.last_device_read = address;
        value = boot_holly_read(machine, (int)offset);
    } else if (window == DB_BOOT_WINDOW_TMU) {
        machine->counters.last_device_read = address;
        value = boot_tmu_read(machine, (int)offset);
    } else if (window == DB_BOOT_WINDOW_DMAC) {
        machine->counters.last_device_read = address;
        value = boot_dmac_read(machine, offset, width);
    } else if (window == DB_BOOT_WINDOW_BSC) {
        machine->counters.last_device_read = address;
        value = boot_bsc_read(machine, offset, width);
    } else if (window == DB_BOOT_WINDOW_MAPLE) {
        machine->counters.last_device_read = address;
        value = boot_maple_read(machine, (int)offset);
    } else if (window == DB_BOOT_WINDOW_PVR_LOCAL) {
        machine->counters.last_device_read = address;
        switch (offset) {
        case UINT32_C(0x44): value = machine->pvr_fb_cfg_1; break;
        case UINT32_C(0x50): value = machine->pvr_fb_addr; break;
        case UINT32_C(0x5c): value = machine->pvr_fb_size; break;
        case UINT32_C(0xd4): value = machine->pvr_fb_cfg_2; break; /* SPG_CONTROL */
        case UINT32_C(0x54): value = machine->cable; break;
        case UINT32_C(0x60): value = machine->seq; break;
        case UINT32_C(0xdc): value = machine->boot_spg_vblank; break;
        default: value = offset < 8U ? boot_pvr_identity(offset, width) : 0U; break; /* other offsets are recorded, not latched */
        }
    } else if (window == DB_BOOT_WINDOW_TA_LOCAL) {
        machine->counters.last_device_read = address;
    } else if (window == DB_BOOT_WINDOW_STUB) {
        machine->counters.last_device_read = address;
    }
    return value;
}

/* A boot window write: RAM, VRAM and OCRAM bytes, the CCR store, the declared open bus, the fixed
 * RTC and every other stub window accept and record, and the RTC counters never change. Nothing here
 * can refuse, so a refused access never partially mutates a window. */
int db_boot_write(db_machine *machine, uint32_t address, unsigned width, int index, uint32_t value,
                  db_stop *fault) {
    const uint32_t window = DB_BOOT_WINDOW((uint32_t)index);
    const uint32_t offset = DB_BOOT_OFFSET((uint32_t)index);
    uint8_t *destination = window == DB_BOOT_WINDOW_RAM ? machine->scene_ram :
        window == DB_BOOT_WINDOW_VRAM ? machine->scene_vram :
        window == DB_BOOT_WINDOW_OCRAM ? machine->boot_ocram : NULL;
    if (destination != NULL) {
        for (unsigned i = 0U; i < width; ++i)
            destination[(size_t)offset + i] = (uint8_t)(value >> (8U * i));
        if (window == DB_BOOT_WINDOW_OCRAM) machine->counters.last_device_write = address;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_SECURITY) {
        if (offset != 0U || width != 4U) {
            *fault = DB_STOP_STORE_FAULT;
            return 0;
        }
        db_gd_security_arm(machine, value);
        machine->counters.last_device_write = address;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_GD_DMA) {
        if (width != 4U) {
            *fault = DB_STOP_STORE_FAULT;
            return 0;
        }
        db_gd_dma_write(machine, (int)offset, value);
        machine->counters.last_device_write = address;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_INTC) {
        if (width != 4U || holly_write(machine, (int)offset, value) == 0) {
            *fault = DB_STOP_UNSUPPORTED_OPCODE;
            return 0;
        }
        machine->counters.last_device_write = address;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_TMU) {
        if (boot_tmu_write(machine, (int)offset, value) == 0) {
            *fault = DB_STOP_UNSUPPORTED_OPCODE;
            return 0;
        }
        machine->counters.last_device_write = address;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_DMAC) {
        boot_dmac_write(machine, offset, width, value);
        machine->counters.last_device_write = address;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_BSC) {
        boot_bsc_write(machine, offset, width, value);
        machine->counters.last_device_write = address;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_MAPLE) {
        boot_maple_write(machine, (int)offset, value);
        machine->counters.last_device_write = address;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_PVR_LOCAL) {
        /* The SH-4 bus accepts byte and word stores to the PVR's 32-bit registers and the register
         * latches the addressed byte lane, exactly as boot_bsc_write does; a narrower store is not
         * discarded. FB_R_CFG2 and unknown offsets are recorded, not latched. */
        const unsigned lane = offset & 3U;
        const uint32_t mask = (width >= 4U ? UINT32_C(0xffffffff)
                                          : (UINT32_C(1) << (8U * width)) - 1U) << (8U * lane);
        const uint32_t merged = (value << (8U * lane)) & mask;
        uint32_t *latch = NULL;
        switch (offset & ~UINT32_C(3)) {
        case UINT32_C(0x44): latch = &machine->pvr_fb_cfg_1; break;
        case UINT32_C(0x50): latch = &machine->pvr_fb_addr; break;
        case UINT32_C(0x5c): latch = &machine->pvr_fb_size; break;
        case UINT32_C(0xdc): latch = &machine->boot_spg_vblank; break;
        case UINT32_C(0xd4): latch = &machine->pvr_fb_cfg_2; break; /* SPG_CONTROL */
        case UINT32_C(0x54): latch = &machine->cable; break; /* FB_R_SOF2 */
        case UINT32_C(0x60): latch = &machine->seq; break; /* FB_W_SOF1 */
        default: break; /* FB_R_CFG2 and unknown offsets are recorded, not latched */
        }
        if (latch != NULL) *latch = (*latch & ~mask) | merged;
        ++machine->counters.pvr_writes;
        machine->counters.last_device_write = address;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_TA_LOCAL) {
        ++machine->counters.ta_writes;
        machine->counters.last_device_write = address;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_CCR) {
        machine->boot_ccr = value;
    } else if (window == DB_BOOT_WINDOW_QACR) {
        machine->boot_qacr[offset] = value;
    } else if (window == DB_BOOT_WINDOW_SQ) {
        /* The whole window aliases the two 32-byte queues: bit 5 selects the queue and bits 4:0 the
         * byte offset, so a narrower or crossing write wraps at the 64-byte boundary. */
        for (unsigned i = 0U; i < width; ++i) {
            const uint32_t at = (offset + i) & UINT32_C(0x3f);
            machine->boot_sq[at >> 5U][at & UINT32_C(0x1f)] = (uint8_t)(value >> (8U * i));
        }
    }
    machine->counters.last_device_write = address;
    return 1;
}

/* A byte copy of a boot window: RAM, VRAM and OCRAM bytes, the CCR read-back, the fixed RTC bytes,
 * and zero for the declared open bus and every other stub window. The host read path records no
 * probe event; a guest read goes through boot_read. */
int db_boot_read_bytes(const db_machine *machine, uint32_t address, int index, uint8_t *destination,
                       size_t length) {
    (void)address;
    const uint32_t window = DB_BOOT_WINDOW((uint32_t)index);
    const uint32_t offset = DB_BOOT_OFFSET((uint32_t)index);
    const uint8_t *source = window == DB_BOOT_WINDOW_RAM ? machine->scene_ram :
        window == DB_BOOT_WINDOW_VRAM ? machine->scene_vram :
        window == DB_BOOT_WINDOW_OCRAM ? machine->boot_ocram : NULL;
    if (source != NULL) {
        memcpy(destination, source + (size_t)offset, length);
        return 1;
    }
    if (window == DB_BOOT_WINDOW_CCR) {
        const uint32_t value = machine->boot_ccr & ~UINT32_C(0x00000808);
        for (size_t i = 0U; i < length; ++i) destination[i] = (uint8_t)(value >> (8U * i));
        return 1;
    }
    if (window == DB_BOOT_WINDOW_QACR) {
        const uint32_t value = machine->boot_qacr[offset];
        for (size_t i = 0U; i < length; ++i) destination[i] = (uint8_t)(value >> (8U * i));
        return 1;
    }
    if (window == DB_BOOT_WINDOW_SECURITY) {
        const uint32_t value = offset == 1U ? db_gd_security_state(machine) : 0U;
        for (size_t i = 0U; i < length; ++i) destination[i] = (uint8_t)(value >> (8U * i));
        return 1;
    }
    if (window == DB_BOOT_WINDOW_GD_DMA) {
        const uint32_t value = db_gd_dma_read(machine, (int)offset);
        for (size_t i = 0U; i < length; ++i) destination[i] = (uint8_t)(value >> (8U * i));
        return 1;
    }
    if (window == DB_BOOT_WINDOW_INTC) {
        const uint32_t value = boot_holly_read(machine, (int)offset);
        for (size_t i = 0U; i < length; ++i) destination[i] = (uint8_t)(value >> (8U * i));
        return 1;
    }
    if (window == DB_BOOT_WINDOW_TMU) {
        const uint32_t value = boot_tmu_read(machine, (int)offset);
        for (size_t i = 0U; i < length; ++i) destination[i] = (uint8_t)(value >> (8U * i));
        return 1;
    }
    if (window == DB_BOOT_WINDOW_DMAC) {
        for (size_t i = 0U; i < length; ++i)
            destination[i] = (uint8_t)boot_dmac_read(machine, offset + (uint32_t)i, 1U);
        return 1;
    }
    if (window == DB_BOOT_WINDOW_BSC) {
        for (size_t i = 0U; i < length; ++i)
            destination[i] = (uint8_t)boot_bsc_read(machine, offset + (uint32_t)i, 1U);
        return 1;
    }
    if (window == DB_BOOT_WINDOW_MAPLE) {
        const uint32_t value = boot_maple_read(machine, (int)offset);
        for (size_t i = 0U; i < length; ++i) destination[i] = (uint8_t)(value >> (8U * i));
        return 1;
    }
    if (window == DB_BOOT_WINDOW_PVR_LOCAL) {
        uint32_t value = 0U;
        switch (offset) {
        case UINT32_C(0x44): value = machine->pvr_fb_cfg_1; break;
        case UINT32_C(0x50): value = machine->pvr_fb_addr; break;
        case UINT32_C(0x5c): value = machine->pvr_fb_size; break;
        case UINT32_C(0xd4): value = machine->pvr_fb_cfg_2; break; /* SPG_CONTROL */
        case UINT32_C(0x54): value = machine->cable; break;
        case UINT32_C(0x60): value = machine->seq; break;
        case UINT32_C(0xdc): value = machine->boot_spg_vblank; break;
        default: if (offset < 8U) value = boot_pvr_identity(offset, (unsigned)length); break;
        }
        for (size_t i = 0U; i < length; ++i)
            destination[i] = i < 4U ? (uint8_t)(value >> (8U * i)) : 0U;
        return 1;
    }
    if (window == DB_BOOT_WINDOW_TA_LOCAL) {
        for (size_t i = 0U; i < length; ++i) destination[i] = 0U;
        return 1;
    }
    for (size_t i = 0U; i < length; ++i)
        destination[i] = window == DB_BOOT_WINDOW_RTC ? boot_rtc_byte(offset + (uint32_t)i) : 0U;
    return 1;
}

const uint8_t *db_boot_source(const db_machine *machine, db_memory_kind kind) {
    return kind == DB_MEMORY_ROM ? machine->bios : machine->flash;
}

/* PREF in the store-queue range: select the queue from bit 5 of the address and compose the physical
 * destination from the queue's QACR area bits and the address bits. The whole 32-byte span is
 * classified before any byte is written, so a crossing or read-only destination is refused with
 * nothing retired or mutated. RAM, VRAM and OCRAM receive the bytes; a stub or open-bus destination
 * is accepted and recorded; ROM and flash are the named store fault. */
int db_boot_pref_drain(db_machine *machine, uint32_t address, db_stop *stop) {
    const uint32_t queue = (address >> 5U) & 1U;
    const uint32_t destination = ((machine->boot_qacr[queue] & UINT32_C(0x1c)) << 24U) |
        (address & UINT32_C(0x03ffffe0));
    uint32_t encoded = 0U;
    uint32_t first = 0U;
    const db_memory_kind kind = boot_resolve(machine, destination, 32U, &encoded);
    const db_memory_kind first_kind = boot_resolve(machine, destination, 1U, &first);
    if (kind == DB_MEMORY_ROM || kind == DB_MEMORY_FLASH || kind != first_kind || encoded != first) {
        *stop = DB_STOP_STORE_FAULT;
        return 0;
    }
    const uint32_t window = DB_BOOT_WINDOW(encoded);
    if (window == DB_BOOT_WINDOW_RAM || window == DB_BOOT_WINDOW_VRAM ||
        window == DB_BOOT_WINDOW_OCRAM) {
        for (uint32_t i = 0U; i < 32U; i += 4U) {
            uint32_t chunk = 0U;
            for (unsigned b = 0U; b < 4U; ++b)
                chunk |= (uint32_t)machine->boot_sq[queue][(i + b) & 31U] << (8U * b);
            db_stop ignored = DB_STOP_STORE_FAULT;
            (void)boot_write(machine, destination + i, 4U, (int)(encoded + i), chunk, &ignored);
        }
        return 1;
    }
    if (window == DB_BOOT_WINDOW_TA_LOCAL) {
        /* A drained span to the TA FIFO is sunk, not written: one count for the 32-byte span. */
        ++machine->counters.ta_writes;
        machine->counters.last_device_write = destination;
        return 1;
    }
    machine->counters.last_device_write = destination;
    return 1;
}

/* The TMU0 model moved here from the Core: tmu_ticks, tmu_divisor, tmu_count, tmu_arm,
 * tmu_refresh, tmu_fire, tmu_request, tmu_level and tmu_write. tmu_count and tmu_write stay
 * reachable from the Core through the db_tmu_count and db_tmu_write aliases. */
#define DB_TCR_UNF UINT32_C(0x100)
#define DB_TCR_UNIE UINT32_C(0x20)
#define DB_TCR_TPSC UINT32_C(7)
/* Declared synthetic TMU0 time model, not a hardware timing claim: Pck = Iclk / 4 and one Iclk
 * per retired instruction, so TCNT0 decrements once per this many retired instructions for TPSC
 * 0, 1 and 2. A period is TCOR + 1 ticks. */
static const uint32_t tmu_ticks[3] = {16U, 64U, 256U};

static uint64_t tmu_divisor(const db_machine *machine) {
    const uint32_t select = machine->tmu_tcr & DB_TCR_TPSC;
    return tmu_ticks[select > 2U ? 0U : select];
}

/* TCNT0 as of the retired count before the reading instruction (manual pre-decrement rule). An
 * underflow is fired at the boundary where it falls due, so no underflow is pending in between. */
uint32_t tmu_count(const db_machine *machine, uint64_t retired) {
    if (machine->tmu_str0 == 0U || retired <= machine->tmu_anchor) return machine->tmu_tcnt;
    const uint64_t ticks = (retired - machine->tmu_anchor) / tmu_divisor(machine);
    return ticks >= machine->tmu_tcnt ? 0U : machine->tmu_tcnt - (uint32_t)ticks;
}

/* Starts counting from anchor with TCNT as stored; saturates and disarms past UINT64_MAX. */
static void tmu_arm(db_machine *machine, uint64_t anchor) {
    const uint64_t span = ((uint64_t)machine->tmu_tcnt + 1U) * tmu_divisor(machine);
    machine->tmu_anchor = anchor;
    machine->tmu_event = anchor + span;
    machine->tmu_armed = span <= UINT64_MAX - anchor ? 1U : 0U;
}

/* TMU1 and TMU2 are per-channel copies of the same synthetic model beside TMU0. */
static void tmu_refresh(db_machine *machine);
static uint64_t tmu_extra_divisor(uint32_t tcr) {
    const uint32_t select = tcr & DB_TCR_TPSC;
    return tmu_ticks[select > 2U ? 0U : select];
}

static uint32_t tmu_extra_count(const db_machine *machine, int channel, uint64_t retired) {
    const uint32_t str = channel == 1 ? machine->tmu_str1 : machine->tmu_str2;
    const uint32_t tcnt = channel == 1 ? machine->tmu1_tcnt : machine->tmu2_tcnt;
    const uint32_t tcr = channel == 1 ? machine->tmu1_tcr : machine->tmu2_tcr;
    const uint64_t anchor = channel == 1 ? machine->tmu1_anchor : machine->tmu2_anchor;
    if (str == 0U || retired <= anchor) return tcnt;
    const uint64_t ticks = (retired - anchor) / tmu_extra_divisor(tcr);
    return ticks >= tcnt ? 0U : tcnt - (uint32_t)ticks;
}

static void tmu_extra_arm(db_machine *machine, int channel, uint64_t anchor) {
    const uint32_t tcnt = channel == 1 ? machine->tmu1_tcnt : machine->tmu2_tcnt;
    const uint64_t span = ((uint64_t)tcnt + 1U) * tmu_extra_divisor(channel == 1 ? machine->tmu1_tcr : machine->tmu2_tcr);
    if (channel == 1) {
        machine->tmu1_anchor = anchor;
        machine->tmu1_event = anchor + span;
        machine->tmu1_armed = span <= UINT64_MAX - anchor ? 1U : 0U;
    } else {
        machine->tmu2_anchor = anchor;
        machine->tmu2_event = anchor + span;
        machine->tmu2_armed = span <= UINT64_MAX - anchor ? 1U : 0U;
    }
}

static void tmu_extra_fire(db_machine *machine, int channel) {
    const uint32_t armed = channel == 1 ? machine->tmu1_armed : machine->tmu2_armed;
    const uint64_t event = channel == 1 ? machine->tmu1_event : machine->tmu2_event;
    if (armed == 0U || event > machine->state.retired) return;
    if (channel == 1) {
        machine->tmu1_tcr |= DB_TCR_UNF;
        machine->tmu1_tcnt = machine->tmu1_tcor;
    } else {
        machine->tmu2_tcr |= DB_TCR_UNF;
        machine->tmu2_tcnt = machine->tmu2_tcor;
    }
    tmu_extra_arm(machine, channel, event);
}

static uint64_t tmu_extra_wake(const db_machine *machine, int channel, uint64_t wake) {
    const uint32_t tcr = channel == 1 ? machine->tmu1_tcr : machine->tmu2_tcr;
    const uint32_t armed = channel == 1 ? machine->tmu1_armed : machine->tmu2_armed;
    const uint64_t event = channel == 1 ? machine->tmu1_event : machine->tmu2_event;
    if ((tcr & (DB_TCR_UNF | DB_TCR_UNIE)) == (DB_TCR_UNF | DB_TCR_UNIE)) return 0U;
    return armed != 0U && event < wake ? event : wake;
}

static int tmu_extra_request(const db_machine *machine, int channel) {
    const uint32_t tcr = channel == 1 ? machine->tmu1_tcr : machine->tmu2_tcr;
    const uint32_t priority = channel == 1 ? (machine->tmu_ipra >> 8U) & 15U : (machine->tmu_ipra >> 4U) & 15U;
    return (tcr & (DB_TCR_UNF | DB_TCR_UNIE)) == (DB_TCR_UNF | DB_TCR_UNIE) &&
        priority > ((machine->sr >> 4U) & 15U) && (machine->sr & DB_SR_BL) == 0U;
}

static int tmu_extra_level(const db_machine *machine, int channel) {
    const uint32_t tcr = channel == 1 ? machine->tmu1_tcr : machine->tmu2_tcr;
    return (tcr & (DB_TCR_UNF | DB_TCR_UNIE)) == (DB_TCR_UNF | DB_TCR_UNIE) ?
        (int)(channel == 1 ? (machine->tmu_ipra >> 8U) & 15U : (machine->tmu_ipra >> 4U) & 15U) : 0;
}

static void tmu_extra_str(db_machine *machine, int channel, uint32_t str, uint64_t now) {
    uint32_t *current = channel == 1 ? &machine->tmu_str1 : &machine->tmu_str2;
    if (str == *current) return;
    if (channel == 1) machine->tmu1_tcnt = tmu_extra_count(machine, 1, now);
    else machine->tmu2_tcnt = tmu_extra_count(machine, 2, now);
    *current = str;
    if (str != 0U) tmu_extra_arm(machine, channel, now + 1U);
}

static int tmu_extra_write(db_machine *machine, int channel, int index, uint32_t value) {
    const uint64_t now = machine->state.retired;
    if (index == 0) {
        if (channel == 1) machine->tmu1_tcor = value; else machine->tmu2_tcor = value;
    } else if (index == 1) {
        if (channel == 1) {
            machine->tmu1_tcnt = value;
            if (machine->tmu_str1 != 0U) tmu_extra_arm(machine, 1, now + 1U);
        } else {
            machine->tmu2_tcnt = value;
            if (machine->tmu_str2 != 0U) tmu_extra_arm(machine, 2, now + 1U);
        }
    } else {
        if ((value & ~(DB_TCR_UNF | DB_TCR_UNIE | DB_TCR_TPSC)) != 0U || (value & DB_TCR_TPSC) > 2U) return 0;
        uint32_t *tcr = channel == 1 ? &machine->tmu1_tcr : &machine->tmu2_tcr;
        const int rescaled = (value & DB_TCR_TPSC) != (*tcr & DB_TCR_TPSC);
        if (rescaled) {
            if (channel == 1) machine->tmu1_tcnt = tmu_extra_count(machine, 1, now);
            else machine->tmu2_tcnt = tmu_extra_count(machine, 2, now);
        }
        *tcr = (*tcr & value & DB_TCR_UNF) | (value & (DB_TCR_UNIE | DB_TCR_TPSC));
        if (rescaled && (channel == 1 ? machine->tmu_str1 : machine->tmu_str2) != 0U)
            tmu_extra_arm(machine, channel, now + 1U);
    }
    tmu_refresh(machine);
    return 1;
}

/* The slow path runs at the run-loop top while a request is asserted (wake 0) or an event is due. */
static void tmu_refresh(db_machine *machine) {
    uint64_t wake = (machine->tmu_tcr & (DB_TCR_UNF | DB_TCR_UNIE)) == (DB_TCR_UNF | DB_TCR_UNIE) ? 0U :
        machine->tmu_armed != 0U ? machine->tmu_event : UINT64_MAX;
    if (machine->boot != 0U) {
        wake = tmu_extra_wake(machine, 1, wake);
        wake = tmu_extra_wake(machine, 2, wake);
    }
    machine->tmu_wake = wake;
}

/* Fires a due underflow (UNF coalesces while set, TCNT reloads from TCOR as of the fire). */
void tmu_fire(db_machine *machine) {
    if (machine->tmu_armed != 0U && machine->tmu_event <= machine->state.retired) {
        machine->tmu_tcr |= DB_TCR_UNF;
        machine->tmu_tcnt = machine->tmu_tcor;
        tmu_arm(machine, machine->tmu_event);
    }
    if (machine->boot != 0U) {
        tmu_extra_fire(machine, 1);
        tmu_extra_fire(machine, 2);
    }
    tmu_refresh(machine);
}

int tmu_request(const db_machine *machine) {
    if ((machine->tmu_tcr & (DB_TCR_UNF | DB_TCR_UNIE)) == (DB_TCR_UNF | DB_TCR_UNIE) &&
        ((machine->tmu_ipra >> 12U) & 15U) > ((machine->sr >> 4U) & 15U) && (machine->sr & DB_SR_BL) == 0U)
        return 1;
    return machine->boot != 0U && (tmu_extra_request(machine, 1) != 0 || tmu_extra_request(machine, 2) != 0);
}

/* The TMU candidate level for the interrupt tie rule: the IPRA field while UNF and UNIE are both set, else 0. */
int tmu_level(const db_machine *machine) {
    int level = (machine->tmu_tcr & (DB_TCR_UNF | DB_TCR_UNIE)) == (DB_TCR_UNF | DB_TCR_UNIE) ? (int)((machine->tmu_ipra >> 12U) & 15U) : 0;
    if (machine->boot != 0U) {
        const int level1 = tmu_extra_level(machine, 1), level2 = tmu_extra_level(machine, 2);
        if (level1 > level) level = level1;
        if (level2 > level) level = level2;
    }
    return level;
}

/* The requesting channel with the highest IPRA priority; TMU0 wins a tie. */
int tmu_pending(const db_machine *machine) {
    int channel = 0;
    int level = (machine->tmu_tcr & (DB_TCR_UNF | DB_TCR_UNIE)) == (DB_TCR_UNF | DB_TCR_UNIE) ? (int)((machine->tmu_ipra >> 12U) & 15U) : 0;
    if (machine->boot != 0U) {
        const int level1 = tmu_extra_level(machine, 1), level2 = tmu_extra_level(machine, 2);
        if (level1 > level) { level = level1; channel = 1; }
        if (level2 > level) { level = level2; channel = 2; }
    }
    return channel;
}

/* Validates, then mutates; returns 0 for an unsupported value with nothing changed. A change to
 * the counter value, the prescaler or STR0 restarts the tick phase at the write (anchor = retired
 * + 1); a TCOR write and UNF or UNIE only writes leave the phase alone. */
int tmu_write(db_machine *machine, int index, uint32_t value) {
    const uint64_t now = machine->state.retired;
    if (index == 3) {
        const uint32_t allowed = machine->boot != 0U ? UINT32_C(7) : UINT32_C(1);
        if ((value & ~allowed) != 0U) return 0;
        const uint32_t str0 = value & UINT32_C(1);
        if (str0 != machine->tmu_str0) {
            machine->tmu_tcnt = tmu_count(machine, now);
            machine->tmu_str0 = str0;
            machine->tmu_armed = 0U;
            if (str0 != 0U) tmu_arm(machine, now + 1U);
        }
        if (machine->boot != 0U) {
            tmu_extra_str(machine, 1, (value >> 1U) & 1U, now);
            tmu_extra_str(machine, 2, (value >> 2U) & 1U, now);
        }
    } else if (index == 4) {
        machine->tmu_tcor = value;
    } else if (index == 5) {
        machine->tmu_tcnt = value;
        if (machine->tmu_str0 != 0U) tmu_arm(machine, now + 1U);
    } else if (index == 6) {
        if ((value & ~(DB_TCR_UNF | DB_TCR_UNIE | DB_TCR_TPSC)) != 0U || (value & DB_TCR_TPSC) > 2U) return 0;
        const int rescaled = (value & DB_TCR_TPSC) != (machine->tmu_tcr & DB_TCR_TPSC);
        if (rescaled) machine->tmu_tcnt = tmu_count(machine, now);
        machine->tmu_tcr = (machine->tmu_tcr & value & DB_TCR_UNF) | (value & (DB_TCR_UNIE | DB_TCR_TPSC));
        if (rescaled && machine->tmu_str0 != 0U) tmu_arm(machine, now + 1U);
    } else {
        machine->tmu_ipra = value;
    }
    tmu_refresh(machine);
    return 1;
}

/* The boot TMU window's read and write: TCNT0/1/2 return the model count for the channel, the other
 * registers return or store their fields, and a refused write mutates nothing. */
static uint32_t boot_tmu_read(const db_machine *machine, int index) {
    switch (index) {
    case DB_TMU_TSTR: return (machine->tmu_str0 & 1U) | (machine->tmu_str1 << 1U) | (machine->tmu_str2 << 2U);
    case DB_TMU_TCOR0: return machine->tmu_tcor;
    case DB_TMU_TCNT0: return tmu_count(machine, machine->state.retired);
    case DB_TMU_TCR0: return machine->tmu_tcr;
    case DB_TMU_TCOR1: return machine->tmu1_tcor;
    case DB_TMU_TCNT1: return tmu_extra_count(machine, 1, machine->state.retired);
    case DB_TMU_TCR1: return machine->tmu1_tcr;
    case DB_TMU_TCOR2: return machine->tmu2_tcor;
    case DB_TMU_TCNT2: return tmu_extra_count(machine, 2, machine->state.retired);
    case DB_TMU_TCR2: return machine->tmu2_tcr;
    case DB_TMU_ICR: return machine->sh_icr;
    default: return machine->tmu_ipra;
    }
}

static int boot_tmu_write(db_machine *machine, int index, uint32_t value) {
    switch (index) {
    case DB_TMU_TSTR: return tmu_write(machine, 3, value);
    case DB_TMU_TCOR0: return tmu_write(machine, 4, value);
    case DB_TMU_TCNT0: return tmu_write(machine, 5, value);
    case DB_TMU_TCR0: return tmu_write(machine, 6, value);
    case DB_TMU_IPRA: return tmu_write(machine, 7, value);
    case DB_TMU_TCOR1: return tmu_extra_write(machine, 1, 0, value);
    case DB_TMU_TCNT1: return tmu_extra_write(machine, 1, 1, value);
    case DB_TMU_TCR1: return tmu_extra_write(machine, 1, 2, value);
    case DB_TMU_TCOR2: return tmu_extra_write(machine, 2, 0, value);
    case DB_TMU_TCNT2: return tmu_extra_write(machine, 2, 1, value);
    case DB_TMU_TCR2: return tmu_extra_write(machine, 2, 2, value);
    case DB_TMU_ICR: machine->sh_icr = value & UINT32_C(0xffff); return 1;
    default: return 0;
    }
}

/* The SH-4 on-chip DMAC: a CHCR start (DE set, TE clear) completes instantly as a bounded
 * memory-to-memory move. The boot chain's poll reads CHCR waiting for TE, so a completion must
 * leave DMATCR zero and TE set. A span outside guest RAM or a count over the 64 KiB cap completes
 * with TE set and DMATCR zero but moves nothing; that is declared accepted-not-modelled, never a
 * fault, and no byte is ever written outside guest RAM. */
#define DB_DMAC_CHCR_DE UINT32_C(1)
#define DB_DMAC_CHCR_TE UINT32_C(2)
#define DB_DMAC_CHCR_TS UINT32_C(0xc)
#define DB_DMAC_CAP UINT32_C(65536)

static uint32_t dmac_unit(uint32_t chcr) {
    switch ((chcr & DB_DMAC_CHCR_TS) >> 2U) {
    case 0: return 1U;
    case 1: return 2U;
    case 2: return 4U;
    default: return 1U; /* the reserved encoding is declared as a byte transfer */
    }
}

static int dmac_ram_span(const db_machine *machine, uint32_t address, uint32_t length, uint32_t *offset) {
    uint32_t encoded = 0U;
    if (boot_resolve(machine, address, length, &encoded) != DB_MEMORY_BOOT) return 0;
    if (DB_BOOT_WINDOW(encoded) != DB_BOOT_WINDOW_RAM) return 0;
    *offset = DB_BOOT_OFFSET(encoded);
    return 1;
}

static void boot_dmac_start(db_machine *machine, db_dmac_channel *channel) {
    const uint64_t bytes = (uint64_t)channel->dmatcr * dmac_unit(channel->chcr);
    uint32_t source = 0U, destination = 0U;
    if (bytes != 0U && bytes <= DB_DMAC_CAP &&
        dmac_ram_span(machine, channel->sar, (uint32_t)bytes, &source) &&
        dmac_ram_span(machine, channel->dar, (uint32_t)bytes, &destination))
        memmove(machine->scene_ram + destination, machine->scene_ram + source, (size_t)bytes);
    channel->dmatcr = 0U;
    channel->chcr = (channel->chcr & ~DB_DMAC_CHCR_DE) | DB_DMAC_CHCR_TE;
}

static uint32_t boot_dmac_read(const db_machine *machine, uint32_t offset, unsigned width) {
    const unsigned index = offset >> 2U;
    const unsigned lane = offset & 3U;
    uint32_t value;
    if (index == 16U) {
        value = machine->dmac_or;
    } else {
        const db_dmac_channel *channel = &machine->dmac[index / 4U];
        switch (index & 3U) {
        case 0: value = channel->sar; break;
        case 1: value = channel->dar; break;
        case 2: value = channel->dmatcr; break;
        default: value = channel->chcr; break;
        }
    }
    const uint32_t mask = width >= 4U ? UINT32_C(0xffffffff) : (UINT32_C(1) << (8U * width)) - 1U;
    return (value >> (8U * lane)) & mask;
}

static void boot_dmac_write(db_machine *machine, uint32_t offset, unsigned width, uint32_t value) {
    const unsigned index = offset >> 2U;
    const unsigned lane = offset & 3U;
    const uint32_t mask = (width >= 4U ? UINT32_C(0xffffffff) : (UINT32_C(1) << (8U * width)) - 1U) << (8U * lane);
    const uint32_t placed = (value << (8U * lane)) & mask;
    if (index == 16U) {
        machine->dmac_or = ((machine->dmac_or & ~mask) | placed) & ~UINT32_C(0x6);
        return;
    }
    db_dmac_channel *channel = &machine->dmac[index / 4U];
    uint32_t *field;
    switch (index & 3U) {
    case 0: field = &channel->sar; break;
    case 1: field = &channel->dar; break;
    case 2: field = &channel->dmatcr; break;
    default: field = &channel->chcr; break;
    }
    *field = (*field & ~mask) | placed;
    if (field == &channel->dmatcr) *field &= UINT32_C(0xffffff);
    if (field == &channel->chcr) {
        /* Only DE/TE/IE/SEL/RS/TS (bits 0-6) are writable; the boot chain's hardware probe writes a
         * full word and expects the masked read-back (0xA510 reads back as 0x10). */
        *field &= UINT32_C(0x7f);
        if ((*field & DB_DMAC_CHCR_DE) != 0U && (*field & DB_DMAC_CHCR_TE) == 0U)
            boot_dmac_start(machine, channel);
    }
}

/* The Holly Maple DMA registers the boot chain uses to enumerate controllers: MDSTAR (0x04), MDTSEL
 * (0x10), MDEN (0x14) and MDST (0x18). A start with the bus enabled completes instantly with an
 * empty (no-device) enumeration response and latches the Maple DMA source (ISTNRM bit 12); the
 * BIOS's own IML decides whether that becomes an interrupt. The scene profile keeps its own
 * controller-response model. */
static int boot_maple_index(uint32_t physical, size_t length) {
    if (length != 4U) return -1;
    switch (physical) {
    case UINT32_C(0x005f6c04): return 0;
    case UINT32_C(0x005f6c10): return 1;
    case UINT32_C(0x005f6c14): return 2;
    case UINT32_C(0x005f6c18): return 3;
    default: return -1;
    }
}

static uint32_t boot_maple_read(const db_machine *machine, int index) {
    switch (index) {
    case 0: return machine->maple_mdstar;
    case 1: return machine->maple_mdtsel;
    case 2: return machine->maple_mden;
    default: return machine->maple_mdst;
    }
}

static void boot_maple_write(db_machine *machine, int index, uint32_t value) {
    switch (index) {
    case 0: machine->maple_mdstar = value; break;
    case 1: machine->maple_mdtsel = value; break;
    case 2: machine->maple_mden = value; break;
    default:
        if (value != 0U && machine->maple_mden == 1U) {
            machine->maple_mdst = 0U;
            machine->holly.ist |= UINT32_C(1) << 12U;
            holly_refresh(machine);
        } else {
            machine->maple_mdst = value;
        }
        break;
    }
}
