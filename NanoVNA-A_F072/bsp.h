/*
 * Bare-metal board support package for NanoVNA-A (STM32F072xB)
 *
 * Replaces the ChibiOS/RT kernel and HAL layer. Provides:
 *   - system clock / tick / delay
 *   - GPIO (PAL compatible API used by the application)
 *   - RCC / NVIC helpers
 *   - byte stream abstraction used by the shell and printf
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>

#include "stm32f0xx.h"
#include "NANOVNA_STM32_F072/board.h"

#ifndef TRUE
#define TRUE  1
#endif
#ifndef FALSE
#define FALSE 0
#endif

/*
 * Clocks (see system_stm32f0xx.c / bsp_init)
 * SYSCLK = HSI/2 * 12 = 48MHz
 * I2C1   = SYSCLK = 48MHz
 * USART1 = PCLK   = 48MHz
 */
#define STM32_CORE_CLOCK        48              /* MHz */
#define STM32_TIMCLK1           48000000U       /* APB1 timer clock, Hz */
#define STM32_I2C1_CLOCK        48              /* MHz */
#define SERIAL_DEFAULT_BITRATE  115200U

/* Flash unlock keys (ChibiOS compatible names) */
#define FLASH_KEY1              FLASH_FKEY1
#define FLASH_KEY2              FLASH_FKEY2

/* I2C TIMINGR field positions (CMSIS header only defines the masks) */
#define I2C_TIMINGR_PRESC_Pos   28
#define I2C_TIMINGR_SCLDEL_Pos  20
#define I2C_TIMINGR_SDADEL_Pos  16
#define I2C_TIMINGR_SCLH_Pos     8
#define I2C_TIMINGR_SCLL_Pos     0

/*
 * System time. One tick == 10us (100kHz), TIM2 free running 32 bit counter.
 */
typedef uint32_t systime_t;

#define TICKS_PER_SECOND        100000U
#define S2TICKS(s)              ((systime_t)((s)  * TICKS_PER_SECOND))
#define MS2TICKS(ms)            ((systime_t)((ms) * (TICKS_PER_SECOND / 1000U)))
#define US2TICKS(us)            ((systime_t)((us) * (TICKS_PER_SECOND / 1000000U)))
#define TICKS2MS(t)             ((uint32_t)(t) / (TICKS_PER_SECOND / 1000U))

static inline systime_t systime_get(void) {
  return TIM2->CNT;
}

/* Busy wait delays (cycle accurate, interrupts stay enabled) */
void _delay_8t(uint32_t cycles);

static inline void delayMicroseconds(uint32_t us) {
  _delay_8t(us * STM32_CORE_CLOCK / 8U);
}
static inline void delayMilliseconds(uint32_t ms) {
  _delay_8t(ms * 125U * STM32_CORE_CLOCK);
}

/*
 * Interrupt priorities (Cortex-M0 has 4 levels, 0 = highest)
 */
#define IRQ_PRIO_I2S_DMA        0       /* audio sample DMA, measurement engine */
#define IRQ_PRIO_EXTI           1       /* buttons */
#define IRQ_PRIO_ADC            2       /* touch watchdog */
#define IRQ_PRIO_USB            3       /* USB */
#define IRQ_PRIO_USART          3       /* serial console */
#define IRQ_PRIO_RTC            3       /* RTC 1 Hz wakeup */

void nvic_enable_irq(IRQn_Type irq, uint32_t prio);

/*
 * RCC helpers (replacement of ChibiOS rccEnableXXX)
 */
#define rccEnableAHB(mask)      do { RCC->AHBENR  |= (mask); } while (0)
#define rccEnableAPB1(mask)     do { RCC->APB1ENR |= (mask); } while (0)
#define rccEnableAPB2(mask)     do { RCC->APB2ENR |= (mask); } while (0)

#define STM32_GPIO_EN_MASK      (RCC_AHBENR_GPIOAEN | RCC_AHBENR_GPIOBEN | \
                                 RCC_AHBENR_GPIOCEN | RCC_AHBENR_GPIOFEN)

/* GPIO ports used by this board (read by the compact GPIO driver) */
#define STM32_HAS_GPIOA         1
#define STM32_HAS_GPIOB         1
#define STM32_HAS_GPIOC         1

#define rccEnableDMA1(dummy)    rccEnableAHB(RCC_AHBENR_DMA1EN)
#define rccEnableSPI1(dummy)    rccEnableAPB2(RCC_APB2ENR_SPI1EN)
#define rccEnableSPI2(dummy)    rccEnableAPB1(RCC_APB1ENR_SPI2EN)
#define rccEnableI2C1(dummy)    rccEnableAPB1(RCC_APB1ENR_I2C1EN)
#define rccEnableADC1(dummy)    rccEnableAPB2(RCC_APB2ENR_ADC1EN)
#define rccEnableDAC1(dummy)    rccEnableAPB1(RCC_APB1ENR_DACEN)
#define rccEnableTIM2(dummy)    rccEnableAPB1(RCC_APB1ENR_TIM2EN)
#define rccEnableTIM3(dummy)    rccEnableAPB1(RCC_APB1ENR_TIM3EN)

/*
 * RTC clock source definitions (replacement of ChibiOS stm32_rcc.h)
 */
#define RTC_PRER(a, s)          ((((a) - 1U) << 16) | ((s) - 1U))
#define STM32_RTCSEL_NOCLOCK    0U
#define STM32_RTCSEL_LSE        RCC_BDCR_RTCSEL_0
#define STM32_RTCSEL_LSI        RCC_BDCR_RTCSEL_1
#define STM32_RTCSEL_HSE        (RCC_BDCR_RTCSEL_0 | RCC_BDCR_RTCSEL_1)
#define STM32_RTCSEL_MASK       (RCC_BDCR_RTCSEL_0 | RCC_BDCR_RTCSEL_1)
#define STM32_LSEDRV            (3U << 3)
#define STM32_RTC_LSE_PRER      RTC_PRER(128,  256)
#define STM32_RTC_LSI_PRER      RTC_PRER( 40, 1000)

/*
 * DMA controller bits (replacement of ChibiOS stm32_dma.h)
 */
#define STM32_DMA_CR_EN             (1U << 0)
#define STM32_DMA_CR_TCIE           (1U << 1)
#define STM32_DMA_CR_HTIE           (1U << 2)
#define STM32_DMA_CR_TEIE           (1U << 3)
#define STM32_DMA_CR_DIR_P2M        (0U << 4)
#define STM32_DMA_CR_DIR_M2P        (1U << 4)
#define STM32_DMA_CR_DIR_M2M        (2U << 4)
#define STM32_DMA_CR_CIRC           (1U << 5)
#define STM32_DMA_CR_PINC           (1U << 6)
#define STM32_DMA_CR_MINC           (1U << 7)
#define STM32_DMA_CR_PSIZE_BYTE     (0U << 8)
#define STM32_DMA_CR_PSIZE_HWORD    (1U << 8)
#define STM32_DMA_CR_PSIZE_WORD     (2U << 8)
#define STM32_DMA_CR_MSIZE_BYTE     (0U << 10)
#define STM32_DMA_CR_MSIZE_HWORD    (1U << 10)
#define STM32_DMA_CR_MSIZE_WORD     (2U << 10)
#define STM32_DMA_CR_PL(n)          ((uint32_t)(n) << 12)
#define STM32_DMA_CR_MEM2MEM        (1U << 14)

/* Combined size settings used by the LCD driver */
#define STM32_DMA_CR_BYTE           (STM32_DMA_CR_PSIZE_BYTE | STM32_DMA_CR_MSIZE_BYTE)
#define STM32_DMA_CR_HWORD          (STM32_DMA_CR_PSIZE_HWORD | STM32_DMA_CR_MSIZE_HWORD)

/* DMA priorities used by the peripherals */
#define STM32_SPI_SPI1_DMA_PRIORITY     1
#define STM32_SPI_SPI2_DMA_PRIORITY     1

#define STM32_DMA_ISR_GIF           0x1U
#define STM32_DMA_ISR_TCIF          0x2U
#define STM32_DMA_ISR_HTIF          0x4U
#define STM32_DMA_ISR_TEIF          0x8U
#define STM32_DMA_ISR_MASK          0xFU

/* DMA channel interrupt flags (channel 1..7) */
#define STM32_DMA_ISR_CH(ch)        (STM32_DMA_ISR_MASK << ((ch) * 4))

/*
 * Byte stream abstraction (replacement of ChibiOS BaseSequentialStream).
 * The method table layout is kept compatible with the memory streams
 * used by the LCD/plot renderers.
 */
typedef struct stream stream_t;

typedef struct stream_vmt {
  size_t (*write)(void *s, const uint8_t *bp, size_t n);
  size_t (*read) (void *s, uint8_t *bp, size_t n);
  int    (*put)  (void *s, uint8_t b);
  int    (*get)  (void *s);
} stream_vmt_t;

struct stream {
  const stream_vmt_t *vmt;
};

/* Method table member list, used to declare small local streams */
#define STREAM_METHODS \
  size_t (*write)(void *s, const uint8_t *bp, size_t n); \
  size_t (*read) (void *s, uint8_t *bp, size_t n); \
  int    (*put)  (void *s, uint8_t b); \
  int    (*get)  (void *s);

static inline size_t stream_write(stream_t *s, const void *bp, size_t n) {
  return s->vmt->write(s, (const uint8_t *)bp, n);
}
static inline size_t stream_read(stream_t *s, void *bp, size_t n) {
  return s->vmt->read(s, (uint8_t *)bp, n);
}
static inline int stream_put(stream_t *s, uint8_t b) {
  return s->vmt->put(s, b);
}
static inline int stream_get(stream_t *s) {
  return s->vmt->get(s);
}

/* printf support, see vna_printf.c */
#define CHPRINTF_USE_FLOAT       TRUE
int vna_vprintf(stream_t *s, const char *fmt, va_list ap);

/*
 * Console stream (defined in usb_cdc.c)
 */
extern stream_t usb_cdc_stream;  /* USB CDC console */

/*
 * Init entry points
 */
/* Set by the console RX paths when a byte / full line is available */
extern volatile uint8_t shell_rx_line_ready;
extern volatile uint8_t shell_rx_pending;

void bsp_init(void);            /* tick timer, DMA clock, NVIC setup      */
void board_early_init(void);    /* called from Reset_Handler (DFU check)  */
