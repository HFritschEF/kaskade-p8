/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Kaskade-Ausgabe (2026-12): Statt der 128 Original-V15-Stimmen (10 KB Programmspeicher)
 * dienen die 16 Demo-Stimmen aus presets.c als eingebaute DX7-Klänge; die Programme
 * 1–128 wiederholen sie. Eigene Bänke aus der Workbench (DX7-Bibliothek) haben Vorrang. */
#include "fm_patch.h"

void groove_fm_demo_voice(uint8_t p[156], unsigned tone);
enum { FACTORY_VOICES = FM1_FM_FACTORY_PROGRAMS };
static uint8_t factory_raw[FACTORY_VOICES*128];
static unsigned factory_ready;
/* Wird beim Start aus der Steuerung aufgerufen (fm_library.c), bevor Audio läuft. */
static FM1_DSP_CODE void factory_init(void)
{
    if (factory_ready) return;
    uint8_t p[156];
    for (unsigned i=0;i<FACTORY_VOICES;++i) { groove_fm_demo_voice(p,i); groove_fm_pack(factory_raw+i*128,p); }
    factory_ready=1;
}
FM1_DSP_CODE const uint8_t *groove_fm_factory_raw(unsigned program)
{
    factory_init();
    return factory_raw+(program%FACTORY_VOICES)*128;
}
FM1_DSP_CODE void groove_fm_factory(uint8_t p[156], unsigned program)
{
    groove_fm_unpack(p,groove_fm_factory_raw(program));
}
