/*
 * USB board support (STM32F0x2 USB-FS-Device library) for NanoVNA-A
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#include "usb_bsp.h"
#include "usb_dcd_int.h"
#include "usb_regs.h"
#include "bsp.h"

/*
 * USB is clocked from HSI48, trimmed by the Clock Recovery System from
 * the USB start-of-frame packets.
 */
void USB_BSP_Init(USB_CORE_HANDLE *pdev) {
  (void)pdev;

  RCC->APB1ENR |= RCC_APB1ENR_USBEN;

  /* Clock recovery system: 48MHz HSI48, 1kHz sync from USB SOF */
  RCC->APB1ENR |= RCC_APB1ENR_CRSEN;
  CRS->CFGR = (CRS->CFGR & ~(CRS_CFGR_RELOAD | CRS_CFGR_SYNCSRC))
            | CRS_CFGR_SYNCSRC_1 | (48000U - 1U);
  CRS->CR |= CRS_CR_AUTOTRIMEN | CRS_CR_CEN;

  /*
   * Keep the D+ pull-up released for a moment so a host that was already
   * connected sees a disconnect/reconnect cycle, like the original
   * usbDisconnectBus()/usbConnectBus() sequence.
   */
  *BCDR &= ~BCDR_DPPU;
  delayMilliseconds(100);
}

void USB_BSP_EnableInterrupt(USB_CORE_HANDLE *pdev) {
  (void)pdev;
  nvic_enable_irq(USB_IRQn, IRQ_PRIO_USB);
}

void USB_BSP_uDelay(const uint32_t usec) {
  delayMicroseconds(usec);
}

void USB_BSP_mDelay(const uint32_t msec) {
  delayMilliseconds(msec);
}

/* USB interrupt entry point */
void USB_IRQHandler(void) {
  USB_Istr();
}
