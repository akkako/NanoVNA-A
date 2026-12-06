/*
 * Bare-metal board support for NanoVNA-A (STM32F072xB)
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#include "bsp.h"

volatile uint8_t shell_rx_line_ready = 0;
volatile uint8_t shell_rx_pending = 0;

/*
 * Enable an interrupt vector with the given preemption priority.
 * Cortex-M0 has 4 priority levels (0 = highest).
 */
void nvic_enable_irq(IRQn_Type irq, uint32_t prio) {
  NVIC_SetPriority(irq, prio);
  NVIC_EnableIRQ(irq);
}

/*
 * System tick. TIM2 is a 32 bit timer clocked from the APB1 timer clock.
 * It runs free at 100kHz, one tick is 10us. All measurement delays
 * (DELAY_xxx in nanovna.h) are expressed in these ticks.
 */
static void tick_init(void) {
  rccEnableTIM2();
  TIM2->CR1 = 0;
  TIM2->PSC = (STM32_TIMCLK1 / TICKS_PER_SECOND) - 1U;
  TIM2->ARR = 0xFFFFFFFFU;
  TIM2->EGR = TIM_EGR_UG;
  TIM2->CNT = 0;
  TIM2->CR1 = TIM_CR1_CEN;
}

/*
 * Common peripherals init, called once from main() before any driver.
 */
void bsp_init(void) {
  /* SYSCFG is needed for the EXTI line to port mapping */
  rccEnableAPB2(RCC_APB2ENR_SYSCFGEN);
  /* PWR interface, needed to unlock the RTC backup domain (PWR_CR_DBP) */
  rccEnableAPB1(RCC_APB1ENR_PWREN);
  /* DMA controller, used by the LCD SPI and by the audio I2S input */
  rccEnableDMA1(0);
  tick_init();
}
