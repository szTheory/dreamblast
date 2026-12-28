/* Project-authored entry and exit bridge for local GCC torture guests. */
    .section .text.entry,"ax"
    .align 2
    .global _db_start
    .type _db_start,@function
_db_start:
    mov.l .Lmain_address,r0
    jsr @r0
    nop
    mov #69,r1
    mov.l .Lexit_address,r2
    jmp @r2
    nop

    .global _exit
    .type _exit,@function
_exit:
    mov r4,r0
    mov #69,r1
    mov.l .Lexit_address,r2
    jmp @r2
    nop

    .global _abort
    .type _abort,@function
_abort:
    mov #0,r0
    mov #70,r1
    mov.l .Lexit_address,r2
    jmp @r2
    nop

    .align 2
.Lmain_address:
    .long _main
.Lexit_address:
    .long 0xfffffff0
    .size _db_start,.-_db_start
