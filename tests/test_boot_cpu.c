/* Same-source private boundary probe for the boot profile: the SH-4 system instructions and the
 * general exception entry. It includes the Core source so it can read the hidden SR/SSR/SPC/SGR/VBR/
 * EXPEVT/TRA registers, the inactive bank and the probe counters directly; it is an implementation-
 * aware regression and atomicity check of this Core, not an independent oracle.
 *
 * It proves: LDC Rm,SR/VBR and STC SR/VBR/SSR/SPC/SGR; the LDC.L/STC.L stack forms; TRAPA saves
 * SPC = PC + 2, SSR from the pre-exception SR and SGR from R15, sets MD/RB/BL with the R0-R7 bank
 * exchange, writes EXPEVT 0x160 and vectors at VBR + 0x100; a T=1 TRAPA leaves T set in the handler;
 * RTE restores SR, the bank and the PC; a refused LDC (source MD clear) and a refused RTE (SSR MD
 * clear) retire nothing and leave the machine, RAM and counters byte-identical; the boot profile
 * names an exception accepted while SR.BL is set (TRAPA 0x160, FPU-disable 0x800 or 0x820) with the
 * faulting PC and opcode, retires nothing and mutates nothing; a BL=1 interrupt stays pending; and
 * the scene and diagnostic profiles keep their earlier behavior. It also proves the G1 security
 * state machine: an armed SB_SECUR_EADR, the exact byte-wise sum with the sticky 0x1104 fold, state
 * 0 to 3 on the exact trailer and 2 on a corrupt trailer, the blocked ATA window before unlock, and
 * a fetch-only run that never feeds the accumulator. */
#include "../src/dreamblast.c"
#include <stdio.h>
#include <string.h>
#include "../src/db_cpu.c"
#include "../src/db_fpu.c"
#include "../src/db_holly.c"
#include "../src/db_gd_sys.c"
#include "../src/db_gd_g1.c"
#include "../src/db_boot.c"
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

#define BOOT_ENTRY DB_BOOT_RESET_PC
#define BOOT_STACK DB_PROGRAM_STACK

static uint8_t bios[DB_BIOS_BYTES];
static uint8_t flash[DB_FLASH_BYTES];

static void put_words(uint8_t *image, uint32_t word_offset, const uint16_t *words, size_t count) {
    for (size_t i = 0U; i < count; ++i) {
        const size_t at = (size_t)(word_offset + (uint32_t)i) * 2U;
        image[at] = (uint8_t)(words[i] & UINT16_C(0x00ff));
        image[at + 1U] = (uint8_t)(words[i] >> 8U);
    }
}

/* A boot machine whose ROM holds the entry program at word 0, optional literals at a declared word
 * offset and the RTE/NOP handler at ROM offset 0x100. */
static int prepare_boot(db_machine **out, const uint16_t *program, size_t program_words,
                        const uint16_t *literals, uint32_t literal_word_offset, size_t literal_words) {
    static const uint16_t handler[2] = {UINT16_C(0x002b), UINT16_C(0x0009)};
    memset(bios, 0, sizeof bios);
    memset(flash, 0, sizeof flash);
    put_words(bios, 0U, program, program_words);
    if (literals != NULL) put_words(bios, literal_word_offset, literals, literal_words);
    put_words(bios, 0x100U / 2U, handler, 2U);
    *out = NULL;
    if (db_create(DB_BOOT_PROFILE_ID, out) != DB_OK) return 0;
    if (db_set_firmware(*out, bios, flash) != DB_OK) {
        db_destroy(*out);
        *out = NULL;
        return 0;
    }
    return 1;
}

static int test_system_registers_and_exception(void) {
    /* MOV.L @(7,PC) reads word 16 and word 18: SR 0x400000F0 (MD set, RB and BL clear, so the
     * exception entry's RB change performs the bank exchange) and the ROM P2 window 0xA0000000
     * used as VBR. */
    static const uint16_t program[] = {
        UINT16_C(0xD107), /* MOV.L @(7,PC),R1 */
        UINT16_C(0x410E), /* LDC R1,SR */
        UINT16_C(0xD207), /* MOV.L @(7,PC),R2 */
        UINT16_C(0x422E), /* LDC R2,VBR */
        UINT16_C(0x0302), /* STC SR,R3 */
        UINT16_C(0x0422), /* STC VBR,R4 */
        UINT16_C(0x0532), /* STC SSR,R5 */
        UINT16_C(0x0642), /* STC SPC,R6 */
        UINT16_C(0x073A), /* STC SGR,R7 */
        UINT16_C(0x0018), /* SETT */
        UINT16_C(0xC315), /* TRAPA #0x15 */
        UINT16_C(0x0009), /* NOP: the RTE return point */
        UINT16_C(0xFFFF)  /* terminal */
    };
    static const uint16_t literals[] = {UINT16_C(0x00F0), UINT16_C(0x4000), UINT16_C(0x0000), UINT16_C(0xA000)};
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_boot(&machine, program, sizeof program / sizeof program[0], literals, 16U, 4U));

    CHECK(db_run(machine, 4U, &result) == DB_OK && result.retired == 4U);
    CHECK(machine->sr == UINT32_C(0x400000F0) && machine->state.t == 0U && machine->vbr == BOOT_ENTRY);
    CHECK(db_run(machine, 1U, &result) == DB_OK && machine->state.gpr[3] == UINT32_C(0x400000F0));
    CHECK(db_run(machine, 1U, &result) == DB_OK && machine->state.gpr[4] == BOOT_ENTRY);
    CHECK(db_run(machine, 1U, &result) == DB_OK && machine->state.gpr[5] == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && machine->state.gpr[6] == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && machine->state.gpr[7] == 0U);
    puts("CONTROL ldc-stc-registers verified");

    CHECK(db_run(machine, 1U, &result) == DB_OK && machine->state.t == 1U); /* SETT */
    CHECK(db_run(machine, 1U, &result) == DB_OK); /* TRAPA */
    CHECK(machine->expevt == UINT32_C(0x160) && machine->tra == UINT32_C(0x54));
    CHECK(machine->spc == BOOT_ENTRY + 22U);
    CHECK(machine->ssr == UINT32_C(0x400000F1));
    CHECK(machine->sgr == BOOT_STACK);
    CHECK((machine->sr & (DB_SR_MD | DB_SR_RB | DB_SR_BL)) == (DB_SR_MD | DB_SR_RB | DB_SR_BL));
    CHECK(machine->state.pc == BOOT_ENTRY + UINT32_C(0x100));
    /* The handler runs in the RB=1 bank: it sees the inactive bank's R1 (0x400000F0) and zero R2,
     * while the pre-exception R2 and R4 survive in the now-inactive bank. */
    CHECK(machine->state.gpr[1] == UINT32_C(0x400000F0) && machine->state.gpr[2] == 0U);
    CHECK(machine->bank[2] == UINT32_C(0xA0000000) && machine->bank[4] == UINT32_C(0xA0000000));
    puts("CONTROL trapa-exception-entry verified");
    CHECK(machine->state.t == 1U);
    puts("CONTROL trapa-preserves-t verified");

    CHECK(db_run(machine, 1U, &result) == DB_OK); /* RTE */
    CHECK(machine->sr == UINT32_C(0x400000F0) && machine->state.t == 1U);
    CHECK(machine->state.gpr[2] == UINT32_C(0xA0000000) && machine->state.gpr[4] == UINT32_C(0xA0000000) &&
          machine->bank[1] == UINT32_C(0x400000F0) && machine->bank[2] == 0U);
    CHECK(machine->state.pending_branch == 1U && machine->state.branch_target == BOOT_ENTRY + 22U);
    puts("CONTROL rte-restores verified");

    CHECK(db_run(machine, 2U, &result) == DB_OK); /* the RTE delay slot and the return-point NOP */
    CHECK(machine->state.pc == BOOT_ENTRY + 24U);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U && result.pc == BOOT_ENTRY + 24U);
    db_destroy(machine);
    return 0;
}

/* The retail BIOS saves its bank register before touching the sysvars: STC Rm_BANK,Rn encodes the bank
 * in bits 6-4 with bit 7 set, so 0x00C2 is STC R4_BANK,R0 and not a memory store through R12. */
static int test_bank_read(void) {
    static const uint16_t program[] = {UINT16_C(0x00C2), UINT16_C(0xFFFF)};
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_boot(&machine, program, sizeof program / sizeof program[0], NULL, 0U, 0U));
    machine->bank[4] = UINT32_C(0x12345678);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(machine->state.gpr[0] == UINT32_C(0x12345678));
    db_destroy(machine);
    return 0;
}

static int test_stack_forms(void) {
    /* MOV.L @(8,PC) reads word 18 (0x600000F0) and word 20 (0xA0000000). The stack forms store and
     * reload SR, VBR, SGR into SSR and SPC through the boot stack at 0x8CFFFFFC. */
    static const uint16_t program[] = {
        UINT16_C(0xD108), /* MOV.L @(8,PC),R1 */
        UINT16_C(0x410E), /* LDC R1,SR */
        UINT16_C(0xD208), /* MOV.L @(8,PC),R2 */
        UINT16_C(0x422E), /* LDC R2,VBR */
        UINT16_C(0x4F03), /* STC.L SR,@-R15 */
        UINT16_C(0x4F07), /* LDC.L @R15+,SR */
        UINT16_C(0x4F23), /* STC.L VBR,@-R15 */
        UINT16_C(0x4F27), /* LDC.L @R15+,VBR */
        UINT16_C(0x4F32), /* STC.L SGR,@-R15 */
        UINT16_C(0x4F37), /* LDC.L @R15+,SSR */
        UINT16_C(0x4F43), /* STC.L SPC,@-R15 */
        UINT16_C(0x4F47), /* LDC.L @R15+,SPC */
        UINT16_C(0x0302), /* STC SR,R3 */
        UINT16_C(0x0422), /* STC VBR,R4 */
        UINT16_C(0x0532), /* STC SSR,R5 */
        UINT16_C(0x0642), /* STC SPC,R6 */
        UINT16_C(0xFFFF)  /* terminal */
    };
    static const uint16_t literals[] = {UINT16_C(0x00F0), UINT16_C(0x6000), UINT16_C(0x0000), UINT16_C(0xA000)};
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_boot(&machine, program, sizeof program / sizeof program[0], literals, 18U, 4U));
    CHECK(db_run(machine, 40U, &result) == DB_OK && result.stop == DB_STOP_UNSUPPORTED_OPCODE &&
          result.retired == 16U);
    CHECK(machine->state.gpr[15] == BOOT_STACK);
    CHECK(machine->state.gpr[3] == UINT32_C(0x600000F0));
    CHECK(machine->state.gpr[4] == BOOT_ENTRY);
    CHECK(machine->state.gpr[5] == 0U);
    CHECK(machine->state.gpr[6] == 0U);
    CHECK(machine->sr == UINT32_C(0x600000F0) && machine->vbr == BOOT_ENTRY);
    puts("CONTROL ldc-stc-stack-forms verified");
    db_destroy(machine);
    return 0;
}

static int test_atomicity(void) {
    static uint8_t saved_machine[sizeof(db_machine)];
    static uint8_t saved_ram[DB_SCENE_RAM_SIZE];
    db_run_result result;

    /* LDC R1,SR with a source whose MD bit is clear is refused and retires nothing. */
    static const uint16_t ldc_program[] = {
        UINT16_C(0xD103), /* MOV.L @(3,PC),R1 */
        UINT16_C(0x410E), /* LDC R1,SR: refused */
        UINT16_C(0xFFFF)
    };
    static const uint16_t ldc_literals[] = {UINT16_C(0x00F0), UINT16_C(0x2000)}; /* 0x200000F0: MD clear */
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine, ldc_program, sizeof ldc_program / sizeof ldc_program[0], ldc_literals, 8U, 2U));
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U); /* the literal load */
    memcpy(saved_machine, machine, sizeof(*machine));
    memcpy(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE);
    for (unsigned repeat = 0U; repeat < 2U; ++repeat) {
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        CHECK(memcmp(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE) == 0);
    }
    puts("CONTROL refused-ldc-atomic verified");
    db_destroy(machine);

    /* RTE with SSR.MD clear is refused and retires nothing. */
    static const uint16_t rte_program[] = {UINT16_C(0x002B), UINT16_C(0xFFFF)};
    CHECK(prepare_boot(&machine, rte_program, sizeof rte_program / sizeof rte_program[0], NULL, 0U, 0U));
    memcpy(saved_machine, machine, sizeof(*machine));
    memcpy(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE);
    for (unsigned repeat = 0U; repeat < 2U; ++repeat) {
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        CHECK(memcmp(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE) == 0);
    }
    puts("CONTROL refused-rte-atomic verified");
    db_destroy(machine);
    return 0;
}

static int test_old_profiles(void) {
    /* The scene profile's TRAPA/RTE path is unchanged: the established word program still yields the
     * same SPC, EXPEVT, SSR, SGR and bank exchange. */
    static const uint16_t scene_words[131] = {
        [0] = UINT16_C(0xD803), [1] = UINT16_C(0x482E), [2] = UINT16_C(0xE011), [3] = UINT16_C(0xC315),
        [4] = UINT16_C(0xE122), [5] = UINT16_C(0xAFFE), [6] = UINT16_C(0x0009),
        [8] = UINT16_C(0x0000), [9] = UINT16_C(0x8C01),
        [128] = UINT16_C(0xE233), [129] = UINT16_C(0x002B), [130] = UINT16_C(0xE344)
    };
    uint8_t bytes[sizeof scene_words];
    for (size_t i = 0U; i < sizeof scene_words / sizeof scene_words[0]; ++i) {
        bytes[i * 2U] = (uint8_t)(scene_words[i] & UINT16_C(0x00ff));
        bytes[i * 2U + 1U] = (uint8_t)(scene_words[i] >> 8U);
    }
    db_machine *scene = NULL;
    db_run_result result;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &scene) == DB_OK);
    CHECK(db_load(scene, bytes, sizeof bytes, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(scene, 40U, &result) == DB_OK && result.retired == 40U);
    CHECK(scene->spc == UINT32_C(0x8C010008) && scene->tra == UINT32_C(0x54) &&
          scene->expevt == UINT32_C(0x160) && scene->vbr == DB_SCENE_ENTRY &&
          scene->ssr == UINT32_C(0x400000F0) && scene->sgr == DB_SCENE_STACK &&
          scene->bank[2] == UINT32_C(0x33) && scene->state.gpr[3] == UINT32_C(0x44));
    db_destroy(scene);

    /* The diagnostic profile has no system rows and still refuses the system words. */
    static const uint16_t system_words[] = {UINT16_C(0x412E), UINT16_C(0xC315)};
    db_machine *diagnostic = NULL;
    CHECK(db_create(DB_PROFILE_ID, &diagnostic) == DB_OK);
    for (size_t i = 0U; i < sizeof system_words / sizeof system_words[0]; ++i) {
        const uint8_t word[2] = {(uint8_t)(system_words[i] & UINT16_C(0x00ff)), (uint8_t)(system_words[i] >> 8U)};
        CHECK(db_load(diagnostic, word, sizeof word, DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
        CHECK(db_run(diagnostic, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
    }
    db_destroy(diagnostic);
    puts("CONTROL old-profiles-unchanged verified");
    return 0;
}

static int test_bl1_trapa(void) {
    /* The boot reset SR is 0x700000F0: MD, RB and BL are set. A TRAPA is therefore accepted while
     * the block bit is set and the boot profile names the stop instead of vectoring or resetting. */
    static const uint16_t program[] = {UINT16_C(0xC315), UINT16_C(0xFFFF)};
    static uint8_t saved_machine[sizeof(db_machine)];
    static uint8_t saved_ram[DB_SCENE_RAM_SIZE];
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_boot(&machine, program, 2U, NULL, 0U, 0U));
    CHECK((machine->sr & DB_SR_BL) != 0U);
    memcpy(saved_machine, machine, sizeof(*machine));
    memcpy(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE);
    for (unsigned repeat = 0U; repeat < 2U; ++repeat) {
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BL1_EXCEPTION && result.retired == 0U);
        CHECK(result.fault_address == UINT32_C(0x160) && result.pc == BOOT_ENTRY &&
              result.opcode == UINT16_C(0xC315));
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        CHECK(memcmp(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE) == 0);
    }
    puts("CONTROL bl1-trapa-named-stop verified");
    db_destroy(machine);
    return 0;
}

static int test_bl1_fpu_disable(void) {
    /* LDC sets SR to 0x700080F0: MD, RB, BL and FD set. The F-word takes the FPU-disable exception,
     * but with BL set the boot profile names the stop instead of entering the handler. */
    static const uint16_t program[] = {
        UINT16_C(0xD103), /* MOV.L @(3,PC),R1 */
        UINT16_C(0x410E), /* LDC R1,SR */
        UINT16_C(0xF000), /* an FPU word: FPU-disable while BL is set */
        UINT16_C(0xFFFF)
    };
    static const uint16_t literals[] = {UINT16_C(0x80F0), UINT16_C(0x7000)};
    static uint8_t saved_machine[sizeof(db_machine)];
    static uint8_t saved_ram[DB_SCENE_RAM_SIZE];
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_boot(&machine, program, 4U, literals, 8U, 2U));
    CHECK(db_run(machine, 2U, &result) == DB_OK && result.retired == 2U);
    CHECK(machine->sr == UINT32_C(0x700080F0));
    memcpy(saved_machine, machine, sizeof(*machine));
    memcpy(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE);
    for (unsigned repeat = 0U; repeat < 2U; ++repeat) {
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BL1_EXCEPTION && result.retired == 0U);
        CHECK(result.fault_address == UINT32_C(0x800) && result.pc == BOOT_ENTRY + 4U &&
              result.opcode == UINT16_C(0xF000));
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        CHECK(memcmp(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE) == 0);
    }
    db_destroy(machine);

    /* The same word in the delay slot of a taken branch reports event code 0x820 and the slot PC. */
    static const uint16_t slot_program[] = {
        UINT16_C(0xD103), /* MOV.L @(3,PC),R1 */
        UINT16_C(0x410E), /* LDC R1,SR */
        UINT16_C(0xA000), /* BRA to word 4 */
        UINT16_C(0xF000), /* the FPU word in the delay slot */
        UINT16_C(0xFFFF)
    };
    CHECK(prepare_boot(&machine, slot_program, 5U, literals, 8U, 2U));
    CHECK(db_run(machine, 3U, &result) == DB_OK && result.retired == 3U);
    CHECK(machine->state.pending_branch == 1U && machine->state.pc == BOOT_ENTRY + 6U);
    memcpy(saved_machine, machine, sizeof(*machine));
    memcpy(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE);
    for (unsigned repeat = 0U; repeat < 2U; ++repeat) {
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BL1_EXCEPTION && result.retired == 0U);
        CHECK(result.fault_address == UINT32_C(0x820) && result.pc == BOOT_ENTRY + 6U &&
              result.opcode == UINT16_C(0xF000));
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        CHECK(memcmp(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE) == 0);
    }
    puts("CONTROL bl1-fpu-disable-named-stop verified");
    db_destroy(machine);
    return 0;
}

static int test_bl1_interrupt(void) {
    /* A pending Holly VBlank-in request unmasked at IML2 is held while BL is set and is not the
     * named stop; clearing BL lets the existing interrupt path enter VBR + 0x600. The first LDC
     * keeps BL set and clears IMASK, so only BL holds the request; the second clears BL. */
    static const uint16_t program[] = {
        UINT16_C(0xD103), /* MOV.L @(3,PC),R1 */
        UINT16_C(0x410E), /* LDC R1,SR: MD and BL set, IMASK 0 */
        UINT16_C(0xD203), /* MOV.L @(3,PC),R2 */
        UINT16_C(0x420E), /* LDC R2,SR: MD set, BL clear, IMASK 0 */
        UINT16_C(0x0009), UINT16_C(0x0009),
        UINT16_C(0xFFFF)
    };
    static const uint16_t literals[] = {UINT16_C(0x0000), UINT16_C(0x5000),
                                        UINT16_C(0x0000), UINT16_C(0x4000)};
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_boot(&machine, program, 7U, literals, 8U, 4U));
    machine->holly.ist = UINT32_C(8); /* VBlank-in */
    machine->holly.iml[0] = UINT32_C(8); /* IML2 unmasks it */
    machine->holly.wake = 0U;
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U && result.stop == DB_STOP_BUDGET);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U && result.stop == DB_STOP_BUDGET);
    CHECK((machine->sr & DB_SR_BL) != 0U && ((machine->sr >> 4U) & 15U) == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U && result.stop == DB_STOP_BUDGET);
    CHECK((machine->sr & DB_SR_BL) != 0U && machine->intevt == 0U && machine->counters.interrupts[2] == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U && result.stop == DB_STOP_BUDGET);
    CHECK((machine->sr & DB_SR_BL) == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(machine->intevt == UINT32_C(0x3a0) && machine->counters.interrupts[2] == 1U);
    CHECK(machine->state.pc == machine->vbr + UINT32_C(0x600));
    CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
    puts("CONTROL bl1-interrupt-distinction verified");
    db_destroy(machine);
    return 0;
}

static int test_bl1_old_profile(void) {
    /* A scene-profile TRAPA with BL set keeps the generic unsupported stop, not the named one. */
    static const uint16_t words[] = {UINT16_C(0xC315), UINT16_C(0xFFFF)};
    uint8_t bytes[sizeof words];
    for (size_t i = 0U; i < sizeof words / sizeof words[0]; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0x00ff));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    db_machine *scene = NULL;
    db_run_result result;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &scene) == DB_OK);
    CHECK(db_load(scene, bytes, sizeof bytes, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    scene->sr |= DB_SR_BL;
    CHECK(db_run(scene, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U &&
          result.fault_address == 0U && result.pc == DB_SCENE_ENTRY);
    puts("CONTROL bl1-old-profile-unchanged verified");
    db_destroy(scene);
    return 0;
}

/* The G1 security path: the exact byte-wise checksum with the sticky 0x1104 fold, the
 * SB_SECUR_EADR/SB_SECUR_STATE window, the blocked ATA window before unlock and the
 * guest-data-only feed. The ROM pattern and the trailer are generated here, so no owner
 * firmware is involved. */
#define SECUR_END UINT32_C(0x1fffff)
#define SECUR_COMPARE UINT32_C(0x1ffffe)

static int prepare_security(db_machine **out, uint32_t trailer) {
    memset(bios, 0, sizeof bios);
    memset(flash, 0, sizeof flash);
    for (uint32_t i = 0U; i < SECUR_COMPARE; ++i) bios[i] = (uint8_t)(i * 37U + 11U);
    bios[SECUR_COMPARE] = (uint8_t)trailer;
    bios[SECUR_COMPARE + 1U] = (uint8_t)(trailer >> 8U);
    *out = NULL;
    if (db_create(DB_BOOT_PROFILE_ID, out) != DB_OK) return 0;
    if (db_set_firmware(*out, bios, flash) != DB_OK) {
        db_destroy(*out);
        *out = NULL;
        return 0;
    }
    return 1;
}

/* The whole ROM as guest data reads: 4-byte values up to the compare point, then a 2-byte value
 * that reaches it. This is the same guest_read the load and literal arms call. */
static void feed_whole_rom(db_machine *machine) {
    for (uint32_t at = 0U; at < SECUR_COMPARE; at += 4U) {
        const unsigned width = at + 4U <= SECUR_COMPARE ? 4U : 2U;
        (void)guest_read(machine, DB_MEMORY_ROM, DB_BOOT_RESET_PC + at, width, (int)at);
    }
}

static uint32_t computed_sum(void) {
    db_machine *machine = NULL;
    if (!prepare_security(&machine, 0U)) return UINT32_MAX;
    db_gd_security_arm(machine, SECUR_END);
    feed_whole_rom(machine);
    const uint32_t sum = machine->gd.sec_accum;
    db_destroy(machine);
    return sum;
}

static int test_security_window(void) {
    db_machine *machine = NULL;
    uint32_t index = 0U;
    db_stop fault = DB_STOP_STORE_FAULT;
    CHECK(prepare_security(&machine, 0U));
    CHECK(boot_resolve(machine, UINT32_C(0xa05f74e4), 4U, &index) == DB_MEMORY_BOOT);
    CHECK(DB_BOOT_WINDOW(index) == DB_BOOT_WINDOW_SECURITY && DB_BOOT_OFFSET(index) == 0U);
    CHECK(boot_write(machine, UINT32_C(0xa05f74e4), 4U, (int)index, SECUR_END, &fault) == 1);
    CHECK(machine->gd.sec_armed == 1U && machine->gd.sec_eadr == SECUR_END &&
          machine->gd.sec_state == 0U && machine->counters.last_device_write == UINT32_C(0xa05f74e4));
    CHECK(boot_resolve(machine, UINT32_C(0xa05f74ec), 4U, &index) == DB_MEMORY_BOOT);
    CHECK(DB_BOOT_WINDOW(index) == DB_BOOT_WINDOW_SECURITY && DB_BOOT_OFFSET(index) == 1U);
    CHECK(boot_read(machine, UINT32_C(0xa05f74ec), 4U, (int)index) == 0U);
    CHECK(machine->counters.last_device_read == UINT32_C(0xa05f74ec));
    fault = DB_STOP_STORE_FAULT;
    CHECK(boot_write(machine, UINT32_C(0xa05f74ec), 4U, (int)index, 3U, &fault) == 0 &&
          fault == DB_STOP_STORE_FAULT && machine->gd.sec_state == 0U);
    CHECK(boot_resolve(machine, UINT32_C(0xa05f709c), 1U, &index) == DB_MEMORY_G1);
    db_destroy(machine);
    puts("CONTROL g1-security-window verified");
    return 0;
}

static int test_security_vector(void) {
    db_machine *machine = NULL;
    CHECK(prepare_security(&machine, 0U));
    db_gd_security_arm(machine, SECUR_END);
    db_gd_security_feed(machine, 0U, 1U, 0xffU);
    CHECK(machine->gd.sec_accum == UINT32_C(0x5555) && machine->gd.sec_fold == 0U);
    db_gd_security_feed(machine, 1U, 1U, 0xffU);
    CHECK(machine->gd.sec_accum == UINT32_C(0xaaaa));
    db_gd_security_feed(machine, 2U, 1U, 0xffU);
    CHECK(machine->gd.sec_accum == UINT32_C(0xffff));
    db_gd_security_feed(machine, 3U, 1U, 0xffU);
    CHECK(machine->gd.sec_accum == UINT32_C(0x5554) && machine->gd.sec_fold == UINT32_C(0x1104));
    db_gd_security_feed(machine, 4U, 1U, 0xffU);
    CHECK(machine->gd.sec_accum == UINT32_C(0x99a5) && machine->gd.sec_fold == UINT32_C(0x1104));
    db_destroy(machine);
    puts("CONTROL g1-security-vector verified");
    return 0;
}

static int test_security_pass(void) {
    const uint32_t sum = computed_sum();
    db_machine *machine = NULL;
    uint32_t index = 0U;
    CHECK(sum != UINT32_MAX);
    CHECK(prepare_security(&machine, sum));
    CHECK(db_gd_security_state(machine) == 0U);
    db_gd_security_arm(machine, SECUR_END);
    CHECK(machine->gd.sec_state == 0U && machine->gd.sec_bytes == 0U);
    (void)guest_read(machine, DB_MEMORY_ROM, DB_BOOT_RESET_PC, 4U, 0);
    CHECK(machine->gd.sec_state == 0U && machine->gd.sec_bytes == 4U);
    db_gd_security_arm(machine, SECUR_END); /* restart the in-order read from the first byte */
    feed_whole_rom(machine);
    CHECK(machine->gd.sec_state == 3U && machine->gd.sec_expected == sum && machine->gd.sec_accum == sum);
    CHECK(boot_resolve(machine, UINT32_C(0xa05f74ec), 4U, &index) == DB_MEMORY_BOOT);
    CHECK(boot_read(machine, UINT32_C(0xa05f74ec), 4U, (int)index) == 3U);
    CHECK(db_gd_drive_read(machine, G1_BASE + G1_STATUS) == 0x50U);
    CHECK(machine->counters.g1_reads == 1U);
    db_destroy(machine);
    puts("CONTROL g1-security-pass verified");
    return 0;
}

static int test_security_corrupt(void) {
    const uint32_t sum = computed_sum();
    db_machine *machine = NULL;
    uint32_t index = 0U;
    CHECK(sum != UINT32_MAX);
    CHECK(prepare_security(&machine, sum ^ UINT32_C(0x0001)));
    db_gd_security_arm(machine, SECUR_END);
    feed_whole_rom(machine);
    CHECK(machine->gd.sec_state == 2U && machine->gd.sec_expected != machine->gd.sec_accum);
    CHECK(boot_resolve(machine, UINT32_C(0xa05f74ec), 4U, &index) == DB_MEMORY_BOOT);
    CHECK(boot_read(machine, UINT32_C(0xa05f74ec), 4U, (int)index) == 2U);
    CHECK(db_gd_drive_read(machine, G1_BASE + G1_STATUS) == UINT32_MAX);
    CHECK(machine->counters.g1_reads == 0U && machine->counters.g1_commands == 0U);
    db_destroy(machine);
    puts("CONTROL g1-security-corrupt verified");
    return 0;
}

static int test_security_fetch_vs_data(void) {
    static const uint16_t nops[] = {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xFFFF)};
    static const uint16_t load[] = {UINT16_C(0x6212), UINT16_C(0xFFFF)}; /* MOV.L @R1,R2 */
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(prepare_boot(&machine, nops, 5U, NULL, 0U, 0U));
    db_gd_security_arm(machine, SECUR_END);
    CHECK(db_run(machine, 4U, &result) == DB_OK && result.retired == 4U);
    CHECK(machine->gd.sec_state == 0U && machine->gd.sec_bytes == 0U && machine->gd.sec_accum == 0U);
    db_destroy(machine);
    CHECK(prepare_boot(&machine, load, 2U, NULL, 0U, 0U));
    machine->state.gpr[1] = DB_BOOT_RESET_PC;
    db_gd_security_arm(machine, SECUR_END);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(machine->gd.sec_bytes == 4U && machine->gd.sec_accum != 0U);
    db_destroy(machine);
    puts("CONTROL g1-security-fetch-vs-data verified");
    return 0;
}

/* The retail BIOS arms the checksum at the G1 bus reset and then brings the drive up, so an armed or
 * in-progress window must stay open. Only a completed mismatch closes the ATA window: a corrupt BIOS
 * then reads UINT32_MAX and its task-file writes are dropped without touching a counter or the drive. */
static int test_security_ata_gate(void) {
    db_machine *machine = NULL;
    CHECK(prepare_security(&machine, 0U));
    CHECK(machine->gd.sec_state == 0U && machine->gd.sec_armed == 0U);
    CHECK(db_gd_drive_read(machine, G1_BASE + G1_STATUS) != UINT32_MAX);
    machine->gd.sec_armed = 1U;
    CHECK(db_gd_drive_read(machine, G1_BASE + G1_STATUS) != UINT32_MAX);
    machine->gd.sec_state = 2U;
    machine->gd.sec_failed = 1U; /* the latch the feed path sets on a completed mismatch */
    CHECK(db_gd_drive_read(machine, G1_BASE + G1_STATUS) == UINT32_MAX);
    db_gd_security_arm(machine, UINT32_C(0x1fffff));
    CHECK(machine->gd.sec_failed == 1U && machine->gd.sec_state == 2U); /* a mismatch cannot be re-armed open */
    const uint32_t reads = machine->counters.g1_reads, commands = machine->counters.g1_commands;
    db_gd_drive_write(machine, G1_BASE + G1_SELECT, 0U);
    CHECK(machine->counters.g1_reads == reads && machine->counters.g1_commands == commands);
    CHECK(machine->gd.drive.select == 0U && machine->gd.drive.phase == G1_IDLE);
    db_destroy(machine);
    puts("CONTROL g1-security-ata-gate verified");
    return 0;
}

/* The reverse-engineered BIOS context save at 0x8C0018C0 computes its word count as
 * (*0x8C00198C - R15) >> 2 and copies that many words with the four words below. The owner trace
 * recorded the traced call: mark 0x8CFFFFB0, entry R15 0x8CFFFF50, count 24, caller 0x8C00283E.
 * This regression builds the loop in guest RAM with those inputs and proves the traced count
 * terminates while an unset mark underflows into a count the loop cannot finish in a bounded
 * budget. It is implementation-aware evidence of this emulator, not an independent oracle. */
#define CTX_LOOP_BASE UINT32_C(0x8c0018e8)
#define CTX_MARK_ADDRESS UINT32_C(0x8c00198c)
#define CTX_DESTINATION UINT32_C(0x8c001a80)

static void put_guest_word(db_machine *machine, uint32_t address, uint16_t word) {
    const uint32_t at = address - DB_SCENE_RAM_BASE;
    machine->scene_ram[at] = (uint8_t)(word & UINT16_C(0x00ff));
    machine->scene_ram[at + 1U] = (uint8_t)(word >> 8U);
}

static void put_guest_long(db_machine *machine, uint32_t address, uint32_t value) {
    const uint32_t at = address - DB_SCENE_RAM_BASE;
    for (unsigned i = 0U; i < 4U; ++i) machine->scene_ram[at + i] = (uint8_t)(value >> (8U * i));
}

static uint32_t guest_long(const db_machine *machine, uint32_t address) {
    const uint32_t at = address - DB_SCENE_RAM_BASE;
    uint32_t value = 0U;
    for (unsigned i = 0U; i < 4U; ++i) value |= (uint32_t)machine->scene_ram[at + i] << (8U * i);
    return value;
}

static int test_context_save_count(void) {
    static const uint16_t program[] = {UINT16_C(0x0009), UINT16_C(0xFFFF)};
    static const uint16_t loop[4] = {
        UINT16_C(0x63f6), /* MOV.L @R15+,R3 */
        UINT16_C(0x4210), /* DT R2 */
        UINT16_C(0x2036), /* MOV.L R3,@-R0 */
        UINT16_C(0x8bfb), /* BF 0x8C0018E8; non-delayed, no delay slot */
    };
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine, program, 2U, NULL, 0U, 0U));
    for (unsigned i = 0U; i < 4U; ++i) put_guest_word(machine, CTX_LOOP_BASE + 2U * i, loop[i]);
    put_guest_word(machine, CTX_LOOP_BASE + 8U, UINT16_C(0xFFFF)); /* the terminal after the loop */
    const uint32_t mark = UINT32_C(0x8cffffb0), entry = UINT32_C(0x8cffff50);
    const uint32_t count = (mark - entry) >> 2;
    CHECK(count == 24U);
    for (uint32_t i = 0U; i < count; ++i)
        put_guest_long(machine, entry + 4U * i, UINT32_C(0x0100) + i);
    machine->state.pc = CTX_LOOP_BASE;
    machine->state.gpr[15] = entry;
    machine->state.gpr[0] = CTX_DESTINATION;
    machine->state.gpr[1] = count;
    machine->state.gpr[2] = count;
    db_run_result result;
    CHECK(db_run(machine, 4U * count + 8U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.pc == CTX_LOOP_BASE + 8U);
    CHECK(machine->state.gpr[2] == 0U && machine->state.gpr[15] == entry + 4U * count);
    CHECK(guest_long(machine, CTX_DESTINATION - 4U) == UINT32_C(0x0100));
    CHECK(guest_long(machine, CTX_DESTINATION - 4U * count) == UINT32_C(0x0100) + count - 1U);
    db_destroy(machine);
    puts("CONTROL context-save-count verified");

    CHECK(prepare_boot(&machine, program, 2U, NULL, 0U, 0U));
    for (unsigned i = 0U; i < 4U; ++i) put_guest_word(machine, CTX_LOOP_BASE + 2U * i, loop[i]);
    const uint32_t underflow = (0U - entry) >> 2;
    CHECK(underflow > UINT32_C(400000000));
    machine->state.pc = CTX_LOOP_BASE;
    machine->state.gpr[15] = entry;
    machine->state.gpr[0] = CTX_DESTINATION;
    machine->state.gpr[1] = underflow;
    machine->state.gpr[2] = underflow;
    CHECK(db_run(machine, 100U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET);
    CHECK(result.pc >= CTX_LOOP_BASE && result.pc <= CTX_LOOP_BASE + 6U);
    CHECK(machine->state.gpr[2] == underflow - 25U && machine->state.gpr[15] == entry + 100U);
    db_destroy(machine);
    puts("CONTROL context-save-underflow verified");
    return 0;
}

static int test_boot_reset_zero_ram(void) {
    /* The boot profile never dispatches the HLE vector sentinels, so its reset must leave guest RAM
     * zero at 0x8C0000B0-0x8C0000E3. The disc profile's six sentinels stay covered by gd_syscalls. */
    static const uint16_t program[] = {UINT16_C(0x0009), UINT16_C(0xFFFF)};
    db_machine *machine = NULL;
    CHECK(prepare_boot(&machine, program, 2U, NULL, 0U, 0U));
    for (uint32_t at = UINT32_C(0xb0); at <= UINT32_C(0xe3); ++at)
        CHECK(machine->scene_ram[at] == 0U);
    db_destroy(machine);
    puts("CONTROL boot-reset-zero-ram verified");
    return 0;
}

int main(void) {
    if (test_system_registers_and_exception() != 0) return 1;
    if (test_bank_read() != 0) return 1;
    if (test_stack_forms() != 0) return 1;
    if (test_atomicity() != 0) return 1;
    if (test_old_profiles() != 0) return 1;
    if (test_bl1_trapa() != 0) return 1;
    if (test_bl1_fpu_disable() != 0) return 1;
    if (test_bl1_interrupt() != 0) return 1;
    if (test_bl1_old_profile() != 0) return 1;
    if (test_security_window() != 0) return 1;
    if (test_security_vector() != 0) return 1;
    if (test_security_pass() != 0) return 1;
    if (test_security_corrupt() != 0) return 1;
    if (test_security_fetch_vs_data() != 0) return 1;
    if (test_security_ata_gate() != 0) return 1;
    if (test_context_save_count() != 0) return 1;
    if (test_boot_reset_zero_ram() != 0) return 1;
    puts("PASS: boot_cpu controls=21");
    return 0;
}
