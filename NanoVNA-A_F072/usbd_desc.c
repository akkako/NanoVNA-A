/*
 * USB descriptors for NanoVNA-A (STM32 USB-FS-Device library)
 *
 * VID/PID match the original firmware (0x0483:0x5740) so existing PC
 * software keeps detecting the device.
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#include <string.h>

#include "usbd_desc.h"
#include "usbd_conf.h"
#include "nanovna.h"

#define USBD_VID                        0x0483
#define USBD_PID                        0x5740
/* Separate PID for the MSC mode, like the ST mass storage example, so hosts
   do not reuse the cached CDC driver node for the composite-free device. */
#define USBD_PID_MSC                    0x5720

#define USBD_LANGID_STRING              0x0409
#define USBD_MANUFACTURER_STRING        "nanovna.com"
#if defined(NANOVNA_F303)
#define USBD_PRODUCT_STRING             "NanoVNA-H4"
#define USBD_PRODUCT_STRING_MSC         "NanoVNA-H4 SD"
#else
#define USBD_PRODUCT_STRING             "NanoVNA-H"
#define USBD_PRODUCT_STRING_MSC         "NanoVNA-H SD Card"
#endif

#define USBD_CONFIG_STRING              "NanoVNA Config"
#define USBD_INTERFACE_STRING           "NanoVNA Data"

USBD_DEVICE USR_desc = {
  USBD_USR_DeviceDescriptor,
  USBD_USR_LangIDStrDescriptor,
  USBD_USR_ManufacturerStrDescriptor,
  USBD_USR_ProductStrDescriptor,
  USBD_USR_SerialStrDescriptor,
  USBD_USR_ConfigStrDescriptor,
  USBD_USR_InterfaceStrDescriptor,
};

/* Device descriptor (must match the extern declaration in usbd_cdc_core.c)
   The USB PMA copy reads descriptors as 16-bit words, so keep them aligned. */
uint8_t USBD_DeviceDesc[USB_SIZ_DEVICE_DESC] __attribute__((aligned(4))) = {
  0x12,                                 /* bLength */
  USB_DEVICE_DESCRIPTOR_TYPE,           /* bDescriptorType */
  0x00, 0x02,                           /* bcdUSB 2.00 */
  0x02,                                 /* bDeviceClass (CDC) */
  0x00,                                 /* bDeviceSubClass */
  0x00,                                 /* bDeviceProtocol */
  USB_MAX_EP0_SIZE,                     /* bMaxPacketSize */
  LOBYTE(USBD_VID), HIBYTE(USBD_VID),
  LOBYTE(USBD_PID), HIBYTE(USBD_PID),
  0x00, 0x02,                           /* bcdDevice 2.00 */
  USBD_IDX_MFC_STR,
  USBD_IDX_PRODUCT_STR,
  USBD_IDX_SERIAL_STR,
  USBD_CFG_MAX_NUM
};

static uint8_t USBD_DeviceQualifierDesc[USB_LEN_DEV_QUALIFIER_DESC] __attribute__((aligned(4))) = {
  USB_LEN_DEV_QUALIFIER_DESC,
  USB_DESC_TYPE_DEVICE_QUALIFIER,
  0x00, 0x02,
  0x00, 0x00, 0x00,
  0x40,
  0x01,
  0x00,
};

/*
 * Device descriptor used while the USB MSC (SD card reader) class is active.
 * The interface descriptor carries the mass storage class, so the device
 * class is left as "defined at interface level".
 */
static const uint8_t USBD_DeviceDescMSC[USB_SIZ_DEVICE_DESC] __attribute__((aligned(4))) = {
  0x12,                                 /* bLength */
  USB_DEVICE_DESCRIPTOR_TYPE,           /* bDescriptorType */
  0x00, 0x02,                           /* bcdUSB 2.00 */
  0x00,                                 /* bDeviceClass: per interface */
  0x00,                                 /* bDeviceSubClass */
  0x00,                                 /* bDeviceProtocol */
  USB_MAX_EP0_SIZE,                     /* bMaxPacketSize */
  LOBYTE(USBD_VID), HIBYTE(USBD_VID),
  LOBYTE(USBD_PID_MSC), HIBYTE(USBD_PID_MSC),
  0x00, 0x02,                           /* bcdDevice 2.00 */
  USBD_IDX_MFC_STR,
  USBD_IDX_PRODUCT_STR,
  USBD_IDX_SERIAL_STR,
  USBD_CFG_MAX_NUM
};

/* Selected USB function: false = CDC console, true = MSC card reader */
static bool usb_msc_mode = false;

void usb_desc_set_msc(bool enable) {
  usb_msc_mode = enable;
}

bool usb_desc_is_msc(void) {
  return usb_msc_mode;
}

static uint8_t USBD_LangIDDesc[USB_SIZ_STRING_LANGID] __attribute__((aligned(4))) = {
  USB_SIZ_STRING_LANGID,
  USB_DESC_TYPE_STRING,
  LOBYTE(USBD_LANGID_STRING),
  HIBYTE(USBD_LANGID_STRING),
};

/*
 * Serial number string, always generated from the 96-bit MCU unique ID.
 */
uint8_t USBD_StringSerial[USB_SIZ_STRING_SERIAL] __attribute__((aligned(4))) = {
  USB_SIZ_STRING_SERIAL,
  USB_STRING_DESCRIPTOR_TYPE,
};

#define UID_RADIX               5                 /* 5 bits per character, 0..9 A..V */
#define UID_STRING_SIZE         12                /* 60 bits of the unique id */

void Get_SerialNum(void) {
  uint32_t id0 = *(uint32_t *)Device1_Identifier;
  uint32_t id1 = *(uint32_t *)Device2_Identifier;
  uint32_t id2 = *(uint32_t *)Device3_Identifier;
  uint64_t uid = id1;
  id0 += id2;
  uid |= id0 | (uid << 32);
  for (uint8_t i = 0; i < UID_STRING_SIZE; i++) {
    uint16_t c = uid & ((1U << UID_RADIX) - 1);
    USBD_StringSerial[2 + i * 2] = c + (c < 0x0A ? '0' : 'A' - 0x0A);
    USBD_StringSerial[3 + i * 2] = 0;
    uid >>= UID_RADIX;
  }
}

/* Build UTF-16LE string descriptor from ASCII. Returns bytes in buffer. */
static uint16_t to_unicode(const char *str, uint8_t *buf) {
  uint16_t len = 2;
  while (*str) {
    buf[len++] = (uint8_t)*str++;
    buf[len++] = 0;
  }
  buf[0] = (uint8_t)len;
  buf[1] = USB_STRING_DESCRIPTOR_TYPE;
  return len;
}

/* Shared UTF-16 working buffer. Keep it at the USB string descriptor limit so
   long product strings (e.g. MSC "NanoVNA-H SD Card") cannot overflow it. */
static uint8_t str_buf[USB_MAX_STR_DESC_SIZ] __attribute__((aligned(4)));

uint8_t *USBD_USR_DeviceDescriptor(uint8_t speed, uint16_t *length) {
  (void)speed;
  *length = USB_SIZ_DEVICE_DESC;
  return usb_msc_mode ? (uint8_t *)USBD_DeviceDescMSC : USBD_DeviceDesc;
}

uint8_t *USBD_USR_LangIDStrDescriptor(uint8_t speed, uint16_t *length) {
  (void)speed;
  *length = USB_SIZ_STRING_LANGID;
  return USBD_LangIDDesc;
}

uint8_t *USBD_USR_ManufacturerStrDescriptor(uint8_t speed, uint16_t *length) {
  (void)speed;
  *length = to_unicode(USBD_MANUFACTURER_STRING, str_buf);
  return str_buf;
}

uint8_t *USBD_USR_ProductStrDescriptor(uint8_t speed, uint16_t *length) {
  (void)speed;
  *length = to_unicode(usb_msc_mode ? USBD_PRODUCT_STRING_MSC
                                    : USBD_PRODUCT_STRING, str_buf);
  return str_buf;
}

uint8_t *USBD_USR_SerialStrDescriptor(uint8_t speed, uint16_t *length) {
  (void)speed;
  *length = USB_SIZ_STRING_SERIAL;
  return USBD_StringSerial;
}

uint8_t *USBD_USR_ConfigStrDescriptor(uint8_t speed, uint16_t *length) {
  (void)speed;
  *length = to_unicode(USBD_CONFIG_STRING, str_buf);
  return str_buf;
}

uint8_t *USBD_USR_InterfaceStrDescriptor(uint8_t speed, uint16_t *length) {
  (void)speed;
  *length = to_unicode(USBD_INTERFACE_STRING, str_buf);
  return str_buf;
}

/* Device qualifier is used by the library for high speed requests */
uint8_t *USBD_USR_DeviceQualifierDescriptor(uint16_t *length) {
  *length = USB_LEN_DEV_QUALIFIER_DESC;
  return USBD_DeviceQualifierDesc;
}
