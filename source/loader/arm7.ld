ENTRY(_start)
SECTIONS {
  . = 0x03800000;
  .text : { *(.text*) *(.rodata*) }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) }
}
