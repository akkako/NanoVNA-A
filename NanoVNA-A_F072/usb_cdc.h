/*
 * USB CDC (virtual serial port) for NanoVNA-A
 *
 * Replaces the ChibiOS SerialUSBDriver. Uses the ST USB-FS-Device library
 * with a bare-metal friendly blocking/non-blocking byte stream.
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#pragma once

#include "bsp.h"

/* USB CDC stream, used as shell console */
extern stream_t usb_cdc_stream;

void   usb_cdc_init(void);
void   usb_device_disconnect(void);
bool   usb_cdc_configured(void);
bool   usb_cdc_connected(void);
void   usb_cdc_flush_input(void);

size_t usb_cdc_write(const void *buf, size_t len);
size_t usb_cdc_read(void *buf, size_t len);

/* Called from the USB user callbacks (usbd_usr.c) */
void   usb_cdc_event_configured(void);
void   usb_cdc_event_unconfigured(void);
void   usb_cdc_event_suspend(void);
void   usb_cdc_event_resume(void);
