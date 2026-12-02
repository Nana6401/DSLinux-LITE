ENTRY(_start)
SECTIONS {
    . = 64;
    .text : { *(.text.start) *(.text*) *(.rodata*) . = ALIGN(4); }
    .data : { *(.data*) *(.sdata*) *(.got*) }
    .bss : { *(.bss*) *(COMMON) }
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) }
}
ASSERT(_start == 64, "init entry must follow the bFLT header")
ASSERT(SIZEOF(.data) == 0, "init must have no writable data or GOT")
ASSERT(SIZEOF(.bss) == 0, "init must have no static writable data")

