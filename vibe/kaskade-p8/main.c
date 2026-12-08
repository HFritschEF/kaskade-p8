/* SPDX-License-Identifier: GPL-3.0-only */
/* KASKADE P8 für VIBE FM (VST3 / AU / CLAP, Browser, VIBE-Hardware).
 * Seiten wie auf dem FM-1: ◀ ▶ (oder DATA) blättern, Encoder 1–4 ändern die vier Werte,
 * Encoder A wählt die Stimme (ALL, V1–V6 = Multi-Modus), Encoder B blättert Presets. */
#include "vibe.h"
#include "vibe_gfx.h"
#include "kaskade.h"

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
static const uint32_t COL[4] = {0x3c9fff, 0x22d8c8, 0x9be06a, 0xffb347};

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

void vibe_on_draw(uint16_t *fb)
{
    vg_begin(fb);
    if (dirty && vibe_frames() - dirty_at > 48000) save_now();
    if (help) { vg_controls("KASKADE P8", HELP, sizeof HELP / sizeof HELP[0] / 2); return; }
    const struct kaskade_patch *kp = kaskade_patch_get();
    unsigned mask = kaskade_active_mask(), multi = kp->g[KG_MODE] == KASKADE_MULTI, nv = 4U + kp->g[KG_MVOICES];
    char s[24];
    vg_clear(0x101114);
    vg_text("KASKADE P8", 14, 8, VG_BIG, 0xff5a36, VG_LEFT);
    vg_text(PAGES[page].title, 466, 12, VG_MED, 0xf2f2f2, VG_RIGHT);
    /* Programmname der gewählten Stimme */
    unsigned pi = kp->layer_preset[layer()];
    vg_text(pi < kaskade_preset_count() ? kaskade_preset_name(pi) : "INIT", 14, 44, VG_MED, 0xb8bcc6, VG_LEFT);
    /* Stimmen: ALL, V1–V6 */
    static const char *const vn[7] = {"ALL", "V1", "V2", "V3", "V4", "V5", "V6"};
    for (int i = 0; i < 7; i++) {
        int x = 190 + i * 40, y = 42, on = i && ((mask >> (i - 1)) & 1U), sl = i - 1 == target;
        int avail = !i || ((unsigned)i <= nv && (multi || i == 1));
        vg_round(x, y, 36, 22, 4, sl ? 0xff5a36 : on ? 0x2e5c3a : 0x23262d);
        vg_text(vn[i], x + 18, y + 5, VG_SMALL, sl ? 0x101114 : avail ? 0xe8e4dc : 0x5a5e68, VG_CENTER);
    }
    if (multi) vg_text("MULTI", 466, 28, VG_SMALL, 0x9be06a, VG_RIGHT);
    if (page == 0) {
        /* Browser: Kategorien links, Presets rechts */
        for (int c = 0; c < (int)kaskade_category_count(); c++) {
            int y = 76 + c * 20;
            if (c == cat) vg_rect(10, y - 2, 140, 19, 0x2a2b30);
            vg_text(kaskade_category_name((unsigned)c), 18, y, VG_SMALL, c == cat ? 0xffffff : 0x8b867d, VG_LEFT);
        }
        int n = (int)kaskade_category_size((unsigned)cat), first = sel < 5 ? 0 : sel - 5;
        if (n > 10 && first > n - 10) first = n - 10;
        for (int r = 0; r < 10 && first + r < n; r++) {
            int i = first + r, y = 76 + r * 20;
            if (i == sel) vg_rect(160, y - 2, 310, 19, 0xff5a36);
            vg_text(vg_itoa(i + 1, s), 170, y, VG_SMALL, i == sel ? 0x101114 : 0x77726a, VG_LEFT);
            vg_text(kaskade_preset_name(kaskade_category_first((unsigned)cat) + (unsigned)i), 200, y, VG_SMALL, i == sel ? 0x101114 : 0xddd8ce, VG_LEFT);
        }
    }
    /* Die vier Werte der Seite über den Encodern */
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
        int x = 12 + c * 117, y = page == 0 ? 286 : 110;
        if (page == 0) {
            vg_text(label, x, 280, VG_SMALL, p >= 64 && p != 255 ? 0xffb347 : 0x8b867d, VG_LEFT);
            vg_text(v, x, 294, VG_SMALL, COL[c], VG_LEFT);
        } else {
            vg_text(label, x, y, VG_SMALL, p >= 64 ? 0xffb347 : 0x8b867d, VG_LEFT);
            vg_text(v, x, y + 24, VG_BIG, COL[c], VG_LEFT);
            if (p != 253) vg_rect(x, y + 80, 104, 8, 0x2a2d35);
            vg_rect(x, y + 80, (int)(104.0f * fr), 8, COL[c]);
            vibe_led_ring(c, fr, 0);
        }
        vibe_link_encoder(c, label, v);
    }
    if (notice && vibe_frames() - notice_at < 72000) vg_text(notice, 466, 236, VG_MED, 0xffb347, VG_RIGHT);
    if (page == 1) vg_text("ENC 1 SLOT   ENC 2 LOAD   ENC 3 RIGHT = SAVE", 14, 210, VG_SMALL, 0x8b867d, VG_LEFT);
    if (page != 0) vg_text(multi && target < 0 ? "ALL: EDITS EVERY VOICE    AMBER = WHOLE INSTRUMENT" : "AMBER = WHOLE INSTRUMENT", 14, 236, VG_SMALL, 0x6a6e78, VG_LEFT);
    if (page) vg_text("<  >  PAGE     A  VOICE     B  PRESET     HOME  HELP", 14, 300, VG_SMALL, 0x5a5e68, VG_LEFT);
}
