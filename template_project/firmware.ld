ENTRY(_start)
PROVIDE(__stack_top = 0x40000);
SECTIONS {
  . = 0x1000;
  .text : { *(.text.start) *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) }
  .data : { *(.sdata .sdata.* .data .data.*) }
  .bss : { *(.sbss .sbss.* .bss .bss.* COMMON) }
  PROVIDE(end = .);
  ASSERT(. < __stack_top - 0x4000, "firmware overlaps stack")
}
