/* Direct-load image for the program profile. BSS is zeroed by db_load. */
OUTPUT_FORMAT("elf32-shl")
OUTPUT_ARCH(sh)
ENTRY(_db_start)
SECTIONS
{
  . = 0x8c010000;
  __image_start = .;
  .text : { KEEP(*(.text.entry)) *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) }
  .data : { *(.data .data.*) *(.sdata .sdata.*) }
  . = ALIGN(4);
  .image_pad : { SHORT(0); SHORT(0); }
  __image_end = .;
  . = ALIGN(4);
  __bss_start = .;
  .bss (NOLOAD) : { *(.bss .bss.*) *(.sbss .sbss.*) *(COMMON) }
  __bss_end = .;
  __stack_top = 0x8cfefffc;
  __stack_size = 0x00010000;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
  ASSERT(_db_start == __image_start, "entry must begin the flat image")
  ASSERT(__image_end - __image_start <= 65536, "image exceeds program profile cap")
  ASSERT(__bss_end <= __stack_top - __stack_size, "BSS overlaps reserved stack")
}
