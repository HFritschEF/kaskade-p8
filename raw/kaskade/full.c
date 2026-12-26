/* SPDX-License-Identifier: GPL-3.0-only
 * Kaskade Raw (volle Version): die ganze Kaskade-Firmware aus FM1 Open (fm1/app: Oberfläche,
 * Projekte, Arpeggiator, Loopstation, MIDI) läuft hier ohne das M-VAVE-SDK. Was das SDK
 * sonst liefert, kommt aus zwei Quellen:
 *   - die Instrument-Engine (Sequencer, Arpeggiator, MIDI, Spuren) aus fm1/web/engine, mit der
 *     FM1 Open auch seinen Browser-Simulator baut;
 *   - die Geräte-API (Display, Tasten, Flash, MIDI-Anschlüsse, Zeit) in dieser Datei, auf der
 *     offenen Hardware-Schicht von MC-1 (dspaudio) / SLOOP / Felucca (GPL-3.0-only).
 * Kaskade rechnet auf beiden Kernen (k_cpu1.c). */
#include <stdint.h>
#include <string.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_cc.h"
#if BOARD_SMK37
/* M-VAVE SMK-37 Pro / Elite / MKE-P37 (BOARD_SMK37, SMK_MODEL): Tastatur mit Anschlag, 18 Tasten, 8 Endlos-Drehknöpfe,
 * 16 RGB-Pads, 4 Fader, Räder, Pedal; der MASTER-Regler ist hier ein virtueller (fm1_adc_* aus smk_input.h).
 * Die Board-Schicht stammt aus SLOOPs SMK-37-Zweig (genkigenki/sloop-fm1, smk37; GPL-3.0-only). */
#include "smk_input.h"
#else
#include "fm1_input.h"
#endif
#include "fm1_timer.h"
#include "fm1_audio.h"
#if !BOARD_SMK37
#include "fm1_adc.h"
#endif
#include "fm1_lcd_hw.h"
#if BOARD_SMK37
/* SMK-Datenbereiche (fm1_flash_map.h): Projekte und Klänge im VM 0x9D000..0xB7000 (bis 0xB6000 Daten, 0xB6000 die
 * Besitzmarke), Werkskopien im USRFLASH 0xC2000..0xD3000, dazu einmal die Stock-Marke 0xEA000. Der RAM-Treiber lehnt
 * die geschützten Bereiche (Kopf, BTIF/USRTRIM-Kalibrierung, USR, key_mac) zusätzlich selbst ab (FL_GUARD). */
#include "smk_flash.h"
_Static_assert(SMK_P_END <= FL_DATA_HI && SMK_P_LOW >= FL_DATA_LO && SMK_P_FACT >= FL_SMP_LO && SMK_P_FEND <= FL_SMP_HI,
               "SMK: Kaskade-Daten außerhalb der freigegebenen Fenster");
#else
/* Daten-Bereich im Flash: 0x94000..0xDE000 (frei auf dem FM-1, unter der Update-Ablage ab 0xE0000) */
#define FL_RANGE_OK(off,n) ((uint32_t)(off)>=0x94000u && (uint32_t)(off)<=0xDE000u && (uint32_t)(n)<=0xDE000u-(uint32_t)(off))
#endif
#include "fm1_flash.h"
#include "lcd.c"
#include "k_cpu1.h"
/* Die SDK-Schnittstelle, die fm1/app erwartet (nur Deklarationen) */
#include "fm1.h"
#include "fm1_audio_io.h"
#include "fm1_engine_control.h"
#include "instrument.h"
#include "audio_output.h"
#include "kaskade.h"
#if BOARD_SMK37
#include "kaskade_smk.h"
#endif
void fm1_web_init(void);
void fm1_web_tick(void);
void fm1_web_control(void);
void fm1_web_midi(const uint8_t *message, size_t bytes);

#define FRAMES 128u
#define HALF_FRAMES 128u
#define K_RATE 44100u
#define RING_PUBLISH() __asm__ volatile("csync" ::: "memory")

/* ---- was die USB-/Update-Teile von MC-1 vom Instrument erwarten ---- */
typedef struct { uint8_t length, data[3]; } McMidiMessage;
typedef struct {
    struct { uint16_t output_channels; uint8_t output_running, stop_pending, panic, cleanup; uint32_t count, read, write; } midi;
    uint8_t playing;
} McEngine;
static McEngine engine;
static void mc_stop(McEngine *e) { (void)e; }
static void mc_midi_reset(McEngine *e, unsigned src) { (void)e; (void)src; }
static void mc_midi_byte(McEngine *e, unsigned src, uint8_t b) { (void)e; (void)src; (void)b; }
static int mc_midi_pop(McEngine *e, McMidiMessage *m) { (void)e; (void)m; return 0; }

static int32_t dma[FRAMES*4] __attribute__((aligned(32)));
static int32_t acc[FRAMES*2] __attribute__((aligned(32)));
static int32_t usb_block[FRAMES*2];
static volatile uint8_t in_audio;
static volatile uint32_t milliseconds, deadline_misses;
static volatile uint32_t render_us, peak_us, diag_eng, diag_mix;
static volatile uint8_t miss_hold;   /* Aussetzer durch Flash-Zugriffe/lange Sperren nicht als Überlast zählen */
static uint8_t flash_ok, irq_ready, audio_on;
static volatile uint8_t ota_usb_owner;
static uint32_t ota_poll_tick;
static volatile uint32_t ota_step;
static volatile int32_t ota_result_code;
static const char *message;
static uint16_t knob_value = 512, battery_value = 900;
#define FELUCCA_CDC 0
#define FELUCCA_OTA 1
#define FELUCCA_OTA_DRYRUN 0
#if BOARD_SMK37
#define OTA_IDENTITY SMK_MODEL "_900"
#else
#define OTA_IDENTITY "FM-1_900"
#endif
#define FELUCCA_UAC 1
#define FELUCCA_UAC_48K 0
#define FELUCCA_UAC_24 1          /* USB-Audio mit 24 Bit (wie Resonator R2.23) */
#define FELUCCA_UAC_MIDI_LAST 1   /* Audio-Strom IF1, MIDI IF2: sonst kein Audio-Eingang unter macOS 13-15 (Felucca #67) */
#define MC_USB_APP 1
#define KASKADE_USB_NAME 1
#define MC_OTA_TX_LOCK() fm1_irq_off()
#define MC_OTA_TX_UNLOCK() fm1_irq_on()
#include "update/usb.c"
#include "update/ota.c"
#include "update/ota_flash.h"
#if BOARD_SMK37
/* SMK-37: die Buchse ist MIDI OUT (UART1 TX auf PC7); kein MIDI IN, PH8 ist dort eine Zeile der Tastenmatrix */
static struct { uint32_t drops; } um;
static void uart_midi_init(void) {}
static void uart_midi_start(void) {}
static void uart_midi_stop(void) {}
static void uart_midi_poll(void) {}
#include "smk_uart_tx.h"
#include "smk/smk_midi_out.h"
#include "smk/smk_wheel.h"
#else
#include "connection/midi_uart.c"
#endif
#include "connection/routing.c"

/* ======================================================================
 * Geräte-API für fm1/app (ersetzt das M-VAVE-SDK)
 * ====================================================================== */
uint32_t fm1_millis(void) { return milliseconds; }
void fm1_control_request(void) {}
void fm1_controls_init(void) {}
#if BOARD_SMK37
/* ---- SMK-37: Bedienkonzept ----
 * Tasten (beschriftet -> FM-1-Funktion, wie SLOOP auf dem SMK): PATCH = HOME (Programm; gehalten: Pads wählen
 * Kategorie/Klang), PARA = EDIT (Oszillatoren), SCALE = SCL (Filter), CHORD = ENV (Hüllkurven), NOTE REPEAT = LFO,
 * FX = FX, GLOBE = GLO (eigene Klänge), BT = SAVE, ARP, SEQ (Loopstation), SEQ PLAY = PLAY, SEQ REC = REC,
 * OCTAVE -/+. Dazu: < > blättern die Seiten, KNOB BANK schaltet K5–K8 um, FADER BANK die Fader.
 * Knöpfe (fest): K1–K4 die vier Werte der Seite, K5 = Seite, K6 = Preset, K7 = Stimme (SELECT), K8 = MASTER.
 * KNOB BANK / FADER BANK zeigen die Belegung an; FADER BANK schaltet die Fader zwischen Filter und Hüllkurve. */
static const uint8_t SMK_OF_FM1[14] = {4, 5, 14, 8, 9, 7, 13, 10, 12, 11, 6, 15, 16, 17};   /* FM-1-Bit -> SMK-Taste */
static uint8_t smk_knob_nav, smk_fader_bank, smk_help;
static uint16_t smk_master_v = 720;                     /* virtueller MASTER 0..1023 (Start ~70 %) */
static uint32_t smk_buttons(uint32_t raw)               /* SMK-Tasten -> FM-1-Bits */
{
    uint32_t b = 0;
    for (unsigned i = 0; i < 14; ++i) if (raw >> SMK_OF_FM1[i] & 1u) b |= 1u << i;
    return b;
}
static uint64_t smk_pad_down;                           /* Bit p: Pad p klingt (Notenmodus); p 0..7 unten */
static uint8_t smk_pad_vel[16];
static uint16_t smk_pick_bits, smk_pad_pickheld;
static uint8_t smk_fmoved, smk_flast[4] = {0xff, 0xff, 0xff, 0xff};
static smk_pw_t smk_pw; static smk_mw_t smk_mw;
static uint16_t smk_pedal_rest; static uint8_t smk_pedal_on;
static int16_t smk_next[4];
FM1_INLINE unsigned smk_pad_of_hw(unsigned hw) { return hw < 8u ? hw + 8u : hw - 8u; }   /* hw 0..7 oben -> 8..15 */
/* im Hauptschleifen-Takt: Pads (über die Warteschlange der äußeren Tasten), Fader-Bewegung, Pedal */
static void smk_service(void)
{
    int32_t e;
    unsigned picking = (fm1_in.buttons >> 12 & 1u) != 0;          /* PATCH gehalten */
    while ((e = smk_extkey_take()) >= 0) {
        unsigned k = (unsigned)e >> 8, v = (unsigned)e & 127u;
        if (k < SMK_EXT_DAW || k >= SMK_EXT_DAW + 16u) continue;   /* äußere Tasten: stehen in fm1_in.keys */
        unsigned hw = k - SMK_EXT_DAW, p = smk_pad_of_hw(hw);
        if (v) {
            if (picking) { smk_pick_bits |= (uint16_t)(1u << p); smk_pad_pickheld |= (uint16_t)(1u << p); continue; }
            smk_pad_vel[p] = (uint8_t)v; smk_pad_down |= 1ull << p;
        } else { smk_pad_down &= ~(1ull << p); smk_pad_pickheld &= (uint16_t)~(1u << p); }
    }
    for (unsigned i = 0; i < 4; ++i) {
        uint8_t v = fm1_in.fader[i];
        if (smk_flast[i] == 0xff) smk_flast[i] = v;
        else if (v != smk_flast[i]) { smk_flast[i] = v; smk_fmoved |= (uint8_t)(1u << i); }
    }
    if (fm1_in.frames > 300u) {                                   /* Pedal: Ruhewert beim Start, Schalter jede Polarität */
        uint16_t pv = fm1_in.pedal;
        if (!smk_pedal_rest) smk_pedal_rest = pv ? pv : 1;
        int d = (int)pv - (int)smk_pedal_rest;
        if (d < 0) d = -d;
        if (!smk_pedal_on && d > 400) smk_pedal_on = 1; else if (smk_pedal_on && d < 200) smk_pedal_on = 0;
    }
}
void kaskade_smk_input(struct kaskade_smk_input *in)
{
    uint32_t f = fm1_icfg(); fm1_irq_off();
    uint64_t keys = fm1_in.keys;
    for (unsigned k = 0; k < KSMK_KEYS; ++k) in->vel[k] = fm1_in.key_vel[k];
    fm1_icfg_set(f);
    in->down = keys | smk_pad_down << KSMK_KEYS;
    for (unsigned p = 0; p < 16; ++p) in->vel[KSMK_KEYS + p] = smk_pad_vel[p];
    in->bend = 0; in->mod = 0;
    if (fm1_in.frames > 300u) {
        int32_t b = smk_pw_bend(&smk_pw, &wcal, fm1_in.wheel[0], milliseconds, 2, 2);   /* +-2 Halbtöne = +-8192 */
        b = b * 8192 / (2 * 4096);
        in->bend = (int16_t)(b < -8192 ? -8192 : b > 8191 ? 8191 : b);
        int32_t m = smk_mw_val(&smk_mw, &wcal, fm1_in.wheel[1]);
        in->mod = (uint8_t)(m < 0 ? 0 : m > 127 ? 127 : m);
    }
    in->sustain = smk_pedal_on;
    for (unsigned i = 0; i < 4; ++i) in->fader[i] = fm1_in.fader[i];
    in->fader_bank = smk_fader_bank; in->fader_moved = smk_fmoved; smk_fmoved = 0;
    in->picking = (fm1_in.buttons >> 12 & 1u) != 0;
    in->knob_nav = smk_knob_nav;
    in->help = smk_help; smk_help = 0;
    in->pick = smk_pick_bits; smk_pick_bits = 0;
    for (unsigned i = 0; i < 4; ++i) { in->next[i] = smk_next[i]; smk_next[i] = 0; }
}
void kaskade_smk_pad(unsigned pad, unsigned r, unsigned g, unsigned b)
{
    if (pad >= 16) return;
    padled_set(pad < 8u ? pad + 8u : pad - 8u, (uint8_t)(r > 255 ? 255 : r), (uint8_t)(g > 255 ? 255 : g), (uint8_t)(b > 255 ? 255 : b));
}
void fm1_controls_read(struct fm1_controls *s)
{
    if (!s) return;
    uint32_t f = fm1_icfg(); fm1_irq_off();
    uint32_t raw = fm1_in.buttons;
    fm1_icfg_set(f);
    uint32_t edges = fm1_input_edges(0);
    if (edges >> SMK_BTN_KNOB_BANK & 1u) smk_help |= 1u;                       /* Belegung der Knöpfe anzeigen */
    if (edges >> SMK_BTN_FADER_BANK & 1u) { smk_fader_bank ^= 1u; smk_help |= 2u; }
    int32_t k[8];
    for (unsigned i = 0; i < 8; ++i) k[i] = fm1_enc_take(i);
    s->keys = 0;                                         /* die Tastatur spielt über kaskade_smk_input (mit Anschlag) */
    s->buttons = smk_buttons(raw);
    memset(s->encoders, 0, sizeof s->encoders);
    s->encoders[2] = (int16_t)k[0]; s->encoders[3] = (int16_t)k[1]; s->encoders[4] = (int16_t)k[2]; s->encoders[5] = (int16_t)k[3];
    s->encoders[1] = (int16_t)((int)(edges >> SMK_BTN_RIGHT & 1u) - (int)(edges >> SMK_BTN_LEFT & 1u) + k[4]);   /* K5, < > */
    s->encoders[6] = (int16_t)k[5];                                                 /* K6: Presets */
    s->encoders[0] = (int16_t)k[6];                                                 /* K7: Stimme (SELECT) */
    {   int32_t m = (int32_t)smk_master_v + k[7] * 12;                             /* K8: MASTER, immer */
        smk_master_v = (uint16_t)(m < 0 ? 0 : m > 1023 ? 1023 : m); }
    (void)smk_next; (void)smk_knob_nav;
    knob_value = smk_master_v;
    s->knob = knob_value; s->battery = battery_value;
}
void fm1_led_set(unsigned key, int on) { if (key < 14) fm1_led_key(SMK_OF_FM1[key], on); }
static void smk_leds(void)
{
    fm1_led_key(SMK_BTN_KNOB_BANK, 1);
    fm1_led_key(SMK_BTN_FADER_BANK, smk_fader_bank);
    fm1_led_key(SMK_BTN_LEFT, 1); fm1_led_key(SMK_BTN_RIGHT, 1);
}
/* die Werks-Kalibrierung der Tasten und Pads (USRTRIM 0xC1000, nur gelesen) */
static uint8_t smk_trim_rec[0x22C];
static void smk_trim_read(void)
{
    uint32_t f = fm1_icfg(); fm1_irq_off();
    int rc = FL_FAR(fl_read_ram)(SMK_TRIM_FLASH, smk_trim_rec, sizeof smk_trim_rec);
    fm1_icfg_set(f);
    if (!rc) (void)smk_trim_load(smk_trim_rec);
}
#else
void fm1_controls_read(struct fm1_controls *s)
{
    if (!s) return;
    uint32_t f = fm1_icfg(); fm1_irq_off();
    s->keys = fm1_in.notes; s->buttons = fm1_in.buttons;
    fm1_icfg_set(f);
    for (unsigned i = 0; i < 7; ++i) s->encoders[i] = (int16_t)fm1_enc_take(i);
    s->knob = knob_value; s->battery = battery_value;
}
void fm1_led_set(unsigned key, int on) { if (key < 41) fm1_led_key(key, on); }
#endif
void fm1_engine_stats_read(struct fm1_engine_stats *st) { if (st) memset(st, 0, sizeof *st); }
void fm1_audio_stats_read(struct fm1_audio_stats *st)
{
    if (!st) return;
    memset(st, 0, sizeof *st);
    st->overruns = deadline_misses;
}
/* in midi_router.c schwach deklariert; das Web-SDK hat sie nicht (null), der pi32-Linker verlangt ein Ziel */
void groove_midi_panel_reset(void) {}
void groove_midi_panel_track_reset(unsigned track) { (void)track; }
/* Audio-Sperre der Engine (Änderungen am Klangzustand aus der Steuerung): die Audio-Unterbrechung
 * wartet so lange (der DMA-Puffer hat 2,9 ms Luft), statt einen stummen Block zu spielen */
static unsigned web_gate; static uint32_t web_gate_icfg, web_gate_t;
void fm1_web_pause(void) { uint32_t f = fm1_icfg(); fm1_irq_off(); if (web_gate++ == 0) { web_gate_icfg = f; web_gate_t = fm1_ticks(); } }
void fm1_web_resume(void)
{
    if (!web_gate) return;
    if (--web_gate == 0) { if (fm1_ticks() - web_gate_t > 24000u * 2u) miss_hold = 3; fm1_icfg_set(web_gate_icfg); }   /* lange Sperre: keine Überlast melden */
}

/* Display: Bänder als DMA, wie das SDK (Puffer wird in place auf Big-Endian gedreht) */
void fm1_screen_init(void) {}
void fm1_screen_fill(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t c) { lcd_fill(x, y, w, h, c); }
static uint16_t blit_buf[240 * 16];
int fm1_screen_blit(unsigned x, unsigned y, unsigned w, unsigned h, const uint16_t *px, size_t count)
{
    if (!px || !w || !h || x + w > 240u || y + h > 240u || (size_t)w * h > count) return -1;
    for (unsigned row = 0; row < h;) {
        unsigned rows = (unsigned)(sizeof blit_buf / 2) / w; if (rows > h - row) rows = h - row;
        lcd_sync();
        for (unsigned i = 0; i < rows * w; ++i) { uint16_t c = px[row * w + i]; blit_buf[i] = (uint16_t)(c >> 8 | c << 8); }
        lcd_blit(x, y + row, w, rows, blit_buf); lcd_sync();
        row += rows;
    }
    return 0;
}
int fm1_screen_pending(void) { return lcd_idle() ? 0 : 1; }
int fm1_screen_submit(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t *px, size_t count)
{
    if (!px || !w || !h || x + w > 240u || y + h > 240u || (size_t)w * h > count || (size_t)w * h > FM1_SCREEN_DMA_PIXELS) return -1;
    if (!lcd_idle()) return 1;
    for (unsigned i = 0; i < w * h; ++i) { uint16_t c = px[i]; px[i] = (uint16_t)(c >> 8 | c << 8); }
    lcd_blit(x, y, w, h, px);
    return 0;
}

/* Bluetooth gibt es hier nicht */
int fm1_bluetooth_configure(unsigned features) { (void)features; return 0; }
void fm1_bluetooth_get_status(struct fm1_bluetooth_status *v) { if (v) memset(v, 0, sizeof *v); }
int fm1_ble_set_role(enum fm1_ble_role role) { (void)role; return -3; }
int fm1_ble_scan(void) { return -3; }
int fm1_ble_connect(unsigned index) { (void)index; return -3; }
int fm1_ble_disconnect(void) { return -3; }
int fm1_ble_forget_bonds(void) { return -3; }
void fm1_ble_get_status(struct fm1_ble_status *v) { if (v) memset(v, 0, sizeof *v); }
int fm1_ble_get_device(unsigned index, struct fm1_ble_device *v) { (void)index; if (v) memset(v, 0, sizeof *v); return -1; }

/* Flash: der Speicherplan von fm1/app (instrument.h) wird auf den freien Bereich abgebildet.
 * Projekte [0, 0x11000) -> 0x94000; oben Loops, Kaskade-Klänge, DX7-Bänke, Einstellungen -> 0xA5000.
 * Der Sample-Bereich dazwischen existiert hier nicht (liest sich leer, Schreiben abgelehnt). */
#if BOARD_SMK37
static uint8_t wr_bounce[256] __attribute__((aligned(4)));
static int vmap(uint32_t off, uint32_t *phys) { return smk_vmap(off, phys); }
/* SMK-37: das VM (FL_DATA, 120 KB) ist kleiner als der Plan des FM-1. Abgebildet werden die Projekte [0, 0x11000)
 * -> 0x9D000, Kaskade-Klänge + Bibliothek + Stimmung (8 Sektoren) -> 0xAE000 und die 17 Sektoren Werkskopien -> USRFLASH
 * 0xC2000. Die Loopstation-Ablage gibt es hier nicht (liest sich leer, Schreiben abgelehnt): Loops bleiben bis zum
 * Ausschalten im RAM. */
/* Beim ersten Start mit Kaskade gehören VM und USRFLASH noch der M-VAVE-Firmware (ihr Datenformat): einmal löschen,
 * zuerst die Stock-Marke „usrdata“ (damit die M-VAVE-Firmware nach einer Rückkehr ihre Tastenbelegung neu anlegt),
 * dann die Kaskade-Fenster, zuletzt die Besitzmarke. Nie BTIF/USRTRIM (Kalibrierung), USR oder key_mac. */
static const uint8_t SMK_TAG[16] = "KASKADE-SMK-V01";
static int smk_claim_erase(uint32_t lo, uint32_t hi)
{
    uint32_t took;
    for (uint32_t a = lo; a < hi; a += 0x1000u) { fm1_wdt_feed(); if (fl_erase4k(a, &took)) return -1; }
    return 0;
}
static void smk_flash_claim(void)
{
    uint8_t t[16];
    uint32_t f = fm1_icfg(); fm1_irq_off(); int rc = FL_FAR(fl_read_ram)(SMK_P_TAG, t, sizeof t); fm1_icfg_set(f);
    if (rc || !memcmp(t, SMK_TAG, sizeof t)) return;
    lcd_fill(0, 0, 240, 240, 0); lcd_fill(20, 110, 200, 20, 0x07ff);   /* türkiser Balken: Speicher wird eingerichtet */
    uint32_t took;
    if (fl_erase4k(FL_STOCKTAG_LO, &took)) { flash_ok = 0; return; }
    if (smk_claim_erase(SMK_P_LOW, SMK_P_END) || smk_claim_erase(SMK_P_FACT, SMK_P_FEND)) { flash_ok = 0; return; }
    memcpy(wr_bounce, SMK_TAG, sizeof SMK_TAG);
    if (fl_write(SMK_P_TAG, wr_bounce, sizeof SMK_TAG)) flash_ok = 0;
    lcd_fill(0, 0, 240, 240, 0);
}
#else
enum { V_LOW_END = 0x11000, P_LOW = 0x94000, P_HIGH = 0xA5000 };
_Static_assert(P_HIGH + (GROOVE_FLASH_BYTES - GROOVE_LOOP_OFFSET) <= 0xDE000, "Flash-Plan");
static uint8_t wr_bounce[256] __attribute__((aligned(4)));
static int vmap(uint32_t off, uint32_t *phys)
{
    if (off < V_LOW_END) { *phys = P_LOW + off; return 0; }
    if (off >= GROOVE_LOOP_OFFSET && off < GROOVE_FLASH_BYTES) { *phys = P_HIGH + (off - GROOVE_LOOP_OFFSET); return 0; }
    return -1;
}
#endif
uint32_t fm1_flash_size(void) { return flash_ok ? GROOVE_FLASH_BYTES : 0; }
int fm1_flash_read(uint32_t off, void *data, size_t n)
{
    if (!flash_ok) return FM1_FLASH_UNAVAILABLE;
    if (!data || off + n < off || off + n > GROOVE_FLASH_BYTES) return FM1_FLASH_INVALID;
    if (!kc1_flash_safe()) return FM1_FLASH_BUSY;
    uint8_t *p = data;
    while (n) {
        uint32_t k = 256u - (off & 255u), phys; if (k > n) k = (uint32_t)n;
        if (vmap(off, &phys)) memset(p, 0xff, k);
        else { uint32_t f = fm1_icfg(); fm1_irq_off(); int rc = FL_FAR(fl_read_ram)(phys, p, k); fm1_icfg_set(f); if (rc) return FM1_FLASH_IO; }
        p += k; off += k; n -= k;
    }
    return 0;
}
int fm1_flash_write(uint32_t off, const void *data, size_t n)
{
    if (!flash_ok) return FM1_FLASH_UNAVAILABLE;
    if (!data || off + n < off || off + n > GROOVE_FLASH_BYTES) return FM1_FLASH_INVALID;
    if (!kc1_flash_safe()) return FM1_FLASH_BUSY;
    const uint8_t *p = data;
    while (n) {
        uint32_t k = 256u - (off & 255u), phys; if (k > n) k = (uint32_t)n;
        if (vmap(off, &phys)) return FM1_FLASH_INVALID;
        memcpy(wr_bounce, p, k);
        fm1_wdt_feed();
        miss_hold = 3;
        if (fl_write(phys, wr_bounce, k)) return FM1_FLASH_IO;
        miss_hold = 3;
        uint8_t back[256]; uint32_t f = fm1_icfg(); fm1_irq_off(); int rc = FL_FAR(fl_read_ram)(phys, back, k); fm1_icfg_set(f);
        if (rc || memcmp(back, wr_bounce, k)) return FM1_FLASH_NEEDS_ERASE;
        p += k; off += k; n -= k;
    }
    return 0;
}
int fm1_flash_erase(uint32_t off)
{
    uint32_t phys, took;
    if (!flash_ok) return FM1_FLASH_UNAVAILABLE;
    if (off & 4095u || vmap(off, &phys)) return FM1_FLASH_INVALID;
    if (!kc1_flash_safe()) return FM1_FLASH_BUSY;
    fm1_wdt_feed();
    miss_hold = 3;
    int rc = fl_erase4k(phys, &took) ? FM1_FLASH_IO : 0;
    miss_hold = 3;
    return rc;
}

/* MIDI: Ausgänge USB (und TRS-Eingang). Port-Bits wie im SDK (1 << FM1_MIDI_...) */
#if BOARD_SMK37
unsigned fm1_midi_output_ports(void) { return (1U << FM1_MIDI_USB) | (1U << FM1_MIDI_DIN); }   /* DIN = TRS OUT */
unsigned fm1_midi_input_ports(void) { return 1U << FM1_MIDI_USB; }
#else
unsigned fm1_midi_output_ports(void) { return 1U << FM1_MIDI_USB; }
unsigned fm1_midi_input_ports(void) { return (1U << FM1_MIDI_USB) | (1U << FM1_MIDI_DIN); }
#endif
unsigned fm1_midi_ready_ports(void) { return usb.config && !usb.suspended ? 1U << FM1_MIDI_USB : 0; }
static unsigned midi_source_now = FM1_MIDI_USB;
unsigned fm1_midi_input_source(void) { return midi_source_now; }
static int usb_send(const uint8_t *m, size_t n)
{
    if (!usb.config || usb.suspended) return -1;
    if (mo_w - mo_r >= MQ - 4u) return -2;
    if (m[0] == 0xf0) {                                   /* SysEx in 3-Byte-Paketen */
        size_t i = 0;
        while (i < n) {
            size_t left = n - i; uint32_t pkt;
            if (left > 3) pkt = 0x4u | (uint32_t)m[i] << 8 | (uint32_t)m[i + 1] << 16 | (uint32_t)m[i + 2] << 24, i += 3;
            else if (left == 3) pkt = 0x7u | (uint32_t)m[i] << 8 | (uint32_t)m[i + 1] << 16 | (uint32_t)m[i + 2] << 24, i += 3;
            else if (left == 2) pkt = 0x6u | (uint32_t)m[i] << 8 | (uint32_t)m[i + 1] << 16, i += 2;
            else pkt = 0x5u | (uint32_t)m[i] << 8, i += 1;
            while (mo_w - mo_r >= MQ) { fm1_wdt_feed(); }
            uint32_t f = fm1_icfg(); fm1_irq_off(); midi_out_event(pkt); fm1_icfg_set(f);
        }
        return 0;
    }
    unsigned status = m[0];
    unsigned cin = status >= 0xF8u ? 15u : status == 0xF2u ? 3u : status >= 0xF0u ? 2u : status >> 4;
    uint32_t pkt = cin | (uint32_t)status << 8;
    if (n > 1) pkt |= (uint32_t)m[1] << 16;
    if (n > 2) pkt |= (uint32_t)m[2] << 24;
    uint32_t f = fm1_icfg(); fm1_irq_off(); midi_out_event(pkt); fm1_icfg_set(f);
    return 0;
}
int fm1_midi_send_port(unsigned port, const uint8_t *m, size_t n)
{
    if (!m || !n || n > 128) return -1;
    if (port == FM1_MIDI_USB) return usb_send(m, n);
#if BOARD_SMK37
    if (port == FM1_MIDI_DIN) {                           /* TRS MIDI OUT: Kanal- und Echtzeit-Nachrichten */
        unsigned status = m[0];
        if (status < 0x80u || status == 0xf0u) return -1;
        unsigned cin = status >= 0xF8u ? 15u : status == 0xF2u ? 3u : status >= 0xF0u ? 2u : status >> 4;
        uint32_t pkt = cin | (uint32_t)status << 8;
        if (n > 1) pkt |= (uint32_t)m[1] << 16;
        if (n > 2) pkt |= (uint32_t)m[2] << 24;
        uint32_t f = fm1_icfg(); fm1_irq_off(); smo_put(pkt); fm1_icfg_set(f);
        return 0;
    }
#endif
    return -1;
}
/* Noten und Regler vom Bedienfeld zur Engine: die Audio-Unterbrechung holt sie ab */
enum { PQ = 64 };
static struct { uint8_t d[3], n; } post_q[PQ];
static volatile unsigned post_w, post_r;
int fm1_midi_post(const uint8_t *data, size_t bytes)
{
    if (!data || !bytes || bytes > 3 || data[0] < 128) return -1;
    unsigned w = post_w;
    if (w - post_r >= PQ) return -2;
    memcpy(post_q[w % PQ].d, data, bytes); post_q[w % PQ].n = (uint8_t)bytes;
    RING_PUBLISH(); post_w = w + 1U;
    return 0;
}
/* USB-Audio: das Gerät schickt seinen Ausgang an den Rechner, empfängt aber nichts */
int fm1_usb_audio_read(int32_t *pcm, unsigned frames, uint16_t gains[2])
{ if (!pcm || !gains || frames != FM1_BLOCK_FRAMES) return -1; gains[0] = gains[1] = 0; return 0; }
int fm1_bluetooth_audio_read(int16_t *pcm, unsigned frames) { return pcm && frames == FM1_BLOCK_FRAMES ? 0 : -1; }
int fm1_usb_audio_write(const int32_t *pcm, unsigned frames)
{
    if (!pcm || frames != FM1_BLOCK_FRAMES) return -1;
    for (unsigned i = 0; i < FRAMES * 2; ++i) usb_block[i] = pcm[i];   /* Q23, 24 Bit (FELUCCA_UAC_24) */
    uac_tap(usb_block, FRAMES);
    return 0;
}

/* ---- zweiter Kern ---- */
static int k_core2_go(void (*fn)(uint32_t), uint32_t arg) { return kc1_submit(fn, arg); }
static int k_core2_wait(void) { return kc1_wait(); }

extern void isr_alnk0(void), isr_timer5(void);
enum { OL_LA = 32 };
static float ol_d[OL_LA][2], ol_g = 1.0f, ap_x[2], ap_y[2];
static unsigned ol_w;
/* Ausgang zum Codec (hinter dem Master):
 * 1. Kanäle leicht entkoppeln (B18, im Test B17 „A1“): je ein Allpass erster Ordnung mit anderem Wert links und
 *    rechts. Der Kopfhörerverstärker des FM-1 verzerrte bei Mono-Klängen (links = rechts): beide Kanäle ziehen
 *    dann im selben Moment Strom über die gemeinsame Masse. Die Allpässe ändern nur die Phase, nicht Pegel
 *    oder Klangfarbe; die Spitzen beider Kanäle fallen aber nicht mehr zusammen.
 * 2. Spitzen über 0,3 der 24-Bit-Aussteuerung mit 32 Samples (0,7 ms) Vorschau sauber abregeln. */
static void out_limit(const int32_t *in, int32_t *out)
{
    const float C = 0.30f * 8388607.0f, cap = 0.33f * 8388607.0f;
    static const float a[2] = {0.42f, -0.31f};
    for (unsigned i = 0; i < FRAMES; i++) {
        float x[2] = {(float)in[2 * i], (float)in[2 * i + 1]};
        for (unsigned c = 0; c < 2; c++) { float y = -a[c] * x[c] + ap_x[c] + a[c] * ap_y[c]; ap_x[c] = x[c]; ap_y[c] = y; x[c] = y; }
        ol_d[ol_w][0] = x[0]; ol_d[ol_w][1] = x[1];
        if (++ol_w >= OL_LA) ol_w = 0;
        float pk = 0.0f;   /* Spitze der kommenden 32 Samples (das älteste geht jetzt raus) */
        for (unsigned k = 0; k < OL_LA; k++) {
            float p = ol_d[k][0] < 0 ? -ol_d[k][0] : ol_d[k][0], q = ol_d[k][1] < 0 ? -ol_d[k][1] : ol_d[k][1];
            if (p > pk) pk = p; if (q > pk) pk = q;
        }
        float gt = pk > C ? C / pk : 1.0f;
        ol_g += (gt - ol_g) * (gt < ol_g ? 0.25f : 0.00025f);   /* in der Vorschau sicher unten, ~90 ms zurück */
        float ol = ol_d[ol_w][0] * ol_g, or_ = ol_d[ol_w][1] * ol_g;
        out[2 * i] = (int32_t)(ol > cap ? cap : ol < -cap ? -cap : ol);
        out[2 * i + 1] = (int32_t)(or_ > cap ? cap : or_ < -cap ? -cap : or_);
    }
}
void fm1_timer5_irq(void)
{
    static uint32_t last, accum, sub, owed;
    fm1_timer5_ack(); fm1_input_tick();
#if BOARD_SMK37
    smo_tick();                                   /* TRS MIDI OUT: ein Byte, wenn das letzte fort ist */
#endif
    uint32_t now = fm1_ticks(); accum += now - last; last = now;
    while (accum >= 24000u) { accum -= 24000u; milliseconds++; }
    if (ota_usb_owner) { owed = 0; return; }
    unsigned usb_due = sub % 5u == 0;
    if (usb_due) owed |= 1u;
    if (sub % 5u == 2u) owed |= 2u;
    if (++sub == 10u) sub = 0;
    if (in_audio) { if (usb_due) uac_service(); return; }
    connection_midi_poll(owed);
    owed = 0;
}
void fm1_alnk0_irq(void)
{
    uint8_t p = fm1_audio_pending(); fm1_audio_ack_aux(p);
    if (!(p & FM1_AUDIO_HALF)) return;
    uint32_t start = fm1_ticks(), half = fm1_audio_free_half();
    in_audio = 1; RING_PUBLISH();
    uac_render_start();
    if (audio_on) {
        while (post_r != post_w) { unsigned r = post_r; fm1_web_midi(post_q[r % PQ].d, post_q[r % PQ].n); RING_PUBLISH(); post_r = r + 1U; }
        uint32_t t0 = fm1_ticks();
        if (fm1_engine_render(acc, FRAMES) != 0) for (unsigned i = 0; i < FRAMES * 2; i++) acc[i] = 0;
        uint32_t t1 = fm1_ticks();
        fm1_output_mix(acc);
        uint32_t t2 = fm1_ticks();
        if ((t1 - t0) / 24u > diag_eng) diag_eng = (t1 - t0) / 24u;
        if ((t2 - t1) / 24u > diag_mix) diag_mix = (t2 - t1) / 24u;
    } else {
        for (unsigned i = 0; i < FRAMES * 2; i++) acc[i] = 0;
        fm1_usb_audio_write(acc, FRAMES);
    }
    /* Ausgangsbegrenzer HINTER dem Master (B16): Der Kopfhörerverstärker des FM-1 verzerrt schon ab etwa 0,3
     * der 24-Bit-Aussteuerung (die FMini-1 hält ihren Dauerpegel bei ~0,25), der Lautsprecher-Verstärker nicht.
     * Verzerrt haben deshalb Klänge mit hohen Spitzen (Plucks, Keys, Arps), kaum Flächen. Statt alles leiser zu
     * machen: Spitzen über 0,3 mit 32 Samples (0,7 ms) Vorschau sauber abregeln, der Rest bleibt laut. */
    out_limit(acc, &dma[half * FRAMES * 2]);
    unsigned changed = fm1_audio_free_half() != half;
    fm1_audio_ack_half();
    uint32_t us = (fm1_ticks() - start) / 24u;
    render_us = us; if (us > peak_us) peak_us = us;
    if (audio_on) kaskade_cpu_report(us, FRAMES * 1000000u / K_RATE);   /* Stimmen nach Rechenzeit */
    if (us >= FRAMES * 1000000u / K_RATE || changed) { if (miss_hold) --miss_hold; else deadline_misses++; }
    RING_PUBLISH(); in_audio = 0;
}
static void audio_pause(void)
{
    fm1_irq_off(); fm1_irq_mask(FM1_IRQ_ALNK0);
    kc1_idle();
    fm1_audio_stop(); uac.go = 0; RING_PUBLISH(); uac.feed = 0;
    connection_midi_pause(&engine); fm1_irq_on();
}
/* ---- Update (M-UPGRADE, wie MC-1) ---- */
static void ota_show(uint32_t step, int32_t code)
{
    ota_step = step; ota_result_code = code;
    lcd_fill(0, 100, 240, 40, 0);
    (void)code; fm1_wdt_feed();
}
static void ota_idle(void)
{
    fm1_wdt_feed();
    if (ota_usb_owner) {
        uint32_t now = fm1_ticks();
        if (now - ota_poll_tick >= 500u * FM1_TICKS_PER_US) { ota_poll_tick = now; usb_poll(); mi_r = mi_w; }
    }
}
static uint32_t ota_now_ms(void) { return milliseconds; }
static int ota_erase(uint32_t off) { ota_idle(); int rc = mc_ota_flash_erase(off); ota_idle(); return rc; }
static int ota_prog(uint32_t off, const void *p, uint32_t n) { ota_idle(); int rc = mc_ota_flash_program(off, p, n); ota_idle(); return rc; }
static int ota_fread(uint32_t off, void *p, uint32_t n) { return mc_ota_flash_read(off, p, n); }
static void ota_commit(const uint8_t *parm)
{
    kc1_halt();
    if (!kc1_held) return;
    fm1_irq_off(); usb_detach(); fm1_guard_unlock_top(); fm1_enter_update(parm);
}
static void panel_refresh_restart(void) {}
static int kc1_flash_probe(void) { return kc1_flash_safe() && mc_ota_flash_probe(); }
#define mc_ota_flash_probe kc1_flash_probe
#define ui (*(struct { const char *message; } *)&message)
#include "update/ota_app.c"
#undef ui
#undef mc_ota_flash_probe
#include "update/ota_entry.c"
static void fm1_fault(const fm1_crash_t *crash)
{
    kc1_halt();
    if (!kc1_held) { fm1_audio_stop(); return; }
    (void)crash; fm1_audio_stop(); fm1_guard_unlock_top(); fm1_enter_uboot();
}
static void k_supply_raise(void)
{
    uint32_t v = fm1_p33_read(0x06u) & 7u;
    while (v < 7u) { v++; fm1_p33_write(0x06u, (uint8_t)((fm1_p33_read(0x06u) & ~7u) | v)); fm1_delay_us(100); }
    v = fm1_p33_read(0x09u) & 15u;
    while (v < 15u) { v++; fm1_p33_write(0x09u, (uint8_t)((fm1_p33_read(0x09u) & ~15u) | v)); fm1_delay_us(100); }
}
/* MIDI-Eingang (USB, TRS) zur App: ganze Nachrichten, wie die Routing-Aufgabe des SDK */
static void midi_in_service(void)
{
    static uint8_t sx[256]; static unsigned sx_n;
    for (unsigned count = 0; count < MQ && mi_r != mi_w; count++) {
        RING_PUBLISH();
        uint32_t packet = midi_in_q[mi_r % MQ];
        RING_PUBLISH(); mi_r++;
        unsigned cin = packet & 15u, source = (packet & 0xF0u) ? FM1_MIDI_DIN : FM1_MIDI_USB;
        uint8_t b[3] = {(uint8_t)(packet >> 8), (uint8_t)(packet >> 16), (uint8_t)(packet >> 24)};
        if (cin >= 4 && cin <= 7) {                       /* SysEx-Pakete */
            unsigned k = cin == 5 ? 1 : cin == 6 ? 2 : 3;
            for (unsigned i = 0; i < k && sx_n < sizeof sx; i++) sx[sx_n++] = b[i];
            if (cin != 4) { if (sx_n >= 2 && sx[0] == 0xf0 && sx[sx_n - 1] == 0xf7) { midi_source_now = source; fm1_app_sysex(sx, sx_n); midi_source_now = FM1_MIDI_USB; } sx_n = 0; }
            continue;
        }
        unsigned length = cin == 15 ? 1u : cin == 12 || cin == 13 ? 2u : cin == 2 ? 2u : cin == 3 ? 3u : 3u;
        if (b[0] < 0x80) continue;
        fm1_app_midi_received(source, b, length);
    }
}

/* Messzeile (HOME + OCT+ 2 s halten: an/aus), unten über der Oberfläche */
static const uint8_t dfont[16][5] = {
    {0x3e,0x51,0x49,0x45,0x3e},{0,0x42,0x7f,0x40,0},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4b,0x31},
    {0x18,0x14,0x12,0x7f,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3c,0x4a,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1e},{0x7e,0x11,0x11,0x11,0x7e},{0x7f,0x49,0x49,0x49,0x36},
    {0x3e,0x41,0x41,0x41,0x22},{0x7f,0x41,0x41,0x22,0x1c},{0x7f,0x49,0x49,0x49,0x41},{0x7f,0x09,0x09,0x09,0x01}};
static uint16_t diag_px[240 * 8];
static void diag_line(const char *t)
{
    lcd_sync();
    for (unsigned i = 0; i < 240u * 8u; ++i) diag_px[i] = 0;
    for (unsigned n = 0; t[n] && n < 40u; ++n) {
        char c = t[n]; const uint8_t *g = c >= '0' && c <= '9' ? dfont[c - '0'] : c >= 'A' && c <= 'F' ? dfont[c - 'A' + 10] : 0;
        if (!g) continue;
        for (unsigned x = 0; x < 5; ++x) for (unsigned y = 0; y < 7; ++y) if (g[x] >> y & 1u) diag_px[y * 240u + n * 6u + x] = 0xe0ff;   /* gelb, schon gedreht */
    }
    lcd_blit(0, 232, 240, 8, diag_px); lcd_sync();
}
static void diag_num(char **p, uint32_t v) { char b[8]; int n = 0; do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 7); while (n) *(*p)++ = b[--n]; *(*p)++ = ' '; }
static void diag_draw(void)
{
    char t[48], *p = t;
    diag_num(&p, peak_us); diag_num(&p, diag_eng); diag_num(&p, diag_mix); diag_num(&p, kc1.peak_ticks / 24u);
    diag_num(&p, deadline_misses % 1000u);
    for (unsigned k = 0; k < GROOVE_TRACKS; ++k) { unsigned ty = groove_source_type(k); *p++ = (char)(ty < 10 ? '0' + ty : 'F'); }
    *p = 0;
    diag_line(t);
    peak_us = diag_eng = diag_mix = 0; kc1.peak_ticks = 0;
}
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];
extern uint32_t _c1_start[], _c1_end[], _c1_load[];
void fm1_cstart(void)
{
    uint32_t *d, *s;
    fm1_irq_off(); fm1_time_init(); fm1_wdt_arm(0x0d); fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++) *d = 0;
    for (d = _pool_start; d < _pool_end; d++) *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++) *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++) *d = *s;
    for (s = _c1_load, d = _c1_start; d < _c1_end; s++, d++) *d = *s;
    fm1_mailbox_clear();
    fm1_guard_enable(FM1_GUARD_STACK|FM1_GUARD_WRITE|FM1_GUARD_BUS|FM1_GUARD_PC);
    lcd_init(); fm1_input_init(); fm1_adc_init();
#if BOARD_SMK37
    smk_master_hold = 1;                                  /* der virtuelle MASTER kommt aus fm1_controls_read (K8) */
    smk_pad_daw = 1;                                      /* jedes Pad mit Anschlag in die Warteschlange (smk_service) */
#endif
    /* Keine Spannungsanhebung mehr (B14): FMini-1 und MC-1 laufen mit zwei Kernen auf den Startwerten, und
     * der zweite Kern lief hier erst durch -DMC_DUAL_CORE=1, nicht durch die Anhebung. Mit angehobener
     * Versorgung klang der Kopfhörerausgang auch leise verzerrt, die FMini-1 nicht. */
    (void)k_supply_raise;
    kc1_halt();
#if BOARD_SMK37
    { uint32_t id = FL_FAR(fl_jedec_ram)(); flash_ok = (uint8_t)(kc1_held && FL_JEDEC_OK(id)); }
    if (flash_ok) { smk_trim_read(); smk_flash_claim(); }
#else
    { uint32_t id = FL_FAR(fl_jedec_ram)(); flash_ok = (uint8_t)(kc1_held && (id == 0x856014u || id == 0xB36014u)); }
#endif
    /* Sicherer Start: OCT- beim Einschalten gedrückt = nur USB/Update */
    fm1_delay_ms(30);
    unsigned safe = 0;
#if BOARD_SMK37
    for (unsigned i = 0; i < 60 && !safe; i++) { for (unsigned t = 0; t < FM1_NCOL; t++) { fm1_input_tick(); fm1_delay_us(100); } safe = (fm1_in.buttons >> FM1_BTN_OCT_DOWN & 1u) != 0; }
#else
    for (unsigned i = 0; i < 60 && !safe; i++) { for (unsigned t = 0; t < 11u; t++) { fm1_input_tick(); fm1_delay_us(150); } safe = (fm1_in.buttons & 1u) != 0; }
#endif
#if !BOARD_SMK37   /* SMK: MASTER ist virtuell (K8), die Akku-Messung hat eine andere Skala: fest 900 */
    { int v = fm1_adc_read(FM1_ADC_MASTER); if (v >= 0) knob_value = (uint16_t)v; v = fm1_adc_read(FM1_ADC_BATT); if (v >= 0) battery_value = (uint16_t)v; }
#endif
    if (!safe) {
        kc1_boot();
        if (kc1.status == K_C1_READY) { kaskade_core2_wait = k_core2_wait; kaskade_core2 = k_core2_go; }
        fm1_web_init();
        audio_on = 1;
    } else {
        lcd_fill(0, 0, 240, 240, 0); lcd_fill(20, 110, 200, 20, 0xffe0);   /* gelber Balken: sicherer Start */
    }
    usb_start(); uart_midi_init();
#if BOARD_SMK37
    smk_uart1_tx_init();                                  /* TRS MIDI OUT (PORTC, IOMAP: vor TIMER5) */
#endif
    fm1_timer5_start(isr_timer5, 4); fm1_audio_init(dma, FRAMES*2, isr_alnk0, 3);
    fm1_guard_lock_top(); irq_ready = 1; fm1_irq_enable_all();
    mc_ota_boot_service();
    static const uint8_t encoders[7] = {0,1,6,2,3,4,5};
    uint32_t last_ctl = 0, last_adc = 0;
    for (;;) {
        fm1_wdt_feed(); uint32_t now = milliseconds; usb_retry(now);
        if (mc_ota_entry_service()) {
            (void)fm1_input_edges(0);
            for (unsigned i = 0; i < 7; i++) (void)fm1_enc_take(encoders[i]);
#if BOARD_SMK37
            (void)fm1_enc_take(7);
            { int32_t e; while ((e = smk_extkey_take()) >= 0) (void)e; }
#endif
            continue;
        }
        if (!audio_on) continue;
        midi_in_service();
        /* Überlast: wie in FM1 Open meldet fm1_audio_stats_read() die Aussetzer, screen.c gibt dann Stimmen ab */
#if !BOARD_SMK37
        if (now - last_adc >= 20u) {
            last_adc = now;
            int v = fm1_adc_read(FM1_ADC_MASTER); if (v >= 0) knob_value = (uint16_t)v;
            v = fm1_adc_read(FM1_ADC_BATT); if (v >= 0) battery_value = (uint16_t)v;
        }
#endif
#if BOARD_SMK37
        (void)last_adc;
        smk_service();
#endif
        if (now - last_ctl >= 5u) { last_ctl = now; fm1_web_tick(); kaskade_autosave_tick(now); fm1_web_control(); }
#if BOARD_SMK37
        {   static uint32_t last_pad;
            smk_leds();
            if (now - last_pad >= 30u && lcd_idle()) { last_pad = now; padled_flush(); }   /* Pad-Farben zwischen LCD-Übertragungen */
        }
#endif
        {   static uint32_t combo_ms, last_diag; static uint8_t diag_on, combo_done;
            uint32_t both = (1u << 8) | (1u << 1);   /* HOME + OCT+ */
#if BOARD_SMK37
            uint32_t held = smk_buttons(fm1_in.buttons);
#else
            uint32_t held = fm1_in.buttons;
#endif
            if ((held & both) == both) { if (!combo_ms) combo_ms = now | 1u; else if (!combo_done && now - combo_ms >= 2000u) { combo_done = 1; diag_on ^= 1u; } }
            else combo_ms = combo_done = 0;
            if (diag_on && now - last_diag >= 1000u) { last_diag = now; diag_draw(); }
        }
    }
}
