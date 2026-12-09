/* Original fixed direct-load layout with the interrupt vector at the image start plus 0x600.
 * ELF is an audit artifact only. */
OUTPUT_FORMAT("elf32-shl")
OUTPUT_ARCH(sh)
ENTRY(_guest_entry)
SECTIONS
{
  . = 0x8c010000;
  __image_start = .;
  .text : { KEEP(*(.text.entry)) *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) }
  .data : { *(.data .data.*) }
  .vector_interrupt 0x8c010600 : { KEEP(*(.vector.interrupt)) }
  . = ALIGN(4);
  .image_pad : { SHORT(0); SHORT(0); }
  __image_end = .;
  . = 0x8c020000;
  __bss_start = .;
  .bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) }
  __bss_end = .;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
  ASSERT(_guest_entry == __image_start, "entry must begin the flat image")
  ASSERT(ADDR(.vector_interrupt) == __image_start + 0x600, "interrupt vector must sit at the image start plus 0x600")
  ASSERT(SIZEOF(.text) <= 0x600, "code must end below the interrupt vector")
  ASSERT(ADDR(.data) + SIZEOF(.data) <= ADDR(.vector_interrupt), "data must end below the interrupt vector")
  ASSERT(__image_end - __image_start <= 65536, "image exceeds scene cap")
  ASSERT(__bss_end <= 0x8c030000, "BSS collides with completion mailbox")
}
