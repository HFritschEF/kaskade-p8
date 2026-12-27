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
#ifdef KASKADE_VIBE
#define GROOVE_TRACKS 8   /* VIBE-FM-Ausgabe: eine Spur, kein FM1-Projektspeicher */
#elif defined(KASKADE_RAW)
#include "raw_instrument.h"   /* Kaskade Raw: offene FM-1-Hardware-Schicht ohne SDK (raw/kaskade) */
#else
#include "instrument.h"
#endif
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
#if defined(__clang__)
#define KS __attribute__((minsize))
#else
#define KS
#endif
#ifdef KASKADE_VIBE
static float k_sr = 44100.0f;   /* Abtastrate des Hosts */
#define KSR k_sr
#else
#define KSR 44100.0f
#endif
#if KASKADE_HAS_MULTI
#define IS_POLY(m) ((m) == KASKADE_POLY || (m) == KASKADE_MULTI)
#else
#define IS_POLY(m) ((m) == KASKADE_POLY)
#endif
#define CTRL 32             /* Steuerrate: alle 32 Samples; Filter gleitet dazwischen pro Sample */
#define PI_F 3.14159265f

/* ======================================================================
 * Parameter
 * ====================================================================== */
static const char *const n_oct[] = {"32'", "16'", "8'", "4'", "2'"};
static const char *const n_off[] = {"OFF", "ON"};
static const char *const n_slope[] = {"6 DB", "12 DB", "18 DB", "24 DB"};
/* ab 5: dieselben Wellen, aber je Stimme mit jeder neuen Note von vorn (KEY = Key-Sync) */
static const char *const n_lfo[] = {"TRI", "SQUARE", "SAW", "RAMP", "S&H", "TRI KEY", "SQR KEY", "SAW KEY", "RAMP KEY", "S&H KEY"};
static const char *const n_pm[] = {"NONE", "FREQ", "SHAPE", "FRQ+SHP", "FILTER", "FRQ+FLT", "SHP+FLT", "ALL"};
static const char *const n_mode[] = {"POLY", "MONO", "UNISON", "MULTI"};
#if KASKADE_VOICES_N > 6
/* "HQ": volle Moog-Sättigung in allen vier Filterstufen und feinere Filtersteuerung, dafür weniger Stimmen */
static const char *const n_mv[] = {"4", "5", "6", "8", "10", "12", "4 HQ", "6 HQ", "8 HQ"};
static const uint8_t mv_val[] = {4, 5, 6, 8, 10, 12, 4, 6, 8};
#define MV_MAX 8
#define MV_ALL 5
#define MV_HQ0 6
#else
static const char *const n_mv[] = {"4", "5", "6"};
static const uint8_t mv_val[] = {4, 5, 6};
#define MV_MAX 2
#define MV_ALL 2
#define MV_HQ0 99
#endif
_Static_assert(sizeof mv_val == MV_MAX + 1 && KASKADE_VOICES_N <= 32, "Stimmen");
unsigned kaskade_voice_count(unsigned g) { return mv_val[g > MV_MAX ? MV_MAX : g]; }
static const char *const n_fx[] = {"OFF", "CHORUS", "ENSEMBLE", "FLANGER"};
static const char *const n_bend[] = {"2", "7", "12"};
static const char *const n_div[] = {"1/16", "1/8T", "1/8", "1/8D", "1/4"};

static const fm1_param_t layer_params[KL_COUNT] = {
    {"OSC1 OCT", 4, 2, n_oct}, {"OSC1 WAV", 80, 20, 0},   /* 61..80: Drum-Kit 1..20 (kaskade_drums.inc) */ {"OSC2 OCT", 4, 2, n_oct},
    {"OSC2 SEM", 14, 7, 0}, {"OSC2 FIN", 100, 57, 0}, {"OSC2 WAV", 60, 20, 0}, {"SYNC", 1, 0, n_off},
    {"OSC1 LVL", 100, 100, 0}, {"SUB", 100, 0, 0}, {"OSC2 LVL", 100, 80, 0}, {"NOISE", 100, 0, 0}, {"FEEDBACK", 100, 0, 0},
    {"CUTOFF", 127, 92, 0}, {"RESO", 100, 20, 0}, {"DRIVE", 100, 16, 0}, {"SLOPE", 3, 3, n_slope},
    {"KEY TRK", 100, 25, 0}, {"FLT ENV", 120, 80, 0}, {"HIPASS", 127, 0, 0},
    {"F ATTACK", 127, 22, 0}, {"F DECAY", 127, 83, 0}, {"F SUST", 100, 30, 0}, {"F REL", 127, 79, 0},
    {"A ATTACK", 127, 15, 0}, {"A DECAY", 127, 83, 0}, {"A SUST", 100, 80, 0}, {"A REL", 127, 110, 0},
    {"LFO WAVE", 9, 0, n_lfo}, {"LFO RATE", 127, 79, 0}, {"LFO>PIT", 100, 0, 0}, {"LFO>FLT", 100, 0, 0}, {"LFO>WAV", 100, 0, 0},
    {"GLIDE", 100, 0, 0}, {"ANALOG", 100, 40, 0}, {"VELOCITY", 100, 50, 0},
    {"PM FENV", 100, 50, 0}, {"PM OSC2", 100, 50, 0}, {"PM DEST", 7, 0, n_pm}, {"LEVEL", 84, 51, 0},
    {"OSC3 OCT", 4, 2, n_oct}, {"OSC3 WAV", 60, 20, 0}, {"OSC3 TUN", 140, 70, 0}, {"OSC3 LVL", 100, 0, 0}};
static const fm1_param_t global_params[KG_COUNT] = {
    {"MODE", KASKADE_HAS_MULTI ? 3 : 2, 0, n_mode}, {"VOICES", MV_MAX, MV_ALL, n_mv}, {"UNI DET", 60, 15, 0}, {"DISTORT", 100, 0, 0},
    {"SPREAD", 100, 50, 0}, {"MOD FX", 3, 0, n_fx}, {"FX MIX", 100, 40, 0}, {"FX RATE", 127, 60, 0},
    {"FX DEPTH", 100, 50, 0}, {"VOLUME", 127, 89, 0}, {"BEND", 2, 0, n_bend},
    {"DLY MIX", 100, 0, 0}, {"DLY TIME", 4, 2, n_div}, {"FEEDBACK", 100, 40, 0},
    {"REVERB", 100, 0, 0}, {"DECAY", 100, 55, 0}};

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

/* ---- Anzeige in echten Einheiten ---------------------------------------------------- */
static KC char *f_int(char *o, int v, int sign)
{
    char t[12]; int n = 0; unsigned u = (unsigned)(v < 0 ? -v : v);
    if (v < 0) *o++ = '-'; else if (sign && v > 0) *o++ = '+';
    do { t[n++] = (char)('0' + u % 10U); u /= 10U; } while (u);
    while (n) *o++ = t[--n];
    *o = 0; return o;
}
/* Festkomma mit d Nachkommastellen (gerundet) */
static KC void f_fix(char *o, float x, int d, int sign)
{
    int m = d == 2 ? 100 : d == 1 ? 10 : 1;
    int v = (int)(x * (float)m + (x < 0 ? -0.5f : 0.5f));
    if (v == 0 && x < 0) sign = 0;
    if (v < 0) { *o++ = '-'; v = -v; } else if (sign && v > 0) *o++ = '+';
    o = f_int(o, v / m, 0);
    if (d) { *o++ = '.'; int r = v % m; if (d == 2 && r < 10) *o++ = '0'; f_int(o, r, 0); }
}
static KC const char *f_time(char *o, float t)
{
    if (t < 0.0095f) { f_fix(o, t * 1000.0f, 1, 0); return "MS"; }
    if (t < 0.9995f) { f_int(o, (int)(t * 1000.0f + 0.5f), 0); return "MS"; }
    f_fix(o, t, t < 9.995f ? 2 : 1, 0); return "S";
}
static KC const char *f_hz(char *o, float f)
{
    if (f < 9.995f) { f_fix(o, f, 2, 0); return "HZ"; }
    if (f < 99.95f) { f_fix(o, f, 1, 0); return "HZ"; }
    if (f < 999.5f) { f_int(o, (int)(f + 0.5f), 0); return "HZ"; }
    f_fix(o, f / 1000.0f, f < 9995.0f ? 2 : 1, 0); return "KHZ";
}
/* Wert v des Parameters p (< 64 Ebene, >= 64 global) als Zahl/Name und Einheit */
KC const char *kaskade_format(unsigned p, unsigned v, char out[12])
{
    const fm1_param_t *d = p >= 64 ? kaskade_global_param(p - 64) : kaskade_layer_param(p);
    out[0] = 0;
    if (!d) return "";
    if (d->names) { const char *s = d->names[v <= d->max ? v : 0]; unsigned i = 0; while (s[i] && i < 11) { out[i] = s[i]; ++i; } out[i] = 0; return ""; }
    if (p >= 64) switch (p - 64) {
        case KG_UDET: f_int(out, (int)v, 0); return "CT";
        case KG_FXRATE: return f_hz(out, v_fxrate(v));
        case KG_VOLUME: f_int(out, (int)((v * 100U + 63U) / 127U), 0); return "%";
        default: f_int(out, (int)v, 0); return "%";
    }
    switch (p) {
    case KL_O1WAVE: case KL_O2WAVE: case KL_O3WAVE: {
        if (p == KL_O1WAVE && v > 60) { const char *s = kaskade_kit_name(v - 60); unsigned i = 0; while (s[i] && i < 11) { out[i] = s[i]; ++i; } out[i] = 0; return ""; }
        static const char *const w[4] = {"TRI", "SAW", "SQR", "PLS"};
        const char *s = w[v / 20U > 3 ? 3 : v / 20U]; unsigned i = 0; while (s[i]) { out[i] = s[i]; ++i; }
        if (v % 20U) { out[i] = 0; f_int(out + i, (int)(v % 20U) * 5, 1); return "%"; }
        out[i] = 0; return "";
    }
    case KL_O2FREQ: f_int(out, (int)v - 7, 1); return "ST";
    case KL_O2FINE: f_int(out, (int)v - 50, 1); return "CT";
    case KL_O3TUNE: f_fix(out, ((float)v - 70.0f) / 10.0f, 1, 1); return "ST";
    case KL_CUT: return f_hz(out, v_cut(v));
    case KL_HCUT: if (!v) { out[0] = 'O'; out[1] = 'F'; out[2] = 'F'; out[3] = 0; return ""; } return f_hz(out, v_cut(v));
    case KL_DRIVE: { float db = 20.0f * klog2(v_drive(v)) * 0.30103f; f_fix(out, db, db < 9.95f ? 1 : 0, 1); return "DB"; }
    case KL_KBD: f_int(out, (int)v * 2, 0); return "%";
    case KL_FEG: f_fix(out, ((float)v - 60.0f) / 10.0f, 1, 1); return "OCT";
    case KL_FA: case KL_FD: case KL_FR: case KL_AA: case KL_AD: case KL_AR: return f_time(out, v_time(v));
    case KL_LRATE: return f_hz(out, v_lrate(v));
    case KL_LPITCH: { float lp = (float)v / 100.0f; f_fix(out, lp * lp * 12.0f, 1, 0); return "ST"; }
    case KL_LFILT: f_fix(out, (float)v / 25.0f, 1, 0); return "OCT";
    case KL_GLIDE: if (!v) { out[0] = 'O'; out[1] = 'F'; out[2] = 'F'; out[3] = 0; return ""; } return f_time(out, v_glide(v));
    case KL_PMFE: case KL_PMO2: f_int(out, ((int)v - 50) * 2, 1); return "%";
    case KL_LEVEL: { float db = ((float)v - 48.0f) / 2.0f; f_fix(out, db, db > -9.95f && db < 9.95f ? 1 : 0, 1); return "DB"; }
    default: f_int(out, (int)v, 0); return "%";
    }
}


/* ======================================================================
 * Abgeleitete Werte (Control schreibt, Audio liest; float-Wörter sind atomar)
 * ====================================================================== */
struct layer_dsp {
    float w1, w2, oct1, oct2, semi2, sync, w3, oct3, semi3;
    float m1, msub, m2, mnoise, mfb, m3;
    float cutoct, res, kres, drive, post, mk, kbd, feg, hcutoct;
    int slope;
    float cfa, cfd, fs, cfr, caa, cad, as, car;
    float lwave, linc, lpitch, lfilt, lpwm;
    uint8_t lsync;   /* LFO je Stimme, mit jeder Note neu */
    float gc, analog, vel, pmfe, pmo2;
    int pmfreq, pmshape, pmlpf;
    float gain;
    uint8_t kit;                                   /* 1..20: Drum-Kit statt Synth (OSC1 WAV 61..80) */
    float dtune, ddec, dtone, dsnap, ddrive;       /* Drum-Makros */
};
struct global_dsp {
    int mode, mvoices, fx;
    float udet, dist, fxmix, fxinc, fxdepth, volume, bend, dmix, dfb, dmul, cslew, rvmix;
    int hq;
    float pl[KASKADE_VOICES], pr[KASKADE_VOICES];
};
static struct layer_dsp LD[KASKADE_LAYERS];
static struct global_dsp GD;
#if KASKADE_VOICES_N > 6
#define K_REVERB 1
#include "kaskade_reverb.inc"
#else
#define K_REVERB 0
#endif
static struct kaskade_patch patch;
static volatile unsigned k_track1, k_muted;   /* Spur + 1, 0 = keine */

static KC float coef(float seconds, float k) { return kexpm1n(k / ((seconds < 1e-4f ? 1e-4f : seconds) * KSR)); }
#ifndef K_IN
#define K_IN 0.5f
#endif
static KC void derive_layer(unsigned l)
{
    const uint8_t *v = patch.l[l];
    struct layer_dsp d;
    d.w1 = (float)(v[KL_O1WAVE] > 60 ? 60 : v[KL_O1WAVE]) / 20.0f; d.w2 = (float)v[KL_O2WAVE] / 20.0f;
    d.kit = (uint8_t)(v[KL_O1WAVE] > 60 ? v[KL_O1WAVE] - 60 : 0);
    d.dtune = kexp2(((float)((int)v[KL_O2FREQ] - 7) + ((float)v[KL_O2FINE] - 50.0f) / 100.0f) / 12.0f);
    d.ddec = kexp2(((float)v[KL_AD] - 83.0f) / 24.0f);
    d.dtone = kexp2(((float)v[KL_CUT] - 92.0f) / 32.0f);
    d.dsnap = ((float)v[KL_RES] - 20.0f) / 80.0f;
    d.ddrive = v[KL_DRIVE] > 16 ? (float)(v[KL_DRIVE] - 16) / 84.0f : 0.0f;
    d.oct1 = 12.0f * ((float)v[KL_O1OCT] - 2.0f); d.oct2 = 12.0f * ((float)v[KL_O2OCT] - 2.0f);
    d.semi2 = (float)((int)v[KL_O2FREQ] - 7) + ((float)v[KL_O2FINE] - 50.0f) / 100.0f;
    d.w3 = (float)v[KL_O3WAVE] / 20.0f; d.oct3 = 12.0f * ((float)v[KL_O3OCT] - 2.0f);
    d.semi3 = ((float)v[KL_O3TUNE] - 70.0f) / 10.0f; d.m3 = (float)v[KL_M3] / 100.0f;
    d.sync = (float)v[KL_SYNC];
    d.m1 = (float)v[KL_M1] / 100.0f; d.msub = (float)v[KL_MSUB] / 100.0f; d.m2 = (float)v[KL_M2] / 100.0f;
    d.mnoise = (float)v[KL_MNOISE] / 100.0f; d.mfb = (float)v[KL_MFB] / 100.0f;
    d.cutoct = klog2(v_cut(v[KL_CUT])); d.res = (float)v[KL_RES] / 100.0f;
    /* Pegelplan wie beim Minimoog (FMini-1 nach Messungen am CA-72): der Ladder läuft unter seinem Knie, die
     * Resonanz bleibt stark und der Drive-Regler übersteuert erst, wenn man ihn aufdreht. K_IN senkt den Eingang,
     * der Ausgang hebt dasselbe wieder an: lineare Klänge bleiben gleich laut. */
    d.drive = v_drive(v[KL_DRIVE]) * 0.5f;
    d.post = 1.15f / kpow(d.drive < 0.5f ? 0.5f : d.drive, 0.3f) / K_IN;
    d.drive *= K_IN;
    /* Emphasis-Kurve wie am Minimoog: unten behutsam, ab ~85 % singt der Ladder, ganz rechts deutlich darüber
     * (kres = Rückkopplung relativ zur Singschwelle). Die Bassverluste bei viel Resonanz werden nur zum Teil
     * ausgeglichen – so steht die Resonanz vor dem Klang statt in ihm. */
    d.kres = 1.25f * kpow(d.res < 1e-4f ? 1e-4f : d.res, 1.6f);
    d.mk = 1.0f + 0.55f * d.kres * d.kres;
    d.slope = v[KL_SLOPE] + 1;
    d.kbd = (float)v[KL_KBD] / 50.0f; d.feg = ((float)v[KL_FEG] - 60.0f) / 10.0f;
    d.hcutoct = v[KL_HCUT] ? klog2(v_cut(v[KL_HCUT])) : 0.0f;
    d.cfa = coef(v_time(v[KL_FA]), 1.4663f); d.cfd = coef(v_time(v[KL_FD]), 3.5f); d.fs = (float)v[KL_FS] / 100.0f; d.cfr = coef(v_time(v[KL_FR]), 3.5f);
    d.caa = coef(v_time(v[KL_AA]), 1.4663f); d.cad = coef(v_time(v[KL_AD]), 3.5f); d.as = (float)v[KL_AS] / 100.0f; d.car = coef(v_time(v[KL_AR]), 3.5f);
    d.lwave = (float)(v[KL_LWAVE] % 5U); d.lsync = v[KL_LWAVE] >= 5; d.linc = v_lrate(v[KL_LRATE]) * (float)CTRL / KSR;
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
    GD.mode = g[KG_MODE]; GD.mvoices = (int)kaskade_voice_count(g[KG_MVOICES]); GD.fx = g[KG_FX];
    GD.hq = g[KG_MVOICES] >= MV_HQ0 || (MV_HQ0 < 99 && GD.mode == 1);   /* Mono: nur eine Stimme, HQ kostet nichts */
#if KASKADE_HAS_MULTI
    /* Multi: jede Stimme hat ihre eigene Klangebene – mehr Stimmen als Ebenen gibt es dort nicht
     * (bei 8–12 Stimmen lief der Index über die 6 Ebenen hinaus und überschrieb Speicher: Audio-Absturz) */
    if (GD.mode == KASKADE_MULTI && GD.mvoices > KASKADE_LAYERS) GD.mvoices = KASKADE_LAYERS;
#endif
    GD.udet = (float)g[KG_UDET] / 100.0f; GD.dist = (float)g[KG_DIST] / 100.0f;
    GD.fxmix = (float)g[KG_FXMIX] / 100.0f; GD.fxinc = v_fxrate(g[KG_FXRATE]) / KSR * (float)FM1_BLOCK_FRAMES;
    GD.fxdepth = (float)g[KG_FXDEPTH] / 100.0f;
    GD.cslew = coef(0.012f, (float)FM1_BLOCK_FRAMES);   /* Ecken der Cutoff-Rampe runden (12 ms) */
    /* VOLUME (Lautstärke des Klangs): bis zum Grundwert 89 wie bisher; darüber nur noch bis +2 dB.
     * Vorher hob 127 den Bus um 6 dB über den Grundwert direkt in den Begrenzer – das war die Verzerrung
     * bei VOLUME 100, unabhängig vom MASTER. */
    float vol = (float)g[KG_VOLUME] / 127.0f; GD.volume = vol * vol * 1.8f;
#if KASKADE_VOICES_N > 6
    /* Kaskade Raw: kein VOLUME-Regler mehr (doppelt zu LEVEL und MASTER) – fest auf dem Grundwert */
    GD.volume = (89.0f / 127.0f) * (89.0f / 127.0f) * 1.8f;
#else
    if (g[KG_VOLUME] > 89) { const float v0 = (89.0f / 127.0f) * (89.0f / 127.0f) * 1.8f; GD.volume = v0 + (1.1f - v0) * (float)(g[KG_VOLUME] - 89) / 38.0f; }
#endif
    static const float div[5] = {0.25f, 0.33333f, 0.5f, 0.75f, 1.0f};
    GD.rvmix = K_REVERB ? (float)g[KG_RVMIX] / 100.0f : 0.0f;
#if K_REVERB
    {   /* DECAY: kurzer Raum bis große Halle (~0,5…6 s); längere Hallfahnen etwas dunkler */
        float dc = (float)g[KG_RVDEC] / 100.0f;
        rv_decay = 0.40f + 0.53f * dc; rv_damp = 0.18f + 0.30f * dc; rv_predel = 120.0f + 330.0f * dc;
    }
#endif
    GD.dmix = (float)g[KG_DLYMIX] / 100.0f; GD.dfb = (float)g[KG_DLYFB] / 110.0f; GD.dmul = div[g[KG_DLYDIV] > 4 ? 4 : g[KG_DLYDIV]];
    static const float bends[3] = {2.0f, 7.0f, 12.0f}; GD.bend = bends[g[KG_BEND] > 2 ? 2 : g[KG_BEND]];
    /* SPREAD wirkt nicht mehr: die Stimmen standen unterschiedlich weit außen und klangen dadurch
     * unterschiedlich laut (5 und 6 in der Mitte leiser). Alle Stimmen jetzt in der Mitte. */
    float sp = 0.0f;
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) {
        float pos = (1.0f - (float)(i / 2U) * (2.4f / (float)KASKADE_VOICES)) * (i & 1U ? 1.0f : -1.0f);
        float a = (pos * sp + 1.0f) * PI_F / 4.0f;
        GD.pl[i] = kcos(a) * 1.41421f; GD.pr[i] = ksin(a) * 1.41421f;
    }
}

/* ======================================================================
 * Audio: Hilfsfunktionen
 * ====================================================================== */
/* Kubische Sättigung ohne Division für den Ladder: |x| <= 1,5, Steigung 1 bei 0 */
KAI float Tc(float x) { return x < -1.5f ? -1.0f : x > 1.5f ? 1.0f : x - 0.148148f * x * x * x; }
/* Transistorpaar: Sättigung mit kleiner Vorspannung, der Gleichanteil der Vorspannung abgezogen */
#define P_BIAS 0.06f
#define P_OFF (P_BIAS - 0.148148f * P_BIAS * P_BIAS * P_BIAS)
#define K_SING 2.97f
KAI float P(float x)
{
    x += P_BIAS; x = x < -1.5f ? -1.5f : x; x = x > 1.5f ? 1.5f : x;   /* ohne Sprünge: wird zu min/max */
    return x - 0.148148f * x * x * x - P_OFF;
}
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
KAI float osc(float t, float dt, const struct wv *w, int ns)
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
    float p1, p2, sq, sd, o1d, o2d, fb, nl, p3, o3d, dt3;
    float fe, ae, s0, s1, s2, s3, h;
    float da, db, dc, ta, tb, tc, c1, c2, bias, c3;
    /* Steuerrate */
    float dt1, dt2, G, k, Gh, c0g, c1g, c2g, c3g, G4, inv, pe, sh1, amp, Gx, sx;
    /* Filterkoeffizienten gleiten pro Sample zum nächsten Steuerwert: keine Treppen (Zipper) */
    float dG, dk, d0, d1, d2, d3, dG4, dinv, dGx;
    uint8_t fresh, kill;
    uint32_t rs;   /* eigener Zufall je Stimme: zwei Kerne rechnen Stimmen gleichzeitig */
    struct wv w1, w2, w3;
    float lph, lo, lsh;   /* eigener LFO (Key-Sync) */
};
struct lfo { float ph, o, sh; };
static struct voice V[KASKADE_VOICES];
static struct lfo LF[KASKADE_LAYERS], WH;
/* LFO je Ebene: Startwert und Änderung über den Block – die Stimmen lesen dazwischen
 * interpoliert (k_frac), damit Tonhöhe und Filter nicht alle 128 Samples springen. */
static float lP[KASKADE_LAYERS], lF[KASKADE_LAYERS], lW[KASKADE_LAYERS];
static float lPd[KASKADE_LAYERS], lFd[KASKADE_LAYERS], lWd[KASKADE_LAYERS];
static float lPn[KASKADE_LAYERS], lFn[KASKADE_LAYERS], lWn[KASKADE_LAYERS];
static float lO[KASKADE_LAYERS], lOd[KASKADE_LAYERS], lOn[KASKADE_LAYERS];   /* der Ebenen-LFO allein (für Key-Sync abgezogen) */
/* Cutoff beim Drehen: jeder Rasterschritt wird über die Zeit seit dem vorigen Schritt linear
 * verteilt (20–220 ms). Bei gleichmäßigem Drehen ergibt das eine durchgehende Bewegung ohne
 * Treppe; danach rundet ein kurzer Tiefpass die Knicke. Alles in Oktaven. */
static float cS[KASKADE_LAYERS], cR[KASKADE_LAYERS], cT[KASKADE_LAYERS], cD[KASKADE_LAYERS];
static unsigned cN[KASKADE_LAYERS], cAge[KASKADE_LAYERS];
static uint8_t stack_n[16]; static unsigned stack_size;
static uint32_t k_age, rng;
#if KASKADE_HAS_MULTI
static unsigned rr;
#endif
/* Höchstzahl gleichzeitiger Stimmen: der FM-1 schafft 6 Stimmen mit langem Ausklang nicht sicher */
#define K_CAP0 KASKADE_VOICES   /* 6; bei Überlast gibt Kaskade selbst Stimmen ab */
static unsigned sus, last_note, k_cap = K_CAP0;
/* Rechenzeit-Wächter (Kaskade Raw): Stimmenzahl so, dass der Audio-Block sicher unter dem Budget bleibt.
 * Vorher erst nach Aussetzern eine Stimme weniger – die Aussetzer klangen wie Verzerrung. */
static unsigned k_dyn = K_CAP0;
static float k_per, k_ovh = 250.0f;
static float bend_v, mw;
static volatile unsigned active_mask;
/* Bus-Effekte */
enum { FXN = 2048 };
static float fxl[FXN], fxr[FXN];
static unsigned fxw;
static float k_limg = 1.0f;
static float fxph, fxs, dcx[2], dcy[2], th_hp[2], th_cp[2], th_l1[2], th_l2[2];
/* Delay: eine Leitung mit halber Abtastrate in 16 Bit (32 KB, bis 0,74 s), dunkles Feedback */
enum { DN = 16384 };
static int16_t dline[DN];
static unsigned dw, dph;
static float dcur = 4000.0f, dacc, dlp, dhp, dwow, dyl, dyr, dpl, dpr, k_bpm = 120.0f;
void kaskade_tempo(unsigned bpm) { if (bpm >= 20 && bpm <= 400) k_bpm = (float)bpm; }

KAI float rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float)(int32_t)rng * (1.0f / 2147483648.0f); }

#include "kaskade_drums.inc"
static KA KS void rel(struct voice *v) { v->gate = 0; v->held = 0; v->fst = 3; v->ast = 3; }
static KA KS void start(struct voice *v, unsigned n, float vel, float uo, int trig)
{
    const struct layer_dsp *L = &LD[v->layer];
    if (L->gc >= 1.0f) v->pitch = (float)n; else if (!v->act) v->pitch = (float)last_note;
    if (!v->act) v->fresh = 1;
    v->kill = 0;
    v->tgt = (float)n; v->note = (uint8_t)n; v->uo = uo; v->vel = vel; v->gate = 1; v->held = 0; v->act = 1; v->age = ++k_age;
    if (trig || v->ast == 0 || v->ast == 3) { v->fst = 1; v->ast = 1; }
    if (L->lsync && (trig || v->ast == 1)) {   /* Key-Sync: LFO dieser Stimme beginnt neu (Dreieck in der Mitte) */
        int w = (int)L->lwave;
        v->lph = w == 0 ? 0.25f : 0.0f;
        v->lo = w == 0 ? 0.0f : w == 1 || w == 2 ? 1.0f : w == 3 ? -1.0f : v->lsh;
    }
}
static KA KS void mono(unsigned n, float vel, int trig)
{
    if (GD.mode == KASKADE_MONO) { V[0].layer = 0; start(&V[0], n, vel, 0, trig); return; }
    unsigned N = (unsigned)GD.mvoices;
    if (N > k_cap) N = k_cap;
    if (N > k_dyn) N = k_dyn;
    for (unsigned i = 0; i < N; ++i) {
        V[i].layer = 0;
        start(&V[i], n, vel, ((float)i / (float)(N - 1) - 0.5f) * 2.0f * GD.udet, trig);
    }
}
static KA KS void stack_remove(unsigned n)
{
    unsigned k = 0;
    for (unsigned i = 0; i < stack_size; ++i) if (stack_n[i] != n) stack_n[k++] = stack_n[i];
    stack_size = k;
}
/* Loopstation: jede Spur spielt ihre eigene Klangebene. Alle Stimmen teilen sich die Spuren;
 * gespielt wird polyphon, unabhängig vom eingestellten Modus. */
static volatile unsigned k_route, k_live;   /* Routing an; Ebene für Tasten, Arpeggiator und MIDI */
static KA KS void note_on_l(unsigned n, float vel, unsigned layer)
{
    if (LD[layer].kit) { drum_on(layer, n, vel); return; }
    unsigned N = (unsigned)GD.mvoices;
    if (N > k_cap) N = k_cap;
    if (N > k_dyn) N = k_dyn;
    struct voice *v = 0;
    for (unsigned i = 0; i < N; ++i) if (V[i].gate && V[i].note == n && V[i].layer == layer) { v = &V[i]; break; }
    for (unsigned i = 0; i < N && !v; ++i) if (!V[i].act) v = &V[i];
    for (unsigned pass = 0; pass < 2 && !v; ++pass) {
        uint32_t best = 0;
        for (unsigned i = 0; i < N; ++i) {
            struct voice *x = &V[i];
            if (pass == 0 && x->gate) continue;
            if (!v || (uint32_t)(k_age - x->age) > best) { best = k_age - x->age; v = x; }
        }
    }
    if (!v) return;
    v->layer = (uint8_t)layer;
    start(v, n, vel, 0, 1);
}
static KA KS void note_off_l(unsigned n, unsigned layer)
{
    if (LD[layer].kit) return;   /* Drums klingen von selbst aus */
    for (unsigned i = 0; i < KASKADE_VOICES; ++i)
        if (V[i].gate && V[i].note == n && V[i].layer == layer) { if (sus) V[i].held = 1; else rel(&V[i]); }
}
static KA KS void note_on(unsigned n, float vel)
{
    if (k_route) { note_on_l(n, vel, k_live); return; }
    int md = GD.mode;
#if KASKADE_HAS_MULTI
    if (md != KASKADE_MULTI && LD[0].kit) { drum_on(0, n, vel); last_note = n; return; }
#else
    if (LD[0].kit) { drum_on(0, n, vel); last_note = n; return; }
#endif
    if (IS_POLY(md)) {
        unsigned N = (unsigned)GD.mvoices;
        if (N > k_cap) N = k_cap;   /* Überlast: weniger Stimmen */
        if (N > k_dyn) N = k_dyn;
        struct voice *v = 0;
        for (unsigned i = 0; i < N; ++i) if (V[i].gate && V[i].note == n) { v = &V[i]; break; }
#if KASKADE_HAS_MULTI
        if (!v && md == KASKADE_MULTI) {
            if (rr >= N) rr = 0;
            for (unsigned k = 0; k < N && !v; ++k) { unsigned i = rr + k; if (i >= N) i -= N; if (!V[i].act) v = &V[i]; }
            for (unsigned k = 0; k < N && !v; ++k) { unsigned i = rr + k; if (i >= N) i -= N; if (!V[i].gate) v = &V[i]; }
            if (!v) v = &V[rr];
            rr = v->idx + 1U; if (rr >= N) rr = 0;
        }
#endif
        /* freie Stimme mit der kleinsten Nummer zuerst, dann die am längsten losgelassene,
         * zuletzt die älteste gehaltene */
        for (unsigned i = 0; i < N && !v; ++i) if (!V[i].act) v = &V[i];
        for (unsigned pass = 0; pass < 2 && !v; ++pass) {
            uint32_t best = 0;
            for (unsigned i = 0; i < N; ++i) {
                struct voice *x = &V[i];
                if (pass == 0 && x->gate) continue;
                if (!v || (uint32_t)(k_age - x->age) > best) { best = k_age - x->age; v = x; }
            }
        }
#if KASKADE_HAS_MULTI
        v->layer = md == KASKADE_MULTI ? v->idx : 0;
        if (LD[v->layer].kit) { drum_on(v->layer, n, vel); last_note = n; return; }   /* Multi: diese Stimme ist ein Drum-Kit */
#else
        v->layer = 0;
#endif
        start(v, n, vel, 0, 1);
    } else {
        int leg = stack_size > 0;
        stack_remove(n);
        if (stack_size < 16) stack_n[stack_size++] = (uint8_t)n;
        mono(n, vel, !leg);
    }
    last_note = n;
}
static KA KS void note_off(unsigned n)
{
    if (k_route) { note_off_l(n, k_live); return; }
    int md = GD.mode;
    if (IS_POLY(md)) {
        for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (V[i].gate && V[i].note == n) { if (sus) V[i].held = 1; else rel(&V[i]); }
        return;
    }
    unsigned top = stack_size ? stack_n[stack_size - 1] : 255;
    stack_remove(n);
    if (stack_size) { if (top == n) { unsigned m = stack_n[stack_size - 1]; mono(m, V[0].vel, 0); last_note = m; } }
    else for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (V[i].gate) { if (sus) V[i].held = 1; else rel(&V[i]); }
}
static KA KS void all_off(int hard)
{
    if (hard) drums_off();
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
/* Was der Arpeggiator wirklich spielt, für die Aufnahme (Audio → Control) */
static volatile uint32_t ar_tap[32];
static volatile unsigned ar_tap_w, ar_tap_r;
static KA void ar_tapped(unsigned note, unsigned vel)
{
    unsigned w = ar_tap_w;
    if (w - ar_tap_r >= 32U) return;
    ar_tap[w & 31U] = note | (vel << 8); ar_tap_w = w + 1U;
}
int kaskade_arp_take(unsigned *note, unsigned *vel)
{
    if (ar_tap_r == ar_tap_w) return 0;
    uint32_t e = ar_tap[ar_tap_r & 31U]; ar_tap_r = ar_tap_r + 1U;
    *note = e & 127U; *vel = (e >> 8) & 127U; return 1;
}
/* Arpeggiator-Rhythmus: jeder Arp-Anschlag ist ein Schritt; ist der Schritt aus, bleibt
 * die Note stumm (auch ihr Loslassen). Die Notenfolge des Arpeggiators läuft dabei weiter. */
static uint32_t k_blocks, ar_last;
static volatile unsigned ar_restart;
static unsigned ar_pos, ar_shown;
static uint32_t ar_mute[4];
KA void kaskade_arp_note(unsigned note, unsigned velocity)
{
    if (note > 127) return;
    uint32_t bit = 1U << (note & 31U);
    if (!velocity) {
        if (ar_mute[note >> 5] & bit) { ar_mute[note >> 5] &= ~bit; return; }
        note_off(note); ar_tapped(note, 0); return;
    }
    unsigned len = patch.arp_len >= 1 && patch.arp_len <= 8 ? patch.arp_len : 8;
    /* neu anfangen: auf Wunsch (erste Taste) oder nach über 2 s Stille */
    if (ar_restart || k_blocks - ar_last > (uint32_t)(2.0f * KSR / FM1_BLOCK_FRAMES)) { ar_restart = 0; ar_pos = 0; }
    ar_last = k_blocks;
    if (ar_pos >= len) ar_pos = 0;
    unsigned on = (patch.arp_steps >> ar_pos) & 1U;
    ar_shown = ar_pos; ar_pos = ar_pos + 1U >= len ? 0 : ar_pos + 1U;
    if (!on) { ar_mute[note >> 5] |= bit; return; }
    ar_mute[note >> 5] &= ~bit;
    note_on(note, (float)velocity / 127.0f); ar_tapped(note, velocity);
}
void kaskade_arp_rhythm(unsigned len, unsigned steps)
{
    if (len < 1 || len > 8) return;
    patch.arp_len = (uint8_t)len; patch.arp_steps = (uint8_t)(steps & 0xffU);
}
void kaskade_arp_restart(void) { ar_restart = 1; }
unsigned kaskade_arp_position(void) { return ar_shown; }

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
#if defined(KASKADE_VIBE)
    __atomic_thread_fence(__ATOMIC_RELEASE);   /* VIBE FM: Audio läuft in eigenem Thread */
#elif !defined(FM1_HOST_TEST)
    __asm__ volatile("csync" ::: "memory");
#endif
    q->w = w + 1U;
}
static KA KS void handle(uint32_t e)
{
    unsigned st = e & 0xf0U, a = (e >> 8) & 127U, b = (e >> 16) & 127U, cmd = e >> 24;
    if (cmd == 1) { all_off(1); return; }               /* Panik */
    if (cmd == 2) { all_off(0); sus = 0; return; }      /* Programmwechsel */
    if (cmd >= 4 && cmd < 4 + KASKADE_LAYERS) {         /* Loopstation: Note einer Spur */
        unsigned layer = cmd - 4, on = st == 0x90 && b;
        if (!k_route && !layer) { if (on) note_on(a, (float)b / 127.0f); else note_off(a); }
        else if (on) note_on_l(a, (float)b / 127.0f, layer); else note_off_l(a, layer);
        return;
    }
    if (cmd == 3) {                                      /* Stimmen-Obergrenze */
        k_cap = e & 31U;
        for (unsigned i = k_cap; i < KASKADE_VOICES; ++i) if (V[i].act) { V[i].gate = V[i].held = 0; V[i].ast = V[i].fst = 3; V[i].kill = 1; }
        return;
    }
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
/* Loopstation (Control-Task) */
void kaskade_route(unsigned on, unsigned live_layer)
{
    if (live_layer >= KASKADE_LAYERS) live_layer = 0;
    k_live = live_layer; k_route = on;
}
unsigned kaskade_routed(void) { return k_route; }
void kaskade_loop_note(unsigned layer, unsigned note, unsigned vel)
{
    if (layer >= KASKADE_LAYERS || note > 127) return;
    lane_post(((4U + layer) << 24) | ((vel & 127U) << 16) | (note << 8) | (vel ? 0x90U : 0x80U));
}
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
static float k_ctrl_r = 1.0f / CTRL;
/* Zufall der Stimme (statt des gemeinsamen rnd(), das zwei Kerne gleichzeitig verändern würden) */
KAI float vrnd(struct voice *v) { uint32_t x = v->rs; x ^= x << 13; x ^= x >> 17; x ^= x << 5; v->rs = x; return (float)(int32_t)x * (1.0f / 2147483648.0f); }
static KA void voice_control(struct voice *v, float k_frac)
{
    const struct layer_dsp *L = &LD[v->layer];
    unsigned l = v->layer;
    float an = L->analog;
    if (vrnd(v) > 0.995f) { v->ta = vrnd(v); v->tb = vrnd(v); v->tc = vrnd(v); }
    v->da += (v->ta - v->da) * 0.002f; v->db += (v->tb - v->db) * 0.002f; v->dc += (v->tc - v->dc) * 0.002f;
    float vf = 1.0f - L->vel + L->vel * v->vel;
    float pe = L->pmfe * v->fe * vf; v->pe = pe;
    float lp = lP[l] + lPd[l] * k_frac, lf = lF[l] + lFd[l] * k_frac, lw = lW[l] + lWd[l] * k_frac;
    if (L->lsync) {
        /* eigener LFO der Stimme statt des gemeinsamen (Rest – Modrad, Cutoff-Gleiten – bleibt) */
        v->lph += GD.hq ? L->linc * 0.5f : L->linc;   /* HQ ruft die Steuerung doppelt so oft */
        if (v->lph >= 1.0f) { v->lph -= 1.0f; v->lsh = vrnd(v); }
        float t = v->lph, r;
        switch ((int)L->lwave) {
        case 0: r = 1.0f - 4.0f * (t < 0.5f ? 0.5f - t : t - 0.5f); break;
        case 1: r = t < 0.5f ? 1.0f : -1.0f; break;
        case 2: r = 1.0f - 2.0f * t; break;
        case 3: r = 2.0f * t - 1.0f; break;
        default: r = v->lsh; break;
        }
        v->lo += (r - v->lo) * 0.16f;
        float d = v->lo - (lO[l] + lOd[l] * k_frac);
        lp += d * L->lpitch; lf += d * L->lfilt; lw += d * L->lpwm;
    }
    float nb = v->pitch + v->uo + bend_v * GD.bend + lp - 69.0f;
    int fA = L->pmfreq && L->sync < 0.5f, fB = L->pmfreq && L->sync >= 0.5f;
    /* langsame Drift: bei 100 % höchstens ±3 Cent */
    float dt1 = 440.0f * e2((nb + L->oct1 + (v->c1 + v->da * 0.03f) * an) / 12.0f + (fA ? pe * 5.0f : 0)) / KSR;
    float dt2 = 440.0f * e2((nb + L->oct2 + L->semi2 + (v->c2 + v->db * 0.03f) * an) / 12.0f + (fB ? pe * 5.0f : 0)) / KSR;
    v->dt1 = dt1 > 0.45f ? 0.45f : dt1; v->dt2 = dt2 > 0.45f ? 0.45f : dt2;
    if (L->m3 > 0) {   /* dritter Oszillator: eigene Drift (Unterschied der beiden anderen), nur wenn hörbar */
        float dt3 = 440.0f * e2((nb + L->oct3 + L->semi3 + (v->c3 + (v->da - v->db) * 0.03f) * an) / 12.0f) / KSR;
        v->dt3 = dt3 > 0.45f ? 0.45f : dt3;
        weights(L->w3 + lw, &v->w3);
    }
    float sh1 = L->w1 + lw + (L->pmshape ? pe * 1.5f : 0); v->sh1 = sh1;
    weights(sh1, &v->w1); weights(L->w2 + lw, &v->w2);
    float rc = L->res > 0.75f ? (L->res - 0.75f) * 0.2f : 0;
    float co = L->cutoct + rc + L->kbd * ((float)v->note - 60.0f) / 12.0f + L->feg * v->fe * vf + lf
             + (v->dc * 0.06f) * an + (L->pmlpf ? pe * 5.0f : 0);
    float hz = e2(co); if (hz < 8.0f) hz = 8.0f; else if (hz > 19000.0f) hz = 19000.0f;
    float g = tanp(PI_F * hz / KSR), G = g / (1.0f + g), b = 1.0f - G;
    /* Rückkopplung über einen Nachlauf-Pol wie das Emphasis-Netz des Minimoog (Pol bei 0,76 × Stufenpol):
     * die Resonanz singt etwas über der Eckfrequenz, der Bass bleibt bei hoher Resonanz voller.
     * Mit dem Pol singt der Ladder schon bei k ≈ K_SING statt 4. */
    float gx = 0.76f * g, Gx = gx / (1.0f + gx);
    float k = K_SING * L->kres;
    float c0 = G * G * G * b, c1 = G * G * b, c2 = G * b, G4 = G * G * G * G, inv = 1.0f / (1.0f + k * Gx * G4);
    if (v->fresh) {
        v->fresh = 0;
        v->G = G; v->k = k; v->c0g = c0; v->c1g = c1; v->c2g = c2; v->c3g = b; v->G4 = G4; v->inv = inv; v->Gx = Gx;
        v->dG = v->dk = v->d0 = v->d1 = v->d2 = v->d3 = v->dG4 = v->dinv = v->dGx = 0;
    } else {
        const float r = k_ctrl_r;   /* 1 / Steuerintervall */
        v->dG = (G - v->G) * r; v->dk = (k - v->k) * r; v->d0 = (c0 - v->c0g) * r; v->d1 = (c1 - v->c1g) * r;
        v->d2 = (c2 - v->c2g) * r; v->d3 = (b - v->c3g) * r; v->dG4 = (G4 - v->G4) * r; v->dinv = (inv - v->inv) * r;
        v->dGx = (Gx - v->Gx) * r;
    }
    if (L->hcutoct > 0) { float hh = e2(L->hcutoct + 0.5f * ((float)v->note - 60.0f) / 12.0f); if (hh > 19000.0f) hh = 19000.0f; float gh = tanp(PI_F * hh / KSR); v->Gh = gh / (1.0f + gh); }
    else v->Gh = 0;
    v->amp = vf * L->mk * L->gain;
}

static float tl[FM1_BLOCK_FRAMES], tr[FM1_BLOCK_FRAMES], tl2[FM1_BLOCK_FRAMES], tr2[FM1_BLOCK_FRAMES], k_gv2;
/* hq = 1 (Stimmen „… HQ“, nur Kaskade Raw): Filterkoeffizienten alle 8 statt 16 Samples und
 * Sättigung in allen vier Ladder-Stufen statt nur am Eingang und vor der zweiten. */
static KA void render_voice_q(struct voice *v, float gv, const int hq, float *ol, float *orr)   /* einmal im RAM, beide Kerne rufen sie */
{
    const struct layer_dsp *L = &LD[v->layer];
    /* v->kill: Stimme über der Überlast-Grenze klingt in ~5 ms aus statt hart abzureißen */
    const float cfa = L->cfa, cfd = L->cfd, fs = L->fs, cfr = L->cfr, caa = L->caa, cad = L->cad, as = L->as, car = v->kill ? 0.005f : L->car, gc = L->gc;
    const float m3 = L->m3, m1 = L->m1, msub = L->msub, m2 = L->m2, mn = L->mnoise * 1.6f, mfb = L->mfb * 1.8f, drv = L->drive, post = L->post;
    const int sync = L->sync >= 0.5f, slope = L->slope, audiopm = (L->pmo2 > 1e-4f || L->pmo2 < -1e-4f) && L->pmfreq;
    const float pmo = L->pmo2, bias = 0.02f * L->analog;
    const float pl = GD.pl[v->idx] * gv, pr = GD.pr[v->idx] * gv;
    for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
        if ((j & (hq ? CTRL / 2 - 1 : CTRL - 1)) == 0) voice_control(v, (float)j * (1.0f / FM1_BLOCK_FRAMES));
        v->G += v->dG; v->k += v->dk; v->c0g += v->d0; v->c1g += v->d1; v->c2g += v->d2; v->c3g += v->d3;
        v->G4 += v->dG4; v->inv += v->dinv; v->Gx += v->dGx;
        /* Hüllkurven */
        if (v->fst == 1) { v->fe += (1.3f - v->fe) * cfa; if (v->fe >= 1.0f) { v->fe = 1.0f; v->fst = 2; } }
        else if (v->fst == 2) v->fe += (fs - v->fe) * cfd;
        else if (v->fst == 3) v->fe -= v->fe * cfr;
        if (v->ast == 1) { v->ae += (1.3f - v->ae) * caa; if (v->ae >= 1.0f) { v->ae = 1.0f; v->ast = 2; } }
        else if (v->ast == 2) v->ae += (as - v->ae) * cad;
        else if (v->ast == 3) { v->ae -= v->ae * car; if (v->ae < 1e-4f) { v->ae = 0; v->ast = 0; v->fst = 0; v->act = 0; return; } }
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
        float x = m1 * o1 + msub * sb + m2 * o2 + mfb * v->fb;
        if (m3 > 0) {   /* dritter Oszillator, eine Probe verzögert wie die anderen */
            float t3 = v->p3 + v->dt3; if (t3 >= 1.0f) t3 -= 1.0f;
            v->p3 = t3; x += m3 * v->o3d; v->o3d = osc(t3, v->dt3, &v->w3, 0);
        }
        if (mn > 0.0f) { float wn = vrnd(v); v->nl += (wn - v->nl) * 0.35f; x += mn * v->nl; }   /* Rauschen nur wenn benutzt */
        x = x * drv + bias;
        if (v->Gh > 0) { float hv = (x - v->h) * v->Gh, lp = hv + v->h; v->h = lp + hv; x -= lp; }
        /* Ladder nach Art des Minimoog: Transistorpaare (weiche Sättigung mit kleiner Vorspannung: etwas
         * 2. Harmonische) am Eingang und vor der zweiten Stufe – dort ist der Pegel am höchsten; die hinteren
         * Stufen linear (spart ein Drittel der Mehrkosten). Rückkopplung über den Nachlauf-Pol, ohne Verzögerung gelöst. */
        const float G = v->G, Gx = v->Gx;
        float S = v->c0g * v->s0 + v->c1g * v->s1 + v->c2g * v->s2 + v->c3g * v->s3;
        float u = (x - v->k * (Gx * S + (1.0f - Gx) * v->sx)) * v->inv;
        u = P(u);
        float vv = (u - v->s0) * G, y1 = vv + v->s0; v->s0 = y1 + vv;
        vv = (P(y1) - v->s1) * G; float y2 = vv + v->s1; v->s1 = y2 + vv;
        float y3, y4;
        if (hq) {   /* HQ: wie im Minimoog sättigt jedes Transistorpaar, auch die hinteren Stufen */
            vv = (P(y2) - v->s2) * G; y3 = vv + v->s2; v->s2 = y3 + vv;
            vv = (P(y3) - v->s3) * G; y4 = vv + v->s3; v->s3 = y4 + vv;
        } else {
            vv = (y2 - v->s2) * G; y3 = vv + v->s2; v->s2 = y3 + vv;
            vv = (y3 - v->s3) * G; y4 = vv + v->s3; v->s3 = y4 + vv;
        }
        vv = (y4 - v->sx) * Gx; v->sx += vv + vv;
        float y = (slope == 4 ? y4 : slope == 3 ? y3 : slope == 2 ? y2 : y1) * post;
        v->fb = y;
        float ya = y * v->ae * v->amp;
        ol[j] += ya * pl; orr[j] += ya * pr;
    }
}

/* Zweiter Kern: dualcore.c setzt die beiden Zeiger, solange er läuft (sonst 0) */
int (*volatile kaskade_core2)(void (*fn)(uint32_t), uint32_t arg);
int (*volatile kaskade_core2_wait)(void);
enum { K_JOB_REVERB = 1U << 31 };
KA void kaskade_job2(uint32_t m)
{
    for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) tl2[j] = tr2[j] = 0.0f;
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (m & (1U << i)) render_voice_q(&V[i], k_gv2, GD.hq, tl2, tr2);
#if K_REVERB
    if (m & K_JOB_REVERB) kaskade_reverb_block();   /* Hall des vorigen Blocks, parallel zu Kern 1 */
#endif
}
KA void kaskade_render_add(int32_t *output)
{
    ++k_blocks;
    /* Ereignisse übernehmen */
    for (unsigned lane = 0; lane < 2; ++lane) {
        struct ring *q = &rings[lane];
#ifdef KASKADE_VIBE
        unsigned w = q->w;
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        while (q->r != w) { uint32_t e = q->d[q->r & (QN - 1)]; __atomic_thread_fence(__ATOMIC_RELEASE); q->r = q->r + 1U; handle(e); }
#else
        while (q->r != q->w) { uint32_t e = q->d[q->r & (QN - 1)]; q->r = q->r + 1U; handle(e); }
#endif
    }
    if (!k_track1) return;
    unsigned any = 0;
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) any |= V[i].act;
    any |= drums_active();
#if K_REVERB
    /* Hall: läuft, solange er eingeschaltet ist, und danach noch so lange, bis seine Fahne verklungen ist */
    unsigned rv_on = rv_ready && (GD.rvmix > 0.0f || rv_tail);
    if (GD.rvmix > 0.0f) rv_tail = (unsigned)(8.0f * KSR / FM1_BLOCK_FRAMES); else if (rv_tail) --rv_tail;
#else
    const unsigned rv_on = 0;
#endif
    if (!any && GD.fx == 0 && GD.dmix == 0.0f && !rv_on) { active_mask = 0; return; }
    /* LFOs je benutzter Ebene (Steuerrate über den ganzen Block) */
#if KASKADE_HAS_MULTI
    unsigned nl = k_route ? 4U : GD.mode == KASKADE_MULTI ? (unsigned)GD.mvoices : 1U;
#else
    const unsigned nl = 1U;
#endif
    float wl = lfo(&WH, 5.5f * (float)FM1_BLOCK_FRAMES / KSR, 0);
    unsigned lact = 0;
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (V[i].act) lact |= 1U << V[i].layer;
    for (unsigned l = 0; l < nl && l < KASKADE_LAYERS; ++l) {
        const struct layer_dsp *L = &LD[l];
        float o = lfo(&LF[l], L->linc * (float)(FM1_BLOCK_FRAMES / CTRL), (int)L->lwave);
        /* Cutoff-Regler: gleitet statt in Stufen zu springen; still klingende Ebenen springen sofort */
        if (!(lact & (1U << l))) { cS[l] = cR[l] = cT[l] = L->cutoct; cN[l] = 0; cAge[l] = 1000; }
        else {
            if (L->cutoct != cT[l]) {   /* neuer Reglerwert */
                unsigned n = cAge[l] < 8U ? 8U : cAge[l] > 80U ? 80U : cAge[l];
                cT[l] = L->cutoct; cN[l] = n; cD[l] = (cT[l] - cR[l]) / (float)n; cAge[l] = 0;
            }
            if (cAge[l] < 1000U) ++cAge[l];
            if (cN[l]) { cR[l] += cD[l]; if (!--cN[l]) cR[l] = cT[l]; }
            cS[l] += (cR[l] - cS[l]) * GD.cslew;
        }
        float np = o * L->lpitch + wl * 0.58f * mw, nf = o * L->lfilt + (cS[l] - L->cutoct), nw = o * L->lpwm;
        lP[l] = lPn[l]; lPd[l] = np - lPn[l]; lPn[l] = np;
        lO[l] = lOn[l]; lOd[l] = o - lOn[l]; lOn[l] = o;
        lF[l] = lFn[l]; lFd[l] = nf - lFn[l]; lFn[l] = nf;
        lW[l] = lWn[l]; lWd[l] = nw - lWn[l]; lWn[l] = nw;
    }
    for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) tl[j] = tr[j] = 0.0f;  /* keine libc im Interrupt */
    float gv = GD.mode == KASKADE_UNISON ? 0.14f : GD.mode == KASKADE_MONO ? 0.55f : 0.28f;
    unsigned mask = 0;
    unsigned nact = 0;
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) nact += V[i].act;
    /* Rechenzeit: klingen 5 oder 6 Stimmen, blenden losgelassene Stimmen unter -30 dB schnell aus.
     * Der leise Rest eines langen Release verschwindet unter den neuen Noten. */
    if (nact >= 5)
        for (unsigned i = 0; i < KASKADE_VOICES; ++i)
            if (V[i].act && !V[i].gate && V[i].ae < 0.03f) V[i].kill = 1;
    /* Sparsame Rechnung auf FM-1 und VIBE FM gleich (gleicher Klang zum Vorhören); der Filter
     * gleitet ohnehin pro Sample. Die feinere Variante (hq) brachte lange Pad-Ausklänge in die Überlast. */
    (void)nact;
    k_ctrl_r = 1.0f / CTRL;
    /* Zweiter Kern (falls eingeschaltet): jede zweite klingende Stimme rechnet er in eigene Puffer,
     * Kern 1 die übrigen; danach wird addiert. Antwortet er nicht, rechnet Kern 1 alles. */
    unsigned m2 = 0, alt = 0;
    if (kaskade_core2) {
        for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (V[i].act) { if (alt) m2 |= 1U << i; alt ^= 1U; }
        k_gv2 = gv;
        if (rv_on) m2 |= K_JOB_REVERB;
        if (m2 && !kaskade_core2(kaskade_job2, m2)) m2 = 0;
    }
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (V[i].act && !(m2 & (1U << i))) render_voice_q(&V[i], gv, GD.hq, tl, tr);
    unsigned rv_done = 0;
    if (m2) {
        /* Hall nie auf beiden Kernen zugleich: hängt Kern 2, fehlt er für diesen Block */
        rv_done = !!(m2 & K_JOB_REVERB);
        if (kaskade_core2_wait()) {   /* Kern 2 ausgefallen: seine Stimmen hier nachholen (Zustand unberührt) */
            for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (m2 & (1U << i)) render_voice_q(&V[i], gv, GD.hq, tl, tr);
        } else for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) { tl[j] += tl2[j]; tr[j] += tr2[j]; }
    }
#if K_REVERB
    if (rv_on && !rv_done) kaskade_reverb_block();   /* ohne zweiten Kern: hier */
#else
    (void)rv_done;
#endif
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) if (V[i].act && V[i].ae > 0.002f) mask |= 1U << i;
    active_mask = mask;
    drums_render(tl, tr);   /* Drum-Kits: vor Verzerrung, Mod-FX, Delay und Hall */
    /* Bus: Distortion */
    if (GD.dist > 0.002f) {
        /* Röhren-Drive nach FMini-1 (fx.c TUBE): Tiefen unter ~55 Hz aus dem Begrenzer heraus, zwei Trioden-Stufen
         * mit Vorspannung (gerade Obertöne), dazwischen ein Koppelkondensator (~27 Hz), danach ein zweipoliger
         * Tiefpass, der mit dem Drive schließt. Bissig statt verwaschen: die Obertöne entstehen hinter dem Filter. */
        const float dr = GD.dist * 127.0f, g1 = 5.0f * (1.0f + dr * dr / 2048.0f), g2 = 1.0f + dr * (48.0f / 4096.0f);
        const float b1 = 0.198f, b2 = 0.0458f, c1 = T(b1), c2 = T(b2);
        float kt = (32900.0f - dr * 95.0f) * (1.0f / 32768.0f); kt = kt < 0.08f ? 0.08f : kt > 0.99f ? 0.99f : kt;
        const float mk = (30000.0f - dr * 120.0f) * (1.0f / 32768.0f) * 0.62f, mx = GD.dist * 8.0f > 1.0f ? 1.0f : GD.dist * 8.0f;
        float *buf[2] = {tl, tr};
        for (unsigned c = 0; c < 2; ++c) {
            float hp = th_hp[c], cp = th_cp[c], l1 = th_l1[c], l2 = th_l2[c], *b = buf[c];
            for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
                float a = b[j];
                hp += (a - hp) * (1.0f / 128.0f);
                float x = (a - hp) * g1 + b1;
                float y = T(x) - c1;
                cp += (y - cp) * (1.0f / 256.0f); y -= cp;
                y = T(y * g2 + b2) - c2;
                l1 += (y - l1) * kt; l2 += (l1 - l2) * kt;
                b[j] = a + (l2 * mk - a) * mx;
            }
            th_hp[c] = hp; th_cp[c] = cp; th_l1[c] = l1; th_l2[c] = l2;
        }
    }
    /* Modulationseffekt */
    if (GD.fx) {
        fxph += GD.fxinc; if (fxph >= 1.0f) fxph -= 1.0f;
        float s1 = fxph < 0.5f ? 4.0f * fxph - 1.0f : 3.0f - 4.0f * fxph;
        s1 = s1 * (1.5f - 0.5f * s1 * s1);   /* Dreieck zur Sinusform gerundet: an den Umkehrpunkten
                                              * kein Tonhöhensprung mehr (klang periodisch abgehackt) */
        float s = fxs, ds = (s1 - fxs) * (1.0f / FM1_BLOCK_FRAMES);   /* pro Sample gleiten: keine Sprünge im Lesekopf */
        fxs = s1;
        float mix = GD.fxmix, dep = GD.fxdepth;
#if KASKADE_VOICES_N > 6
        if (GD.fx == 2) {
            /* Ensemble wie Solina/ARP-Streicher und Juno: eine BBD-Eimerkette, drei Abgriffe, deren
             * Verzögerung je um 120° versetzt schwankt (langsames Wogen 0,6 Hz plus schnelles
             * Vibrato 6 Hz). Links und rechts hören die Abgriffe mit umgekehrter Gewichtung;
             * der nasse Weg ist wie bei einer Eimerkette oben abgerundet (~8 kHz) und leicht gesättigt. */
            static float ep_s, ep_f, ens_lp[2], ens_prev[6];
            /* RATE = langsames Wogen (0,2…3 Hz), das Vibrato läuft zehnmal so schnell (4…9 Hz) */
            float slow = GD.fxinc * (KSR / (float)FM1_BLOCK_FRAMES);
            slow = slow < 0.2f ? 0.2f : slow > 3.0f ? 3.0f : slow;
            float fast = slow * 10.0f; fast = fast < 4.0f ? 4.0f : fast > 9.0f ? 9.0f : fast;
            ep_s += slow * (float)FM1_BLOCK_FRAMES / KSR; if (ep_s >= 1.0f) ep_s -= 1.0f;
            ep_f += fast * (float)FM1_BLOCK_FRAMES / KSR; if (ep_f >= 1.0f) ep_f -= 1.0f;
            float dnow[3], dstep[3];
            for (unsigned k = 0; k < 3; ++k) {
                float a = ep_s + (float)k * (1.0f / 3.0f), b = ep_f + (float)k * (1.0f / 3.0f);
                a -= (float)(int)a; b -= (float)(int)b;
                float sa = a < 0.5f ? 4.0f * a - 1.0f : 3.0f - 4.0f * a; sa = sa * (1.5f - 0.5f * sa * sa);
                float sb = b < 0.5f ? 4.0f * b - 1.0f : 3.0f - 4.0f * b; sb = sb * (1.5f - 0.5f * sb * sb);
                float d = 260.0f + dep * (150.0f * sa + 22.0f * sb);   /* ~6 ms ± 3,4 ms Wogen ± 0,5 ms Vibrato */
                dnow[k] = ens_prev[k]; dstep[k] = (d - ens_prev[k]) * (1.0f / FM1_BLOCK_FRAMES); ens_prev[k] = d;
            }
            const float lpk = 0.62f;   /* ~8 kHz bei 44,1 kHz */
            for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
                unsigned w = fxw++ & (FXN - 1);
                fxl[w] = (tl[j] + tr[j]) * 0.5f;
                float t[3];
                for (unsigned k = 0; k < 3; ++k) {
                    dnow[k] += dstep[k];
                    float pp = (float)w - dnow[k]; if (pp < 0) pp += FXN;
                    unsigned i0 = (unsigned)pp; float f = pp - (float)i0;
                    float a0 = fxl[i0 & (FXN - 1)];
                    t[k] = a0 + (fxl[(i0 + 1) & (FXN - 1)] - a0) * f;
                }
                float wl = 0.55f * t[0] + 0.30f * t[1] + 0.15f * t[2], wr = 0.15f * t[0] + 0.30f * t[1] + 0.55f * t[2];
                /* Eimerkette erst bei hohem Pegel sättigen: mit 12 Stimmen lag die Summe über dem Knie (1,5)
                 * und der nasse Weg wurde hart begrenzt – hörbar als Verzerrung bei vollen Akkorden */
                ens_lp[0] += (2.5f * Tc(wl * 0.4f) - ens_lp[0]) * lpk; ens_lp[1] += (2.5f * Tc(wr * 0.4f) - ens_lp[1]) * lpk;
                tl[j] = tl[j] * (1.0f - mix * 0.5f) + ens_lp[0] * (mix * 0.75f);
                tr[j] = tr[j] * (1.0f - mix * 0.5f) + ens_lp[1] * (mix * 0.75f);
            }
        } else
#endif
        {
            /* 1 Chorus, 2 Ensemble (langsamer, tiefer), 3 Flanger */
            /* Tiefe halbiert: vorher bis zu ±17 Cent (Chorus) bzw. ±29 Cent (Ensemble) Tonhöhenschwankung */
            float base = GD.fx == 3 ? 60.0f : GD.fx == 2 ? 900.0f : 600.0f, depth = (GD.fx == 3 ? 260.0f : GD.fx == 2 ? 300.0f : 180.0f) * dep;
            float fbk = GD.fx == 3 ? 0.6f * dep : 0.0f;
            for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
                s += ds;
                float dl = base + depth * (0.5f + 0.5f * s), dr = base + depth * (0.5f - 0.5f * s);
                unsigned w = fxw++ & (FXN - 1);
                float pl = (float)w - dl, pr = (float)w - dr;
                if (pl < 0) pl += FXN;
                if (pr < 0) pr += FXN;
                unsigned il = (unsigned)pl, ir = (unsigned)pr; float fl = pl - (float)il, frr = pr - (float)ir;
                float yl = fxl[il & (FXN - 1)] + (fxl[(il + 1) & (FXN - 1)] - fxl[il & (FXN - 1)]) * fl;
                float yr = fxr[ir & (FXN - 1)] + (fxr[(ir + 1) & (FXN - 1)] - fxr[ir & (FXN - 1)]) * frr;
                fxl[w] = tl[j] + yl * fbk; fxr[w] = tr[j] + yr * fbk;
                /* trocken/nass so gemischt, dass Einschalten kaum lauter macht (vorher bis +3,5 dB) */
                tl[j] = tl[j] * (1.0f - mix * 0.5f) + yl * (mix * 0.6f); tr[j] = tr[j] * (1.0f - mix * 0.5f) + yr * (mix * 0.6f);
            }
        }
    }
    /* Delay (tempo-synchron), Stereo durch versetzten zweiten Abgriff */
    {   /* Delay neu eingeschaltet: alte Reste aus der Leitung (sie klangen beim Einschalten als Knacks oder Fetzen) */
        static uint8_t d_on;
        if (GD.dmix > 0.0f && !d_on) {
            memset(dline, 0, sizeof dline);
            dacc = dlp = dhp = dyl = dyr = dpl = dpr = 0.0f; dph = 0;
        }
        d_on = GD.dmix > 0.0f;
    }
    if (GD.dmix > 0.0f) {
        float t = 60.0f / k_bpm * GD.dmul * KSR * 0.5f;
        while (t > (float)(DN - 400)) t *= 0.5f;
        const float fb = GD.dfb, mix = GD.dmix;
        for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
            dacc += tl[j] + tr[j];
            if (++dph >= 2) {
                dph = 0;
                dcur += (t - dcur) * 0.002f;
                dwow += 0.00011f; if (dwow >= 1.0f) dwow -= 1.0f;   /* ~2,4 Hz bei halber Rate */
                float wob = dwow < 0.5f ? 4.0f * dwow - 1.0f : 3.0f - 4.0f * dwow;
                wob = wob * (1.5f - 0.5f * wob * wob) * 1.5f;   /* sanftes Band-Leiern ohne Knicke */
                float rp = (float)dw - dcur - wob; if (rp < 0) rp += DN;
                unsigned i0 = (unsigned)rp; float f = rp - (float)i0;
                float a = dline[i0 & (DN - 1)], b = dline[(i0 + 1) & (DN - 1)];
                dpl = dyl; dpr = dyr;
                dyl = (a + (b - a) * f) * (1.0f / 16384.0f);
                /* rechter Abgriff 330 Samples früher, ebenfalls interpoliert (vorher ganzzahlig: das Leiern
                 * erzeugte dort Sprünge, hörbar als Knistern) */
                unsigned i1 = (i0 + DN - 330U) & (DN - 1);
                float a1 = dline[i1], b1 = dline[(i1 + 1U) & (DN - 1)];
                dyr = (a1 + (b1 - a1) * f) * (1.0f / 16384.0f);
                dlp += (dyl - dlp) * 0.45f;
                dhp += (dlp - dhp) * 0.012f;          /* Bass aus dem Feedback: kein Matsch */
                float in = dacc * 0.25f + (dlp - dhp) * fb;
                {   /* weich begrenzen statt hart abschneiden (hartes Clipping im Feedback knackte) */
                    float x = in * (1.0f / 1.9f);
                    x = x > 3.0f ? 3.0f : x < -3.0f ? -3.0f : x;
                    in = 1.9f * x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
                }
                dline[dw] = (int16_t)(in * 16384.0f);
                dw = (dw + 1U) & (DN - 1); dacc = 0;
            }
            float h = dph ? 1.0f : 0.5f;   /* lineare Interpolation statt Halten */
            tl[j] += (dpl + (dyl - dpl) * h) * mix; tr[j] += (dpr + (dyr - dpr) * h) * mix;
        }
    }
#if K_REVERB
    if (rv_on) {
        /* Hall dazu (aus dem Block davor, auf volle Rate hochgerechnet), dann die neue Summe als nächsten Eingang */
        const float mix = GD.rvmix * 1.1f, send = GD.rvmix > 0.0f ? 0.25f : 0.0f;   /* aus: nur noch ausklingen lassen */
        float nin[RV_HALF];
        for (unsigned j = 0; j < RV_HALF; ++j) nin[j] = (tl[2 * j] + tr[2 * j] + tl[2 * j + 1] + tr[2 * j + 1]) * send;
        for (unsigned j = 0; j < RV_HALF; ++j) {
            float l0 = j ? rv_l[j - 1] : rv_pl, r0 = j ? rv_r[j - 1] : rv_pr;
            tl[2 * j] += (l0 + rv_l[j]) * 0.5f * mix; tr[2 * j] += (r0 + rv_r[j]) * 0.5f * mix;
            tl[2 * j + 1] += rv_l[j] * mix; tr[2 * j + 1] += rv_r[j] * mix;
        }
        rv_pl = rv_l[RV_HALF - 1]; rv_pr = rv_r[RV_HALF - 1];
        for (unsigned j = 0; j < RV_HALF; ++j) rv_in[j] = nin[j];
    }
#endif
    /* Lautstärke, DC-Sperre, weiche Begrenzung, Q23 addieren */
    const float scale = k_muted ? 0.0f : 0.7071f * 8388607.0f, vol = GD.volume;   /* +3 dB: ohne Spread fehlte die lautere Ohrseite; Begrenzer davor hält die Spitzen unter 71 % */
    /* Begrenzer, der den Pegel regelt statt die Welle zu verbiegen. Der ganze Block liegt vor: erst seine
     * Spitze messen, dann die Verstärkung glatt über den Block führen (runter in 16 Samples, zurück ~80 ms).
     * Die Verstärkung ändert sich so nie im Takt der Welle – keine Verzerrung. Die Kappung ab 0,9 bleibt als
     * Notbremse. (B9 regelte je Sample nach dem Augenblickswert: das plättete die Wellenspitzen wie vorher.) */
    float zb[2 * FM1_BLOCK_FRAMES], pk = 0.0f;
    for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j)
        for (unsigned c = 0; c < 2; ++c) {
            float o = c ? tr[j] : tl[j], y = o - dcx[c] + 0.9995f * dcy[c];
            if (y < 1e-20f && y > -1e-20f) y = 0;
            dcx[c] = o; dcy[c] = y;
            float z = y * vol; zb[2 * j + c] = z;
            float a = z < 0 ? -z : z; if (a > pk) pk = a;
        }
    float g0 = k_limg, gt = pk > 0.8f ? 0.8f / pk : 1.0f, g1 = gt < g0 ? gt : g0 + (gt - g0) * 0.036f;
    for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
        float g = gt < g0 ? (j < 16 ? g0 + (g1 - g0) * (float)(j + 1) * (1.0f / 16.0f) : g1)
                          : g0 + (g1 - g0) * (float)(j + 1) * (1.0f / FM1_BLOCK_FRAMES);
        for (unsigned c = 0; c < 2; ++c) {
            float x = zb[2 * j + c] * g, ax = x < 0 ? -x : x;
            if (ax > 0.9f) x = (x < 0 ? -1.0f : 1.0f) * (0.9f + 0.1f * T((ax - 0.9f) / 0.1f));
            output[2 * j + c] += (int32_t)(x * scale);
        }
    }
    k_limg = g1;
}
unsigned kaskade_active_mask(void) { return active_mask; }
/* Nach jedem Audio-Block (aus dem Interrupt, nach dem Rechnen): us = Rechenzeit des ganzen Blocks.
 * Modell: us = Grundlast + Stimmen · Kosten je Stimme (beide Kerne zusammen). Daraus die Stimmenzahl für
 * 85 % des Budgets; wird es trotzdem eng (über 92 %), klingt sofort die leiseste Stimme in ~5 ms aus. */
KA void kaskade_cpu_report(unsigned us, unsigned budget)
{
    unsigned n = 0;
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) n += V[i].act && !V[i].kill;
    float t = (float)us;
    if (!n) { k_ovh += (t - k_ovh) * 0.05f; if (k_ovh > 0.5f * (float)budget) k_ovh = 0.5f * (float)budget; return; }
    float per = (t - k_ovh) / (float)n; if (per < 20.0f) per = 20.0f;
    k_per = per > k_per ? per : k_per + (per - k_per) * 0.01f;   /* steigt sofort, fällt langsam (~0,3 s) */
    float c = (0.85f * (float)budget - k_ovh) / k_per;
    k_dyn = c < 2.0f ? 2U : c >= (float)K_CAP0 ? K_CAP0 : (unsigned)c;
    if (t > 0.92f * (float)budget && n > 2) {
        struct voice *q = 0;
        for (unsigned pass = 0; pass < 2 && !q; ++pass)
            for (unsigned i = 0; i < KASKADE_VOICES; ++i) {
                struct voice *x = &V[i];
                if (!x->act || x->kill || (pass == 0 && x->gate)) continue;
                if (!q || x->ae < q->ae) q = x;
            }
        if (q) { q->gate = q->held = 0; q->ast = q->fst = 3; q->kill = 1; }
    }
}
unsigned kaskade_voice_limit(void) { return k_dyn < k_cap ? k_dyn : k_cap; }
/* Bei Überlast des Audio-Interrupts: eine Stimme weniger (mindestens 2); gibt die neue Zahl zurück */
static unsigned k_ovl_cap = K_CAP0;
KC unsigned kaskade_overload(void)
{
    if (k_ovl_cap > 2) { --k_ovl_cap; lane_post(3U << 24 | k_ovl_cap); }
    return k_ovl_cap;
}
/* Neuer Klang: die Überlast-Grenze gilt wieder von vorn (6 Stimmen), bis es erneut zu viel wird */
static KC void k_cap_reset(void)
{
    if (k_ovl_cap != K_CAP0) { k_ovl_cap = K_CAP0; lane_post(3U << 24 | K_CAP0); }
}

/* ======================================================================
 * Steuerung
 * ====================================================================== */
#if defined(KASKADE_VIBE) && !defined(KASKADE_FM1_PRESETS)
#include "kaskade_presets_full.inc"
#else
#include "kaskade_presets.inc"
#endif

static KC void defaults(struct kaskade_patch *p)
{
    for (unsigned i = 0; i < KG_COUNT; ++i) p->g[i] = global_params[i].def;
    for (unsigned l = 0; l < KASKADE_LAYERS; ++l) {
        for (unsigned i = 0; i < KL_COUNT; ++i) p->l[l][i] = layer_params[i].def;
        p->layer_preset[l] = 255;
    }
    memcpy(p->name, "INIT        ", 12);
    p->arp_len = 8; p->arp_steps = 0xff;
}
static KC void as_reset(void);
KC void kaskade_init(void)
{
    as_reset();
    memset(V, 0, sizeof V);
    rng = 0x9e3779b9U; last_note = 60;
    for (unsigned i = 0; i < KASKADE_VOICES; ++i) {
        V[i].idx = (uint8_t)i;
        /* „Analog“: feste Verstimmung je Stimme, bei 100 % höchstens ±8 Cent (vorher ±50 Cent – zu viel) */
        V[i].c1 = rnd() * 0.08f; V[i].c2 = rnd() * 0.08f; V[i].c3 = rnd() * 0.08f; V[i].bias = rnd() * 0.02f;
        V[i].rs = 0x9e3779b9U * (i + 1U) | 1U;
    }
#if K_REVERB
    rv_setup();
#endif
    defaults(&patch);
    kaskade_preset_load(0, -1);
}
const struct kaskade_patch *kaskade_patch_get(void) { return &patch; }
static KC void derive_all(void) { derive_global(); for (unsigned l = 0; l < KASKADE_LAYERS; ++l) derive_layer(l); }
KC void kaskade_patch_set(const struct kaskade_patch *p)
{
    k_cap_reset();
    struct kaskade_patch c = *p;
    for (unsigned i = 0; i < KG_COUNT; ++i) if (c.g[i] > global_params[i].max) c.g[i] = global_params[i].def;
    for (unsigned l = 0; l < KASKADE_LAYERS; ++l)
        for (unsigned i = 0; i < KL_COUNT; ++i) if (c.l[l][i] > layer_params[i].max) c.l[l][i] = layer_params[i].def;
    if (c.arp_len < 1 || c.arp_len > 8 || !c.arp_steps) { c.arp_len = 8; c.arp_steps = 0xff; }   /* alter Speicherstand */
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

unsigned kaskade_preset_count(void) { return KP_COUNT; }
unsigned kaskade_category_count(void) { return KP_CATEGORIES; }
const char *kaskade_category_name(unsigned c) { return c < KP_CATEGORIES ? kp_categories[c].name : ""; }
unsigned kaskade_category_first(unsigned c) { return c < KP_CATEGORIES ? kp_categories[c].first : 0; }
unsigned kaskade_category_size(unsigned c) { return c < KP_CATEGORIES ? kp_categories[c].size : 0; }
static KC const uint8_t *kp_find(unsigned i)
{
    const uint8_t *d = kp_data;
    while (i--) { d += 12; while (*d != 255) d += 2; ++d; }
    return d;
}
/* Preset entpacken: Grundwerte, dann Abweichungen */
static KC void kp_unpack(unsigned i, uint8_t g[KG_COUNT], uint8_t l[KL_COUNT], char name[12])
{
    const uint8_t *d = kp_find(i);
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
    memcpy(n, kp_find(i), 12); n[12] = 0;
    for (int k = 11; k >= 0 && n[k] == ' '; --k) n[k] = 0;
    return n;
}
KC unsigned kaskade_preset_category(unsigned i)
{
    for (unsigned c = 0; c < KP_CATEGORIES; ++c) if (i >= kp_categories[c].first && i < kp_categories[c].first + kp_categories[c].size) return c;
    return 0;
}
static void kp_override(unsigned i, uint8_t g[KG_COUNT], uint8_t l[KL_COUNT]);
static void k_cap_reset(void);
KC void kaskade_preset_load(unsigned i, int layer)
{
    if (i >= KP_COUNT) return;
    k_cap_reset();
    struct { uint8_t g[KG_COUNT], l[KL_COUNT]; char name[12]; } pr;
    kp_unpack(i, pr.g, pr.l, pr.name);
    kp_override(i, pr.g, pr.l);   /* überschriebenes Werk-Preset? */
    if (layer >= 0 && layer < KASKADE_LAYERS) {
        memcpy(patch.l[layer], pr.l, KL_COUNT); patch.layer_preset[layer] = (uint8_t)i; derive_layer((unsigned)layer);
        return;
    }
    struct kaskade_patch c = patch;
#if KASKADE_HAS_MULTI
    unsigned multi = c.g[KG_MODE] == KASKADE_MULTI, mv = c.g[KG_MVOICES];
#endif
    uint8_t keep[4] = {c.g[KG_VOLUME], c.g[KG_DLYMIX], c.g[KG_DLYDIV], c.g[KG_DLYFB]};
    memcpy(c.g, pr.g, KG_COUNT);
    /* Lautstärke und Delay gehören zum Instrument, nicht zum Klang */
    c.g[KG_VOLUME] = keep[0]; c.g[KG_DLYMIX] = keep[1]; c.g[KG_DLYDIV] = keep[2]; c.g[KG_DLYFB] = keep[3];
#if KASKADE_HAS_MULTI
    if (multi) { c.g[KG_MODE] = KASKADE_MULTI; c.g[KG_MVOICES] = (uint8_t)mv; }
#endif
#if KASKADE_VOICES_N > 6
    /* Werk-Presets kennen nur 4/5/6 Stimmen; "6" (das Maximum dort) heißt hier: alle Stimmen */
    if (c.g[KG_MVOICES] == 2 && c.g[KG_MODE] != KASKADE_MULTI) c.g[KG_MVOICES] = MV_ALL;
#endif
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

/* Speicherstände vor dem dritten Oszillator: dieselbe Reihenfolge, nur KL_COUNT_V1 Werte je Ebene */
struct kaskade_patch_v1 {
    uint8_t g[KG_COUNT_V2];
    uint8_t l[KASKADE_LAYERS][KL_COUNT_V1];
    char name[12];
    uint8_t layer_preset[KASKADE_LAYERS];
    uint8_t arp_len, arp_steps;
};
/* Stände bis B5: ohne Hall-Werte am Ende von g */
struct kaskade_patch_v2 {
    uint8_t g[KG_COUNT_V2];
    uint8_t l[KASKADE_LAYERS][KL_COUNT];
    char name[12];
    uint8_t layer_preset[KASKADE_LAYERS];
    uint8_t arp_len, arp_steps;
};
static KC void g_from_v2(uint8_t *g, const uint8_t *o)
{
    memcpy(g, o, KG_COUNT_V2);
    for (unsigned i = KG_COUNT_V2; i < KG_COUNT; ++i) g[i] = (uint8_t)global_params[i].def;
}
static KC void patch_from_v2l(struct kaskade_patch *d, const struct kaskade_patch_v2 *o)
{
    g_from_v2(d->g, o->g);
    memcpy(d->l, o->l, sizeof d->l);
    memcpy(d->name, o->name, 12); memcpy(d->layer_preset, o->layer_preset, KASKADE_LAYERS);
    d->arp_len = o->arp_len; d->arp_steps = o->arp_steps;
}
static KC void patch_from_v1(struct kaskade_patch *d, const struct kaskade_patch_v1 *o)
{
    g_from_v2(d->g, o->g);
    for (unsigned l = 0; l < KASKADE_LAYERS; ++l) {
        memcpy(d->l[l], o->l[l], KL_COUNT_V1);
        for (unsigned i = KL_COUNT_V1; i < KL_COUNT; ++i) d->l[l][i] = (uint8_t)layer_params[i].def;
    }
    memcpy(d->name, o->name, 12); memcpy(d->layer_preset, o->layer_preset, KASKADE_LAYERS);
    d->arp_len = o->arp_len; d->arp_steps = o->arp_steps;
}
/* Stände vor B5 (Format 2): Oktavlagen ohne 32' (eine Stufe tiefer gezählt), Resonanz linear zur Singschwelle.
 * Umgerechnet, damit sie gleich klingen. */
static KC void patch_from_v2(struct kaskade_patch *p)
{
    for (unsigned l = 0; l < KASKADE_LAYERS; ++l) {
        uint8_t *v = p->l[l];
        static const uint8_t oc[3] = {KL_O1OCT, KL_O2OCT, KL_O3OCT};
        for (unsigned i = 0; i < 3; ++i) v[oc[i]] = (uint8_t)(v[oc[i]] < 3 ? v[oc[i]] + 1 : 4);
        float r = (float)v[KL_RES] * 0.0102f / 1.25f;
        unsigned n = (unsigned)(100.0f * kpow(r < 1e-4f ? 1e-4f : r, 0.625f) + 0.5f);
        v[KL_RES] = (uint8_t)(v[KL_RES] ? (n > 100 ? 100 : n) : 0);
    }
}
/* Gespeicherten Klang lesen, ob alt oder neu (Länge sagt es; dahinter ein Formatbyte ab B5): 0 = ok */
KC int kaskade_patch_import(struct kaskade_patch *d, const void *buf, int bytes)
{
    if (bytes >= (int)sizeof *d) {
        memcpy(d, buf, sizeof *d);
        if (bytes == (int)sizeof *d || ((const uint8_t *)buf)[sizeof *d] < 3) patch_from_v2(d);
        return 0;
    }
    if (bytes >= (int)sizeof(struct kaskade_patch_v2)) {   /* bis B5: ohne Hall */
        struct kaskade_patch_v2 o; memcpy(&o, buf, sizeof o);
        patch_from_v2l(d, &o);
        if (bytes == (int)sizeof o || ((const uint8_t *)buf)[sizeof o] < 3) patch_from_v2(d);
        return 0;
    }
    if (bytes >= (int)sizeof(struct kaskade_patch_v1) - 2) {
        struct kaskade_patch_v1 o; memset(&o, 0, sizeof o);   /* ohne Arp-Bytes (noch älter): 0 = Standard */
        memcpy(&o, buf, (unsigned)bytes < sizeof o ? (unsigned)bytes : sizeof o);
        patch_from_v1(d, &o); patch_from_v2(d); return 0;
    }
    return -1;
}
/* Werk-Preset überschreiben: Klang der Stimme (bzw. des Instruments) wird zum Preset;
 * gespeichert wird ein ganzer Klang, Ebene 0 enthält die Stimme. */
static KC int kf_index(int layer, struct kaskade_patch *c)
{
    unsigned l = layer < 0 ? 0U : (unsigned)layer, i = patch.layer_preset[l];
    if (i >= KP_COUNT) return -1;
    *c = patch;
    memcpy(c->l[0], patch.l[l], KL_COUNT);
    return (int)i;
}
#ifdef KASKADE_VIBE
int vibe_store_write(const char *name, const void *data, int bytes);
int vibe_store_read(const char *name, void *data, int max_bytes);
int vibe_store_delete(const char *name);
static void kf_name(char n[5], unsigned i) { n[0] = 'f'; n[1] = (char)('0' + i / 100); n[2] = (char)('0' + i / 10 % 10); n[3] = (char)('0' + i % 10); n[4] = 0; }
static void kp_override(unsigned i, uint8_t g[KG_COUNT], uint8_t l[KL_COUNT])
{
    struct kaskade_patch o; uint8_t raw[sizeof o + 1]; char n[5]; kf_name(n, i);
    if (kaskade_patch_import(&o, raw, vibe_store_read(n, raw, sizeof raw))) return;   /* auch ältere Stände */
    memcpy(g, o.g, KG_COUNT); memcpy(l, o.l[0], KL_COUNT);
}
int kaskade_factory_store(int layer)
{
    struct kaskade_patch c; int i = kf_index(layer, &c); char n[5];
    if (i < 0) return 1;
    kf_name(n, (unsigned)i);
    uint8_t raw[sizeof c + 1]; memcpy(raw, &c, sizeof c); raw[sizeof c] = 3;   /* Formatbyte */
    return vibe_store_write(n, raw, sizeof raw) ? -1 : 0;
}
int kaskade_factory_reset(int layer)
{
    struct kaskade_patch c; int i = kf_index(layer, &c); char n[5];
    if (i < 0) return 1;
    kf_name(n, (unsigned)i); (void)vibe_store_delete(n);
    kaskade_preset_load((unsigned)i, layer);
    return 0;
}
void kaskade_set_rate(float sr) { k_sr = sr; derive_all(); }
#else
/* ======================================================================
 * Speicher: Flash-Sektoren am Ende des Sample-Bereichs (je 8 Plätze: 16 Projekte, dann eigene Klänge)
 * ====================================================================== */
enum { KS_MAGIC = 0x314b534bU, KS_MAGIC2 = 0x324b534bU, KS_MAGIC3 = 0x334b534bU, KS_PER_SECTOR = 8 };
/* Eintrag ab dem dritten Oszillator (KS_MAGIC2); ältere Sektoren (KS_MAGIC, ks_record_v1) werden beim
 * Lesen umgerechnet und beim nächsten Schreiben des Sektors ganz ins neue Format gebracht. */
struct ks_record { uint32_t magic; uint8_t slot, track, version, pad; struct kaskade_patch patch; uint32_t crc; };
struct ks_record_v1 { uint32_t magic; uint8_t slot, track, version, pad; struct kaskade_patch_v1 patch; uint32_t crc; };
/* KS_MAGIC2 (dritter Oszillator bis B5, ohne Hall); seit B6 KS_MAGIC3 mit Hall-Werten */
struct ks_record_v2 { uint32_t magic; uint8_t slot, track, version, pad; struct kaskade_patch_v2 patch; uint32_t crc; };
_Static_assert(sizeof(struct ks_record) >= sizeof(struct ks_record_v2), "in place v2");
_Static_assert(sizeof(struct ks_record) * KS_PER_SECTOR <= FM1_FLASH_SECTOR_BYTES, "kaskade sector");
_Static_assert(sizeof(struct ks_record) >= sizeof(struct ks_record_v1), "in place");
/* Die zwei Arp-Rhythmus-Bytes lagen in den früheren Füllbytes: noch ältere Einträge bleiben lesbar */
_Static_assert(offsetof(struct ks_record_v1, crc) == ((8 + sizeof(struct kaskade_patch_v1) - 2 + 3) & ~3U), "ks_record_v1 layout");
static int ks_ok(const struct ks_record *r) { return r->magic == KS_MAGIC3 && r->crc == ~groove_crc32(~0U, r, offsetof(struct ks_record, crc)); }
static int ks_ok_v2(const struct ks_record_v2 *r) { return r->magic == KS_MAGIC2 && r->crc == ~groove_crc32(~0U, r, offsetof(struct ks_record_v2, crc)); }
static int ks_ok_v1(const struct ks_record_v1 *r) { return r->magic == KS_MAGIC && r->crc == ~groove_crc32(~0U, r, offsetof(struct ks_record_v1, crc)); }
static KC void ks_from_v1(struct ks_record *d, const struct ks_record_v1 *o)
{
    struct ks_record t; memset(&t, 0xff, sizeof t);
    t.magic = KS_MAGIC3; t.slot = o->slot; t.track = o->track; t.version = 2; t.pad = 0;
    patch_from_v1(&t.patch, &o->patch);
    t.crc = ~groove_crc32(~0U, &t, offsetof(struct ks_record, crc));
    *d = t;
}
static KC void ks_from_v2(struct ks_record *d, const struct ks_record_v2 *o)
{
    struct ks_record t; memset(&t, 0xff, sizeof t);
    t.magic = KS_MAGIC3; t.slot = o->slot; t.track = o->track; t.version = o->version; t.pad = 0;
    patch_from_v2l(&t.patch, &o->patch);
    t.crc = ~groove_crc32(~0U, &t, offsetof(struct ks_record, crc));
    *d = t;
}
_Static_assert(GROOVE_PROJECT_SLOTS + KASKADE_USER_SLOTS <= 3 * KS_PER_SECTOR, "kaskade user slots");
static uint8_t ks_sector[FM1_FLASH_SECTOR_BYTES] __attribute__((aligned(4)));

/* Plätze: 0–15 Projekte, 16–21 eigene Klänge, ab 24 überschriebene Werk-Presets
 * (eigene Sektoren ab GROOVE_KASKADE_FACTORY_OFFSET im abgeschalteten Sample-Bereich). */
enum { KS_FACTORY0 = 3 * KS_PER_SECTOR, KS_SLOTS = KS_FACTORY0 + KP_COUNT };
/* Werk-Presets über 136 (Juno, B12): ihre Kopien im dritten DX7-Bank-Sektor (im Synth-Modus unbenutzt) */
/* Werk-Presets ab 144 (DRUMS 2, B22): im zweiten DX7-Bank-Sektor */
_Static_assert(KP_COUNT <= 19 * KS_PER_SECTOR, "kaskade factory copies");
static uint32_t ks_addr(unsigned slot)
{
    if (slot >= KS_FACTORY0) {
        slot -= KS_FACTORY0;
        if (slot >= 18 * KS_PER_SECTOR) return GROOVE_LIBRARY_OFFSET + 1U * FM1_FLASH_SECTOR_BYTES;
        if (slot >= 17 * KS_PER_SECTOR) return GROOVE_LIBRARY_OFFSET + 2U * FM1_FLASH_SECTOR_BYTES;
        return GROOVE_KASKADE_FACTORY_OFFSET + (slot / KS_PER_SECTOR) * FM1_FLASH_SECTOR_BYTES;
    }
    return GROOVE_KASKADE_OFFSET + (slot / KS_PER_SECTOR) * FM1_FLASH_SECTOR_BYTES;
}
/* p = 0: Platz löschen */
static KC int ks_write(unsigned slot, const struct kaskade_patch *p)
{
    if (slot >= KS_SLOTS) return -1;
    if (fm1_flash_size() < GROOVE_FLASH_BYTES) return FM1_FLASH_UNAVAILABLE;
    uint32_t addr = ks_addr(slot);
    int r = fm1_flash_read(addr, ks_sector, sizeof ks_sector);
    if (r) return r;
    struct ks_record *all = (struct ks_record *)ks_sector;
    unsigned fresh = 0;
    for (unsigned i = 0; i < KS_PER_SECTOR; ++i) fresh |= ks_ok(&all[i]);
    if (!fresh) {   /* alter Sektor: von hinten nach vorn ins neue Format (die neuen Einträge sind größer) */
        unsigned v2 = 0;
        for (unsigned i = 0; i < KS_PER_SECTOR; ++i) {
            struct ks_record_v2 o; memcpy(&o, ks_sector + i * sizeof o, sizeof o); v2 |= ks_ok_v2(&o);
        }
        for (int i = KS_PER_SECTOR - 1; i >= 0; --i) {
            if (v2) {
                struct ks_record_v2 o; memcpy(&o, ks_sector + (unsigned)i * sizeof o, sizeof o);
                if (ks_ok_v2(&o)) ks_from_v2(&all[i], &o); else memset(&all[i], 0xff, sizeof all[i]);
            } else {
                struct ks_record_v1 o; memcpy(&o, ks_sector + (unsigned)i * sizeof o, sizeof o);
                if (ks_ok_v1(&o)) ks_from_v1(&all[i], &o); else memset(&all[i], 0xff, sizeof all[i]);
            }
        }
    }
    /* Fremde/gelöschte Einträge im selben Sektor gelten als leer */
    for (unsigned i = 0; i < KS_PER_SECTOR; ++i)
        if (!ks_ok(&all[i])) memset(&all[i], 0xff, sizeof all[i]);
    struct ks_record *rec = &all[slot % KS_PER_SECTOR];
    memset(rec, 0xff, sizeof *rec);
    if (p) {
        rec->magic = KS_MAGIC3; rec->slot = (uint8_t)slot; rec->track = (uint8_t)kaskade_track(); rec->version = 3; rec->pad = 0;
        rec->patch = *p;
        rec->crc = ~groove_crc32(~0U, rec, offsetof(struct ks_record, crc));
    }
    r = fm1_flash_erase(addr);
    if (!r) r = fm1_flash_write(addr, ks_sector, KS_PER_SECTOR * sizeof(struct ks_record));
    return r;
}
static KC int ks_read(unsigned slot, struct ks_record *rec)
{
    uint32_t addr = ks_addr(slot) + (slot % KS_PER_SECTOR) * sizeof *rec;
    int r = slot >= KS_SLOTS ? -1 : fm1_flash_size() < GROOVE_FLASH_BYTES ? FM1_FLASH_UNAVAILABLE : 0;
    if (!r) r = fm1_flash_read(addr, rec, sizeof *rec);
    if (!r && !(ks_ok(rec) && rec->slot == slot)) {
        /* älteres Format an der alten Stelle? (bis B5, dann vor dem dritten Oszillator) */
        struct ks_record_v2 o2;
        r = fm1_flash_read(ks_addr(slot) + (slot % KS_PER_SECTOR) * sizeof o2, &o2, sizeof o2);
        if (!r && ks_ok_v2(&o2) && o2.slot == slot) ks_from_v2(rec, &o2);
        else if (!r) {
            struct ks_record_v1 o;
            r = fm1_flash_read(ks_addr(slot) + (slot % KS_PER_SECTOR) * sizeof o, &o, sizeof o);
            if (!r && ks_ok_v1(&o) && o.slot == slot) ks_from_v1(rec, &o); else if (!r) r = 1;
        }
    }
    if (!r && rec->version < 3) { patch_from_v2(&rec->patch); rec->version = 3; }
    return r;
}
KC int kaskade_store(unsigned slot) { return slot < KS_FACTORY0 ? ks_write(slot, &patch) : -1; }
KC int kaskade_load(unsigned slot)
{
    if (slot >= KS_FACTORY0) return -1;
    unsigned proj = slot < GROOVE_PROJECT_SLOTS;
    struct ks_record rec;
    int r = ks_read(slot, &rec);
    if (r) {
        if (proj) kaskade_track_set(KASKADE_NONE);
        return r;
    }
    kaskade_patch_set(&rec.patch);
    if (proj) kaskade_track_set(rec.track);
    lane_post(2U << 24);
    return 0;
}
static KC void kp_override(unsigned i, uint8_t g[KG_COUNT], uint8_t l[KL_COUNT])
{
#ifdef KASKADE_NORMALIZE
    (void)i; (void)g; (void)l; return;
#endif
    struct ks_record rec;
    if (ks_read(KS_FACTORY0 + i, &rec)) return;
    memcpy(g, rec.patch.g, KG_COUNT); memcpy(l, rec.patch.l[0], KL_COUNT);
}
KC int kaskade_factory_store(int layer)
{
    struct kaskade_patch c; int i = kf_index(layer, &c);
    return i < 0 ? 1 : ks_write(KS_FACTORY0 + (unsigned)i, &c);
}
KC int kaskade_factory_reset(int layer)
{
    struct kaskade_patch c; int i = kf_index(layer, &c);
    if (i < 0) return 1;
    int r = ks_write(KS_FACTORY0 + (unsigned)i, 0);
    if (!r) kaskade_preset_load((unsigned)i, layer);
    return r;
}
#if KASKADE_VOICES_N > 6 && !defined(KASKADE_NORMALIZE) && !defined(KASKADE_RAW)   /* nicht in der Mess-App (Phase A) */
/* Letzter Zustand (Kaskade Raw): der ganze aktuelle Klang wird ein paar Sekunden nach der letzten Änderung
 * gesichert und beim Einschalten wiederhergestellt. Eigener Sektor (der vierte DX7-Bank-Sektor, im Synth-
 * Modus unbenutzt), fortlaufend beschrieben: 13 Einträge je Sektor, erst dann wird gelöscht – schont den Flash. */
#define AS_ADDR (GROOVE_LIBRARY_OFFSET + 3U * FM1_FLASH_SECTOR_BYTES)
struct as_rec { uint32_t magic, seq; struct kaskade_patch patch; uint32_t crc; };
enum { AS_MAGIC = 0x5341534bU, AS_SZ = sizeof(struct as_rec), AS_N = FM1_FLASH_SECTOR_BYTES / AS_SZ };
static struct kaskade_patch as_saved;
static uint32_t as_seq, as_changed, as_written;
static unsigned as_next, as_ok, as_dirty, as_tried;
static int as_valid(const struct as_rec *r) { return r->magic == AS_MAGIC && r->crc == ~groove_crc32(~0U, r, offsetof(struct as_rec, crc)); }
static KC void as_restore(void)
{
    if (fm1_flash_size() < GROOVE_FLASH_BYTES) return;
    struct as_rec r, best; unsigned found = 0; as_next = AS_N;
    for (unsigned i = 0; i < AS_N; ++i) {
        if (fm1_flash_read(AS_ADDR + i * AS_SZ, &r, sizeof r)) return;
        if (as_valid(&r)) { if (!found || r.seq > best.seq) { best = r; found = 1; } }
        else if (r.magic == 0xffffffffU && as_next == AS_N) as_next = i;
    }
    as_ok = 1;
    if (found) { as_seq = best.seq; kaskade_patch_set(&best.patch); }
    as_saved = patch;
}
static KC void as_reset(void) { as_tried = as_ok = as_dirty = 0; }
KC void kaskade_autosave_tick(uint32_t now)
{
    /* erst in der Hauptschleife, wenn das Laden von Projekt und Einstellungen beim Start vorbei ist */
    if (!as_tried) { as_tried = 1; as_restore(); return; }
    if (!as_ok) return;
    if (memcmp(&patch, &as_saved, sizeof patch)) {
        if (!as_dirty) as_dirty = 1;
        as_changed = now; as_saved = patch;
        return;
    }
    /* 3 s nach der letzten Änderung; möglichst in einer Spielpause (Schreiben hält das Audio kurz an),
     * spätestens nach 60 s */
    if (!as_dirty || now - as_changed < 3000U || now - as_written < 3000U) return;
    if (active_mask && now - as_changed < 60000U) return;
    struct as_rec r; memset(&r, 0xff, sizeof r);
    r.magic = AS_MAGIC; r.seq = ++as_seq; r.patch = patch;
    r.crc = ~groove_crc32(~0U, &r, offsetof(struct as_rec, crc));
    if (as_next >= AS_N) { if (fm1_flash_erase(AS_ADDR)) return; as_next = 0; }
    if (!fm1_flash_write(AS_ADDR + as_next * AS_SZ, &r, sizeof r)) { ++as_next; as_dirty = 0; }
    else as_next = AS_N;   /* Fehler: beim nächsten Mal Sektor neu */
    as_written = now;
}
#else
static KC void as_reset(void) {}
KC void kaskade_autosave_tick(uint32_t now) { (void)now; }
#endif
/* Eigene Klänge: Plätze hinter den Projekten (dritter Flash-Sektor) */
#if KASKADE_USER_SLOTS
KC int kaskade_user_store(unsigned n) { return kaskade_store(GROOVE_PROJECT_SLOTS + n); }
KC int kaskade_user_load(unsigned n) { return kaskade_load(GROOVE_PROJECT_SLOTS + n); }
#endif
#endif
