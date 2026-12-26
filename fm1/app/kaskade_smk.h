/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Kaskade auf dem M-VAVE SMK-37 Pro / Elite: was das Bedienfeld über das FM-1 hinaus hat.
 * Die Board-Schicht (raw/kaskade/full.c mit BOARD_SMK37) füllt kaskade_smk_input() einmal je
 * Bedienschritt; synth_ui.inc spielt damit Tasten, Pads und Räder und kaskade_ui.inc setzt Fader,
 * die Knöpfe K5–K8 (nächste Seite) und die Pad-Auswahl der Klänge um.
 * Nur mit -DKASKADE_SMK=1 übersetzt: FM-1, Web und VIBE bleiben unverändert. */
#pragma once
#include <stdint.h>

enum {
    KSMK_KEYS = 37,               /* Tastatur: Taste 0 = C, Taste 5 = F3 (die tiefste FM-1-Taste) */
    KSMK_PADS = 16,               /* Pads: 0..7 untere Reihe, 8..15 obere Reihe, je von links */
    KSMK_NOTES = KSMK_KEYS + KSMK_PADS
};

struct kaskade_smk_input {
    uint64_t down;                /* Bit k < 37: Taste k gehalten; Bit 37 + p: Pad p spielt (Notenmodus) */
    uint8_t vel[KSMK_NOTES];      /* Anschlag 1..127 des letzten Drucks */
    int16_t bend;                 /* Pitch-Rad -8192..8191 (0 in Ruhe) */
    uint8_t mod;                  /* Mod-Rad 0..127 */
    uint8_t sustain;              /* Pedal gedrückt */
    uint8_t fader[4];             /* 0..127 */
    uint8_t fader_bank;           /* FADER BANK: 0 = Filter/Pegel, 1 = Amp-Hüllkurve */
    uint8_t fader_moved;          /* Bit i: Fader i hat sich seit dem letzten Aufruf bewegt */
    uint8_t picking;              /* PATCH gehalten: Pads wählen Kategorie und Klang */
    uint8_t knob_nav;             /* (nicht mehr benutzt: K5–K8 sind fest Seite, Preset, Stimme, MASTER) */
    uint8_t help;                 /* Bit 0: KNOB BANK gedrückt, Bit 1: FADER BANK gedrückt (Belegung anzeigen) */
    uint16_t pick;                /* Pads, die seit dem letzten Aufruf zur Auswahl getippt wurden */
    int16_t next[4];              /* (nicht mehr benutzt, immer 0) */
};
/* Board: Zustand holen (Drehschritte, Fader-Bewegung und Auswahl-Tipps werden dabei verbraucht) */
void kaskade_smk_input(struct kaskade_smk_input *in);
/* Board: Farbe eines Pads (0..15 wie oben), 0..255 je Kanal */
void kaskade_smk_pad(unsigned pad, unsigned r, unsigned g, unsigned b);
