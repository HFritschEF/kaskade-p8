/* Hall (nur Kaskade Raw, zwei Kerne): Platte nach Dattorro (J. Dattorro, "Effect Design Part 1", JAES 1997),
 * bei halber Abtastrate (22,05 kHz) – Hall braucht keine Höhen über 10 kHz, und die Hälfte der Rechenzeit und
 * des Speichers bleibt frei. Läuft auf dem zweiten Kern, während Kern 1 seine Stimmen rechnet: er verarbeitet
 * den Block davor (2,9 ms mehr Vorverzögerung, unhörbar). Ohne zweiten Kern rechnet Kern 1 ihn selbst.
 *
 * Ablauf je Block: rv_in (Mono-Summe des vorigen Blocks, 64 Werte) -> Diffusoren -> zwei gekreuzte Tanks mit
 * je einem modulierten Allpass, Dämpfung und zwei Verzögerungen -> je sieben Abgriffe links/rechts -> rv_l/rv_r
 * (64 Werte), beim Addieren auf 128 Werte linear hochgerechnet. */

/* Verzögerungslängen: Dattorros Werte (29,761 kHz) auf 22,05 kHz umgerechnet */
enum {
    RV_PRE = 1200,                                    /* Vorverzögerung bis ~54 ms */
    RV_I1 = 105, RV_I2 = 79, RV_I3 = 281, RV_I4 = 205, /* Eingangsdiffusoren */
    RV_A1 = 498 + 16, RV_D1 = 3300, RV_A2 = 1334, RV_D2 = 2757,   /* linker Tank (+16: Platz für Modulation) */
    RV_A3 = 673 + 16, RV_D3 = 3125, RV_A4 = 1968, RV_D4 = 2344,   /* rechter Tank */
    RV_TOTAL = RV_PRE + RV_I1 + RV_I2 + RV_I3 + RV_I4 + RV_A1 + RV_D1 + RV_A2 + RV_D2 + RV_A3 + RV_D3 + RV_A4 + RV_D4,
    RV_HALF = FM1_BLOCK_FRAMES / 2
};
static float rv_mem[RV_TOTAL];   /* ~74 KB */
struct rv_line { float *b; unsigned n, w; };
static struct rv_line rv_pre, rv_i[4], rv_a1, rv_d1, rv_a2, rv_d2, rv_a3, rv_d3, rv_a4, rv_d4;
static float rv_in[RV_HALF], rv_l[RV_HALF], rv_r[RV_HALF], rv_pl, rv_pr;   /* rv_pl/pr: letzter Wert des Blocks davor */
static float rv_bw, rv_dp1, rv_dp2, rv_hp, rv_lfo, rv_acc;
static unsigned rv_ready, rv_tail;
static volatile float rv_decay, rv_damp, rv_predel;

static KC void rv_setup(void)
{
    float *m = rv_mem;
    struct rv_line *all[] = {&rv_pre, &rv_i[0], &rv_i[1], &rv_i[2], &rv_i[3], &rv_a1, &rv_d1, &rv_a2, &rv_d2, &rv_a3, &rv_d3, &rv_a4, &rv_d4};
    static const unsigned len[] = {RV_PRE, RV_I1, RV_I2, RV_I3, RV_I4, RV_A1, RV_D1, RV_A2, RV_D2, RV_A3, RV_D3, RV_A4, RV_D4};
    for (unsigned i = 0; i < sizeof len / sizeof len[0]; ++i) { all[i]->b = m; all[i]->n = len[i]; all[i]->w = 0; m += len[i]; }
    for (unsigned i = 0; i < RV_TOTAL; ++i) rv_mem[i] = 0.0f;
    rv_ready = 1;
}
/* Wert von vor d Takten (d < n) */
KAI float rv_tap(const struct rv_line *l, unsigned d) { unsigned i = l->w + l->n - d; if (i >= l->n) i -= l->n; return l->b[i]; }
KAI void rv_push(struct rv_line *l, float x) { l->b[l->w] = x; if (++l->w >= l->n) l->w = 0; }
/* Allpass (Schroeder) mit Länge n der Leitung */
KAI float rv_ap(struct rv_line *l, float x, float g)
{
    float d = l->b[l->w], v = x - g * d;   /* l->b[l->w]: der älteste Wert = Verzögerung n */
    rv_push(l, v);
    return d + g * v;
}
/* Allpass mit modulierter Länge (Rest d, gebrochen) */
KAI float rv_apm(struct rv_line *l, float x, float g, float del)
{
    unsigned i0 = (unsigned)del; float f = del - (float)i0;
    float a = rv_tap(l, i0), b = rv_tap(l, i0 + 1), d = a + (b - a) * f, v = x - g * d;
    rv_push(l, v);
    return d + g * v;
}

/* Einen Block rechnen: rv_in -> rv_l/rv_r */
KA void kaskade_reverb_block(void)
{
    const float decay = rv_decay, damp = rv_damp, bw = 0.62f;
    float pre = rv_predel; if (pre > (float)(RV_PRE - 2)) pre = (float)(RV_PRE - 2);
    const unsigned pd = (unsigned)pre < 1U ? 1U : (unsigned)pre;
    for (unsigned j = 0; j < RV_HALF; ++j) {
        float x = rv_in[j];
        rv_hp += (x - rv_hp) * 0.04f; x -= rv_hp;            /* Tiefen unter ~150 Hz nicht in den Hall: kein Matsch */
        rv_push(&rv_pre, x);
        x = rv_tap(&rv_pre, pd);
        rv_bw += (x - rv_bw) * bw; x = rv_bw;                 /* Eingangsbandbreite */
        x = rv_ap(&rv_i[0], x, 0.75f); x = rv_ap(&rv_i[1], x, 0.75f);
        x = rv_ap(&rv_i[2], x, 0.625f); x = rv_ap(&rv_i[3], x, 0.625f);
        /* langsames Wogen der Tank-Allpässe (~0,8 Hz, ±8 Takte): kein metallisches Klingeln */
        rv_lfo += 0.8f / 22050.0f; if (rv_lfo >= 1.0f) rv_lfo -= 1.0f;
        float s = rv_lfo < 0.5f ? 4.0f * rv_lfo - 1.0f : 3.0f - 4.0f * rv_lfo; s = s * (1.5f - 0.5f * s * s);
        /* gekreuzte Tanks: jeder bekommt das Ende des anderen */
        float l = x + rv_tap(&rv_d4, RV_D4) * decay, r = x + rv_tap(&rv_d2, RV_D2) * decay;
        l = rv_apm(&rv_a1, l, -0.70f, (float)(RV_A1 - 18) + 8.0f + 8.0f * s);
        rv_push(&rv_d1, l);
        float t = rv_tap(&rv_d1, RV_D1); rv_dp1 += (t - rv_dp1) * (1.0f - damp); t = rv_dp1 * decay;
        t = rv_ap(&rv_a2, t, 0.5f); rv_push(&rv_d2, t);
        r = rv_apm(&rv_a3, r, -0.70f, (float)(RV_A3 - 18) + 8.0f - 8.0f * s);
        rv_push(&rv_d3, r);
        t = rv_tap(&rv_d3, RV_D3); rv_dp2 += (t - rv_dp2) * (1.0f - damp); t = rv_dp2 * decay;
        t = rv_ap(&rv_a4, t, 0.5f); rv_push(&rv_d4, t);
        /* Abgriffe nach Dattorro (Tabelle 2), auf 22,05 kHz umgerechnet */
        float ol = rv_tap(&rv_d3, 198) + rv_tap(&rv_d3, 2215) - rv_tap(&rv_a4, 1394) + rv_tap(&rv_d4, 1478)
                 - rv_tap(&rv_d1, 1474) - rv_tap(&rv_a2, 138) - rv_tap(&rv_d2, 795);
        float or_ = rv_tap(&rv_d1, 263) + rv_tap(&rv_d1, 2368) - rv_tap(&rv_a2, 922) + rv_tap(&rv_d2, 1990)
                  - rv_tap(&rv_d3, 1580) - rv_tap(&rv_a4, 207) - rv_tap(&rv_d4, 119);
        rv_l[j] = ol * 0.6f; rv_r[j] = or_ * 0.6f;
    }
}
