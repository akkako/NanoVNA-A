/*
 * Packed CJK/ASCII font runtime for NanoVNA-A.
 */
#include "font.h"

uint32_t font_utf8_next(const char **s) {
  const uint8_t *p = (const uint8_t *)*s;
  uint8_t c = *p++;
  uint32_t cp;
  int n;
  if (c < 0x80) {
    *s = (const char *)p;
    return c;
  }
  if ((c & 0xE0) == 0xC0)      { cp = c & 0x1F; n = 1; }
  else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 2; }
  else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 3; }
  else {
    *s = (const char *)p;
    return 0xFFFD;
  }
  while (n--) {
    if ((*p & 0xC0) != 0x80) {   /* truncated / invalid sequence */
      *s = (const char *)p;
      return 0xFFFD;
    }
    cp = (cp << 6) | (*p++ & 0x3F);
  }
  *s = (const char *)p;
  return cp;
}

static int font_cjk_index(const vna_font_t *f, uint32_t cp) {
  int lo = 0, hi = f->cjk_count - 1;
  while (lo <= hi) {
    int mid = (lo + hi) >> 1;
    uint16_t v = f->cjk_cp[mid];
    if (v == cp) return mid;
    if (v < cp) lo = mid + 1;
    else        hi = mid - 1;
  }
  return -1;
}

uint16_t font_cp_width(const vna_font_t *f, uint32_t cp) {
  if (cp >= 0x16 && cp <= 0x1F) return legacy_symbol_width[cp - 0x16];
  if (cp >= VNA_FONT_ASCII_FIRST && cp < VNA_FONT_ASCII_FIRST + VNA_FONT_ASCII_COUNT)
    return f->ascii_w;
  if (font_cjk_index(f, cp) >= 0) return f->cjk_w;
  return 0;
}

const uint8_t *font_glyph_info(const vna_font_t *f, uint32_t cp,
                               uint8_t *width, uint8_t *height, uint8_t *y_offset) {
  if (cp >= 0x16 && cp <= 0x1F) {
    *width = legacy_symbol_width[cp - 0x16];
    *height = 10;
    *y_offset = f->height > 10 ? f->height - 10 : 0;
    return legacy_symbol_bits[cp - 0x16];
  }
  *y_offset = 0;
  *height = f->height;
  if (cp >= VNA_FONT_ASCII_FIRST && cp < VNA_FONT_ASCII_FIRST + VNA_FONT_ASCII_COUNT) {
    *width = f->ascii_w;
    return f->bitmap + (cp - VNA_FONT_ASCII_FIRST) * f->ascii_bytes;
  }
  int idx = font_cjk_index(f, cp);
  if (idx >= 0) {
    *width = f->cjk_w;
    return f->bitmap + VNA_FONT_ASCII_COUNT * f->ascii_bytes + idx * f->cjk_bytes;
  }
  return 0;
}

uint16_t font_row_bits(const vna_font_t *f, uint32_t cp, uint8_t row) {
  uint8_t w, h, yoff;
  const uint8_t *base = font_glyph_info(f, cp, &w, &h, &yoff);
  if (!base || row >= h) return 0;

  if (cp >= 0x16 && cp <= 0x1F) {
    /* legacy symbols: one byte per row, MSB left */
    return (uint16_t)base[row] << 8;
  }
  /* packed glyph: bit offset row*w */
  uint32_t bit = (uint32_t)row * w;
  const uint8_t *p = base + (bit >> 3);
  uint32_t v = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
  uint32_t shift = 24 - (bit & 7) - w;
  uint32_t bits = (v >> shift) & ((1U << w) - 1);
  return (uint16_t)(bits << (16 - w));
}
