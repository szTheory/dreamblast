#ifndef DREAMBLAST_DB_INTERNAL_H
#define DREAMBLAST_DB_INTERNAL_H

/* Private, never installed. The machine layout and the test bus seam live here so that a test
 * program can link the shipped library and set private state. A bus replaces fetch, data and
 * PC-relative literal access; alignment and privilege checks stay above it. Write values arrive
 * masked to the access width. A machine created by db_create has no bus (NULL). */
#include "dreamblast/dreamblast.h"

#define DB_AICA_COMMON_WORD UINT32_C(0x2800)
#define DB_AICA_REGISTER_WORDS (DB_AICA_COMMON_WORD / 4U + 1U)
/* SR layout from SH7750 sec. 2.2.4: MD RB BL FD M Q IMASK S T. state.t is the only T. */
#define DB_SR_MASK UINT32_C(0x700083f3)
#define DB_SR_M UINT32_C(0x200)
#define DB_SR_Q UINT32_C(0x100)
#define DB_SR_MD UINT32_C(0x40000000)
#define DB_SR_RB UINT32_C(0x20000000)
#define DB_SR_BL UINT32_C(0x10000000)
#define DB_SR_INITIAL UINT32_C(0x400000f0)
/* FPSCR layout from SH7750 sec. 6.2.3: FR SZ PR DN cause enable flag RM. Writes keep the low 22 bits. */
#define DB_FPSCR_MASK UINT32_C(0x003fffff)
#define DB_FPSCR_FR UINT32_C(0x00200000)
#define DB_FPSCR_SZ UINT32_C(0x00100000)
#define DB_FPSCR_PR UINT32_C(0x00080000)
#define DB_FPSCR_DN UINT32_C(0x00040000)
#define DB_FPSCR_ENABLE UINT32_C(0x00000f80)
#define DB_FPSCR_RM UINT32_C(3)
#define DB_FPSCR_INITIAL UINT32_C(0x00040001)
/* The ELF boot profile declares round-to-nearest with DN set: the low RM bits are zero. */
#define DB_ELF_FPSCR_INITIAL UINT32_C(0x00040000)
#define DB_FPU_CANONICAL_NAN UINT32_C(0x7fbfffff)
#define DB_AICA_REGISTER_BASE UINT32_C(0xa0700000)
#define DB_AICA_SOUND_BASE UINT32_C(0xa0800000)
#define DB_AICA_SOUND_SIZE UINT32_C(0x00200000)
#define DB_INTEVT_HOLLY6 UINT32_C(0x320)
#define DB_INTEVT_HOLLY4 UINT32_C(0x360)
#define DB_INTEVT_HOLLY2 UINT32_C(0x3a0)

typedef enum db_memory_kind {
    DB_MEMORY_INVALID = 0,
    DB_MEMORY_RAM,
    DB_MEMORY_VRAM,
    DB_MEMORY_PVR,
    DB_MEMORY_MAPLE,
    DB_MEMORY_AICA_REGISTER,
    DB_MEMORY_AICA_SOUND,
    DB_MEMORY_SYSTEM,
    DB_MEMORY_BUS,
    DB_MEMORY_SERIAL, /* program profile only: the serial registers, index 0 to 7 */
    DB_MEMORY_CCR,    /* program and video profiles: the cache control register */
    DB_MEMORY_HOLLY,  /* video profile only: the nine Holly words, guest side only, index 0 to 8 */
    DB_MEMORY_CABLE,  /* video profile only: the cable port long (index 0) and word (index 1) */
    DB_MEMORY_SEQ,    /* video profile only: the eight ordered register stores, index 0 to 7, never loaded */
    DB_MEMORY_G1,     /* disc and boot profiles: guest-side GD-ROM task-file registers */
    DB_MEMORY_ROM,    /* boot profile only: the 2 MiB BIOS ROM, index is the physical offset */
    DB_MEMORY_FLASH,  /* boot profile only: the 128 KiB flash, index is the physical offset */
    DB_MEMORY_BOOT    /* boot profile only: every other mapped window, index is the encoded window and offset */
} db_memory_kind;

/* Boot window encoding: an 8-bit window id in bits [31:24] and a 24-bit offset in bits [23:0].
 * RAM, VRAM and OCRAM carry a byte offset; STUB carries the boot_stubs[] row index; CCR, QACR, SQ,
 * CACHE and RTC carry a register, queue or array index; OPEN_BUS carries zero. The offset never
 * names a host address: it indexes the window the resolver returned. */
#define DB_BOOT_WINDOW_OPEN_BUS UINT32_C(0)
#define DB_BOOT_WINDOW_RAM UINT32_C(1)
#define DB_BOOT_WINDOW_VRAM UINT32_C(2)
#define DB_BOOT_WINDOW_OCRAM UINT32_C(3)
#define DB_BOOT_WINDOW_CCR UINT32_C(4)
#define DB_BOOT_WINDOW_QACR UINT32_C(5)
#define DB_BOOT_WINDOW_SQ UINT32_C(6)
#define DB_BOOT_WINDOW_CACHE UINT32_C(7)
#define DB_BOOT_WINDOW_STUB UINT32_C(8)
#define DB_BOOT_WINDOW_RTC UINT32_C(9)
#define DB_BOOT_WINDOW_SECURITY UINT32_C(10)
#define DB_BOOT_WINDOW_GD_DMA UINT32_C(11)
#define DB_BOOT_WINDOW_INTC UINT32_C(12)
#define DB_BOOT_WINDOW_TMU UINT32_C(13)
#define DB_BOOT_WINDOW_DMAC UINT32_C(14)
#define DB_BOOT_WINDOW_MAPLE UINT32_C(15)
#define DB_BOOT_WINDOW_BSC UINT32_C(16)
#define DB_BOOT_INDEX(window, offset) ((((uint32_t)(window)) & UINT32_C(0xff)) << 24U | \
                                       ((uint32_t)(offset) & UINT32_C(0xffffff)))
#define DB_BOOT_WINDOW(value) (((uint32_t)(value) >> 24U) & UINT32_C(0xff))
#define DB_BOOT_OFFSET(value) ((uint32_t)(value) & UINT32_C(0xffffff))
/* Holly interrupt status, the three level masks and the declared progressive SPG schedule (all synthetic time).
 * The boot profile adds the ISTEXT/ISTERR banks and the per-level EXT/ERR masks; the video profile reads ISTEXT
 * and ISTERR as zero and keeps the NRM-only level computation. */
typedef struct db_holly {
    uint32_t ist, ist_err, ist_ext, iml[3], iml_ext[3], iml_err[3], vint, load, running; /* iml/ext/err: IML2, IML4, IML6 */
    uint64_t anchor, pix[2], frame, wake; /* next event pixel for the in line then the out line; wake 0 retests each step */
} db_holly;

typedef struct db_bus {
    uint16_t (*fetch)(void *context, uint32_t address);
    uint32_t (*read)(void *context, uint32_t address, unsigned width);
    void (*write)(void *context, uint32_t address, unsigned width, uint32_t value);
    void *context;
} db_bus;
/* The polled SPI/ATA task file. `sector` is the SPI media status (0x82 present, 0x07 absent) and is
 * never written by an ATA phase; `ata_*` carry the ATA post-reset task file and the Set Features
 * values. `byte_count` is the SPI host byte count and the ATA cylinder low/high read outside a
 * packet. */
typedef struct db_gd_drive {
    uint64_t deadline;
    uint32_t position, length, chunk_end, head_fad;
    uint16_t byte_count;
    uint8_t phase, packet_size, features, sector, select, control, sense, asc, ascq;
    uint8_t ata_error, cyl_lo, cyl_hi, ata_count, ata_sector;
    uint8_t mode[10], packet[12], data[16U * DB_SECTOR_RAW_BYTES];
} db_gd_drive;

/* The GD-DMA register index (src/db_boot.c maps the physical address). SB_GDAPRO and SB_G1GDRC are
 * write-only; SB_GDSTARD and SB_GDLEND are read-only. */
enum db_gd_dma_register {
    DB_GD_DMA_STAR = 0, DB_GD_DMA_LEN, DB_GD_DMA_DIR, DB_GD_DMA_EN, DB_GD_DMA_ST,
    DB_GD_DMA_STARD, DB_GD_DMA_LEND, DB_GD_DMA_APRO, DB_GD_DMA_GDRC
};

/* The GD-DMA engine: start/length/direction from the registers, active is SB_GDEN, busy is SB_GDST,
 * completed is SB_GDLEND, current is SB_GDSTARD. pending/start_requested/fad/count/form hold a
 * deferred CD_READ until the drive has data. */
typedef struct db_gd_dma {
    uint32_t start, length, direction, active, busy, completed, current;
    uint32_t apro, gdrc;
    uint32_t pending, start_requested, fad, count, form;
} db_gd_dma;

typedef struct db_gd_state {
    uint32_t present, in_reader; /* disc profile mark; set while the host reader runs */
    db_sector_read read;
    void *context;
    db_disc_layout layout;
    uint32_t ready, mode[3], outstanding, next_id, state, error[4];
    uint32_t size, destination, count, fad, area;
    uint32_t sec_armed, sec_state, sec_accum, sec_fold, sec_eadr, sec_bytes, sec_expected, sec_failed;
    db_gd_drive drive;
    db_gd_dma dma;
} db_gd_state;

/* One SH-4 on-chip DMA channel: source, destination, transfer count and control. */
typedef struct db_dmac_channel { uint32_t sar, dar, dmatcr, chcr; } db_dmac_channel;

struct db_machine {
    db_snapshot state;
    uint8_t diagnostic_ram[DB_RAM_SIZE];
    uint8_t diagnostic_image[DB_RAM_SIZE];
    uint8_t *scene_ram;
    uint8_t *scene_image;
    uint8_t *scene_vram;
    uint8_t *scene_sound_ram;
    uint32_t aica_registers[DB_AICA_REGISTER_WORDS];
    db_scene_input input;
    uint64_t audio_sample_position;
    uint32_t voice_active;
    uint32_t voice_started;
    uint32_t voice_loop;
    uint32_t voice_lsa;
    uint32_t voice_lea;
    uint32_t voice_start_address;
    uint32_t voice_cursor;
    uint32_t maple_mdstar;
    uint32_t maple_mdtsel;
    uint32_t maple_mden;
    uint32_t maple_mdst;
    size_t image_length;
    size_t image_capacity; /* retained image bytes, sized from profile.image_max in db_create */
    uint32_t image_address;
    uint32_t image_entry;
    uint32_t pvr_fb_cfg_1;
    uint32_t pvr_fb_cfg_2;
    uint32_t pvr_fb_addr;
    uint32_t pvr_fb_size, boot_spg_vblank;
    uint64_t source_revision;
    uint32_t video; /* the video profile is the scene profile plus Holly */
    db_holly holly;
    uint32_t cable, seq; /* video profile: the cable port long and the next ordered register store */
    uint32_t scene, program, elf, pr; /* program: large RAM, the exit rule, the uncached alias and the serial devices; elf: the declared ELF boot profile */
    uint8_t serial[DB_SERIAL_CAPACITY]; /* transmit capture, oldest byte first; instant transmit, no FIFO, no timing */
    uint64_t serial_offset; /* stream offset of the oldest pending byte */
    uint32_t serial_pending, serial_rate, serial_scscr, serial_scfcr;
    db_gd_state gd;
    uint8_t *bios; /* boot profile: copied DB_BIOS_BYTES span, outside the reset-cleared fields */
    uint8_t *flash; /* boot profile: copied DB_FLASH_BYTES span, outside the reset-cleared fields */
    uint32_t boot; /* the boot profile mark */
    uint32_t firmware_present; /* set by a successful attach and kept across reset */
    uint32_t firmware_attach; /* set while db_set_firmware runs, so a nested call is refused */
    uint32_t boot_ccr; /* boot profile: the cache control register, read back with bits 3 and 11 forced 0 */
    uint32_t boot_qacr[2]; /* boot profile: QACR0 and QACR1, stored as written */
    uint8_t boot_sq[2][32]; /* boot profile: the two 32-byte store queues behind 0xE0000000-0xE3FFFFFF */
    uint8_t boot_ocram[8192]; /* boot profile: the 8 KiB on-chip RAM behind both aliases, cleared by reset */
    db_probe_counters counters; /* probe observations; initialize clears them */
    uint32_t sr, ssr, spc, sgr, vbr, gbr, dbr, mach, macl;
    uint32_t boot_sr, boot_vbr, boot_fpscr, boot_pr, boot_t; /* declared boot state replayed by initialize */
    uint32_t expevt, intevt, tra;
    uint32_t bank[8];
    uint32_t fr[32]; /* single-precision registers: physical bank 0 then bank 1; FPSCR.FR picks the register view */
    uint32_t fpscr, fpul;
    uint32_t tmu_str0, tmu_str1, tmu_str2, tmu_tcor, tmu_tcnt, tmu_tcr, tmu_ipra, tmu_armed;
    uint64_t tmu_anchor, tmu_event, tmu_wake;
    uint32_t tmu1_tcor, tmu1_tcnt, tmu1_tcr, tmu1_armed, tmu2_tcor, tmu2_tcnt, tmu2_tcr, tmu2_armed;
    uint64_t tmu1_anchor, tmu1_event, tmu2_anchor, tmu2_event;
    db_dmac_channel dmac[3]; /* boot profile: the SH-4 on-chip DMA channels 0-2 */
    uint32_t dmac_or, sh_icr, bsc[20]; /* boot profile: DMAOR with NMIF and AE forced clear, the SH-4 INTC ICR, and the BSC block */
    const db_bus *bus;
    uint8_t decode[65536]; /* 0: no row for the word in this profile, else the row index plus one */
};

/* Cross-unit functions carry the db_ prefix at link level; the alias macros keep the unit text
 * unchanged. The CPU unit reaches the bus, memory map and timer only through these. */
#define resolve_memory db_resolve_memory
#define load_u32 db_load_u32
#define tmu_fire db_tmu_fire
#define tmu_request db_tmu_request
#define tmu_level db_tmu_level
#define tmu_count db_tmu_count
#define tmu_write db_tmu_write
#define tmu_pending db_tmu_pending
#define holly_register db_holly_register
#define holly_read db_holly_read
#define holly_write db_holly_write
#define holly_fire db_holly_fire
#define holly_level db_holly_level
#define holly_refresh db_holly_refresh
#define holly_reset db_holly_reset
#define read_bus db_read_bus
#define write_bus db_write_bus
#define initialize db_initialize
#define boot_resolve db_boot_resolve
#define boot_source db_boot_source
#define boot_read db_boot_read
#define boot_write db_boot_write
#define boot_read_bytes db_boot_read_bytes
#define boot_pref_drain db_boot_pref_drain
#define fpu_add db_fpu_add
#define fpu_mul db_fpu_mul
#define fpu_div db_fpu_div
#define fpu_fmac db_fpu_fmac
#define fpu_sqrt db_fpu_sqrt
#define fpu_from_int db_fpu_from_int
#define fpu_trunc db_fpu_trunc

static inline int span_contains(uint32_t address, size_t length, uint32_t base,
                         uint32_t span_size) {
    if (address < base) return 0;
    const uint64_t offset = (uint64_t)address - (uint64_t)base;
    const uint64_t requested = (uint64_t)length;
    if ((size_t)requested != length || offset > (uint64_t)span_size) return 0;
    return requested <= (uint64_t)span_size - offset;
}

static inline int large_ram(const db_machine *machine) {
    return machine->scene != 0U || machine->program != 0U;
}

static inline uint32_t ram_base(const db_machine *machine) {
    return large_ram(machine) ? DB_SCENE_RAM_BASE : DB_RAM_BASE;
}

static inline uint32_t ram_size(const db_machine *machine) {
    return large_ram(machine) ? DB_SCENE_RAM_SIZE : DB_RAM_SIZE;
}

static inline const uint8_t *ram_bytes_const(const db_machine *machine) {
    return large_ram(machine) ? machine->scene_ram : machine->diagnostic_ram;
}

/* Program and video profiles: 0xAC000000 to 0xACFFFFFF is the RAM view at 0x8C000000 (SH7750 sec. 3.3.1, the upper three bits
 * dropped). Instruction fetch and PC-relative reads use it; every other address is returned unchanged. */
static inline uint32_t alias_view(const db_machine *machine, uint32_t address) {
    return (machine->program != 0U || machine->video != 0U) && address >= UINT32_C(0xac000000) && address <= UINT32_C(0xacffffff) ?
        address - UINT32_C(0x20000000) : address;
}

/* A device without a listed read: the cache register and every serial register except SCFSR2 and SCLSR2. */
static inline int read_refused(db_memory_kind kind, int index) {
    return kind == DB_MEMORY_CCR || kind == DB_MEMORY_SEQ || (kind == DB_MEMORY_SERIAL && index != 4 && index != 7);
}

static inline int is_maple_address(uint32_t address) {
    return address >= UINT32_C(0xa05f6c00) && address <= UINT32_C(0xa05f6c1f);
}

static inline int is_aica_register_address(uint32_t address) {
    return address >= DB_AICA_REGISTER_BASE &&
        address <= DB_AICA_REGISTER_BASE + DB_AICA_COMMON_WORD;
}

static inline int is_aica_sound_address(uint32_t address) {
    return address >= DB_AICA_SOUND_BASE &&
        address <= DB_AICA_SOUND_BASE + DB_AICA_SOUND_SIZE;
}

/* Fills machine->decode from the row table for the instance profile; db_create calls it once. */
void db_decode_init(db_machine *machine);
db_memory_kind resolve_memory(const db_machine *machine, uint32_t address, size_t length,
                              unsigned width, int allow_pvr, int allow_system, int *pvr_index);
uint32_t load_u32(const uint8_t *bytes);
void tmu_fire(db_machine *machine);
int tmu_request(const db_machine *machine);
int tmu_level(const db_machine *machine);
uint32_t tmu_count(const db_machine *machine, uint64_t retired);
int tmu_write(db_machine *machine, int index, uint32_t value);
int tmu_pending(const db_machine *machine);
int holly_register(const db_machine *machine, uint32_t address);
uint32_t holly_read(const db_machine *machine, int index);
int holly_write(db_machine *machine, int index, uint32_t value);
void holly_fire(db_machine *machine);
int holly_level(const db_machine *machine);
void holly_refresh(db_machine *machine);
void holly_reset(db_machine *machine);
uint32_t read_bus(db_machine *machine, db_memory_kind kind, uint32_t address,
                  unsigned width, int pvr_index);
int write_bus(db_machine *machine, db_memory_kind kind, uint32_t address, unsigned width,
              int pvr_index, uint32_t value, db_stop *fault);
/* Boot unit (src/db_boot.c). initialize replays the declared state and clears the probe counters;
 * boot_resolve maps the firmware ranges and every boot window and boot_source names the buffer behind
 * a resolved kind. boot_read, boot_write and boot_read_bytes serve one DB_MEMORY_BOOT window through
 * its encoded index. */
void initialize(db_machine *machine);
db_memory_kind boot_resolve(const db_machine *machine, uint32_t address, size_t length,
                            uint32_t *offset);
const uint8_t *boot_source(const db_machine *machine, db_memory_kind kind);
uint32_t boot_read(db_machine *machine, uint32_t address, unsigned width, int index);
int boot_write(db_machine *machine, uint32_t address, unsigned width, int index, uint32_t value,
               db_stop *fault);
int boot_read_bytes(const db_machine *machine, uint32_t address, int index, uint8_t *destination,
                    size_t length);
/* The boot PREF drain: 32 bytes from the selected store queue to the QACR-composed address. Returns
 * 1 when every byte is accepted and 0 when the destination is not wholly writable, with *stop set
 * and no register, memory or counter mutation. */
int boot_pref_drain(db_machine *machine, uint32_t address, db_stop *stop);
uint32_t fpu_add(uint32_t a, uint32_t b, unsigned rounding);
uint32_t fpu_mul(uint32_t a, uint32_t b, unsigned rounding);
uint32_t fpu_div(uint32_t a, uint32_t b, unsigned rounding);
uint32_t fpu_fmac(uint32_t a, uint32_t b, uint32_t c, unsigned rounding);
uint32_t fpu_sqrt(uint32_t a, unsigned rounding);
uint32_t fpu_from_int(uint32_t value, unsigned rounding);
uint32_t fpu_trunc(uint32_t bits);

/* GD-ROM syscall layer (src/db_gd_sys.c). Reset clears drive and request state and keeps the reader. */
void db_gd_sys_reset(db_machine *machine);
int db_gd_sys_hit(const db_machine *machine, uint32_t pc);
db_stop db_gd_sys_call(db_machine *machine, uint32_t pc);
const db_disc_track *db_gd_find_track(const db_disc_layout *layout, uint32_t lba);
db_sector_status db_gd_read_sector(db_machine *machine, uint32_t lba, db_sector_form form,
                                   uint8_t *output, size_t capacity);

void db_gd_drive_reset(db_machine *machine);
int db_gd_drive_register(uint32_t address, unsigned width);
uint32_t db_gd_drive_read(db_machine *machine, uint32_t address);
void db_gd_drive_write(db_machine *machine, uint32_t address, uint32_t value);
void db_gd_drive_tick(db_machine *machine);

/* The GD-DMA registers (src/db_gd_g1.c), reached through DB_BOOT_WINDOW_GD_DMA. A start validates the
 * destination and the SB_GDAPRO range, streams from db_gd_read_sector, and latches ISTNRM bit 14 or
 * ISTERR bit 12/13; delivery is plan 03. */
uint32_t db_gd_dma_read(const db_machine *machine, int index);
void db_gd_dma_write(db_machine *machine, int index, uint32_t value);

/* G1 security: the exact checksum state machine (src/db_gd_g1.c). arm resets it at EADR, feed
 * accumulates a guest BIOS data value and compares at the trailer, state returns 0/2/3. */
void db_gd_security_arm(db_machine *machine, uint32_t eadr);
void db_gd_security_feed(db_machine *machine, uint32_t address, unsigned width, uint32_t value);
uint32_t db_gd_security_state(const db_machine *machine);

#endif
