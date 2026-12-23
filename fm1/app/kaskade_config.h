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
#define KASKADE_USER_SLOTS 6
#endif
/* KASKADE_SYNTH: 1 = der FM-1 ist nur Kaskade (keine Groovebox-Spuren, Seiten, Sequencer) */
/* KASKADE_SMK: 1 = Bedienfeld des M-VAVE SMK-37 (37 Tasten mit Anschlag, Pads, Fader, Räder; kaskade_smk.h) */
#ifndef KASKADE_SMK
#define KASKADE_SMK 0
#endif
#ifndef KASKADE_SYNTH
#define KASKADE_SYNTH 1
#endif
/* KASKADE_KEEP_DX7: 0 = DX7 ausgeblendet (Bibliothek, Editor), Platz für Kaskade */
#ifndef KASKADE_KEEP_DX7
#define KASKADE_KEEP_DX7 0
#endif
#endif
