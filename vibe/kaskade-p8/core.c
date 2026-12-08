/* SPDX-License-Identifier: GPL-3.0-only */
/* Die Klangerzeugung ist dieselbe Datei wie in der FM-1-Firmware (fm1/app/kaskade.c),
 * hier mit variabler Abtastrate, allen 130 Presets und ohne FM-1-Flash-Speicher. */
#define KASKADE_VIBE 1
#define FM1_HOST_TEST 1
#include "../../fm1/app/kaskade.c"
