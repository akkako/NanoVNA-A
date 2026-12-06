/*
 * Packed CJK/ASCII font runtime for NanoVNA-A.
 *
 * Glyphs are stored as continuous 1bpp bitstreams (row-major, MSB first,
 * each glyph byte-aligned).  Control codes 0x16..0x1F are mapped to a shared
 * 10px legacy symbol table so existing S_xxx macros keep working.
 */
#pragma once

#include <stdint.h>
#include "fonts/vna_fonts.h"

/* Font ids used by lcd_set_font()/cell_set_font() */
enum {
  FONT_5X7 = 0,     /* legacy 7px font: status/grid + 3-line cal RANGE */
  FONT_10PX,        /* Fusion Pixel 10px, ASCII only (cal status panel) */
  FONT_12PX         /* Fusion Pixel 12px, CJK + ASCII */
};

#define FONT_SMALL FONT_10PX
#define FONT_NORMAL FONT_12PX

uint32_t font_utf8_next(const char **s);
uint16_t font_cp_width(const vna_font_t *f, uint32_t cp);

/*
 * Return glyph geometry and a pointer used by font_row_bits():
 *   packed fonts: base bitmap pointer (glyph offset is resolved per row)
 *   legacy 0x16..0x1F: points to legacy_symbol_bits[cp-0x16]
 * Returns NULL if the codepoint is not present.
 */
const uint8_t *font_glyph_info(const vna_font_t *f, uint32_t cp,
                               uint8_t *width, uint8_t *height, uint8_t *y_offset);

/* One glyph row, MSB = leftmost pixel, aligned to bit15. */
uint16_t font_row_bits(const vna_font_t *f, uint32_t cp, uint8_t row);

static inline int font_line_height(const vna_font_t *f) {
  return f->line_height;
}
