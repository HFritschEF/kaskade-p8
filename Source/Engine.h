// Kaskade P8 v4 – Klangerzeugung (identischer Algorithmus wie web/engine.js)
// Moog-Kern: Transistor-Ladder (ZDF, nichtlinear), Multidrive, Mixer-Feedback, 2 Mod-Busse, Sub-Oszillator.
// Prophet-Erweiterungen: Poly Mod (Filterhüllkurve/Osc 2 → Freq A, Shape A, LPF, HPF), resonanter 2-Pol-Hochpass,
// Osc 2 Low-Freq/Key-Track, Stereo-Spread, Analog-Distortion, Dual-Effekte, Arpeggiator.
// v4: Multi-Modus – bis zu 6 Stimmen mit eigenem Programm (Layer), Noten reihum verteilt.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include <array>
#include <algorithm>

namespace kaskade {

enum P : int {
    l1wave, l1rate, l1pitch, l1filt, l1pwm,
    l2wave, l2rate, l2pitch, l2filt, l2pwm,
    gon, glide,
    o1oct, o1wave, o2oct, o2freq, o2wave, sync,
    m1, msub, m2, mnoise, mfb,
    cut, res, drive, slope, kbd, feg,
    fa, fd, fs, fr, aa, ad, as, ar,
    mode, os, bendr, udet, analog, vel, vol,
    pmfe, pmo2, pmfreq, pmshape, pmlpf, pmhpf,
    hcut, hres, henv, hkbd, o2lo, o2kt,
    dist, spread,
    fxa, fxam, fxar, fxad, fxb, fxbm, fxbt, fxbf,
    arp, arpl, arpm, arpo, arpr, tempo, plev, mvoices,
    NUM_PARAMS
};

struct Rng {
    uint64_t s0 = 0x9E3779B97F4A7C15ull, s1 = 0xD1B54A32D192ED03ull;
    explicit Rng(uint64_t seed = 1) { s0 ^= seed * 0x2545F4914F6CDD1Dull; s1 ^= (seed + 7) * 0x9E3779B97F4A7C15ull; for (int i = 0; i < 8; ++i) next(); }
    inline uint64_t next() { uint64_t a = s0, b = s1; s0 = b; a ^= a << 23; a ^= a >> 17; a ^= b ^ (b >> 26); s1 = a; return a + b; }
    inline double operator()() { return (next() >> 11) * (1.0 / 9007199254740992.0); }
};

// Kleine Liste ohne Speicheranforderung im Audio-Thread
struct NoteList {
    int n[128]; int size = 0;
    bool contains(int x) const { for (int i = 0; i < size; ++i) if (n[i] == x) return true; return false; }
    void push(int x) { if (size < 128 && !contains(x)) n[size++] = x; }
    void remove(int x) { int j = 0; for (int i = 0; i < size; ++i) if (n[i] != x) n[j++] = n[i]; size = j; }
    void clear() { size = 0; }
};

class Engine {
public:
    static constexpr int NV = 8;

    static constexpr int NL = 6;   // Multi-Stimmen

    explicit Engine(double sampleRate = 48000.0) { setSampleRate(sampleRate); }

    // Gilt für das ganze Instrument (sonst pro Stimmen-Layer)
    static bool isGlobal(int k) {
        switch (k) {
            case mode: case os: case bendr: case udet: case vol: case dist: case spread:
            case fxa: case fxam: case fxar: case fxad: case fxb: case fxbm: case fxbt: case fxbf:
            case arp: case arpl: case arpm: case arpo: case arpr: case tempo: case mvoices: return true;
            default: return false;
        }
    }

    void setSampleRate(double sr_) {
        sr = sr_;
        sa = 1 - std::exp(-1 / (0.012 * sr));
        dp = 1 / (0.35 * sr); dk = 1 / (0.5 * sr);
        int o = osN; osN = 0; setOS(o ? o : 4);
        initFx();
        for (int l = 0; l < NL; ++l) recalc(Ls[(size_t) l]);
    }

    // l = -1: alle Layer, sonst nur dieser (bei globalen Parametern ohne Bedeutung)
    void set(int k, double v, int l = -1) {
        if (isGlobal(k)) {
            const double pm = p[mode], pa = p[arp];
            p[k] = v;
            if (k == os) { setOS((int) v); return; }
            if (k == mode && inited && pm != v) panic();
            if (k == arp && inited && pa != v) { arpStop(); releaseAll(); }
            if (k == arpl && v < .5 && held.size == 0 && p[arp] > .5) arpStop();
            return;
        }
        for (int i = (l < 0 ? 0 : l); i < (l < 0 ? NL : l + 1); ++i) {
            auto& L = Ls[(size_t) i];
            L.p[k] = v;
            if (k == cut) L.lcut = std::log2(std::max(v, 1.0));
            if (k == hcut) L.lhcut = std::log2(std::max(v, 1.0));
            recalc(L);
        }
    }
    void setAll(const double* vals) {
        for (int k = 0; k < NUM_PARAMS; ++k) set(k, vals[k], -1);
        snap();
    }
    void setLayer(int l, const double* vals) {
        if (l < 0 || l >= NL) return;
        for (int k = 0; k < NUM_PARAMS; ++k) if (!isGlobal(k)) set(k, vals[k], l);
        if (!inited) snap();
    }
    double get(int k, int l = 0) const { return isGlobal(k) ? p[k] : Ls[(size_t) std::clamp(l, 0, NL - 1)].p[k]; }
    int activeMask() const { int m = 0; for (int i = 0; i < NL; ++i) if (V[(size_t) i].act && V[(size_t) i].ae > .002) m |= 1 << i; return m; }
    void setHostTempo(double bpm) { hostTempo = bpm; }

    void noteOn(int n, double velocity) {
        if (p[arp] > .5) {
            if (p[arpl] > .5 && latchHeld && held.size == 0) arpNotes.clear();
            latchHeld = false;
            held.push(n); arpNotes.push(n);
            arpVel = velocity;
            if (arpIdx < 0) { arpCnt = 0; arpIdx = 0; arpDir = 1; arpPos = -1; }
            return;
        }
        von(n, velocity);
    }
    void noteOff(int n) {
        if (p[arp] > .5) {
            held.remove(n);
            if (p[arpl] > .5) { if (held.size == 0) latchHeld = true; return; }
            arpNotes.remove(n); if (arpNotes.size == 0) arpStop();
            return;
        }
        voff(n);
    }
    void setBend(double b) { bend = b; }
    void setMod(double m) { mw = m; }
    void setSustain(bool on) { sus = on; if (!on) for (auto& v : V) if (v.held) rel(v); }
    void panic() { for (auto& v : V) { v.act = false; v.gate = false; v.held = false; v.ae = 0; v.ast = 0; v.fst = 0; } stack.clear(); held.clear(); arpStop(); }
    int activeVoices() const { int c = 0; for (auto& v : V) c += v.act; return c; }

    void render(float* OL, float* OR, int n) {
        const int osn = osN; const double fO = this->fO; const int Lh = (int) h.size();
        const int md = (int) p[mode];
        const double vg = md == 2 ? .14 : md == 1 ? .55 : .28;
        const int nL = md == 3 ? std::clamp((int) p[mvoices], 1, NL) : 1;
        const double fmax = std::tan(M_PI * cmax / fO), hmax = std::tan(M_PI * std::min(.42 * fO, 30000.0) / fO);
        for (int i = 0; i < n; ++i) {
            arpTick();
            for (int q = 0; q < NSG; ++q) gs[q] += (gTarget(q) - gs[q]) * sa;
            for (int l = 0; l < nL; ++l) {
                auto& L = Ls[(size_t) l]; const double* lp = L.p;
                for (int q = 0; q < NSL; ++q) L.s[q] += (lTarget(L, q) - L.s[q]) * sa;
                const double l1 = lfo(L.L1, lp[l1rate], (int) lp[l1wave]), l2 = lfo(L.L2, lp[l2rate], (int) lp[l2wave]);
                L.lP = l1 * lp[l1pitch] * lp[l1pitch] * 12 + l2 * lp[l2pitch] * lp[l2pitch] * 12 * mw;
                L.lF = l1 * lp[l1filt] * 4 + l2 * lp[l2filt] * 4 * mw;
                L.lW = (l1 * lp[l1pwm] + l2 * lp[l2pwm] * mw) * 1.5;
            }
            const double sp = gs[G_spread];
            std::fill(tl.begin(), tl.begin() + osn, 0.0); std::fill(tr.begin(), tr.begin() + osn, 0.0);
            for (auto& v : V) {
                if (!v.act) continue;
                const double te = v.te;
                const Layer& Lr = Ls[(size_t) v.layer]; const double* p = Lr.p; const double* s = Lr.s;
                const double cfa = Lr.cfa, cfd = Lr.cfd, cfr = Lr.cfr, caa = Lr.caa, cad = Lr.cad, car = Lr.car, gc = Lr.gc;
                const double lP = Lr.lP, lF = Lr.lF, lW = Lr.lW, an = p[analog];
                const bool syncOn = p[sync] > .5; const int slp = (int) p[slope];
                const bool dFreq = p[pmfreq] > .5, dShape = p[pmshape] > .5, dL = p[pmlpf] > .5, dH = p[pmhpf] > .5, o2kt_ = p[o2kt] > .5, o2lo_ = p[o2lo] > .5;
                const Wt w2 = weights(s[S_o2wave] + lW);
                const double drv = s[S_drive] * .5, post = 1.15 / std::pow(drv, .3), mk = 1 + 1.1 * s[S_res] * s[S_res];
                const double pmF = s[S_pmfe], pmO = s[S_pmo2] * std::abs(s[S_pmo2]);
                const bool audioPM = std::abs(pmO) > 1e-4; const double hk = 2 - 1.94 * s[S_hres];
                if (v.fst == 1) { v.fe += (1.3 - v.fe) * cfa * te; if (v.fe >= 1) { v.fe = 1; v.fst = 2; } }
                else if (v.fst == 2) v.fe += (p[fs] - v.fe) * cfd * te;
                else if (v.fst == 3) v.fe -= v.fe * cfr * te;
                if (v.ast == 1) { v.ae += (1.3 - v.ae) * caa * te; if (v.ae >= 1) { v.ae = 1; v.ast = 2; } }
                else if (v.ast == 2) v.ae += (p[as] - v.ae) * cad * te;
                else if (v.ast == 3) { v.ae -= v.ae * car * te; if (v.ae < 2e-5) { v.ae = 0; v.ast = 0; v.fst = 0; v.act = false; continue; } }
                v.pitch += (v.tgt - v.pitch) * gc;
                if (rnd() < dp) { v.ta = rnd() * 2 - 1; v.tb = rnd() * 2 - 1; v.tc = rnd() * 2 - 1; }
                v.da += (v.ta - v.da) * dk; v.db += (v.tb - v.db) * dk; v.dc += (v.tc - v.dc) * dk;
                v.ja += (rnd() - .5) * .02 - v.ja * .01; v.jb += (rnd() - .5) * .02 - v.jb * .01;
                const double vf = 1 - p[vel] + p[vel] * v.vel, pe = pmF * v.fe * vf;
                const double nb = v.pitch + v.uo + bend * this->p[bendr] + lP - 69;
                const bool fA = dFreq && !syncOn, fB = dFreq && syncOn; // bei Hard-Sync wirkt Freq auf den synchronisierten Oszillator
                double dt1 = 440 * std::exp2((nb + (v.c1 + v.da * .12 + v.ja * .05) * an) / 12 + p[o1oct] + (fA ? pe * 5 : 0)) / fO;
                const double n2 = (o2kt_ ? v.pitch : 60.0) + v.uo + bend * this->p[bendr] + lP - 69 - (o2lo_ ? 96 : 0);
                double dt2 = 440 * std::exp2((n2 + s[S_o2freq] + (v.c2 + v.db * .12 + v.jb * .05) * an) / 12 + p[o2oct] + (fB ? pe * 5 : 0)) / fO;
                if (dt1 > .45) dt1 = .45; if (dt2 > .45) dt2 = .45;
                const double sh1 = s[S_o1wave] + lW + (dShape ? pe * 1.5 : 0);
                Wt w1 = weights(sh1);
                const double rc = s[S_res] > .75 ? (s[S_res] - .75) * .2 : 0;
                double co = std::exp2(s[S_lcut] + rc + s[S_kbd] * (v.note - 60) / 12 + s[S_feg] * v.fe * vf + lF + (v.dc * .12 + v.tcf) * an + (dL ? pe * 5 : 0));
                co = std::clamp(co, 8.0, cmax);
                double hc = std::exp2(s[S_lhcut] + p[hkbd] * (v.note - 60) / 12 + s[S_henv] * v.fe * vf + (dH ? pe * 5 : 0));
                hc = std::clamp(hc, 8.0, .42 * fO);
                const double f0b = std::tan(M_PI * co / fO), hg0 = std::tan(M_PI * std::min(hc, 30000.0) / fO);
                const double r = 5.2 * s[S_res] * v.tr, amp = v.ae * vf * vg * mk * std::pow(10.0, s[S_plev] / 20), bias = v.bias * an;
                if (v.spc != sp) { v.spc = sp; v.pl = std::cos((v.pos * sp + 1) * M_PI / 4) * 1.41421; v.pr = std::sin((v.pos * sp + 1) * M_PI / 4) * 1.41421; }
                const double pl = v.pl, pr = v.pr;
                const bool hpOn = hc > 20.5 || (dH && audioPM);
                double f = f0b, hg = hg0, dt1j = dt1;
                for (int j = 0; j < osn; ++j) {
                    if (audioPM) {
                        const double m = v.o2d * pmO;
                        if (fA) { dt1j = dt1 * e2(m * 5); if (dt1j > .45) dt1j = .45; }
                        if (dShape) w1 = weights(sh1 + m * 1.5);
                        if (dL) { f = f0b * e2(m * 5); if (f > fmax) f = fmax; }
                        if (dH) { hg = hg0 * e2(m * 5); if (hg > hmax) hg = hmax; }
                    }
                    double t = v.p1 + dt1j, d = 0; bool w = false;
                    if (t >= 1) { t -= 1; w = true; d = t / dt1j; }
                    v.p1 = t;
                    const double o1 = v.o1d; v.o1d = osc(t, dt1j, w1, false);
                    double sbc = v.sq;
                    if (w) { double nq = -v.sq, hj = nq - v.sq; v.sq = nq; sbc = nq + .5 * hj * (2 * d - d * d - 1); v.sd += .5 * hj * d * d; }
                    const double sb = v.sd; v.sd = sbc;
                    double t2, o2c;
                    if (w && syncOn) {
                        double pe2 = frac(v.p2 + dt2 * (1 - d));
                        double hj = naive(0, w2) - naive(pe2, w2);
                        t2 = d * dt2; o2c = osc(t2, dt2, w2, true) + .5 * hj * (2 * d - d * d - 1); v.o2d += .5 * hj * d * d;
                    } else { t2 = v.p2 + dt2; if (t2 >= 1) t2 -= 1; o2c = osc(t2, dt2, w2, false); }
                    v.p2 = t2; const double o2 = v.o2d; v.o2d = o2c;
                    v.e1 += (o1 - v.e1) * ea; v.e2 += (o2 - v.e2) * ea; v.e3 += (sb - v.e3) * ea;
                    const double wn = rnd() * 2 - 1; v.nl += (wn - v.nl) * .35;
                    double x = (s[S_m1] * v.e1 + s[S_msub] * v.e3 + s[S_m2] * v.e2 + s[S_mnoise] * v.nl * 1.6 + s[S_mfb] * v.fb * 1.8) * drv + bias + wn * 3e-4;
                    if (hpOn) { // 2-Pol-Hochpass, TPT-SVF mit weicher Begrenzung
                        const double a = 1 / (1 + hg * (hg + hk)), b = hg * a, c = hg * b, v3 = x - v.h2;
                        const double y1 = a * v.h1 + b * v3, y2 = v.h2 + b * v.h1 + c * v3;
                        v.h1 = T((2 * y1 - v.h1) * .5) * 2; v.h2 = 2 * y2 - v.h2; x = x - hk * y1 - y2;
                    }
                    const double s0 = v.s0, s1 = v.s1, s2 = v.s2, s3 = v.s3;
                    const double t0 = G(x - r * s3), t1 = G(s0), t2g = G(s1), t3 = G(s2), t4 = G(s3);
                    const double g0 = 1 / (1 + f * t1), g1 = 1 / (1 + f * t2g), g2 = 1 / (1 + f * t3), g3 = 1 / (1 + f * t4);
                    const double f3 = f * t3 * g3, ff2 = f * t2g * g2 * f3, f1 = f * t1 * g1 * ff2, f0 = f * t0 * g0 * f1;
                    const double y3 = (g3 * s3 + f3 * g2 * s2 + ff2 * g1 * s1 + f1 * g0 * s0 + f0 * x) / (1 + r * f0);
                    const double xx = t0 * (x - r * y3), y0 = t1 * g0 * (s0 + f * xx), y1 = t2g * g1 * (s1 + f * y0), y2 = t3 * g2 * (s2 + f * y1), f2 = 2 * f;
                    v.s0 = s0 + f2 * (xx - y0); v.s1 = s1 + f2 * (y0 - y1); v.s2 = s2 + f2 * (y1 - y2); v.s3 = s3 + f2 * (t4 * y2 - y3);
                    const double y = (slp == 4 ? y3 : slp == 3 ? y2 : slp == 2 ? y1 : y0) * post;
                    v.fb = y; const double ya = y * amp; tl[j] += ya * pl; tr[j] += ya * pr;
                }
            }
            if (gs[G_dist] > .002) { // Stereo-Analogverzerrung im überabgetasteten Bereich
                const double dd = 1 + gs[G_dist] * gs[G_dist] * 24, b = .18 * gs[G_dist], tb = T(b), mx = std::min(1.0, gs[G_dist] * 8), g = 1.1 / std::pow(dd, .42);
                for (int j = 0; j < osn; ++j) { const double a = tl[j], c = tr[j]; tl[j] = a + ((T(a * dd + b) - tb) * g - a) * mx; tr[j] = c + ((T(c * dd + b) - tb) * g - c) * mx; }
            }
            double yl = 0, yr = 0;
            if (osn == 1) { yl = tl[0]; yr = tr[0]; }
            else {
                int b = bp;
                for (int j = 0; j < osn; ++j) { if (--b < 0) b = Lh - 1; bl[b] = bl[b + Lh] = tl[j]; br[b] = br[b + Lh] = tr[j]; }
                bp = b;
                const double* hp = h.data(); const double* xl = bl.data() + b; const double* xr = br.data() + b;
                for (int q = 0; q < Lh; ++q) { yl += hp[q] * xl[q]; yr += hp[q] * xr[q]; }
            }
            fxA(yl, yr); fxB(yl, yr);
            const double hiss = Ls[0].p[analog] * 4e-5; yl += (rnd() - .5) * hiss; yr += (rnd() - .5) * hiss;
            const double gain = gs[G_vol] * gs[G_vol] * 1.8;
            double out[2] = { yl, yr };
            for (int c = 0; c < 2; ++c) {
                double yd = out[c] - dx[c] + .9995 * dy[c]; if (std::abs(yd) < 1e-20) yd = 0; dx[c] = out[c]; dy[c] = yd;
                double o = yd * gain; const double ao = std::abs(o);
                if (ao > .85) o = (o < 0 ? -1 : 1) * (.85 + .15 * T((ao - .85) / .15));
                out[c] = o;
            }
            OL[i] = (float) out[0]; if (OR) OR[i] = (float) out[1];
        }
    }

private:
    struct Voice {
        int i = 0, layer = 0, note = 60; double vel = 1; bool gate = false, act = false, held = false; double age = 0;
        double pitch = 60, tgt = 60, uo = 0, p1 = 0, p2 = 0, sq = 1, sd = 0, o1d = 0, o2d = 0;
        double fe = 0, ae = 0; int fst = 0, ast = 0;
        double s0 = 0, s1 = 0, s2 = 0, s3 = 0, h1 = 0, h2 = 0, fb = 0, da = 0, db = 0, dc = 0, ta = 0, tb = 0, tc = 0, ja = 0, jb = 0, nl = 0, e1 = 0, e2 = 0, e3 = 0;
        double c1 = 0, c2 = 0, tcf = 0, te = 1, tr = 1, bias = .02, pos = 0, spc = -1, pl = 1, pr = 1;
    };
    struct Lfo { double ph = 0, sh = 0, o = 0; };
    struct Wt { double t, s, q, pw; };
    enum { S_lcut, S_res, S_drive, S_m1, S_msub, S_m2, S_mnoise, S_mfb, S_o1wave, S_o2wave, S_o2freq, S_feg, S_kbd,
           S_lhcut, S_hres, S_henv, S_pmfe, S_pmo2, S_plev, NSL };
    enum { G_vol, G_dist, G_spread, G_fxam, G_fxad, G_fxbm, G_fxbf, G_fxbt, G_fxar, NSG };
    struct Layer {
        double p[NUM_PARAMS] = {}; double lcut = 10, lhcut = 4.3; double s[NSL] = {};
        double cfa = 0, cfd = 0, cfr = 0, caa = 0, cad = 0, car = 0, gc = 1;
        Lfo L1, L2 { .25, 0, 0 }; double lP = 0, lF = 0, lW = 0;
    };
    static double lTarget(const Layer& L, int i) {
        const double* p = L.p;
        switch (i) {
            case S_lcut: return L.lcut; case S_res: return p[res]; case S_drive: return p[drive]; case S_m1: return p[m1];
            case S_msub: return p[msub]; case S_m2: return p[m2]; case S_mnoise: return p[mnoise]; case S_mfb: return p[mfb];
            case S_o1wave: return p[o1wave]; case S_o2wave: return p[o2wave]; case S_o2freq: return p[o2freq];
            case S_feg: return p[feg]; case S_kbd: return p[kbd];
            case S_lhcut: return L.lhcut; case S_hres: return p[hres]; case S_henv: return p[henv]; case S_pmfe: return p[pmfe];
            case S_pmo2: return p[pmo2]; default: return p[plev];
        }
    }
    double gTarget(int i) const {
        switch (i) {
            case G_vol: return p[vol]; case G_dist: return p[dist]; case G_spread: return p[spread];
            case G_fxam: return p[fxam]; case G_fxad: return p[fxad]; case G_fxbm: return p[fxbm]; case G_fxbf: return p[fxbf];
            case G_fxbt: return p[fxbt]; default: return p[fxar];
        }
    }
    void snap() {
        for (int q = 0; q < NSG; ++q) gs[q] = gTarget(q);
        for (auto& L : Ls) for (int q = 0; q < NSL; ++q) L.s[q] = lTarget(L, q);
        inited = true;
    }
    static inline double T(double x) { return x < -3 ? -1 : x > 3 ? 1 : x * (27 + x * x) / (27 + 9 * x * x); }
    static inline double G(double x) { const double a = x * x; return a < 9 ? (27 + a) / (27 + 9 * a) : 1 / std::sqrt(a); }
    static inline double frac(double x) { return x - std::floor(x); }
    static inline double e2(double x) {
        x = std::clamp(x, -60.0, 60.0); const double i = std::floor(x), f = x - i;
        return (1 + f * (.6951 + f * (.2262 + f * .0787))) * std::ldexp(1.0, (int) i);
    }
    static inline double blep(double t, double dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1; }
        if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
        return 0;
    }
    static inline double blamp(double t, double dt) {
        if (t < dt) { t = t / dt - 1; return -t * t * t / 3; }
        if (t > 1 - dt) { t = (t - 1) / dt + 1; return t * t * t / 3; }
        return 0;
    }
    static inline double osc(double t, double dt, const Wt& w, bool ns) {
        double y = 0;
        if (w.t > 0) y += w.t * (2 * std::abs(2 * t - 1) - 1 + 4 * dt * (blamp(frac(t + .5), dt) - (ns ? 0 : blamp(t, dt))));
        if (w.s > 0) y += w.s * (2 * t - 1 - (ns ? 0 : blep(t, dt)));
        if (w.q > 0) y += w.q * ((t < w.pw ? 1 : -1) + (ns ? 0 : blep(t, dt)) - blep(frac(t + 1 - w.pw), dt) + 1 - 2 * w.pw);
        return y;
    }
    static inline double naive(double t, const Wt& w) {
        return w.t * (2 * std::abs(2 * t - 1) - 1) + w.s * (2 * t - 1) + w.q * ((t < w.pw ? 1 : -1) + 1 - 2 * w.pw);
    }
    static inline Wt weights(double w) {
        w = std::clamp(w, 0.0, 3.0);
        if (w < 1) return { 1 - w, w, 0, .5 };
        if (w < 2) return { 0, 2 - w, w - 1, .5 };
        return { 0, 0, 1, .5 - .42 * (w - 2) };
    }
    double lfo(Lfo& L, double rate, int w) {
        L.ph += rate / sr; if (L.ph >= 1) { L.ph -= 1; L.sh = rnd() * 2 - 1; }
        const double t = L.ph;
        const double r = w == 0 ? 1 - 4 * std::abs(t - .5) : w == 1 ? (t < .5 ? 1 : -1) : w == 2 ? 1 - 2 * t : w == 3 ? 2 * t - 1 : L.sh;
        L.o += (r - L.o) * .08; return L.o;
    }
    void recalc(Layer& L) {
        auto c = [&](double t, double f) { return 1 - std::exp(-f / (std::max(t, 1e-4) * sr)); };
        const double* p = L.p;
        L.cfa = c(p[fa], 1.4663); L.cfd = c(p[fd], 3.5); L.cfr = c(p[fr], 3.5);
        L.caa = c(p[aa], 1.4663); L.cad = c(p[ad], 3.5); L.car = c(p[ar], 3.5);
        L.gc = p[gon] > .5 ? c(p[glide], 3) : 1;
    }
    void setOS(int n) {
        if (n < 1 || n == osN) return;
        osN = n; const double fo = sr; fO = fo * n;
        cmax = std::min(0.42 * fO, 40000.0);
        ea = 1 - std::exp(-2 * M_PI * std::min(38000.0, 0.4 * fO) / fO);
        tl.assign(n, 0.0); tr.assign(n, 0.0);
        if (n == 1) h.assign(1, 1.0);
        else {
            const double fp = std::min(20000.0, 0.42 * fo), fs_ = fo - fp, df = (fs_ - fp) / fO;
            const int L = ((int) std::ceil(82 / (2.285 * 2 * M_PI * df))) | 1; const double M = (L - 1) / 2.0, fc = 0.5 * fo / fO, beta = 8.6;
            auto I0 = [](double x) { double s = 1, t = 1; for (int k = 1; k < 50; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
            const double ib = I0(beta); h.assign(L, 0.0); double sum = 0;
            for (int i = 0; i < L; ++i) { double m = i - M, x = 2 * M_PI * fc * m, r = m / M; h[i] = 2 * fc * (m == 0 ? 1 : std::sin(x) / x) * I0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / ib; sum += h[i]; }
            for (auto& v : h) v /= sum;
        }
        bl.assign(h.size() * 2, 0.0); br.assign(h.size() * 2, 0.0); bp = 0;
    }

    // ---------------- Effekte ----------------
    static int pow2(double n) { int p = 1; while (p < n) p <<= 1; return p; }
    struct AP { std::vector<double> b; int n = 0, w = 0; };
    void initFx() {
        cz = pow2(sr * .05); cL.assign(cz, 0); cR.assign(cz, 0); cw = 0; cph = 0; cfbL = cfbR = clpL = clpR = 0;
        std::fill(std::begin(ap), std::end(ap), 0.0); phfL = phfR = 0;
        dz = pow2(sr * 1.7); dL.assign(dz, 0); dR.assign(dz, 0); dw = 0; dt = sr * .35; dlpL = dlpR = dhpL = dhpR = 0; dph = 0;
        rz = pow2(sr * .18); for (auto& r : rv) r.assign(rz, 0); rw = 0; std::fill(std::begin(rlp), std::end(rlp), 0.0);
        pz = pow2(sr * .13); pd.assign(pz, 0); pw = 0;
        const int ns[4] = { 142, 107, 379, 277 };
        for (int k = 0; k < 4; ++k) { adf[k].n = (int) std::lround(sr * ns[k] / 48000); adf[k].b.assign(pow2(sr * ns[k] / 48000 * 1.2 + 4), 0); adf[k].w = 0; }
        rph = 0;
    }
    static double rd(const std::vector<double>& b, int mask, int w, double d) {
        const int i = (int) std::floor(d); const double f = d - i;
        const double x0 = b[(w - i + 1) & mask], x1 = b[(w - i) & mask], x2 = b[(w - i - 1) & mask], x3 = b[(w - i - 2) & mask];
        const double c1 = .5 * (x2 - x0), c2 = x0 - 2.5 * x1 + 2 * x2 - .5 * x3, c3 = .5 * (x3 - x0) + 1.5 * (x1 - x2);
        return ((c3 * f + c2) * f + c1) * f + x1;
    }
    static double tri(double x) { return 1 - 4 * std::abs((x - std::floor(x)) - .5); }
    void fxA(double& L, double& R) {
        const int t = (int) p[fxa]; if (!t) return;
        const double m = gs[G_fxam], rate = gs[G_fxar], dep = gs[G_fxad]; const int cm = cz - 1;
        cph += rate / sr; if (cph >= 1) cph -= 1;
        if (t == 1) { // Chorus (BBD-artig)
            const double a = tri(cph), b = tri(cph + .5), base = .0072 * sr, d = .0048 * sr * dep;
            cL[cw] = L; cR[cw] = R;
            double wl = rd(cL, cm, cw, base + d * a), wr = rd(cR, cm, cw, base + d * b);
            clpL += (wl - clpL) * .35; clpR += (wr - clpR) * .35; wl = clpL; wr = clpR; cw = (cw + 1) & cm;
            L = L * (1 - m * .5) + wl * m; R = R * (1 - m * .5) + wr * m; return;
        }
        if (t == 3) { // Flanger
            const double a = tri(cph), b = tri(cph + .25), base = .0006 * sr, d = .0055 * sr;
            cL[cw] = L + cfbL * .72 * dep; cR[cw] = R + cfbR * .72 * dep;
            const double wl = rd(cL, cm, cw, base + d * (.5 + .5 * a)), wr = rd(cR, cm, cw, base + d * (.5 + .5 * b));
            cfbL = wl; cfbR = wr; cw = (cw + 1) & cm;
            L = L * (1 - m * .5) + wl * m * .7; R = R * (1 - m * .5) + wr * m * .7; return;
        }
        auto sweep = [&](double ph) { const double f = 180 * std::exp2((tri(ph) * .5 + .5) * (2.2 + 3.2 * dep)); const double g = std::tan(M_PI * std::min(f, sr * .45) / sr); return (g - 1) / (g + 1); };
        const double ca = sweep(cph), cb = sweep(cph + .25);
        double xl = L + phfL * .6 * dep, xr = R + phfR * .6 * dep;
        for (int k = 0; k < 6; ++k) { const double yl = ca * xl + ap[k]; ap[k] = xl - ca * yl; xl = yl; const double yr = cb * xr + ap[k + 6]; ap[k + 6] = xr - cb * yr; xr = yr; }
        phfL = xl; phfR = xr;
        L = L * (1 - m * .5) + xl * m * .8; R = R * (1 - m * .5) + xr * m * .8;
    }
    void fxB(double& L, double& R) {
        const int t = (int) p[fxb]; if (!t) return;
        const double m = gs[G_fxbm], fb = gs[G_fxbf];
        if (t == 1) { // Ping-Pong-Delay
            const int dm = dz - 1; const double want = std::clamp(gs[G_fxbt], .02, 1.5) * sr; dt += (want - dt) * .0004;
            dph += .35 / sr; if (dph >= 1) dph -= 1; const double wob = std::sin(2 * M_PI * dph) * sr * .0004;
            const double yl = rd(dL, dm, dw, dt + wob), yr = rd(dR, dm, dw, dt - wob);
            dlpL += (yl - dlpL) * .32; dlpR += (yr - dlpR) * .32;
            dhpL += (dlpL - dhpL) * .01; dhpR += (dlpR - dhpR) * .01;
            const double g = fb * .92, inp = (L + R) * .5;
            dL[dw] = std::tanh(inp + (dlpR - dhpR) * g); dR[dw] = std::tanh((dlpL - dhpL) * g); dw = (dw + 1) & dm;
            L = L + yl * m; R = R + yr * m; return;
        }
        const bool hall = t == 3; const int pm = pz - 1;
        pd[pw] = (L + R) * .5; double x = pd[(pw - (int) std::floor(std::clamp(gs[G_fxbt] * .12, 0.0, .12) * sr)) & pm]; pw = (pw + 1) & pm;
        for (auto& a : adf) { const int bm = (int) a.b.size() - 1; const double dd = a.b[(a.w - a.n) & bm], y = -.6 * x + dd; a.b[a.w] = x + .6 * y; a.w = (a.w + 1) & bm; x = y; }
        const int rm = rz - 1; const double sc = hall ? 2.1 : 1, rt = hall ? 1.2 + fb * fb * 10 : .3 + fb * 2.4, damp = hall ? .32 : .45;
        rph += .6 / sr; if (rph >= 1) rph -= 1; const double mo = std::sin(2 * M_PI * rph) * sr * .0008;
        static const double base[8] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.1 };
        double o[8], hh[8];
        for (int k = 0; k < 8; ++k) {
            const double len = base[k] * sc * sr / 1000 + (k < 2 ? (k ? -mo : mo) : 0);
            const double y = rd(rv[k], rm, rw, len), g = std::pow(10.0, -3 * len / (rt * sr));
            rlp[k] += (y - rlp[k]) * damp; o[k] = rlp[k] * g; hh[k] = o[k];
        }
        for (int st = 1; st < 8; st <<= 1) for (int i = 0; i < 8; i += st << 1) for (int j = i; j < i + st; ++j) { const double a = hh[j], b = hh[j + st]; hh[j] = a + b; hh[j + st] = a - b; }
        for (int k = 0; k < 8; ++k) rv[k][rw] = hh[k] * .35355 + x * (k & 1 ? .5 : -.5);
        rw = (rw + 1) & rm;
        const double wl = (o[0] + o[2] + o[4] + o[6]) * .5, wr = (o[1] + o[3] + o[5] + o[7]) * .5;
        L = L * (1 - m * .4) + wl * m; R = R * (1 - m * .4) + wr * m;
    }

    // ---------------- Arpeggiator ----------------
    void arpStop() { if (arpOn >= 0) { voff(arpOn); arpOn = -1; } arpNotes.clear(); arpIdx = -1; latchHeld = false; }
    void releaseAll() { for (auto& v : V) if (v.gate) rel(v); stack.clear(); }
    int arpSeq(int* seq) const {
        int base[128]; int nb = arpNotes.size;
        for (int i = 0; i < nb; ++i) base[i] = arpNotes.n[i];
        if ((int) p[arpm] != 4) std::sort(base, base + nb);
        int c = 0; const int oc = std::max(1, (int) p[arpo]);
        for (int o = 0; o < oc; ++o) for (int i = 0; i < nb && c < 512; ++i) seq[c++] = base[i] + 12 * o;
        if ((int) p[arpm] == 1) std::reverse(seq, seq + c);
        return c;
    }
    void arpTick() {
        if (p[arp] < .5 || arpNotes.size == 0) return;
        static const int spbT[6] = { 1, 2, 3, 4, 6, 8 };
        const double tempo_ = hostTempo > 0 ? hostTempo : p[tempo];
        const double step = sr * 60 / (std::max(20.0, tempo_) * spbT[std::clamp((int) p[arpr], 0, 5)]);
        if (arpCnt <= 0) {
            if (arpOn >= 0) { voff(arpOn); arpOn = -1; }
            int seq[512]; const int c = arpSeq(seq); int nn = -1;
            if (c > 0) {
                const int md = (int) p[arpm];
                if (md == 3) nn = seq[std::min(c - 1, (int) (rnd() * c))];
                else if (md == 2) {
                    if (c < 2) nn = seq[0];
                    else { int i = arpPos + arpDir; if (i >= c) { arpDir = -1; i = c - 2; } if (i < 0) { arpDir = 1; i = std::min(1, c - 1); } arpPos = i; nn = seq[i]; }
                } else { arpPos = (arpPos + 1) % c; nn = seq[arpPos]; }
            }
            if (nn >= 0 && nn < 128) { von(nn, arpVel); arpOn = nn; }
            arpCnt += step; arpGate = step * .5;
        }
        arpCnt -= 1;
        if (arpOn >= 0 && arpCnt < step - arpGate && arpGate > 0) { voff(arpOn); arpOn = -1; }
    }

    // ---------------- Stimmenzuteilung ----------------
    void von(int n, double velocity) {
        const int md = (int) p[mode];
        if (md == 0 || md == 3) {
            const int N = md == 3 ? std::clamp((int) p[mvoices], 1, NL) : NV;
            Voice* v = nullptr;
            for (int i = 0; i < N; ++i) if (V[(size_t) i].gate && V[(size_t) i].note == n) { v = &V[(size_t) i]; break; }
            if (!v && md == 3) { // Multi: reihum, freie Stimme bevorzugt
                for (int k = 0; k < N && !v; ++k) { auto& x = V[(size_t) ((rr + k) % N)]; if (!x.act) v = &x; }
                for (int k = 0; k < N && !v; ++k) { auto& x = V[(size_t) ((rr + k) % N)]; if (!x.gate) v = &x; }
                if (!v) v = &V[(size_t) (rr % N)];
                rr = (v->i + 1) % N;
            }
            if (!v) { double best = 1e300; for (int i = 0; i < N; ++i) { auto& x = V[(size_t) i]; double sc = !x.act ? x.age - 1e12 : !x.gate ? x.age - 1e9 : x.age; if (sc < best) { best = sc; v = &x; } } }
            v->layer = md == 3 ? v->i : 0;
            start(*v, n, velocity, 0, true);
        } else {
            bool leg = stack.size > 0;
            stack.remove(n); stack.push(n);
            mono(n, velocity, !leg);
        }
        last = n;
    }
    void voff(int n) {
        const int md = (int) p[mode];
        if (md == 0 || md == 3) { for (auto& v : V) if (v.gate && v.note == n) { if (sus) v.held = true; else rel(v); } return; }
        const int top = stack.size ? stack.n[stack.size - 1] : -1;
        stack.remove(n);
        if (stack.size) { if (top == n) { const int m = stack.n[stack.size - 1]; mono(m, V[0].vel, false); last = m; } }
        else for (auto& v : V) if (v.gate) { if (sus) v.held = true; else rel(v); }
    }
    void mono(int n, double velocity, bool trig) {
        if ((int) p[mode] == 1) { V[0].layer = 0; start(V[0], n, velocity, 0, trig); }
        else for (int i = 0; i < NV; ++i) { V[(size_t) i].layer = 0; start(V[(size_t) i], n, velocity, ((double) i / (NV - 1) - .5) * 2 * p[udet], trig); }
    }
    void start(Voice& v, int n, double velocity, double uo, bool trig) {
        if (Ls[(size_t) v.layer].p[gon] < .5) v.pitch = n; else if (!v.act) v.pitch = last;
        v.tgt = n; v.note = n; v.uo = uo; v.vel = velocity; v.gate = true; v.held = false; v.act = true; v.age = ++age;
        if (trig || v.ast == 0 || v.ast == 3) { v.fst = 1; v.ast = 1; }
    }
    void rel(Voice& v) { v.gate = false; v.held = false; v.fst = 3; v.ast = 3; }

    Rng rnd { 0x4B61736B };
    double sr = 48000, fO = 192000, sa = 0, dp = 0, dk = 0, cmax = 26000, ea = 1;
    double p[NUM_PARAMS] = {}; double gs[NSG] = {};
    std::array<Layer, NL> Ls {}; int rr = 0;
    int osN = 0; std::vector<double> h, bl, br, tl, tr; int bp = 0;
    std::array<Voice, NV> V = makeVoices();
    double bend = 0, mw = 0; bool sus = false; NoteList stack; double age = 0; int last = 60;
    double dx[2] = {}, dy[2] = {}; bool inited = false;
    // Arp
    double hostTempo = 0, arpCnt = 0, arpGate = 0, arpVel = .8; NoteList held, arpNotes; int arpPos = -1, arpOn = -1, arpIdx = -1, arpDir = 1; bool latchHeld = false;
    // FX
    int cz = 0, cw = 0, dz = 0, dw = 0, rz = 0, rw = 0, pz = 0, pw = 0;
    std::vector<double> cL, cR, dL, dR, pd; std::array<std::vector<double>, 8> rv; AP adf[4];
    double cph = 0, cfbL = 0, cfbR = 0, clpL = 0, clpR = 0, ap[12] = {}, phfL = 0, phfR = 0;
    double dt = 0, dlpL = 0, dlpR = 0, dhpL = 0, dhpR = 0, dph = 0, rlp[8] = {}, rph = 0;

    std::array<Voice, NV> makeVoices() {
        Rng r(1234567);
        auto g = [&] { return (r() + r() + r() - 1.5) / 1.5; };
        static const double pos[8] = { -1, 1, -.55, .55, -.25, .25, -.8, .8 };
        std::array<Voice, NV> a {};
        for (int i = 0; i < NV; ++i) {
            auto& v = a[(size_t) i];
            v.i = i; v.pos = pos[i];
            v.p1 = r(); v.p2 = r(); v.c1 = g() * .02; v.c2 = g() * .02; v.tcf = g() * .05; v.te = 1 + g() * .05; v.tr = 1 + g() * .03; v.bias = .015 + r() * .025;
        }
        return a;
    }
};

} // namespace kaskade
