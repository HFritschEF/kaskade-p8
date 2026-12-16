/* SPDX-License-Identifier: GPL-3.0-only */
/* Kaskade Raw: die Roh-Toolchain hat keine libc; die Funktionen liefert firmware/libc.c bzw. app.c. */
#pragma once
#include <stddef.h>
void *memset(void *d, int c, unsigned n);
void *memcpy(void *d, const void *s, unsigned n);
int memcmp(const void *a, const void *b, unsigned n);
unsigned strlen(const char *s);
