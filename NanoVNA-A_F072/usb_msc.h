/*
 * USB Mass Storage (SD card reader) mode for NanoVNA-A
 *
 * The SD card is accessed directly through the diskio layer used by FatFs.
 * Entering this mode switches the USB device from CDC to MSC and forces a
 * re-enumeration; exiting switches back to CDC.
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#pragma once

#include "bsp.h"

/* Re-initialize the SD card; false when no card/initialization failed */
bool usb_msc_card_ready(void);

/* No BOT command or data stage is active */
bool usb_msc_idle(void);

/* Reset BOT state after USB reset/suspend/unplug */
void usb_msc_event_reset(void);

/* Re-enumerate the USB device as MSC (card reader) */
void usb_msc_start(void);

/* Re-enumerate the USB device as CDC */
void usb_msc_stop(void);
