/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "instrument.h"
#include "fm_patch.h"
#include <string.h>


/* Kaskade-Ausgabe (2026-12): Programmspeicher für Kaskade freigemacht.
 * Die 16 Demo-Projekte und Demo-DX7-Stimmen von FM1 Open sind entfernt. */
/* Werksplätze: leere Projekte (8 PSG-Spuren) */
const char *groove_factory_name(unsigned index)
{
    static char name[13];
    if (index >= GROOVE_FACTORY_PROJECTS) return NULL;
    memcpy(name, "INIT ", 5);
    name[5] = (char)(index >= 9 ? '1' : '0' + index + 1);
    name[6] = index >= 9 ? (char)('0' + index - 9) : 0; name[7] = 0;
    return name;
}
int groove_factory_build(unsigned index, struct groove_project *p)
{
    if (!p || index >= GROOVE_FACTORY_PROJECTS) return GROOVE_PROJECT_INVALID;
    memset(p, 0, sizeof *p);
    const char *name = groove_factory_name(index);
    memset(p->name, ' ', sizeof p->name); memcpy(p->name, name, strlen(name));
    p->tempo = 120;
    p->effects[0] = 64; p->effects[1] = 40; p->effects[2] = 40; p->effects[3] = 64;
    groove_sequence_defaults(&p->sequence);
    groove_project_arp_defaults(p);
    for (unsigned t = 0; t < GROOVE_TRACKS; ++t) {
        struct groove_preset *q = &p->preset[t];
        q->type = GROOVE_PSG; q->volume = 100; q->modified = 1; q->controls.envelope[2] = 100;
        q->program = q->data[0] = 0; q->data[1] = 16; q->data[2] = 24; q->data[3] = 38;
    }
    return groove_project_valid(p) ? 0 : GROOVE_PROJECT_INVALID;
}
