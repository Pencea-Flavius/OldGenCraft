
ENTRY(start)
SECTIONS {
    . = 0x81200000;
    .all : { *(.text.start) *(.text*) *(.rodata*) *(.data*) *(.sdata*) *(.sbss*) *(.bss*) *(COMMON) . = ALIGN(32); BYTE(0) . = ALIGN(32); }
    /DISCARD/ : { *(.comment) *(.gnu*) *(.eh_frame*) *(.note*) }
}
