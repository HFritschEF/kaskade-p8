// Parameter, Anzeigeformate und Werksklänge – deckungsgleich mit der Web-Version.
#pragma once
#include "Engine.h"
#include <string>
#include <vector>
#include <cstdio>
#include <cmath>
#include <map>

namespace kaskade {

enum class Kind { Knob, Choice, Toggle };
enum class Fmt { Hz, Sec, Pct, Semi, Oct, Drive, Wave, Cents, None };

struct ParamDef {
    int index; const char* id; const char* name; const char* section; Kind kind;
    double min, max, def; bool log; Fmt fmt;
    std::vector<std::string> opts; std::vector<double> vals;
};

inline const std::vector<ParamDef>& params() {
    static const std::vector<ParamDef> P = {
        { l1wave, "l1wave", "Wave", "Mod 1 · LFO", Kind::Choice, 0, 4, 0, false, Fmt::None, { "Tri", "Square", "Saw", "Ramp", "S&H" }, { 0, 1, 2, 3, 4 } },
        { l1rate, "l1rate", "Rate", "Mod 1 · LFO", Kind::Knob, .05, 80, 5, true, Fmt::Hz },
        { l1pitch, "l1pitch", "Pitch", "Mod 1 · LFO", Kind::Knob, 0, 1, 0, false, Fmt::Pct },
        { l1filt, "l1filt", "Filter", "Mod 1 · LFO", Kind::Knob, 0, 1, 0, false, Fmt::Pct },
        { l1pwm, "l1pwm", "Wave", "Mod 1 · LFO", Kind::Knob, 0, 1, 0, false, Fmt::Pct },
        { l2wave, "l2wave", "Wave", "Mod 2 · Wheel", Kind::Choice, 0, 4, 0, false, Fmt::None, { "Tri", "Square", "Saw", "Ramp", "S&H" }, { 0, 1, 2, 3, 4 } },
        { l2rate, "l2rate", "Rate", "Mod 2 · Wheel", Kind::Knob, .05, 80, 5.5, true, Fmt::Hz },
        { l2pitch, "l2pitch", "Pitch", "Mod 2 · Wheel", Kind::Knob, 0, 1, .22, false, Fmt::Pct },
        { l2filt, "l2filt", "Filter", "Mod 2 · Wheel", Kind::Knob, 0, 1, 0, false, Fmt::Pct },
        { l2pwm, "l2pwm", "Wave", "Mod 2 · Wheel", Kind::Knob, 0, 1, 0, false, Fmt::Pct },
        { gon, "gon", "Glide on", "Glide", Kind::Toggle, 0, 1, 0, false, Fmt::None },
        { glide, "glide", "Glide time", "Glide", Kind::Knob, .005, 3, .1, true, Fmt::Sec },
        { o1oct, "o1oct", "Octave", "Oscillator 1", Kind::Choice, -1, 2, 0, false, Fmt::None, { "16'", "8'", "4'", "2'" }, { -1, 0, 1, 2 } },
        { o1wave, "o1wave", "Wave", "Oscillator 1", Kind::Knob, 0, 3, 1, false, Fmt::Wave },
        { o2oct, "o2oct", "Octave", "Oscillator 2", Kind::Choice, -1, 2, 0, false, Fmt::None, { "16'", "8'", "4'", "2'" }, { -1, 0, 1, 2 } },
        { o2freq, "o2freq", "Frequency", "Oscillator 2", Kind::Knob, -7, 7, .07, false, Fmt::Semi },
        { o2wave, "o2wave", "Wave", "Oscillator 2", Kind::Knob, 0, 3, 1, false, Fmt::Wave },
        { sync, "sync", "Hard sync", "Oscillator 2", Kind::Toggle, 0, 1, 0, false, Fmt::None },
        { m1, "m1", "Osc 1", "Mixer", Kind::Knob, 0, 1, 1, false, Fmt::Pct },
        { msub, "msub", "Sub osc", "Mixer", Kind::Knob, 0, 1, 0, false, Fmt::Pct },
        { m2, "m2", "Osc 2", "Mixer", Kind::Knob, 0, 1, .8, false, Fmt::Pct },
        { mnoise, "mnoise", "Noise", "Mixer", Kind::Knob, 0, 1, 0, false, Fmt::Pct },
        { mfb, "mfb", "Feedback", "Mixer", Kind::Knob, 0, 1, 0, false, Fmt::Pct },
        { cut, "cut", "Cutoff", "Filter", Kind::Knob, 20, 20000, 1200, true, Fmt::Hz },
        { res, "res", "Resonance", "Filter", Kind::Knob, 0, 1, .2, false, Fmt::Pct },
        { drive, "drive", "Multidrive", "Filter", Kind::Knob, 1, 12, 1.5, true, Fmt::Drive },
        { slope, "slope", "Slope", "Filter", Kind::Choice, 1, 4, 4, false, Fmt::None, { "6 dB", "12 dB", "18 dB", "24 dB" }, { 1, 2, 3, 4 } },
        { kbd, "kbd", "KB amount", "Filter", Kind::Knob, 0, 2, .5, false, Fmt::Pct },
        { feg, "feg", "EG amount", "Filter", Kind::Knob, -6, 6, 2, false, Fmt::Oct },
        { fa, "fa", "Attack", "Filter EG", Kind::Knob, .001, 10, .005, true, Fmt::Sec },
        { fd, "fd", "Decay", "Filter EG", Kind::Knob, .001, 10, .4, true, Fmt::Sec },
        { fs, "fs", "Sustain", "Filter EG", Kind::Knob, 0, 1, .3, false, Fmt::Pct },
        { fr, "fr", "Release", "Filter EG", Kind::Knob, .001, 10, .3, true, Fmt::Sec },
        { aa, "aa", "Attack", "Amp EG", Kind::Knob, .001, 10, .003, true, Fmt::Sec },
        { ad, "ad", "Decay", "Amp EG", Kind::Knob, .001, 10, .4, true, Fmt::Sec },
        { as, "as", "Sustain", "Amp EG", Kind::Knob, 0, 1, .8, false, Fmt::Pct },
        { ar, "ar", "Release", "Amp EG", Kind::Knob, .001, 10, .3, true, Fmt::Sec },
        { mode, "mode", "Voices", "Voice", Kind::Choice, 0, 2, 0, false, Fmt::None, { "Poly 8", "Mono", "Unison" }, { 0, 1, 2 } },
        { os, "os", "Quality", "Voice", Kind::Choice, 2, 8, 4, false, Fmt::None, { "2x OS", "4x OS", "8x OS" }, { 2, 4, 8 } },
        { bendr, "bendr", "Bend", "Voice", Kind::Choice, 2, 12, 2, false, Fmt::None, { "+-2", "+-7", "+-12" }, { 2, 7, 12 } },
        { udet, "udet", "Uni detune", "Voice", Kind::Knob, 0, .6, .15, false, Fmt::Cents },
        { analog, "analog", "Drift", "Voice", Kind::Knob, 0, 1, .4, false, Fmt::Pct },
        { vel, "vel", "Velocity", "Voice", Kind::Knob, 0, 1, .5, false, Fmt::Pct },
        { vol, "vol", "Volume", "Output", Kind::Knob, 0, 1, .7, false, Fmt::Pct },
    };
    return P;
}

inline bool isGlobal(int i) { return i == os || i == vol || i == bendr; }

inline std::string format(const ParamDef& d, double v) {
    char b[64];
    auto sg = [&](double x, int dec, const char* u) { std::snprintf(b, sizeof b, "%s%.*f%s", x >= 0 ? "+" : "-", dec, std::abs(x), u); return std::string(b); };
    if (d.kind == Kind::Choice) { for (size_t i = 0; i < d.vals.size(); ++i) if (std::abs(d.vals[i] - v) < 1e-6) return d.opts[i]; return d.opts.empty() ? "" : d.opts[0]; }
    if (d.kind == Kind::Toggle) return v > .5 ? "On" : "Off";
    switch (d.fmt) {
        case Fmt::Hz: if (v < 1000) std::snprintf(b, sizeof b, v < 10 ? "%.2f Hz" : v < 100 ? "%.1f Hz" : "%.0f Hz", v); else std::snprintf(b, sizeof b, "%.2f kHz", v / 1000); return b;
        case Fmt::Sec: if (v < 1) std::snprintf(b, sizeof b, "%.0f ms", v * 1000); else std::snprintf(b, sizeof b, "%.2f s", v); return b;
        case Fmt::Pct: std::snprintf(b, sizeof b, "%.0f %%", v * 100); return b;
        case Fmt::Semi: return sg(v, 2, " st");
        case Fmt::Oct: return sg(v, 1, " oct");
        case Fmt::Drive: std::snprintf(b, sizeof b, "%.1fx", v); return b;
        case Fmt::Cents: std::snprintf(b, sizeof b, "%.0f ct", v * 100); return b;
        case Fmt::Wave: {
            static const char* WN[] = { "Triangle", "Saw", "Square", "Pulse" };
            int i = (int) std::floor(v + 1e-6); double f = v - i;
            if (i >= 3) return "Pulse 8 %";
            if (f < .03) return WN[i]; if (f > .97) return WN[i + 1];
            std::snprintf(b, sizeof b, "%s > %s %.0f%%", WN[i], WN[i + 1], f * 100); return b;
        }
        default: std::snprintf(b, sizeof b, "%.3f", v); return b;
    }
}

struct Preset { const char* name; std::map<std::string, double> v; };

inline const std::vector<Preset>& factory() {
    static const std::vector<Preset> F = {
        { "Init", {} },
        { "Kaskade Bass", { {"o2wave",2},{"o2freq",-.04},{"msub",.6},{"m2",.7},{"cut",320},{"res",.38},{"drive",3},{"feg",3.4},{"fa",.002},{"fd",.3},{"fs",.12},{"fr",.18},{"aa",.002},{"ad",.6},{"as",.85},{"ar",.12},{"kbd",.7} } },
        { "Brass Section", { {"o2freq",.09},{"cut",640},{"res",.12},{"feg",2.6},{"fa",.08},{"fd",.7},{"fs",.5},{"fr",.4},{"aa",.045},{"ad",.6},{"as",.85},{"ar",.45},{"analog",.6},{"vel",.65},{"drive",2} } },
        { "Warm Pad", { {"o1wave",1.55},{"o2wave",1.15},{"o2freq",.13},{"cut",820},{"res",.18},{"feg",1.3},{"fa",1.3},{"fd",2.2},{"fs",.6},{"fr",2.6},{"aa",1.2},{"ad",2},{"as",.9},{"ar",2.8},{"l1rate",.35},{"l1filt",.18},{"analog",.8},{"slope",3} } },
        { "Sync Lead", { {"mode",1},{"sync",1},{"o2oct",1},{"o2freq",4.6},{"m1",0},{"m2",1},{"cut",3200},{"res",.22},{"feg",1.5},{"fd",.8},{"fs",.6},{"gon",1},{"glide",.07},{"l2pitch",.25},{"drive",2.4} } },
        { "Res Pluck", { {"o1wave",2.45},{"m2",0},{"cut",260},{"res",.72},{"feg",4.8},{"fa",.001},{"fd",.22},{"fs",0},{"fr",.3},{"ad",.9},{"as",0},{"ar",.6},{"kbd",1} } },
        { "Feedback Grit", { {"mfb",.75},{"drive",6},{"cut",1400},{"res",.3},{"o2oct",-1},{"msub",.3},{"feg",2},{"fd",.5},{"fs",.4} } },
        { "Strings", { {"o2freq",.16},{"l1rate",5.4},{"l1pitch",.12},{"aa",.4},{"ad",.5},{"as",.9},{"ar",1.3},{"cut",2400},{"res",.06},{"feg",.6},{"slope",2},{"analog",.7} } },
        { "Hollow Keys", { {"o1wave",0},{"o2wave",2},{"o2oct",1},{"m2",.45},{"cut",1900},{"res",.1},{"feg",1},{"fd",.9},{"fs",.2},{"ad",1.6},{"as",.25},{"ar",.7},{"slope",3} } },
        { "Wobble", { {"mode",1},{"msub",.8},{"l1rate",3.2},{"l1filt",.55},{"cut",380},{"res",.45},{"drive",3},{"feg",.5} } },
        { "Unison Lead", { {"mode",2},{"udet",.2},{"cut",2600},{"res",.2},{"gon",1},{"glide",.06},{"feg",1.2},{"drive",2} } },
        { "S&H Bubbles", { {"o1wave",2},{"m2",.5},{"l1wave",4},{"l1rate",7},{"l1filt",.65},{"res",.78},{"cut",900},{"feg",.8},{"ar",.8} } },
    };
    return F;
}

inline void presetValues(int i, double* out) {
    for (auto& d : params()) out[d.index] = d.def;
    for (auto& kv : factory()[(size_t) i].v)
        for (auto& d : params()) if (kv.first == d.id) out[d.index] = kv.second;
}

} // namespace kaskade
