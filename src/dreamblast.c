#include "db_internal.h"
#include "dreamblast_build.h"

#include <stdlib.h>
#include <string.h>

#define DB_MAPLE_MDSTAR UINT32_C(0xa05f6c04)
#define DB_MAPLE_MDTSEL UINT32_C(0xa05f6c10)
#define DB_MAPLE_MDEN UINT32_C(0xa05f6c14)
#define DB_MAPLE_MDST UINT32_C(0xa05f6c18)
#define DB_MAPLE_PHYSICAL_BASE UINT32_C(0x0c000000)
#define DB_MAPLE_PHYSICAL_SIZE UINT32_C(0x01000000)
#define DB_MAPLE_PHYSICAL_END (DB_MAPLE_PHYSICAL_BASE + DB_MAPLE_PHYSICAL_SIZE)
#define DB_MAPLE_TABLE_WORDS UINT32_C(3)
#define DB_MAPLE_FUNCTION_GETCOND UINT32_C(0x01000000)
#define DB_MAPLE_DESCRIPTOR UINT32_C(0x80000001)
#define DB_AICA_CTL_KEYON UINT32_C(0x0000c000)
#define DB_AICA_CTL_KEYON_LOOP UINT32_C(0x0000c200)
#define DB_AICA_DIRECT_SEND UINT32_C(0x00000f00)
#define DB_P4_TRA UINT32_C(0xff000020)
#define DB_P4_EXPEVT UINT32_C(0xff000024)
#define DB_P4_INTEVT UINT32_C(0xff000028)
#define DB_P4_TSTR UINT32_C(0xffd80004)
#define DB_P4_TCOR0 UINT32_C(0xffd80008)
#define DB_P4_TCNT0 UINT32_C(0xffd8000c)
#define DB_P4_TCR0 UINT32_C(0xffd80010)
#define DB_P4_IPRA UINT32_C(0xffd00004)
#define DB_P4_CCR UINT32_C(0xff00001c)
#define DB_P4_SERIAL UINT32_C(0xffe80000)

const char *db_build_identity(void) { return DB_COMPILED_BUILD_ID; }

static uint8_t *ram_bytes(db_machine *machine) {
    return large_ram(machine) ? machine->scene_ram : machine->diagnostic_ram;
}

static uint8_t *image_bytes(db_machine *machine) {
    return large_ram(machine) ? machine->scene_image : machine->diagnostic_image;
}

static size_t image_capacity(const db_machine *machine) {
    return machine->image_capacity;
}

static int pvr_register(uint32_t address) {
    if (address == DB_PVR_FB_CFG_1) return 0;
    if (address == DB_PVR_FB_CFG_2) return 1;
    if (address == DB_PVR_FB_ADDR) return 2;
    if (address == DB_PVR_FB_SIZE) return 3;
    return -1;
}

static int maple_register(uint32_t address) {
    if (address == DB_MAPLE_MDSTAR) return 0;
    if (address == DB_MAPLE_MDTSEL) return 1;
    if (address == DB_MAPLE_MDEN) return 2;
    if (address == DB_MAPLE_MDST) return 3;
    return -1;
}

static int aica_register(uint32_t address) {
    if (address == DB_AICA_REGISTER_BASE + DB_AICA_COMMON_WORD) return (int)DB_AICA_COMMON_WORD / 4;
    if (address < DB_AICA_REGISTER_BASE || address > DB_AICA_REGISTER_BASE + UINT32_C(0x3c) ||
        ((address - DB_AICA_REGISTER_BASE) & UINT32_C(3)) != 0U) return -1;
    return (int)((address - DB_AICA_REGISTER_BASE) / 4U);
}

static uint32_t pvr_value(const db_machine *machine, int index) {
    switch (index) {
        case 0: return machine->pvr_fb_cfg_1;
        case 1: return machine->pvr_fb_cfg_2;
        case 2: return machine->pvr_fb_addr;
        case 3: return machine->pvr_fb_size;
        default: return 0U;
    }
}

static uint32_t aica_value(const db_machine *machine, int index) {
    return index < 0 || (size_t)index >=
        sizeof(machine->aica_registers) / sizeof(machine->aica_registers[0])
        ? 0U : machine->aica_registers[(size_t)index];
}

static void set_aica_value(db_machine *machine, int index, uint32_t value) {
    if (index >= 0 && (size_t)index <
        sizeof(machine->aica_registers) / sizeof(machine->aica_registers[0]))
        machine->aica_registers[(size_t)index] = value;
}

static void set_pvr_value(db_machine *machine, int index, uint32_t value) {
    switch (index) {
        case 0: machine->pvr_fb_cfg_1 = value; break;
        case 1: machine->pvr_fb_cfg_2 = value; break;
        case 2: machine->pvr_fb_addr = value; break;
        case 3: machine->pvr_fb_size = value; break;
        default: break;
    }
}

/* Private P4 system registers by exact address and width: TRA, EXPEVT, INTEVT, TSTR, TCOR0, TCNT0,
 * TCR0 and IPRA map to indices 0 to 7. Anything else, including other widths, is not a system register. */
static int system_register(uint32_t address, unsigned width) {
    if (width == 4U)
        return address == DB_P4_TRA ? 0 : address == DB_P4_EXPEVT ? 1 : address == DB_P4_INTEVT ? 2 :
            address == DB_P4_TCOR0 ? 4 : address == DB_P4_TCNT0 ? 5 : -1;
    if (width == 2U) return address == DB_P4_TCR0 ? 6 : address == DB_P4_IPRA ? 7 : -1;
    return width == 1U && address == DB_P4_TSTR ? 3 : -1;
}

/* Serial registers by exact address and width: SCSMR2, SCBRR2, SCSCR2, SCFTDR2, SCFSR2, SCFCR2, SCSPTR2 and SCLSR2
 * map to indices 0 to 7. Anything else, including other widths, is not a serial register. */
static int serial_register(uint32_t address, unsigned width) {
    static const uint8_t offsets[8] = {0x00U, 0x04U, 0x08U, 0x0cU, 0x10U, 0x18U, 0x20U, 0x24U};
    static const uint8_t widths[8] = {2U, 1U, 2U, 1U, 2U, 2U, 2U, 2U};
    for (int i = 0; i < 8; ++i)
        if (address == DB_P4_SERIAL + offsets[i] && width == widths[i]) return i;
    return -1;
}

/* Video profile register sequence: the stores of the outside example that no Holly or display word takes, accepted only in this
 * order with these values (index 2: needs the 640x480 control word, indexes 3 to 7: the 640x480 size word); loads never. */
static const uint32_t seq_words[8][2] = {{UINT32_C(0xa05f8008), 0U}, {UINT32_C(0xa05f8040), 0U}, {UINT32_C(0xa05f8054), UINT32_C(0x500)},
    {UINT32_C(0xa05f80d0), UINT32_C(0x100)}, {UINT32_C(0xa05f80f0), UINT32_C(0x240024)}, {UINT32_C(0xa05f80dc), UINT32_C(0x240204)},
    {UINT32_C(0xa05f80ec), UINT32_C(0xa4)}, {UINT32_C(0xa0702c00), 0U}};

db_memory_kind resolve_memory(const db_machine *machine, uint32_t address,
                                     size_t length, unsigned width, int allow_pvr,
                                     int allow_system, int *pvr_index) {
    if (pvr_index != NULL) *pvr_index = -1;
    if (machine->boot != 0U) {
        uint32_t offset = 0U;
        const db_memory_kind firmware = boot_resolve(machine, address, length, &offset);
        if (firmware != DB_MEMORY_INVALID) {
            if (pvr_index != NULL) *pvr_index = (int)offset;
            return firmware;
        }
    }
    if (span_contains(address, length, ram_base(machine), ram_size(machine)))
        return DB_MEMORY_RAM;
    if (machine->gd.present != 0U && allow_system != 0 && length == width && db_gd_drive_register(address, width))
        return DB_MEMORY_G1;
    if (machine->scene != 0U &&
        span_contains(address, length, DB_SCENE_VRAM_BASE, DB_SCENE_VRAM_SIZE))
        return DB_MEMORY_VRAM;
    if (machine->scene != 0U &&
        span_contains(address, length, DB_AICA_SOUND_BASE, DB_AICA_SOUND_SIZE))
        return DB_MEMORY_AICA_SOUND;
    if (machine->scene != 0U && allow_system != 0 && length == width) {
        const int system_index = system_register(address, width);
        if (system_index >= 0) {
            if (pvr_index != NULL) *pvr_index = system_index;
            return DB_MEMORY_SYSTEM;
        }
    }
    if (machine->video != 0U && allow_system != 0 && length == 4U && width == 4U) {
        const int holly_index = holly_register(machine, address);
        if (holly_index >= 0) {
            if (pvr_index != NULL) *pvr_index = holly_index;
            return DB_MEMORY_HOLLY;
        }
    }
    if (machine->video != 0U && allow_system != 0 && length == width) {
        if (width == 4U || width == 2U) {
            const int cable_index = address == UINT32_C(0xff80002c) && width == 4U ? 0 : address == UINT32_C(0xff800030) && width == 2U ? 1 : -1;
            if (cable_index >= 0) {
                if (pvr_index != NULL) *pvr_index = cable_index;
                return DB_MEMORY_CABLE;
            }
        }
        for (int i = 0; i < 8 && width == 4U; ++i)
            if (address == seq_words[i][0]) {
                if (pvr_index != NULL) *pvr_index = i;
                return DB_MEMORY_SEQ;
            }
    }
    if ((machine->program != 0U || machine->video != 0U) && allow_system != 0 && length == width) {
        if (width == 4U && address == DB_P4_CCR) return DB_MEMORY_CCR;
        const int serial_index = machine->program != 0U ? serial_register(address, width) : -1;
        if (serial_index >= 0) {
            if (pvr_index != NULL) *pvr_index = serial_index;
            return DB_MEMORY_SERIAL;
        }
    }
    if (machine->scene != 0U && width == 4U && (address & UINT32_C(3)) == 0U) {
        if (allow_pvr != 0) {
            const int index = maple_register(address);
            if (index >= 0) {
                if (pvr_index != NULL) *pvr_index = index;
                return DB_MEMORY_MAPLE;
            }
        }
        const int aica_index = aica_register(address);
        if (aica_index >= 0) {
            if (pvr_index != NULL) *pvr_index = aica_index;
            return DB_MEMORY_AICA_REGISTER;
        }
    }
    if (allow_pvr != 0 && machine->scene != 0U && width == 4U &&
        (address & UINT32_C(3)) == 0U) {
        const int index = pvr_register(address);
        if (index >= 0) {
            if (pvr_index != NULL) *pvr_index = index;
            return DB_MEMORY_PVR;
        }
    }
    return DB_MEMORY_INVALID;
}

void initialize(db_machine *machine) {
    memset(&machine->state, 0, sizeof(machine->state));
    memset(&machine->counters, 0, sizeof(machine->counters));
    machine->source_revision = 0U;
    machine->pvr_fb_cfg_1 = 0U;
    machine->pvr_fb_cfg_2 = 0U;
    machine->pvr_fb_addr = 0U;
    machine->pvr_fb_size = 0U; machine->boot_spg_vblank = UINT32_C(0x01500104);
    memset(machine->aica_registers, 0, sizeof(machine->aica_registers));
    memset(&machine->input, 0, sizeof(machine->input));
    machine->input.stick_x = UINT8_C(128);
    machine->input.stick_y = UINT8_C(128);
    machine->audio_sample_position = 0U;
    machine->voice_active = 0U;
    machine->voice_started = 0U;
    machine->voice_loop = 0U;
    machine->voice_lsa = 0U;
    machine->voice_lea = 0U;
    machine->voice_start_address = 0U;
    machine->voice_cursor = 0U;
    machine->maple_mdstar = 0U;
    machine->maple_mdtsel = 0U;
    machine->maple_mden = 0U;
    machine->maple_mdst = 0U;
    memset(machine->serial, 0, sizeof(machine->serial));
    machine->serial_offset = 0U;
    machine->cable = machine->seq = 0U;
    machine->serial_pending = machine->serial_rate = machine->serial_scscr = machine->serial_scfcr = 0U;
    memset(ram_bytes(machine), 0, ram_size(machine));
    if (machine->scene != 0U || machine->boot != 0U) memset(machine->scene_vram, 0, DB_SCENE_VRAM_SIZE);
    if (machine->scene != 0U) {
        memset(machine->scene_sound_ram, 0, DB_AICA_SOUND_SIZE);
        machine->state.pc = DB_SCENE_ENTRY;
        machine->state.gpr[15] = DB_SCENE_STACK;
    } else if (machine->program != 0U) {
        machine->state.pc = DB_PROGRAM_ENTRY;
        machine->state.gpr[15] = DB_PROGRAM_STACK;
    } else {
        machine->state.pc = DB_RAM_BASE;
        machine->state.gpr[0] = DB_MAILBOX;
        machine->state.gpr[15] = DB_RAM_BASE + DB_RAM_SIZE - 4U;
    }
    if (machine->boot != 0U) machine->state.pc = DB_BOOT_RESET_PC;
    machine->boot_ccr = 0U;
    memset(machine->boot_qacr, 0, sizeof(machine->boot_qacr));
    memset(machine->boot_sq, 0, sizeof(machine->boot_sq));
    memset(machine->boot_ocram, 0, sizeof(machine->boot_ocram));
    machine->gd.sec_armed = machine->gd.sec_state = machine->gd.sec_accum = machine->gd.sec_fold = 0U;
    machine->gd.sec_eadr = machine->gd.sec_bytes = machine->gd.sec_expected = machine->gd.sec_failed = 0U;
    machine->state.t = machine->boot_t;
    machine->sr = machine->boot_sr;
    machine->pr = machine->boot_pr;
    machine->mach = 0U;
    machine->macl = 0U;
    machine->ssr = machine->spc = machine->sgr = machine->gbr = 0U;
    machine->vbr = machine->boot_vbr;
    machine->expevt = machine->intevt = machine->tra = 0U;
    memset(machine->bank, 0, sizeof(machine->bank));
    memset(machine->fr, 0, sizeof(machine->fr));
    machine->fpscr = machine->boot_fpscr;
    machine->fpul = 0U;
    machine->tmu_tcor = machine->tmu_tcnt = UINT32_MAX;
    machine->tmu_str0 = machine->tmu_tcr = machine->tmu_ipra = machine->tmu_armed = 0U;
    machine->tmu_anchor = machine->tmu_event = 0U;
    machine->tmu_wake = UINT64_MAX;
    machine->tmu_str1 = machine->tmu_str2 = 0U;
    machine->tmu1_tcor = machine->tmu1_tcnt = machine->tmu2_tcor = machine->tmu2_tcnt = UINT32_MAX;
    machine->tmu1_tcr = machine->tmu2_tcr = machine->tmu1_armed = machine->tmu2_armed = 0U;
    machine->tmu1_anchor = machine->tmu1_event = machine->tmu2_anchor = machine->tmu2_event = 0U;
    machine->dmac_or = machine->dbr = machine->sh_icr = 0U;
    memset(machine->dmac, 0, sizeof(machine->dmac)); memset(machine->bsc, 0, sizeof(machine->bsc));
    holly_reset(machine);
    db_gd_sys_reset(machine);
}

db_status db_get_profile(const char *profile_id, db_profile *out) {
    if (profile_id == NULL || out == NULL) return DB_INVALID_ARGUMENT;
    const int video = strcmp(profile_id, DB_VIDEO_PROFILE_ID) == 0;
    const int elf = strcmp(profile_id, DB_ELF_PROFILE_ID) == 0;
    const int disc = strcmp(profile_id, DB_DISC_PROFILE_ID) == 0;
    const int boot = strcmp(profile_id, DB_BOOT_PROFILE_ID) == 0;
    if (strcmp(profile_id, DB_PROFILE_ID) != 0 &&
        strcmp(profile_id, DB_SCENE_PROFILE_ID) != 0 &&
        strcmp(profile_id, DB_PROGRAM_PROFILE_ID) != 0 && !video && !elf && !disc && !boot)
        return DB_UNSUPPORTED;

    db_profile profile = {0};
    profile.id = video ? DB_VIDEO_PROFILE_ID : strcmp(profile_id, DB_SCENE_PROFILE_ID) == 0
        ? DB_SCENE_PROFILE_ID : strcmp(profile_id, DB_PROGRAM_PROFILE_ID) == 0
        ? DB_PROGRAM_PROFILE_ID : elf ? DB_ELF_PROFILE_ID : disc ? DB_DISC_PROFILE_ID :
        boot ? DB_BOOT_PROFILE_ID : DB_PROFILE_ID;
    profile.work_unit = "retired-instruction";
    profile.max_budget = DB_MAX_BUDGET;
    profile.little_endian = 1U;
    if (video || strcmp(profile.id, DB_SCENE_PROFILE_ID) == 0) {
        profile.unsupported = "retail-reset,full-exceptions,cycles,FPU,MMU,caches,other-PVR-registers,3D,timing,firmware,media,full-AICA,full-Maple,persistence,interrupts-other-than-TMU0,TMU1-2,TOCR,input-capture,Holly-INTC,VBlank,retail-timing,cycle-accurate,interrupt-latency,TMU0-time-synthetic,other-P4,SLEEP,user-mode,slot-illegal-exception,exception-reset-state,GBR-DBR-BANK";
        profile.ram_base = DB_SCENE_RAM_BASE;
        profile.ram_size = DB_SCENE_RAM_SIZE;
        profile.entry = DB_SCENE_ENTRY;
        profile.stack = DB_SCENE_STACK;
        profile.vram_base = DB_SCENE_VRAM_BASE;
        profile.vram_size = DB_SCENE_VRAM_SIZE;
        profile.image_max = DB_SCENE_IMAGE_MAX;
        profile.initial_gpr[15] = DB_SCENE_STACK;
        profile.initial_sr = DB_SR_INITIAL & ~UINT32_C(1);
        profile.initial_vbr = 0U;
        profile.initial_fpscr = DB_FPSCR_INITIAL;
        profile.initial_pr = 0U;
        /* The video profile declares the Holly vblank interrupt and the synthetic SPG schedule on top of the scene profile. */
        if (video) profile.unsupported = "retail-reset,full-exceptions,cycles,FPU,MMU,caches,other-PVR-registers,3D,timing,firmware,media,full-AICA,full-Maple,persistence,interrupts-other-than-TMU0-and-Holly-vblank,TMU1-2,TOCR,input-capture,retail-timing,cycle-accurate,interrupt-latency,TMU0-time-synthetic,other-P4,SLEEP,user-mode,slot-illegal-exception,exception-reset-state,GBR-DBR-BANK,SPG-time-synthetic,SPG-wrap-declared,Holly-sources-other-than-vblank,interlace-PAL,HBlank,SPG-STATUS-bits-10-31,SPG-reset-values,spurious-INTEVT-0";
    } else if (strcmp(profile.id, DB_PROGRAM_PROFILE_ID) == 0) {
        /* Boot state, exit address and transmit capture are project declarations, not hardware behavior. */
        profile.unsupported = "BIOS,loader-state,syscalls,system-instructions,interrupts,timers,caches,P2-stores,P2-register-loads,serial-receive,serial-timing,serial-FIFO,flow-control,FPU,MMU,video,audio,input,media,cycles,retail-reset,full-exceptions,firmware,persistence,declared-boot-state,declared-exit-sentinel,instant-transmit-capture";
        profile.ram_base = DB_SCENE_RAM_BASE;
        profile.ram_size = DB_SCENE_RAM_SIZE;
        profile.entry = DB_PROGRAM_ENTRY;
        profile.stack = DB_PROGRAM_STACK;
        profile.image_max = DB_PROGRAM_IMAGE_MAX;
        profile.initial_gpr[15] = DB_PROGRAM_STACK;
        profile.initial_sr = DB_SR_INITIAL & ~UINT32_C(1);
        profile.initial_vbr = 0U;
        profile.initial_fpscr = DB_FPSCR_INITIAL;
        profile.initial_pr = DB_PROGRAM_EXIT;
    } else if (strcmp(profile.id, DB_ELF_PROFILE_ID) == 0) {
        /* Declared direct-load ELF boot state: no device behavior changes, the loader supplies the entry. */
        profile.unsupported = "BIOS,loader-state,syscalls,system-instructions,interrupts,timers,caches,P2-stores,P2-register-loads,serial-receive,serial-timing,serial-FIFO,flow-control,FPU,MMU,video,audio,input,media,cycles,retail-reset,full-exceptions,firmware,persistence,declared-boot-state,declared-elf-boot-state,declared-exit-sentinel,instant-transmit-capture,general-ELF,sections-symbols";
        profile.ram_base = DB_SCENE_RAM_BASE;
        profile.ram_size = DB_SCENE_RAM_SIZE;
        profile.entry = DB_PROGRAM_ENTRY;
        profile.stack = DB_PROGRAM_STACK;
        profile.image_max = DB_ELF_IMAGE_MAX;
        profile.initial_gpr[15] = DB_PROGRAM_STACK;
        profile.initial_sr = DB_SR_INITIAL & ~UINT32_C(1);
        profile.initial_vbr = 0U;
        profile.initial_fpscr = DB_ELF_FPSCR_INITIAL;
        profile.initial_pr = DB_PROGRAM_EXIT;
    } else if (boot) {
        /* Declared BIOS boot state: the host attaches the 2 MiB BIOS and 128 KiB flash; the Core maps
         * them, resets at 0xA0000000 and executes from the reset vector (Phase 43). */
        profile.unsupported = "GD-ROM-DMA,interrupts,timers,cache-hit-semantics,FPU,MMU,video,audio,input,cycles,retail-reset,full-exceptions,persistence,declared-exit-sentinel,serial-capture";
        profile.ram_base = DB_SCENE_RAM_BASE;
        profile.ram_size = DB_SCENE_RAM_SIZE;
        profile.entry = DB_BOOT_RESET_PC;
        profile.stack = DB_PROGRAM_STACK;
        profile.image_max = DB_DISC_IMAGE_MAX;
        profile.initial_gpr[15] = DB_PROGRAM_STACK;
        profile.initial_sr = DB_BOOT_SR_INITIAL;
        profile.initial_vbr = 0U;
        profile.initial_fpscr = DB_FPSCR_INITIAL;
        profile.initial_pr = 0U;
    } else if (disc) {
        /* Declared disc boot state: the host loads the boot sector and boot file; entry skips the boot ROM and the boot sector code. */
        profile.unsupported = "BIOS,flash,bootstrap-execution,GD-ROM-DMA,interrupts,timers,caches,FPU,MMU,video,audio,input,cycles,retail-reset,full-exceptions,firmware,persistence,declared-boot-state,declared-exit-sentinel,instant-transmit-capture";
        profile.ram_base = DB_SCENE_RAM_BASE;
        profile.ram_size = DB_SCENE_RAM_SIZE;
        profile.entry = DB_PROGRAM_ENTRY;
        profile.stack = DB_PROGRAM_STACK;
        profile.image_max = DB_DISC_IMAGE_MAX;
        profile.initial_gpr[15] = DB_PROGRAM_STACK;
        profile.initial_sr = DB_SR_INITIAL & ~UINT32_C(1);
        profile.initial_vbr = UINT32_C(0x8c000000);
        profile.initial_fpscr = DB_FPSCR_INITIAL;
        profile.initial_pr = DB_PROGRAM_EXIT;
    } else {
        profile.unsupported = "retail-reset,full-ram-map,full-exceptions,cycles,FPU,MMU,caches,devices,firmware,media,video,audio,input,persistence,snapshots";
        profile.ram_base = DB_RAM_BASE;
        profile.ram_size = DB_RAM_SIZE;
        profile.entry = DB_RAM_BASE;
        profile.stack = DB_RAM_BASE + DB_RAM_SIZE - 4U;
        profile.mailbox = DB_MAILBOX;
        profile.initial_gpr[0] = DB_MAILBOX;
        profile.initial_gpr[15] = profile.stack;
        profile.initial_sr = DB_SR_INITIAL & ~UINT32_C(1);
        profile.initial_vbr = 0U;
        profile.initial_fpscr = DB_FPSCR_INITIAL;
        profile.initial_pr = 0U;
    }
    *out = profile;
    return DB_OK;
}

db_status db_create(const char *profile_id, db_machine **out) {
    if (out == NULL) return DB_INVALID_ARGUMENT;
    *out = NULL;
    db_profile profile;
    const db_status status = db_get_profile(profile_id, &profile);
    if (status != DB_OK) return status;

    db_machine *machine = calloc(1U, sizeof(*machine));
    if (machine == NULL) return DB_RESOURCE_EXHAUSTED;
    machine->video = strcmp(profile.id, DB_VIDEO_PROFILE_ID) == 0 ? 1U : 0U;
    machine->scene = machine->video != 0U || strcmp(profile.id, DB_SCENE_PROFILE_ID) == 0 ? 1U : 0U;
    machine->elf = strcmp(profile.id, DB_ELF_PROFILE_ID) == 0 ? 1U : 0U;
    machine->boot = strcmp(profile.id, DB_BOOT_PROFILE_ID) == 0 ? 1U : 0U;
    machine->program = (strcmp(profile.id, DB_PROGRAM_PROFILE_ID) == 0 || machine->elf != 0U ||
                        strcmp(profile.id, DB_DISC_PROFILE_ID) == 0 || machine->boot != 0U) ? 1U : 0U;
    machine->gd.present = (strcmp(profile.id, DB_DISC_PROFILE_ID) == 0 || machine->boot != 0U) ? 1U : 0U;
    machine->boot_sr = profile.initial_sr;
    machine->boot_vbr = profile.initial_vbr;
    machine->boot_fpscr = profile.initial_fpscr;
    machine->boot_pr = profile.initial_pr;
    machine->boot_t = profile.initial_t;
    machine->image_capacity = large_ram(machine) ? (size_t)profile.image_max : (size_t)DB_RAM_SIZE;
    if (large_ram(machine)) {
        machine->scene_ram = calloc(1U, DB_SCENE_RAM_SIZE);
        machine->scene_image = calloc(1U, machine->image_capacity);
        /* The boot profile maps the four VRAM windows, so it owns the same 8 MiB buffer the scene
         * profile uses; the AICA sound buffer stays scene-only and is a stub window in boot. */
        if (machine->scene != 0U || machine->boot != 0U)
            machine->scene_vram = calloc(1U, DB_SCENE_VRAM_SIZE);
        if (machine->scene != 0U)
            machine->scene_sound_ram = calloc(1U, DB_AICA_SOUND_SIZE);
        if (machine->scene_ram == NULL || machine->scene_image == NULL ||
            ((machine->scene != 0U || machine->boot != 0U) && machine->scene_vram == NULL) ||
            (machine->scene != 0U && machine->scene_sound_ram == NULL)) {
            free(machine->scene_ram);
            free(machine->scene_image);
            free(machine->scene_vram);
            free(machine->scene_sound_ram);
            free(machine);
            return DB_RESOURCE_EXHAUSTED;
        }
    }
    if (machine->boot != 0U) {
        machine->bios = calloc(1U, DB_BIOS_BYTES);
        machine->flash = calloc(1U, DB_FLASH_BYTES);
        if (machine->bios == NULL || machine->flash == NULL) {
            free(machine->bios);
            free(machine->flash);
            free(machine->scene_ram);
            free(machine->scene_image);
            free(machine->scene_vram);
            free(machine->scene_sound_ram);
            free(machine);
            return DB_RESOURCE_EXHAUSTED;
        }
    }
    db_decode_init(machine);
    initialize(machine);
    *out = machine;
    return DB_OK;
}

void db_destroy(db_machine *machine) {
    if (machine == NULL) return;
    free(machine->scene_ram);
    free(machine->scene_image);
    free(machine->scene_vram);
    free(machine->scene_sound_ram);
    free(machine->bios);
    free(machine->flash);
    free(machine);
}

db_status db_load(db_machine *machine, const uint8_t *bytes, size_t length,
                  uint32_t address, uint32_t entry) {
    if (machine == NULL || bytes == NULL || length == 0U || (length & 1U) != 0U ||
        (address & 1U) != 0U || (entry & 1U) != 0U || length > image_capacity(machine) ||
        !span_contains(address, length, ram_base(machine), ram_size(machine)) ||
        entry < address || (uint64_t)(entry - address) >= (uint64_t)length)
        return DB_INVALID_ARGUMENT;
    /* The ELF profile owns [ram_base, ram_base + 0x4000) for the loader; a direct caller cannot fill it. */
    if (machine->elf != 0U && address < ram_base(machine) + UINT32_C(0x4000))
        return DB_INVALID_ARGUMENT;
    /* The boot profile has no host image: its entry is the attached firmware's reset vector. A direct
     * load would be discarded by db_reset while still marking a firmware-less machine loaded. */
    if (machine->boot != 0U) return DB_INVALID_ARGUMENT;

    initialize(machine);
    memcpy(ram_bytes(machine) + (size_t)(address - ram_base(machine)), bytes, length);
    memset(image_bytes(machine), 0, image_capacity(machine));
    memcpy(image_bytes(machine), bytes, length);
    machine->image_length = length;
    machine->image_address = address;
    machine->image_entry = entry;
    machine->state.pc = entry;
    machine->state.loaded = 1U;
    return DB_OK;
}

db_status db_reset(db_machine *machine) {
    if (machine == NULL || machine->state.loaded == 0U) return DB_INVALID_ARGUMENT;
    initialize(machine);
    if (machine->boot != 0U) {
        /* The boot profile has no host image to replay; the firmware survives reset like a reader. */
        machine->state.pc = DB_BOOT_RESET_PC;
        machine->state.loaded = 1U;
        return DB_OK;
    }
    memcpy(ram_bytes(machine) + (size_t)(machine->image_address - ram_base(machine)),
           image_bytes(machine), machine->image_length);
    machine->state.pc = machine->image_entry;
    machine->state.loaded = 1U;
    return DB_OK;
}

db_status db_inspect(const db_machine *machine, db_snapshot *out) {
    if (machine == NULL || out == NULL) return DB_INVALID_ARGUMENT;
    *out = machine->state;
    return DB_OK;
}

db_status db_read_memory(const db_machine *machine, uint32_t address,
                         uint8_t *destination, size_t length) {
    if (machine == NULL || (destination == NULL && length != 0U))
        return DB_INVALID_ARGUMENT;
    int index = -1;
    db_memory_kind kind = resolve_memory(machine, address, length,
                                         length == 4U ? 4U : 0U, 1, 0, &index);
    if (kind == DB_MEMORY_INVALID) return DB_INVALID_ARGUMENT;
    if (kind == DB_MEMORY_SYSTEM || kind == DB_MEMORY_HOLLY) return DB_INVALID_ARGUMENT;
    if (length == 0U) return DB_OK;
    if (kind == DB_MEMORY_ROM || kind == DB_MEMORY_FLASH) {
        const uint8_t *source = boot_source(machine, kind);
        memcpy(destination, source + (size_t)index, length);
        /* The counter is probe state on a caller-owned machine; the read changes no guest value. */
        if (kind == DB_MEMORY_FLASH) ++((db_machine *)machine)->counters.flash_reads;
        return DB_OK;
    }
    if (kind == DB_MEMORY_BOOT) {
        (void)boot_read_bytes(machine, address, index, destination, length);
        return DB_OK;
    }
    if (kind == DB_MEMORY_PVR) {
        const uint32_t value = pvr_value(machine, index);
        for (unsigned i = 0U; i < 4U; ++i)
            destination[i] = (uint8_t)(value >> (8U * i));
        return DB_OK;
    }
    if (kind == DB_MEMORY_MAPLE) {
        const uint32_t value = index == 0 ? machine->maple_mdstar :
            index == 1 ? machine->maple_mdtsel :
            index == 2 ? machine->maple_mden : machine->maple_mdst;
        for (unsigned i = 0U; i < 4U; ++i)
            destination[i] = (uint8_t)(value >> (8U * i));
        return DB_OK;
    }
    if (kind == DB_MEMORY_AICA_REGISTER) {
        const uint32_t value = aica_value(machine, index);
        for (unsigned i = 0U; i < 4U; ++i)
            destination[i] = (uint8_t)(value >> (8U * i));
        return DB_OK;
    }
    const uint8_t *source = kind == DB_MEMORY_RAM ? ram_bytes_const(machine) :
        kind == DB_MEMORY_AICA_SOUND ? machine->scene_sound_ram : machine->scene_vram;
    const uint32_t base = kind == DB_MEMORY_RAM ? ram_base(machine) :
        kind == DB_MEMORY_AICA_SOUND ? DB_AICA_SOUND_BASE : DB_SCENE_VRAM_BASE;
    memcpy(destination, source + (size_t)(address - base), length);
    return DB_OK;
}

/* Named frame rows: display control with the clock bit masked, write control, size word, geometry, bytes, format.
 * The scene profile matches the first row exactly; the video profile matches either row. */
static const struct { uint32_t control, write, size, width, height, bytes, format; } frame_rows[] = {
    {5U, 9U, UINT32_C(0x0013bc9f), DB_FRAME_WIDTH, DB_FRAME_HEIGHT, DB_FRAME_BYTES, DB_PIXEL_FORMAT_RGB565_LE},
    {1U, 8U, UINT32_C(0x00177d3f), 640U, 480U, DB_FRAME_MAX_BYTES, DB_PIXEL_FORMAT_RGB555_LE}
};

db_status db_copy_framebuffer(const db_machine *machine, uint8_t *destination,
                              size_t capacity, db_framebuffer_snapshot *out) {
    if (machine == NULL || destination == NULL || out == NULL) return DB_INVALID_ARGUMENT;
    if (machine->scene == 0U) return DB_UNSUPPORTED;
    if ((machine->pvr_fb_cfg_1 & 1U) == 0U) return DB_NO_OUTPUT;
    const uint32_t control = machine->video != 0U ? machine->pvr_fb_cfg_1 & ~UINT32_C(0x00800000) : machine->pvr_fb_cfg_1;
    unsigned row = 0U;
    const unsigned rows = machine->video != 0U ? 2U : 1U;
    while (row < rows && (control != frame_rows[row].control || machine->pvr_fb_cfg_2 != frame_rows[row].write ||
                          machine->pvr_fb_size != frame_rows[row].size)) ++row;
    if (row == rows || (machine->pvr_fb_addr & UINT32_C(3)) != 0U ||
        machine->pvr_fb_addr > DB_SCENE_VRAM_SIZE ||
        frame_rows[row].bytes > DB_SCENE_VRAM_SIZE - machine->pvr_fb_addr)
        return DB_UNSUPPORTED;
    if (capacity < frame_rows[row].bytes) return DB_RESOURCE_EXHAUSTED;

    memcpy(destination, machine->scene_vram + machine->pvr_fb_addr, frame_rows[row].bytes);
    const db_framebuffer_snapshot snapshot = {
        frame_rows[row].width, frame_rows[row].height, 2U * frame_rows[row].width,
        frame_rows[row].format, 1U, frame_rows[row].bytes, machine->pvr_fb_addr,
        machine->source_revision, machine->state.retired
    };
    *out = snapshot;
    return DB_OK;
}

db_status db_submit_input(db_machine *machine, const db_scene_input *input) {
    if (machine == NULL || input == NULL) return DB_INVALID_ARGUMENT;
    if (machine->scene == 0U) return DB_UNSUPPORTED;
    if (machine->state.loaded == 0U) return DB_INVALID_ARGUMENT;
    if ((input->pressed_buttons & (uint16_t)~DB_SCENE_BUTTON_MASK) != 0U)
        return DB_INVALID_ARGUMENT;
    machine->input = *input;
    return DB_OK;
}

db_status db_advance_audio(db_machine *machine, uint32_t frames,
                           uint8_t *destination, size_t capacity,
                           db_audio_snapshot *out) {
    if (machine == NULL || out == NULL) return DB_INVALID_ARGUMENT;
    if (machine->scene == 0U) return DB_UNSUPPORTED;
    if (machine->state.loaded == 0U) return DB_INVALID_ARGUMENT;
    if (destination == NULL && capacity != 0U) return DB_INVALID_ARGUMENT;
    if (frames > DB_AUDIO_MAX_FRAMES) return DB_LIMIT_EXCEEDED;
    if (frames != 0U && destination == NULL) return DB_INVALID_ARGUMENT;
    const size_t byte_count = (size_t)frames * 4U;
    if (capacity < byte_count) return DB_RESOURCE_EXHAUSTED;
    if (UINT64_MAX - machine->audio_sample_position < (uint64_t)frames)
        return DB_LIMIT_EXCEEDED;

    const uint64_t start = machine->audio_sample_position;
    if (frames == 0U) {
        const db_audio_snapshot metadata = {
            DB_AUDIO_FORMAT_PCM16_LE, DB_AUDIO_SAMPLE_RATE, DB_AUDIO_CHANNELS,
            0U, 0U, start, start
        };
        *out = metadata;
        return DB_OK;
    }

    uint8_t *output = destination;
    for (uint32_t frame = 0U; frame < frames; ++frame) {
        uint8_t sample[2] = {0U, 0U};
        if (machine->voice_active != 0U) {
            if (machine->voice_loop != 0U && machine->voice_cursor >= machine->voice_lea)
                machine->voice_cursor = machine->voice_lsa;
            if (machine->voice_cursor >= machine->voice_lea) {
                machine->voice_active = 0U;
            } else {
                const uint64_t sample_offset = (uint64_t)machine->voice_start_address +
                    (uint64_t)machine->voice_cursor * 2U;
                if (sample_offset + 2U > DB_AICA_SOUND_SIZE) return DB_LIMIT_EXCEEDED;
                if (aica_value(machine, 9) == DB_AICA_DIRECT_SEND) {
                    sample[0] = machine->scene_sound_ram[(size_t)sample_offset];
                    sample[1] = machine->scene_sound_ram[(size_t)sample_offset + 1U];
                }
                ++machine->voice_cursor;
                if (machine->voice_loop == 0U && machine->voice_cursor >= machine->voice_lea)
                    machine->voice_active = 0U;
            }
        }
        const size_t offset = (size_t)frame * 4U;
        output[offset] = sample[0];
        output[offset + 1U] = sample[1];
        output[offset + 2U] = sample[0];
        output[offset + 3U] = sample[1];
    }
    machine->audio_sample_position += (uint64_t)frames;
    const db_audio_snapshot metadata = {
        DB_AUDIO_FORMAT_PCM16_LE, DB_AUDIO_SAMPLE_RATE, DB_AUDIO_CHANNELS,
        frames, (uint32_t)byte_count, start, machine->audio_sample_position
    };
    *out = metadata;
    return DB_OK;
}

/* Copies and removes the oldest min(capacity, pending) captured bytes. The argument checks come first, then the profile,
 * then the load state; the output is written only on success. start_offset is the stream offset of the first byte
 * copied (or of the next one when none is), end_offset one past the newest captured byte, pending the bytes left. */
db_status db_drain_serial(db_machine *machine, uint8_t *destination, size_t capacity, db_serial_snapshot *out) {
    if (machine == NULL || out == NULL || (destination == NULL && capacity != 0U)) return DB_INVALID_ARGUMENT;
    if (machine->program == 0U || machine->boot != 0U) return DB_UNSUPPORTED;
    if (machine->state.loaded == 0U) return DB_INVALID_ARGUMENT;
    const uint32_t copied = capacity < machine->serial_pending ? (uint32_t)capacity : machine->serial_pending;
    const db_serial_snapshot snapshot = {copied, machine->serial_pending - copied, machine->serial_rate,
        machine->serial_offset, machine->serial_offset + machine->serial_pending};
    if (copied != 0U) {
        memcpy(destination, machine->serial, copied);
        memmove(machine->serial, machine->serial + copied, machine->serial_pending - copied);
        memset(machine->serial + (machine->serial_pending - copied), 0, copied);
        machine->serial_pending -= copied;
        machine->serial_offset += copied;
    }
    *out = snapshot;
    return DB_OK;
}

uint32_t load_u32(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) |
        ((uint32_t)bytes[2] << 16U) | ((uint32_t)bytes[3] << 24U);
}

static int maple_ram_span(uint32_t physical, size_t length, size_t *offset) {
    if (physical < DB_MAPLE_PHYSICAL_BASE || physical >= DB_MAPLE_PHYSICAL_END)
        return 0;
    const uint64_t relative = (uint64_t)physical - DB_MAPLE_PHYSICAL_BASE;
    if (relative > DB_SCENE_RAM_SIZE || (uint64_t)length > DB_SCENE_RAM_SIZE - relative)
        return 0;
    *offset = (size_t)relative;
    return 1;
}

static int maple_start(db_machine *machine) {
    if (machine->maple_mdtsel != 0U || machine->maple_mden != 1U ||
        machine->maple_mdstar == 0U || (machine->maple_mdstar & UINT32_C(31)) != 0U)
        return 0;
    size_t table_offset = 0U;
    if (!maple_ram_span(machine->maple_mdstar,
                        (size_t)DB_MAPLE_TABLE_WORDS * 4U + 4U, &table_offset))
        return 0;
    const uint8_t *ram = machine->scene_ram + table_offset;
    const uint32_t descriptor = load_u32(ram);
    const uint32_t response_physical = load_u32(ram + 4U);
    const uint32_t command = load_u32(ram + 8U);
    const uint32_t function = load_u32(ram + 12U);
    if (descriptor != DB_MAPLE_DESCRIPTOR || command != UINT32_C(0x01002009) ||
        function != DB_MAPLE_FUNCTION_GETCOND ||
        (response_physical & UINT32_C(31)) != 0U) return 0;
    size_t response_offset = 0U;
    if (!maple_ram_span(response_physical, 16U, &response_offset)) return 0;
    const size_t table_end = table_offset + 16U;
    const size_t response_end = response_offset + 16U;
    if (table_offset < response_end && response_offset < table_end) return 0;

    uint8_t response[16] = {
        0x08U, 0x00U, 0x20U, 0x03U, 0x00U, 0x00U, 0x00U, 0x01U,
        0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U
    };
    const uint16_t buttons = (uint16_t)(~machine->input.pressed_buttons);
    response[8] = (uint8_t)buttons;
    response[9] = (uint8_t)(buttons >> 8U);
    response[10] = machine->input.right_trigger;
    response[11] = machine->input.left_trigger;
    response[12] = machine->input.stick_x;
    response[13] = machine->input.stick_y;
    response[14] = UINT8_C(128);
    response[15] = UINT8_C(128);
    memcpy(machine->scene_ram + response_offset, response, sizeof(response));
    machine->maple_mdst = 1U;
    return 1;
}

static int aica_tuple_valid(const db_machine *machine, uint32_t *start_address,
                            uint32_t *lsa, uint32_t *lea, uint32_t *loop) {
    const uint32_t control = aica_value(machine, 0);
    const uint32_t control_base = control & ~UINT32_C(0x7f);
    if ((control_base != DB_AICA_CTL_KEYON && control_base != DB_AICA_CTL_KEYON_LOOP) ||
        aica_value(machine, 1) > UINT16_MAX || (aica_value(machine, 1) & 1U) != 0U ||
        aica_value(machine, 2) > UINT16_MAX || aica_value(machine, 3) > UINT16_MAX ||
        aica_value(machine, 4) != UINT32_C(0x001f) ||
        aica_value(machine, 5) != UINT32_C(0x3c1f) ||
        aica_value(machine, 6) != 0U || aica_value(machine, 7) != 0U ||
        aica_value(machine, 8) != 0U ||
        (aica_value(machine, 9) != 0U && aica_value(machine, 9) != DB_AICA_DIRECT_SEND) ||
        aica_value(machine, 10) != UINT32_C(4) ||
        aica_value(machine, 11) != UINT32_C(0x1fff) ||
        aica_value(machine, 12) != UINT32_C(0x1fff) ||
        aica_value(machine, 13) != UINT32_C(0x1fff) ||
        aica_value(machine, 14) != UINT32_C(0x1fff) ||
        aica_value(machine, 15) != UINT32_C(0x1fff) ||
        aica_value(machine, DB_AICA_COMMON_WORD / 4U) != UINT32_C(0x0000000f))
        return 0;
    const uint32_t sample_start = ((control & UINT32_C(0x7f)) << 16U) |
        aica_value(machine, 1);
    const uint32_t sample_lsa = aica_value(machine, 2);
    const uint32_t sample_lea = aica_value(machine, 3);
    const uint32_t is_loop = control_base == DB_AICA_CTL_KEYON_LOOP ? 1U : 0U;
    if (sample_lea == 0U || (is_loop != 0U ? sample_lsa >= sample_lea : sample_lsa != 0U) ||
        sample_start > DB_AICA_SOUND_SIZE ||
        sample_lea > (DB_AICA_SOUND_SIZE - sample_start) / 2U)
        return 0;
    *start_address = sample_start;
    *lsa = sample_lsa;
    *lea = sample_lea;
    *loop = is_loop;
    return 1;
}

static int aica_store_register(db_machine *machine, int index, uint32_t value) {
    if (index == (int)(DB_AICA_COMMON_WORD / 4U))
        return value == UINT32_C(0x0000000f) && machine->voice_active == 0U &&
            machine->voice_started == 0U ?
            (set_aica_value(machine, index, value), 1) : 0;
    if (index < 0 || index > 15) return 0;
    if (index == 0) {
        if (machine->voice_started != 0U) return 0;
        uint32_t start_address, lsa, lea, loop;
        if (!aica_tuple_valid(machine, &start_address, &lsa, &lea, &loop)) {
            /* The key-on word is checked against the already programmed tuple,
             * so validate once with this candidate visible and roll it back on
             * failure before exposing any guest-visible state. */
            const uint32_t prior = aica_value(machine, 0);
            set_aica_value(machine, 0, value);
            const int valid = aica_tuple_valid(machine, &start_address, &lsa, &lea, &loop);
            if (valid == 0) set_aica_value(machine, 0, prior);
            if (valid == 0) return 0;
        } else {
            return 0;
        }
        machine->voice_active = 1U;
        machine->voice_started = 1U;
        machine->voice_loop = loop;
        machine->voice_lsa = lsa;
        machine->voice_lea = lea;
        machine->voice_start_address = start_address;
        machine->voice_cursor = 0U;
        set_aica_value(machine, 0, value & ~UINT32_C(0x8000));
        return 1;
    }
    if (machine->voice_started != 0U) {
        if (index == 9 && (value == 0U || value == DB_AICA_DIRECT_SEND)) {
            set_aica_value(machine, index, value);
            return 1;
        }
        return 0;
    }
    int valid = 0;
    switch (index) {
        case 1: valid = value <= UINT16_MAX && (value & 1U) == 0U; break;
        case 2: valid = value <= UINT16_MAX; break;
        case 3: valid = value > 0U && value <= UINT16_MAX; break;
        case 4: valid = value == UINT32_C(0x001f); break;
        case 5: valid = value == UINT32_C(0x3c1f); break;
        case 6: case 7: case 8: valid = value == 0U; break;
        case 9: valid = value == 0U || value == DB_AICA_DIRECT_SEND; break;
        case 10: valid = value == UINT32_C(4); break;
        case 11: case 12: case 13: case 14: case 15:
            valid = value == UINT32_C(0x1fff); break;
        default: valid = 0; break;
    }
    if (index == 10 && ((value >> 8U) & UINT32_C(0xff)) != 0U) valid = 0;
    if (valid == 0) return 0;
    set_aica_value(machine, index, value);
    return 1;
}

/* The gate record's accept table, one row per register, exact values only (indices as in serial_register). Instant
 * transmit capture: SCFTDR2 keeps a byte only with transmit enable set and the FIFO reset clear. A refusal changes
 * nothing; a full buffer stops with SERIAL_FULL, the store retiring nothing. */
static int serial_store(db_machine *machine, int index, uint32_t value, db_stop *fault) {
    if (index == 0 || index == 6 || index == 7) return value == 0U;
    if (index == 4) return value == UINT32_C(0x60) || value == 0U || value == UINT32_C(0x20);
    if (index == 3) {
        if ((machine->serial_scscr & UINT32_C(0x20)) == 0U || (machine->serial_scfcr & UINT32_C(4)) != 0U) return 0;
        if (machine->serial_pending == DB_SERIAL_CAPACITY) {
            *fault = DB_STOP_SERIAL_FULL;
            return 0;
        }
        machine->serial[machine->serial_pending++] = (uint8_t)value;
        return 1;
    }
    if (index == 1 ? value != UINT32_C(0x1a) : index == 2 ? value != 0U && value != UINT32_C(0x30) :
        value != UINT32_C(0x0c) && value != UINT32_C(8)) return 0;
    if (index == 1) machine->serial_rate = value;
    else if (index == 2) machine->serial_scscr = value;
    else machine->serial_scfcr = value;
    return 1;
}

/* The device kinds whose most recent access address is recorded for the probe counters. */
static int device_kind(db_memory_kind kind) {
    return kind == DB_MEMORY_G1 || kind == DB_MEMORY_PVR || kind == DB_MEMORY_MAPLE ||
        kind == DB_MEMORY_AICA_REGISTER || kind == DB_MEMORY_SYSTEM || kind == DB_MEMORY_HOLLY ||
        kind == DB_MEMORY_CABLE || kind == DB_MEMORY_SEQ || kind == DB_MEMORY_SERIAL;
}

uint32_t read_bus(db_machine *machine, db_memory_kind kind,
                         uint32_t address, unsigned width, int pvr_index) {
    if (device_kind(kind)) machine->counters.last_device_read = address;
    if (kind == DB_MEMORY_G1) return db_gd_drive_read(machine, address);
    if (kind == DB_MEMORY_BOOT) return boot_read(machine, address, width, pvr_index);
    if (kind == DB_MEMORY_PVR) return pvr_value(machine, pvr_index);
    if (kind == DB_MEMORY_MAPLE) {
        return pvr_index == 0 ? machine->maple_mdstar :
            pvr_index == 1 ? machine->maple_mdtsel :
            pvr_index == 2 ? machine->maple_mden : machine->maple_mdst;
    }
    if (kind == DB_MEMORY_AICA_REGISTER) return aica_value(machine, pvr_index);
    if (kind == DB_MEMORY_SYSTEM)
        return pvr_index == 0 ? machine->tra : pvr_index == 1 ? machine->expevt : pvr_index == 2 ? machine->intevt :
            pvr_index == 3 ? machine->tmu_str0 : pvr_index == 4 ? machine->tmu_tcor :
            pvr_index == 5 ? tmu_count(machine, machine->state.retired) :
            pvr_index == 6 ? machine->tmu_tcr : machine->tmu_ipra;
    if (kind == DB_MEMORY_HOLLY) return holly_read(machine, pvr_index);
    if (kind == DB_MEMORY_CABLE) return pvr_index == 0 ? machine->cable : 0U; /* the word reads 0: the VGA cable code */
    if (kind == DB_MEMORY_SERIAL) return pvr_index == 4 ? UINT32_C(0x60) : 0U; /* SCFSR2 reads TEND and TDFE, SCLSR2 zero */
    if (kind == DB_MEMORY_ROM || kind == DB_MEMORY_FLASH) {
        /* Phase 42 maps the data path; Phase 43 executes the BIOS through it. */
        const uint8_t *source = boot_source(machine, kind) + (size_t)pvr_index;
        uint32_t value = 0U;
        for (unsigned i = 0U; i < width; ++i) value |= (uint32_t)source[i] << (8U * i);
        if (kind == DB_MEMORY_FLASH) ++machine->counters.flash_reads;
        return value;
    }
    const uint8_t *bytes = kind == DB_MEMORY_RAM ? ram_bytes_const(machine) :
        kind == DB_MEMORY_AICA_SOUND ? machine->scene_sound_ram : machine->scene_vram;
    const uint32_t base = kind == DB_MEMORY_RAM ? ram_base(machine) :
        kind == DB_MEMORY_AICA_SOUND ? DB_AICA_SOUND_BASE : DB_SCENE_VRAM_BASE;
    const uint8_t *source = bytes + (size_t)(address - base);
    uint32_t value = 0U;
    for (unsigned i = 0U; i < width; ++i) value |= (uint32_t)source[i] << (8U * i);
    return value;
}

/* The accepted-write body. A refused write returns 0 and must leave the whole machine, counters
 * included, untouched: the probe counters record completed events, never a refused access. */
static int write_bus_accepted(db_machine *machine, db_memory_kind kind, uint32_t address,
                     unsigned width, int pvr_index, uint32_t value, db_stop *fault) {
    if (kind == DB_MEMORY_G1) {
        db_gd_drive_write(machine, address, value & (width == 1U ? UINT32_C(0xff) : UINT32_C(0xffff)));
        return 1;
    }
    if (kind == DB_MEMORY_BOOT) return boot_write(machine, address, width, pvr_index, value, fault);
    if (kind == DB_MEMORY_ROM || kind == DB_MEMORY_FLASH) {
        /* Firmware is read-only to the guest; a store is a named stop and never partially applies.
         * flash_writes counts accepted flash stores, of which Phase 42 has none. */
        *fault = DB_STOP_STORE_FAULT;
        return 0;
    }
    if (kind == DB_MEMORY_PVR || kind == DB_MEMORY_VRAM) {
        if (machine->source_revision == UINT64_MAX) return 0;
    }
    if (kind == DB_MEMORY_PVR) {
        /* The schedule is declared at the doubled clock: the clock bit does not change while the SPG runs. */
        if (pvr_index == 0 && machine->holly.running != 0U && ((value ^ machine->pvr_fb_cfg_1) & UINT32_C(0x00800000)) != 0U) {
            *fault = DB_STOP_UNSUPPORTED_OPCODE;
            return 0;
        }
        ++machine->counters.pvr_writes;
        set_pvr_value(machine, pvr_index, value);
    } else if (kind == DB_MEMORY_MAPLE) {
        if (pvr_index == 0) machine->maple_mdstar = value;
        else if (pvr_index == 1) machine->maple_mdtsel = value;
        else if (pvr_index == 2) machine->maple_mden = value;
        else if (value == 1U && maple_start(machine) != 0) machine->maple_mdst = 1U;
        else {
            *fault = DB_STOP_MAPLE_FAULT;
            return 0;
        }
    } else if (kind == DB_MEMORY_AICA_REGISTER) {
        if (aica_store_register(machine, pvr_index, value) == 0) {
            *fault = DB_STOP_AICA_FAULT;
            return 0;
        }
    } else if (kind == DB_MEMORY_SYSTEM) {
        /* 32-bit values are stored as written (declared simplification of Figure 5.1). The timer
         * registers take the value masked to the access width and refuse unsupported values. */
        if (pvr_index == 0) machine->tra = value;
        else if (pvr_index == 1) machine->expevt = value;
        else if (pvr_index == 2) machine->intevt = value;
        else if (tmu_write(machine, pvr_index, width == 4U ? value : value & ((UINT32_C(1) << (8U * width)) - 1U)) == 0) {
            *fault = DB_STOP_UNSUPPORTED_OPCODE;
            return 0;
        }
    } else if (kind == DB_MEMORY_CCR) {
        /* 0x090D only, from the uncached alias only; no cache is modelled, so nothing else changes. */
        if (value != UINT32_C(0x090d) || alias_view(machine, machine->state.pc) == machine->state.pc) return 0;
    } else if (kind == DB_MEMORY_CABLE) {
        if (pvr_index != 0) return 0;
        machine->cable = value;
    } else if (kind == DB_MEMORY_SEQ) {
        if ((uint32_t)pvr_index != machine->seq || value != seq_words[pvr_index][1] ||
            (pvr_index == 2 && (machine->pvr_fb_cfg_1 & ~UINT32_C(0x00800000)) != 1U) ||
            (pvr_index > 2 && machine->pvr_fb_size != UINT32_C(0x00177d3f))) return 0;
        ++machine->seq;
    } else if (kind == DB_MEMORY_HOLLY) {
        if (holly_write(machine, pvr_index, value) == 0) {
            *fault = DB_STOP_UNSUPPORTED_OPCODE;
            return 0;
        }
    } else if (kind == DB_MEMORY_SERIAL) {
        if (serial_store(machine, pvr_index, width == 4U ? value : value & ((UINT32_C(1) << (8U * width)) - 1U), fault) == 0)
            return 0;
    } else {
        uint8_t *bytes = kind == DB_MEMORY_RAM ? ram_bytes(machine) :
            kind == DB_MEMORY_AICA_SOUND ? machine->scene_sound_ram : machine->scene_vram;
        const uint32_t base = kind == DB_MEMORY_RAM ? ram_base(machine) :
            kind == DB_MEMORY_AICA_SOUND ? DB_AICA_SOUND_BASE : DB_SCENE_VRAM_BASE;
        uint8_t *destination = bytes + (size_t)(address - base);
        for (unsigned i = 0U; i < width; ++i)
            destination[i] = (uint8_t)(value >> (8U * i));
    }
    if (kind == DB_MEMORY_PVR || kind == DB_MEMORY_VRAM) ++machine->source_revision;
    return 1;
}

int write_bus(db_machine *machine, db_memory_kind kind, uint32_t address,
                     unsigned width, int pvr_index, uint32_t value, db_stop *fault) {
    const int accepted = write_bus_accepted(machine, kind, address, width, pvr_index, value, fault);
    /* Record the last device address only for a completed write: a refused access is not an event
     * and must leave every observable byte of the machine unchanged. */
    if (accepted != 0 && device_kind(kind)) machine->counters.last_device_write = address;
    return accepted;
}
