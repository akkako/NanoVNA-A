/*
******************************************************************************
**  File        : STM32F072xB.ld
**
**  Linker script for STM32F072xB: 128K flash / 16K RAM
**
**  The first 102K of flash hold the program, the last 26K are used by the
**  firmware to store configuration and calibration data at run time
**  (4 calibration slots + config; see SAVE_PROP_CONFIG_ADDR / SAVE_CONFIG_ADDR
**  in hardware.h).
**
**  Stack: the Cortex-M0 stack grows down from the top of RAM. The last
**  16 bytes of RAM (0x20003FF0) are reserved for the software DFU magic
**  value (BOOT_FROM_SYTEM_MEMORY_MAGIC_ADDRESS in board.h), so _estack
**  points right below them.
**
*****************************************************************************
*/

ENTRY(Reset_Handler)

MEMORY
{
  RAM      (xrw) : ORIGIN = 0x20000000, LENGTH = 16K
  FLASH    (rx)  : ORIGIN = 0x08000000, LENGTH = 102K
  CALDATA  (rx)  : ORIGIN = 0x08019800, LENGTH = 26K
}

_estack = ORIGIN(RAM) + LENGTH(RAM) - 16;

SECTIONS
{
  .isr_vector :
  {
    . = ALIGN(128);
    KEEP(*(.isr_vector))
    . = ALIGN(4);
  } >FLASH

  .text : SUBALIGN(4)
  {
    . = ALIGN(4);
    *(.text)
    *(.text*)
    *(.glue_7)
    *(.glue_7t)
    *(.eh_frame)

    KEEP(*(.init))
    KEEP(*(.fini))

    . = ALIGN(4);
    _etext = .;
  } >FLASH

  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)
    *(.rodata*)
    . = ALIGN(4);
  } >FLASH

  .ARM.extab :
  {
    *(.ARM.extab* .gnu.linkonce.armextab.*)
  } >FLASH

  .ARM :
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >FLASH

  .preinit_array :
  {
    PROVIDE_HIDDEN(__preinit_array_start = .);
    KEEP(*(.preinit_array*))
    PROVIDE_HIDDEN(__preinit_array_end = .);
  } >FLASH

  .init_array :
  {
    PROVIDE_HIDDEN(__init_array_start = .);
    KEEP(*(SORT(.init_array.*)))
    KEEP(*(.init_array*))
    PROVIDE_HIDDEN(__init_array_end = .);
  } >FLASH

  .fini_array :
  {
    PROVIDE_HIDDEN(__fini_array_start = .);
    KEEP(*(SORT(.fini_array.*)))
    KEEP(*(.fini_array*))
    PROVIDE_HIDDEN(__fini_array_end = .);
  } >FLASH

  _sidata = LOADADDR(.data);

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } >RAM AT> FLASH

  . = ALIGN(4);
  .bss (NOLOAD) :
  {
    _sbss = .;
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
    __bss_end__ = _ebss;
  } >RAM

  PROVIDE(end = .);
  PROVIDE(_end = .);

  /* Configuration and calibration data save area, not part of the image */
  .calsave (NOLOAD) :
  {
    . = ALIGN(4);
    *(.calsave)
    . = ALIGN(4);
  } >CALDATA

  .ARM.attributes 0 : { *(.ARM.attributes) }
}
