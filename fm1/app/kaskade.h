/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Kaskade P8 für den FM-1: Moog/Prophet-Hybrid als zusätzlicher Spur-Klang.
 * Bis zu 6 Stimmen; im Multi-Modus spielt jede Stimme ihr eigenes Programm.
 * Die Klangerzeugung läuft im Audio-Interrupt nach der Instrument-Engine und
 * addiert ihr Signal (Q23) vor Master-Lautstärke und USB/Bluetooth-Mix. */
#ifndef KASKADE_H
#define KASKADE_H
#include "fm1.h"
#include "fm1_param.h"
#include "kaskade_config.h"
#define KASKADE_HAS_MULTI (KASKADE_MULTI_LAYERS > 0)

/* Stimmenzahl: FM1 Open und VIBE 6; Kaskade Raw (zwei Kerne) 12 */
#ifndef KASKADE_VOICES_N
#define KASKADE_VOICES_N 6
#endif
enum { KASKADE_VOICES = KASKADE_VOICES_N, KASKADE_LAYERS = KASKADE_HAS_MULTI ? KASKADE_MULTI_LAYERS : 1, KASKADE_NONE = 255 };
/* Parameter einer Stimmen-Ebene (Layer), als Reglerstellung 0..max. */
enum {
    KL_O1OCT, KL_O1WAVE, KL_O2OCT, KL_O2FREQ, KL_O2FINE, KL_O2WAVE, KL_SYNC,
    KL_M1, KL_MSUB, KL_M2, KL_MNOISE, KL_MFB,
    KL_CUT, KL_RES, KL_DRIVE, KL_SLOPE, KL_KBD, KL_FEG, KL_HCUT,
    KL_FA, KL_FD, KL_FS, KL_FR, KL_AA, KL_AD, KL_AS, KL_AR,
    KL_LWAVE, KL_LRATE, KL_LPITCH, KL_LFILT, KL_LPWM,
    KL_GLIDE, KL_ANALOG, KL_VEL, KL_PMFE, KL_PMO2, KL_PMDEST, KL_LEVEL,
    KL_COUNT_V1,                                      /* so viele hatten Speicherstände bis Dezember 2026 */
    KL_O3OCT = KL_COUNT_V1, KL_O3WAVE, KL_O3TUNE, KL_M3,   /* dritter Oszillator (neu, am Ende: alte Presets bleiben gültig) */
    KL_COUNT
};
/* Parameter für das ganze Instrument. */
enum {
    KG_MODE, KG_MVOICES /* Stimmenzahl 4/5/6 (auch Poly/Unison) */, KG_UDET, KG_DIST, KG_SPREAD, KG_FX, KG_FXMIX, KG_FXRATE, KG_FXDEPTH,
    KG_VOLUME, KG_BEND, KG_DLYMIX, KG_DLYDIV, KG_DLYFB,
    KG_COUNT_V2,                      /* bis B5 gespeicherte Klänge endeten hier */
    KG_RVMIX = KG_COUNT_V2, KG_RVDEC, /* Hall (B6) */
    KG_COUNT
};
enum { KASKADE_POLY, KASKADE_MONO, KASKADE_UNISON, KASKADE_MULTI };

struct kaskade_patch {
    uint8_t g[KG_COUNT];
    uint8_t l[KASKADE_LAYERS][KL_COUNT];
    char name[12];      /* Leerzeichen-aufgefüllt, ohne Abschluss */
    uint8_t layer_preset[KASKADE_LAYERS]; /* zuletzt geladenes Werk-Preset je Stimme, 255 = keins */
    /* Arpeggiator-Rhythmus wie beim microKORG: Länge 1–8, Bit n = Schritt n+1 spielt.
     * Am Ende, damit ältere Speicherstände (dort Füllbytes 0xff) gültig bleiben. */
    uint8_t arp_len, arp_steps;
};

/* ---- Steuerung (Control-Task) ---- */
void kaskade_init(void);
void synth_loop_midi(uint8_t status, uint8_t note, uint8_t vel);   /* Synth-Modus: Phrasen-Recorder */
const fm1_param_t *kaskade_layer_param(unsigned p);
const fm1_param_t *kaskade_global_param(unsigned p);
const struct kaskade_patch *kaskade_patch_get(void);
void kaskade_patch_set(const struct kaskade_patch *p);
/* gespeicherten Klang lesen, auch ältere Formate (bytes = gelesene Länge); 0 = ok */
int kaskade_patch_import(struct kaskade_patch *d, const void *buf, int bytes);
/* layer < 0: alle Stimmen-Ebenen */
void kaskade_layer_edit(int layer, unsigned p, int delta);
void kaskade_layer_value(int layer, unsigned p, unsigned value);
void kaskade_global_edit(unsigned p, int delta);

/* Werk-Presets */
unsigned kaskade_preset_count(void);
unsigned kaskade_category_count(void);
const char *kaskade_category_name(unsigned c);
unsigned kaskade_category_first(unsigned c);  /* Index des ersten Presets */
unsigned kaskade_category_size(unsigned c);
const char *kaskade_preset_name(unsigned i);
unsigned kaskade_preset_category(unsigned i);
/* Drum-Kits (OSC1 WAV 61..80): Name von Kit 1..20 */
const char *kaskade_kit_name(unsigned kit);
unsigned kaskade_kit_count(void);
/* layer < 0: ganzes Instrument (Multi-Modus bleibt erhalten) */
void kaskade_preset_load(unsigned i, int layer);

/* Spur, auf der Kaskade spielt (0..7) oder KASKADE_NONE. */
FM1_AUDIO_CODE unsigned kaskade_track(void);
void kaskade_track_set(unsigned track);
void kaskade_mute(unsigned muted);
void kaskade_tempo(unsigned bpm);   /* Tempo für das Delay (Control-Task) */
/* Live-Noten und MIDI für die Kaskade-Spur (Control- oder Routing-Task). */
void kaskade_post(unsigned lane, const uint8_t *m, size_t n); /* lane 0 Control, 1 MIDI-Routing */
unsigned kaskade_active_mask(void);

/* ---- Audio-Interrupt ---- */
FM1_AUDIO_CODE void kaskade_note(unsigned note, unsigned velocity);
/* Noten vom Arpeggiator: laufen durch das Rhythmusmuster (Pausen-Schritte bleiben stumm) */
FM1_AUDIO_CODE void kaskade_arp_note(unsigned note, unsigned velocity);
void kaskade_arp_rhythm(unsigned len, unsigned steps);   /* Control-Task: Muster setzen */
void kaskade_arp_restart(void);                          /* Control-Task: nächste Note ist Schritt 1 */
unsigned kaskade_arp_position(void);                     /* zuletzt gespielter Schritt 0..7 */
/* Loopstation (Synth-Modus, Control-Task): 4 Spuren = Klangebenen 0–3 */
void kaskade_route(unsigned on, unsigned live_layer);   /* an: Tasten/Arp/MIDI spielen live_layer */
unsigned kaskade_routed(void);
void kaskade_loop_note(unsigned layer, unsigned note, unsigned vel);   /* vel 0 = loslassen */
int kaskade_arp_take(unsigned *note, unsigned *vel);    /* gespielte Arp-Noten für die Aufnahme */
/* Zweiter Prozessorkern (dualcore.c): solange gesetzt, rechnet er einen Teil der Stimmen */
extern int (*volatile kaskade_core2)(void (*fn)(uint32_t), uint32_t arg);   /* 1 = Auftrag angenommen */
extern int (*volatile kaskade_core2_wait)(void);                            /* 0 = fertig, sonst ausgefallen */
FM1_AUDIO_CODE void kaskade_job2(uint32_t voices);
FM1_AUDIO_CODE void kaskade_render_add(int32_t *output);

/* ---- Speicher je Projektplatz (Control-Task, Flash) ---- */
int kaskade_store(unsigned slot);
int kaskade_load(unsigned slot);   /* 0 geladen, 1 kein Eintrag (Werkzustand), <0 Fehler */
/* Eigene Klänge 0..KASKADE_USER_SLOTS-1: ganzer Klang, unabhängig vom Projekt */
int kaskade_user_store(unsigned n);
int kaskade_user_load(unsigned n);   /* 0 geladen, 1 leer, <0 Fehler */
/* Werk-Preset der Stimme (layer < 0: Ebene 0) mit dem aktuellen Klang überschreiben / zurücksetzen.
 * 0 ok, 1 kein Werk-Preset geladen, <0 Fehler */
int kaskade_factory_store(int layer);
int kaskade_factory_reset(int layer);
unsigned kaskade_overload(void);
/* Kaskade Raw: Rechenzeit des letzten Audio-Blocks melden (aus dem Interrupt); aktuelle Stimmen-Obergrenze */
void kaskade_cpu_report(unsigned us, unsigned budget);
/* Kaskade Raw: aktuellen Klang nach Änderungen sichern (Hauptschleife, ms); beim Start zurückgeholt */
void kaskade_autosave_tick(uint32_t now_ms);
unsigned kaskade_voice_limit(void);
unsigned kaskade_voice_count(unsigned g);   /* Wert von KG_MVOICES -> Stimmen */
/* Anzeige: Wert v von Parameter p (< 64 Ebene, >= 64 global) als Text, gibt die Einheit zurück */
const char *kaskade_format(unsigned p, unsigned v, char out[12]);   /* Überlast: Stimmen reduzieren, neue Zahl */
#endif
