/* SPDX-License-Identifier: GPL-3.0-only
 * Kaskade Raw: Kaskade P8 ohne FM1-Open-SDK, auf der offenen FM-1-Hardware-Schicht,
 * mit beiden Prozessorkernen.
 *
 * Grundlage ist MC-1 von dspaudio (firmware/app.c, GPL-3.0-only), dort auf der
 * GPL-Hardware-Schicht von SLOOP/Felucca (Leo Kuroshita, Hügelton Instruments).
 * USB, Update (M-UPGRADE, Kennung FM-1_900), Flash, Display und Tasten sind von
 * dort unverändert übernommen; die MC-1-Klangerzeugung ist durch Kaskade ersetzt.
 *
 * Phase A (Messversion): Klang, Tasten, 7 Regler, USB-/TRS-MIDI, zweiter Kern,
 * Messanzeige. Noch keine volle Kaskade-Oberfläche, kein Speichern. */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#include "fm1_lcd_hw.h"
#define FL_RANGE_OK(off,n) ((uint32_t)(off)>=0x99000u && (uint32_t)(off)<=0xab000u && (uint32_t)(n)<=0xab000u-(uint32_t)(off))
#include "fm1_flash.h"
#include "libc.c"
#include "lcd.c"
#include "k_cpu1.h"
#include "kaskade.h"

#define FRAMES 128u
#define HALF_FRAMES 128u
#define K_RATE 44100u

/* ---- was die übernommenen USB-/MIDI-/Update-Teile von MC-1 vom Instrument erwarten ---- */
typedef struct { uint8_t length, data[3]; } McMidiMessage;
typedef struct {
    struct { uint16_t output_channels; uint8_t output_running, stop_pending, panic, cleanup; uint32_t count, read, write; } midi;
    uint8_t playing;
} McEngine;
static McEngine engine;
static struct { uint8_t status, n, need, data[2]; } kmi[3];          /* MIDI-Parser je Quelle (1 USB, 2 TRS) */
static void mc_stop(McEngine *e) { (void)e; static const uint8_t m[3] = {0xb0, 123, 0}; kaskade_post(1, m, 3); }
static void mc_midi_reset(McEngine *e, unsigned src) {
    (void)e; if (src < 3) kmi[src].status = kmi[src].n = 0;
    static const uint8_t m[3] = {0xb0, 123, 0}; kaskade_post(1, m, 3);
}
static void mc_midi_byte(McEngine *e, unsigned src, uint8_t b) {
    (void)e; if (src >= 3) return;
    if (b >= 0xf8) return;                                  /* Echtzeit: ignorieren */
    if (b >= 0xf0) { kmi[src].status = 0; return; }         /* SysEx/System: ignorieren */
    if (b & 0x80) { kmi[src].status = b; kmi[src].n = 0; kmi[src].need = (b & 0xe0) == 0xc0 ? 1 : 2; return; }
    if (!kmi[src].status) return;
    kmi[src].data[kmi[src].n++] = b;
    if (kmi[src].n < kmi[src].need) return;
    kmi[src].n = 0;
    uint8_t m[3] = {kmi[src].status, kmi[src].data[0], kmi[src].data[1]};
    kaskade_post(1, m, (size_t)kmi[src].need + 1u);
}
static int mc_midi_pop(McEngine *e, McMidiMessage *m) { (void)e; (void)m; return 0; }

static int32_t dma[FRAMES*4] __attribute__((aligned(4)));
static int32_t acc[FRAMES*2];
static int32_t usb_block[FRAMES*2];
static volatile uint8_t in_audio;
static volatile uint32_t milliseconds, deadline_misses, audio_half_changes;
static volatile uint32_t render_us, peak_us;
static volatile uint32_t master_q16 = 65536u;
static volatile uint8_t ovl_req;
static uint8_t voice_cap = 12;
static uint8_t flash_ok, irq_ready, audio_on;
static volatile uint8_t ota_usb_owner;
static uint32_t ota_poll_tick;
static volatile uint32_t ota_step;
static volatile int32_t ota_result_code;
static const char *message;
static uint8_t sup_before, sup_after;   /* Versorgungsstufen VDC14/SYSVDD vor und nach dem Anheben */
#define FELUCCA_CDC 0
#define FELUCCA_OTA 1
#define FELUCCA_OTA_DRYRUN 0
#define OTA_IDENTITY "FM-1_900"
#define FELUCCA_UAC 1
#define FELUCCA_UAC_48K 0
#define FELUCCA_UAC_24 1
#define FELUCCA_UAC_MIDI_LAST 1
#define MC_USB_APP 1
#define MC_OTA_TX_LOCK() fm1_irq_off()
#define MC_OTA_TX_UNLOCK() fm1_irq_on()
#define RING_PUBLISH() __asm__ volatile("csync" ::: "memory")
#include "update/usb.c"
#include "update/ota.c"
#include "update/ota_flash.h"
#include "connection/midi_uart.c"
#include "connection/routing.c"

/* ---- zweiter Kern für die Kaskade-Engine ---- */
static uint8_t k_use_core2 = 1;
static int k_core2_go(void (*fn)(uint32_t), uint32_t arg) { return kc1_submit(fn, arg); }
static int k_core2_wait(void) { return kc1_wait(); }
static void k_core2_apply(void) {
    if (k_use_core2 && kc1.status == K_C1_READY) { kaskade_core2_wait = k_core2_wait; kaskade_core2 = k_core2_go; }
    else { kaskade_core2 = 0; kaskade_core2_wait = 0; }
}

/* ---- Geschwindigkeitstest beim Start: dieselbe Rechnung auf Kern 0 und Kern 2 ---- */
static volatile float bench_fo; static volatile uint32_t bench_io;
static void bench_f(uint32_t n) { float a = 1.0001f, b = 0.0f, c = 0.25f; for (uint32_t i = 0; i < n; i++) { b = b * a + c; c = c * 0.9999f + 0.0001f; } bench_fo = b; }
static void bench_i(uint32_t n) { uint32_t x = 12345u; for (uint32_t i = 0; i < n; i++) x = x * 1664525u + 1013904223u; bench_io = x; }
static uint32_t bench_k0f, bench_k0i, bench_k1f, bench_k1i;   /* µs, 0xFFFF = nicht fertig geworden */
static uint32_t bench_run1(void (*fn)(uint32_t), uint32_t n) {
    if (kc1.status != K_C1_READY) return 0xffffu;
    uint32_t saved = kc1_budget_ticks; kc1_budget_ticks = 24000u * 60u;    /* bis 60 ms */
    uint32_t t = fm1_ticks();
    int ok = kc1_submit(fn, n) && kc1_wait() == 0;
    t = fm1_ticks() - t; kc1_budget_ticks = saved;
    return ok ? t / 24u : 0xffffu;
}
static void bench(void) {
    uint32_t t = fm1_ticks(); bench_f(20000); bench_k0f = (fm1_ticks() - t) / 24u;
    t = fm1_ticks(); bench_i(20000); bench_k0i = (fm1_ticks() - t) / 24u;
    bench_k1i = bench_run1(kc1_bench_int, 20000); /* erst Ganzzahl, ohne r3-Befehle übersetzt */
    bench_k1f = bench_run1(bench_f, 20000);     /* dann Gleitkomma */
}

/* ---- Flash für kaskade.c: in Phase A noch kein Speichern ---- */
uint32_t fm1_flash_size(void) { return 0; }
int fm1_flash_read(uint32_t o, void *d, size_t n) { (void)o; (void)d; (void)n; return FM1_FLASH_UNAVAILABLE; }
int fm1_flash_write(uint32_t o, const void *d, size_t n) { (void)o; (void)d; (void)n; return FM1_FLASH_UNAVAILABLE; }
int fm1_flash_erase(uint32_t o) { (void)o; return FM1_FLASH_UNAVAILABLE; }
uint32_t groove_crc32(uint32_t crc, const void *data, unsigned bytes) {
    static const uint32_t table[16] = {0x00000000U,0x1db71064U,0x3b6e20c8U,0x26d930acU,0x76dc4190U,0x6b6b51f4U,0x4db26158U,0x5005713cU,
        0xedb88320U,0xf00f9344U,0xd6d6a3e8U,0xcb61b38cU,0x9b64c2b0U,0x86d3d2d4U,0xa00ae278U,0xbdbdf21cU};
    const uint8_t *p = data;
    while (bytes--) { crc ^= *p++; crc = (crc >> 4) ^ table[crc & 15U]; crc = (crc >> 4) ^ table[crc & 15U]; }
    return crc;
}
unsigned strlen(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
void synth_loop_midi(uint8_t status, uint8_t note, uint8_t vel) { (void)status; (void)note; (void)vel; }

extern void isr_alnk0(void), isr_timer5(void);
void fm1_timer5_irq(void) {
    static uint32_t last, accum, sub, owed;
    fm1_timer5_ack(); fm1_input_tick();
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
void fm1_alnk0_irq(void) {
    uint8_t p = fm1_audio_pending(); fm1_audio_ack_aux(p);
    if (!(p & FM1_AUDIO_HALF)) return;
    uint32_t start = fm1_ticks(), half = fm1_audio_free_half();
    in_audio = 1; RING_PUBLISH();
    connection_midi_input(&engine);
    uac_render_start();
    for (unsigned i = 0; i < FRAMES*2; i++) acc[i] = 0;
    if (audio_on) kaskade_render_add(acc);
    uint32_t us = (fm1_ticks() - start) / 24u;
    render_us = us; if (us > peak_us) peak_us = us;
    /* Kaskade liefert Q23; wie MC-1/Felucca mit -6 dB Obergrenze an den Wandler, Master-Regler davor */
    uint32_t g = master_q16;
    for (unsigned i = 0; i < FRAMES*2; i++) {
        int32_t v = (int32_t)(((int64_t)acc[i] * (int64_t)g) >> 17);
        usb_block[i] = v * 4;                               /* Q23 für USB-Audio (24 Bit, Pegel wie vorher v >> 6 in Q15) */
        dma[half*FRAMES*2 + i] = v;
    }
    uac_tap(usb_block, FRAMES);
    unsigned changed = fm1_audio_free_half() != half;
    if (changed) audio_half_changes++;
    fm1_audio_ack_half();
    us = (fm1_ticks() - start) / 24u;
    if (us >= FRAMES*1000000u/K_RATE || changed) deadline_misses++;
    /* Überlast: zweimal hintereinander über 90 % des Budgets -> eine Stimme weniger (Hauptschleife) */
    { static uint8_t hot; hot = us > FRAMES*900000u/K_RATE ? (uint8_t)(hot + 1u) : 0u; if (hot >= 2u) { ovl_req = 1; hot = 0; } }
    RING_PUBLISH(); in_audio = 0;
}
static int read_flash(uint32_t off, void *out, unsigned n) {
    if (!kc1_flash_safe()) return -1;
    uint8_t *p = out;
    if (!FL_RANGE_OK(off, n)) return -1;
    while (n) {
        unsigned k = n > 256 ? 256 : n;
        fm1_irq_off(); int rc = FL_FAR(fl_read_ram)(off, p, k);
        if (irq_ready) fm1_irq_on();
        if (rc) return rc;
        p += k; off += k; n -= k;
    }
    return 0;
}
static void audio_pause(void) {
    fm1_irq_off(); fm1_irq_mask(FM1_IRQ_ALNK0);
    kc1_idle();
    fm1_audio_stop(); uac.go = 0; RING_PUBLISH(); uac.feed = 0;
    connection_midi_pause(&engine); fm1_irq_on();
}

/* ---- Anzeige: Textzeilen, 5x7-Schrift, je Zeile ein 240x16-Streifen ---- */
static const uint8_t font[36][5] = {
    {0x3e,0x51,0x49,0x45,0x3e},{0,0x42,0x7f,0x40,0},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4b,0x31},
    {0x18,0x14,0x12,0x7f,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3c,0x4a,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1e},{0x7e,0x11,0x11,0x11,0x7e},{0x7f,0x49,0x49,0x49,0x36},
    {0x3e,0x41,0x41,0x41,0x22},{0x7f,0x41,0x41,0x22,0x1c},{0x7f,0x49,0x49,0x49,0x41},{0x7f,0x09,0x09,0x09,0x01},
    {0x3e,0x41,0x49,0x49,0x7a},{0x7f,0x08,0x08,0x08,0x7f},{0,0x41,0x7f,0x41,0},{0x20,0x40,0x41,0x3f,0x01},
    {0x7f,0x08,0x14,0x22,0x41},{0x7f,0x40,0x40,0x40,0x40},{0x7f,0x02,0x0c,0x02,0x7f},{0x7f,0x04,0x08,0x10,0x7f},
    {0x3e,0x41,0x41,0x41,0x3e},{0x7f,0x09,0x09,0x09,0x06},{0x3e,0x41,0x51,0x21,0x5e},{0x7f,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7f,0x01,0x01},{0x3f,0x40,0x40,0x40,0x3f},{0x1f,0x20,0x40,0x20,0x1f},
    {0x3f,0x40,0x38,0x40,0x3f},{0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43}};
static const uint8_t punct[][6] = {
    {'-',8,8,8,8,8},{'/',0x60,0x18,6,1,0},{'+',8,8,0x3e,8,8},{'#',0x14,0x7f,0x14,0x7f,0x14},{'%',0x63,0x13,8,0x64,0x63},
    {'>',0x41,0x22,0x14,8,0},{'?',2,1,0x51,9,6},{'!',0,0,0x5f,0,0},{'\'',0,5,3,0,0},{'(',0,0x1c,0x22,0x41,0},
    {')',0,0x41,0x22,0x1c,0},{'*',0x14,8,0x3e,8,0x14},{',',0,0x50,0x30,0,0},{'.',0,0x60,0x60,0,0},{':',0,0x36,0x36,0,0},
    {'&',0x36,0x49,0x55,0x22,0x50},{'=',0x14,0x14,0x14,0x14,0x14},{'<',8,0x14,0x22,0x41,0}};
static uint16_t strip[2][240*16];
static unsigned strip_n;
static const uint8_t *glyph(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    if (c >= '0' && c <= '9') return font[c - '0'];
    if (c >= 'A' && c <= 'Z') return font[c - 'A' + 10];
    for (unsigned i = 0; i < sizeof punct / sizeof punct[0]; i++) if (punct[i][0] == (uint8_t)c) return punct[i] + 1;
    return 0;
}
static uint16_t sw16(uint16_t c) { return (uint16_t)((c >> 8) | (c << 8)); }
/* eine Zeile (16 px hoch) mit Text in Schriftgröße 2 (bis 20 Zeichen) */
static void line(unsigned row, const char *s, uint16_t fg, uint16_t bg) {
    uint16_t *px = strip[strip_n]; strip_n ^= 1u;
    lcd_sync();
    uint16_t f = sw16(fg), b = sw16(bg);
    for (unsigned i = 0; i < 240u*16u; i++) px[i] = b;
    for (unsigned n = 0; s[n] && n < 20u; n++) {
        const uint8_t *g = glyph(s[n]); if (!g) continue;
        for (unsigned cx = 0; cx < 5; cx++) for (unsigned cy = 0; cy < 7; cy++) if (g[cx] >> cy & 1u)
            for (unsigned dy = 0; dy < 2; dy++) for (unsigned dx = 0; dx < 2; dx++)
                px[(1u + cy*2u + dy)*240u + n*12u + cx*2u + dx] = f;
    }
    lcd_blit(0, row*16u, 240, 16, px);
}
static void cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static void cat_u(char *d, uint32_t v) { char b[12]; fmt_int(b, (int32_t)v); cat(d, b); }

/* ---- Bedienung Phase A ---- */
static unsigned preset, octave = 1, last_enc = 99;
static const unsigned enc_param[7] = {KL_CUT, KL_RES, 255 /* Preset */, KL_FEG, KL_AR, 64 + KG_FXMIX, 64 + KG_VOLUME};
static uint32_t shown_hash;
static void ota_show(uint32_t step, int32_t code) {
    ota_step = step; ota_result_code = code;
    message = step == 9 ? (code == -16 ? "UPDATE CLEANUP FAIL" : "UPDATE FAILED") : step == 5 ? "UPDATE REBOOT" : "UPDATING - KEEP USB";
    line(7, message, 0xffe0, 0); lcd_sync(); fm1_wdt_feed();
}
static void draw_all(int force) {
    char b[64];
    const struct kaskade_patch *pt = kaskade_patch_get();
    uint32_t h = preset * 131u + octave * 7u + last_enc * 977u + (uint32_t)(uintptr_t)message + kc1.status * 31u + k_use_core2 + audio_on * 3u;
    if (last_enc < 7) {
        unsigned p = enc_param[last_enc];
        h += p == 255 ? 0 : p >= 64 ? pt->g[p - 64] * 13u : pt->l[0][p] * 13u;
    }
    if (force || h != shown_hash) {
        shown_hash = h;
        line(0, "KASKADE RAW A12", 0x07ff, 0);
        b[0] = 0; cat_u(b, preset + 1); cat(b, " "); cat(b, kaskade_preset_name(preset)); line(2, b, 0xffff, 0);
        b[0] = 0; cat(b, kaskade_category_name(kaskade_preset_category(preset))); cat(b, "  OCT "); cat_u(b, octave); line(3, b, 0x738e, 0);
        b[0] = 0;
        if (last_enc < 7) {
            unsigned p = enc_param[last_enc];
            if (p == 255) cat(b, "PRESET");
            else {
                char v[12]; const fm1_param_t *d = p >= 64 ? kaskade_global_param(p - 64) : kaskade_layer_param(p);
                unsigned val = p >= 64 ? pt->g[p - 64] : pt->l[0][p];
                const char *unit = kaskade_format(p, val, v);
                cat(b, d->name); cat(b, " "); cat(b, v); if (unit && *unit) { cat(b, " "); cat(b, unit); }
            }
        }
        line(5, b, 0xfd20, 0);
        b[0] = 0; cat(b, kc1.status == K_C1_READY ? (k_use_core2 ? "2 KERNE AN" : "2 KERNE AUS (PLAY)") : kc1.status == K_C1_OFF ? "KERN 2 AUS" : "KERN 2 FEHLER ");
        if (kc1.status > K_C1_READY) cat_u(b, kc1.status);
        line(9, b, kc1.status > K_C1_READY ? 0xf800 : 0x07e0, 0);
        line(7, audio_on ? (message ? message : "") : "SICHERER START", 0xffe0, 0);
    }
    /* Messwerte: Audio-Interrupt-Zeit (Budget 2902 US je 128 Samples) */
    b[0] = 0; cat(b, "ZEIT "); cat_u(b, render_us); cat(b, " MAX "); cat_u(b, peak_us); line(10, b, 0xffff, 0);
    b[0] = 0; cat(b, "K2 "); cat_u(b, kc1.job_ticks / 24u); cat(b, " MAX "); cat_u(b, kc1.peak_ticks / 24u); cat(b, " N "); cat_u(b, kc1.jobs % 10000u); line(11, b, 0xffff, 0);
    b[0] = 0; cat(b, "ST "); cat_u(b, (uint32_t)__builtin_popcount(kaskade_active_mask())); cat(b, "/"); cat_u(b, voice_cap); cat(b, " AUSF "); cat_u(b, deadline_misses); line(12, b, 0xffff, 0);
    b[0] = 0; cat(b, "V "); cat_u(b, sup_before >> 4); cat(b, "/"); cat_u(b, sup_before & 15u); cat(b, ">"); cat_u(b, sup_after >> 4); cat(b, "/"); cat_u(b, sup_after & 15u);
    cat(b, " BAD "); cat_u(b, kc1.bad); line(14, b, 0x738e, 0);
    b[0] = 0; cat(b, "HB "); cat_u(b, kc1.beat % 1000000u); cat(b, " S"); cat_u(b, kc1.stage); cat(b, " J"); cat_u(b, kc1.seen % 1000u); cat(b, "/"); cat_u(b, kc1.sent % 1000u);
    cat(b, " C"); cat_u(b, K_C1_CON & 15u); line(8, b, 0xffe0, 0);
    b[0] = 0; cat(b, "T0 "); cat_u(b, bench_k0i); cat(b, "/"); cat_u(b, bench_k0f); cat(b, " T2 "); cat_u(b, bench_k1i); cat(b, "/"); cat_u(b, bench_k1f); line(13, b, 0x07ff, 0);
}
static void ota_idle(void) {
    fm1_wdt_feed();
    if (ota_usb_owner) {
        uint32_t now = fm1_ticks();
        if (now - ota_poll_tick >= 500u*FM1_TICKS_PER_US) { ota_poll_tick = now; usb_poll(); mi_r = mi_w; }
    }
}
static uint32_t ota_now_ms(void) { return milliseconds; }
static int ota_erase(uint32_t off) { ota_idle(); int rc = mc_ota_flash_erase(off); ota_idle(); return rc; }
static int ota_prog(uint32_t off, const void *p, uint32_t n) { ota_idle(); int rc = mc_ota_flash_program(off, p, n); ota_idle(); return rc; }
static int ota_fread(uint32_t off, void *p, uint32_t n) { return mc_ota_flash_read(off, p, n); }
static void ota_commit(const uint8_t *parm) {
    kc1_halt();
    if (!kc1_held) return;
    fm1_irq_off(); usb_detach(); fm1_guard_unlock_top(); fm1_enter_update(parm);
}
static void panel_refresh_restart(void) { shown_hash = 0; }
static int kc1_flash_probe(void) { return kc1_flash_safe() && mc_ota_flash_probe(); }
#define mc_ota_flash_probe kc1_flash_probe
#define ui (*(struct { const char *message; } *)&message)
#include "update/ota_app.c"
#undef ui
#undef mc_ota_flash_probe
#include "update/ota_entry.c"
static void fm1_fault(const fm1_crash_t *crash) {
    kc1_halt();
    if (!kc1_held) { fm1_audio_stop(); return; }
    (void)crash; fm1_audio_stop(); fm1_guard_unlock_top(); fm1_enter_uboot();
}
static void key_post(unsigned note, unsigned vel) {
    uint8_t m[3] = {(uint8_t)(vel ? 0x90 : 0x80), (uint8_t)note, (uint8_t)vel};
    kaskade_post(0, m, 3);
}
static void enc_turn(unsigned e, int d) {
    last_enc = e;
    unsigned p = enc_param[e];
    if (p == 255) {
        int n = (int)preset + d, c = (int)kaskade_preset_count();
        while (n < 0) n += c;
        while (n >= c) n -= c;
        preset = (unsigned)n; kaskade_preset_load(preset, -1); voice_cap = KASKADE_VOICES;
    } else if (p >= 64) kaskade_global_edit(p - 64, d);
    else kaskade_layer_edit(-1, p, d);
}

static void k_supply_raise(void) {
    uint32_t v = fm1_p33_read(0x06u) & 7u;
    while (v < 7u) { v++; fm1_p33_write(0x06u, (uint8_t)((fm1_p33_read(0x06u) & ~7u) | v)); fm1_delay_us(100); }
    v = fm1_p33_read(0x09u) & 15u;
    while (v < 15u) { v++; fm1_p33_write(0x09u, (uint8_t)((fm1_p33_read(0x09u) & ~15u) | v)); fm1_delay_us(100); }
}
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];
extern uint32_t _c1_start[], _c1_end[], _c1_load[];
void fm1_cstart(void) {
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
    /* Versorgung wie die Originalfirmware V15 beim Start (VDC14 1,60 V, SYSVDD 1,38 V, gleicher Takt;
     * X0X fm1_sys.h, Jangada): mit den niedrigeren Werten des Bootloaders lesen manche FM-1 unter Last
     * auf beiden Kernen Flash und RAM falsch. Nur nach oben, eine Stufe je 100 us. */
    sup_before = (uint8_t)((fm1_p33_read(0x06u) & 7u) << 4 | (fm1_p33_read(0x09u) & 15u));
    k_supply_raise();
    sup_after = (uint8_t)((fm1_p33_read(0x06u) & 7u) << 4 | (fm1_p33_read(0x09u) & 15u));
    kc1_halt();
    { uint32_t id = FL_FAR(fl_jedec_ram)(); flash_ok = (uint8_t)(kc1_held && (id == 0x856014u || id == 0xB36014u)); }
    /* Sicherer Start: OCT- beim Einschalten gedrückt = nur USB/Update, kein Klang, kein zweiter Kern.
     * So lässt sich jede neue Version wieder überspielen, auch wenn der Klang abstürzt. */
    fm1_delay_ms(30);
    unsigned safe = (fm1_in.buttons & 1u) != 0;
    for (unsigned i = 0; i < 60 && !safe; i++) { for (unsigned t = 0; t < 11u; t++) { fm1_input_tick(); fm1_delay_us(150); } safe = (fm1_in.buttons & 1u) != 0; }
    if (!safe) {
        kaskade_init(); kaskade_track_set(0); kaskade_preset_load(0, -1);
        kc1_boot(); bench(); k_core2_apply();
        audio_on = 1;
    }
    usb_start(); uart_midi_init();
    fm1_timer5_start(isr_timer5, 4); fm1_audio_init(dma, FRAMES*2, isr_alnk0, 3);
    fm1_guard_lock_top(); irq_ready = 1; fm1_irq_enable_all();
    mc_ota_boot_service();
    uint32_t notes = 0, last_draw = 0, held = 0;
    uint8_t held_note[27] = {0};
    static const uint8_t encoders[7] = {0,1,6,2,3,4,5};
    draw_all(1);
    for (;;) {
        fm1_wdt_feed(); uint32_t now = milliseconds; usb_retry(now);
        if (mc_ota_entry_service()) {
            (void)fm1_input_edges(0);
            for (unsigned i = 0; i < 7; i++) (void)fm1_enc_take(encoders[i]);
            notes = fm1_in.notes; continue;
        }
        uint32_t released = 0, pressed = fm1_input_edges(&released), current = fm1_in.notes;
        (void)released;
        if (pressed & (1u << FM1_BTN_OCT_DOWN) && octave > 0) octave--;
        if (pressed & (1u << FM1_BTN_OCT_UP) && octave < 3) octave++;
        if (pressed & (1u << 12) && audio_on) {                                                                          /* PLAY: Kern 2 an/aus, nach Fehler neu starten */
            if (kc1.status != K_C1_READY) { kaskade_core2 = 0; kaskade_core2_wait = 0; audio_pause(); kc1_boot(); k_use_core2 = 1;
                fm1_irq_off(); for (unsigned i = 0; i < FRAMES*4; i++) dma[i] = 0;
                fm1_guard_unlock_top(); fm1_audio_init(dma, FRAMES*2, isr_alnk0, 3); fm1_guard_lock_top(); connection_midi_resume(); fm1_irq_on(); }
            else k_use_core2 ^= 1u;
            k_core2_apply(); peak_us = 0; kc1.peak_ticks = 0; deadline_misses = 0; shown_hash = 0;
        }
        if (pressed & (1u << 8)) { peak_us = 0; kc1.peak_ticks = 0; deadline_misses = 0; }                              /* HOME: Messwerte zurücksetzen */
        if (audio_on) {
            for (unsigned i = 0; i < 7; i++) { int st = fm1_enc_take(encoders[i]); if (st) enc_turn(i, st); }
            for (unsigned i = 0; i < 27; i++) if ((current ^ notes) & (1u << i)) {
                if (current & (1u << i)) { held_note[i] = (uint8_t)(41u + i + octave*12u); key_post(held_note[i], 100); }
                else key_post(held_note[i], 0);
            }
        }
        notes = current; (void)held;
        int volume = fm1_adc_read(FM1_ADC_MASTER);
        if (volume >= 0) { uint32_t v = (uint32_t)(volume < 0 ? 0 : volume > 1023 ? 1023 : volume); master_q16 = (uint32_t)((uint64_t)v * v * 65536u / (1023u*1023u)); }
        if (ovl_req) { ovl_req = 0; voice_cap = (uint8_t)kaskade_overload(); }
        if (now - last_draw >= 100u) { last_draw = now; draw_all(0); }
    }
}
