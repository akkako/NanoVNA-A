/*
 * USB device library configuration for NanoVNA-A (STM32F072xB)
 * STM32 USB-FS-Device library V1.0.0
 */
#ifndef __USBD_CONF__H__
#define __USBD_CONF__H__

#include "usb_conf.h"

#define USBD_CFG_MAX_NUM                1
#define USBD_ITF_MAX_NUM                1

#define USBD_SELF_POWERED

#define USB_MAX_STR_DESC_SIZ            64

#define CDC_IN_EP                       0x81
#define CDC_OUT_EP                      0x03
#define CDC_CMD_EP                      0x82

#define CDC_DATA_MAX_PACKET_SIZE        64
#define CDC_CMD_PACKET_SZE              8

#define APP_FOPS                        VCP_fops

#endif /* __USBD_CONF__H__ */
