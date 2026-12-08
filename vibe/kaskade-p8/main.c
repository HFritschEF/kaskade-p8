/* SPDX-License-Identifier: GPL-3.0-only */
/* KASKADE P8 für VIBE FM (VST3 / AU / CLAP, Browser, VIBE-Hardware).
 * Seiten wie auf dem FM-1: ◀ ▶ (oder DATA) blättern, Encoder 1–4 ändern die vier Werte,
 * Encoder A wählt die Stimme (ALL, V1–V6 = Multi-Modus), Encoder B blättert Presets. */
#include "vibe.h"
#include "vibe_gfx.h"
#include "kaskade.h"
#include "vibe_dsp.h"

VIBE_PARALLEL_AUDIO   /* Audio im eigenen Thread; Noten/MIDI gehen über Kaskades Ringpuffer */

void kaskade_set_rate(float sr);

#define KP_G(x) (64 + (x))
static const struct { const char *title; uint8_t p[4]; } PAGES[] = {
    {"PROGRAM", {255, 255, KP_G(KG_MODE), KP_G(KG_MVOICES)}},
    {"USER SOUNDS", {253, 253, 253, 253}},
    {"OSCILLATORS", {KL_O1OCT, KL_O1WAVE, KL_O2OCT, KL_O2WAVE}},
    {"OSC 2 / GLIDE", {KL_O2FREQ, KL_O2FINE, KL_SYNC, KL_GLIDE}},
    {"MIXER", {KL_M1, KL_M2, KL_MSUB, KL_MNOISE}},
    {"LADDER FILTER", {KL_CUT, KL_RES, KL_DRIVE, KL_SLOPE}},
    {"FILTER MOD", {KL_FEG, KL_KBD, KL_HCUT, KL_MFB}},
    {"FILTER ENV", {KL_FA, KL_FD, KL_FS, KL_FR}},
    {"AMP ENV", {KL_AA, KL_AD, KL_AS, KL_AR}},
    {"LFO", {KL_LWAVE, KL_LRATE, KL_LPITCH, KL_LFILT}},
    {"POLY MOD", {KL_LPWM, KL_PMFE, KL_PMO2, KL_PMDEST}},
    {"VOICE", {KL_ANALOG, KL_VEL, KP_G(KG_UDET), KP_G(KG_BEND)}},
    {"OUTPUT", {KL_LEVEL, KP_G(KG_DIST), KP_G(KG_SPREAD), KP_G(KG_VOLUME)}},
    {"MOD FX", {KP_G(KG_FX), KP_G(KG_FXMIX), KP_G(KG_FXRATE), KP_G(KG_FXDEPTH)}}};
enum { NPAGES = sizeof PAGES / sizeof PAGES[0] };

static int page, target = -1, cat, sel, help, dirty, user;
static const char *notice;
static uint64_t notice_at;
static float acc[VE_COUNT];
static uint64_t dirty_at;

/* ---- Audio: Kaskade rechnet in 128er-Blöcken (Q23), der Host fragt 1..256 Frames ---- */
static int32_t blk[256];
static int bpos = 128;

static void post(uint8_t a, uint8_t b, uint8_t c) { uint8_t m[3] = {a, b, c}; kaskade_post(0, m, 3); }
static unsigned layer(void) { return target < 0 ? 0U : (unsigned)target; }
static void sync_browser(void)
{
    unsigned i = kaskade_patch_get()->layer_preset[layer()];
    if (i < kaskade_preset_count()) { cat = (int)kaskade_preset_category(i); sel = (int)(i - kaskade_category_first((unsigned)cat)); }
}
static void save_now(void) { vibe_store_write("patch", kaskade_patch_get(), sizeof(struct kaskade_patch)); dirty = 0; }
static void touch(void) { dirty = 1; dirty_at = vibe_frames(); }

void vibe_on_init(float sample_rate)
{
    kaskade_init();
    kaskade_set_rate(sample_rate);
    kaskade_track_set(0);
    struct kaskade_patch p;
    if (vibe_store_read("patch", &p, sizeof p) == (int)sizeof p) kaskade_patch_set(&p);
    vibe_notes(VIBE_NOTES);
    sync_browser();
}

static void value_text(unsigned p, char *out, const char **label, float *frac)
{
    const struct kaskade_patch *kp = kaskade_patch_get();
    const fm1_param_t *d = p >= 64 ? kaskade_global_param(p - 64) : kaskade_layer_param(p);
    unsigned v = p >= 64 ? kp->g[p - 64] : kp->l[layer()][p];
    *label = d->name; *frac = d->max ? (float)v / (float)d->max : 0.0f;
    if (d->names) { const char *s = d->names[v <= d->max ? v : 0]; int i = 0; while (s[i] && i < 11) { out[i] = s[i]; i++; } out[i] = 0; }
    else vg_itoa((int)v, out);
}
static void user_name(char *n) { n[0] = 'u'; n[1] = 's'; n[2] = 'e'; n[3] = 'r'; n[4] = (char)('1' + user); n[5] = 0; }
static void edit(int col, int d)
{
    unsigned p = PAGES[page].p[col];
    if (p == 253) {   /* eigene Klänge: Platz, Laden, Speichern */
        char n[6];
        if (!col) { user += d; if (user < 0) user = 0; if (user > 5) user = 5; return; }
        user_name(n);
        if (col == 1) {
            struct kaskade_patch k;
            if (vibe_store_read(n, &k, sizeof k) == (int)sizeof k) { kaskade_patch_set(&k); target = -1; touch(); notice = "LOADED"; }
            else notice = "EMPTY SLOT";
        } else if (col == 2 && d > 0) notice = vibe_store_write(n, kaskade_patch_get(), sizeof(struct kaskade_patch)) ? "SAVE FAILED" : "SAVED";
        else return;
        notice_at = vibe_frames();
        return;
    }
    if (p == 255) {
        if (col == 0) { cat += d; if (cat < 0) cat = 0; if (cat >= (int)kaskade_category_count()) cat = (int)kaskade_category_count() - 1; sel = 0; }
        else {
            sel += d; int n = (int)kaskade_category_size((unsigned)cat);
            if (sel < 0) sel = 0; if (sel >= n) sel = n - 1;
            kaskade_preset_load(kaskade_category_first((unsigned)cat) + (unsigned)sel, target);
        }
        touch(); return;
    }
    const struct kaskade_patch *kp = kaskade_patch_get();
    if (p >= 64) {
        kaskade_global_edit(p - 64, d);
        if (p - 64 == KG_MODE && kaskade_patch_get()->g[KG_MODE] != KASKADE_MULTI) target = -1;
        if (p - 64 == KG_MVOICES && target >= 4 + (int)kaskade_patch_get()->g[KG_MVOICES]) target = -1;
    } else kaskade_layer_edit(kp->g[KG_MODE] == KASKADE_MULTI ? target : -1, p, d);
    touch();
}
static void set_target(int t)
{
    const struct kaskade_patch *kp = kaskade_patch_get();
    int nv = 4 + kp->g[KG_MVOICES];
    if (t < -1) t = -1; if (t > nv - 1) t = nv - 1;
    if (t >= 0 && kp->g[KG_MODE] != KASKADE_MULTI) kaskade_global_edit(KG_MODE, KASKADE_MULTI - kp->g[KG_MODE]);
    target = t; sync_browser(); touch();
}

static const char *const HELP[] = {"KEYS / MIDI / DAW", "play (up to 6 voices)", "LEFT / RIGHT, DATA", "page",
    "ENCODER 1-4", "the four values", "ENCODER A", "voice: ALL or V1-V6 (Multi)", "ENCODER B", "next / previous preset",
    "K1 K2 K3 K4 K5 K6", "program, osc, filter, env, lfo, fx", "PAGE USER SOUNDS", "6 own sounds: slot, load, save", "HOME", "this overview"};

void vibe_on_event(const vibe_event *e)
{
    switch (e->type) {
    case VIBE_EV_NOTE:
        post(e->down ? 0x90 : 0x80, e->id, e->down ? (uint8_t)(e->value * 127.0f < 1.0f ? 1 : e->value * 127.0f) : 0);
        break;
    case VIBE_EV_MIDI:
        if (e->midi[0] >= 0x80 && e->midi[0] < 0xf0) kaskade_post(0, e->midi, 3);
        break;
    case VIBE_EV_BUTTON:
        if (!e->down) break;
        if (e->id == VB_HOME) { help = !help; break; }
        if (e->id == VB_RETURN) { help = 0; break; }
        if (e->id == VB_LEFT && page > 0) page--;
        if (e->id == VB_RIGHT && page < NPAGES - 1) page++;
        if (e->id >= VB_K1 && e->id <= VB_K6) { static const int jump[6] = {0, 2, 5, 7, 9, 13}; page = jump[e->id - VB_K1]; }
        if (page == 0) sync_browser();
        break;
    case VIBE_EV_ENCODER: {
        if (e->id >= VE_COUNT) break;
        acc[e->id] += e->value;
        int d = (int)acc[e->id]; if (!d) break;
        acc[e->id] -= (float)d;
        if (e->id <= VE_4) edit(e->id, d);
        else if (e->id == VE_A) set_target(target + d);
        else if (e->id == VE_B) { page = 0; edit(1, d); }
        else if (e->id == VE_DATA) { page += d; if (page < 0) page = 0; if (page >= NPAGES) page = NPAGES - 1; if (!page) sync_browser(); }
        break; }
    case VIBE_EV_SAVE: save_now(); break;
    default: break;
    }
}

void vibe_on_audio(const float *in, float *out_l, float *out_r, int frames)
{
    (void)in;
    for (int n = 0; n < frames; n++) {
        if (bpos >= 128) { for (int i = 0; i < 256; i++) blk[i] = 0; kaskade_render_add(blk); bpos = 0; }
        out_l[n] = (float)blk[2 * bpos] * (1.0f / 8388608.0f);
        out_r[n] = (float)blk[2 * bpos + 1] * (1.0f / 8388608.0f);
        bpos++;
    }
}

/* ---- Optik im Stil eines Prophet-Panels der 80er (wie auf dem FM-1) ---- */
#define C_PANEL 0x0e0e0f
#define C_CREAM 0xf2ead2
#define C_LINE  0x938d80
#define C_LED   0xff2a18
#define C_LEDOFF 0x2c0705
#define C_SEL   0x4a0806
#define C_AMBER 0xffb347
static void seg7(int x, int y, int s, unsigned d)
{
    static const uint8_t m[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    static const uint8_t r[7][4] = {{2, 0, 6, 2}, {8, 2, 2, 7}, {8, 11, 2, 7}, {2, 18, 6, 2}, {0, 11, 2, 7}, {0, 2, 2, 7}, {2, 9, 6, 2}};
    for (int i = 0; i < 7; i++) vg_rect(x + r[i][0] * s, y + r[i][1] * s, r[i][2] * s, r[i][3] * s, (m[d % 10] >> i) & 1 ? C_LED : C_LEDOFF);
}
static void section(int y, const char *t)
{
    vg_rect(16, y + 8, 448, 2, C_LINE);
    int w = vg_text_width(t, VG_MED);
    vg_rect(28, y, w + 16, 18, C_PANEL);
    vg_text(t, 36, y, VG_MED, C_CREAM, VG_LEFT);
}
static void knob_draw(float cx, float cy, float fr)
{
    for (int k = 0; k <= 10; k++) {
        float a = -0.375f + 0.75f * (float)k / 10.0f;
        vg_circle(cx + 40.0f * vd_sin(a), cy - 40.0f * vd_sin(a + 0.25f), 2.2f, C_LINE);
    }
    vg_circle(cx, cy, 31, 0x6a6a6a);
    vg_circle(cx, cy, 27, 0x2a2a2a);
    float a = -0.375f + 0.75f * fr;
    vg_line(cx, cy, cx + 24.0f * vd_sin(a), cy - 24.0f * vd_sin(a + 0.25f), 4.0f, C_CREAM);
}
static void scope(const struct kaskade_patch *kp, unsigned p0)
{
    const uint8_t *v = kp->l[layer()] + p0;
    int x = 28, y = 226, w = 424, h = 48;
    vg_frame(x, y, w, h, 2, C_LEDOFF);
    for (int i = 1; i < 8; i++) vg_rect(x + i * w / 8, y + 2, 1, h - 4, 0x1e0606);
    if (p0 == KL_CUT) {
        float xc = x + 16 + v[0] * 360.0f / 127.0f, base = y + 22, top = base - v[1] * 0.18f;
        float end = xc + 12 + (3 - v[3]) * 16, ey = y + h - 4;
        if (end > x + w - 6) { ey = base + (ey - base) * (x + w - 6 - xc) / (end - xc); end = x + w - 6; }
        vg_line(x + 4, base, xc - 14, base, 3, C_LED); vg_line(xc - 14, base, xc, top, 3, C_LED);
        vg_line(xc, top, end, ey, 3, C_LED);
    } else {
        float b = y + h - 5, t = y + 5, x1 = x + 6 + v[0] * 100.0f / 127.0f, x2 = x1 + v[1] * 100.0f / 127.0f;
        float sy = b - v[2] * (b - t) / 100.0f, x3 = x2 + 80;
        vg_line(x + 6, b, x1, t, 3, C_LED); vg_line(x1, t, x2, sy, 3, C_LED);
        vg_line(x2, sy, x3, sy, 3, C_LED); vg_line(x3, sy, x3 + v[3] * 100.0f / 127.0f, b, 3, C_LED);
    }
}

void vibe_on_draw(uint16_t *fb)
{
    vg_begin(fb);
    if (dirty && vibe_frames() - dirty_at > 48000) save_now();
    if (help) { vg_controls("KASKADE P8", HELP, sizeof HELP / sizeof HELP[0] / 2); return; }
    const struct kaskade_patch *kp = kaskade_patch_get();
    unsigned mask = kaskade_active_mask(), multi = kp->g[KG_MODE] == KASKADE_MULTI, nv = 4U + kp->g[KG_MVOICES];
    char s[24];
    vg_clear(C_PANEL);
    /* Holzwangen */
    for (int y = 0; y < 320; y += 3) {
        uint32_t c = (y * 7 / 5) % 9 < 3 ? 0x4a2a14 : (y % 11 < 2 ? 0x7a4626 : 0x6a3c1e);
        vg_rect(0, y, 10, 3, c); vg_rect(470, y, 10, 3, c);
    }
    int tw = vg_text("KASKADE", 22, 8, VG_BIG, C_CREAM, VG_LEFT);
    vg_text("P8", 30 + tw, 8, VG_BIG, C_LED, VG_LEFT);
    /* Programmanzeige: Nummer des Werk-Presets der gewählten Stimme */
    unsigned pi = kp->layer_preset[layer()];
    unsigned pn = pi < kaskade_preset_count() ? pi - kaskade_category_first(kaskade_preset_category(pi)) + 1 : 0;
    vg_rect(376, 6, 84, 52, 0x160302);
    seg7(388, 9, 2, pn / 10); seg7(418, 9, 2, pn);
    vg_text(pi < kaskade_preset_count() ? kaskade_preset_name(pi) : "INIT", 22, 40, VG_SMALL, C_LINE, VG_LEFT);
    vg_text(vg_itoa(page + 1, s), 330, 40, VG_SMALL, C_LINE, VG_RIGHT);
    section(60, PAGES[page].title);
    /* Stimmen-LEDs */
    static const char *const vn[7] = {"ALL", "1", "2", "3", "4", "5", "6"};
    for (int i = 0; i < 7; i++) {
        int x = 24 + i * 62, y = 88, sl = i - 1 == target || (!i && target < 0);
        int avail = !i || ((unsigned)i <= nv && (multi || i == 1));
        if (sl) vg_frame(x - 6, y - 5, 56, 26, 2, C_CREAM);
        if (i) vg_round(x, y + 3, 14, 10, 2, ((mask >> (i - 1)) & 1U) ? C_LED : C_LEDOFF);
        vg_text(vn[i], i ? x + 22 : x + 4, y, VG_SMALL, avail ? C_CREAM : C_LINE, VG_LEFT);
    }
    if (multi) vg_text("MULTI", 250, 40, VG_SMALL, C_AMBER, VG_LEFT);
    unsigned p0 = PAGES[page].p[0];
    if (page == 0) {
        for (int c = 0; c < (int)kaskade_category_count(); c++) {
            int y = 124 + c * 18;
            if (c == cat) vg_rect(18, y - 2, 128, 17, C_SEL);
            vg_text(kaskade_category_name((unsigned)c), 24, y, VG_SMALL, c == cat ? C_CREAM : C_LINE, VG_LEFT);
        }
        int n = (int)kaskade_category_size((unsigned)cat), first = sel < 4 ? 0 : sel - 4;
        if (n > 8 && first > n - 8) first = n - 8;
        for (int r = 0; r < 8 && first + r < n; r++) {
            int i = first + r, y = 124 + r * 18;
            if (i == sel) vg_rect(156, y - 2, 304, 17, C_SEL);
            vg_text(vg_itoa(i + 1, s), 182, y, VG_SMALL, C_LED, VG_RIGHT);
            vg_text(kaskade_preset_name(kaskade_category_first((unsigned)cat) + (unsigned)i), 194, y, VG_SMALL, i == sel ? C_CREAM : C_LINE, VG_LEFT);
        }
    } else if (p0 == 253) {
        vg_text("SLOT", 40, 150, VG_MED, C_LINE, VG_LEFT);
        seg7(110, 130, 3, (unsigned)user + 1);
        vg_text("OF 6 OWN SOUNDS", 160, 150, VG_MED, C_CREAM, VG_LEFT);
        vg_text("ENCODER 2: TURN = LOAD", 40, 200, VG_MED, C_CREAM, VG_LEFT);
        vg_text("ENCODER 3: RIGHT = SAVE", 40, 226, VG_MED, C_CREAM, VG_LEFT);
    }
    /* Vier Werte: auf Parameterseiten als Prophet-Drehknöpfe */
    vibe_link_page(PAGES[page].title);
    for (int c = 0; c < 4; c++) {
        unsigned p = PAGES[page].p[c];
        const char *label; float fr; char v[12];
        if (p == 253) {
            static const char *const ul[4] = {"SLOT", "LOAD", "SAVE", ""};
            label = ul[c]; fr = 0.0f;
            if (!c) vg_itoa(user + 1, v); else { v[0] = 0; if (c < 3) { v[0] = 'T'; v[1] = 'U'; v[2] = 'R'; v[3] = 'N'; v[4] = 0; } }
        } else if (p == 255) {
            label = c ? "PRESET" : "CATEGORY";
            if (c) vg_itoa(sel + 1, v); else { const char *t = kaskade_category_name((unsigned)cat); int i = 0; while (t[i] && i < 11) { v[i] = t[i]; i++; } v[i] = 0; }
            fr = 0.0f;
        } else value_text(p, v, &label, &fr);
        uint32_t lc = p >= 64 && p < 253 ? C_AMBER : C_CREAM;
        if (page == 0) {
            int x = 22 + c * 112;
            vg_text(label, x, 274, VG_SMALL, lc, VG_LEFT);
            vg_text(v, x, 290, VG_SMALL, C_LED, VG_LEFT);
        } else if (p != 253) {
            float cx = 70 + c * 113;
            knob_draw(cx, 152, fr);
            vg_text(label, (int)cx, 190, VG_SMALL, lc, VG_CENTER);
            vg_text(v, (int)cx, 206, VG_MED, C_LED, VG_CENTER);
            vibe_led_ring(c, fr, 0);
        }
        vibe_link_encoder(c, label, v);
    }
    if (page && (p0 == KL_FA || p0 == KL_AA || p0 == KL_CUT)) scope(kp, p0);
    else if (page && p0 != 253) vg_text(multi && target < 0 ? "ALL: EDITS EVERY VOICE    AMBER = WHOLE INSTRUMENT" : "AMBER = WHOLE INSTRUMENT", 22, 250, VG_SMALL, C_LINE, VG_LEFT);
    if (notice && vibe_frames() - notice_at < 72000) vg_text(notice, 458, 300, VG_SMALL, C_AMBER, VG_RIGHT);
    if (page) vg_text("<  >  PAGE     A  VOICE     B  PRESET     HOME  HELP", 22, 300, VG_SMALL, C_LINE, VG_LEFT);
}
