/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Kaskade-Seiten im Bildschirm (wird von screen.c eingebunden).
 * K1–K4 ändern die vier Werte der Seite, ALGORITHM blättert die Seiten.
 * Synth-Modus: SELECT wählt die Stimme (ALL, V1–V6), PRESETS blättert die Presets.
 * Groovebox: PRESETS wählt die Stimme. EDIT/ENV/LFO/FX springen auf Seiten. */
#include "kaskade.h"
#if KASKADE_SMK
#include "kaskade_smk.h"
#endif

#define KP_G(x) (64 + (x))
struct k_pg { const char *title; uint8_t p[4]; };
static const struct k_pg k_pages[] = {
    {"PROGRAM", {255, 255, KP_G(KG_MODE), KP_G(KG_MVOICES)}},
#if KASKADE_USER_SLOTS
    {"USER SOUNDS", {253, 253, 253, 253}},   /* Platz, Laden, Speichern */
#endif
    {"OSCILLATORS", {KL_O1OCT, KL_O1WAVE, KL_O2OCT, KL_O2WAVE}},
    {"OSC 2 / GLIDE", {KL_O2FREQ, KL_O2FINE, KL_SYNC, KL_GLIDE}},
    {"OSC 3", {KL_O3OCT, KL_O3WAVE, KL_O3TUNE, KL_M3}},
    {"MIXER", {KL_M1, KL_M2, KL_MSUB, KL_MNOISE}},
    {"LADDER FILTER", {KL_CUT, KL_RES, KL_DRIVE, KL_SLOPE}},
    {"FILTER MOD", {KL_FEG, KL_KBD, KL_HCUT, KL_MFB}},
    {"FILTER ENV", {KL_FA, KL_FD, KL_FS, KL_FR}},
    {"AMP ENV", {KL_AA, KL_AD, KL_AS, KL_AR}},
    {"LFO", {KL_LWAVE, KL_LRATE, KL_LPITCH, KL_LFILT}},
    {"POLY MOD", {KL_LPWM, KL_PMFE, KL_PMO2, KL_PMDEST}},
    {"VOICE", {KL_ANALOG, KL_VEL, KP_G(KG_UDET), KP_G(KG_BEND)}},
#if KASKADE_VOICES_N > 6
    {"OUTPUT", {KL_LEVEL, KP_G(KG_DIST), 250, 250}},   /* VOLUME entfernt: LEVEL und MASTER reichen */
#else
    {"OUTPUT", {KL_LEVEL, KP_G(KG_DIST), KP_G(KG_VOLUME), 250}},   /* 250: leer (SPREAD entfernt) */
#endif
    {"MOD FX", {KP_G(KG_FX), KP_G(KG_FXMIX), KP_G(KG_FXRATE), KP_G(KG_FXDEPTH)}},
    {"DELAY", {KP_G(KG_DLYMIX), KP_G(KG_DLYDIV), KP_G(KG_DLYFB), 252}},   /* 252: Tempo */
#if KASKADE_VOICES_N > 6
    {"REVERB", {KP_G(KG_RVMIX), KP_G(KG_RVDEC), 250, 250}},   /* Hall: nur Kaskade Raw (zwei Kerne) */
#endif
};
/* Drum-Kit auf der gewählten Ebene (OSC1 WAV 61..80): eigene, kürzere Seitenfolge */
static const struct k_pg k_dpages[] = {
    {"PROGRAM", {255, 255, KP_G(KG_MODE), KP_G(KG_MVOICES)}},
#if KASKADE_USER_SLOTS
    {"USER SOUNDS", {253, 253, 253, 253}},
#endif
    {"DRUM KIT", {KL_O1WAVE, KL_O2FREQ, KL_AD, KL_CUT}},
    {"DRUM SHAPE", {KL_RES, KL_DRIVE, KL_VEL, KL_O2FINE}},
#if KASKADE_VOICES_N > 6
    {"OUTPUT", {KL_LEVEL, KP_G(KG_DIST), 250, 250}},
#else
    {"OUTPUT", {KL_LEVEL, KP_G(KG_DIST), KP_G(KG_VOLUME), 250}},
#endif
    {"MOD FX", {KP_G(KG_FX), KP_G(KG_FXMIX), KP_G(KG_FXRATE), KP_G(KG_FXDEPTH)}},
    {"DELAY", {KP_G(KG_DLYMIX), KP_G(KG_DLYDIV), KP_G(KG_DLYFB), 252}},
#if KASKADE_VOICES_N > 6
    {"REVERB", {KP_G(KG_RVMIX), KP_G(KG_RVDEC), 250, 250}},
#endif
};
enum { K_PAGES_S = sizeof k_pages / sizeof k_pages[0], K_PAGES_D = sizeof k_dpages / sizeof k_dpages[0] };
static unsigned k_page, k_cat, k_sel, k_user;
static int k_target;   /* -1: alle Stimmen (in groove_screen_init gesetzt) */
static unsigned k_layer_sel(void) { return k_target < 0 ? 0U : (unsigned)k_target; }
static unsigned k_is_drum(void) { return kaskade_patch_get()->l[KASKADE_HAS_MULTI ? k_layer_sel() : 0U][KL_O1WAVE] > 60; }
static const struct k_pg *k_pgs(void) { return k_is_drum() ? k_dpages : k_pages; }
static unsigned k_npages(void) { return k_is_drum() ? K_PAGES_D : K_PAGES_S; }
#define KPG(i) (k_pgs()[i])
#define K_PAGES k_npages()
/* Seite noch gültig? Wechsel Synth <-> Drums: auf die passende Seite (gleicher Titel, sonst Klang-Seite) */
static void k_page_fix(void)
{
    static unsigned was = 2;
    unsigned d = k_is_drum();
    if (d == was && k_page < k_npages()) return;
    if (was != 2 && d != was) {
        const char *t = (was ? k_dpages : k_pages)[k_page < (was ? K_PAGES_D : K_PAGES_S) ? k_page : 0].title;
        unsigned to = 2U - !KASKADE_USER_SLOTS;   /* OSCILLATORS / DRUM KIT */
        if (!k_page) to = 0;
        for (unsigned i = 0; i < k_npages(); ++i) if (!strcmp(k_pgs()[i].title, t)) to = i;
        k_page = to;
    }
    was = d;
    if (k_page >= k_npages()) k_page = k_npages() - 1U;
}
/* Beschriftung im Drum-Modus: dieselben Speicherplätze, andere Bedeutung */
static const char *k_dlabel(unsigned p, const char *name)
{
    if (!k_is_drum()) return name;
    switch (p) {
    case KL_O1WAVE: return "KIT"; case KL_O2FREQ: return "TUNE"; case KL_O2FINE: return "FINE";
    case KL_AD: return "DECAY"; case KL_CUT: return "TONE"; case KL_RES: return "SNAP"; default: return name;
    }
}

static unsigned is_kaskade(unsigned t) { return kaskade_track() == t; }
static unsigned k_bpm(void) { struct groove_view v = {0}; groove_get_view(0, 0, &v); return v.tempo; }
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
static int k_voices(const struct kaskade_patch *kp) { int n = (int)kaskade_voice_count(kp->g[KG_MVOICES]); return n < KASKADE_LAYERS ? n : KASKADE_LAYERS; }
#else
#define k_layer() 0U
#endif
static const char *k_unit;   /* Einheit des zuletzt mit k_value gelesenen Werts */
static void k_value(unsigned col, const char **label, char value[12])
{
    const struct kaskade_patch *kp = kaskade_patch_get();
    k_unit = "";
    unsigned p = KPG(k_page).p[col];
    if (p == 255) {
        if (!col) { *label = "CATEGORY"; strncpy(value, kaskade_category_name(k_cat), 11); value[11] = 0; }
        else { *label = "PRESET"; decimal(value, (int)k_sel + 1, 2); }
        return;
    }
    if (p == 250) { *label = ""; value[0] = 0; return; }
    if (p == 252) { *label = "TEMPO"; decimal(value, (int)k_bpm(), 1); k_unit = "BPM"; return; }
    if (p == 253) {
        static const char *const ul[4] = {"SLOT", "LOAD", "SAVE", "PRESET"};
        *label = ul[col];
        if (!col) decimal(value, (int)k_user + 1, 1); else strcpy(value, col < 3 ? "TURN" : "+/-");
        return;
    }
    /* Echte Einheiten: Hz, ms/s, dB, Halbtöne, Oktaven, % */
    const fm1_param_t *d = p >= 64 ? kaskade_global_param(p - 64) : kaskade_layer_param(p);
    unsigned v = p >= 64 ? kp->g[p - 64] : kp->l[k_layer()][p];
    *label = k_dlabel(p, d->name);
    k_unit = kaskade_format(p, v, value);
    if (p < 64 && k_is_drum()) {   /* Drum-Makros als Prozent / Abweichung */
        if (p == KL_AD) { int pct = 0; float m = 1.0f; int st = (int)v - 83; while (st >= 24) { m *= 2.0f; st -= 24; } while (st < 0) { m *= 0.5f; st += 24; }
                          m *= 1.0f + (float)st / 24.0f * 0.9f; pct = (int)(m * 100.0f + 0.5f); decimal(value, pct, 1); k_unit = "%"; }
        else if (p == KL_CUT) { int t = (int)v - 92; value[0] = t > 0 ? '+' : t < 0 ? '-' : ' '; decimal(value + (t != 0), t < 0 ? -t : t, 1); if (!t) strcpy(value, "0"); k_unit = ""; }
        else if (p == KL_RES) { int t = (int)v - 20; value[0] = t > 0 ? '+' : '-'; decimal(value + (t != 0), t < 0 ? -t : t, 1); if (!t) strcpy(value, "0"); k_unit = ""; }
        else if (p == KL_O1WAVE && v <= 60) { strcpy(value, "SYNTH"); k_unit = ""; }
    }
}
static void k_sync_browser(void)
{
    /* Browser zeigt das zuletzt geladene Preset der gewählten Stimme */
    unsigned i = kaskade_patch_get()->layer_preset[k_layer()];
    if (i < kaskade_preset_count()) { k_cat = kaskade_preset_category(i); k_sel = i - kaskade_category_first(k_cat); }
}
/* ---- Optik im Stil eines Prophet-Panels der 80er: schwarz, cremefarbene Beschriftung,
 *      Holzwangen, rote 7-Segment-Programmanzeige, rote Stimmen-LEDs, Drehknöpfe ---- */
enum { K_CREAM = 0xf79a, K_LINE = 0x9490, K_LED = 0xf862, K_LEDOFF = 0x3000, K_WOOD = 0x69e3, K_WOODD = 0x4942,
       K_KNOB = 0x2945, K_RIM = 0x6b6d, K_SEL = 0x4800 };
static void k_disc(int cx, int cy, int r, uint16_t c)
{
    for (int dy = -r; dy <= r; ++dy) {
        int w = r;
        while (w * w + dy * dy > r * r) --w;
        paint_fill((unsigned)(cx - w), (unsigned)(cy + dy), (unsigned)(2 * w + 1), 1, c);
    }
}
static void k_ctext(int cx, int y, const char *t, uint16_t c)
{
    text((unsigned)(cx - 3 * (int)strlen(t)), (unsigned)y, t, 1, c, BACK);
}
static void k_seg7(unsigned x, unsigned y, unsigned d)
{
    static const uint8_t m[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    static const uint8_t r[7][4] = {{2, 0, 6, 2}, {8, 2, 2, 7}, {8, 11, 2, 7}, {2, 18, 6, 2}, {0, 11, 2, 7}, {0, 2, 2, 7}, {2, 9, 6, 2}};
    for (unsigned i = 0; i < 7; ++i) paint_fill(x + r[i][0], y + r[i][1], r[i][2], r[i][3], (m[d % 10] >> i) & 1 ? K_LED : K_LEDOFF);
}
/* Abschnittslinie mit Titel, wie die Felder auf der Frontplatte */
static void k_section(unsigned y, const char *t)
{
    paint_fill(9, y + 3, 222, 1, K_LINE);
    text(14, y, " ", 1, K_CREAM, BACK);
    text(20, y, t, 1, K_CREAM, BACK);
    text(20 + 6 * (unsigned)strlen(t), y, " ", 1, K_CREAM, BACK);
}
/* Holzwangen links und rechts (6 px): Maserung aus drei Tönen, innen eine dunkle Kante */
static void k_cheeks(unsigned top)
{
    for (unsigned y = top; y < 240; y += 2) {
        unsigned g = (y * 7 / 5 + (y >> 4)) % 9;
        uint16_t c = g < 2 ? K_WOODD : g < 6 ? K_WOOD : 0x7a84;
        paint_fill(0, y, 5, 2, c); paint_fill(235, y, 5, 2, c);
    }
    paint_fill(5, top, 1, 240 - top, 0x2902); paint_fill(234, top, 1, 240 - top, 0x2902);
}
/* Das Kaskade-Logo: sechs Stufen wie ein Wasserfall, von Creme nach Rot.
 * n = wie viele Stufen schon gezeichnet sind (Startanimation), x/y = obere linke Ecke */
static void k_logo(unsigned x, unsigned y, unsigned n)
{
    static const uint16_t c[6] = {0xf79a, 0xfe8f, 0xfd88, 0xfbc5, 0xf8a3, 0xa8a1};
    for (unsigned i = 0; i < 6; ++i) {
        unsigned sx = x + i * 22, sy = y + i * 14;
        uint16_t col = i < n ? c[i] : BACK;
        paint_fill(sx, sy, 66, 8, col);                       /* Stufe */
        if (i < 5) paint_fill(sx + 60, sy + 8, 6, 6, col);    /* Überlauf zur nächsten */
    }
}
static __attribute__((noinline)) void kaskade_draw(void)
{
    k_page_fix();
    if (paint_rendering && paint_top + PAINT_ROWS <= 32) return;
    const struct kaskade_patch *kp = kaskade_patch_get();
    unsigned mask = kaskade_active_mask(), multi = kp->g[KG_MODE] == KASKADE_MULTI;
    if (!paint_rendering) {
        uint32_t sig = signature(k_page * 977U + (unsigned)(k_target + 1) * 31U + track, kp, sizeof *kp);
        sig = sig * 33U + mask; sig = sig * 33U + k_bpm(); sig = sig * 33U + k_cat;   /* Tempo: Regler auf der DELAY-Seite */ sig = sig * 33U + k_sel; sig = sig * 33U + k_user;
        if (notice) sig = signature(sig, notice, (unsigned)strlen(notice));
        if (cache->middle_cache == sig) return;
        cache->middle_cache = sig;
    }
    paint_fill(0, 32, 240, 208, BACK);
    memset(cache->foot_cache, 0xff, sizeof cache->foot_cache);
    k_cheeks(32);
    /* Kopf: Seitentitel groß (Programmliste: Kategorie), rechts die Programmnummer */
    if (!KASKADE_SYNTH) { text(132, 36, "T", 1, K_LINE, BACK); number(138, 36, track + 1, 1, 1, K_CREAM, BACK); }
    const char *ttl = k_page ? KPG(k_page).title : kaskade_category_name(k_cat);
    text(10, 38, ttl, strlen(ttl) <= 14 ? 2 : 1, K_CREAM, BACK);
    unsigned pi = kp->layer_preset[k_layer()], pn = pi < kaskade_preset_count() ? pi - kaskade_category_first(kaskade_preset_category(pi)) + 1 : 0;
    paint_fill(190, 34, 44, 24, K_SEL);
    k_seg7(198, 36, pn / 10); k_seg7(214, 36, pn);
    /* zweite Zeile klein: Seite x/15 und die sechs Stimmen (leuchtet = klingt, Rahmen = Bearbeitungsziel) */
    paint_fill(9, 59, 222, 1, K_LINE);
    text(10, 64, "PAGE", 1, K_LINE, BACK);
    number(36, 64, k_page + 1, 2, 1, K_CREAM, BACK); text(48, 64, "/", 1, K_LINE, BACK); number(54, 64, K_PAGES, 2, 1, K_LINE, BACK);
#if KASKADE_HAS_MULTI
    unsigned nv = (unsigned)k_voices(kp);
    for (unsigned i = 1; i <= 6; ++i) {
        unsigned x = 84 + (i - 1) * 25, y = 64, sel = (int)i - 1 == k_target;
        unsigned avail = i <= nv && (multi || kaskade_routed() || i == 1);
        if (sel) frame(x - 3, y - 3, 23, 14, K_CREAM);
        paint_fill(x, y + 1, 6, 5, (mask >> (i - 1)) & 1U ? K_LED : K_LEDOFF);
        number(x + 9, y, (int)i, 1, 1, avail ? K_CREAM : K_LINE, BACK);
    }
    if (k_target < 0 && (multi || kaskade_routed())) text(236 - 18, 64, "ALL", 1, K_CREAM, BACK);
#endif
    if (k_page == 0) {
        /* Programmliste: gewählte Zeile wie ein beleuchtetes Feld */
        unsigned n = kaskade_category_size(k_cat), first = k_sel < 3 ? 0 : k_sel - 3;
        if (n > 7 && first > n - 7) first = n - 7;
        for (unsigned r = 0; r < 7 && first + r < n; ++r) {
            unsigned i = kaskade_category_first(k_cat) + first + r, y = 80 + r * 21, at = first + r == k_sel;
            uint16_t bg = at ? K_SEL : BACK;
            paint_fill(8, y - 1, 224, 19, bg);
            number(12, y + 5, first + r + 1, 2, 1, K_LED, bg);
            text(32, y + 1, kaskade_preset_name(i), 2, at ? K_CREAM : K_LINE, bg);   /* große Schrift */
        }
    } else if (KPG(k_page).p[0] != 253) {
        /* Vier Drehknöpfe mit Zeiger, Name darunter, Wert in Rot */
        for (unsigned i = 0; i < 4; ++i) {
            static const int8_t dir[28][2] = {{-7,7},{-8,6},{-9,4},{-10,3},{-10,1},{-10,-1},{-10,-3},{-9,-4},{-8,-6},{-7,-7},{-6,-8},{-4,-9},{-3,-10},{-1,-10},
                                              {1,-10},{3,-10},{4,-9},{6,-8},{7,-7},{8,-6},{9,-4},{10,-3},{10,-1},{10,1},{10,3},{9,4},{8,6},{7,7}};
            unsigned p = KPG(k_page).p[i], value, mx;
            int cx = 36 + 56 * (int)i, cy = 102;
            const char *label; char shown[12];
            if (p == 250) continue;
            k_value(i, &label, shown);
            if (p == 252) { value = k_bpm() - 30U; mx = 270; }
            else if (p >= 64) { value = kp->g[p - 64]; mx = kaskade_global_param(p - 64)->max; }
            else { value = kp->l[k_layer()][p]; mx = kaskade_layer_param(p)->max; }
            for (unsigned k = 0; k < 28; k += 3) paint_fill((unsigned)(cx + dir[k][0] * 25 / 10), (unsigned)(cy + dir[k][1] * 25 / 10), 2, 2, K_LINE);
            k_disc(cx, cy, 20, K_RIM);
            k_disc(cx, cy, 17, K_KNOB);
            const int8_t *d = dir[mx ? value * 27U / mx : 0];
            line(cx, cy, cx + d[0] * 16 / 10, cy + d[1] * 16 / 10, K_CREAM);
            line(cx + 1, cy, cx + 1 + d[0] * 16 / 10, cy + d[1] * 16 / 10, K_CREAM);
            line(cx, cy + 1, cx + d[0] * 16 / 10, cy + 1 + d[1] * 16 / 10, K_CREAM);
            k_ctext(cx, 132, label, p >= 64 && p != 252 ? AMBER : K_CREAM);
            /* Wert so groß wie möglich: bis 2 Zeichen dreifach, bis 4 doppelt (Spalten 56 px) */
            unsigned len = (unsigned)strlen(shown), sc = len <= 2 ? 3 : len <= 4 ? 2 : 1;
            text((unsigned)(cx - 3 * (int)sc * (int)len), sc == 3 ? 144 : sc == 2 ? 148 : 151, shown, sc, K_LED, BACK);
            k_ctext(cx, 170, k_unit, K_LINE);
        }
        /* Kurvenfenster: Hüllkurve bzw. Filterverlauf, wie auf einem kleinen Oszilloskop */
        unsigned p0 = KPG(k_page).p[0];
        if (p0 == KL_O1OCT || p0 == KL_O3OCT || p0 == KL_LWAVE || p0 == KL_M1 || p0 == KP_G(KG_DLYMIX)) {
            const uint8_t *L = kp->l[k_layer()];
            frame(14, 186, 212, 44, K_LEDOFF);
            if (p0 == KL_M1) {
                /* Mixer: vier Pegelbalken (OSC1, OSC2, SUB, NOISE) */
                static const uint8_t m[4] = {KL_M1, KL_M2, KL_MSUB, KL_MNOISE};
                for (unsigned i = 0; i < 4; ++i) {
                    unsigned h = L[m[i]] * 40U / 100U;
                    paint_fill(26 + i * 52, 188, 36, 40, K_LEDOFF);
                    paint_fill(26 + i * 52, 228 - h, 36, h, K_LED);
                }
            } else if (p0 == KP_G(KG_DLYMIX)) {
                /* Delay: Echos, im Abstand der Notenlänge, mit dem Feedback abklingend */
                static const uint8_t gap[5] = {12, 16, 24, 36, 48};
                float a = kp->g[KG_DLYMIX] / 100.0f;
                paint_fill(18, 188, 3, 40, K_CREAM);
                for (unsigned x = 18 + gap[kp->g[KG_DLYDIV] % 5]; x < 222 && a > 0.04f; x += gap[kp->g[KG_DLYDIV] % 5]) {
                    unsigned h = (unsigned)(a * 40.0f);
                    paint_fill(x, 228 - h, 3, h, K_LED);
                    a *= kp->g[KG_DLYFB] / 110.0f;
                }
            } else {
                /* Wellenform: Oszillatoren 1 und 2 nebeneinander bzw. LFO, je zwei Perioden */
                unsigned two = p0 == KL_O1OCT, o3 = p0 == KL_O3OCT;
                for (unsigned o = 0; o <= two; ++o) {
                    int x0 = two ? 16 + (int)o * 106 : 16, w = two ? 102 : 208, py = 208;
                    float wv = o3 ? L[KL_O3WAVE] / 20.0f : two ? L[o ? KL_O2WAVE : KL_O1WAVE] / 20.0f : 0;
                    for (int x = 0; x <= w; x += 2) {
                        float t = (float)x / (float)w * 2.0f; t -= (float)(int)t;
                        float y;
                        if (!two && !o3) {
                            static const int8_t sh[8] = {6, -3, 8, -7, 2, -8, 5, -1};
                            unsigned lw = L[KL_LWAVE];
                            y = lw == 0 ? (t < 0.5f ? 4.0f * t - 1.0f : 3.0f - 4.0f * t) : lw == 1 ? (t < 0.5f ? 1.0f : -1.0f)
                              : lw == 2 ? 1.0f - 2.0f * t : lw == 3 ? 2.0f * t - 1.0f : sh[(x * 8 / (w + 1)) & 7] / 8.0f;
                        } else {
                            float tri = t < 0.5f ? 4.0f * t - 1.0f : 3.0f - 4.0f * t, saw = 2.0f * t - 1.0f;
                            float pw = wv > 2.0f ? 0.5f - 0.42f * (wv - 2.0f) : 0.5f, sq = t < pw ? 1.0f : -1.0f;
                            y = wv < 1.0f ? tri + (saw - tri) * wv : wv < 2.0f ? saw + (sq - saw) * (wv - 1.0f) : sq;
                        }
                        int ny = 208 - (int)(y * 18.0f);
                        if (x) line(x0 + x - 2, py, x0 + x, ny, K_LED);
                        py = ny;
                    }
                }
            }
        } else if (p0 == KL_FA || p0 == KL_AA || p0 == KL_CUT) {
            const uint8_t *v = kp->l[k_layer()] + p0;
            frame(14, 186, 212, 44, K_LEDOFF);
            if (p0 == KL_CUT) {
                int xc = 24 + v[0] * 202 / 127, top = 202 - v[1] / 7, end = xc + 6 + (3 - v[3]) * 8;
                line(16, 202, xc - 8, 202, K_LED); line(xc - 8, 202, xc, top, K_LED);
                line(xc, top, end > 224 ? 224 : end, end > 224 ? 214 : 228, K_LED);
            } else {
                int x1 = 16 + v[0] * 50 / 127, x2 = x1 + v[1] * 50 / 127, sy = 228 - v[2] * 40 / 100, x3 = x2 + 40;
                line(16, 228, x1, 188, K_LED); line(x1, 188, x2, sy, K_LED);
                line(x2, sy, x3, sy, K_LED); line(x3, sy, x3 + v[3] * 50 / 127, 228, K_LED);
            }
        } else
        text(10, 200, multi && k_target < 0 ? "EDITS ALL VOICES" : "AMBER = WHOLE SOUND", 1, K_LINE, BACK);
    } else {
        text(14, 96, "SLOT", 1, K_LINE, BACK);
        k_seg7(48, 92, k_user + 1);
        text(80, 98, "OF 6 OWN SOUNDS", 1, K_CREAM, BACK);
        text(14, 128, "K2 TURN = LOAD", 1, K_CREAM, BACK);
        text(14, 144, "K3 RIGHT = SAVE", 1, K_CREAM, BACK);
        text(14, 164, "K4 RIGHT = OVERWRITE PRESET", 1, AMBER, BACK);
        text(14, 176, "K4 LEFT = ORIGINAL PRESET", 1, K_LINE, BACK);
    }
    /* Untere Wertezeile nur, wo keine Drehknöpfe gezeichnet sind (Programmliste, USER) */
    if (k_page == 0) {
        /* Modus und Stimmen klein, darunter die Belegung der Regler */
        static const char *const mn[4] = {"POLY", "MONO", "UNISON", "MULTI"};
        text(10, 232, "MODE", 1, K_LINE, BACK); text(40, 232, kaskade_routed() ? "LOOPS" : mn[kp->g[KG_MODE] & 3], 1, K_LED, BACK);
        text(100, 232, "VOICES", 1, K_LINE, BACK); number(142, 232, (int)kaskade_voice_count(kp->g[KG_MVOICES]), 2, 1, K_LED, BACK);
    }
    if (KPG(k_page).p[0] == 253)
        for (unsigned col = 0; col < 4; ++col) {
            const char *label; char value[12];
            k_value(col, &label, value);
            if (k_unit[0] && strlen(value) + strlen(k_unit) < 10) strcat(value, k_unit);
            knob(col, label, value, K_LED);
        }
    if (notice) { paint_fill(8, 230, 224, 10, BACK); text(10, 231, notice, 1, AMBER, BACK); }   /* nur Meldungen */
}
/* ein Wert der Seite pg mit Knopf col ändern (K1–K4; auf dem SMK auch K5–K8 für die nächste Seite) */
static void k_col_edit(unsigned pg, unsigned col, int d, uint32_t now)
{
    const struct kaskade_patch *kp = kaskade_patch_get();
    unsigned p = KPG(pg).p[col];
#if KASKADE_USER_SLOTS
    if (p == 253) {
        if (!col) k_user = (unsigned)clamp((int)k_user + d, 0, KASKADE_USER_SLOTS - 1);
        else if (col == 1) {
            int r = kaskade_user_load(k_user);
            notice = r ? "EMPTY SLOT" : "LOADED";
            if (!r) { k_target = -1; groove_project_touch(); }
        } else if (col == 2 && d > 0) notice = kaskade_user_store(k_user) ? "SAVE FAILED" : "SAVED";
        else if (col == 3) {
            /* Werk-Preset der gewählten Stimme: rechts überschreiben, links Original */
            int r = d > 0 ? kaskade_factory_store(k_target) : kaskade_factory_reset(k_target);
            notice = r == 1 ? "NO FACTORY PRESET LOADED" : r ? "FAILED" : d > 0 ? "PRESET OVERWRITTEN" : "ORIGINAL PRESET BACK";
        }
        notice_until = now + 1500U;
        return;
    }
#endif
    if (p == 250) return;
    if (p == 252) { groove_tempo_edit(d); return; }
    if (p == 255) {
        if (!col) {   /* neue Kategorie: ihr erster Klang ist sofort geladen */
            k_cat = (unsigned)clamp((int)k_cat + d, 0, (int)kaskade_category_count() - 1); k_sel = 0;
            kaskade_preset_load(kaskade_category_first(k_cat), k_target); groove_project_touch();
        }
        else {
            k_sel = (unsigned)clamp((int)k_sel + d, 0, (int)kaskade_category_size(k_cat) - 1);
            kaskade_preset_load(kaskade_category_first(k_cat) + k_sel, k_target);
        }
        return;
    }
    if (p >= 64) {
        const fm1_param_t *g = kaskade_global_param(p - 64);
        /* Beschleunigung nur bei feinen Bereichen (über 100 Stufen); sonst springt z. B. die 0 weg */
        kaskade_global_edit(p - 64, g->names || g->max <= 100 ? d : fm_encoder_delta(2 + col, (int16_t)d));
#if KASKADE_HAS_MULTI
        if (p - 64 == KG_MODE && kaskade_patch_get()->g[KG_MODE] != KASKADE_MULTI) k_target = -1;
        if (p - 64 == KG_MVOICES && k_target >= k_voices(kaskade_patch_get())) k_target = -1;
#endif
    } else if (p == KL_O1WAVE) {
        /* Synth-Seite: Wellenform bis PLS (60); Drum-Seite: Kit 1..20, ganz links (60) zurück zum Synth */
        int t = kp->g[KG_MODE] == KASKADE_MULTI || kaskade_routed() ? k_target : -1, drum = k_is_drum();
        int v = (int)kp->l[t < 0 ? 0 : t][KL_O1WAVE] + d;
        v = drum ? clamp(v, 60, 60 + (int)kaskade_kit_count()) : clamp(v, 0, 60);
        kaskade_layer_value(t, KL_O1WAVE, (unsigned)v);
    } else {
        const fm1_param_t *l = kaskade_layer_param(p);
        kaskade_layer_edit(kp->g[KG_MODE] == KASKADE_MULTI || kaskade_routed() ? k_target : -1, p, l->names || l->max <= 100 ? d : fm_encoder_delta(2 + col, (int16_t)d));
    }
    groove_project_touch();
}
/* Drehgeber auf der Kaskade-Seite */
static void kaskade_controls(const struct fm1_controls *controls, uint32_t now)
{
    k_page_fix();
    if (controls->encoders[1]) {
        k_page = (unsigned)clamp((int)k_page + controls->encoders[1], 0, K_PAGES - 1);
        if (!k_page) k_sync_browser();
    }
    const struct kaskade_patch *kp = kaskade_patch_get();
#if KASKADE_SYNTH
    /* PRESETS blättert durch alle Presets (über Kategorien hinweg) */
    if (controls->encoders[6]) {
        unsigned cur = kp->layer_preset[k_layer()], n = kaskade_preset_count();
        int i = cur < n ? (int)cur + controls->encoders[6] : 0;
        i = clamp(i, 0, (int)n - 1);
        kaskade_preset_load((unsigned)i, k_target); k_sync_browser(); groove_project_touch();
        kp = kaskade_patch_get();
    }
#define K_VOICE_ENC 0
#else
#define K_VOICE_ENC 6
#endif
#if KASKADE_HAS_MULTI
    if (controls->encoders[K_VOICE_ENC]) {
        int nv = k_voices(kp);
        int t = clamp(k_target + controls->encoders[K_VOICE_ENC], -1, nv - 1);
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
        if (d) k_col_edit(k_page, col, d, now);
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
#if KASKADE_SMK
/* ---- SMK-37: Fader, K5–K8 und die Klangwahl auf den Pads ----
 * Fader-Bank A: CUTOFF, RESONANZ, FILTER-HÜLLKURVE, LEVEL; Bank B: Amp-Hüllkurve A D S R.
 * Ein Fader übernimmt erst, wenn er den aktuellen Wert erreicht (Pickup): nach einem Presetwechsel,
 * einem Bankwechsel oder einer Änderung am Drehknopf springt nichts. */
static const uint8_t k_fad[2][4] = {{KL_CUT, KL_RES, KL_FEG, KL_LEVEL}, {KL_AA, KL_AD, KL_AS, KL_AR}};
static const uint8_t k_fad_d[2][4] = {{KL_CUT, KL_RES, KL_DRIVE, KL_LEVEL}, {KL_O2FREQ, KL_AD, KL_VEL, KL_O2FINE}};   /* Drum-Kit */
static int k_fad_target(void)
{
    const struct kaskade_patch *kp = kaskade_patch_get();
    return kp->g[KG_MODE] == KASKADE_MULTI || kaskade_routed() ? k_target : -1;
}
static void kaskade_smk_faders(const struct kaskade_smk_input *in, uint32_t now)
{
    static uint8_t bank = 0xff, armed, mine[4], last_pos[4];
    const struct kaskade_patch *kp = kaskade_patch_get();
    if (in->fader_bank != bank) { bank = in->fader_bank; armed = 0; }
    for (unsigned i = 0; i < 4; ++i) {
        unsigned p = (k_is_drum() ? k_fad_d : k_fad)[bank & 1][i];
        const fm1_param_t *d = kaskade_layer_param(p);
        const char *dname = k_dlabel(p, d->name);
        unsigned cur = kp->l[k_layer()][p], max = d->max ? d->max : 1;
        unsigned want = (in->fader[i] * max + 63U) / 127U;
        if ((armed >> i & 1U) && cur != mine[i]) armed &= (uint8_t)~(1U << i);   /* anderswo geändert */
        if (!(in->fader_moved >> i & 1U)) { last_pos[i] = in->fader[i]; continue; }
        if (!(armed >> i & 1U)) {
            /* Pickup: der Fader muss den Wert erreichen oder überqueren */
            unsigned was = (last_pos[i] * max + 63U) / 127U;
            int a = (int)was - (int)cur, b = (int)want - (int)cur;
            if (b == 0 || (a < 0) != (b < 0) || (b < 0 ? -b : b) * 32 <= (int)max) armed |= (uint8_t)(1U << i);
            else {
                static char m[32];
                strcpy(m, dname); strcat(m, b > 0 ? " - FADER DOWN" : " - FADER UP");
                notice = m; notice_until = now + 900U;
            }
        }
        last_pos[i] = in->fader[i];
        if (!(armed >> i & 1U)) continue;
        if (want != cur) { kaskade_layer_edit(k_fad_target(), p, (int)want - (int)cur); groove_project_touch(); }
        kp = kaskade_patch_get();
        mine[i] = (uint8_t)kp->l[k_layer()][p];
        {
            static char m[32]; char v[12];
            const char *u = kaskade_format(p, mine[i], v);
            strcpy(m, dname); strcat(m, " "); strcat(m, v); if (u && u[0] && strlen(m) + strlen(u) < 30) strcat(m, u);
            notice = m; notice_until = now + 1200U;
        }
    }
}
/* K5–K8 ändern die vier Werte der nächsten Seite; die Meldung zeigt Name und Wert */
static void kaskade_smk_next(const struct kaskade_smk_input *in, uint32_t now)
{
    unsigned pg = k_page + 1U;
    if (pg >= K_PAGES) return;
    for (unsigned col = 0; col < 4; ++col) {
        if (!in->next[col]) continue;
        unsigned p = KPG(pg).p[col];
        k_col_edit(pg, col, in->next[col], now);
        if (p == 250 || p == 253 || p == 255) continue;
        const char *label; char value[12]; static char m[40];
        unsigned keep = k_page; k_page = pg; k_value(col, &label, value); k_page = keep;
        strcpy(m, KPG(pg).title); strcat(m, ": "); strcat(m, label); strcat(m, " ");
        if (strlen(m) + strlen(value) < 34) strcat(m, value);
        if (k_unit[0] && strlen(m) + strlen(k_unit) < 38) strcat(m, k_unit);
        notice = m; notice_until = now + 1500U;
    }
}
/* PATCH halten: obere Reihe = Kategorien, untere = Klänge der Kategorie. Pad 8 (rechts) jeder Reihe
 * blättert weiter, wenn es mehr als sieben gibt. */
static unsigned k_pick_cpage, k_pick_ppage;
static void kaskade_smk_pick(unsigned pick, uint32_t now)
{
    unsigned nc = kaskade_category_count();
    for (unsigned pad = 0; pad < 16; ++pad) {
        if (!(pick >> pad & 1U)) continue;
        if (pad >= 8) {
            unsigned i = pad - 8;
            if (i == 7 && nc > 7) { k_pick_cpage = (k_pick_cpage + 1U) * 7U < nc ? k_pick_cpage + 1U : 0; continue; }
            unsigned c = (nc > 7 ? k_pick_cpage * 7U : 0) + i;
            if (c >= nc) continue;
            k_cat = c; k_sel = 0; k_pick_ppage = 0;
            kaskade_preset_load(kaskade_category_first(k_cat), k_target); groove_project_touch();
        } else {
            unsigned n = kaskade_category_size(k_cat);
            if (pad == 7 && n > 8) { k_pick_ppage = (k_pick_ppage + 1U) * 7U < n ? k_pick_ppage + 1U : 0; continue; }
            unsigned s = (n > 8 ? k_pick_ppage * 7U : 0) + pad;
            if (s >= n) continue;
            k_sel = s;
            kaskade_preset_load(kaskade_category_first(k_cat) + k_sel, k_target); groove_project_touch();
        }
        page = KASKADE; k_page = 0;
        notice = kaskade_category_name(k_cat); notice_until = now + 1200U;
    }
}
/* Pad-Farben: im Notenmodus gedämpft, gehaltene Pads hell nach Anschlag; beim Wählen Kategorien bunt */
static void k_hue(unsigned h, unsigned v, unsigned *r, unsigned *g, unsigned *b)
{
    static const uint8_t c[14][3] = {{255,60,0},{255,140,0},{255,220,0},{140,255,0},{0,255,40},{0,255,160},{0,220,255},
                                     {0,110,255},{60,0,255},{150,0,255},{255,0,220},{255,0,110},{255,90,90},{200,200,255}};
    *r = c[h % 14U][0] * v / 255U; *g = c[h % 14U][1] * v / 255U; *b = c[h % 14U][2] * v / 255U;
}
static void kaskade_smk_pads(const struct kaskade_smk_input *in)
{
    unsigned r, g, b;
    if (in->picking) {
        unsigned nc = kaskade_category_count(), n = kaskade_category_size(k_cat);
        for (unsigned i = 0; i < 8; ++i) {
            unsigned c = (nc > 7 ? k_pick_cpage * 7U : 0) + i;
            if (i == 7 && nc > 7) kaskade_smk_pad(8 + i, 90, 90, 90);
            else if (c < nc) { k_hue(c, c == k_cat ? 255U : 40U, &r, &g, &b); kaskade_smk_pad(8 + i, r, g, b); }
            else kaskade_smk_pad(8 + i, 0, 0, 0);
            unsigned s = (n > 8 ? k_pick_ppage * 7U : 0) + i;
            if (i == 7 && n > 8) kaskade_smk_pad(i, 90, 90, 90);
            else if (s < n) { k_hue(k_cat, s == k_sel ? 255U : 30U, &r, &g, &b); kaskade_smk_pad(i, r, g, b); }
            else kaskade_smk_pad(i, 0, 0, 0);
        }
        return;
    }
    for (unsigned p = 0; p < 16; ++p) {
        if (in->down >> (KSMK_KEYS + p) & 1U) { unsigned v = 60U + in->vel[KSMK_KEYS + p] * 3U / 2U; kaskade_smk_pad(p, v, v * 3U / 4U, 255); }
        else if (p == 0 || p == 12) kaskade_smk_pad(p, 20, 8, 40);   /* die Cs etwas heller */
        else kaskade_smk_pad(p, 8, 3, 18);
    }
}
#endif
