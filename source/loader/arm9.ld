ENTRY(_start)
SECTIONS {
  . = 0x02000000;
  .text : { *(.text*) }
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) }
}
