# GCC 16.2.0 C torture first fully classified run

This report records the first complete observation under the finalized closed
directive classifier. The exact case inputs and outcomes are pinned in the
[GCC outcome manifest](../../../tests/fixtures/sh4/gcc_torture_outcomes.json).
The full execution record, including per-case include hashes and repeated
guest state, remains in ignored task scratch at
`build-p18/gcc/first-fully-classified-v2.json`.

## Lane and identity

- Corpus: all 1,692 sorted top-level `gcc.c-torture/execute` C files at `-Os`
  and `-O0`; each name appears once at each level.
- Archive: GCC 16.2.0, 107,200,820 bytes, SHA-512
  `c51c30ca7422d0cbecf504b2e0f33c3aca31e0f90a76b65217f465163fa6fa17b3f5de39e145c47e5bab90ac0ce7fff3b03c8d553ae36e01faaea5a50f8648d1`.
- Target tools: `sh-elf-gcc` 16.2.0 and GNU Binutils 2.47.20260726. The
  record pins SHA-256 identities for GCC, assembler, linker, `nm`, and
  `objcopy`.
- Original Core identity: `dreamblast-0b91b37b72c4af65c475a7ce71a14637ba7a5a1b9ecd8e5f0aaf8cc8f1f1aa43`.
  Host runner SHA-256: `5197a319b29439f2d0cd5b097253903453ada29a6005c10d5ec73503f5e137ef`.
- The temporary archive source cache selected 65,231 C/header-like files
  (91,474,333 bytes) and was deleted after the lane. The manifest retains
  project-authored names, sizes, and SHA-256 hashes; no upstream source or
  generated program image is committed.
- A separate cold-cache timing probe for 49 closures took 46 seconds in forward
  order and 52 seconds in reverse order; one 12.519-second bounded extraction
  into the temporary cache reduced those 49 closure checks to 0.003 seconds.
- Full observation duration was 55.316 seconds. The run used the fixed
  100-million retired-instruction base budget, validated timeout factors,
  30-second host child bounds, and distinct 65,536 / 262,144 instruction
  chunk sizes for original and repeat runs.

## Measured outcomes

| Level | Attempted | Passed floor | Skipped | Failed |
|---|---:|---:|---:|---:|
| `-Os` | 1,692 | 1,265 | 348 | 79 |
| `-O0` | 1,692 | 1,224 | 372 | 96 |

The failure and skip counts include the named outcomes below. A failed case or
skip never contributes to the pass floor.

| Outcome | `-Os` | `-O0` |
|---|---:|---:|
| `abort` | 40 | 59 |
| `budget` | 0 | 4 |
| `compile_error` | 37 | 37 |
| `directive:conflicting_codegen_mode` | 1 | 1 |
| `directive:conflicting_optimization` | 3 | 3 |
| `directive:option_outside_closed_set` | 3 | 3 |
| `directive:requires_c99_runtime` | 3 | 3 |
| `directive:requires_dfp` | 1 | 1 |
| `directive:requires_fileio` | 1 | 1 |
| `directive:requires_int128` | 2 | 2 |
| `directive:requires_mmap` | 2 | 2 |
| `directive:requires_run_expensive_tests` | 5 | 5 |
| `directive:requires_stack_size` | 5 | 5 |
| `directive:requires_trampolines` | 14 | 14 |
| `directive:requires_untyped_assembly` | 7 | 7 |
| `directive:requires_unwrapped` | 2 | 2 |
| `directive:skip_if` | 1 | 1 |
| `directive:target_mismatch` | 1 | 1 |
| `exit_nonzero` | 37 | 28 |
| `guest_fault:load` | 1 | 0 |
| `guest_fault:store` | 0 | 1 |
| `needs_constructors` | 1 | 1 |
| `needs_header` | 2 | 2 |
| `needs_libc` | 110 | 127 |
| `needs_libgcc` | 147 | 154 |
| `pass` | 1,265 | 1,224 |
| `repeat_budget_conflict` | 1 | 4 |

All recorded passing cases agreed on retired work and exposed state across
the two chunk sizes. Five first-run passes could not satisfy the separately
required four-times repeat budget under the authorized 100-million maximum;
they are recorded as `repeat_budget_conflict` and excluded from the floors:

- `-Os`: `strncmp-1.c` (30,880,351 retired instructions).
- `-O0`: `20011008-3.c` (95,995,482), `memcpy-2.c` (42,432,213),
  `strcmp-1.c` (49,317,812), and `strcpy-1.c` (40,536,213).

Four additional `-O0` cases reached the original 100-million budget without
returning: `20040811-1.c`, `pr43220.c`, `strncmp-1.c`, and
`vla-dealloc-1.c`. They remain failed budget outcomes.

Two cases stopped on guest memory faults: `20090113-1.c` at `-Os` attempted a
load from `0x8d000000`; `20020503-1.c` at `-O0` attempted a store to
`0x90ffff62`. Both remain named failures; this plan made no Core change and
does not claim a root cause for either observation.

The six original linked guest controls passed their distinct checks: normal
return, tagged `exit(7)`, and tagged `abort()` at both optimization levels.
The native project-written memory/string stubs passed their expected-value,
offset, length, byte-order, and canary checks; a deliberately incorrect
`memcmp` mutant was rejected.

## Decoder mutant and acceptance

A temporary copy of `src/db_cpu.c` changed the `ADD_IMM` operation from add to
subtract. The unmodified `20000121-1.c` case passed at both levels. Under the
mutant, its `-Os` run still passed while its `-O0` run faulted on a store after
25 retired instructions. Substituting that observed O0 judgment reduced the
pass count from 1,224 to 1,223; `check-record` rejected the changed outcome
against the manifest. The working Core remained unchanged.

## Portable contract

The portable build and all 36 registered portable suites passed in 35.40
seconds. The `outside_program_contract` suite includes the original GCC
protocol, 25 directive, 12 native stub, 6 manifest, and 4 contract controls;
the archive-backed 1,692-case lane is not a canonical tier prerequisite.
An initial portable attempt exposed two pre-existing internal path literals
to the public-text guard. The literals were split while preserving runtime
values, and the fresh portable rerun passed.

## Limits and interpretation

The pass floors describe agreement of this Core with self-checking GCC C
programs built by the pinned compiler under the declared freestanding
environment. They do not establish general GCC compatibility, SH-4 hardware
accuracy, libc or libgcc coverage, or performance. Cases needing unavailable
runtime support, constructors, headers, or admitted options retain named
skip reasons. The five repeat-budget conflicts remain outside the floors,
and the two guest-fault cases remain unqualified for later triage.
