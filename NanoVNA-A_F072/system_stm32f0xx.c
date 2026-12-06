/*
 * System clock setup for NanoVNA-A (STM32F072xB), bare-metal.
 *
 * SYSCLK = HSI/2 * 12 = 48MHz
 * HCLK   = SYSCLK, PCLK = SYSCLK
 * USB    = HSI48
 * I2C1   = SYSCLK
 * MCO    = PLL / 2 (24MHz, same as ChibiOS configuration)
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#include "stm32f0xx.h"

uint32_t SystemCoreClock = 48000000U;

void SystemInit(void) {
  /* HSI on, this is the reset clock source */
  RCC->CR |= RCC_CR_HSION;
  while ((RCC->CR & RCC_CR_HSIRDY) == 0);

  /* One wait state is required above 24MHz */
  FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY;

  /* AHB/APB not divided, MCO = PLL/2 */
  RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_SW | RCC_CFGR_HPRE | RCC_CFGR_PPRE |
                             RCC_CFGR_PLLSRC | RCC_CFGR_PLLMUL | RCC_CFGR_MCO |
                             RCC_CFGR_MCO_PRE))
            | RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE_DIV1
            | RCC_CFGR_PLLSRC_HSI_DIV2 | RCC_CFGR_PLLMUL12
            | RCC_CFGR_MCO_PLL | RCC_CFGR_MCO_PRE_2;

  /* I2C1 kernel clock = SYSCLK (48MHz), USART1 = PCLK (reset value) */
  RCC->CFGR3 = (RCC->CFGR3 & ~RCC_CFGR3_I2C1SW) | RCC_CFGR3_I2C1SW;

  /* PLL on and wait ready */
  RCC->CR |= RCC_CR_PLLON;
  while ((RCC->CR & RCC_CR_PLLRDY) == 0);

  /* Switch SYSCLK to PLL */
  RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
  while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL);

  /* HSI48 for USB, used as USB kernel clock */
  RCC->CR2 |= RCC_CR2_HSI48ON;
  while ((RCC->CR2 & RCC_CR2_HSI48RDY) == 0);
  RCC->CFGR3 |= RCC_CFGR3_USBSW;

  SystemCoreClock = 48000000U;
}

void SystemCoreClockUpdate(void) {
  SystemCoreClock = 48000000U;
}
