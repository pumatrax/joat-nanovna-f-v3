ENTRY(Reset_Handler)
MEMORY { FLASH (rx): ORIGIN = 0x08010000, LENGTH = 368K   /* up to 0x0806C000, where settings storage starts */
         RAM (rwx): ORIGIN = 0x20000000, LENGTH = 64K }   /* stay inside the non-extended SRAM */
_estack = ORIGIN(RAM)+LENGTH(RAM);
SECTIONS {
  .text : { KEEP(*(.isr_vector)) *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
  _sidata = LOADADDR(.data);
  .data : { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT> FLASH
  .bss : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) }
}
