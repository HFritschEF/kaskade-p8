/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Ausbaustufe der Kaskade-Engine auf dem FM-1 (Programmspeicher ist knapp).
 * KASKADE_MULTI_LAYERS: 6 = Multi mit 6 Stimmen-Klängen, 4 = Multi mit 4, 0 = kein Multi-Modus.
 * KASKADE_USER_SLOTS: eigene Speicherplätze (Seite USER), 0 = keine. */
#ifndef KASKADE_CONFIG_H
#define KASKADE_CONFIG_H
#ifndef KASKADE_MULTI_LAYERS
#define KASKADE_MULTI_LAYERS 6
#endif
#ifndef KASKADE_USER_SLOTS
#define KASKADE_USER_SLOTS 5
#endif
#endif
