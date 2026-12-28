#include "db_internal.h"

#define DB_EXPEVT_TRAPA UINT32_C(0x160)
#define DB_EXPEVT_FPU_DISABLE UINT32_C(0x800)
#define DB_EXPEVT_FPU_DISABLE_SLOT UINT32_C(0x820)
#define DB_VECTOR_GENERAL UINT32_C(0x100)
#define DB_INTEVT_TMU0 UINT32_C(0x400)
#define DB_INTEVT_TMU1 UINT32_C(0x420)
#define DB_INTEVT_TMU2 UINT32_C(0x440)
#define DB_VECTOR_INTERRUPT UINT32_C(0x600)

/* Test seam. With a bus, a test program answers every fetch, data access and PC-relative literal;
 * alignment and privilege checks stay above it. With none (the default) RAM and the device map
 * answer exactly as before. */
static uint16_t guest_fetch(const db_machine *machine, uint32_t pc) {
    if (machine->bus != NULL) return machine->bus->fetch(machine->bus->context, pc);
    const size_t offset = (size_t)(pc - ram_base(machine));
    const uint8_t *ram = ram_bytes_const(machine);
    return (uint16_t)((uint16_t)ram[offset] | ((uint16_t)ram[offset + 1U] << 8U));
}

static db_memory_kind guest_resolve(const db_machine *machine, uint32_t address, size_t length,
                                    unsigned width, int *index) {
    if (machine->bus != NULL) {
        *index = -1;
        return DB_MEMORY_BUS;
    }
    return resolve_memory(machine, address, length, width, 1, 1, index);
}

static uint32_t bus_width_mask(unsigned width) {
    return width == 4U ? UINT32_MAX : (UINT32_C(1) << (8U * width)) - 1U;
}

static uint32_t guest_read(db_machine *machine, db_memory_kind kind, uint32_t address,
                           unsigned width, int pvr_index) {
    if (kind == DB_MEMORY_BUS) return machine->bus->read(machine->bus->context, address, width) & bus_width_mask(width);
    const uint32_t value = read_bus(machine, kind, address, width, pvr_index);
    if (kind == DB_MEMORY_ROM) db_gd_security_feed(machine, address, width, value);
    return value;
}

static int guest_write(db_machine *machine, db_memory_kind kind, uint32_t address, unsigned width,
                       int pvr_index, uint32_t value, db_stop *fault) {
    if (kind == DB_MEMORY_BUS) {
        machine->bus->write(machine->bus->context, address, width, value & bus_width_mask(width));
        return 1;
    }
    return write_bus(machine, kind, address, width, pvr_index, value, fault);
}

/* The boot windows an instruction fetch and a PC-relative literal may read: the firmware and the
 * boot RAM, VRAM and OCRAM windows. The open bus, every stub window and the register/queue/array
 * windows are data-only, so an unmapped fetch stays a named fetch fault. */
static int boot_executable(db_memory_kind kind, int index) {
    if (kind == DB_MEMORY_ROM || kind == DB_MEMORY_FLASH) return 1;
    if (kind != DB_MEMORY_BOOT) return 0;
    const uint32_t window = DB_BOOT_WINDOW((uint32_t)index);
    return window == DB_BOOT_WINDOW_RAM || window == DB_BOOT_WINDOW_VRAM || window == DB_BOOT_WINDOW_OCRAM;
}

/* PC-relative literal: 0 for an address past 32 bits, or outside RAM when there is no bus (the
 * caller reports the load fault); otherwise the raw little-endian value of the given width. The boot
 * profile reads its literal pool through the same resolver and read_bus as an instruction fetch, and
 * only an executable window answers; anything else reports the load fault. */
static int guest_literal(db_machine *machine, uint64_t literal_address, unsigned width,
                         uint32_t *value) {
    if (literal_address > UINT32_MAX) return 0;
    if (machine->bus != NULL) {
        *value = machine->bus->read(machine->bus->context, (uint32_t)literal_address, width) & bus_width_mask(width);
        return 1;
    }
    if (machine->boot != 0U) {
        int literal_index = -1;
        const db_memory_kind kind = resolve_memory(machine, (uint32_t)literal_address, width, width, 0, 0, &literal_index);
        if (!boot_executable(kind, literal_index)) return 0;
        *value = read_bus(machine, kind, (uint32_t)literal_address, width, literal_index) & bus_width_mask(width);
        if (kind == DB_MEMORY_ROM) db_gd_security_feed(machine, (uint32_t)literal_address, width, *value);
        return 1;
    }
    uint32_t view = (uint32_t)literal_address;
    if (!span_contains(view, width, ram_base(machine), ram_size(machine))) {
        view = alias_view(machine, view);
        if (!span_contains(view, width, ram_base(machine), ram_size(machine))) return 0;
    }
    const size_t literal_offset = (size_t)(view - ram_base(machine));
    const uint8_t *literal = ram_bytes_const(machine) + literal_offset;
    *value = width == 2U ? (uint32_t)literal[0] | ((uint32_t)literal[1] << 8U) : load_u32(literal);
    return 1;
}

static uint32_t compose_sr(const db_machine *machine) {
    return machine->sr | (machine->state.t & 1U);
}

/* The only SR writer (LDC, RTE, exception entry): masks to the modelled bits and swaps the R0-R7 bank on RB. */
static void set_sr(db_machine *machine, uint32_t value) {
    const uint32_t masked = value & DB_SR_MASK;
    if (((machine->sr ^ masked) & DB_SR_RB) != 0U) {
        for (unsigned i = 0U; i < 8U; ++i) {
            const uint32_t held = machine->state.gpr[i];
            machine->state.gpr[i] = machine->bank[i];
            machine->bank[i] = held;
        }
    }
    machine->sr = masked & ~UINT32_C(1);
    machine->state.t = masked & UINT32_C(1);
}

/* Shared exception and interrupt entry: SPC, SSR = SR and SGR = R15 are saved, MD, RB and BL are
 * set with the R0-R7 bank exchange, SR.IMASK is unchanged, and the entry address is VBR + offset. */
static uint32_t enter_exception(db_machine *machine, uint32_t spc, uint32_t offset) {
    machine->spc = spc;
    machine->ssr = compose_sr(machine);
    machine->sgr = machine->state.gpr[15];
    set_sr(machine, compose_sr(machine) | DB_SR_MD | DB_SR_RB | DB_SR_BL);
    return machine->vbr + offset;
}

/* The interrupt entry used by the Holly path (the TMU path keeps its own statement). */
static uint32_t take_interrupt(db_machine *machine) {
    return enter_exception(machine, machine->state.pc, DB_VECTOR_INTERRUPT);
}

/* Stop code for a refused memory access, matching the legacy load and store arms. Maple and AICA are
 * modelled only by the scene profile, so a profile without them reports the generic fault. */
static db_stop access_fault_stop(const db_machine *machine, uint32_t address, db_stop fallback) {
    return machine->scene != 0U && is_maple_address(address) ? DB_STOP_MAPLE_FAULT :
        (machine->scene != 0U &&
         (is_aica_register_address(address) || is_aica_sound_address(address)))
            ? DB_STOP_AICA_FAULT : fallback;
}

/* Bus access of a given width (1, 2 or 4) for the forms added after the legacy arms. They resolve through
 * allow_system=1, so the P4 window and every refusal follow the same rules as the legacy MOV.L arms. A refusal
 * (misaligned or invalid address) fills the result and returns 0 having changed nothing. */
static int load_access(db_machine *machine, uint32_t address, unsigned width, uint32_t *value,
                       db_run_result *result) {
    const uint32_t memory_address = machine->bus == NULL ? alias_view(machine, address) : address;
    int index = -1;
    const db_memory_kind kind = guest_resolve(machine, memory_address, width, width, &index);
    if ((address & (width - 1U)) != 0U || kind == DB_MEMORY_INVALID || read_refused(kind, index)) {
        result->stop = access_fault_stop(machine, address, DB_STOP_LOAD_FAULT);
        result->fault_address = address;
        return 0;
    }
    *value = guest_read(machine, kind, memory_address, width, index);
    return 1;
}

static int store_access(db_machine *machine, uint32_t address, unsigned width, uint32_t value,
                        db_run_result *result) {
    const uint32_t memory_address = machine->bus == NULL ? alias_view(machine, address) : address;
    int index = -1;
    const db_memory_kind kind = guest_resolve(machine, memory_address, width, width, &index);
    db_stop fault = DB_STOP_STORE_FAULT;
    if ((address & (width - 1U)) != 0U || kind == DB_MEMORY_INVALID) {
        result->stop = access_fault_stop(machine, address, DB_STOP_STORE_FAULT);
        result->fault_address = address;
        return 0;
    }
    if (guest_write(machine, kind, memory_address, width, index, value, &fault) == 0) {
        result->stop = fault;
        result->fault_address = address;
        return 0;
    }
    return 1;
}

/* Retire one boot-profile cache hint or MOVCA.L exactly as the common path would: advance the PC (or
 * the captured branch target in a delay slot), clear the pending branch and count the instruction. */
static void boot_retire(db_machine *machine, uint32_t pc, uint32_t had_pending,
                        uint32_t pending_target, db_run_result *result) {
    machine->state.pc = had_pending != 0U ? pending_target : pc + 2U;
    if (had_pending != 0U) {
        machine->state.pending_branch = 0U;
        machine->state.branch_target = 0U;
    }
    ++machine->state.retired;
    if (machine->gd.drive.deadline != 0U && machine->gd.drive.deadline <= machine->state.retired)
        db_gd_drive_tick(machine);
    ++result->retired;
}

/* Scene-profile SH-4 system forms, reached only from the final decode arm. Returns 1 when
 * the form executed, 0 when it is not a supported form or was refused (the caller reports the
 * unchanged UNSUPPORTED_OPCODE stop; a refusal has mutated nothing) and -1 when a memory
 * access faulted (result carries the stop and address; nothing was committed). */
static int execute_system(db_machine *machine, uint16_t opcode, uint32_t pc, uint32_t *next_pc,
                          db_run_result *result) {
    const unsigned n = (opcode >> 8U) & 15U;
    const uint32_t family = opcode & UINT16_C(0xf0ff);
    uint32_t value = 0U;
    if ((opcode & UINT16_C(0xf00f)) == UINT16_C(0x6006)) {
        /* MOV.L @Rm+,Rn: with m == n the loaded value wins and Rm is not incremented. */
        const unsigned m = (opcode >> 4U) & 15U;
        if (load_access(machine, machine->state.gpr[m], 4U, &value, result) == 0) return -1;
        if (m != n) machine->state.gpr[m] += 4U;
        machine->state.gpr[n] = value;
    } else if (family == UINT16_C(0x400e)) {
        if ((machine->state.gpr[n] & DB_SR_MD) == 0U) return 0;
        set_sr(machine, machine->state.gpr[n]);
    } else if (family == UINT16_C(0x402e)) {
        machine->vbr = machine->state.gpr[n];
    } else if (family == UINT16_C(0x403e)) {
        machine->ssr = machine->state.gpr[n];
    } else if (family == UINT16_C(0x404e)) {
        machine->spc = machine->state.gpr[n];
    } else if (family == UINT16_C(0x4007) || family == UINT16_C(0x4027) ||
               family == UINT16_C(0x4037) || family == UINT16_C(0x4047)) {
        /* LDC.L @Rm+: load, validate MD, increment Rm in the current bank, then write. */
        if (load_access(machine, machine->state.gpr[n], 4U, &value, result) == 0) return -1;
        if (family == UINT16_C(0x4007) && (value & DB_SR_MD) == 0U) return 0;
        machine->state.gpr[n] += 4U;
        if (family == UINT16_C(0x4007)) set_sr(machine, value);
        else if (family == UINT16_C(0x4027)) machine->vbr = value;
        else if (family == UINT16_C(0x4037)) machine->ssr = value;
        else machine->spc = value;
    } else if (family == UINT16_C(0x4003) || family == UINT16_C(0x4023) ||
               family == UINT16_C(0x4033) || family == UINT16_C(0x4043) ||
               family == UINT16_C(0x4032)) {
        /* STC.L X,@-Rn: commit the decrement only after the store succeeds. */
        const uint32_t address = machine->state.gpr[n] - 4U;
        value = family == UINT16_C(0x4003) ? compose_sr(machine) :
            family == UINT16_C(0x4023) ? machine->vbr :
            family == UINT16_C(0x4033) ? machine->ssr :
            family == UINT16_C(0x4043) ? machine->spc : machine->sgr;
        if (store_access(machine, address, 4U, value, result) == 0) return -1;
        machine->state.gpr[n] = address;
    } else if (family == UINT16_C(0x0002)) {
        machine->state.gpr[n] = compose_sr(machine);
    } else if (family == UINT16_C(0x0022)) {
        machine->state.gpr[n] = machine->vbr;
    } else if (family == UINT16_C(0x0032)) {
        machine->state.gpr[n] = machine->ssr;
    } else if (family == UINT16_C(0x0042)) {
        machine->state.gpr[n] = machine->spc;
    } else if (family == UINT16_C(0x003a)) {
        machine->state.gpr[n] = machine->sgr;
    } else if ((opcode & UINT16_C(0xff00)) == UINT16_C(0xc300)) {
        if ((machine->sr & DB_SR_BL) != 0U) {
            if (machine->boot != 0U) {
                /* The boot profile names the accepted-but-unmodelled BL=1 exception; every older
                 * profile keeps its generic unsupported stop byte-for-byte. */
                result->stop = DB_STOP_BL1_EXCEPTION;
                result->fault_address = DB_EXPEVT_TRAPA;
                result->opcode = opcode;
                return 1;
            }
            return 0; /* manual reset transition not modelled */
        }
        machine->tra = (uint32_t)(opcode & UINT16_C(0x00ff)) << 2U;
        machine->expevt = DB_EXPEVT_TRAPA;
        *next_pc = enter_exception(machine, pc + 2U, DB_VECTOR_GENERAL);
    } else if (opcode == UINT16_C(0x002b)) {
        if ((machine->ssr & DB_SR_MD) == 0U) return 0;
        set_sr(machine, machine->ssr); /* SR and bank are restored now: the slot runs under them */
        machine->state.pending_branch = 1U;
        machine->state.branch_target = machine->spc;
    } else {
        return 0;
    }
    return 1;
}

/* Single-precision register behind FRn: with FPSCR.FR set the register view is physical bank 1. */
static uint32_t *fr_register(db_machine *machine, unsigned n) {
    return &machine->fr[(machine->fpscr & DB_FPSCR_FR) != 0U ? n ^ 16U : n];
}

/* Reachable FPSCR: PR clear, DN set, no enable bit, rounding mode 0 or 1. Cause and flag bits are free. */
static int fpscr_supported(uint32_t value) {
    return (value & (DB_FPSCR_PR | DB_FPSCR_DN | DB_FPSCR_ENABLE)) == DB_FPSCR_DN && (value & DB_FPSCR_RM) < 2U;
}

/* DN=1 operand rule: a denormal acts as a zero of its own sign. */
static uint32_t flush_operand(uint32_t bits) {
    return (bits & UINT32_C(0x7f800000)) == 0U ? bits & UINT32_C(0x80000000) : bits;
}

static int is_nan_bits(uint32_t bits) {
    return (bits & UINT32_C(0x7f800000)) == UINT32_C(0x7f800000) && (bits & UINT32_C(0x007fffff)) != 0U;
}

/* FADD (kind 0), FSUB (kind 1, the second operand's sign flipped), FMUL (kind 2) and FDIV (kind 3): a NaN operand of
 * either kind gives the canonical NaN, otherwise the flushed operands are combined. No cause or flag bit is touched. */
static uint32_t arith_single(unsigned kind, uint32_t a, uint32_t b, uint32_t fpscr) {
    if (is_nan_bits(a) || is_nan_bits(b)) return DB_FPU_CANONICAL_NAN;
    if (kind == 2U) return fpu_mul(flush_operand(a), flush_operand(b), fpscr & DB_FPSCR_RM);
    if (kind == 3U) return fpu_div(flush_operand(a), flush_operand(b), fpscr & DB_FPSCR_RM);
    return fpu_add(flush_operand(a), flush_operand(kind == 1U ? b ^ UINT32_C(0x80000000) : b), fpscr & DB_FPSCR_RM);
}

/* FCMP/GT on flushed operands, neither a NaN: any two zeros are equal, differing signs order by sign, equal signs by
 * magnitude (reversed for negatives). */
static int single_greater(uint32_t a, uint32_t b) {
    if (((a | b) & UINT32_C(0x7fffffff)) == 0U) return 0;
    if (((a ^ b) & UINT32_C(0x80000000)) != 0U) return (b >> 31U) != 0U;
    return (a >> 31U) != 0U ? a < b : a > b;
}

/* Register behind a field of an FMOV word. Single: FRn in the front bank (FPSCR.FR picks the physical bank). Pair
 * (SZ set): an even field names the two registers of DRn and an odd field the pair of the other bank (XD). */
static uint32_t *fpr(db_machine *machine, unsigned field, unsigned word, unsigned pair) {
    const unsigned flip = ((machine->fpscr >> 21U) ^ (field & pair)) & 1U;
    return &machine->fr[((field & (15U - pair)) + word) ^ (flip << 4U)];
}

/* A pair store must not be refused by its second write once its first has landed: only memory whose writes
 * cannot refuse takes one (the video memory counter is checked for room for both writes). */
static int pair_store_ok(const db_machine *machine, db_memory_kind kind) {
    return kind == DB_MEMORY_RAM || kind == DB_MEMORY_BOOT || kind == DB_MEMORY_BUS ||
        kind == DB_MEMORY_AICA_SOUND ||
        (kind == DB_MEMORY_VRAM && machine->source_revision < UINT64_MAX - 1U);
}

/* FMOV forms (low nibble 6 to 12), one word with SZ clear and a pair with SZ set. A pair access is two 4-byte
 * words, the even register at the lower address, aligned only at a multiple of 8. Every word resolves before
 * anything is read, written or committed; the base register changes last. Same contract as execute_system. */
static int execute_fmov(db_machine *machine, uint16_t opcode, db_run_result *result) {
    const unsigned n = (opcode >> 8U) & 15U;
    const unsigned m = (opcode >> 4U) & 15U;
    const unsigned form = opcode & 15U;
    const unsigned pair = (machine->fpscr & DB_FPSCR_SZ) != 0U ? 1U : 0U;
    const unsigned load = form == 6U || form == 8U || form == 9U;
    if (form == 12U) {
        for (unsigned i = 0U; i <= pair; ++i) *fpr(machine, n, i, pair) = *fpr(machine, m, i, pair);
        return 1;
    }
    const unsigned size = 4U << pair;
    const unsigned base = load ? m : n;
    const uint32_t address = machine->state.gpr[base] - (form == 11U ? size : 0U) +
        (form == 6U || form == 7U ? machine->state.gpr[0] : 0U);
    const uint32_t view = machine->bus == NULL ? alias_view(machine, address) : address;
    db_memory_kind kinds[2] = {DB_MEMORY_INVALID, DB_MEMORY_INVALID};
    int indexes[2] = {-1, -1};
    int valid = (address & (size - 1U)) == 0U;
    for (unsigned i = 0U; i <= pair; ++i) {
        kinds[i] = guest_resolve(machine, view + 4U * i, 4U, 4U, &indexes[i]);
        valid = valid && kinds[i] != DB_MEMORY_INVALID &&
            (load ? !read_refused(kinds[i], indexes[i]) : pair == 0U || pair_store_ok(machine, kinds[i]));
    }
    if (!valid) {
        result->stop = access_fault_stop(machine, address, load ? DB_STOP_LOAD_FAULT : DB_STOP_STORE_FAULT);
        result->fault_address = address;
        return -1;
    }
    for (unsigned i = 0U; i <= pair; ++i) {
        uint32_t *const reg = fpr(machine, load ? n : m, i, pair);
        db_stop fault = DB_STOP_STORE_FAULT;
        if (load) {
            *reg = guest_read(machine, kinds[i], view + 4U * i, 4U, indexes[i]);
        } else if (guest_write(machine, kinds[i], view + 4U * i, 4U, indexes[i], *reg, &fault) == 0) {
            result->stop = fault;
            result->fault_address = address;
            return -1;
        }
    }
    if (form == 9U) machine->state.gpr[base] = address + size;
    if (form == 11U) machine->state.gpr[base] = address;
    return 1;
}

#define DB_SR_FD UINT32_C(0x00008000) /* SR.FD: FPU disable (inside DB_SR_MASK) */

/* Single-precision FPU forms (PR=0), reached from the DB_OP_FPU arm. Same contract as execute_system:
 * 1 executed, 0 refused with nothing mutated, -1 faulted with nothing committed. */
static int execute_fpu(db_machine *machine, uint16_t opcode, db_run_result *result) {
    const unsigned n = (opcode >> 8U) & 15U;
    const unsigned m = (opcode >> 4U) & 15U;
    const uint32_t family = opcode & UINT16_C(0xf0ff);
    const uint32_t edit = opcode & UINT16_C(0xf0ef);
    uint32_t value = 0U;
    /* SR.FD=1 never reaches here: the run loop takes the FPU-disable exception first, before any decode, read or
     * write. The screens then run in this order: FD (the exception), PR=1 (64-bit precision, not modelled, refused
     * before any decode or write), then the supported-FPSCR screen of the forms that write FPSCR. */
    if ((machine->fpscr & DB_FPSCR_PR) != 0U) return 0;
    if (family == UINT16_C(0x406a) || family == UINT16_C(0x4066)) {
        /* LDS Rm,FPSCR and LDS.L @Rm+,FPSCR: load, mask, screen, then increment Rm, then write. */
        value = machine->state.gpr[n];
        if (family == UINT16_C(0x4066) && load_access(machine, value, 4U, &value, result) == 0) return -1;
        value &= DB_FPSCR_MASK;
        if (!fpscr_supported(value)) return 0;
        if (family == UINT16_C(0x4066)) machine->state.gpr[n] += 4U;
        machine->fpscr = value;
    } else if (family == UINT16_C(0x4056)) {
        if (load_access(machine, machine->state.gpr[n], 4U, &value, result) == 0) return -1;
        machine->state.gpr[n] += 4U;
        machine->fpul = value;
    } else if (family == UINT16_C(0x4052) || family == UINT16_C(0x4062)) {
        /* STS.L X,@-Rn: commit the decrement only after the store succeeds. */
        const uint32_t address = machine->state.gpr[n] - 4U;
        if (store_access(machine, address, 4U, family == UINT16_C(0x4052) ? machine->fpul : machine->fpscr, result) == 0) return -1;
        machine->state.gpr[n] = address;
    } else if (family == UINT16_C(0x405a)) {
        machine->fpul = machine->state.gpr[n];
    } else if (family == UINT16_C(0x005a) || family == UINT16_C(0x006a)) {
        machine->state.gpr[n] = family == UINT16_C(0x005a) ? machine->fpul : machine->fpscr;
    } else if ((opcode & UINT16_C(0xf000)) == UINT16_C(0xf000) && (opcode & 15U) < 4U) {
        if (!fpscr_supported(machine->fpscr)) return 0;
        *fr_register(machine, n) = arith_single(opcode & 15U, *fr_register(machine, n), *fr_register(machine, m), machine->fpscr);
    } else if ((opcode & UINT16_C(0xf00e)) == UINT16_C(0xf004)) {
        /* FCMP/EQ and FCMP/GT: T from the flushed operands, a NaN on either side gives 0. Only T changes. */
        const uint32_t a = flush_operand(*fr_register(machine, n)), b = flush_operand(*fr_register(machine, m));
        if (!fpscr_supported(machine->fpscr)) return 0;
        machine->state.t = !is_nan_bits(a) && !is_nan_bits(b) &&
            ((opcode & 1U) != 0U ? single_greater(a, b) : (a == b || ((a | b) & UINT32_C(0x7fffffff)) == 0U));
    } else if (family == UINT16_C(0xf02d) || family == UINT16_C(0xf03d)) {
        /* FLOAT FPUL,FRn (the FPSCR rounding mode) and FTRC FRm,FPUL (truncation, any mode). */
        if (!fpscr_supported(machine->fpscr)) return 0;
        if (family == UINT16_C(0xf02d)) *fr_register(machine, n) = fpu_from_int(machine->fpul, machine->fpscr & DB_FPSCR_RM);
        else machine->fpul = fpu_trunc(flush_operand(*fr_register(machine, n)));
    } else if (family == UINT16_C(0xf06d)) {
        /* FSQRT FRn: a NaN operand gives the canonical NaN, otherwise the root of the flushed operand. */
        if (!fpscr_supported(machine->fpscr)) return 0;
        *fr_register(machine, n) = is_nan_bits(*fr_register(machine, n)) ? DB_FPU_CANONICAL_NAN :
            fpu_sqrt(flush_operand(*fr_register(machine, n)), machine->fpscr & DB_FPSCR_RM);
    } else if ((opcode & UINT16_C(0xf00f)) == UINT16_C(0xf00e)) {
        /* FMAC FR0,FRm,FRn: FRn = FR0 * FRm + FRn with one rounding; a NaN source gives the canonical NaN. */
        const uint32_t a = *fr_register(machine, 0U), b = *fr_register(machine, m), c = *fr_register(machine, n);
        if (!fpscr_supported(machine->fpscr)) return 0;
        *fr_register(machine, n) = is_nan_bits(a) || is_nan_bits(b) || is_nan_bits(c) ? DB_FPU_CANONICAL_NAN :
            fpu_fmac(flush_operand(a), flush_operand(b), flush_operand(c), machine->fpscr & DB_FPSCR_RM);
    } else if (edit == UINT16_C(0xf00d) || edit == UINT16_C(0xf04d) || edit == UINT16_C(0xf08d)) {
        /* FSTS/FLDS, FNEG/FABS, FLDI0/FLDI1: raw bit edits, no flush, no NaN canonicalization, FPSCR untouched. */
        uint32_t *const reg = fr_register(machine, n);
        const int second = (opcode & UINT16_C(0x10)) != 0U;
        if (edit == UINT16_C(0xf00d)) {
            if (second) machine->fpul = *reg;
            else *reg = machine->fpul;
        } else if (edit == UINT16_C(0xf04d)) {
            *reg = second ? *reg & UINT32_C(0x7fffffff) : *reg ^ UINT32_C(0x80000000);
        } else {
            *reg = second ? UINT32_C(0x3f800000) : 0U;
        }
    } else if (opcode == UINT16_C(0xfbfd) || opcode == UINT16_C(0xf3fd)) {
        machine->fpscr ^= opcode == UINT16_C(0xfbfd) ? DB_FPSCR_FR : DB_FPSCR_SZ;
    } else if ((opcode & UINT16_C(0xf000)) == UINT16_C(0xf000) && ((UINT32_C(0x1fc0) >> (opcode & 15U)) & 1U) != 0U) {
        return execute_fmov(machine, opcode, result);
    } else {
        return 0;
    }
    return 1;
}

/* Decode table. One row per instruction form: a word decodes to the row whose masked bits equal
 * match, in a profile the row admits. Rows must not overlap within a profile (the probe counts
 * words matched twice), and the row index must fit the one-byte index of an instance. */
#define DB_ROW_DIAGNOSTIC UINT8_C(1)
#define DB_ROW_SCENE UINT8_C(2)
#define DB_ROW_PROGRAM UINT8_C(4)

typedef enum db_op {
    DB_OP_MOV_IMM, DB_OP_ADD_IMM, DB_OP_MOV_REG, DB_OP_ADD_REG, DB_OP_TST_REG, DB_OP_TST_IMM,
    DB_OP_AND_IMM, DB_OP_SHLD, DB_OP_STORE, DB_OP_DISP_STORE, DB_OP_PREDEC_STORE, DB_OP_LOAD,
    DB_OP_EXTU, DB_OP_LITERAL_W, DB_OP_LITERAL_L, DB_OP_DT, DB_OP_BF, DB_OP_BT, DB_OP_BRA,
    DB_OP_JMP, DB_OP_BFS, DB_OP_NOP, DB_OP_SYSTEM,
    DB_OP_OR, DB_OP_DIV0U, DB_OP_DIV1, DB_OP_SHLR, DB_OP_SHLL16, DB_OP_ROTCL, DB_OP_STS_PR, DB_OP_LDS_PR,
    DB_OP_LOAD_B_POSTINC, DB_OP_STORE_B_DISP, DB_OP_STORE_W_DISP, DB_OP_LOAD_W_DISP,
    DB_OP_LOAD_B_DISP_R0, DB_OP_JSR, DB_OP_STS_L_PR, DB_OP_LDS_L_PR, DB_OP_BT_S, DB_OP_BRAF, DB_OP_BSRF,
    DB_OP_LOAD_L_DISP, DB_OP_LOAD_INDEX_B, DB_OP_LOAD_INDEX_W, DB_OP_LOAD_INDEX_L,
    DB_OP_STORE_INDEX_B, DB_OP_STORE_INDEX_W, DB_OP_STORE_INDEX_L, DB_OP_LOAD_W_POSTINC,
    DB_OP_STORE_B_PREDEC, DB_OP_STORE_W_PREDEC, DB_OP_BSR, DB_OP_RTS, DB_OP_MOVA,
    DB_OP_CMP_EQ_REG, DB_OP_CMP_EQ_IMM, DB_OP_CMP_HS, DB_OP_CMP_GE, DB_OP_CMP_HI, DB_OP_CMP_GT,
    DB_OP_CMP_PL, DB_OP_CMP_STR, DB_OP_CMP_PZ, DB_OP_MOVT, DB_OP_CLRT, DB_OP_SETT, DB_OP_B3, DB_OP_B4,
    DB_OP_B5, DB_OP_B6, DB_OP_B7, DB_OP_B8, DB_OP_B9, DB_OP_FPU
} db_op;

typedef struct db_row {
    uint16_t mask;
    uint16_t match;
    uint8_t profiles;
    uint8_t slot_illegal;
    db_op op;
} db_row;

static const db_row db_rows[] = {
    {UINT16_C(0xf000), UINT16_C(0xe000), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_MOV_IMM},
    {UINT16_C(0xf000), UINT16_C(0x7000), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_ADD_IMM},
    {UINT16_C(0xf00f), UINT16_C(0x6003), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_MOV_REG},
    {UINT16_C(0xf00f), UINT16_C(0x300c), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_ADD_REG},
    {UINT16_C(0xf00f), UINT16_C(0x2008), DB_ROW_SCENE, 0U, DB_OP_TST_REG},
    {UINT16_C(0xff00), UINT16_C(0xc800), DB_ROW_SCENE, 0U, DB_OP_TST_IMM},
    {UINT16_C(0xff00), UINT16_C(0xc900), DB_ROW_SCENE, 0U, DB_OP_AND_IMM},
    {UINT16_C(0xf00f), UINT16_C(0x400d), DB_ROW_SCENE, 0U, DB_OP_SHLD},
    {UINT16_C(0xf00f), UINT16_C(0x2000), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_STORE},
    {UINT16_C(0xf00f), UINT16_C(0x2001), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_STORE},
    {UINT16_C(0xf00f), UINT16_C(0x2002), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_STORE},
    {UINT16_C(0xf000), UINT16_C(0x1000), DB_ROW_SCENE, 0U, DB_OP_DISP_STORE},
    {UINT16_C(0xf00f), UINT16_C(0x2006), DB_ROW_SCENE, 0U, DB_OP_PREDEC_STORE},
    {UINT16_C(0xf00f), UINT16_C(0x6000), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_LOAD},
    {UINT16_C(0xf00f), UINT16_C(0x6001), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_LOAD},
    {UINT16_C(0xf00f), UINT16_C(0x6002), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_LOAD},
    {UINT16_C(0xf00f), UINT16_C(0x600c), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_EXTU},
    {UINT16_C(0xf00f), UINT16_C(0x600d), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_EXTU},
    {UINT16_C(0xf000), UINT16_C(0x9000), DB_ROW_SCENE, 1U, DB_OP_LITERAL_W},
    {UINT16_C(0xf000), UINT16_C(0xd000), DB_ROW_SCENE, 1U, DB_OP_LITERAL_L},
    {UINT16_C(0xf0ff), UINT16_C(0x4010), DB_ROW_SCENE, 0U, DB_OP_DT},
    {UINT16_C(0xff00), UINT16_C(0x8b00), DB_ROW_SCENE, 1U, DB_OP_BF},
    {UINT16_C(0xff00), UINT16_C(0x8900), DB_ROW_SCENE, 1U, DB_OP_BT},
    {UINT16_C(0xf000), UINT16_C(0xa000), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 1U, DB_OP_BRA},
    {UINT16_C(0xf0ff), UINT16_C(0x402b), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 1U, DB_OP_JMP},
    {UINT16_C(0xff00), UINT16_C(0x8f00), DB_ROW_SCENE, 1U, DB_OP_BFS},
    {UINT16_C(0xffff), UINT16_C(0x0009), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_NOP},
    {UINT16_C(0xf00f), UINT16_C(0x6006), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x400e), DB_ROW_SCENE, 1U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x402e), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x403e), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x404e), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x4007), DB_ROW_SCENE, 1U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x4027), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x4037), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x4047), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x4003), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x4023), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x4033), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x4043), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x4032), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x0002), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x0022), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x0032), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x0042), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xf0ff), UINT16_C(0x003a), DB_ROW_SCENE, 0U, DB_OP_SYSTEM},
    {UINT16_C(0xff00), UINT16_C(0xc300), DB_ROW_SCENE, 1U, DB_OP_SYSTEM},
    {UINT16_C(0xffff), UINT16_C(0x002b), DB_ROW_SCENE, 1U, DB_OP_SYSTEM},
    {UINT16_C(0xf00f), UINT16_C(0x200b), DB_ROW_PROGRAM, 0U, DB_OP_OR},
    {UINT16_C(0xffff), UINT16_C(0x0019), DB_ROW_PROGRAM, 0U, DB_OP_DIV0U},
    {UINT16_C(0xf00f), UINT16_C(0x3004), DB_ROW_PROGRAM, 0U, DB_OP_DIV1},
    {UINT16_C(0xf0ff), UINT16_C(0x4001), DB_ROW_PROGRAM, 0U, DB_OP_SHLR},
    {UINT16_C(0xf0ff), UINT16_C(0x4028), DB_ROW_PROGRAM, 0U, DB_OP_SHLL16},
    {UINT16_C(0xf0ff), UINT16_C(0x4024), DB_ROW_PROGRAM, 0U, DB_OP_ROTCL},
    {UINT16_C(0xf0ff), UINT16_C(0x002a), DB_ROW_PROGRAM, 0U, DB_OP_STS_PR},
    {UINT16_C(0xf0ff), UINT16_C(0x402a), DB_ROW_PROGRAM, 0U, DB_OP_LDS_PR},
    {UINT16_C(0xf00f), UINT16_C(0x6004), DB_ROW_PROGRAM, 0U, DB_OP_LOAD_B_POSTINC},
    {UINT16_C(0xff00), UINT16_C(0x8000), DB_ROW_PROGRAM, 0U, DB_OP_STORE_B_DISP},
    {UINT16_C(0xff00), UINT16_C(0x8100), DB_ROW_PROGRAM, 0U, DB_OP_STORE_W_DISP},
    {UINT16_C(0xff00), UINT16_C(0x8500), DB_ROW_PROGRAM, 0U, DB_OP_LOAD_W_DISP},
    {UINT16_C(0xff00), UINT16_C(0x8400), DB_ROW_PROGRAM, 0U, DB_OP_LOAD_B_DISP_R0},
    {UINT16_C(0xf0ff), UINT16_C(0x400b), DB_ROW_PROGRAM, 1U, DB_OP_JSR},
    {UINT16_C(0xf0ff), UINT16_C(0x4022), DB_ROW_PROGRAM, 0U, DB_OP_STS_L_PR},
    {UINT16_C(0xf0ff), UINT16_C(0x4026), DB_ROW_PROGRAM, 0U, DB_OP_LDS_L_PR},
    {UINT16_C(0xff00), UINT16_C(0x8d00), DB_ROW_PROGRAM, 1U, DB_OP_BT_S},
    {UINT16_C(0xf0ff), UINT16_C(0x0023), DB_ROW_PROGRAM, 1U, DB_OP_BRAF},
    {UINT16_C(0xf0ff), UINT16_C(0x0003), DB_ROW_PROGRAM, 1U, DB_OP_BSRF},
    {UINT16_C(0xf000), UINT16_C(0x5000), DB_ROW_PROGRAM, 0U, DB_OP_LOAD_L_DISP},
    {UINT16_C(0xf00f), UINT16_C(0x000c), DB_ROW_PROGRAM, 0U, DB_OP_LOAD_INDEX_B},
    {UINT16_C(0xf00f), UINT16_C(0x000d), DB_ROW_PROGRAM, 0U, DB_OP_LOAD_INDEX_W},
    {UINT16_C(0xf00f), UINT16_C(0x000e), DB_ROW_PROGRAM, 0U, DB_OP_LOAD_INDEX_L},
    {UINT16_C(0xf00f), UINT16_C(0x0004), DB_ROW_PROGRAM, 0U, DB_OP_STORE_INDEX_B},
    {UINT16_C(0xf00f), UINT16_C(0x0005), DB_ROW_PROGRAM, 0U, DB_OP_STORE_INDEX_W},
    {UINT16_C(0xf00f), UINT16_C(0x0006), DB_ROW_PROGRAM, 0U, DB_OP_STORE_INDEX_L},
    {UINT16_C(0xf00f), UINT16_C(0x6005), DB_ROW_PROGRAM, 0U, DB_OP_LOAD_W_POSTINC},
    {UINT16_C(0xf00f), UINT16_C(0x2004), DB_ROW_PROGRAM, 0U, DB_OP_STORE_B_PREDEC},
    {UINT16_C(0xf00f), UINT16_C(0x2005), DB_ROW_PROGRAM, 0U, DB_OP_STORE_W_PREDEC},
    {UINT16_C(0xf000), UINT16_C(0xb000), DB_ROW_PROGRAM, 1U, DB_OP_BSR},
    {UINT16_C(0xffff), UINT16_C(0x000b), DB_ROW_PROGRAM, 1U, DB_OP_RTS},
    {UINT16_C(0xff00), UINT16_C(0xc700), DB_ROW_PROGRAM, 1U, DB_OP_MOVA},
    {UINT16_C(0xf00f), UINT16_C(0x3000), DB_ROW_PROGRAM, 0U, DB_OP_CMP_EQ_REG},
    {UINT16_C(0xff00), UINT16_C(0x8800), DB_ROW_PROGRAM, 0U, DB_OP_CMP_EQ_IMM},
    {UINT16_C(0xf00f), UINT16_C(0x3002), DB_ROW_PROGRAM, 0U, DB_OP_CMP_HS},
    {UINT16_C(0xf00f), UINT16_C(0x3003), DB_ROW_PROGRAM, 0U, DB_OP_CMP_GE},
    {UINT16_C(0xf00f), UINT16_C(0x3006), DB_ROW_PROGRAM, 0U, DB_OP_CMP_HI},
    {UINT16_C(0xf00f), UINT16_C(0x3007), DB_ROW_PROGRAM, 0U, DB_OP_CMP_GT},
    {UINT16_C(0xf0ff), UINT16_C(0x4015), DB_ROW_PROGRAM, 0U, DB_OP_CMP_PL},
    {UINT16_C(0xf00f), UINT16_C(0x200c), DB_ROW_PROGRAM, 0U, DB_OP_CMP_STR},
    {UINT16_C(0xf0ff), UINT16_C(0x4011), DB_ROW_PROGRAM, 0U, DB_OP_CMP_PZ},
    {UINT16_C(0xf0ff), UINT16_C(0x0029), DB_ROW_PROGRAM, 0U, DB_OP_MOVT},
    {UINT16_C(0xffff), UINT16_C(0x0008), DB_ROW_PROGRAM, 0U, DB_OP_CLRT},
    {UINT16_C(0xffff), UINT16_C(0x0018), DB_ROW_PROGRAM, 0U, DB_OP_SETT},
    {UINT16_C(0xf00f), UINT16_C(0x3008), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x300a), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x300b), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x300e), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x300f), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x600b), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x600a), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x6007), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x2009), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x200a), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xff00), UINT16_C(0xcb00), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xff00), UINT16_C(0xca00), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x200d), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x6008), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x6009), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x600e), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf00f), UINT16_C(0x600f), DB_ROW_PROGRAM, 0U, DB_OP_B3},
    {UINT16_C(0xf0ff), UINT16_C(0x4000), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf0ff), UINT16_C(0x4008), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf0ff), UINT16_C(0x4018), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf0ff), UINT16_C(0x4009), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf0ff), UINT16_C(0x4019), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf0ff), UINT16_C(0x4029), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf0ff), UINT16_C(0x4020), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf0ff), UINT16_C(0x4021), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf00f), UINT16_C(0x400c), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf0ff), UINT16_C(0x4004), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf0ff), UINT16_C(0x4005), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf0ff), UINT16_C(0x4025), DB_ROW_PROGRAM, 0U, DB_OP_B4},
    {UINT16_C(0xf00f), UINT16_C(0x0007), DB_ROW_PROGRAM, 0U, DB_OP_B5},
    {UINT16_C(0xf00f), UINT16_C(0x200f), DB_ROW_PROGRAM, 0U, DB_OP_B5},
    {UINT16_C(0xf00f), UINT16_C(0x200e), DB_ROW_PROGRAM, 0U, DB_OP_B5},
    {UINT16_C(0xf00f), UINT16_C(0x300d), DB_ROW_PROGRAM, 0U, DB_OP_B5},
    {UINT16_C(0xf00f), UINT16_C(0x3005), DB_ROW_PROGRAM, 0U, DB_OP_B5},
    {UINT16_C(0xf0ff), UINT16_C(0x001a), DB_ROW_PROGRAM, 0U, DB_OP_B5},
    {UINT16_C(0xf0ff), UINT16_C(0x000a), DB_ROW_PROGRAM, 0U, DB_OP_B5},
    {UINT16_C(0xffff), UINT16_C(0x0028), DB_ROW_PROGRAM, 0U, DB_OP_B6},
    {UINT16_C(0xf00f), UINT16_C(0x2007), DB_ROW_PROGRAM, 0U, DB_OP_B6},
    {UINT16_C(0xf0ff), UINT16_C(0x400a), DB_ROW_PROGRAM, 0U, DB_OP_B6},
    {UINT16_C(0xf0ff), UINT16_C(0x401a), DB_ROW_PROGRAM, 0U, DB_OP_B6},
    {UINT16_C(0xf0ff), UINT16_C(0x4006), DB_ROW_PROGRAM, 0U, DB_OP_B6},
    {UINT16_C(0xf0ff), UINT16_C(0x4016), DB_ROW_PROGRAM, 0U, DB_OP_B6},
    {UINT16_C(0xf0ff), UINT16_C(0x4002), DB_ROW_PROGRAM, 0U, DB_OP_B6},
    {UINT16_C(0xf0ff), UINT16_C(0x4012), DB_ROW_PROGRAM, 0U, DB_OP_B6},
    {UINT16_C(0xf0ff), UINT16_C(0x401e), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xf0ff), UINT16_C(0x4017), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xf0ff), UINT16_C(0x0012), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xf0ff), UINT16_C(0x4013), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xff00), UINT16_C(0xc400), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xff00), UINT16_C(0xc500), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xff00), UINT16_C(0xc600), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xff00), UINT16_C(0xc000), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xff00), UINT16_C(0xc100), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xff00), UINT16_C(0xc200), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xff00), UINT16_C(0xcc00), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xff00), UINT16_C(0xcd00), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xff00), UINT16_C(0xce00), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xff00), UINT16_C(0xcf00), DB_ROW_PROGRAM, 0U, DB_OP_B7},
    {UINT16_C(0xffff), UINT16_C(0x0048), DB_ROW_PROGRAM, 0U, DB_OP_B8},
    {UINT16_C(0xffff), UINT16_C(0x0058), DB_ROW_PROGRAM, 0U, DB_OP_B8},
    {UINT16_C(0xf0ff), UINT16_C(0x401b), DB_ROW_PROGRAM, 0U, DB_OP_B8},
    {UINT16_C(0xf0ff), UINT16_C(0x0083), DB_ROW_PROGRAM, 0U, DB_OP_B9},
    {UINT16_C(0xf0ff), UINT16_C(0x406a), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf008), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf00a), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf000), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf00c), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf009), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf00b), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf006), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf007), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xffff), UINT16_C(0xfbfd), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xffff), UINT16_C(0xf3fd), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ff), UINT16_C(0x405a), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ff), UINT16_C(0x4056), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ff), UINT16_C(0x005a), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ff), UINT16_C(0x4052), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ff), UINT16_C(0x4066), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ff), UINT16_C(0x006a), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ff), UINT16_C(0x4062), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf001), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf002), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00e), UINT16_C(0xf004), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ef), UINT16_C(0xf00d), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ef), UINT16_C(0xf02d), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ef), UINT16_C(0xf04d), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ef), UINT16_C(0xf08d), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf003), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf0ff), UINT16_C(0xf06d), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},
    {UINT16_C(0xf00f), UINT16_C(0xf00e), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU}
};
_Static_assert(sizeof(db_rows) / sizeof(db_rows[0]) <= 255U, "a row index plus one must fit the one-byte index");

/* The program rows the video profile also decodes (mask, match): the forms the public-domain video example executes, nothing else. */
static const uint16_t video_rows[][2] = {
    {0xf00f, 0x200b}, {0xf00f, 0x2009}, {0xf0ff, 0x002a}, {0xf0ff, 0x402a}, {0xf000, 0xb000}, {0xf0ff, 0x400b}, {0xffff, 0x000b},
    {0xff00, 0xc700}, {0xff00, 0x8d00}, {0xf00f, 0x3007}, {0xf00f, 0x3003}, {0xf0ff, 0x4000}, {0xf0ff, 0x4008}, {0xf0ff, 0x4018},
    {0xf0ff, 0x4019}, {0xf0ff, 0x4028}, {0xf0ff, 0x4004}, {0xf0ff, 0x4005}, {0xf00f, 0x6004}, {0xf00f, 0x000c}, {0xff00, 0x8500},
    {0xf0ff, 0x0083}};

static int video_listed(const db_row *row) {
    for (size_t i = 0U; i < sizeof(video_rows) / sizeof(video_rows[0]); ++i)
        if (row->mask == video_rows[i][0] && row->match == video_rows[i][1]) return 1;
    return 0;
}

/* Fills the per-instance index: 0 means no row, else the row index plus one. Every subset of the bits
 * outside a row's mask is a word of that row. Called once by db_create; nothing else touches the index. */
void db_decode_init(db_machine *machine) {
    const uint8_t profile = machine->program != 0U ? DB_ROW_PROGRAM :
        machine->scene != 0U ? DB_ROW_SCENE : DB_ROW_DIAGNOSTIC;
    for (size_t i = 0U; i < sizeof(db_rows) / sizeof(db_rows[0]); ++i) {
        const int scene_integer = machine->program != 0U && (db_rows[i].profiles & DB_ROW_SCENE) != 0U &&
            db_rows[i].op != DB_OP_SYSTEM;
        const int boot_extra = machine->boot != 0U && (db_rows[i].op == DB_OP_SYSTEM ||
            (db_rows[i].op >= DB_OP_LOAD_INDEX_B && db_rows[i].op <= DB_OP_STORE_INDEX_L));
        const int video_program = machine->video != 0U && (db_rows[i].profiles & DB_ROW_PROGRAM) != 0U && video_listed(&db_rows[i]);
        if ((db_rows[i].profiles & profile) == 0U && !scene_integer && !video_program && !boot_extra) continue;
        const uint32_t free_bits = ~(uint32_t)db_rows[i].mask & UINT32_C(0xffff);
        uint32_t subset = 0U;
        do {
            machine->decode[db_rows[i].match | subset] = (uint8_t)(i + 1U);
            subset = (subset - free_bits) & free_bits;
        } while (subset != 0U);
    }
}

db_status db_run(db_machine *machine, uint32_t budget, db_run_result *out) {
    if (machine == NULL || out == NULL || machine->state.loaded == 0U)
        return DB_INVALID_ARGUMENT;
    if (budget > DB_MAX_BUDGET || UINT64_MAX - machine->state.retired < budget)
        return DB_LIMIT_EXCEEDED;

    db_run_result result = {0};
    result.requested = budget;
    while (result.retired < budget) {
        const uint32_t pc = machine->state.pc;
        uint32_t fetch_pc = pc;
        db_memory_kind fetch_kind = DB_MEMORY_INVALID;
        int fetch_index = -1;
        result.opcode = 0U;
        if (machine->boot != 0U && machine->bus == NULL) {
            /* The boot profile fetches through the resolver and read_bus, the same one data path: only an
             * executable window answers, an odd PC or a two-byte read across a window edge is a fetch fault,
             * and the open bus never covers instruction fetch. A real BIOS vectors through its own code, so
             * the program exit sentinel and the HLE BIOS-vector path are skipped. */
            fetch_kind = resolve_memory(machine, pc, 2U, 2U, 0, 0, &fetch_index);
            if ((pc & 1U) != 0U || !boot_executable(fetch_kind, fetch_index)) {
                result.stop = DB_STOP_FETCH_FAULT;
                result.fault_address = pc;
                break;
            }
        } else if ((pc & 1U) != 0U ||
            (machine->bus == NULL && !span_contains(pc, 2U, ram_base(machine), ram_size(machine)))) {
            if (machine->program != 0U && machine->state.pending_branch == 0U && pc == DB_PROGRAM_EXIT) {
                result.stop = DB_STOP_PROGRAM_RETURN; /* declared exit: nothing retired, no fault address */
                break;
            }
            if (machine->state.pending_branch == 0U && db_gd_sys_hit(machine, pc)) { /* a BIOS vector sentinel */
                result.stop = db_gd_sys_call(machine, pc);
                if (result.stop != DB_STOP_BUDGET) {
                    result.fault_address = pc;
                    result.opcode = (uint16_t)machine->state.gpr[7]; /* the unsupported function's low sixteen bits */
                    break;
                }
                machine->state.pc = machine->pr; /* the call returns; one retired instruction, r1 to r14, pr and T kept */
                ++machine->state.retired;
                if (machine->gd.drive.deadline != 0U && machine->gd.drive.deadline <= machine->state.retired)
                    db_gd_drive_tick(machine);
                ++result.retired;
                continue;
            }
            fetch_pc = alias_view(machine, pc); /* the program profile's uncached alias runs from RAM; the pc stays put */
            if ((pc & 1U) != 0U || !span_contains(fetch_pc, 2U, ram_base(machine), ram_size(machine))) {
                result.stop = DB_STOP_FETCH_FAULT;
                result.fault_address = pc;
                break;
            }
        }
        if (machine->holly.wake <= machine->state.retired) {
            /* Fixed order: TMU0 fires first when due; the request is accepted only above IMASK with BL clear outside a delay
             * slot, and the Holly level wins a tie with the TMU0 candidate; otherwise the TMU block below decides. */
            if (machine->tmu_wake <= machine->state.retired) tmu_fire(machine);
            holly_fire(machine);
            const int level = holly_level(machine);
            if (machine->state.pending_branch == 0U && (machine->sr & DB_SR_BL) == 0U && level > (int)((machine->sr >> 4U) & 15U) &&
                level >= tmu_level(machine)) {
                machine->intevt = level == 6 ? DB_INTEVT_HOLLY6 : level == 4 ? DB_INTEVT_HOLLY4 : DB_INTEVT_HOLLY2;
                ++machine->counters.interrupts[level == 6 ? 0 : level == 4 ? 1 : 2];
                machine->state.pc = take_interrupt(machine);
                continue; /* entry consumes no budget and no tick */
            }
        }
        if (machine->tmu_wake <= machine->state.retired) {
            tmu_fire(machine);
            if (machine->state.pending_branch == 0U && tmu_request(machine)) {
                const int channel = tmu_pending(machine);
                machine->intevt = channel == 1 ? DB_INTEVT_TMU1 : channel == 2 ? DB_INTEVT_TMU2 : DB_INTEVT_TMU0;
                machine->state.pc = enter_exception(machine, machine->state.pc, DB_VECTOR_INTERRUPT);
                continue; /* entry consumes no budget and no tick; the vector is fetch-checked next */
            }
        }
        const uint16_t opcode = fetch_kind != DB_MEMORY_INVALID
            ? (uint16_t)read_bus(machine, fetch_kind, pc, 2U, fetch_index)
            : guest_fetch(machine, fetch_pc);
        const unsigned n = (opcode >> 8U) & 15U;
        const unsigned source = (opcode >> 4U) & 15U;
        const uint32_t had_pending = machine->state.pending_branch;
        const uint32_t pending_target = machine->state.branch_target;
        result.opcode = opcode;

        /* FPU disable (manual 5.6.2 items 11 and 12): with SR.FD set, every word whose first four bits are F except
         * H'FFFD, and every decoded LDS, STS, LDS.L and STS.L of FPUL and FPSCR, takes the general exception, decoded
         * or not, ahead of the unsupported stop and every register, memory and FPSCR access. The exception saves the
         * instruction address (the preceding delayed branch in a slot, whose pending branch is dropped), enters at
         * VBR + H'100 and retires nothing. A BL already set is a manual reset transition: the boot profile names it,
         * the older profiles keep their generic stop. */
        if ((machine->sr & DB_SR_FD) != 0U &&
            (machine->program != 0U || machine->scene != 0U || machine->boot != 0U)) {
            const unsigned fd_row = machine->decode[opcode];
            if ((opcode >= UINT16_C(0xf000) && opcode != UINT16_C(0xfffd)) ||
                (fd_row != 0U && db_rows[fd_row - 1U].op == DB_OP_FPU)) {
                if ((machine->sr & DB_SR_BL) != 0U) {
                    if (machine->boot != 0U) {
                        result.stop = DB_STOP_BL1_EXCEPTION;
                        result.fault_address = had_pending != 0U ? DB_EXPEVT_FPU_DISABLE_SLOT : DB_EXPEVT_FPU_DISABLE;
                        break;
                    }
                    result.stop = DB_STOP_UNSUPPORTED_OPCODE;
                    break;
                }
                machine->expevt = had_pending != 0U ? DB_EXPEVT_FPU_DISABLE_SLOT : DB_EXPEVT_FPU_DISABLE;
                machine->state.pending_branch = 0U;
                machine->state.branch_target = 0U;
                machine->state.pc = enter_exception(machine, had_pending != 0U ? pc - 2U : pc, DB_VECTOR_GENERAL);
                continue;
            }
        }

        /* A word with no row in this profile is unsupported, never slot-illegal. */
        const unsigned row_index = machine->decode[opcode];
        if (row_index == 0U) {
            if (machine->boot != 0U) {
                const uint16_t hint = opcode & UINT16_C(0xf0ff);
                if (hint == UINT16_C(0x00c3)) {
                    /* MOVCA.L R0,@Rn is the plain longword store; a refusal is a normal store fault. */
                    if (store_access(machine, machine->state.gpr[n], 4U, machine->state.gpr[0], &result) == 0)
                        break;
                    boot_retire(machine, pc, had_pending, pending_target, &result);
                    continue;
                }
                if (hint == UINT16_C(0x0093) || hint == UINT16_C(0x00a3) || hint == UINT16_C(0x00b3) ||
                    opcode == UINT16_C(0x001b) || opcode == UINT16_C(0x003b) || hint == UINT16_C(0x40fa) ||
                    hint == UINT16_C(0x00fa) || (opcode & UINT16_C(0xf08f)) == UINT16_C(0x0082)) {
                    /* OCBI, OCBP, OCBWB, SLEEP and LDTLB have no further modelled effect; the DBR transfers and
                     * STC Rm_BANK,Rn (bit 7 set, bank in bits 6-4) read or write their register. */
                    if (hint == UINT16_C(0x40fa)) machine->dbr = machine->state.gpr[n]; else if (hint == UINT16_C(0x00fa)) machine->state.gpr[n] = machine->dbr;
                    else if ((opcode & UINT16_C(0xf08f)) == UINT16_C(0x0082)) machine->state.gpr[n] = machine->bank[(opcode >> 4U) & 7U];
                    boot_retire(machine, pc, had_pending, pending_target, &result);
                    continue;
                }
            }
            result.stop = DB_STOP_UNSUPPORTED_OPCODE;
            break;
        }
        const db_row *row = &db_rows[row_index - 1U];
        if (had_pending != 0U && row->slot_illegal != 0U) {
            result.stop = DB_STOP_ILLEGAL_SLOT;
            break;
        }

        /* A stop inside an arm leaves the switch with result.stop set; the check after it ends the run. */
        uint32_t next_pc = pc + 2U;
        switch (row->op) {
        case DB_OP_MOV_IMM: {
            const uint32_t immediate = opcode & UINT16_C(0x00ff);
            machine->state.gpr[n] = (immediate & UINT32_C(0x80)) != 0U
                ? UINT32_C(0xffffff00) | immediate : immediate;
            break;
        }
        case DB_OP_ADD_IMM: {
            const uint32_t immediate = opcode & UINT16_C(0x00ff);
            machine->state.gpr[n] += (immediate & UINT32_C(0x80)) != 0U
                ? UINT32_C(0xffffff00) | immediate : immediate;
            break;
        }
        case DB_OP_MOV_REG:
            machine->state.gpr[n] = machine->state.gpr[source];
            break;
        case DB_OP_ADD_REG:
            machine->state.gpr[n] += machine->state.gpr[source];
            break;
        case DB_OP_CMP_EQ_REG:
            machine->state.t = machine->state.gpr[n] == machine->state.gpr[source] ? 1U : 0U;
            break;
        case DB_OP_CMP_EQ_IMM: {
            const uint32_t immediate = opcode & UINT16_C(0x00ff);
            const uint32_t extended = (immediate & UINT32_C(0x80)) != 0U
                ? UINT32_C(0xffffff00) | immediate : immediate;
            machine->state.t = machine->state.gpr[0] == extended ? 1U : 0U;
            break;
        }
        case DB_OP_CMP_HS:
            machine->state.t = machine->state.gpr[n] >= machine->state.gpr[source] ? 1U : 0U;
            break;
        case DB_OP_CMP_GE:
            machine->state.t = (machine->state.gpr[n] ^ UINT32_C(0x80000000)) >=
                (machine->state.gpr[source] ^ UINT32_C(0x80000000)) ? 1U : 0U;
            break;
        case DB_OP_CMP_HI:
            machine->state.t = machine->state.gpr[n] > machine->state.gpr[source] ? 1U : 0U;
            break;
        case DB_OP_CMP_GT:
            machine->state.t = (machine->state.gpr[n] ^ UINT32_C(0x80000000)) >
                (machine->state.gpr[source] ^ UINT32_C(0x80000000)) ? 1U : 0U;
            break;
        case DB_OP_CMP_PL:
            machine->state.t = (machine->state.gpr[n] & UINT32_C(0x80000000)) == 0U &&
                machine->state.gpr[n] != 0U ? 1U : 0U;
            break;
        case DB_OP_CMP_STR: {
            const uint32_t different = machine->state.gpr[n] ^ machine->state.gpr[source];
            machine->state.t = (different & UINT32_C(0x000000ff)) == 0U ||
                (different & UINT32_C(0x0000ff00)) == 0U ||
                (different & UINT32_C(0x00ff0000)) == 0U ||
                (different & UINT32_C(0xff000000)) == 0U ? 1U : 0U;
            break;
        }
        case DB_OP_CMP_PZ:
            machine->state.t = (machine->state.gpr[n] & UINT32_C(0x80000000)) == 0U ? 1U : 0U;
            break;
        case DB_OP_MOVT:
            machine->state.gpr[n] = machine->state.t & 1U;
            break;
        case DB_OP_CLRT:
            machine->state.t = 0U;
            break;
        case DB_OP_SETT:
            machine->state.t = 1U;
            break;
        case DB_OP_B3: {
            uint32_t value = 0U;
            const uint32_t logical_immediate = (uint32_t)(opcode & UINT16_C(0x00ff));
            if ((opcode & UINT16_C(0xff00)) == UINT16_C(0xcb00)) {
                machine->state.gpr[0] |= logical_immediate;
            } else if ((opcode & UINT16_C(0xff00)) == UINT16_C(0xca00)) {
                machine->state.gpr[0] ^= logical_immediate;
            } else {
                const uint32_t left = machine->state.gpr[n];
                const uint32_t right = machine->state.gpr[source];
                switch (opcode & UINT16_C(0xf00f)) {
                case UINT16_C(0x3008): /* SUB Rm,Rn */
                    value = left - right;
                    break;
                case UINT16_C(0x300a): { /* SUBC: T is borrow-in and borrow-out. */
                    const uint64_t subtrahend = (uint64_t)right + (uint64_t)(machine->state.t & 1U);
                    value = left - (uint32_t)subtrahend;
                    machine->state.t = (uint64_t)left < subtrahend ? 1U : 0U;
                    break;
                }
                case UINT16_C(0x300b): { /* SUBV: signed overflow from unsigned bit patterns. */
                    value = left - right;
                    machine->state.t = (((left ^ right) & (left ^ value) & UINT32_C(0x80000000)) != 0U)
                        ? 1U : 0U;
                    break;
                }
                case UINT16_C(0x300e): { /* ADDC: widen before adding the incoming carry. */
                    const uint64_t sum = (uint64_t)left + (uint64_t)right +
                        (uint64_t)(machine->state.t & 1U);
                    value = (uint32_t)sum;
                    machine->state.t = (sum >> 32U) != 0U ? 1U : 0U;
                    break;
                }
                case UINT16_C(0x300f): { /* ADDV: signed overflow from unsigned bit patterns. */
                    value = left + right;
                    machine->state.t = ((~(left ^ right) & (left ^ value) & UINT32_C(0x80000000)) != 0U)
                        ? 1U : 0U;
                    break;
                }
                case UINT16_C(0x600b):
                    value = 0U - right;
                    break;
                case UINT16_C(0x600a): { /* NEGC: 0 - Rm - T, with unsigned borrow-out. */
                    const uint64_t subtrahend = (uint64_t)right + (uint64_t)(machine->state.t & 1U);
                    value = 0U - (uint32_t)subtrahend;
                    machine->state.t = subtrahend != 0U ? 1U : 0U;
                    break;
                }
                case UINT16_C(0x6007):
                    value = ~right;
                    break;
                case UINT16_C(0x2009):
                    value = left & right;
                    break;
                case UINT16_C(0x200a):
                    value = left ^ right;
                    break;
                case UINT16_C(0x200d):
                    value = (right << 16U) | (left >> 16U);
                    break;
                case UINT16_C(0x6008):
                    value = (right & UINT32_C(0xffff0000)) |
                        ((right & UINT32_C(0x000000ff)) << 8U) |
                        ((right & UINT32_C(0x0000ff00)) >> 8U);
                    break;
                case UINT16_C(0x6009):
                    value = (right << 16U) | (right >> 16U);
                    break;
                case UINT16_C(0x600e):
                    value = (right & UINT32_C(0x000000ff)) | UINT32_C(0xffffff00);
                    if ((right & UINT32_C(0x00000080)) == 0U)
                        value = right & UINT32_C(0x000000ff);
                    break;
                case UINT16_C(0x600f):
                    value = (right & UINT32_C(0x0000ffff)) | UINT32_C(0xffff0000);
                    if ((right & UINT32_C(0x00008000)) == 0U)
                        value = right & UINT32_C(0x0000ffff);
                    break;
                default:
                    result.stop = DB_STOP_UNSUPPORTED_OPCODE;
                    break;
                }
                if (result.stop == DB_STOP_BUDGET) machine->state.gpr[n] = value;
            }
            break;
        }
        case DB_OP_B4: {
            const uint32_t old_value = machine->state.gpr[n];
            if ((opcode & UINT16_C(0xf00f)) == UINT16_C(0x400c)) {
                /* SHAD Rm,Rn: sign selects direction; zero low bits means shift by 32. */
                const uint32_t control = machine->state.gpr[source];
                const unsigned count = (unsigned)(control & UINT32_C(31));
                const int negative = (control & UINT32_C(0x80000000)) != 0U;
                if (negative == 0) {
                    machine->state.gpr[n] = count == 0U ? old_value : old_value << count;
                } else if (count == 0U) {
                    machine->state.gpr[n] = (old_value & UINT32_C(0x80000000)) != 0U ? UINT32_MAX : 0U;
                } else {
                    const unsigned shift = 32U - count;
                    uint32_t shifted = old_value >> shift;
                    if ((old_value & UINT32_C(0x80000000)) != 0U)
                        shifted |= UINT32_MAX << (32U - shift);
                    machine->state.gpr[n] = shifted;
                }
            } else switch (opcode & UINT16_C(0xf0ff)) {
            case UINT16_C(0x4000): /* SHLL Rn */
            case UINT16_C(0x4020): /* SHAL Rn */
                machine->state.t = old_value >> 31U;
                machine->state.gpr[n] = old_value << 1U;
                break;
            case UINT16_C(0x4008): /* SHLL2 Rn */
                machine->state.gpr[n] = old_value << 2U;
                break;
            case UINT16_C(0x4018): /* SHLL8 Rn */
                machine->state.gpr[n] = old_value << 8U;
                break;
            case UINT16_C(0x4009): /* SHLR2 Rn */
                machine->state.gpr[n] = old_value >> 2U;
                break;
            case UINT16_C(0x4019): /* SHLR8 Rn */
                machine->state.gpr[n] = old_value >> 8U;
                break;
            case UINT16_C(0x4029): /* SHLR16 Rn */
                machine->state.gpr[n] = old_value >> 16U;
                break;
            case UINT16_C(0x4021): /* SHAR Rn */
                machine->state.t = old_value & 1U;
                machine->state.gpr[n] = (old_value >> 1U) |
                    ((old_value & UINT32_C(0x80000000)) != 0U ? UINT32_C(0x80000000) : 0U);
                break;
            case UINT16_C(0x4004): /* ROTL Rn */
                machine->state.t = old_value >> 31U;
                machine->state.gpr[n] = (old_value << 1U) | machine->state.t;
                break;
            case UINT16_C(0x4005): /* ROTR Rn */
                machine->state.t = old_value & 1U;
                machine->state.gpr[n] = (old_value >> 1U) | (machine->state.t << 31U);
                break;
            case UINT16_C(0x4025): { /* ROTCR Rn: shift through the incoming T, then publish the old LSB. */
                const uint32_t incoming_t = machine->state.t & 1U;
                machine->state.t = old_value & 1U;
                machine->state.gpr[n] = (old_value >> 1U) | (incoming_t << 31U);
                break;
            }
            default:
                result.stop = DB_STOP_UNSUPPORTED_OPCODE;
                break;
            }
            break;
        }
        case DB_OP_B5: {
            const uint32_t left = machine->state.gpr[n];
            const uint32_t right = machine->state.gpr[source];
            if ((opcode & UINT16_C(0xf00f)) == UINT16_C(0x0007)) {
                machine->macl = left * right;
            } else if ((opcode & UINT16_C(0xf00f)) == UINT16_C(0x200f)) {
                const uint32_t low_left = left & UINT32_C(0xffff);
                const uint32_t low_right = right & UINT32_C(0xffff);
                const int32_t signed_left = (int32_t)low_left -
                    ((low_left & UINT32_C(0x8000)) != 0U ? INT32_C(0x10000) : 0);
                const int32_t signed_right = (int32_t)low_right -
                    ((low_right & UINT32_C(0x8000)) != 0U ? INT32_C(0x10000) : 0);
                machine->macl = (uint32_t)(signed_left * signed_right);
            } else if ((opcode & UINT16_C(0xf00f)) == UINT16_C(0x200e)) {
                machine->macl = (left & UINT32_C(0xffff)) * (right & UINT32_C(0xffff));
            } else if ((opcode & UINT16_C(0xf00f)) == UINT16_C(0x300d)) {
                const int64_t signed_left = (left & UINT32_C(0x80000000)) != 0U
                    ? (int64_t)left - INT64_C(0x100000000) : (int64_t)left;
                const int64_t signed_right = (right & UINT32_C(0x80000000)) != 0U
                    ? (int64_t)right - INT64_C(0x100000000) : (int64_t)right;
                const uint64_t product = (uint64_t)(signed_left * signed_right);
                machine->mach = (uint32_t)(product >> 32U);
                machine->macl = (uint32_t)product;
            } else if ((opcode & UINT16_C(0xf00f)) == UINT16_C(0x3005)) {
                const uint64_t product = (uint64_t)left * (uint64_t)right;
                machine->mach = (uint32_t)(product >> 32U);
                machine->macl = (uint32_t)product;
            } else if ((opcode & UINT16_C(0xf0ff)) == UINT16_C(0x001a)) {
                machine->state.gpr[n] = machine->mach;
            } else {
                machine->state.gpr[n] = machine->macl;
            }
            break;
        }
        case DB_OP_B6: {
            const uint16_t family = opcode & UINT16_C(0xf0ff);
            if (opcode == UINT16_C(0x0028)) {
                machine->mach = 0U;
                machine->macl = 0U;
            } else if ((opcode & UINT16_C(0xf00f)) == UINT16_C(0x2007)) {
                const uint32_t q = machine->state.gpr[n] >> 31U;
                const uint32_t m = machine->state.gpr[source] >> 31U;
                machine->sr = (machine->sr & ~(DB_SR_Q | DB_SR_M)) |
                    (q != 0U ? DB_SR_Q : 0U) | (m != 0U ? DB_SR_M : 0U);
                machine->state.t = q ^ m;
            } else if (family == UINT16_C(0x400a) || family == UINT16_C(0x401a)) {
                if (family == UINT16_C(0x400a)) machine->mach = machine->state.gpr[n];
                else machine->macl = machine->state.gpr[n];
            } else if (family == UINT16_C(0x4006) || family == UINT16_C(0x4016)) {
                uint32_t value = 0U;
                const uint32_t address = machine->state.gpr[n];
                if (load_access(machine, address, 4U, &value, &result) == 0) break;
                if (family == UINT16_C(0x4006)) machine->mach = value;
                else machine->macl = value;
                machine->state.gpr[n] += 4U;
            } else if (family == UINT16_C(0x4002) || family == UINT16_C(0x4012)) {
                const uint32_t address = machine->state.gpr[n] - 4U;
                const uint32_t value = family == UINT16_C(0x4002) ? machine->mach : machine->macl;
                if (store_access(machine, address, 4U, value, &result) == 0) break;
                machine->state.gpr[n] = address;
            } else {
                result.stop = DB_STOP_UNSUPPORTED_OPCODE;
            }
            break;
        }
        case DB_OP_B7: {
            const uint16_t top = opcode & UINT16_C(0xff00);
            const uint16_t family = opcode & UINT16_C(0xf0ff);
            if (family == UINT16_C(0x401e)) {
                machine->gbr = machine->state.gpr[n];
            } else if (family == UINT16_C(0x4017)) {
                uint32_t value = 0U;
                const uint32_t address = machine->state.gpr[n];
                if (load_access(machine, address, 4U, &value, &result) == 0) break;
                machine->gbr = value;
                machine->state.gpr[n] += 4U;
            } else if (family == UINT16_C(0x0012)) {
                machine->state.gpr[n] = machine->gbr;
            } else if (family == UINT16_C(0x4013)) {
                const uint32_t address = machine->state.gpr[n] - 4U;
                if (store_access(machine, address, 4U, machine->gbr, &result) == 0) break;
                machine->state.gpr[n] = address;
            } else if (top == UINT16_C(0xc400) || top == UINT16_C(0xc500) ||
                       top == UINT16_C(0xc600) || top == UINT16_C(0xc000) ||
                       top == UINT16_C(0xc100) || top == UINT16_C(0xc200)) {
                const unsigned width = 1U << ((opcode >> 8U) & 3U);
                const int is_load = top == UINT16_C(0xc400) || top == UINT16_C(0xc500) ||
                    top == UINT16_C(0xc600);
                const uint32_t address = machine->gbr + (uint32_t)(opcode & UINT16_C(0x00ff)) * width;
                uint32_t value = machine->state.gpr[0];
                if (is_load) {
                    if (load_access(machine, address, width, &value, &result) == 0) break;
                    if (width == 1U && (value & UINT32_C(0x80)) != 0U) value |= UINT32_C(0xffffff00);
                    if (width == 2U && (value & UINT32_C(0x8000)) != 0U) value |= UINT32_C(0xffff0000);
                    machine->state.gpr[0] = value;
                } else if (store_access(machine, address, width, value, &result) == 0) break;
            } else {
                const uint32_t address = machine->gbr + machine->state.gpr[0];
                uint32_t value = 0U;
                if (load_access(machine, address, 1U, &value, &result) == 0) break;
                const uint8_t immediate = (uint8_t)opcode;
                if (top == UINT16_C(0xcc00)) {
                    machine->state.t = (value & immediate) == 0U ? 1U : 0U;
                } else {
                    if (top == UINT16_C(0xcd00)) value &= immediate;
                    else if (top == UINT16_C(0xce00)) value ^= immediate;
                    else value |= immediate;
                    if (store_access(machine, address, 1U, value, &result) == 0) break;
                }
            }
            break;
        }
        case DB_OP_B8: {
            if (opcode == UINT16_C(0x0048)) {
                machine->sr &= ~UINT32_C(2); /* CLRS clears S and leaves the separately stored T untouched. */
            } else if (opcode == UINT16_C(0x0058)) {
                machine->sr |= UINT32_C(2); /* SETS sets S and leaves T untouched. */
            } else {
                const uint32_t address = machine->state.gpr[n];
                uint32_t old_value = 0U;
                if (load_access(machine, address, 1U, &old_value, &result) == 0) break;
                const uint32_t new_value = old_value | UINT32_C(0x80);
                /* Commit T only after the store succeeds so a rejected access has no guest mutation. */
                if (store_access(machine, address, 1U, new_value, &result) == 0) break;
                machine->state.t = old_value == 0U ? 1U : 0U;
            }
            break;
        }
        case DB_OP_B9: {
            const uint32_t address = machine->state.gpr[n];
            if (address >= UINT32_C(0xe0000000) && address <= UINT32_C(0xe3ffffff)) {
                if (machine->boot != 0U) {
                    /* The boot profile drains the 32-byte store queue to the QACR-composed address;
                     * a refused destination retires nothing and mutates nothing. */
                    db_stop pref_stop = DB_STOP_STORE_FAULT;
                    if (boot_pref_drain(machine, address, &pref_stop) == 0) {
                        result.stop = pref_stop;
                        result.fault_address = address;
                        break;
                    }
                } else {
                    result.stop = DB_STOP_UNSUPPORTED_OPCODE; /* PREF uses an unmodeled store-queue transfer here. */
                }
            }
            break; /* The operand-cache hint otherwise has no modeled state or data access. */
        }
        case DB_OP_TST_REG:
            machine->state.t = (machine->state.gpr[n] & machine->state.gpr[source]) == 0U
                ? 1U : 0U;
            break;
        case DB_OP_TST_IMM:
            machine->state.t = (machine->state.gpr[0] & (opcode & UINT16_C(0xff))) == 0U ? 1U : 0U;
            break;
        case DB_OP_AND_IMM:
            /* AND #imm,R0: the immediate is zero-extended; no other register and not T changes. */
            machine->state.gpr[0] &= (uint32_t)(opcode & UINT16_C(0x00ff));
            break;
        case DB_OP_SHLD: {
            /* SHLD Rm,Rn: the low five bits of Rm are the amount; a non-negative Rm shifts Rn left, a
             * negative Rm shifts it right logically by 32 minus the amount, and amount 0 with Rm < 0 gives 0. */
            const uint32_t control = machine->state.gpr[source];
            const unsigned amount = (unsigned)(control & UINT32_C(31));
            if ((control & UINT32_C(0x80000000)) == 0U)
                machine->state.gpr[n] <<= amount;
            else
                machine->state.gpr[n] = amount != 0U ? machine->state.gpr[n] >> (32U - amount) : 0U;
            break;
        }
        case DB_OP_STORE:
        case DB_OP_DISP_STORE:
        case DB_OP_PREDEC_STORE: {
            const int is_disp_store = row->op == DB_OP_DISP_STORE;
            const int is_predec_store = row->op == DB_OP_PREDEC_STORE;
            const unsigned width = is_disp_store || is_predec_store ? 4U : 1U << (opcode & 3U);
            const uint32_t address = machine->state.gpr[n] +
                (is_disp_store ? (uint32_t)(opcode & 15U) * 4U :
                 is_predec_store ? UINT32_C(0xfffffffc) : 0U);
            int pvr_index = -1;
            db_memory_kind kind = guest_resolve(machine, address, width, width, &pvr_index);
            if ((address & (width - 1U)) != 0U || kind == DB_MEMORY_INVALID) {
                result.stop = machine->scene != 0U && is_maple_address(address) ? DB_STOP_MAPLE_FAULT :
                    (machine->scene != 0U &&
                     (is_aica_register_address(address) || is_aica_sound_address(address)))
                        ? DB_STOP_AICA_FAULT : DB_STOP_STORE_FAULT;
                result.fault_address = address;
                break;
            }
            db_stop store_fault = DB_STOP_STORE_FAULT;
            if (guest_write(machine, kind, address, width, pvr_index,
                            machine->state.gpr[source], &store_fault) == 0) {
                result.stop = store_fault;
                result.fault_address = address;
                break;
            }
            /* The old source value is stored even when m == n. Commit the
             * decrement only after the bus write succeeds (profile faults). */
            if (is_predec_store) machine->state.gpr[n] = address;
            break;
        }
        case DB_OP_LOAD: {
            const unsigned width = 1U << (opcode & 3U);
            const uint32_t address = machine->state.gpr[source];
            int pvr_index = -1;
            db_memory_kind kind = guest_resolve(machine, address, width, width, &pvr_index);
            if ((address & (width - 1U)) != 0U || kind == DB_MEMORY_INVALID || read_refused(kind, pvr_index)) {
                result.stop = machine->scene != 0U && is_maple_address(address) ? DB_STOP_MAPLE_FAULT :
                    (machine->scene != 0U &&
                     (is_aica_register_address(address) || is_aica_sound_address(address)))
                        ? DB_STOP_AICA_FAULT : DB_STOP_LOAD_FAULT;
                result.fault_address = address;
                break;
            }
            uint32_t value = guest_read(machine, kind, address, width, pvr_index);
            if (width == 1U && (value & UINT32_C(0x80)) != 0U) value |= UINT32_C(0xffffff00);
            if (width == 2U && (value & UINT32_C(0x8000)) != 0U) value |= UINT32_C(0xffff0000);
            machine->state.gpr[n] = value;
            break;
        }
        case DB_OP_EXTU:
            machine->state.gpr[n] = machine->state.gpr[source] &
                ((opcode & 1U) != 0U ? UINT32_C(0xffff) : UINT32_C(0xff));
            break;
        case DB_OP_LITERAL_W:
        case DB_OP_LITERAL_L: {
            const int is_word_literal = row->op == DB_OP_LITERAL_W;
            const unsigned width = is_word_literal ? 2U : 4U;
            const uint64_t aligned_pc = is_word_literal ? (uint64_t)pc + UINT64_C(4) :
                ((uint64_t)pc + UINT64_C(4)) & ~UINT64_C(3);
            const uint64_t literal_address = aligned_pc +
                (uint64_t)(opcode & UINT16_C(0x00ff)) * width;
            uint32_t value = 0U;
            if (guest_literal(machine, literal_address, width, &value) == 0) {
                result.stop = DB_STOP_LOAD_FAULT;
                result.fault_address = literal_address > UINT32_MAX
                    ? UINT32_MAX : (uint32_t)literal_address;
                break;
            }
            if (is_word_literal && (value & UINT32_C(0x8000)) != 0U) value |= UINT32_C(0xffff0000);
            machine->state.gpr[n] = value;
            break;
        }
        case DB_OP_DT:
            --machine->state.gpr[n];
            machine->state.t = machine->state.gpr[n] == 0U ? 1U : 0U;
            break;
        case DB_OP_BF:
        case DB_OP_BT: {
            const int is_bf = row->op == DB_OP_BF;
            if ((machine->state.t == 0U) == (is_bf != 0)) {
                int32_t displacement = (int32_t)(opcode & UINT16_C(0x00ff));
                if ((displacement & 0x80) != 0) displacement -= 0x100;
                const int64_t target = (int64_t)pc + INT64_C(4) + (int64_t)displacement * INT64_C(2);
                next_pc = (uint32_t)target;
            }
            break;
        }
        case DB_OP_BT_S: {
            if (machine->state.t != 0U) {
                int32_t displacement = (int32_t)(opcode & UINT16_C(0x00ff));
                if ((displacement & 0x80) != 0) displacement -= 0x100;
                machine->state.pending_branch = 1U;
                machine->state.branch_target = pc + 4U + (uint32_t)(displacement * 2);
            }
            break;
        }
        case DB_OP_BRA:
        case DB_OP_BSR:
        case DB_OP_JMP:
        case DB_OP_BFS: {
            const int is_jmp = row->op == DB_OP_JMP;
            const int is_bfs = row->op == DB_OP_BFS;
            int32_t displacement = 0;
            if (is_bfs) {
                displacement = (int32_t)(opcode & UINT16_C(0x00ff));
                if ((displacement & 0x80) != 0) displacement -= 0x100;
            } else if ((opcode & UINT16_C(0xe000)) == UINT16_C(0xa000)) {
                displacement = (int32_t)(opcode & UINT16_C(0x0fff));
                if ((displacement & 0x0800) != 0) displacement -= 0x1000;
            }
            machine->state.pending_branch = 1U;
            machine->state.branch_target = is_jmp != 0
                ? machine->state.gpr[n]
                : pc + 4U + (is_bfs && machine->state.t != 0U ? 0U : (uint32_t)(displacement * 2));
            if (row->op == DB_OP_BSR) machine->pr = pc + 4U; /* set before the slot runs */
            break;
        }
        case DB_OP_JSR:
            machine->state.pending_branch = 1U;
            machine->state.branch_target = machine->state.gpr[n]; /* capture before the slot can change Rn */
            machine->pr = pc + 4U; /* set before the slot runs */
            break;
        case DB_OP_BRAF:
        case DB_OP_BSRF:
            machine->state.pending_branch = 1U;
            machine->state.branch_target = pc + 4U + machine->state.gpr[n];
            if (row->op == DB_OP_BSRF) machine->pr = pc + 4U; /* set before the slot runs */
            break;
        case DB_OP_RTS:
            machine->state.pending_branch = 1U;
            machine->state.branch_target = machine->pr; /* captured now: the slot may change PR */
            break;
        case DB_OP_MOVA:
            machine->state.gpr[0] = (pc & ~UINT32_C(3)) + 4U + (uint32_t)(opcode & UINT16_C(0x00ff)) * 4U;
            break;
        case DB_OP_LOAD_B_DISP_R0: {
            /* MOV.B @(disp,Rm),R0: the byte displacement is unscaled; a failed access commits nothing. */
            const uint32_t address = machine->state.gpr[source] + (uint32_t)(opcode & 15U);
            uint32_t value = 0U;
            if (load_access(machine, address, 1U, &value, &result) == 0) break;
            machine->state.gpr[0] = (value ^ UINT32_C(0x80)) - UINT32_C(0x80);
            break;
        }
        case DB_OP_LOAD_B_POSTINC:
        case DB_OP_LOAD_W_DISP: {
            /* MOV.B @Rm+,Rn: with m == n the loaded value wins and Rm is not incremented. MOV.W @(disp,Rm),R0. */
            const int is_byte = row->op == DB_OP_LOAD_B_POSTINC;
            const unsigned width = is_byte ? 1U : 2U;
            const uint32_t address = machine->state.gpr[source] + (is_byte ? 0U : (uint32_t)(opcode & 15U) * 2U);
            uint32_t value = 0U;
            if (load_access(machine, address, width, &value, &result) == 0) break;
            value = is_byte ? (value ^ UINT32_C(0x80)) - UINT32_C(0x80) : (value ^ UINT32_C(0x8000)) - UINT32_C(0x8000);
            if (is_byte && source != n) machine->state.gpr[source] += 1U;
            machine->state.gpr[is_byte ? n : 0U] = value;
            break;
        }
        case DB_OP_LOAD_L_DISP: {
            const uint32_t address = machine->state.gpr[source] + (uint32_t)(opcode & 15U) * 4U;
            uint32_t value = 0U;
            if (load_access(machine, address, 4U, &value, &result) == 0) break;
            machine->state.gpr[n] = value;
            break;
        }
        case DB_OP_LOAD_INDEX_B:
        case DB_OP_LOAD_INDEX_W:
        case DB_OP_LOAD_INDEX_L: {
            const unsigned width = row->op == DB_OP_LOAD_INDEX_B ? 1U :
                row->op == DB_OP_LOAD_INDEX_W ? 2U : 4U;
            const uint32_t address = machine->state.gpr[0] + machine->state.gpr[source];
            uint32_t value = 0U;
            if (load_access(machine, address, width, &value, &result) == 0) break;
            if (width == 1U) value = (value ^ UINT32_C(0x80)) - UINT32_C(0x80);
            else if (width == 2U) value = (value ^ UINT32_C(0x8000)) - UINT32_C(0x8000);
            machine->state.gpr[n] = value;
            break;
        }
        case DB_OP_STORE_INDEX_B:
        case DB_OP_STORE_INDEX_W:
        case DB_OP_STORE_INDEX_L: {
            const unsigned width = row->op == DB_OP_STORE_INDEX_B ? 1U :
                row->op == DB_OP_STORE_INDEX_W ? 2U : 4U;
            const uint32_t address = machine->state.gpr[n] + machine->state.gpr[0];
            const uint32_t value = machine->state.gpr[source];
            (void)store_access(machine, address, width, value, &result);
            break;
        }
        case DB_OP_LOAD_W_POSTINC: {
            const uint32_t address = machine->state.gpr[source];
            uint32_t value = 0U;
            if (load_access(machine, address, 2U, &value, &result) == 0) break;
            value = (value ^ UINT32_C(0x8000)) - UINT32_C(0x8000);
            if (source != n) machine->state.gpr[source] += 2U;
            machine->state.gpr[n] = value;
            break;
        }
        case DB_OP_STORE_B_PREDEC:
        case DB_OP_STORE_W_PREDEC: {
            const unsigned width = row->op == DB_OP_STORE_B_PREDEC ? 1U : 2U;
            const uint32_t address = machine->state.gpr[n] - width;
            const uint32_t value = machine->state.gpr[source];
            if (store_access(machine, address, width, value, &result) == 0) break;
            machine->state.gpr[n] = address;
            break;
        }
        case DB_OP_STS_L_PR: {
            const uint32_t address = machine->state.gpr[n] - 4U;
            if (store_access(machine, address, 4U, machine->pr, &result) == 0) break;
            machine->state.gpr[n] = address;
            break;
        }
        case DB_OP_LDS_L_PR: {
            const uint32_t address = machine->state.gpr[n];
            uint32_t value = 0U;
            if (load_access(machine, address, 4U, &value, &result) == 0) break;
            machine->pr = value;
            machine->state.gpr[n] += 4U;
            break;
        }
        case DB_OP_STORE_B_DISP:
        case DB_OP_STORE_W_DISP: {
            /* MOV.B R0,@(disp,Rn) and MOV.W R0,@(disp,Rn): the register is in bits 7-4, the word form doubles disp. */
            const int is_byte = row->op == DB_OP_STORE_B_DISP;
            const uint32_t address = machine->state.gpr[source] + (uint32_t)(opcode & 15U) * (is_byte ? 1U : 2U);
            (void)store_access(machine, address, is_byte ? 1U : 2U, machine->state.gpr[0], &result);
            break;
        }
        case DB_OP_NOP:
            break;
        case DB_OP_OR:
            machine->state.gpr[n] |= machine->state.gpr[source];
            break;
        case DB_OP_DIV0U:
            machine->sr &= ~(DB_SR_M | DB_SR_Q);
            machine->state.t = 0U;
            break;
        case DB_OP_DIV1: {
            /* One division step: Rn shifts left taking T in, Rm is subtracted when old Q equals M and added
             * otherwise, and the new Q is the shifted-out bit changed by the carry and by M. */
            const unsigned old_q = (machine->sr & DB_SR_Q) != 0U, m = (machine->sr & DB_SR_M) != 0U;
            const uint32_t shifted = machine->state.gpr[n] << 1U | machine->state.t;
            const int subtract = old_q == m;
            /* The manual shifts Rn in place first, so with m equal to n the operand is the shifted value. */
            const uint32_t operand = source == n ? shifted : machine->state.gpr[source];
            const uint32_t value = subtract ? shifted - operand : shifted + operand;
            const unsigned carry = subtract ? value > shifted : value < shifted;
            const unsigned q = (machine->state.gpr[n] >> 31U) ^ carry ^ m;
            machine->state.gpr[n] = value;
            machine->sr = (machine->sr & ~DB_SR_Q) | (q != 0U ? DB_SR_Q : 0U);
            machine->state.t = q == m;
            break;
        }
        case DB_OP_SHLR:
            machine->state.t = machine->state.gpr[n] & 1U;
            machine->state.gpr[n] >>= 1U;
            break;
        case DB_OP_SHLL16:
            machine->state.gpr[n] <<= 16U;
            break;
        case DB_OP_ROTCL: {
            const uint32_t carry = machine->state.gpr[n] >> 31U;
            machine->state.gpr[n] = machine->state.gpr[n] << 1U | machine->state.t;
            machine->state.t = carry;
            break;
        }
        case DB_OP_STS_PR:
            machine->state.gpr[n] = machine->pr;
            break;
        case DB_OP_LDS_PR:
            machine->pr = machine->state.gpr[n];
            break;
        case DB_OP_SYSTEM: {
            const int status = execute_system(machine, opcode, pc, &next_pc, &result);
            if (status == 0) result.stop = DB_STOP_UNSUPPORTED_OPCODE;
            break;
        }
        case DB_OP_FPU:
            if (execute_fpu(machine, opcode, &result) == 0) result.stop = DB_STOP_UNSUPPORTED_OPCODE;
            break;
        }
        if (result.stop != DB_STOP_BUDGET) break;

        machine->state.pc = had_pending != 0U ? pending_target : next_pc;
        if (had_pending != 0U) {
            machine->state.pending_branch = 0U;
            machine->state.branch_target = 0U;
        }
        ++machine->state.retired;
        if (machine->gd.drive.deadline != 0U && machine->gd.drive.deadline <= machine->state.retired)
            db_gd_drive_tick(machine);
        ++result.retired;
    }
    result.pc = machine->state.pc;
    result.cumulative_retired = machine->state.retired;
    *out = result;
    return DB_OK;
}
