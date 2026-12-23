/* SPDX-License-Identifier: GPL-3.0-only */
/* (vor fm1_flash.h einbinden: FL_RANGE_OK) */
/* Kaskade auf dem SMK-37: wo der Speicherplan von fm1/app (instrument.h) im Flash liegt. Nur Makros und eine
 * Funktion, damit der Host-Test (tests/smk_flash.c) dieselbe Abbildung prüft wie die Firmware. */
#pragma once
#include <stdint.h>
#define SMK_P_LOW   0x9D000u        /* [0, 0x11000): Projekte und Einstellungen */
#define SMK_P_KASK  0xAE000u        /* Kaskade-Klänge, Bibliothek, Stimmung (8 Sektoren) */
#define SMK_P_TAG   0xB6000u        /* Besitzmarke: ohne sie sind die Bereiche noch die der M-VAVE-Firmware */
#define SMK_P_END   0xB7000u
#define SMK_P_FACT  0xC2000u        /* 17 Sektoren Werkskopien */
#define SMK_P_FEND  0xD3000u
#define FL_RANGE_OK(off,n) (FL_IN(off, n, SMK_P_LOW, SMK_P_END) || FL_IN(off, n, SMK_P_FACT, SMK_P_FEND) || FL_STOCKTAG_OK(off, n))
#include "fm1_flash_map.h"
#include "instrument.h"

enum { V_LOW_END = 0x11000 };
_Static_assert(SMK_P_LOW + V_LOW_END == SMK_P_KASK && SMK_P_KASK + (GROOVE_FLASH_BYTES - GROOVE_KASKADE_OFFSET) == SMK_P_TAG &&
               SMK_P_FACT + (GROOVE_KASKADE_OFFSET - GROOVE_KASKADE_FACTORY_OFFSET) == SMK_P_FEND, "SMK-Flash-Plan");
static int smk_vmap(uint32_t off, uint32_t *phys)
{
    if (off < V_LOW_END) { *phys = SMK_P_LOW + off; return 0; }
    if (off >= GROOVE_KASKADE_OFFSET && off < GROOVE_FLASH_BYTES) { *phys = SMK_P_KASK + (off - GROOVE_KASKADE_OFFSET); return 0; }
    if (off >= GROOVE_KASKADE_FACTORY_OFFSET && off < GROOVE_KASKADE_OFFSET) { *phys = SMK_P_FACT + (off - GROOVE_KASKADE_FACTORY_OFFSET); return 0; }
    return -1;
}

