/*
 * USB Mass Storage (BOT/SCSI) class for NanoVNA-A
 *
 * One LUN backed by the SD card driver in lcd.c. This is a compact
 * implementation of the USB Mass Storage Bulk-Only Transport, based on the
 * STM32 USB-FS-Device library MSC class.
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#include <string.h>

#include "nanovna.h"
#include "usb_msc.h"
#include "usb_cdc.h"
#include "usbd_core.h"
#include "usbd_req.h"
#include "usbd_desc.h"
#include "usbd_usr.h"

#ifdef __USE_SD_CARD__

/* Endpoints (CDC endpoints are not used in this mode) */
#define MSC_IN_EP               0x81
#define MSC_OUT_EP              0x02
#define MSC_MAX_PACKET          64

/*
 * Scratch buffer for one BOT data packet. The LCD transfer buffer is unused
 * while MSC mode owns the display; use all 4 KB for larger data stages. The
 * FatFS work area at the end of spi_buffer is not used in MSC mode and all
 * FatFs mounts are forced (f_mount(...,1)) after leaving MSC.
 */
#define MSC_MEDIA_PACKET        4096
#if MSC_MEDIA_PACKET > SPI_BUFFER_SIZE * LCD_PIXEL_SIZE
#error "MSC_MEDIA_PACKET does not fit in spi_buffer"
#endif

#define MSC_BLOCK_SIZE          512

/* Bulk-Only Transport */
#define BOT_CBW_SIGNATURE       0x43425355UL
#define BOT_CSW_SIGNATURE       0x53425355UL
#define BOT_CBW_LENGTH          31
#define BOT_CSW_LENGTH          13

#define BOT_IDLE                0
#define BOT_DATA_OUT            1
#define BOT_DATA_IN             2
#define BOT_LAST_DATA_IN        3
#define BOT_SEND_DATA           4

#define BOT_STATE_NORMAL        0
#define BOT_STATE_RECOVERY      1
#define BOT_STATE_ERROR         2

#define CSW_CMD_PASSED          0x00
#define CSW_CMD_FAILED          0x01
#define CSW_PHASE_ERROR         0x02

/* Class requests */
#define BOT_GET_MAX_LUN         0xFE
#define BOT_RESET               0xFF

/* SCSI opcodes */
#define SCSI_TEST_UNIT_READY    0x00
#define SCSI_REQUEST_SENSE      0x03
#define SCSI_INQUIRY            0x12
#define SCSI_MODE_SENSE6        0x1A
#define SCSI_START_STOP_UNIT    0x1B
#define SCSI_ALLOW_MEDIUM_REMOVAL 0x1E
#define SCSI_READ_FORMAT_CAPACITIES 0x23
#define SCSI_READ_CAPACITY10    0x25
#define SCSI_READ10             0x28
#define SCSI_WRITE10            0x2A
#define SCSI_VERIFY10           0x2F
#define SCSI_SYNCHRONIZE_CACHE10 0x35
#define SCSI_MODE_SENSE10       0x5A

/* Sense keys / additional sense codes */
#define NO_SENSE                0x00
#define NOT_READY               0x02
#define HARDWARE_ERROR          0x04
#define ILLEGAL_REQUEST         0x05
#define INVALID_CDB             0x20
#define ADDRESS_OUT_OF_RANGE    0x21
#define MEDIUM_NOT_PRESENT      0x3A
#define UNRECOVERED_READ_ERROR  0x11
#define WRITE_FAULT             0x03

typedef struct {
  uint32_t dSignature;
  uint32_t dTag;
  uint32_t dDataLength;
  uint8_t  bmFlags;
  uint8_t  bLUN;
  uint8_t  bCBLength;
  uint8_t  CB[16];
} MSC_CBW;

typedef struct {
  uint32_t dSignature;
  uint32_t dTag;
  uint32_t dDataResidue;
  uint8_t  bStatus;
} MSC_CSW;

/* USB MSC configuration descriptor: one interface, two bulk endpoints.
   Descriptors are copied to the USB PMA as 16-bit words, keep them aligned. */
static const uint8_t msc_cfg_desc[32] __attribute__((aligned(4))) = {
  0x09, 0x02, 32, 0x00,       /* configuration, total length 32 */
  0x01, 0x01, 0x00, 0xC0, 0x32, /* 1 interface, self powered, 100 mA */
  0x09, 0x04, 0x00, 0x00,     /* interface 0, alternate 0 */
  0x02, 0x08, 0x06, 0x50, 0x00, /* 2 endpoints, MSC, SCSI, BOT */
  0x07, 0x05, MSC_IN_EP, 0x02, LOBYTE(MSC_MAX_PACKET), HIBYTE(MSC_MAX_PACKET), 0x00,
  0x07, 0x05, MSC_OUT_EP, 0x02, LOBYTE(MSC_MAX_PACKET), HIBYTE(MSC_MAX_PACKET), 0x00,
};

/* Standard INQUIRY data: removable direct access device */
static const uint8_t msc_inquiry[36] = {
  0x00, 0x80, 0x02, 0x02, 31, 0x00, 0x00, 0x00,
  'N', 'a', 'n', 'o', 'V', 'N', 'A', ' ',
  'S', 'D', ' ', 'C', 'a', 'r', 'd', ' ',
  'R', 'e', 'a', 'd', 'e', 'r', ' ', ' ',
  '1', '.', '0', '0'
};

static const uint8_t msc_mode_sense6[4] = {0x03, 0x00, 0x00, 0x00};
static const uint8_t msc_mode_sense10[8] = {
  0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

/* INQUIRY VPD page 0: supported page list (only page 0 itself) */
static const uint8_t msc_inquiry_page0[5] = {0x00, 0x00, 0x00, 0x01, 0x00};

static MSC_CBW msc_cbw;
static MSC_CSW msc_csw;
static volatile uint8_t msc_state;
static uint8_t msc_status;
static uint8_t msc_sense_key;
static uint8_t msc_sense_asc;
static uint16_t msc_send_len;
static uint32_t msc_lba;         /* current sector */
static uint32_t msc_remaining;   /* bytes left in this data stage */
static uint32_t msc_chunk;       /* bytes of the current OUT packet */
static bool     msc_write_failed;

#define MSC_BUFFER ((uint8_t *)spi_buffer)

/* ------------------------------------------------------------------------- */
/* Helpers                                                                   */
/* ------------------------------------------------------------------------- */
static inline uint32_t get_be32(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] <<  8) |  (uint32_t)p[3];
}

static inline uint16_t get_be16(const uint8_t *p) {
  return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static void msc_sense(uint8_t key, uint8_t asc) {
  msc_sense_key = key;
  msc_sense_asc = asc;
}

/* Read CSD lazily, only when a USB SCSI command actually needs capacity */
static bool msc_ensure_capacity(void) {
  if (sd_card_sector_count() != 0) return true;
  return sd_card_read_capacity();
}

/* Check a READ/WRITE range against the card capacity */
static bool msc_range_ok(uint32_t lba, uint32_t blocks) {
  if (!msc_ensure_capacity()) return false;
  uint32_t capacity = sd_card_sector_count();
  return blocks != 0 && lba < capacity && blocks <= capacity - lba;
}

/* ------------------------------------------------------------------------- */
/* BOT                                                                       */
/* ------------------------------------------------------------------------- */
static void msc_send_csw(USB_CORE_HANDLE *pdev, uint8_t status) {
  msc_csw.dSignature = BOT_CSW_SIGNATURE;
  msc_csw.bStatus = status;
  msc_state = BOT_IDLE;
  DCD_EP_Tx(pdev, MSC_IN_EP, (uint8_t *)&msc_csw, BOT_CSW_LENGTH);
  DCD_EP_PrepareRx(pdev, MSC_OUT_EP, (uint8_t *)&msc_cbw, BOT_CBW_LENGTH);
}

static void msc_bot_abort(USB_CORE_HANDLE *pdev) {
  if (msc_cbw.bmFlags == 0 && msc_cbw.dDataLength != 0 &&
      msc_status == BOT_STATE_NORMAL)
    DCD_EP_Stall(pdev, MSC_OUT_EP);
  DCD_EP_Stall(pdev, MSC_IN_EP);
  if (msc_status == BOT_STATE_ERROR)
    DCD_EP_PrepareRx(pdev, MSC_OUT_EP, (uint8_t *)&msc_cbw, BOT_CBW_LENGTH);
}

static void msc_bot_reset(USB_CORE_HANDLE *pdev) {
  usb_msc_event_reset();
  msc_status = BOT_STATE_RECOVERY;
  DCD_EP_Close(pdev, MSC_IN_EP);
  DCD_EP_Close(pdev, MSC_OUT_EP);
  DCD_EP_Open(pdev, MSC_IN_EP, MSC_MAX_PACKET, USB_EP_BULK);
  DCD_EP_Open(pdev, MSC_OUT_EP, MSC_MAX_PACKET, USB_EP_BULK);
  msc_csw.dDataResidue = 0;
  DCD_EP_PrepareRx(pdev, MSC_OUT_EP, (uint8_t *)&msc_cbw, BOT_CBW_LENGTH);
}

static void msc_bot_cpl_clr_feature(USB_CORE_HANDLE *pdev, uint8_t epnum) {
  if (msc_status == BOT_STATE_ERROR) {
    DCD_EP_Stall(pdev, MSC_IN_EP);
    msc_status = BOT_STATE_NORMAL;
  } else if ((epnum & 0x80) == 0x80 && msc_status != BOT_STATE_RECOVERY) {
    msc_send_csw(pdev, CSW_CMD_FAILED);
  }
}

/* Send a short response (INQUIRY, sense, capacity, ...) */
static void msc_send_data(USB_CORE_HANDLE *pdev, uint16_t len) {
  if (len > msc_cbw.dDataLength) len = (uint16_t)msc_cbw.dDataLength;
  msc_csw.dDataResidue -= len;
  msc_state = BOT_SEND_DATA;
  DCD_EP_Tx(pdev, MSC_IN_EP, MSC_BUFFER, len);
}

/* ------------------------------------------------------------------------- */
/* SCSI READ/WRITE                                                           */
/* ------------------------------------------------------------------------- */
static int8_t msc_read10_continue(USB_CORE_HANDLE *pdev) {
  uint32_t len = msc_remaining;
  if (len > MSC_MEDIA_PACKET) len = MSC_MEDIA_PACKET;

  if (disk_read(0, MSC_BUFFER, msc_lba, len / MSC_BLOCK_SIZE) != RES_OK) {
    msc_sense(HARDWARE_ERROR, UNRECOVERED_READ_ERROR);
    return -1;
  }

  DCD_EP_Tx(pdev, MSC_IN_EP, MSC_BUFFER, len);
  msc_lba += len / MSC_BLOCK_SIZE;
  msc_remaining -= len;
  msc_csw.dDataResidue -= len;
  msc_state = msc_remaining ? BOT_DATA_IN : BOT_LAST_DATA_IN;
  return 0;
}

static int8_t msc_read10_start(USB_CORE_HANDLE *pdev) {
  const uint8_t *cb = msc_cbw.CB;
  uint32_t lba = get_be32(&cb[2]);
  uint32_t blocks = get_be16(&cb[7]);

  if ((msc_cbw.bmFlags & 0x80) == 0) {
    msc_sense(ILLEGAL_REQUEST, INVALID_CDB);
    return -1;
  }
  if (!sd_card_is_ready()) {
    msc_sense(NOT_READY, MEDIUM_NOT_PRESENT);
    return -1;
  }
  if (!msc_range_ok(lba, blocks)) {
    msc_sense(ILLEGAL_REQUEST, ADDRESS_OUT_OF_RANGE);
    return -1;
  }
  if (msc_cbw.dDataLength != blocks * MSC_BLOCK_SIZE) {
    msc_sense(ILLEGAL_REQUEST, INVALID_CDB);
    return -1;
  }

  msc_lba = lba;
  msc_remaining = blocks * MSC_BLOCK_SIZE;
  msc_state = BOT_DATA_IN;
  return msc_read10_continue(pdev);
}

static int8_t msc_write10_continue(USB_CORE_HANDLE *pdev) {
  if (!msc_write_failed &&
      disk_write(0, MSC_BUFFER, msc_lba, msc_chunk / MSC_BLOCK_SIZE) != RES_OK)
    msc_write_failed = true;

  msc_lba += msc_chunk / MSC_BLOCK_SIZE;
  msc_remaining -= msc_chunk;
  msc_csw.dDataResidue -= msc_chunk;

  if (msc_remaining == 0) {
    /* Flush the card before reporting write completion. This is the
       conservative path used by the known-good FAT32 build; without it
       some hosts can see stale FAT/directory data during mount. */
    if (disk_ioctl(0, CTRL_SYNC, NULL) != RES_OK)
      msc_write_failed = true;
    msc_send_csw(pdev, msc_write_failed ? CSW_CMD_FAILED : CSW_CMD_PASSED);
  } else {
    msc_chunk = msc_remaining > MSC_MEDIA_PACKET ? MSC_MEDIA_PACKET
                                                 : msc_remaining;
    DCD_EP_PrepareRx(pdev, MSC_OUT_EP, MSC_BUFFER, msc_chunk);
  }
  return 0;
}

static int8_t msc_write10_start(USB_CORE_HANDLE *pdev) {
  const uint8_t *cb = msc_cbw.CB;
  uint32_t lba = get_be32(&cb[2]);
  uint32_t blocks = get_be16(&cb[7]);

  if (msc_cbw.bmFlags & 0x80) {
    msc_sense(ILLEGAL_REQUEST, INVALID_CDB);
    return -1;
  }
  if (!sd_card_is_ready()) {
    msc_sense(NOT_READY, MEDIUM_NOT_PRESENT);
    return -1;
  }
  if (!msc_range_ok(lba, blocks)) {
    msc_sense(ILLEGAL_REQUEST, ADDRESS_OUT_OF_RANGE);
    return -1;
  }
  if (msc_cbw.dDataLength != blocks * MSC_BLOCK_SIZE) {
    msc_sense(ILLEGAL_REQUEST, INVALID_CDB);
    return -1;
  }

  msc_lba = lba;
  msc_remaining = blocks * MSC_BLOCK_SIZE;
  msc_chunk = msc_remaining > MSC_MEDIA_PACKET ? MSC_MEDIA_PACKET
                                               : msc_remaining;
  msc_write_failed = false;
  msc_state = BOT_DATA_OUT;
  DCD_EP_PrepareRx(pdev, MSC_OUT_EP, MSC_BUFFER, msc_chunk);
  return 0;
}

/* ------------------------------------------------------------------------- */
/* SCSI command dispatch                                                     */
/* ------------------------------------------------------------------------- */
static int8_t msc_scsi_command(USB_CORE_HANDLE *pdev) {
  const uint8_t *cb = msc_cbw.CB;

  msc_send_len = 0;

  switch (cb[0]) {
  case SCSI_TEST_UNIT_READY:
    if (msc_cbw.dDataLength != 0) {
      msc_sense(ILLEGAL_REQUEST, INVALID_CDB);
      return -1;
    }
    if (!sd_card_is_ready()) {
      msc_sense(NOT_READY, MEDIUM_NOT_PRESENT);
      return -1;
    }
    return 0;

  case SCSI_REQUEST_SENSE: {
    uint16_t len = msc_cbw.CB[4] < 18 ? msc_cbw.CB[4] : 18;
    memset(MSC_BUFFER, 0, len);
    MSC_BUFFER[0] = 0x70;
    MSC_BUFFER[2] = msc_sense_key;
    MSC_BUFFER[7] = len > 8 ? len - 8 : 0;
    MSC_BUFFER[12] = msc_sense_asc;
    msc_sense_key = 0;
    msc_sense_asc = 0;
    msc_send_len = len;
    return 0;
  }

  case SCSI_INQUIRY:
    if (cb[1] & 0x01) {
      /* Only VPD page 0 (supported pages) is provided */
      if (cb[2] != 0x00) {
        msc_sense(ILLEGAL_REQUEST, INVALID_CDB);
        return -1;
      }
      uint16_t len = cb[4] < sizeof(msc_inquiry_page0)
                         ? cb[4] : sizeof(msc_inquiry_page0);
      memcpy(MSC_BUFFER, msc_inquiry_page0, len);
      msc_send_len = len;
      return 0;
    }
    {
      uint16_t len = cb[4] < sizeof(msc_inquiry)
                         ? cb[4] : sizeof(msc_inquiry);
      memcpy(MSC_BUFFER, msc_inquiry, len);
      msc_send_len = len;
      return 0;
    }

  case SCSI_MODE_SENSE6: {
    uint16_t len = cb[4] < sizeof(msc_mode_sense6) ? cb[4]
                                                   : sizeof(msc_mode_sense6);
    memcpy(MSC_BUFFER, msc_mode_sense6, len);
    msc_send_len = len;
    return 0;
  }

  case SCSI_MODE_SENSE10: {
    uint16_t alloc_len = get_be16(&cb[7]);
    uint16_t len = alloc_len < sizeof(msc_mode_sense10) ? alloc_len
                                                        : sizeof(msc_mode_sense10);
    memcpy(MSC_BUFFER, msc_mode_sense10, len);
    msc_send_len = len;
    return 0;
  }

  case SCSI_READ_CAPACITY10: {
    if (!sd_card_is_ready() || !msc_ensure_capacity()) {
      msc_sense(NOT_READY, MEDIUM_NOT_PRESENT);
      return -1;
    }
    uint32_t last = sd_card_sector_count() - 1;
    MSC_BUFFER[0] = (uint8_t)(last >> 24);
    MSC_BUFFER[1] = (uint8_t)(last >> 16);
    MSC_BUFFER[2] = (uint8_t)(last >>  8);
    MSC_BUFFER[3] = (uint8_t)(last);
    MSC_BUFFER[4] = 0;
    MSC_BUFFER[5] = 0;
    MSC_BUFFER[6] = MSC_BLOCK_SIZE >> 8;
    MSC_BUFFER[7] = (uint8_t)MSC_BLOCK_SIZE;
    msc_send_len = 8;
    return 0;
  }

  case SCSI_READ_FORMAT_CAPACITIES: {
    if (!sd_card_is_ready() || !msc_ensure_capacity()) {
      msc_sense(NOT_READY, MEDIUM_NOT_PRESENT);
      return -1;
    }
    uint32_t last = sd_card_sector_count() - 1;
    memset(MSC_BUFFER, 0, 12);
    MSC_BUFFER[3] = 0x08;
    MSC_BUFFER[4] = (uint8_t)(last >> 24);
    MSC_BUFFER[5] = (uint8_t)(last >> 16);
    MSC_BUFFER[6] = (uint8_t)(last >>  8);
    MSC_BUFFER[7] = (uint8_t)(last);
    MSC_BUFFER[8] = 0x02;
    MSC_BUFFER[9] = 0;
    MSC_BUFFER[10] = MSC_BLOCK_SIZE >> 8;
    MSC_BUFFER[11] = (uint8_t)MSC_BLOCK_SIZE;
    msc_send_len = 12;
    return 0;
  }

  case SCSI_READ10:
    return msc_read10_start(pdev);

  case SCSI_WRITE10:
    return msc_write10_start(pdev);

  case SCSI_VERIFY10: {
    uint32_t lba = get_be32(&cb[2]);
    uint32_t blocks = get_be16(&cb[7]);
    if ((cb[1] & 0x02) || (blocks && !msc_range_ok(lba, blocks))) {
      msc_sense(ILLEGAL_REQUEST, ADDRESS_OUT_OF_RANGE);
      return -1;
    }
    return 0;
  }

  case SCSI_SYNCHRONIZE_CACHE10: {
    uint32_t lba = get_be32(&cb[2]);
    uint32_t blocks = get_be16(&cb[7]);
    if (blocks && !msc_range_ok(lba, blocks)) {
      msc_sense(ILLEGAL_REQUEST, ADDRESS_OUT_OF_RANGE);
      return -1;
    }
    if (disk_ioctl(0, CTRL_SYNC, NULL) != RES_OK) {
      msc_sense(HARDWARE_ERROR, WRITE_FAULT);
      return -1;
    }
    return 0;
  }

  case SCSI_START_STOP_UNIT:
  case SCSI_ALLOW_MEDIUM_REMOVAL:
    return 0;

  default:
    msc_sense(ILLEGAL_REQUEST, INVALID_CDB);
    return -1;
  }
}

static void msc_bot_cbw_decode(USB_CORE_HANDLE *pdev) {
  msc_csw.dTag = msc_cbw.dTag;
  msc_csw.dDataResidue = msc_cbw.dDataLength;

  if (USBD_GetRxCount(pdev, MSC_OUT_EP) != BOT_CBW_LENGTH ||
      msc_cbw.dSignature != BOT_CBW_SIGNATURE ||
      msc_cbw.bLUN != 0 ||
      msc_cbw.bCBLength < 1 || msc_cbw.bCBLength > 16) {
    msc_sense(ILLEGAL_REQUEST, INVALID_CDB);
    msc_status = BOT_STATE_ERROR;
    msc_bot_abort(pdev);
    return;
  }

  msc_status = BOT_STATE_NORMAL;
  if (msc_scsi_command(pdev) < 0) {
    msc_bot_abort(pdev);
    return;
  }

  if (msc_state == BOT_IDLE) {
    if (msc_send_len)
      msc_send_data(pdev, msc_send_len);
    else
      msc_send_csw(pdev, CSW_CMD_PASSED);
  }
}

/* ------------------------------------------------------------------------- */
/* Class callbacks                                                           */
/* ------------------------------------------------------------------------- */
static uint8_t msc_init(void *pdev, uint8_t cfgidx) {
  (void)cfgidx;
  usb_msc_event_reset();
  DCD_PMA_Config(pdev, MSC_IN_EP, USB_SNG_BUF, BULK_IN_TX_ADDRESS);
  DCD_PMA_Config(pdev, MSC_OUT_EP, USB_SNG_BUF, BULK_OUT_RX_ADDRESS);
  DCD_EP_Open(pdev, MSC_IN_EP, MSC_MAX_PACKET, USB_EP_BULK);
  DCD_EP_Open(pdev, MSC_OUT_EP, MSC_MAX_PACKET, USB_EP_BULK);

  DCD_EP_PrepareRx(pdev, MSC_OUT_EP, (uint8_t *)&msc_cbw, BOT_CBW_LENGTH);
  return USBD_OK;
}

static uint8_t msc_deinit(void *pdev, uint8_t cfgidx) {
  (void)cfgidx;
  DCD_EP_Close(pdev, MSC_IN_EP);
  DCD_EP_Close(pdev, MSC_OUT_EP);
  usb_msc_event_reset();
  return USBD_OK;
}

static uint8_t msc_setup(void *pdev, USB_SETUP_REQ *req) {
  switch (req->bmRequest & USB_REQ_TYPE_MASK) {
  case USB_REQ_TYPE_CLASS:
    switch (req->bRequest) {
    case BOT_GET_MAX_LUN:
      if (req->wValue == 0 && req->wLength == 1 &&
          (req->bmRequest & 0x80)) {
        static uint8_t max_lun __attribute__((aligned(4))) = 0;
        USBD_CtlSendData(pdev, &max_lun, 1);
      } else {
        USBD_CtlError(pdev, req);
        return USBD_FAIL;
      }
      break;

    case BOT_RESET:
      if (req->wValue == 0 && req->wLength == 0 &&
          (req->bmRequest & 0x80) == 0) {
        msc_bot_reset(pdev);
      } else {
        USBD_CtlError(pdev, req);
        return USBD_FAIL;
      }
      break;

    default:
      USBD_CtlError(pdev, req);
      return USBD_FAIL;
    }
    break;

  case USB_REQ_TYPE_STANDARD:
    switch (req->bRequest) {
    case USB_REQ_GET_INTERFACE: {
      static uint8_t alt __attribute__((aligned(4))) = 0;
      USBD_CtlSendData(pdev, &alt, 1);
      break;
    }
    case USB_REQ_SET_INTERFACE:
      break;
    case USB_REQ_CLEAR_FEATURE:
      msc_bot_cpl_clr_feature(pdev, (uint8_t)req->wIndex);
      break;
    default:
      break;
    }
    break;

  default:
    break;
  }
  return USBD_OK;
}

static uint8_t msc_data_in(void *pdev, uint8_t epnum) {
  if (epnum != (MSC_IN_EP & 0x7F)) return USBD_OK;

  switch (msc_state) {
  case BOT_DATA_IN:
    if (msc_read10_continue(pdev) < 0) {
      msc_state = BOT_IDLE;
      msc_send_csw(pdev, CSW_CMD_FAILED);
    }
    break;
  case BOT_SEND_DATA:
  case BOT_LAST_DATA_IN:
    msc_send_csw(pdev, CSW_CMD_PASSED);
    break;
  default:
    break;
  }
  return USBD_OK;
}

static uint8_t msc_data_out(void *pdev, uint8_t epnum) {
  if (epnum != (MSC_OUT_EP & 0x7F)) return USBD_OK;

  switch (msc_state) {
  case BOT_IDLE:
    msc_bot_cbw_decode(pdev);
    break;
  case BOT_DATA_OUT:
    if (msc_write10_continue(pdev) < 0)
      msc_send_csw(pdev, CSW_CMD_FAILED);
    break;
  default:
    break;
  }
  return USBD_OK;
}

static uint8_t *msc_get_cfg_desc(uint8_t speed, uint16_t *length) {
  (void)speed;
  *length = sizeof(msc_cfg_desc);
  return (uint8_t *)msc_cfg_desc;
}

USBD_Class_cb_TypeDef USBD_MSC_cb = {
  msc_init,
  msc_deinit,
  msc_setup,
  NULL,                 /* EP0_TxSent */
  NULL,                 /* EP0_RxReady */
  msc_data_in,
  msc_data_out,
  NULL,                 /* SOF */
  msc_get_cfg_desc,
};

/* ------------------------------------------------------------------------- */
/* Public interface                                                          */
/* ------------------------------------------------------------------------- */
extern USB_CORE_HANDLE USB_Device_dev;

bool usb_msc_card_ready(void) {
  /* This runs before switching to MSC. Initialize the card only (no CSD
     capacity read, no data transfer); after MSC starts the host owns all
     card commands. */
  return disk_initialize(0) == 0;
}

void usb_msc_event_reset(void) {
  msc_state = BOT_IDLE;
  msc_status = BOT_STATE_NORMAL;
  msc_sense_key = 0;
  msc_sense_asc = 0;
  msc_send_len = 0;
  msc_lba = 0;
  msc_remaining = 0;
  msc_chunk = 0;
  msc_write_failed = false;
}

bool usb_msc_idle(void) {
  return msc_state == BOT_IDLE;
}

void usb_msc_start(void) {
  usb_msc_event_reset();
  usb_device_disconnect();
  /* Keep D+ released long enough for the host to see a clean disconnect
     before the MSC enumeration starts. */
  delayMilliseconds(500);
  usb_desc_set_msc(true);
  USBD_Init(&USB_Device_dev, &USR_desc, &USBD_MSC_cb, &USR_cb);
}

void usb_msc_stop(void) {
  usb_msc_event_reset();
  /* Leave the card untouched: only switch the USB function back to CDC. */
  usb_device_disconnect();
  /* Hold the disconnect so the host can drop the MSC device before the
     CDC device re-enumerates. */
  delayMilliseconds(500);
  /* usb_cdc_init() restores the CDC descriptors and reconnects */
  usb_cdc_init();
}

#endif /* __USE_SD_CARD__ */
