/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Kaskade-Ausgabe (2026-12): Statt der 128 Original-V15-Stimmen gibt es eine eingebaute
 * DX7-Init-Stimme (Programmspeicher für Kaskade). Eigene Bänke aus der Workbench
 * (DX7-Bibliothek) haben Vorrang und füllen die Programme 1–128. */
#include "fm_patch.h"
#include <string.h>
#include "kaskade_config.h"
#if KASKADE_KEEP_DX7

static uint8_t factory_raw[128];
static unsigned factory_ready;
/* Wird beim Start aus der Steuerung aufgerufen (fm_library.c), bevor Audio läuft. */
static FM1_DSP_CODE void factory_init(void)
{
    if (factory_ready) return;
    uint8_t p[156];
    memset(p, 0, sizeof p);
    for (unsigned op = 0; op < 6; ++op) {
        uint8_t *o = p + op * 21;
        o[0] = o[1] = o[2] = o[3] = 99; o[4] = o[5] = o[6] = 99;   /* Raten, Level 1–3 */
        o[16] = op == 5 ? 99 : 0;                                    /* nur Operator 1 hörbar */
        o[18] = 1; o[20] = 7;                                        /* Grobstimmung 1, Detune Mitte */
    }
    for (unsigned i = 0; i < 4; ++i) { p[126 + i] = 99; p[130 + i] = 50; }
    p[136] = 1; p[137] = 35; p[141] = 1; p[143] = 3; p[144] = 24;
    memcpy(p + 145, "INIT VOICE", 10); p[155] = 63;
    groove_fm_pack(factory_raw, p);
    factory_ready = 1;
}
FM1_DSP_CODE const uint8_t *groove_fm_factory_raw(unsigned program)
{
    (void)program;
    factory_init();
    return factory_raw;
}
FM1_DSP_CODE void groove_fm_factory(uint8_t p[156], unsigned program)
{
    groove_fm_unpack(p,groove_fm_factory_raw(program));
}
#endif
