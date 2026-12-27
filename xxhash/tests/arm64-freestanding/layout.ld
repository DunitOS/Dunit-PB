ENTRY(_start)
PHDRS { headers PT_PHDR PHDRS; text PT_LOAD FILEHDR PHDRS FLAGS(5); stack PT_GNU_STACK FLAGS(6); }
SECTIONS {
  . = 0x200000 + SIZEOF_HEADERS;
  .text : { *(.text._start) *(.text*) *(.rodata*) } :text
  .data : { *(.data*) }
  .bss : { *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0, "unexpected writable static data")
  /DISCARD/ : { *(.comment*) *(.note*) *(.eh_frame*) }
}
