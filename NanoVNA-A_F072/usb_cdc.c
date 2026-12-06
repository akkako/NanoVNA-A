/*
 * USB CDC (virtual serial port) implementation for NanoVNA-A
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#include <string.h>

#include "bsp.h"
#include "usb_cdc.h"
#include "usbd_core.h"
#include "usbd_cdc_core.h"
#include "usbd_desc.h"
#include "usbd_usr.h"

/* Device instance of the ST USB device library */
USB_CORE_HANDLE USB_Device_dev;

/* ------------------------------------------------------------------------- */
/* Buffers                                                                   */
/* ------------------------------------------------------------------------- */
#define USB_TX_BUFFER_SIZE      256
#define USB_RX_BUFFER_SIZE      128

static uint8_t  tx_buffer[USB_TX_BUFFER_SIZE];
static volatile uint16_t tx_head, tx_tail;
static uint8_t  rx_buffer[USB_RX_BUFFER_SIZE];
static volatile uint16_t rx_head, rx_tail;

/* Staging buffer for the IN endpoint, data must stay valid until DataIn.
   Must be halfword aligned: the USB PMA copy accesses it as 16-bit words. */
static uint8_t  tx_stage[CDC_DATA_MAX_PACKET_SIZE] __attribute__((aligned(4)));
static volatile uint8_t tx_busy;
static volatile uint8_t tx_last_full;
static volatile uint8_t cdc_configured;
static volatile uint8_t cdc_suspended;

static inline uint32_t irq_save(void) {
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  return primask;
}
static inline void irq_restore(uint32_t primask) {
  __set_PRIMASK(primask);
}

static bool tx_ring_full(void) {
  return ((tx_head + 1) % USB_TX_BUFFER_SIZE) == tx_tail;
}

/* ------------------------------------------------------------------------- */
/* IN endpoint pump                                                          */
/* ------------------------------------------------------------------------- */
static void usb_cdc_tx_kick(void) {
  if (!cdc_configured || cdc_suspended) return;

  uint32_t primask = irq_save();
  if (tx_busy) {
    irq_restore(primask);
    return;
  }
  if (tx_head == tx_tail) {
    /* Send a zero length packet if the last transfer was a full packet,
       so the host does not wait for the remainder of the transfer. */
    if (tx_last_full) {
      tx_last_full = 0;
      tx_busy = 1;
      DCD_EP_Tx(&USB_Device_dev, CDC_IN_EP, NULL, 0);
    }
    irq_restore(primask);
    return;
  }
  uint16_t n = 0;
  while (n < CDC_DATA_MAX_PACKET_SIZE && tx_tail != tx_head) {
    tx_stage[n++] = tx_buffer[tx_tail];
    tx_tail = (tx_tail + 1) % USB_TX_BUFFER_SIZE;
  }
  tx_last_full = (n == CDC_DATA_MAX_PACKET_SIZE);
  tx_busy = 1;
  DCD_EP_Tx(&USB_Device_dev, CDC_IN_EP, tx_stage, n);
  irq_restore(primask);
}

/*
 * Overrides the class DataIn callback: the IN endpoint is free again,
 * continue with the next chunk of the application ring buffer.
 */
static uint8_t usb_cdc_DataIn(void *pdev, uint8_t epnum) {
  (void)pdev;
  if (epnum == (CDC_IN_EP & 0x7F)) {
    tx_busy = 0;
    usb_cdc_tx_kick();
  }
  return USBD_OK;
}

/* ------------------------------------------------------------------------- */
/* Write / read                                                              */
/* ------------------------------------------------------------------------- */
size_t usb_cdc_write(const void *buf, size_t len) {
  const uint8_t *p = (const uint8_t *)buf;
  size_t written = 0;

  if (!cdc_configured) return 0;

  while (written < len) {
    if (!usb_cdc_connected()) break;
    /* Wait for free space in the TX ring */
    if (tx_ring_full()) {
      systime_t start = systime_get();
      while (tx_ring_full()) {
        if (!usb_cdc_connected()) return written;
        if (systime_get() - start > MS2TICKS(1000)) return written;
        usb_cdc_tx_kick();
        __WFI();
      }
    }
    /* Append a block of bytes */
    uint32_t primask = irq_save();
    uint16_t n = 0;
    while (written < len && n < 64) {
      tx_buffer[tx_head] = p[written++];
      tx_head = (tx_head + 1) % USB_TX_BUFFER_SIZE;
      n++;
      if (tx_ring_full()) break;
    }
    irq_restore(primask);
    usb_cdc_tx_kick();
  }
  return written;
}

size_t usb_cdc_read(void *buf, size_t len) {
  uint8_t *p = (uint8_t *)buf;
  size_t n = 0;
  uint32_t primask = irq_save();
  while (n < len && rx_tail != rx_head) {
    p[n++] = rx_buffer[rx_tail];
    rx_tail = (rx_tail + 1) % USB_RX_BUFFER_SIZE;
  }
  irq_restore(primask);
  return n;
}

void usb_cdc_flush_input(void) {
  uint32_t primask = irq_save();
  rx_tail = rx_head;
  irq_restore(primask);
}

bool usb_cdc_configured(void) {
  return cdc_configured != 0;
}

bool usb_cdc_connected(void) {
  return cdc_configured && !cdc_suspended;
}

/* ------------------------------------------------------------------------- */
/* CDC class interface ("VCP_fops", referenced by APP_FOPS in usbd_conf.h)   */
/* ------------------------------------------------------------------------- */
static uint16_t VCP_Init(void) {
  return USBD_OK;
}

static uint16_t VCP_DeInit(void) {
  uint32_t primask = irq_save();
  rx_tail = rx_head;
  irq_restore(primask);
  return USBD_OK;
}

static uint16_t VCP_Ctrl(uint32_t cmd, uint8_t *buf, uint32_t len) {
  static uint8_t line_coding[7] = {
    0x00, 0xC2, 0x01, 0x00, /* 115200 bps, LE */
    0x00,                   /* 1 stop bit */
    0x00,                   /* no parity */
    0x08                    /* 8 data bits */
  };
  if (buf == NULL)
    return USBD_OK;
  if (cmd == SET_LINE_CODING && len >= sizeof(line_coding)) {
    memcpy(line_coding, buf, sizeof(line_coding));
  } else if (cmd == GET_LINE_CODING) {
    uint32_t n = len < sizeof(line_coding) ? len : sizeof(line_coding);
    memcpy(buf, line_coding, n);
  }
  return USBD_OK;
}

static uint16_t VCP_DataTx(uint8_t *buf, uint32_t len) {
  (void)buf;
  (void)len;
  return USBD_OK;
}

static uint16_t VCP_DataRx(uint8_t *buf, uint32_t len) {
  uint32_t primask = irq_save();
  for (uint32_t i = 0; i < len; i++) {
    uint16_t next = (rx_head + 1) % USB_RX_BUFFER_SIZE;
    if (next == rx_tail) break;         /* drop on overflow */
    rx_buffer[rx_head] = buf[i];
    __DMB();
    rx_head = next;
    shell_rx_pending = 1;
    if (buf[i] == '\r' || buf[i] == '\n') shell_rx_line_ready = 1;
  }
  irq_restore(primask);
  return USBD_OK;
}

CDC_IF_Prop_TypeDef VCP_fops = {
  VCP_Init,
  VCP_DeInit,
  VCP_Ctrl,
  VCP_DataTx,
  VCP_DataRx
};

/* ------------------------------------------------------------------------- */
/* Init and events                                                           */
/* ------------------------------------------------------------------------- */
/*
 * Release the USB D+ pull-up and stop servicing the peripheral. The caller
 * can then re-initialize the stack with another class (CDC or MSC).
 */
void usb_device_disconnect(void) {
  if (!(RCC->APB1ENR & RCC_APB1ENR_USBEN)) return;
  NVIC_DisableIRQ(USB_IRQn);
  DCD_DevDisconnect(&USB_Device_dev);
  cdc_configured = 0;
  tx_busy = 0;
}

void usb_cdc_init(void) {
  usb_device_disconnect();
  usb_desc_set_msc(false);

  tx_head = tx_tail = 0;
  rx_head = rx_tail = 0;
  tx_busy = 0;
  tx_last_full = 0;
  cdc_configured = 0;
  cdc_suspended = 0;

  /* Take over the IN endpoint, the class driver APP_Rx ring is not used */
  USBD_CDC_cb.DataIn = usb_cdc_DataIn;

  USBD_Init(&USB_Device_dev, &USR_desc, &USBD_CDC_cb, &USR_cb);
}

void usb_cdc_event_configured(void) {
  tx_head = tx_tail = 0;
  tx_busy = 0;
  tx_last_full = 0;
  cdc_configured = 1;
  cdc_suspended = 0;
}

void usb_cdc_event_unconfigured(void) {
  cdc_configured = 0;
  tx_head = tx_tail = 0;
  tx_busy = 0;
  tx_last_full = 0;
}

void usb_cdc_event_suspend(void) {
  cdc_suspended = 1;
  /* Keep tx_busy: a pending IN transfer is completed by DataIn after resume. */
}

void usb_cdc_event_resume(void) {
  cdc_suspended = 0;
  usb_cdc_tx_kick();
}

/* ------------------------------------------------------------------------- */
/* Stream interface                                                          */
/* ------------------------------------------------------------------------- */
static size_t usb_stream_write(void *s, const uint8_t *bp, size_t n) {
  (void)s;
  return usb_cdc_write(bp, n);
}
static size_t usb_stream_read(void *s, uint8_t *bp, size_t n) {
  (void)s;
  return usb_cdc_read(bp, n);
}
static int usb_stream_put(void *s, uint8_t b) {
  (void)s;
  /* Use the same bounded wait as stream_write instead of silently dropping
     characters when the TX ring is full. */
  return usb_cdc_write(&b, 1) == 1 ? 0 : -1;
}
static int usb_stream_get(void *s) {
  uint8_t b;
  (void)s;
  if (usb_cdc_read(&b, 1) == 1) return b;
  return -1;
}

static const stream_vmt_t usb_vmt = {
  usb_stream_write, usb_stream_read, usb_stream_put, usb_stream_get
};

stream_t usb_cdc_stream = { &usb_vmt };
