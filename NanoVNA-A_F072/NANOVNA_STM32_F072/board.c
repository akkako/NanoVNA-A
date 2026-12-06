/*
 * Copyright (c) 2019-2020, Dmitry (DiSlord) dislordlive@gmail.com
 * Based on TAKAHASHI Tomohiro (TTRFTECH) edy555@gmail.com
 * All rights reserved.
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 *
 * The software is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with GNU Radio; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street,
 * Boston, MA 02110-1301, USA.
 */
#include "bsp.h"

/*
 * Check whether the BOOT button is held (or a DFU magic value was stored
 * before a software reset) and jump to the ST system bootloader.
 */
static bool needDFU(void) {
  // Magick data in memory before reset
  if (*((unsigned long *)BOOT_FROM_SYTEM_MEMORY_MAGIC_ADDRESS) == BOOT_FROM_SYTEM_MEMORY_MAGIC)
    return true;
  // init PortA (leveler port) and check press
  rccEnableAHB(STM32_GPIO_EN_MASK);
  GPIOA->OTYPER  = VAL_GPIOA_OTYPER;
  GPIOA->PUPDR   = VAL_GPIOA_PUPDR;
  GPIOA->ODR     = VAL_GPIOA_ODR;
  GPIOA->MODER   = VAL_GPIOA_MODER;
  if (GPIOA->IDR & (1<<GPIOA_PUSH)) {
    while(GPIOA->IDR & (1<<GPIOA_PUSH)) {}; // Wait press
    return true;
  }
  return false;
}

void boardDFUEnter(void) {
  *((unsigned long *)BOOT_FROM_SYTEM_MEMORY_MAGIC_ADDRESS) = BOOT_FROM_SYTEM_MEMORY_MAGIC;
  NVIC_SystemReset();
}

/*
 * Jump to the ST system bootloader (DFU).
 * The bootloader runs with its own stack, so switch MSP before branching.
 * Kept as a separate function to avoid the deprecated __set_MSP() inline.
 */
static void jump_to_system_bootloader(void) {
  uint32_t msp   = SYSTEM_BOOT_MSP;
  uint32_t entry = *(uint32_t *)(STM32F072xB_SYSTEM_MEMORY + 4);
  __asm volatile("msr msp, %0" : : "r"(msp));
  ((void (*)(void))entry)();
  while (1);
}

/*
 * Early initialization, called from Reset_Handler before the system clock
 * is switched to PLL (still running from HSI).
 */
void board_early_init(void) {
  if (needDFU()) {
    // require irq
    __enable_irq();
    // reset magic bytes
    *((unsigned long *)BOOT_FROM_SYTEM_MEMORY_MAGIC_ADDRESS) = 0;
    // set msp for system memory and jump
    jump_to_system_bootloader();
  }
}

/*
 * Board-specific initialization code.
 */
void boardInit(void) {
}
