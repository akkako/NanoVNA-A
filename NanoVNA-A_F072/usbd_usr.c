/*
 * USB device user callbacks for NanoVNA-A
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#include "usbd_usr.h"
#include "usbd_desc.h"
#include "usb_cdc.h"
#include "usb_msc.h"

USBD_Usr_cb_TypeDef USR_cb = {
  USBD_USR_Init,
  USBD_USR_DeviceReset,
  USBD_USR_DeviceConfigured,
  USBD_USR_DeviceSuspended,
  USBD_USR_DeviceResumed,
};

void USBD_USR_Init(void) {
}

void USBD_USR_DeviceReset(uint8_t speed) {
  (void)speed;
  usb_msc_event_reset();
  if (!usb_desc_is_msc())
    usb_cdc_event_unconfigured();
}

void USBD_USR_DeviceConfigured(void) {
  if (usb_desc_is_msc())
    return;                 /* MSC state is initialized by msc_init() */
  usb_cdc_event_configured();
}

void USBD_USR_DeviceSuspended(void) {
  usb_msc_event_reset();    /* allow exit after unplug during a data stage */
  if (!usb_desc_is_msc())
    usb_cdc_event_suspend();
}

void USBD_USR_DeviceResumed(void) {
  if (!usb_desc_is_msc())
    usb_cdc_event_resume();
}
