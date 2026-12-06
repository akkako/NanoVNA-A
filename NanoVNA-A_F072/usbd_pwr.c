/*
 * USB suspend / resume handling (minimal, no low power modes)
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 */
#include "usbd_pwr.h"
#include "usb_dcd_int.h"

static struct {
  __IO RESUME_STATE eState;
  __IO uint8_t bESOFcnt;
} ResumeS;

static __IO uint32_t remotewakeupon = 0;

void Suspend(void) {
  uint16_t wCNTR = _GetCNTR();
  wCNTR |= CNTR_FSUSP;
  _SetCNTR(wCNTR);
  wCNTR = _GetCNTR();
  wCNTR |= CNTR_LPMODE;
  _SetCNTR(wCNTR);
}

void Resume_Init(void) {
  uint16_t wCNTR = _GetCNTR();
  wCNTR &= ~CNTR_LPMODE;
  _SetCNTR(wCNTR);
  _SetCNTR(IMR_MSK);
}

void Resume(RESUME_STATE eResumeSetVal) {
  uint16_t wCNTR;

  if (eResumeSetVal != RESUME_ESOF)
    ResumeS.eState = eResumeSetVal;
  switch (ResumeS.eState) {
    case RESUME_EXTERNAL:
      if (remotewakeupon == 0) {
        Resume_Init();
        ResumeS.eState = RESUME_OFF;
      } else {
        ResumeS.eState = RESUME_ON;
      }
      break;
    case RESUME_INTERNAL:
      Resume_Init();
      ResumeS.eState = RESUME_START;
      remotewakeupon = 1;
      break;
    case RESUME_LATER:
      ResumeS.bESOFcnt = 2;
      ResumeS.eState = RESUME_WAIT;
      break;
    case RESUME_WAIT:
      ResumeS.bESOFcnt--;
      if (ResumeS.bESOFcnt == 0)
        ResumeS.eState = RESUME_START;
      break;
    case RESUME_START:
      wCNTR = _GetCNTR();
      wCNTR |= CNTR_RESUME;
      _SetCNTR(wCNTR);
      ResumeS.eState = RESUME_ON;
      ResumeS.bESOFcnt = 10;
      break;
    case RESUME_ON:
      ResumeS.bESOFcnt--;
      if (ResumeS.bESOFcnt == 0) {
        wCNTR = _GetCNTR();
        wCNTR &= ~CNTR_RESUME;
        _SetCNTR(wCNTR);
        ResumeS.eState = RESUME_OFF;
        remotewakeupon = 0;
      }
      break;
    case RESUME_OFF:
    case RESUME_ESOF:
    default:
      ResumeS.eState = RESUME_OFF;
      break;
  }
}

void Leave_LowPowerMode(void) {
}
