/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Kaskade: Drum-Kits. Eine Klangebene wird zum Schlagzeug, wenn OSC1 WAV über 60 steht (61..80 = Kit 1..20):
 * dann spielt jede Taste ein eigenes Instrument (Taste im Oktavbereich: C Bassdrum, C# Rim, D Snare, D# Clap,
 * E/F/G Toms, F# Hi-Hat zu, G# Shaker, A Hi-Hat offen, A# Cowbell, B Becken). Jede Oktave ist dasselbe Kit,
 * eine Oktave höher oder tiefer um 3 Halbtöne gestimmt (Oktave von C4 = Original).
 * Alles synthetisch, wie bei den Drum-Machines der 80er: Sinus mit Tonhöhen-Hüllkurve, Rauschen durch Filter,
 * sechs Rechteck-Oszillatoren für Metall, FM für Glocken und Zaps. Keine Samples (kein Flash-Platz nötig).
 * Die Seiten DRUM KIT / DRUM SHAPE regeln das ganze Kit: TUNE (OSC2 SEM/FIN), DECAY (A DECAY), TONE (CUTOFF),
 * SNAP (RESO), DRIVE, VELOCITY, LEVEL – dieselben Speicherplätze wie beim Synth, also kein neues Format. */
enum { DK_KICK, DK_SNARE, DK_CLAP, DK_TOM, DK_HAT, DK_CYM, DK_RIM, DK_COW, DK_FM, DK_SHAKER };
struct dk_inst { uint8_t model, choke; uint16_t f, dec; uint8_t tone, snap, lev; int8_t pan; };
struct dk_kit { const char *name; struct dk_inst i[12]; };
#include "kaskade_drumkits.inc"   /* erzeugt von tools/kaskade/drums.py: DK_KITS, dk_kits[] */

const char *kaskade_kit_name(unsigned kit) { return kit >= 1 && kit <= DK_KITS ? dk_kits[kit - 1].name : "SYNTH"; }
unsigned kaskade_kit_count(void) { return DK_KITS; }
enum { DV_N = 10 };
struct dvoice {
    uint8_t act, model, layer, inst, choke, kill;
    uint32_t rs, t, per, age;
    float amp, ad, pe, pd, depth, f0, ph[6], inc[6];
    float cl, cd, b, bd, s1, s2, g, a2, kq, nmix, tone, ll, lr, drv, dnorm, burst, tail, td;
};
static struct dvoice DV[DV_N];
static uint32_t dk_age;
#define DK_ISR (1.0f / KSR)

static KA float dk_sin(float ph)   /* ph in [0,1): sin(2π ph), parabolisch mit Korrektur */
{
    float x = ph * 2.0f - 1.0f;                 /* -1..1 */
    float y = 4.0f * x * (1.0f - (x < 0 ? -x : x));
    y = 0.225f * (y * (y < 0 ? -y : y) - y) + y;
    return -y;
}
static KA float dk_noise(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; *s = x; return (float)(int32_t)x * (1.0f / 2147483648.0f); }
/* eigene Kopien im RAM (KA): Notenbeginn läuft im Audio-Interrupt, auch während Flash geschrieben wird */
static KA float dk_exp2(float x)
{
    if (x < -60.0f) return 0.0f;
    if (x > 60.0f) x = 60.0f;
    int i = (int)(x + 128.0f) - 128; float f = x - (float)i;
    float p = 1.0f + f * (0.693147f + f * (0.240227f + f * (0.0555041f + f * (0.00961813f + f * 0.00133336f))));
    union { float f; int32_t i; } u; u.i = (i + 127) << 23;
    return p * u.f;
}
static KA float dk_s(float x) { float x2 = x * x; return x * (1.0f - x2 * (0.1666667f - x2 * (0.00833333f - x2 * (0.000198413f - x2 * 2.7557e-6f)))); }
static KA float dk_coef(float t60) { return t60 <= 0.0005f ? 0.0f : dk_exp2(-9.966f * DK_ISR / t60); }   /* Faktor je Sample bis -60 dB */
/* Filter (TPT-SVF) für eine feste Frequenz bei Notenbeginn */
static KA void dk_svf(struct dvoice *v, float fc, float q)
{
    float x = 3.14159265f * fc * DK_ISR;
    if (x > 1.45f) x = 1.45f;
    v->g = dk_s(x) / dk_s(1.5707963f - x);
    v->kq = 1.0f / q;
    v->a2 = 1.0f / (1.0f + v->g * (v->g + v->kq));
    v->s1 = v->s2 = 0.0f;
}
/* gibt Hochpass, setzt *bp; Tiefpass ergibt sich als x - kq·bp - hp */
static KA float dk_filt(struct dvoice *v, float x, float *bp)
{
    float hp = (x - (v->g + v->kq) * v->s1 - v->s2) * v->a2;
    float b = v->g * hp + v->s1; v->s1 = v->g * hp + b;
    float l = v->g * b + v->s2; v->s2 = v->g * b + l;
    *bp = b;
    return hp;
}

static KA void drum_on(unsigned layer, unsigned note, float vel)
{
    unsigned kit = (unsigned)LD[layer].kit;
    if (!kit || kit > DK_KITS) return;
    const struct layer_dsp *L = &LD[layer];
    unsigned inst = note % 12U;
    int oct = (int)(note / 12U) - 5;
    const struct dk_inst *d = &dk_kits[kit - 1].i[inst];
    if (!d->lev) return;
    /* gleiches Instrument und Choke-Gruppe (Hi-Hats): weich abwürgen statt hart abschneiden */
    for (unsigned i = 0; i < DV_N; ++i) {
        struct dvoice *x = &DV[i];
        if (x->act && x->layer == layer && (x->inst == inst || (d->choke && x->choke == d->choke))) x->kill = 1;
    }
    struct dvoice *v = 0;
    for (unsigned i = 0; i < DV_N && !v; ++i) if (!DV[i].act) v = &DV[i];
    if (!v) {   /* voll: die älteste */
        uint32_t best = 0;
        for (unsigned i = 0; i < DV_N; ++i) if (!v || dk_age - DV[i].age > best) { best = dk_age - DV[i].age; v = &DV[i]; }
    }
    float tune = L->dtune * dk_exp2((float)oct * 0.25f);   /* ±3 Halbtöne je Oktave */
    float dec = (float)d->dec * 0.001f * L->ddec, tone = (float)d->tone * 0.01f, snap = (float)d->snap * 0.01f + L->dsnap;
    float tm = L->dtone;   /* Ton-Faktor für Filterfrequenzen */
    snap = snap < 0 ? 0 : snap > 1.2f ? 1.2f : snap;
    float ve = 1.0f - L->vel + L->vel * vel;
    float lev = (float)d->lev * 0.01f * ve * L->gain * 0.55f, pan = (float)d->pan * 0.01f;
    struct dvoice n = {0};
    n.act = 1; n.model = d->model; n.layer = (uint8_t)layer; n.inst = (uint8_t)inst; n.choke = d->choke;
    n.rs = 0x9e3779b9U ^ (note * 2654435761U) ^ (dk_age * 40503U); if (!n.rs) n.rs = 1;
    n.age = ++dk_age;
    n.ll = lev * (1.0f - pan * 0.7f); n.lr = lev * (1.0f + pan * 0.7f);
    n.drv = 1.0f + L->ddrive * 6.0f; n.dnorm = 1.0f / (1.0f + L->ddrive * 2.0f);
    n.f0 = (float)d->f * tune;
    n.amp = 1.0f; n.ad = dk_coef(dec);
    switch (d->model) {
    case DK_KICK: case DK_TOM:
        n.depth = d->model == DK_KICK ? snap * 7.0f : snap * 1.2f;
        n.pe = 1.0f; n.pd = dk_coef(d->model == DK_KICK ? 0.045f + 0.03f * (1.0f - snap) : 0.09f);
        n.cl = (d->model == DK_KICK ? tone * 0.9f : tone * 0.35f) * (0.6f + 0.4f * vel); n.cd = dk_coef(0.004f);
        dk_svf(&n, (d->model == DK_KICK ? 3500.0f : 2500.0f) * tm, 0.7f);
        break;
    case DK_SNARE:
        n.b = 1.0f; n.bd = dk_coef(dec * 0.45f); n.nmix = 0.35f + snap * 0.65f;
        n.inc[0] = n.f0 * DK_ISR; n.inc[1] = n.f0 * 1.48f * DK_ISR;
        n.pe = 1.0f; n.pd = dk_coef(0.02f); n.depth = 0.5f;
        dk_svf(&n, (1500.0f + tone * 8000.0f) * tm, 0.9f);
        break;
    case DK_CLAP:
        n.burst = 0.0f; n.tail = 1.0f; n.td = dk_coef(dec); n.bd = dk_coef(0.012f); n.ad = 1.0f; n.t = 0;
        n.per = (uint32_t)(0.0095f * KSR);
        dk_svf(&n, (700.0f + tone * 2200.0f) * tm, 1.6f + snap * 2.0f);
        break;
    case DK_HAT: case DK_CYM: {
        static const float r[6] = {1.0f, 1.4827f, 1.8003f, 2.5460f, 2.6303f, 3.8966f};   /* Verhältnisse wie beim 808 */
        float base = n.f0;
        for (unsigned k = 0; k < 6; ++k) { n.inc[k] = base * r[k] * DK_ISR; n.ph[k] = (float)k * 0.137f; }
        n.nmix = snap;
        dk_svf(&n, (d->model == DK_HAT ? 6000.0f + tone * 8000.0f : 3500.0f + tone * 6000.0f) * tm, d->model == DK_HAT ? 1.2f : 0.8f);
        n.cl = 1.0f; n.cd = dk_coef(d->model == DK_HAT ? 0.01f : 0.05f);
        break;
    }
    case DK_RIM:
        n.inc[0] = n.f0 * DK_ISR; n.cl = 0.5f + snap; n.cd = dk_coef(0.003f);
        dk_svf(&n, (1500.0f + tone * 4000.0f) * tm, 2.0f);
        break;
    case DK_COW:
        n.inc[0] = n.f0 * DK_ISR; n.inc[1] = n.f0 * 1.507f * DK_ISR;
        n.b = 1.0f; n.bd = dk_coef(0.03f + 0.05f * snap);
        dk_svf(&n, n.f0 * (1.3f + tone) * tm, 3.0f);
        break;
    case DK_FM:
        n.inc[0] = n.f0 * DK_ISR; n.inc[1] = n.f0 * (1.0f + snap * 3.41f) * DK_ISR;
        n.b = tone * 8.0f; n.bd = dk_coef(dec * 0.4f);
        n.pe = 1.0f; n.pd = dk_coef(0.03f); n.depth = snap * 0.8f;
        break;
    case DK_SHAKER:
        n.burst = 0.0f; n.td = 1.0f / (0.006f * KSR + 1.0f);
        dk_svf(&n, (4000.0f + tone * 7000.0f) * tm, 1.0f);
        break;
    }
    *v = n;
}
static KA void drums_off(void) { for (unsigned i = 0; i < DV_N; ++i) DV[i].act = 0; }
static KA unsigned drums_active(void) { unsigned a = 0; for (unsigned i = 0; i < DV_N; ++i) a |= DV[i].act; return a; }
static KA float dk_sat(float x) { return x / (1.0f + (x < 0 ? -x : x) * 0.5f); }

static KA void drums_render(float *ol, float *orr)
{
    for (unsigned vi = 0; vi < DV_N; ++vi) {
        struct dvoice *v = &DV[vi];
        if (!v->act) continue;
        float amp = v->amp, bp;
        const float ad = v->ad, kill = v->kill ? 0.9965f : 1.0f;   /* abwürgen: ~6 ms */
        for (unsigned j = 0; j < FM1_BLOCK_FRAMES; ++j) {
            float y;
            switch (v->model) {
            case DK_KICK: case DK_TOM: {
                v->pe *= v->pd;
                v->ph[0] += v->f0 * (1.0f + v->depth * v->pe) * DK_ISR; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
                y = dk_sin(v->ph[0]);
                if (v->cl > 0.0005f) {   /* Anschlag: kurzes gefiltertes Rauschen */
                    (void)dk_filt(v, dk_noise(&v->rs), &bp);
                    y += bp * v->cl * 2.0f; v->cl *= v->cd;
                }
                break;
            }
            case DK_SNARE: {
                v->pe *= v->pd;
                float pm = 1.0f + v->depth * v->pe;
                v->ph[0] += v->inc[0] * pm; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
                v->ph[1] += v->inc[1] * pm; if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
                float body = (dk_sin(v->ph[0]) + 0.55f * dk_sin(v->ph[1])) * v->b; v->b *= v->bd;
                float hp = dk_filt(v, dk_noise(&v->rs), &bp);
                y = body * (1.0f - v->nmix * 0.6f) + (hp * 0.6f + bp * 0.7f) * v->nmix * 1.4f;
                break;
            }
            case DK_CLAP: {
                /* drei schnelle Schläge im Abstand von ~9 ms, ab dem dritten die Fahne */
                if (v->t < 3U * v->per && v->t % v->per == 0U) v->burst = 1.0f;
                float e = v->burst + (v->t >= 2U * v->per ? v->tail * 0.55f : 0.0f);
                v->burst *= v->bd; if (v->t >= 2U * v->per) v->tail *= v->td;
                (void)dk_filt(v, dk_noise(&v->rs), &bp);
                y = bp * e * 2.2f * amp;
                if (++v->t > 3U * v->per && v->tail < 0.0002f) amp = 0.0f;
                goto out_noamp;   /* eigene Hüllkurve: amp bleibt 1 (nur Abwürgen) */
            }
            case DK_HAT: case DK_CYM: {
                float m = 0.0f;
                for (unsigned k = 0; k < 6; ++k) { v->ph[k] += v->inc[k]; if (v->ph[k] >= 1.0f) v->ph[k] -= 1.0f; m += v->ph[k] < 0.5f ? 1.0f : -1.0f; }
                m = m * (1.0f / 6.0f) * (1.0f - v->nmix * 0.8f) + dk_noise(&v->rs) * v->nmix;
                float hp = dk_filt(v, m, &bp);
                y = (v->model == DK_HAT ? hp * 0.8f + bp * 0.6f : bp * 0.9f + hp * 0.5f) * 2.3f;
                y *= 1.0f + v->cl * 0.6f; v->cl *= v->cd;
                break;
            }
            case DK_RIM: {
                v->ph[0] += v->inc[0]; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
                (void)dk_filt(v, dk_noise(&v->rs) * v->cl + dk_sin(v->ph[0]), &bp);
                y = bp * 1.6f; v->cl *= v->cd;
                break;
            }
            case DK_COW: {
                v->ph[0] += v->inc[0]; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
                v->ph[1] += v->inc[1]; if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
                float sq = (v->ph[0] < 0.5f ? 0.5f : -0.5f) + (v->ph[1] < 0.5f ? 0.5f : -0.5f);
                (void)dk_filt(v, sq, &bp);
                y = bp * (0.35f + 0.65f * v->b) * 1.5f; v->b *= v->bd;
                break;
            }
            case DK_FM: {
                v->pe *= v->pd;
                float pm = 1.0f + v->depth * v->pe;
                v->ph[1] += v->inc[1] * pm; if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
                float mo = dk_sin(v->ph[1]) * v->b * 0.159f; v->b *= v->bd;
                v->ph[0] += v->inc[0] * pm; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
                float p = v->ph[0] + mo; p -= (float)(int)p; if (p < 0) p += 1.0f;
                y = dk_sin(p);
                break;
            }
            default: {   /* DK_SHAKER: Rauschen mit weichem Einsatz */
                if (v->burst < 1.0f) { v->burst += v->td; if (v->burst > 1.0f) v->burst = 1.0f; }
                float hp = dk_filt(v, dk_noise(&v->rs), &bp);
                y = (hp * 0.7f + bp * 0.5f) * v->burst * 1.8f;
                break;
            }
            }
            y *= amp; amp *= ad;
        out_noamp:
            amp *= kill;
            if (v->drv > 1.001f) y = dk_sat(y * v->drv) * v->dnorm * 1.6f;
            ol[j] += y * v->ll; orr[j] += y * v->lr;
        }
        v->amp = amp;
        if (amp < 0.00005f || (v->kill && amp < 0.003f)) v->act = 0;
    }
}
