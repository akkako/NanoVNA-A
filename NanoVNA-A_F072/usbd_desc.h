/*
 * USB descriptors for NanoVNA-A (STM32 USB-FS-Device library)
 */
#ifndef __USB_DESC_H
#define __USB_DESC_H

#include "usbd_req.h"

#define USB_DEVICE_DESCRIPTOR_TYPE      0x01
#define USB_CONFIGURATION_DESCRIPTOR_TYPE 0x02
#define USB_STRING_DESCRIPTOR_TYPE      0x03
#define USB_INTERFACE_DESCRIPTOR_TYPE   0x04
#define USB_ENDPOINT_DESCRIPTOR_TYPE    0x05

#define USB_SIZ_DEVICE_DESC             18
#define USB_SIZ_STRING_LANGID           4
#define USB_SIZ_STRING_SERIAL           26

#define Device1_Identifier              (0x1FFFF7AC)
#define Device2_Identifier              (0x1FFFF7B0)
#define Device3_Identifier              (0x1FFFF7B4)

extern USBD_DEVICE USR_desc;
extern uint8_t USBD_DeviceDesc[USB_SIZ_DEVICE_DESC];
extern uint8_t USBD_StringSerial[USB_SIZ_STRING_SERIAL];

/* Select CDC (false) or MSC (true) device descriptor before USB init */
void usb_desc_set_msc(bool enable);
/* Current descriptor/class mode: false = CDC, true = MSC */
bool usb_desc_is_msc(void);

void Get_SerialNum(void);

uint8_t *USBD_USR_DeviceDescriptor(uint8_t speed, uint16_t *length);
uint8_t *USBD_USR_LangIDStrDescriptor(uint8_t speed, uint16_t *length);
uint8_t *USBD_USR_ManufacturerStrDescriptor(uint8_t speed, uint16_t *length);
uint8_t *USBD_USR_ProductStrDescriptor(uint8_t speed, uint16_t *length);
uint8_t *USBD_USR_SerialStrDescriptor(uint8_t speed, uint16_t *length);
uint8_t *USBD_USR_ConfigStrDescriptor(uint8_t speed, uint16_t *length);
uint8_t *USBD_USR_InterfaceStrDescriptor(uint8_t speed, uint16_t *length);

#endif /* __USB_DESC_H */
