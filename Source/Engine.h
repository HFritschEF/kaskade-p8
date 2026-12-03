// Kaskade P8 – Klangerzeugung (identischer Algorithmus wie die Web-Version)
// 8 Stimmen, Überabtastung 1/2/4/8x, PolyBLEP/BLAMP-Oszillatoren mit bandbegrenztem Hard-Sync,
// phasenstarrer Sub-Oszillator, nichtlineares ZDF-Transistor-Ladder-Filter, analoge Toleranzen.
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
    NUM_PARAMS
};

struct Rng {
    uint64_t s0 = 0x9E3779B97F4A7C15ull, s1 = 0xD1B54A32D192ED03ull;
    explicit Rng(uint64_t seed = 1) { s0 ^= seed * 0x2545F4914F6CDD1Dull; s1 ^= (seed + 7) * 0x9E3779B97F4A7C15ull; for (int i = 0; i < 8; ++i) next(); }
    inline uint64_t next() { uint64_t a = s0, b = s1; s0 = b; a ^= a << 23; a ^= a >> 17; a ^= b ^ (b >> 26); s1 = a; return a + b; }
    inline double operator()() { return (next() >> 11) * (1.0 / 9007199254740992.0); }
};

class Engine {
public:
    static constexpr int NV = 8;

    explicit Engine(double sampleRate = 48000.0) { setSampleRate(sampleRate); }

    void setSampleRate(double sr_) {
        sr = sr_;
        sa = 1 - std::exp(-1 / (0.012 * sr));
        dp = 1 / (0.35 * sr); dk = 1 / (0.5 * sr);
        int o = osN; osN = 0; setOS(o ? o : 4);
        recalc();
    }

    void set(int k, double v) {
        double pm = p[mode];
        p[k] = v;
        if (k == cut) lcut = std::log2(std::max(v, 1.0));
        if (k == os) { setOS((int) v); return; }
        if (k == mode && inited && pm != v) panic();
        recalc();
    }
    void setAll(const double* vals) {
        for (int k = 0; k < NUM_PARAMS; ++k) set(k, vals[k]);
        snap();
        inited = true;
    }
    void snap() { for (int i = 0; i < NS; ++i) s[i] = target(i); }
    double get(int k) const { return p[k]; }

    void noteOn(int n, double velocity) {
        if ((int) p[mode] == 0) {
            Voice* v = nullptr;
            for (auto& x : V) if (x.gate && x.note == n) { v = &x; break; }
            if (!v) {
                double best = 1e300;
                for (auto& x : V) { double sc = !x.act ? x.age - 1e12 : !x.gate ? x.age - 1e9 : x.age; if (sc < best) { best = sc; v = &x; } }
            }
            start(*v, n, velocity, 0, true);
        } else {
            bool leg = !stack.empty();
            stack.erase(std::remove(stack.begin(), stack.end(), n), stack.end());
            stack.push_back(n);
            mono(n, velocity, !leg);
        }
        last = n;
    }
    void noteOff(int n) {
        if ((int) p[mode] == 0) {
            for (auto& v : V) if (v.gate && v.note == n) { if (sus) v.held = true; else rel(v); }
            return;
        }
        int top = stack.empty() ? -1 : stack.back();
        stack.erase(std::remove(stack.begin(), stack.end(), n), stack.end());
        if (!stack.empty()) { if (top == n) { int m = stack.back(); mono(m, V[0].vel, false); last = m; } }
        else for (auto& v : V) if (v.gate) { if (sus) v.held = true; else rel(v); }
    }
    void setBend(double b) { bend = b; }
    void setMod(double m) { mw = m; }
    void setSustain(bool on) { sus = on; if (!on) for (auto& v : V) if (v.held) rel(v); }
    void panic() { for (auto& v : V) { v.act = false; v.gate = false; v.held = false; v.ae = 0; v.ast = 0; v.fst = 0; } stack.clear(); }
    int activeVoices() const { int c = 0; for (auto& v : V) c += v.act; return c; }

    void render(float* OL, float* OR, int n) {
        const int osn = osN; const double fO = this->fO; const int Lh = (int) h.size();
        const double vg = (int) p[mode] == 2 ? .14 : (int) p[mode] == 1 ? .55 : .28;
        const bool syncOn = p[sync] > .5; const int slp = (int) p[slope]; const double an = p[analog];
        for (int i = 0; i < n; ++i) {
            for (int q = 0; q < NS; ++q) s[q] += (target(q) - s[q]) * sa;
            const double l1 = lfo(L1, p[l1rate], (int) p[l1wave]), l2 = lfo(L2, p[l2rate], (int) p[l2wave]);
            const double lP = l1 * p[l1pitch] * p[l1pitch] * 12 + l2 * p[l2pitch] * p[l2pitch] * 12 * mw;
            const double lF = l1 * p[l1filt] * 4 + l2 * p[l2filt] * 4 * mw;
            const double lW = (l1 * p[l1pwm] + l2 * p[l2pwm] * mw) * 1.5;
            Wt w1 = weights(s[S_o1wave] + lW), w2 = weights(s[S_o2wave] + lW);
            const double drv = s[S_drive] * .5, post = 1.15 / std::pow(drv, .3), mk = 1 + 1.1 * s[S_res] * s[S_res];
            std::fill(tmp.begin(), tmp.begin() + osn, 0.0);
            for (auto& v : V) {
                if (!v.act) continue;
                const double te = v.te;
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
                const double nb = v.pitch + v.uo + bend * p[bendr] + lP - 69;
                double dt1 = 440 * std::exp2((nb + (v.c1 + v.da * .12 + v.ja * .05) * an) / 12 + p[o1oct]) / fO;
                double dt2 = 440 * std::exp2((nb + s[S_o2freq] + (v.c2 + v.db * .12 + v.jb * .05) * an) / 12 + p[o2oct]) / fO;
                if (dt1 > .45) dt1 = .45; if (dt2 > .45) dt2 = .45;
                const double vf = 1 - p[vel] + p[vel] * v.vel;
                const double rc = s[S_res] > .75 ? (s[S_res] - .75) * .2 : 0;
                double co = std::exp2(s[S_lcut] + rc + s[S_kbd] * (v.note - 60) / 12 + s[S_feg] * v.fe * vf + lF + (v.dc * .12 + v.tcf) * an);
                co = std::clamp(co, 8.0, cmax);
                const double f = std::tan(M_PI * co / fO), f2 = 2 * f, r = 5.2 * s[S_res] * v.tr;
                const double amp = v.ae * vf * vg * mk, bias = v.bias * an;
                for (int j = 0; j < osn; ++j) {
                    double t = v.p1 + dt1, d = 0; bool w = false;
                    if (t >= 1) { t -= 1; w = true; d = t / dt1; }
                    v.p1 = t;
                    const double o1 = v.o1d; v.o1d = osc(t, dt1, w1, false);
                    double sbc = v.sq;
                    if (w) { double nq = -v.sq, hj = nq - v.sq; v.sq = nq; sbc = nq + .5 * hj * (2 * d - d * d - 1); v.sd += .5 * hj * d * d; }
                    const double sb = v.sd; v.sd = sbc;
                    double t2, o2c;
                    if (w && syncOn) {
                        double pe = frac(v.p2 + dt2 * (1 - d));
                        double hj = naive(0, w2) - naive(pe, w2);
                        t2 = d * dt2; o2c = osc(t2, dt2, w2, true) + .5 * hj * (2 * d - d * d - 1); v.o2d += .5 * hj * d * d;
                    } else { t2 = v.p2 + dt2; if (t2 >= 1) t2 -= 1; o2c = osc(t2, dt2, w2, false); }
                    v.p2 = t2; const double o2 = v.o2d; v.o2d = o2c;
                    v.e1 += (o1 - v.e1) * ea; v.e2 += (o2 - v.e2) * ea; v.e3 += (sb - v.e3) * ea;
                    const double wn = rnd() * 2 - 1; v.nl += (wn - v.nl) * .35;
                    const double x = (s[S_m1] * v.e1 + s[S_msub] * v.e3 + s[S_m2] * v.e2 + s[S_mnoise] * v.nl * 1.6 + s[S_mfb] * v.fb * 1.8) * drv + bias + wn * 3e-4;
                    const double s0 = v.s0, s1 = v.s1, s2 = v.s2, s3 = v.s3;
                    const double t0 = G(x - r * s3), t1 = G(s0), t2g = G(s1), t3 = G(s2), t4 = G(s3);
                    const double g0 = 1 / (1 + f * t1), g1 = 1 / (1 + f * t2g), g2 = 1 / (1 + f * t3), g3 = 1 / (1 + f * t4);
                    const double f3 = f * t3 * g3, ff2 = f * t2g * g2 * f3, f1 = f * t1 * g1 * ff2, f0 = f * t0 * g0 * f1;
                    const double y3 = (g3 * s3 + f3 * g2 * s2 + ff2 * g1 * s1 + f1 * g0 * s0 + f0 * x) / (1 + r * f0);
                    const double xx = t0 * (x - r * y3), y0 = t1 * g0 * (s0 + f * xx), y1 = t2g * g1 * (s1 + f * y0), y2 = t3 * g2 * (s2 + f * y1);
                    v.s0 = s0 + f2 * (xx - y0); v.s1 = s1 + f2 * (y0 - y1); v.s2 = s2 + f2 * (y1 - y2); v.s3 = s3 + f2 * (t4 * y2 - y3);
                    const double y = (slp == 4 ? y3 : slp == 3 ? y2 : slp == 2 ? y1 : y0) * post;
                    v.fb = y; tmp[j] += y * amp;
                }
            }
            double y = 0;
            if (osn == 1) y = tmp[0];
            else {
                int b = bp;
                for (int j = 0; j < osn; ++j) { if (--b < 0) b = Lh - 1; buf[b] = buf[b + Lh] = tmp[j]; }
                bp = b;
                const double* hp = h.data(); const double* xp = buf.data() + b;
                for (int q = 0; q < Lh; ++q) y += hp[q] * xp[q];
            }
            y += (rnd() - .5) * an * 4e-5;
            double yd = y - dx + .9995 * dy; if (std::abs(yd) < 1e-20) yd = 0; dx = y; dy = yd;
            double o = yd * s[S_vol] * s[S_vol] * 1.8; const double ao = std::abs(o);
            if (ao > .85) o = (o < 0 ? -1 : 1) * (.85 + .15 * T((ao - .85) / .15));
            OL[i] = (float) o; if (OR) OR[i] = (float) o;
        }
    }

private:
    struct Voice {
        int note = 60; double vel = 1; bool gate = false, act = false, held = false; double age = 0;
        double pitch = 60, tgt = 60, uo = 0, p1 = 0, p2 = 0, sq = 1, sd = 0, o1d = 0, o2d = 0;
        double fe = 0, ae = 0; int fst = 0, ast = 0;
        double s0 = 0, s1 = 0, s2 = 0, s3 = 0, fb = 0, da = 0, db = 0, dc = 0, ta = 0, tb = 0, tc = 0, ja = 0, jb = 0, nl = 0, e1 = 0, e2 = 0, e3 = 0;
        double c1 = 0, c2 = 0, tcf = 0, te = 1, tr = 1, bias = .02;
    };
    struct Lfo { double ph = 0, sh = 0, o = 0; };
    struct Wt { double t, s, q, pw; };
    enum { S_lcut, S_res, S_drive, S_m1, S_msub, S_m2, S_mnoise, S_mfb, S_o1wave, S_o2wave, S_o2freq, S_vol, S_feg, S_kbd, NS };

    double target(int i) const {
        switch (i) {
            case S_lcut: return lcut; case S_res: return p[res]; case S_drive: return p[drive]; case S_m1: return p[m1];
            case S_msub: return p[msub]; case S_m2: return p[m2]; case S_mnoise: return p[mnoise]; case S_mfb: return p[mfb];
            case S_o1wave: return p[o1wave]; case S_o2wave: return p[o2wave]; case S_o2freq: return p[o2freq];
            case S_vol: return p[vol]; case S_feg: return p[feg]; default: return p[kbd];
        }
    }
    static inline double T(double x) { return x < -3 ? -1 : x > 3 ? 1 : x * (27 + x * x) / (27 + 9 * x * x); }
    static inline double G(double x) { const double a = x * x; return a < 9 ? (27 + a) / (27 + 9 * a) : 1 / std::sqrt(a); }
    static inline double frac(double x) { return x - std::floor(x); }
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
    void recalc() {
        auto c = [&](double t, double f) { return 1 - std::exp(-f / (std::max(t, 1e-4) * sr)); };
        cfa = c(p[fa], 1.4663); cfd = c(p[fd], 3.5); cfr = c(p[fr], 3.5);
        caa = c(p[aa], 1.4663); cad = c(p[ad], 3.5); car = c(p[ar], 3.5);
        gc = p[gon] > .5 ? c(p[glide], 3) : 1;
    }
    void setOS(int n) {
        if (n < 1 || n == osN) return;
        osN = n; const double fo = sr; fO = fo * n;
        cmax = std::min(0.42 * fO, 40000.0);
        ea = 1 - std::exp(-2 * M_PI * std::min(38000.0, 0.4 * fO) / fO);
        tmp.assign(n, 0.0);
        if (n == 1) h.assign(1, 1.0);
        else {
            const double fp = std::min(20000.0, 0.42 * fo), fs_ = fo - fp, df = (fs_ - fp) / fO;
            const int L = ((int) std::ceil(82 / (2.285 * 2 * M_PI * df))) | 1; const double M = (L - 1) / 2.0, fc = 0.5 * fo / fO, beta = 8.6;
            auto I0 = [](double x) { double s = 1, t = 1; for (int k = 1; k < 50; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
            const double ib = I0(beta); h.assign(L, 0.0); double sum = 0;
            for (int i = 0; i < L; ++i) { double m = i - M, x = 2 * M_PI * fc * m, r = m / M; h[i] = 2 * fc * (m == 0 ? 1 : std::sin(x) / x) * I0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / ib; sum += h[i]; }
            for (auto& v : h) v /= sum;
        }
        buf.assign(h.size() * 2, 0.0); bp = 0;
    }
    void mono(int n, double velocity, bool trig) {
        if ((int) p[mode] == 1) start(V[0], n, velocity, 0, trig);
        else for (int i = 0; i < NV; ++i) start(V[i], n, velocity, ((double) i / (NV - 1) - .5) * 2 * p[udet], trig);
    }
    void start(Voice& v, int n, double velocity, double uo, bool trig) {
        if (p[gon] < .5) v.pitch = n; else if (!v.act) v.pitch = last;
        v.tgt = n; v.note = n; v.uo = uo; v.vel = velocity; v.gate = true; v.held = false; v.act = true; v.age = ++age;
        if (trig || v.ast == 0 || v.ast == 3) { v.fst = 1; v.ast = 1; }
    }
    void rel(Voice& v) { v.gate = false; v.held = false; v.fst = 3; v.ast = 3; }

    Rng rnd { 0x4B61736B };
    double sr = 48000, fO = 192000, sa = 0, dp = 0, dk = 0, cmax = 26000, ea = 1;
    double p[NUM_PARAMS] = {}; double lcut = 10; double s[NS] = {};
    double cfa = 0, cfd = 0, cfr = 0, caa = 0, cad = 0, car = 0, gc = 1;
    int osN = 0; std::vector<double> h, buf, tmp; int bp = 0;
    std::array<Voice, NV> V = makeVoices();
    Lfo L1, L2 { .25, 0, 0 };
    double bend = 0, mw = 0; bool sus = false; std::vector<int> stack; double age = 0; int last = 60;
    double dx = 0, dy = 0; bool inited = false;

    std::array<Voice, NV> makeVoices() {
        Rng r(1234567);
        auto g = [&] { return (r() + r() + r() - 1.5) / 1.5; };
        std::array<Voice, NV> a {};
        for (auto& v : a) {
            v.p1 = r(); v.p2 = r(); v.c1 = g() * .02; v.c2 = g() * .02; v.tcf = g() * .05; v.te = 1 + g() * .05; v.tr = 1 + g() * .03; v.bias = .015 + r() * .025;
        }
        return a;
    }
};

} // namespace kaskade
