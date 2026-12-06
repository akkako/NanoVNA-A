/*
 * Copyright (c) 2019-2020, Dmitry (DiSlord) dislordlive@gmail.com
 * Based on TAKAHASHI Tomohiro (TTRFTECH) edy555@gmail.com
 * All rights reserved.
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 *
 * The software is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with GNU Radio; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street,
 * Boston, MA 02110-1301, USA.
 */

#define FLASH_ERR_FLAGS (FLASH_SR_PGERR | FLASH_SR_WRPERR)

static bool flash_wait_for_last_operation(void)
{
  while (FLASH->SR & FLASH_SR_BSY) {
    //WWDG->CR = WWDG_CR_T;
  }
  uint32_t err = FLASH->SR & FLASH_ERR_FLAGS;
  if (err) {
    FLASH->SR = err;        // clear error flags
    return false;
  }
  return true;
}

static bool flash_erase_page0(uint32_t page_address)
{
  if (!flash_wait_for_last_operation()) return false;
  FLASH->CR |= FLASH_CR_PER;
  FLASH->AR = page_address;
  FLASH->CR |= FLASH_CR_STRT;
  bool ok = flash_wait_for_last_operation();
  FLASH->CR &= ~FLASH_CR_PER;
  return ok;
}

static inline void flash_unlock(void)
{
  // unlock sequence
  FLASH->KEYR = FLASH_KEY1;
  FLASH->KEYR = FLASH_KEY2;
}

bool flash_erase_pages(uint32_t page_address, uint32_t size)
{
  // Unlock for erase
  flash_unlock();
  FLASH->SR = FLASH_SR_EOP | FLASH_ERR_FLAGS;
  // erase flash pages
  size+=page_address;
  for (; page_address < size; page_address+=FLASH_PAGESIZE)
    if (!flash_erase_page0(page_address))
      return false;
  return true;
}

bool flash_program_half_word_buffer(uint16_t* dst, uint16_t *data, uint16_t size)
{
  uint32_t i;
  // unlock, and erase flash pages for buffer (aligned to FLASH_PAGESIZE)
  if (!flash_erase_pages((uint32_t)dst, size))
    return false;
  // Save buffer
  __IO uint16_t* p = dst;
  for (i = 0; i < size/sizeof(uint16_t); i++){
    if (!flash_wait_for_last_operation())
      return false;
    FLASH->CR |= FLASH_CR_PG;
    p[i] = data[i];
    if (!flash_wait_for_last_operation()) {
      FLASH->CR &= ~FLASH_CR_PG;
      return false;
    }
    FLASH->CR &= ~FLASH_CR_PG;
  }
  return true;
}
