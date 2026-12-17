/* SPDX-License-Identifier: GPL-3.0-only */
/* Kaskade Raw: Speicheraufteilung. Kaskade-Sektoren liegen im Projektbereich
 * 0x99000..0xab000, den MC-1 für Eigenes freigibt (siehe FL_RANGE_OK in app.c).
 * Adressen hier sind relativ zu GROOVE_BASE; fm1_flash_* rechnet sie um. */
#pragma once
enum { GROOVE_TRACKS = 8, GROOVE_PROJECT_SLOTS = 16 };
enum { GROOVE_KASKADE_FACTORY_OFFSET = 0x0000, /* 17 Sektoren: geänderte Werk-Presets */
       GROOVE_KASKADE_OFFSET = 0x11000,        /* 3 Sektoren: Projekte + eigene Klänge */
       GROOVE_LIBRARY_OFFSET = 0x11000,        /* nur Mess-App: Werk-Kopien über 136 teilen sich hier den Platz */
       GROOVE_FLASH_BYTES = 0x14000 };          /* 80 KB … passt nicht ganz: siehe app.c */
#include <stdint.h>
uint32_t groove_crc32(uint32_t crc, const void *data, unsigned bytes);
