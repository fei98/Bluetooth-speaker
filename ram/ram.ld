ENTRY(ram_entry)
MEMORY {
  dram (rw) : ORIGIN = 0x3ffcc000, LENGTH = 0x7000
  iram (rx) : ORIGIN = 0x40084000, LENGTH = 0x10000
}
SECTIONS {
  .data : ALIGN(4) { *(.rodata*) *(.srodata*) *(.data*) *(.sdata*) . = ALIGN(4); } > dram
  .bss (NOLOAD) : ALIGN(4) { *(.bss*) *(.sbss*) *(COMMON) . = ALIGN(4); } > dram
  .text : ALIGN(4) { *(.entry.literal) *(.entry) *(.literal*) *(.text*) . = ALIGN(4); } > iram
  /DISCARD/ : { *(.comment*) *(.note*) *(.eh_frame*) *(.xtensa.info*) *(.xt.*) }
}
