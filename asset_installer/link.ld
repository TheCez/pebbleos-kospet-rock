/* App window under the installed bootloader: S140 6.0.0 ends at 0x26000, bootloader starts at 0xF8000;
   0xF5000-0xF7FFF is left alone (as the firmware images do).
   RAM: SoftDevice never enabled, so it reserves none; the first 8 bytes stay free for the MBR forward address. */
MEMORY {
  FLASH (rx)  : ORIGIN = 0x00026000, LENGTH = 0xCF000
  RAM   (rwx) : ORIGIN = 0x20000008, LENGTH = 0x3FFF8
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
  .text : { KEEP(*(.isr_vector)) *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
  _sidata = LOADADDR(.data);
  .data : { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH
  .bss (NOLOAD) : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
  /DISCARD/ : { *(.ARM.exidx*) }
}
