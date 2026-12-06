/*
 * Formatted output helpers for NanoVNA-A.
 * This is a customized version of the ChibiOS chprintf module, now
 * self contained and independent from the ChibiOS HAL.
 */
#ifndef VNA_PRINTF_H
#define VNA_PRINTF_H

#include <stdarg.h>
#include <stddef.h>
#include "bsp.h"

#ifdef __cplusplus
extern "C" {
#endif
  int vna_vprintf(stream_t *s, const char *fmt, va_list ap);
#ifdef __cplusplus
}
#endif

int plot_printf(char *str, int size, const char *fmt, ...);

/* Smallest float support used by the LCD/plot formatters */
#define CHPRINTF_USE_FLOAT      TRUE

#endif /* VNA_PRINTF_H */
