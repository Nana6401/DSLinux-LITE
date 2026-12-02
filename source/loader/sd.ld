ENTRY(sd_prepare)
SECTIONS {
    . = 0x02002000;
    .text : { KEEP(*(.text.entry)) *(.text*) *(.rodata*) *(.data*) }
    ASSERT(. <= 0x02006000, "SD bootstrap overlaps the DLDI driver")
    .bss 0x023f0000 (NOLOAD) : { *(.bss*) *(COMMON) }
    ASSERT(. <= 0x023f1000, "SD bootstrap BSS exceeds its scratch area")
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) }
}
