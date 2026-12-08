/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Kaskade-Seiten im Bildschirm (wird von screen.c eingebunden).
 * K1–K4 ändern die vier Werte der Seite, PRESETS (Drehgeber 1) blättert die
 * Seiten, der Drehgeber rechts wählt die Stimme: ALL oder V1–V6. */
#include "kaskade.h"

#define KP_G(x) (64 + (x))
static const struct { const char *title; uint8_t p[4]; } k_pages[] = {
    {"PROGRAM", {255, 255, KP_G(KG_MODE), KP_G(KG_MVOICES)}},
#if KASKADE_USER_SLOTS
    {"USER SOUNDS", {253, 253, 253, 253}},   /* Platz, Laden, Speichern */
#endif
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
enum { K_PAGES = sizeof k_pages / sizeof k_pages[0] };
static unsigned k_page, k_cat, k_sel, k_user;
static int k_target;   /* -1: alle Stimmen (in groove_screen_init gesetzt) */

static unsigned is_kaskade(unsigned t) { return kaskade_track() == t; }
/* Die Kaskade-Spur nutzt ihre eigene Lautstärke; die Engine-Stimme bleibt auf 0. */
static unsigned track_volume(unsigned t, unsigned engine_volume)
{
    return is_kaskade(t) ? kaskade_patch_get()->g[KG_VOLUME] : engine_volume;
}
static void track_volume_edit(unsigned t, int delta)
{
    if (!delta) return;
    if (is_kaskade(t)) { kaskade_global_edit(KG_VOLUME, delta); groove_project_touch(); }
    else groove_control_edit(t, 0, delta, 0);
}
static const char *source_label(unsigned t, unsigned type)
{
    return is_kaskade(t) ? "KASKADE" : source_names[type < GROOVE_SOURCES ? type : 0];
}
#if KASKADE_HAS_MULTI
static unsigned k_layer(void) { return k_target < 0 ? 0U : (unsigned)k_target; }
static int k_voices(const struct kaskade_patch *kp) { int n = 4 + kp->g[KG_MVOICES]; return n < KASKADE_LAYERS ? n : KASKADE_LAYERS; }
#else
#define k_layer() 0U
#endif
static void k_value(unsigned col, const char **label, char value[12])
{
    const struct kaskade_patch *kp = kaskade_patch_get();
    unsigned p = k_pages[k_page].p[col];
    if (p == 255) {
        if (!col) { *label = "CATEGORY"; strncpy(value, kaskade_category_name(k_cat), 11); value[11] = 0; }
        else { *label = "PRESET"; decimal(value, (int)k_sel + 1, 2); }
        return;
    }
    if (p == 253) {
        static const char *const ul[4] = {"SLOT", "LOAD", "SAVE", ""};
        *label = ul[col];
        if (!col) decimal(value, (int)k_user + 1, 1); else strcpy(value, col < 3 ? "TURN" : "");
        return;
    }
    /* Auswahl mit Namen, sonst Reglerwert 0..max */
    const fm1_param_t *d = p >= 64 ? kaskade_global_param(p - 64) : kaskade_layer_param(p);
    unsigned v = p >= 64 ? kp->g[p - 64] : kp->l[k_layer()][p];
    *label = d->name;
    if (d->names) strcpy(value, d->names[v <= d->max ? v : 0]); else decimal(value, (int)v, 1);
}
static void k_sync_browser(void)
{
    /* Browser zeigt das zuletzt geladene Preset der gewählten Stimme */
    unsigned i = kaskade_patch_get()->layer_preset[k_layer()];
    if (i < kaskade_preset_count()) { k_cat = kaskade_preset_category(i); k_sel = i - kaskade_category_first(k_cat); }
}
static __attribute__((noinline)) void kaskade_draw(void)
{
    if (paint_rendering && paint_top + PAINT_ROWS <= 32) return;
    const struct kaskade_patch *kp = kaskade_patch_get();
    unsigned mask = kaskade_active_mask(), multi = kp->g[KG_MODE] == KASKADE_MULTI;
    if (!paint_rendering) {
        uint32_t sig = signature(k_page * 977U + (unsigned)(k_target + 1) * 31U + track, kp, sizeof *kp);
        sig = sig * 33U + mask; sig = sig * 33U + k_cat; sig = sig * 33U + k_sel; sig = sig * 33U + k_user;
        if (notice) sig = signature(sig, notice, (unsigned)strlen(notice));
        if (cache->middle_cache == sig) return;
        cache->middle_cache = sig;
    }
    paint_fill(0, 32, 240, 208, BACK);
    memset(cache->foot_cache, 0xff, sizeof cache->foot_cache);
    text(8, 36, "KASKADE", 2, colors[track], BACK);
    text(104, 40, "T", 1, colors[track], BACK); number(110, 40, track + 1, 1, 1, colors[track], BACK);
    number(196, 40, k_page + 1, 2, 1, TEXT, BACK); text(208, 40, "/", 1, DIM, BACK); number(214, 40, K_PAGES, 2, 1, TEXT, BACK);
    text(8, 56, k_pages[k_page].title, 1, ACCENT, BACK);
#if KASKADE_HAS_MULTI
    /* Stimmen: ALL, 1–6 – gefüllt = klingt, Rahmen = Bearbeitungsziel */
    unsigned nv = (unsigned)k_voices(kp);
    for (unsigned i = 0; i < 7; ++i) {
        unsigned x = 8 + i * 32, y = 68, sel = (int)i - 1 == k_target, on = i && (mask >> (i - 1)) & 1U;
        unsigned avail = !i || (i <= nv && (multi || k_target >= 0 || i == 1));
        uint16_t bg = sel ? colors[track] : on ? PANEL : BACK;
        paint_fill(x, y, 28, 15, bg);
        if (!sel) frame(x, y, 28, 15, avail ? DIM : PANEL);
        if (on) paint_fill(x + 22, y + 2, 4, 4, GREEN);
        static const char *const vn[7] = {"ALL", "V1", "V2", "V3", "V4", "V5", "V6"};
        text(x + 4, y + 4, vn[i], 1,
             sel ? BACK : avail ? TEXT : DIM, bg);
    }
#endif
    if (k_page == 0) {
        /* Browser: Liste der Kategorie, Auswahl hervorgehoben */
        unsigned n = kaskade_category_size(k_cat), first = k_sel < 2 ? 0 : k_sel - 2;
        if (n > 5 && first > n - 5) first = n - 5;
        for (unsigned r = 0; r < 5 && first + r < n; ++r) {
            unsigned i = kaskade_category_first(k_cat) + first + r, y = 90 + r * 17, at = first + r == k_sel;
            uint16_t bg = at ? PANEL : BACK;
            paint_fill(6, y, 228, 15, bg);
            number(10, y + 4, first + r + 1, 2, 1, at ? ACCENT : DIM, bg);
            text(30, y + 4, kaskade_preset_name(i), 1, at ? TEXT : DIM, bg);
        }
#if KASKADE_HAS_MULTI
        text(8, 178, k_target < 0 ? (multi ? "INTO ALL VOICES" : "WHOLE SOUND")
                                  : "INTO THIS VOICE", 1, DIM, BACK);
#endif
    } else {
        for (unsigned i = 0; i < 4; ++i) {
            unsigned p = k_pages[k_page].p[i], y = 92 + i * 22, value, mx;
            if (p == 253) break;
            const char *label; char shown[12];
            k_value(i, &label, shown);
            if (p >= 64) { value = kp->g[p - 64]; mx = kaskade_global_param(p - 64)->max; }
            else { value = kp->l[k_layer()][p]; mx = kaskade_layer_param(p)->max; }
            text(8, y, label, 1, p >= 64 ? AMBER : DIM, BACK);
            text(64, y, shown, 1, TEXT, BACK);
            paint_fill(140, y, 92, 8, PANEL);
            unsigned width = mx ? value * 92U / mx : 0;
            if (width) paint_fill(140, y, width, 8, colors[i]);
        }
        text(8, 182, multi && k_target < 0 ? "EDITS ALL VOICES" : "AMBER = GLOBAL", 1, DIM, BACK);
    }
    for (unsigned col = 0; col < 4; ++col) {
        const char *label; char value[12];
        k_value(col, &label, value);
        knob(col, label, value, colors[col]);
    }
    text(6, 231, notice ? notice : "PRESETS PAGE  K7 VOICE", 1, notice ? AMBER : DIM, BACK);
}
/* Drehgeber auf der Kaskade-Seite */
static void kaskade_controls(const struct fm1_controls *controls, uint32_t now)
{
    if (controls->encoders[1]) {
        k_page = (unsigned)clamp((int)k_page + controls->encoders[1], 0, K_PAGES - 1);
        if (!k_page) k_sync_browser();
    }
    const struct kaskade_patch *kp = kaskade_patch_get();
#if KASKADE_HAS_MULTI
    if (controls->encoders[6]) {
        int nv = k_voices(kp);
        int t = clamp(k_target + controls->encoders[6], -1, nv - 1);
        if (t >= 0 && kp->g[KG_MODE] != KASKADE_MULTI) {
            kaskade_global_edit(KG_MODE, KASKADE_MULTI - kp->g[KG_MODE]);
            notice = "MULTI MODE"; notice_until = now + 2000U;
        }
        k_target = t;
        if (!k_page) k_sync_browser();
    }
#endif
    for (unsigned col = 0; col < 4; ++col) {
        int d = controls->encoders[2 + col];
        if (!d) continue;
        unsigned p = k_pages[k_page].p[col];
#if KASKADE_USER_SLOTS
        if (p == 253) {
            if (!col) k_user = (unsigned)clamp((int)k_user + d, 0, KASKADE_USER_SLOTS - 1);
            else if (col == 1) {
                int r = kaskade_user_load(k_user);
                notice = r ? "EMPTY SLOT" : "LOADED";
                if (!r) { k_target = -1; groove_project_touch(); }
            } else if (col == 2 && d > 0) notice = kaskade_user_store(k_user) ? "SAVE FAILED" : "SAVED";
            notice_until = now + 1500U;
            continue;
        }
#endif
        if (p == 255) {
            if (!col) { k_cat = (unsigned)clamp((int)k_cat + d, 0, (int)kaskade_category_count() - 1); k_sel = 0; }
            else {
                k_sel = (unsigned)clamp((int)k_sel + d, 0, (int)kaskade_category_size(k_cat) - 1);
                kaskade_preset_load(kaskade_category_first(k_cat) + k_sel, k_target);
            }
            continue;
        }
        if (p >= 64) {
            const fm1_param_t *g = kaskade_global_param(p - 64);
            kaskade_global_edit(p - 64, g->names ? d : fm_encoder_delta(2 + col, (int16_t)d));
#if KASKADE_HAS_MULTI
            if (p - 64 == KG_MODE && kaskade_patch_get()->g[KG_MODE] != KASKADE_MULTI) k_target = -1;
            if (p - 64 == KG_MVOICES && k_target >= k_voices(kaskade_patch_get())) k_target = -1;
#endif
        } else {
            const fm1_param_t *l = kaskade_layer_param(p);
            kaskade_layer_edit(kp->g[KG_MODE] == KASKADE_MULTI ? k_target : -1, p, l->names ? d : fm_encoder_delta(2 + col, (int16_t)d));
        }
        groove_project_touch();
    }
}
/* Spur zu Kaskade machen oder davon lösen (SOURCE-Seite) */
static int kaskade_assign(unsigned t, unsigned on)
{
    struct groove_view v = {0};
    if (on) {
        unsigned old = kaskade_track();
        if (old < GROOVE_TRACKS && old != t) {
            groove_get_view(old, 0, &v);
            groove_control_edit(old, 0, 100 - (int)v.volume, 0);
        }
        if (groove_source_type(t) != GROOVE_PSG) { int r = groove_source_set(t, GROOVE_PSG); if (r) return r; }
        groove_get_view(t, 0, &v);
        groove_control_edit(t, 0, -(int)v.volume, 0);   /* Engine-Stimme der Spur stumm */
        kaskade_track_set(t);
        k_page = 0; k_target = -1; k_sync_browser();
    } else if (is_kaskade(t)) {
        kaskade_track_set(KASKADE_NONE);
        groove_get_view(t, 0, &v);
        groove_control_edit(t, 0, 100 - (int)v.volume, 0);
    }
    groove_project_touch();
    return 0;
}
