/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Kaskade P8 für den FM-1 – Klangerzeugung, Stimmenverwaltung, Steuerung.
 *
 * Signalweg je Stimme (wie im Plugin, für den FM-1 verschlankt):
 *   2 Oszillatoren (Dreieck→Sägezahn→Rechteck→Puls, PolyBLEP), Sub, Rauschen,
 *   Rückkopplung → Hochpass → Transistor-Ladder (ZDF, Sättigung am Eingang,
 *   6/12/18/24 dB) → VCA. Filter- und Amp-Hüllkurve, LFO, Poly Mod, Glide,
 *   Analog-Drift. Danach Bus: Distortion, Chorus/Phaser/Flanger, Lautstärke.
 *
 * Audio-Code läuft im I2S-Interrupt aus dem RAM: keine libc-Aufrufe, keine
 * Divisionen von 64-Bit-Ganzzahlen, nur float-Arithmetik mit eigenen
 * Näherungen (exp2, tan, tanh, sin). */
#include "kaskade.h"
#include "instrument.h"
#include <string.h>

#define KA FM1_AUDIO_CODE
#ifdef FM1_HOST_TEST
#define KAI static inline
#else
#define KAI static inline __attribute__((always_inline))
#endif
/* Steuerungs-Code klein halten: der Programmspeicher des FM-1 ist knapp. */
#if defined(__clang__)
#define KC __attribute__((minsize, noinline))
#else
#define KC __attribute__((noinline))
#endif
#define KSR 44100.0f
#define CTRL 8              /* Steuerrate: alle 8 Samples */
#define PI_F 3.14159265f

/* ======================================================================
 * Parameter
 * ====================================================================== */
static const char *const n_oct[] = {"16'", "8'", "4'", "2'"};
static const char *const n_off[] = {"OFF", "ON"};
static const char *const n_slope[] = {"6 DB", "12 DB", "18 DB", "24 DB"};
static const char *const n_lfo[] = {"TRI", "SQUARE", "SAW", "RAMP", "S&H"};
static const char *const n_pm[] = {"NONE", "FREQ", "SHAPE", "FRQ+SHP", "FILTER", "FRQ+FLT", "SHP+FLT", "ALL"};
static const char *const n_mode[] = {"POLY", "MONO", "UNISON", "MULTI"};
static const char *const n_mv[] = {"4", "5", "6"};
static const char *const n_fx[] = {"OFF", "CHORUS", "PHASER", "FLANGER"};
static const char *const n_bend[] = {"2", "7", "12"};

static const fm1_param_t layer_params[KL_COUNT] = {
    {"OSC1 OCT", 3, 1, n_oct}, {"OSC1 WAV", 60, 20, 0}, {"OSC2 OCT", 3, 1, n_oct},
    {"OSC2 SEM", 14, 7, 0}, {"OSC2 FIN", 100, 57, 0}, {"OSC2 WAV", 60, 20, 0}, {"SYNC", 1, 0, n_off},
    {"OSC1 LVL", 100, 100, 0}, {"SUB", 100, 0, 0}, {"OSC2 LVL", 100, 80, 0}, {"NOISE", 100, 0, 0}, {"FEEDBACK", 100, 0, 0},
    {"CUTOFF", 127, 75, 0}, {"RESO", 100, 20, 0}, {"DRIVE", 100, 16, 0}, {"SLOPE", 3, 3, n_slope},
    {"KEY TRK", 100, 25, 0}, {"FLT ENV", 120, 80, 0}, {"HIPASS", 127, 0, 0},
    {"F ATTACK", 127, 25, 0}, {"F DECAY", 127, 89, 0}, {"F SUST", 100, 30, 0}, {"F REL", 127, 84, 0},
    {"A ATTACK", 127, 15, 0}, {"A DECAY", 127, 89, 0}, {"A SUST", 100, 80, 0}, {"A REL", 127, 84, 0},
    {"LFO WAVE", 4, 0, n_lfo}, {"LFO RATE", 127, 64, 0}, {"LFO>PIT", 100, 0, 0}, {"LFO>FLT", 100, 0, 0}, {"LFO>WAV", 100, 0, 0},
    {"GLIDE", 100, 0, 0}, {"ANALOG", 100, 40, 0}, {"VELOCITY", 100, 50, 0},
    {"PM FENV", 100, 50, 0}, {"PM OSC2", 100, 50, 0}, {"PM DEST", 7, 0, n_pm}, {"LEVEL", 84, 48, 0}};
static const fm1_param_t global_params[KG_COUNT] = {
    {"MODE", 3, 0, n_mode}, {"VOICES", 2, 2, n_mv}, {"UNI DET", 60, 15, 0}, {"DISTORT", 100, 0, 0},
    {"SPREAD", 100, 50, 0}, {"MOD FX", 3, 0, n_fx}, {"FX MIX", 100, 40, 0}, {"FX RATE", 127, 49, 0},
    {"FX DEPTH", 100, 50, 0}, {"VOLUME", 127, 89, 0}, {"BEND", 2, 0, n_bend}};

const fm1_param_t *kaskade_layer_param(unsigned p) { return p < KL_COUNT ? &layer_params[p] : 0; }
const fm1_param_t *kaskade_global_param(unsigned p) { return p < KG_COUNT ? &global_params[p] : 0; }

/* Eigene Mathematik: die FM-1-libc hat keine float-Funktionen (powf, expf …). */
static KC float kexp2(float x)
{
    if (x < -60.0f) return 0.0f;
    if (x > 60.0f) x = 60.0f;
    int i = (int)(x + 128.0f) - 128; float f = x - (float)i;          /* f in [0,1) */
    float p = 1.0f + f * (0.693147f + f * (0.240227f + f * (0.0555041f + f * (0.00961813f + f * 0.00133336f))));
    union { float f; int32_t i; } u; u.i = (i + 127) << 23;
    return p * u.f;
}
static KC float klog2(float x)
{
    if (x <= 0.0f) return -60.0f;
    union { float f; int32_t i; } u; u.f = x;
    int e = ((u.i >> 23) & 255) - 127; u.i = (u.i & 0x007fffff) | 0x3f800000;   /* m in [1,2) */
    float m = u.f, t = (m - 1.0f) / (m + 1.0f), t2 = t * t;               /* ln(m) = 2 atanh(t) */
    float ln = 2.0f * t * (1.0f + t2 * (0.333333f + t2 * (0.2f + t2 * (0.142857f + t2 * 0.111111f))));
    return (float)e + ln * 1.442695f;
}
static KC float kpow(float a, float b) { return kexp2(b * klog2(a)); }
static KC float kexpm1n(float a) /* 1 - e^-a für a >= 0, auch für sehr kleine a genau */
{
    if (a < 0.1f) return a * (1.0f - a * (0.5f - a * (0.1666667f - a * 0.0416667f)));
    return 1.0f - kexp2(-a * 1.442695f);
}
static KC float ksin(float x) /* x in [0, pi/2] */
{
    float x2 = x * x;
    return x * (1.0f - x2 * (0.1666667f - x2 * (0.00833333f - x2 * (0.000198413f - x2 * 2.7557e-6f))));
}
static KC float kcos(float x) { return ksin(1.5707963f - x); }
/* Reglerstellung → physikalischer Wert (Control-Task) */
static KC float v_cut(unsigned v) { return 20.0f * kpow(1000.0f, (float)v / 127.0f); }
static KC float v_time(unsigned v) { return 0.001f * kpow(10000.0f, (float)v / 127.0f); }
static KC float v_lrate(unsigned v) { return 0.05f * kpow(1600.0f, (float)v / 127.0f); }
static KC float v_fxrate(unsigned v) { return 0.05f * kpow(200.0f, (float)v / 127.0f); }
static KC float v_glide(unsigned v) { return v ? 0.005f * kpow(600.0f, (float)(v - 1) / 99.0f) : 0.0f; }
static KC float v_drive(unsigned v) { return kpow(12.0f, (float)v / 100.0f); }

static KC void put_int(char *out, int v)
{
    char tmp[12]; unsigned n = 0, neg = v < 0; unsigned u = (unsigned)(neg ? -v : v);
    do { tmp[n++] = (char)('0' + u % 10U); u /= 10U; } while (u && n < 10);
    unsigned k = 0; if (neg) out[k++] = '-';
    while (n) out[k++] = tmp[--n];
    out[k] = 0;
}
static KC void fmt_num(char out[12], float x, const char *unit)
{
    /* 1–3 signifikante Stellen ohne printf */
    char b[12]; unsigned k = 0;
    if (x < 0) { out[k++] = '-'; x = -x; }
    if (x >= 100.0f) put_int(b, (int)(x + 0.5f));
    else if (x >= 10.0f) { int t = (int)(x * 10.0f + 0.5f); put_int(b, t / 10); unsigned n = (unsigned)strlen(b); if (t % 10) { b[n++] = '.'; b[n++] = (char)('0' + t % 10); b[n] = 0; } }
    else { int t = (int)(x * 100.0f + 0.5f); put_int(b, t / 100); unsigned n = (unsigned)strlen(b); b[n++] = '.'; b[n++] = (char)('0' + (t / 10) % 10); b[n++] = (char)('0' + t % 10); b[n] = 0; }
    for (unsigned i = 0; b[i] && k < 11; ++i) out[k++] = b[i];
    for (unsigned i = 0; unit[i] && k < 11; ++i) out[k++] = unit[i];
    out[k] = 0;
}
static KC void fmt_hz(char out[12], float hz) { if (hz >= 1000.0f) fmt_num(out, hz / 1000.0f, "K"); else fmt_num(out, hz, "HZ"); }
static KC void fmt_sec(char out[12], float s) { if (s < 1.0f) fmt_num(out, s * 1000.0f, "MS"); else fmt_num(out, s, "S"); }
static KC void fmt_pct(char out[12], int v) { put_int(out, v); }
static KC void fmt_bip(char out[12], int v) { if (v > 0) { out[0] = '+'; put_int(out + 1, v); } else put_int(out, v); }

KC void kaskade_layer_text(unsigned p, unsigned v, char out[12])
{
    out[0] = 0;
    if (p >= KL_COUNT) return;
    const fm1_param_t *d = &layer_params[p];
    if (v > d->max) v = d->max;
    if (d->names) { strncpy(out, d->names[v], 11); out[11] = 0; return; }
    switch (p) {
    case KL_O1WAVE: case KL_O2WAVE: {
        static const char *const w[] = {"TRI", "SAW", "SQR", "PULSE"};
        if (v % 20 == 0) { strcpy(out, w[v / 20]); return; }
        fmt_num(out, (float)v / 20.0f, ""); return; }
    case KL_O2FREQ: fmt_bip(out, (int)v - 7); strcat(out, " ST"); return;
    case KL_O2FINE: fmt_bip(out, (int)v - 50); strcat(out, " CT"); return;
    case KL_CUT: case KL_HCUT: if (p == KL_HCUT && v == 0) { strcpy(out, "OFF"); return; } fmt_hz(out, v_cut(v)); return;
    case KL_DRIVE: fmt_num(out, v_drive(v), "X"); return;
    case KL_KBD: put_int(out, (int)v * 2); strcat(out, "%"); return;
    case KL_FEG: { int t = (int)v - 60; char b[12]; fmt_num(b, (float)(t < 0 ? -t : t) / 10.0f, " OC");
        out[0] = t < 0 ? '-' : '+'; strcpy(out + 1, b); return; }
    case KL_FA: case KL_FD: case KL_FR: case KL_AA: case KL_AD: case KL_AR: fmt_sec(out, v_time(v)); return;
    case KL_LRATE: fmt_num(out, v_lrate(v), "HZ"); return;
    case KL_GLIDE: if (!v) strcpy(out, "OFF"); else fmt_sec(out, v_glide(v)); return;
    case KL_PMFE: case KL_PMO2: fmt_bip(out, ((int)v - 50) * 2); return;
    case KL_LEVEL: { int h = (int)v - 48; char b[12]; fmt_num(b, (float)(h < 0 ? -h : h) / 2.0f, " DB");
        out[0] = h < 0 ? '-' : '+'; strcpy(out + 1, b); return; }
    default: fmt_pct(out, (int)v); return;
    }
}
KC void kaskade_global_text(unsigned p, unsigned v, char out[12])
{
    out[0] = 0;
    if (p >= KG_COUNT) return;
    const fm1_param_t *d = &global_params[p];
    if (v > d->max) v = d->max;
    if (d->names) { strncpy(out, d->names[v], 11); out[11] = 0; return; }
    if (p == KG_UDET) { put_int(out, (int)v); strcat(out, " CT"); return; }
    if (p == KG_FXRATE) { fmt_num(out, v_fxrate(v), "HZ"); return; }
    put_int(out, (int)v);
}

/* ======================================================================
 * Abgeleitete Werte (Control schreibt, Audio liest; float-Wörter sind atomar)
 * ====================================================================== */
struct layer_dsp {
    float w1, w2, oct1, oct2, semi2, sync;
    float m1, msub, m2, mnoise, mfb;
    float cutoct, res, drive, post, mk, kbd, feg, hcutoct;
    int slope;
    float cfa, cfd, fs, cfr, caa, cad, as, car;
    float lwave, linc, lpitch, lfilt, lpwm;
    float gc, analog, vel, pmfe, pmo2;
    int pmfreq, pmshape, pmlpf;
    float gain;
};
struct global_dsp {
    int mode, mvoices, fx;
    float udet, dist, fxmix, fxinc, fxdepth, volume, bend;
    float pl[KASKADE_VOICES], pr[KASKADE_VOICES];
};
static struct layer_dsp LD[KASKADE_LAYERS];
static struct global_dsp GD;
static struct kaskade_patch patch;
static volatile unsigned k_track1, k_muted;   /* Spur + 1, 0 = keine */

static KC float coef(float seconds, float k) { return kexpm1n(k / ((seconds < 1e-4f ? 1e-4f : seconds) * KSR)); }
static KC void derive_layer(unsigned l)
{
    const uint8_t *v = patch.l[l];
    struct layer_dsp d;
    d.w1 = (float)v[KL_O1WAVE] / 20.0f; d.w2 = (float)v[KL_O2WAVE] / 20.0f;
    d.oct1 = 12.0f * ((float)v[KL_O1OCT] - 1.0f); d.oct2 = 12.0f * ((float)v[KL_O2OCT] - 1.0f);
    d.semi2 = (float)((int)v[KL_O2FREQ] - 7) + ((float)v[KL_O2FINE] - 50.0f) / 100.0f;
    d.sync = (float)v[KL_SYNC];
    d.m1 = (float)v[KL_M1] / 100.0f; d.msub = (float)v[KL_MSUB] / 100.0f; d.m2 = (float)v[KL_M2] / 100.0f;
    d.mnoise = (float)v[KL_MNOISE] / 100.0f; d.mfb = (float)v[KL_MFB] / 100.0f;
    d.cutoct = klog2(v_cut(v[KL_CUT])); d.res = (float)v[KL_RES] / 100.0f;
    d.drive = v_drive(v[KL_DRIVE]) * 0.5f;
    d.post = 1.15f / kpow(d.drive < 0.5f ? 0.5f : d.drive, 0.3f);
    d.mk = 1.0f + 1.1f * d.res * d.res;
    d.slope = v[KL_SLOPE] + 1;
    d.kbd = (float)v[KL_KBD] / 50.0f; d.feg = ((float)v[KL_FEG] - 60.0f) / 10.0f;
    d.hcutoct = v[KL_HCUT] ? klog2(v_cut(v[KL_HCUT])) : 0.0f;
    d.cfa = coef(v_time(v[KL_FA]), 1.4663f); d.cfd = coef(v_time(v[KL_FD]), 3.5f); d.fs = (float)v[KL_FS] / 100.0f; d.cfr = coef(v_time(v[KL_FR]), 3.5f);
    d.caa = coef(v_time(v[KL_AA]), 1.4663f); d.cad = coef(v_time(v[KL_AD]), 3.5f); d.as = (float)v[KL_AS] / 100.0f; d.car = coef(v_time(v[KL_AR]), 3.5f);
    d.lwave = (float)v[KL_LWAVE]; d.linc = v_lrate(v[KL_LRATE]) * (float)CTRL / KSR;
    float lp = (float)v[KL_LPITCH] / 100.0f;
    d.lpitch = lp * lp * 12.0f; d.lfilt = (float)v[KL_LFILT] / 25.0f; d.lpwm = (float)v[KL_LPWM] / 100.0f * 1.5f;
    d.gc = v[KL_GLIDE] ? coef(v_glide(v[KL_GLIDE]), 3.0f) : 1.0f;
    d.analog = (float)v[KL_ANALOG] / 100.0f; d.vel = (float)v[KL_VEL] / 100.0f;
    d.pmfe = ((float)v[KL_PMFE] - 50.0f) / 50.0f;
    float po = ((float)v[KL_PMO2] - 50.0f) / 50.0f; d.pmo2 = po * (po < 0 ? -po : po);
    d.pmfreq = v[KL_PMDEST] & 1; d.pmshape = (v[KL_PMDEST] >> 1) & 1; d.pmlpf = (v[KL_PMDEST] >> 2) & 1;
    d.gain = kpow(10.0f, ((float)v[KL_LEVEL] - 48.0f) / 40.0f);
    LD[l] = d;
}
static KC void derive_global(void)
{
    const uint8_t *g = patch.g;
    GD.mode = g[KG_MODE]; GD.mvoices = 4 + g[KG_MVOICES]; GD.fx = g[KG_FX];
    GD.udet = (float)g[KG_UDET] / 100.0f; GD.dist = (float)g[KG_DIST] / 100.0f;
    GD.fxmix = (float)g[KG_FXMIX] / 100.0f; GD.fxinc = v_fxrate(g[KG_FXRATE]) / KSR * (float)FM1_BLOCK_FRAMES;
    GD.fxdepth = (float)g[KG_FXDEPTH] / 100.0f;
    float vol = (float)g[KG_VOLUME] / 127.0f; GD.volume = vol * vol * 1.8f;
    static const float bends[3] = {2.0f, 7.0f, 12.0f}; GD.bend = bends[g[KG_BEND] > 2 ? 2 : g[KG_BEND]];
    float sp = (float)g[KG_SPREAD] / 100.0f;
    static const float pos[KASKADE_VOICES] = {-1.0f, 1.0f, -0.6f, 0.6f, -0.2f, 0.2f};
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) {
        float a = (pos[i] * sp + 1.0f) * PI_F / 4.0f;
        GD.pl[i] = kcos(a) * 1.41421f; GD.pr[i] = ksin(a) * 1.41421f;
    }
}

/* ======================================================================
 * Audio: Hilfsfunktionen
 * ====================================================================== */
KAI float T(float x) { return x < -3.0f ? -1.0f : x > 3.0f ? 1.0f : x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }
/* 2^x, Fehler < 0.01 % auf [-30, 30] */
KAI float e2(float x)
{
    if (x < -30.0f) x = -30.0f; else if (x > 30.0f) x = 30.0f;
    int i = (int)(x + 64.0f) - 64; float f = x - (float)i;
    float p = 1.0f + f * (0.6951786f + f * (0.2261612f + f * 0.0780219f));
    union { float f; int32_t i; } u; u.i = (i + 127) << 23;
    return p * u.f;
}
/* tan(x) für 0..1.4 (Padé) */
KAI float tanp(float x) { if (x > 1.4f) x = 1.4f; float x2 = x * x; return x * (15.0f - x2) / (15.0f - 6.0f * x2); }
KAI float fr(float x) { return x - (float)(int)x; }
KAI float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
KAI float blamp(float t, float dt)
{
    if (t < dt) { t = t / dt - 1.0f; return -t * t * t / 3.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt + 1.0f; return t * t * t / 3.0f; }
    return 0.0f;
}
struct wv { float t, s, q, pw; };
static KA void weights(float w, struct wv *o)
{
    if (w < 0) w = 0; else if (w > 3.0f) w = 3.0f;
    if (w < 1.0f) { o->t = 1.0f - w; o->s = w; o->q = 0; o->pw = 0.5f; }
    else if (w < 2.0f) { o->t = 0; o->s = 2.0f - w; o->q = w - 1.0f; o->pw = 0.5f; }
    else { o->t = 0; o->s = 0; o->q = 1.0f; o->pw = 0.5f - 0.42f * (w - 2.0f); }
}
static KA float osc(float t, float dt, const struct wv *w, int ns)
{
    float y = 0;
    if (w->t > 0) y += w->t * (2.0f * (t < 0.5f ? 1.0f - 2.0f * t : 2.0f * t - 1.0f) - 1.0f
                                + 4.0f * dt * (blamp(fr(t + 0.5f), dt) - (ns ? 0.0f : blamp(t, dt))));
    if (w->s > 0) y += w->s * (2.0f * t - 1.0f - (ns ? 0.0f : blep(t, dt)));
    if (w->q > 0) y += w->q * ((t < w->pw ? 1.0f : -1.0f) + (ns ? 0.0f : blep(t, dt)) - blep(fr(t + 1.0f - w->pw), dt) + 1.0f - 2.0f * w->pw);
    return y;
}
static KA float naive(float t, const struct wv *w)
{
    return w->t * (2.0f * (t < 0.5f ? 1.0f - 2.0f * t : 2.0f * t - 1.0f) - 1.0f) + w->s * (2.0f * t - 1.0f)
         + w->q * ((t < w->pw ? 1.0f : -1.0f) + 1.0f - 2.0f * w->pw);
}

/* ======================================================================
 * Stimmen
 * ====================================================================== */
struct voice {
    uint8_t act, gate, held, note, layer, fst, ast, idx;
    uint32_t age;
    float vel, pitch, tgt, uo;
    float p1, p2, sq, sd, o1d, o2d, fb, nl;
    float fe, ae, s0, s1, s2, s3, h;
    float da, db, dc, ta, tb, tc, c1, c2, bias;
    /* Steuerrate */
    float dt1, dt2, G, k, Gh, c0g, c1g, c2g, c3g, G4, inv, pe, sh1, amp;
    struct wv w1, w2;
};
struct lfo { float ph, o, sh; };
static struct voice V[KASKADE_VOICES];
static struct lfo LF[KASKADE_LAYERS], WH;
static float lP[KASKADE_LAYERS], lF[KASKADE_LAYERS], lW[KASKADE_LAYERS];
static uint8_t stack_n[16]; static unsigned stack_size;
static uint32_t k_age, rng;
static unsigned rr, sus, last_note;
static float bend_v, mw;
static volatile unsigned active_mask;
/* Bus-Effekte */
enum { FXN = 2048 };
static float fxl[FXN], fxr[FXN];
static unsigned fxw;
static float fxph, ap[2][4], apfb[2], dcx[2], dcy[2];

KAI float rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float)(int32_t)rng * (1.0f / 2147483648.0f); }

static KA void rel(struct voice *v) { v->gate = 0; v->held = 0; v->fst = 3; v->ast = 3; }
static KA void start(struct voice *v, unsigned n, float vel, float uo, int trig)
{
    const struct layer_dsp *L = &LD[v->layer];
    if (L->gc >= 1.0f) v->pitch = (float)n; else if (!v->act) v->pitch = (float)last_note;
    v->tgt = (float)n; v->note = (uint8_t)n; v->uo = uo; v->vel = vel; v->gate = 1; v->held = 0; v->act = 1; v->age = ++k_age;
    if (trig || v->ast == 0 || v->ast == 3) { v->fst = 1; v->ast = 1; }
}
static KA void mono(unsigned n, float vel, int trig)
{
    if (GD.mode == KASKADE_MONO) { V[0].layer = 0; start(&V[0], n, vel, 0, trig); return; }
    unsigned N = (unsigned)GD.mvoices;
    for (unsigned i = 0; i < N; ++i) {
        V[i].layer = 0;
        start(&V[i], n, vel, ((float)i / (float)(N - 1) - 0.5f) * 2.0f * GD.udet, trig);
    }
}
static KA void stack_remove(unsigned n)
{
    unsigned k = 0;
    for (unsigned i = 0; i < stack_size; ++i) if (stack_n[i] != n) stack_n[k++] = stack_n[i];
    stack_size = k;
}
static KA void note_on(unsigned n, float vel)
{
    int md = GD.mode;
    if (md == KASKADE_POLY || md == KASKADE_MULTI) {
        unsigned N = (unsigned)GD.mvoices;
        if (N > KASKADE_VOICES) N = KASKADE_VOICES;
        struct voice *v = 0;
        for (unsigned i = 0; i < N; ++i) if (V[i].gate && V[i].note == n) { v = &V[i]; break; }
        if (!v && md == KASKADE_MULTI) {
            if (rr >= N) rr = 0;
            for (unsigned k = 0; k < N && !v; ++k) { unsigned i = rr + k; if (i >= N) i -= N; if (!V[i].act) v = &V[i]; }
            for (unsigned k = 0; k < N && !v; ++k) { unsigned i = rr + k; if (i >= N) i -= N; if (!V[i].gate) v = &V[i]; }
            if (!v) v = &V[rr];
            rr = v->idx + 1U; if (rr >= N) rr = 0;
        }
        if (!v) {
            float best = 3e38f;
            for (unsigned i = 0; i < N; ++i) {
                struct voice *x = &V[i];
                float sc = !x->act ? (float)x->age - 2e9f : !x->gate ? (float)x->age - 1e9f : (float)x->age;
                if (sc < best) { best = sc; v = x; }
            }
        }
        v->layer = md == KASKADE_MULTI ? v->idx : 0;
        start(v, n, vel, 0, 1);
    } else {
        int leg = stack_size > 0;
        stack_remove(n);
        if (stack_size < 16) stack_n[stack_size++] = (uint8_t)n;
        mono(n, vel, !leg);
    }
    last_note = n;
}
static KA void note_off(unsigned n)
{
    int md = GD.mode;
    if (md == KASKADE_POLY || md == KASKADE_MULTI) {
        for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (V[i].gate && V[i].note == n) { if (sus) V[i].held = 1; else rel(&V[i]); }
        return;
    }
    unsigned top = stack_size ? stack_n[stack_size - 1] : 255;
    stack_remove(n);
    if (stack_size) { if (top == n) { unsigned m = stack_n[stack_size - 1]; mono(m, V[0].vel, 0); last_note = m; } }
    else for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (V[i].gate) { if (sus) V[i].held = 1; else rel(&V[i]); }
}
static KA void all_off(int hard)
{
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) {
        if (hard) { V[i].act = V[i].gate = V[i].held = 0; V[i].ae = 0; V[i].ast = V[i].fst = 0; }
        else if (V[i].gate || V[i].held) rel(&V[i]);
    }
    stack_size = 0;
}
KA void kaskade_note(unsigned note, unsigned velocity)
{
    if (note > 127) return;
    if (velocity) note_on(note, (float)velocity / 127.0f); else note_off(note);
}

/* Ereignisse aus dem Control-/Routing-Task (eine Quelle schreibt je Ring) */
enum { QN = 64 };
struct ring { volatile unsigned r, w; uint32_t d[QN]; };
static struct ring rings[2];
static KC void push(unsigned lane, uint32_t e)
{
    struct ring *q = &rings[lane];
    unsigned w = q->w;
    if (w - q->r >= QN) return;
    q->d[w & (QN - 1)] = e;
#ifndef FM1_HOST_TEST
    __asm__ volatile("csync" ::: "memory");
#endif
    q->w = w + 1U;
}
static KA void handle(uint32_t e)
{
    unsigned st = e & 0xf0U, a = (e >> 8) & 127U, b = (e >> 16) & 127U, cmd = e >> 24;
    if (cmd == 1) { all_off(1); return; }               /* Panik */
    if (cmd == 2) { all_off(0); sus = 0; return; }      /* Programmwechsel */
    switch (st) {
    case 0x90: kaskade_note(a, b); break;
    case 0x80: kaskade_note(a, 0); break;
    case 0xe0: bend_v = ((float)(a | (b << 7)) - 8192.0f) / 8192.0f; break;
    case 0xb0:
        if (a == 1) mw = (float)b / 127.0f;
        else if (a == 64) { sus = b >= 64; if (!sus) for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (V[i].held) rel(&V[i]); }
        else if (a == 120) all_off(1);
        else if (a == 123) all_off(0);
        break;
    default: break;
    }
}
/* Ring 0: Control-Task, Ring 1: MIDI-Routing-Task */
static KC void lane_post(uint32_t e) { push(0, e); }
KC void kaskade_post(unsigned lane, const uint8_t *m, size_t n)
{
    if (!m || !n || m[0] < 0x80 || m[0] >= 0xf0) return;
    uint32_t e = m[0] | ((n > 1 ? m[1] & 127U : 0U) << 8) | ((n > 2 ? m[2] & 127U : 0U) << 16);
    push(lane ? 1U : 0U, e);
}

static KA float lfo(struct lfo *L, float inc, int w)
{
    L->ph += inc;
    if (L->ph >= 1.0f) { L->ph -= 1.0f; L->sh = rnd(); }
    float t = L->ph, r;
    switch (w) {
    case 0: r = 1.0f - 4.0f * (t < 0.5f ? 0.5f - t : t - 0.5f); break;
    case 1: r = t < 0.5f ? 1.0f : -1.0f; break;
    case 2: r = 1.0f - 2.0f * t; break;
    case 3: r = 2.0f * t - 1.0f; break;
    default: r = L->sh; break;
    }
    L->o += (r - L->o) * 0.5f;
    return L->o;
}

/* Steuerrate: Tonhöhen, Filterkoeffizienten, Mischung */
static KA void voice_control(struct voice *v)
{
    const struct layer_dsp *L = &LD[v->layer];
    unsigned l = v->layer;
    float an = L->analog;
    if (rnd() > 0.995f) { v->ta = rnd(); v->tb = rnd(); v->tc = rnd(); }
    v->da += (v->ta - v->da) * 0.002f; v->db += (v->tb - v->db) * 0.002f; v->dc += (v->tc - v->dc) * 0.002f;
    float vf = 1.0f - L->vel + L->vel * v->vel;
    float pe = L->pmfe * v->fe * vf; v->pe = pe;
    float nb = v->pitch + v->uo + bend_v * GD.bend + lP[l] - 69.0f;
    int fA = L->pmfreq && L->sync < 0.5f, fB = L->pmfreq && L->sync >= 0.5f;
    float dt1 = 440.0f * e2((nb + L->oct1 + (v->c1 + v->da * 0.12f) * an) / 12.0f + (fA ? pe * 5.0f : 0)) / KSR;
    float dt2 = 440.0f * e2((nb + L->oct2 + L->semi2 + (v->c2 + v->db * 0.12f) * an) / 12.0f + (fB ? pe * 5.0f : 0)) / KSR;
    v->dt1 = dt1 > 0.45f ? 0.45f : dt1; v->dt2 = dt2 > 0.45f ? 0.45f : dt2;
    float sh1 = L->w1 + lW[l] + (L->pmshape ? pe * 1.5f : 0); v->sh1 = sh1;
    weights(sh1, &v->w1); weights(L->w2 + lW[l], &v->w2);
    float rc = L->res > 0.75f ? (L->res - 0.75f) * 0.2f : 0;
    float co = L->cutoct + rc + L->kbd * ((float)v->note - 60.0f) / 12.0f + L->feg * v->fe * vf + lF[l]
             + (v->dc * 0.12f) * an + (L->pmlpf ? pe * 5.0f : 0);
    float hz = e2(co); if (hz < 8.0f) hz = 8.0f; else if (hz > 19000.0f) hz = 19000.0f;
    float g = tanp(PI_F * hz / KSR), G = g / (1.0f + g), b = 1.0f - G;
    float k = 4.0f * L->res * 1.02f;
    v->G = G; v->k = k; v->c0g = G * G * G * b; v->c1g = G * G * b; v->c2g = G * b; v->c3g = b;
    v->G4 = G * G * G * G; v->inv = 1.0f / (1.0f + k * v->G4);
    if (L->hcutoct > 0) { float hh = e2(L->hcutoct + 0.5f * ((float)v->note - 60.0f) / 12.0f); if (hh > 19000.0f) hh = 19000.0f; float gh = tanp(PI_F * hh / KSR); v->Gh = gh / (1.0f + gh); }
    else v->Gh = 0;
    v->amp = vf * L->mk * L->gain;
}

static float tl[FM1_BLOCK_FRAMES], tr[FM1_BLOCK_FRAMES];
static KA void render_voice(struct voice *v, float gv)
{
    const struct layer_dsp *L = &LD[v->layer];
    const float cfa = L->cfa, cfd = L->cfd, fs = L->fs, cfr = L->cfr, caa = L->caa, cad = L->cad, as = L->as, car = L->car, gc = L->gc;
    const float m1 = L->m1, msub = L->msub, m2 = L->m2, mn = L->mnoise * 1.6f, mfb = L->mfb * 1.8f, drv = L->drive, post = L->post;
    const int sync = L->sync >= 0.5f, slope = L->slope, audiopm = (L->pmo2 > 1e-4f || L->pmo2 < -1e-4f) && L->pmfreq;
    const float pmo = L->pmo2, bias = 0.02f * L->analog;
    const float pl = GD.pl[v->idx] * gv, pr = GD.pr[v->idx] * gv;
    for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
        if ((j & (CTRL - 1)) == 0) voice_control(v);
        /* Hüllkurven */
        if (v->fst == 1) { v->fe += (1.3f - v->fe) * cfa; if (v->fe >= 1.0f) { v->fe = 1.0f; v->fst = 2; } }
        else if (v->fst == 2) v->fe += (fs - v->fe) * cfd;
        else if (v->fst == 3) v->fe -= v->fe * cfr;
        if (v->ast == 1) { v->ae += (1.3f - v->ae) * caa; if (v->ae >= 1.0f) { v->ae = 1.0f; v->ast = 2; } }
        else if (v->ast == 2) v->ae += (as - v->ae) * cad;
        else if (v->ast == 3) { v->ae -= v->ae * car; if (v->ae < 2e-5f) { v->ae = 0; v->ast = 0; v->fst = 0; v->act = 0; return; } }
        v->pitch += (v->tgt - v->pitch) * gc;
        /* Oszillatoren (eine Probe verzögert, damit BLEP-Korrekturen beider Seiten wirken) */
        float dt1 = v->dt1;
        if (audiopm && !sync) { dt1 *= e2(v->o2d * pmo * 5.0f); if (dt1 > 0.45f) dt1 = 0.45f; }
        float t = v->p1 + dt1, d = 0; int w = 0;
        if (t >= 1.0f) { t -= 1.0f; w = 1; d = t / dt1; }
        v->p1 = t;
        float o1 = v->o1d; v->o1d = osc(t, dt1, &v->w1, 0);
        float sbc = v->sq;
        if (w) { float nq = -v->sq, hj = nq - v->sq; v->sq = nq; sbc = nq + 0.5f * hj * (2.0f * d - d * d - 1.0f); v->sd += 0.5f * hj * d * d; }
        float sb = v->sd; v->sd = sbc;
        float dt2 = v->dt2, t2, o2c;
        if (w && sync) {
            float pe2 = fr(v->p2 + dt2 * (1.0f - d)), hj = naive(0, &v->w2) - naive(pe2, &v->w2);
            t2 = d * dt2; o2c = osc(t2, dt2, &v->w2, 1) + 0.5f * hj * (2.0f * d - d * d - 1.0f); v->o2d += 0.5f * hj * d * d;
        } else { t2 = v->p2 + dt2; if (t2 >= 1.0f) t2 -= 1.0f; o2c = osc(t2, dt2, &v->w2, 0); }
        v->p2 = t2; float o2 = v->o2d; v->o2d = o2c;
        float wn = rnd(); v->nl += (wn - v->nl) * 0.35f;
        float x = (m1 * o1 + msub * sb + m2 * o2 + mn * v->nl + mfb * v->fb) * drv + bias + wn * 3e-4f;
        if (v->Gh > 0) { float hv = (x - v->h) * v->Gh, lp = hv + v->h; v->h = lp + hv; x -= lp; }
        /* Ladder: lineare Schätzung der Rückkopplung, Sättigung am Eingang */
        const float G = v->G;
        float S = v->c0g * v->s0 + v->c1g * v->s1 + v->c2g * v->s2 + v->c3g * v->s3;
        float y4 = (v->G4 * x + S) * v->inv;
        float u = T(x - v->k * y4);
        float vv = (u - v->s0) * G, y1 = vv + v->s0; v->s0 = y1 + vv;
        vv = (T(y1) - v->s1) * G; float y2 = vv + v->s1; v->s1 = y2 + vv;
        vv = (y2 - v->s2) * G; float y3 = vv + v->s2; v->s2 = y3 + vv;
        vv = (y3 - v->s3) * G; y4 = vv + v->s3; v->s3 = y4 + vv;
        float y = (slope == 4 ? y4 : slope == 3 ? y3 : slope == 2 ? y2 : y1) * post;
        v->fb = y;
        float ya = y * v->ae * v->amp;
        tl[j] += ya * pl; tr[j] += ya * pr;
    }
}

KA void kaskade_render_add(int32_t *output)
{
    /* Ereignisse übernehmen */
    for (unsigned lane = 0; lane < 2; ++lane) {
        struct ring *q = &rings[lane];
        while (q->r != q->w) { uint32_t e = q->d[q->r & (QN - 1)]; q->r = q->r + 1U; handle(e); }
    }
    if (!k_track1) return;
    unsigned any = 0;
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) any |= V[i].act;
    if (!any && GD.fx == 0) { active_mask = 0; return; }
    /* LFOs je benutzter Ebene (Steuerrate über den ganzen Block) */
    unsigned nl = GD.mode == KASKADE_MULTI ? (unsigned)GD.mvoices : 1U;
    float wl = lfo(&WH, 5.5f * (float)FM1_BLOCK_FRAMES / KSR, 0);
    for (unsigned l = 0; l < nl && l < KASKADE_LAYERS; ++l) {
        const struct layer_dsp *L = &LD[l];
        float o = lfo(&LF[l], L->linc * (float)(FM1_BLOCK_FRAMES / CTRL), (int)L->lwave);
        lP[l] = o * L->lpitch + wl * 0.58f * mw; lF[l] = o * L->lfilt; lW[l] = o * L->lpwm;
    }
    for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) tl[j] = tr[j] = 0.0f;  /* keine libc im Interrupt */
    float gv = GD.mode == KASKADE_UNISON ? 0.14f : GD.mode == KASKADE_MONO ? 0.55f : 0.28f;
    unsigned mask = 0;
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (V[i].act) { render_voice(&V[i], gv); if (V[i].act && V[i].ae > 0.002f) mask |= 1U << i; }
    active_mask = mask;
    /* Bus: Distortion */
    if (GD.dist > 0.002f) {
        float dd = 1.0f + GD.dist * GD.dist * 24.0f, b = 0.18f * GD.dist, tb = T(b), mx = GD.dist * 8.0f > 1.0f ? 1.0f : GD.dist * 8.0f;
        float gg = 1.1f / (1.0f + GD.dist * 1.6f);
        for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
            float a = tl[j], c = tr[j];
            tl[j] = a + ((T(a * dd + b) - tb) * gg - a) * mx; tr[j] = c + ((T(c * dd + b) - tb) * gg - c) * mx;
        }
    }
    /* Modulationseffekt */
    if (GD.fx) {
        fxph += GD.fxinc; if (fxph >= 1.0f) fxph -= 1.0f;
        float s = fxph < 0.5f ? 4.0f * fxph - 1.0f : 3.0f - 4.0f * fxph; /* Dreieck */
        float mix = GD.fxmix, dep = GD.fxdepth;
        if (GD.fx == 2) {
            float f = 300.0f * e2(dep * 4.0f * (0.5f + 0.5f * s)), g = tanp(PI_F * f / KSR), a = (1.0f - g) / (1.0f + g);
            for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
                float in[2] = {tl[j], tr[j]};
                for (unsigned c = 0; c < 2; ++c) {
                    float x = in[c] + apfb[c] * 0.5f;
                    for (unsigned k = 0; k < 4; ++k) { float y = -a * x + ap[c][k]; ap[c][k] = x + a * y; x = y; }
                    apfb[c] = x;
                    if (c) tr[j] = in[1] + (x - in[1]) * mix * 0.7f; else tl[j] = in[0] + (x - in[0]) * mix * 0.7f;
                }
            }
        } else {
            float base = GD.fx == 1 ? 600.0f : 60.0f, depth = GD.fx == 1 ? 350.0f * dep : 260.0f * dep;
            float fbk = GD.fx == 3 ? 0.6f * dep : 0.0f;
            float dl = base + depth * (0.5f + 0.5f * s), dr = base + depth * (0.5f - 0.5f * s);
            for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
                unsigned w = fxw++ & (FXN - 1);
                float pl = (float)w - dl, pr = (float)w - dr;
                if (pl < 0) pl += FXN;
                if (pr < 0) pr += FXN;
                unsigned il = (unsigned)pl, ir = (unsigned)pr; float fl = pl - (float)il, frr = pr - (float)ir;
                float yl = fxl[il & (FXN - 1)] + (fxl[(il + 1) & (FXN - 1)] - fxl[il & (FXN - 1)]) * fl;
                float yr = fxr[ir & (FXN - 1)] + (fxr[(ir + 1) & (FXN - 1)] - fxr[ir & (FXN - 1)]) * frr;
                fxl[w] = tl[j] + yl * fbk; fxr[w] = tr[j] + yr * fbk;
                tl[j] = tl[j] * (1.0f - mix * 0.5f) + yl * mix; tr[j] = tr[j] * (1.0f - mix * 0.5f) + yr * mix;
            }
        }
    }
    /* Lautstärke, DC-Sperre, weiche Begrenzung, Q23 addieren */
    const float scale = k_muted ? 0.0f : 0.7f * 8388607.0f, vol = GD.volume;
    for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
        float o[2] = {tl[j], tr[j]};
        for (unsigned c = 0; c < 2; ++c) {
            float y = o[c] - dcx[c] + 0.9995f * dcy[c];
            if (y < 1e-20f && y > -1e-20f) y = 0;
            dcx[c] = o[c]; dcy[c] = y;
            float z = y * vol, az = z < 0 ? -z : z;
            if (az > 0.85f) z = (z < 0 ? -1.0f : 1.0f) * (0.85f + 0.15f * T((az - 0.85f) / 0.15f));
            output[2 * j + c] += (int32_t)(z * scale);
        }
    }
}
unsigned kaskade_active_mask(void) { return active_mask; }

/* ======================================================================
 * Steuerung
 * ====================================================================== */
#include "kaskade_presets.inc"

static KC void defaults(struct kaskade_patch *p)
{
    for (unsigned i = 0; i < KG_COUNT; ++i) p->g[i] = global_params[i].def;
    for (unsigned l = 0; l < KASKADE_LAYERS; ++l) {
        for (unsigned i = 0; i < KL_COUNT; ++i) p->l[l][i] = layer_params[i].def;
        p->layer_preset[l] = 255;
    }
    memcpy(p->name, "INIT        ", 12);
}
KC void kaskade_init(void)
{
    memset(V, 0, sizeof V);
    rng = 0x9e3779b9U; last_note = 60;
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) {
        V[i].idx = (uint8_t)i;
        V[i].c1 = rnd() * 0.5f; V[i].c2 = rnd() * 0.5f; V[i].bias = rnd() * 0.02f;
    }
    defaults(&patch);
    kaskade_preset_load(0, -1);
}
const struct kaskade_patch *kaskade_patch_get(void) { return &patch; }
static KC void derive_all(void) { derive_global(); for (unsigned l = 0; l < KASKADE_LAYERS; ++l) derive_layer(l); }
KC void kaskade_patch_set(const struct kaskade_patch *p)
{
    struct kaskade_patch c = *p;
    for (unsigned i = 0; i < KG_COUNT; ++i) if (c.g[i] > global_params[i].max) c.g[i] = global_params[i].def;
    for (unsigned l = 0; l < KASKADE_LAYERS; ++l)
        for (unsigned i = 0; i < KL_COUNT; ++i) if (c.l[l][i] > layer_params[i].max) c.l[l][i] = layer_params[i].def;
    unsigned mode_change = c.g[KG_MODE] != patch.g[KG_MODE];
    patch = c;
    derive_all();
    if (mode_change) lane_post(1U << 24);
}
KC void kaskade_layer_value(int layer, unsigned p, unsigned value)
{
    if (p >= KL_COUNT) return;
    if (value > layer_params[p].max) value = layer_params[p].max;
    for (unsigned l = layer < 0 ? 0 : (unsigned)layer; l < (layer < 0 ? KASKADE_LAYERS : (unsigned)layer + 1U); ++l) {
        patch.l[l][p] = (uint8_t)value; derive_layer(l);
    }
}
KC void kaskade_layer_edit(int layer, unsigned p, int delta)
{
    if (p >= KL_COUNT) return;
    int v = (int)patch.l[layer < 0 ? 0 : layer][p] + delta, mx = layer_params[p].max;
    kaskade_layer_value(layer, p, (unsigned)(v < 0 ? 0 : v > mx ? mx : v));
}
KC void kaskade_global_edit(unsigned p, int delta)
{
    if (p >= KG_COUNT) return;
    int v = (int)patch.g[p] + delta, mx = global_params[p].max;
    unsigned nv = (unsigned)(v < 0 ? 0 : v > mx ? mx : v);
    if (nv == patch.g[p]) return;
    patch.g[p] = (uint8_t)nv; derive_global();
    if (p == KG_MODE || p == KG_MVOICES) lane_post(1U << 24);
}
KC void kaskade_copy_layer(unsigned from, int to)
{
    if (from >= KASKADE_LAYERS) return;
    for (unsigned l = to < 0 ? 0 : (unsigned)to; l < (to < 0 ? KASKADE_LAYERS : (unsigned)to + 1U); ++l) {
        if (l == from) continue;
        memcpy(patch.l[l], patch.l[from], KL_COUNT); patch.layer_preset[l] = patch.layer_preset[from]; derive_layer(l);
    }
}

unsigned kaskade_preset_count(void) { return KP_COUNT; }
unsigned kaskade_category_count(void) { return KP_CATEGORIES; }
const char *kaskade_category_name(unsigned c) { return c < KP_CATEGORIES ? kp_categories[c].name : ""; }
unsigned kaskade_category_first(unsigned c) { return c < KP_CATEGORIES ? kp_categories[c].first : 0; }
unsigned kaskade_category_size(unsigned c) { return c < KP_CATEGORIES ? kp_categories[c].size : 0; }
/* Preset entpacken: Grundwerte, dann Abweichungen */
static KC void kp_unpack(unsigned i, uint8_t g[KG_COUNT], uint8_t l[KL_COUNT], char name[12])
{
    const uint8_t *d = kp_data + kp_offset[i];
    for (unsigned k = 0; k < KG_COUNT; ++k) g[k] = global_params[k].def;
    for (unsigned k = 0; k < KL_COUNT; ++k) l[k] = layer_params[k].def;
    memcpy(name, d, 12); d += 12;
    for (; *d != 255; d += 2) {
        if (d[0] >= 64) { if (d[0] - 64U < KG_COUNT) g[d[0] - 64] = d[1]; }
        else if (d[0] < KL_COUNT) l[d[0]] = d[1];
    }
}
KC const char *kaskade_preset_name(unsigned i)
{
    static char n[13];
    if (i >= KP_COUNT) return "";
    memcpy(n, kp_data + kp_offset[i], 12); n[12] = 0;
    for (int k = 11; k >= 0 && n[k] == ' '; --k) n[k] = 0;
    return n;
}
KC unsigned kaskade_preset_category(unsigned i)
{
    for (unsigned c = 0; c < KP_CATEGORIES; ++c) if (i >= kp_categories[c].first && i < kp_categories[c].first + kp_categories[c].size) return c;
    return 0;
}
KC void kaskade_preset_load(unsigned i, int layer)
{
    if (i >= KP_COUNT) return;
    struct { uint8_t g[KG_COUNT], l[KL_COUNT]; char name[12]; } pr;
    kp_unpack(i, pr.g, pr.l, pr.name);
    if (layer >= 0 && layer < KASKADE_LAYERS) {
        memcpy(patch.l[layer], pr.l, KL_COUNT); patch.layer_preset[layer] = (uint8_t)i; derive_layer((unsigned)layer);
        return;
    }
    struct kaskade_patch c = patch;
    unsigned multi = c.g[KG_MODE] == KASKADE_MULTI, mv = c.g[KG_MVOICES], vol = c.g[KG_VOLUME];
    memcpy(c.g, pr.g, KG_COUNT);
    c.g[KG_VOLUME] = (uint8_t)vol;    /* Lautstärke ist Spurpegel, kein Klang */
    if (multi) { c.g[KG_MODE] = KASKADE_MULTI; c.g[KG_MVOICES] = (uint8_t)mv; }
    for (unsigned l = 0; l < KASKADE_LAYERS; ++l) { memcpy(c.l[l], pr.l, KL_COUNT); c.layer_preset[l] = (uint8_t)i; }
    memcpy(c.name, pr.name, 12);
    kaskade_patch_set(&c);
    lane_post(2U << 24);
}

KA unsigned kaskade_track(void) { return k_track1 ? k_track1 - 1U : KASKADE_NONE; }
KC void kaskade_track_set(unsigned t)
{
    unsigned n = t < GROOVE_TRACKS ? t : KASKADE_NONE;
    if (n == kaskade_track()) return;
    k_track1 = n < GROOVE_TRACKS ? n + 1U : 0U;
    lane_post(1U << 24);
}
void kaskade_mute(unsigned muted) { k_muted = !!muted; }

/* ======================================================================
 * Speicher: zwei Flash-Sektoren am Ende des Sample-Bereichs (je 8 Projektplätze)
 * ====================================================================== */
enum { KS_MAGIC = 0x314b534bU, KS_PER_SECTOR = 8 };
struct ks_record { uint32_t magic; uint8_t slot, track, version, pad; struct kaskade_patch patch; uint32_t crc; };
_Static_assert(sizeof(struct ks_record) * KS_PER_SECTOR <= FM1_FLASH_SECTOR_BYTES, "kaskade sector");
static uint8_t ks_sector[FM1_FLASH_SECTOR_BYTES] __attribute__((aligned(4)));

static KC int ks_space_free(void)
{
    /* Eine ältere, größere Sample-Bank darf nicht überschrieben werden. */
    uint32_t header[4];
    int r = fm1_flash_read(GROOVE_SAMPLE_OFFSET, header, sizeof header);
    if (r) return r;
    if (header[0] == 0x53314d46U && header[2] > GROOVE_KASKADE_OFFSET - GROOVE_SAMPLE_OFFSET) return GROOVE_PROJECT_TUNING_SPACE;
    return 0;
}
KC int kaskade_store(unsigned slot)
{
    if (slot >= GROOVE_PROJECT_SLOTS) return -1;
    if (fm1_flash_size() < GROOVE_FLASH_BYTES) return FM1_FLASH_UNAVAILABLE;
    int r = ks_space_free();
    if (r) return r;
    uint32_t addr = GROOVE_KASKADE_OFFSET + (slot / KS_PER_SECTOR) * FM1_FLASH_SECTOR_BYTES;
    r = fm1_flash_read(addr, ks_sector, sizeof ks_sector);
    if (r) return r;
    struct ks_record rec;
    memset(&rec, 0, sizeof rec);
    rec.magic = KS_MAGIC; rec.slot = (uint8_t)slot; rec.track = (uint8_t)kaskade_track(); rec.version = 1; rec.patch = patch;
    rec.crc = ~groove_crc32(~0U, &rec, offsetof(struct ks_record, crc));
    struct ks_record *all = (struct ks_record *)ks_sector;
    unsigned at = slot % KS_PER_SECTOR;
    /* Fremde/gelöschte Einträge im selben Sektor gelten als leer */
    for (unsigned i = 0; i < KS_PER_SECTOR; ++i)
        if (all[i].magic != KS_MAGIC || all[i].crc != ~groove_crc32(~0U, &all[i], offsetof(struct ks_record, crc)))
            memset(&all[i], 0xff, sizeof all[i]);
    all[at] = rec;
    r = fm1_flash_erase(addr);
    if (!r) r = fm1_flash_write(addr, ks_sector, KS_PER_SECTOR * sizeof(struct ks_record));
    return r;
}
KC int kaskade_load(unsigned slot)
{
    if (slot >= GROOVE_PROJECT_SLOTS) return -1;
    struct ks_record rec;
    uint32_t addr = GROOVE_KASKADE_OFFSET + (slot / KS_PER_SECTOR) * FM1_FLASH_SECTOR_BYTES + (slot % KS_PER_SECTOR) * sizeof rec;
    int r = fm1_flash_size() < GROOVE_FLASH_BYTES ? FM1_FLASH_UNAVAILABLE : ks_space_free();
    if (!r) r = fm1_flash_read(addr, &rec, sizeof rec);
    if (r || rec.magic != KS_MAGIC || rec.slot != slot || rec.crc != ~groove_crc32(~0U, &rec, offsetof(struct ks_record, crc))) {
        kaskade_track_set(KASKADE_NONE);
        return r ? r : 1;
    }
    kaskade_patch_set(&rec.patch);
    kaskade_track_set(rec.track);
    lane_post(2U << 24);
    return 0;
}
