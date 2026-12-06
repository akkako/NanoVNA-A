/*
 * USB low level configuration for NanoVNA-A (STM32F072xB)
 * STM32 USB-FS-Device library V1.0.0
 */
#ifndef __USB_CONF__H__
#define __USB_CONF__H__

#include "stm32f0xx.h"

/* Use the internal D+ pull-up of the STM32 USB cell */
#define INTERNAL_PULLUP

/* HSI48 + Clock Recovery System (locked to USB SOF) */
#define USB_CLOCK_SOURCE_CRS

/* Endpoint count: EP0 + EP1 IN (data) + EP2 IN (command) + EP3 OUT (data) */
#define EP_NUM              (4)

/* Packet memory area layout (in bytes, relative to USB PMA base) */
#define BTABLE_ADDRESS      (0x000)
#define ENDP0_RX_ADDRESS    (0x40)
#define ENDP0_TX_ADDRESS    (0x80)
#define BULK_IN_TX_ADDRESS  (0xC0)
#define INT_IN_TX_ADDRESS   (0x100)
#define BULK_OUT_RX_ADDRESS (0x110)

#endif /* __USB_CONF__H__ */
