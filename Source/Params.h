// AUTOMATISCH ERZEUGT von tools/gen_data.py aus tools/library.py – nicht von Hand ändern.
// Parameter, Anzeigeformate und Preset-Bibliothek (10 Kategorien, 130 Presets), deckungsgleich mit der Web-Version.
#pragma once
#include "Engine.h"
#include <string>
#include <vector>
#include <cstdio>
#include <cmath>
#include <utility>

namespace kaskade {

enum class Kind { Knob, Choice, Toggle };
enum class Fmt { Hz, Sec, Pct, Semi, Oct, Drive, Wave, Cents, Bip, Bpm, Db, None };

struct ParamDef {
    int index; const char* id; const char* name; const char* section; Kind kind;
    double min, max, def; bool log; Fmt fmt;
    std::vector<std::string> opts; std::vector<double> vals;
};

inline const std::vector<ParamDef>& params() {
    static const std::vector<ParamDef> P = {
        { l1wave, "l1wave", "Wave", "Mod 1 · LFO", Kind::Choice, 0.0, 4.0, 0.0, false, Fmt::None, { "Tri", "Square", "Saw", "Ramp", "S&H" }, { 0.0, 1.0, 2.0, 3.0, 4.0 } },
        { l1rate, "l1rate", "Rate", "Mod 1 · LFO", Kind::Knob, 0.05, 80.0, 5.0, true, Fmt::Hz, {}, {} },
        { l1pitch, "l1pitch", "Pitch", "Mod 1 · LFO", Kind::Knob, 0.0, 1.0, 0.0, false, Fmt::Pct, {}, {} },
        { l1filt, "l1filt", "Filter", "Mod 1 · LFO", Kind::Knob, 0.0, 1.0, 0.0, false, Fmt::Pct, {}, {} },
        { l1pwm, "l1pwm", "Wave", "Mod 1 · LFO", Kind::Knob, 0.0, 1.0, 0.0, false, Fmt::Pct, {}, {} },
        { l2wave, "l2wave", "Wave", "Mod 2 · Wheel", Kind::Choice, 0.0, 4.0, 0.0, false, Fmt::None, { "Tri", "Square", "Saw", "Ramp", "S&H" }, { 0.0, 1.0, 2.0, 3.0, 4.0 } },
        { l2rate, "l2rate", "Rate", "Mod 2 · Wheel", Kind::Knob, 0.05, 80.0, 5.5, true, Fmt::Hz, {}, {} },
        { l2pitch, "l2pitch", "Pitch", "Mod 2 · Wheel", Kind::Knob, 0.0, 1.0, 0.22, false, Fmt::Pct, {}, {} },
        { l2filt, "l2filt", "Filter", "Mod 2 · Wheel", Kind::Knob, 0.0, 1.0, 0.0, false, Fmt::Pct, {}, {} },
        { l2pwm, "l2pwm", "Wave", "Mod 2 · Wheel", Kind::Knob, 0.0, 1.0, 0.0, false, Fmt::Pct, {}, {} },
        { gon, "gon", "Glide on", "Glide", Kind::Toggle, 0.0, 1.0, 0.0, false, Fmt::None, {}, {} },
        { glide, "glide", "Time", "Glide", Kind::Knob, 0.005, 3.0, 0.1, true, Fmt::Sec, {}, {} },
        { o1oct, "o1oct", "Octave", "Oscillator 1", Kind::Choice, -1.0, 2.0, 0.0, false, Fmt::None, { "16'", "8'", "4'", "2'" }, { -1.0, 0.0, 1.0, 2.0 } },
        { o1wave, "o1wave", "Wave", "Oscillator 1", Kind::Knob, 0.0, 3.0, 1.0, false, Fmt::Wave, {}, {} },
        { o2oct, "o2oct", "Octave", "Oscillator 2", Kind::Choice, -1.0, 2.0, 0.0, false, Fmt::None, { "16'", "8'", "4'", "2'" }, { -1.0, 0.0, 1.0, 2.0 } },
        { o2freq, "o2freq", "Frequency", "Oscillator 2", Kind::Knob, -7.0, 7.0, 0.07, false, Fmt::Semi, {}, {} },
        { o2wave, "o2wave", "Wave", "Oscillator 2", Kind::Knob, 0.0, 3.0, 1.0, false, Fmt::Wave, {}, {} },
        { sync, "sync", "Hard sync", "Oscillator 2", Kind::Toggle, 0.0, 1.0, 0.0, false, Fmt::None, {}, {} },
        { m1, "m1", "Osc 1", "Mixer", Kind::Knob, 0.0, 1.0, 1.0, false, Fmt::Pct, {}, {} },
        { msub, "msub", "Sub osc", "Mixer", Kind::Knob, 0.0, 1.0, 0.0, false, Fmt::Pct, {}, {} },
        { m2, "m2", "Osc 2", "Mixer", Kind::Knob, 0.0, 1.0, 0.8, false, Fmt::Pct, {}, {} },
        { mnoise, "mnoise", "Noise", "Mixer", Kind::Knob, 0.0, 1.0, 0.0, false, Fmt::Pct, {}, {} },
        { mfb, "mfb", "Feedback", "Mixer", Kind::Knob, 0.0, 1.0, 0.0, false, Fmt::Pct, {}, {} },
        { cut, "cut", "Cutoff", "Ladder LPF", Kind::Knob, 20.0, 20000.0, 1200.0, true, Fmt::Hz, {}, {} },
        { res, "res", "Resonance", "Ladder LPF", Kind::Knob, 0.0, 1.0, 0.2, false, Fmt::Pct, {}, {} },
        { drive, "drive", "Multidrive", "Ladder LPF", Kind::Knob, 1.0, 12.0, 1.5, true, Fmt::Drive, {}, {} },
        { slope, "slope", "Slope", "Ladder LPF", Kind::Choice, 1.0, 4.0, 4.0, false, Fmt::None, { "6 dB", "12 dB", "18 dB", "24 dB" }, { 1.0, 2.0, 3.0, 4.0 } },
        { kbd, "kbd", "KB amount", "Ladder LPF", Kind::Knob, 0.0, 2.0, 0.5, false, Fmt::Pct, {}, {} },
        { feg, "feg", "EG amount", "Ladder LPF", Kind::Knob, -6.0, 6.0, 2.0, false, Fmt::Oct, {}, {} },
        { fa, "fa", "Attack", "Filter EG", Kind::Knob, 0.001, 10.0, 0.005, true, Fmt::Sec, {}, {} },
        { fd, "fd", "Decay", "Filter EG", Kind::Knob, 0.001, 10.0, 0.4, true, Fmt::Sec, {}, {} },
        { fs, "fs", "Sustain", "Filter EG", Kind::Knob, 0.0, 1.0, 0.3, false, Fmt::Pct, {}, {} },
        { fr, "fr", "Release", "Filter EG", Kind::Knob, 0.001, 10.0, 0.3, true, Fmt::Sec, {}, {} },
        { aa, "aa", "Attack", "Amp EG", Kind::Knob, 0.001, 10.0, 0.003, true, Fmt::Sec, {}, {} },
        { ad, "ad", "Decay", "Amp EG", Kind::Knob, 0.001, 10.0, 0.4, true, Fmt::Sec, {}, {} },
        { as, "as", "Sustain", "Amp EG", Kind::Knob, 0.0, 1.0, 0.8, false, Fmt::Pct, {}, {} },
        { ar, "ar", "Release", "Amp EG", Kind::Knob, 0.001, 10.0, 0.3, true, Fmt::Sec, {}, {} },
        { mode, "mode", "Voices", "Voice", Kind::Choice, 0.0, 3.0, 0.0, false, Fmt::None, { "Poly 8", "Mono", "Unison", "Multi" }, { 0.0, 1.0, 2.0, 3.0 } },
        { os, "os", "Quality", "Voice", Kind::Choice, 2.0, 8.0, 4.0, false, Fmt::None, { "2× OS", "4× OS", "8× OS" }, { 2.0, 4.0, 8.0 } },
        { bendr, "bendr", "Bend", "Voice", Kind::Choice, 2.0, 12.0, 2.0, false, Fmt::None, { "±2", "±7", "±12" }, { 2.0, 7.0, 12.0 } },
        { udet, "udet", "Uni detune", "Voice", Kind::Knob, 0.0, 0.6, 0.15, false, Fmt::Cents, {}, {} },
        { analog, "analog", "Slop", "Voice", Kind::Knob, 0.0, 1.0, 0.4, false, Fmt::Pct, {}, {} },
        { vel, "vel", "Velocity", "Voice", Kind::Knob, 0.0, 1.0, 0.5, false, Fmt::Pct, {}, {} },
        { vol, "vol", "Volume", "Output", Kind::Knob, 0.0, 1.0, 0.7, false, Fmt::Pct, {}, {} },
        { pmfe, "pmfe", "Filter EG", "Poly Mod", Kind::Knob, -1.0, 1.0, 0.0, false, Fmt::Bip, {}, {} },
        { pmo2, "pmo2", "Osc 2", "Poly Mod", Kind::Knob, -1.0, 1.0, 0.0, false, Fmt::Bip, {}, {} },
        { pmfreq, "pmfreq", "Freq A", "Poly Mod", Kind::Toggle, 0.0, 1.0, 0.0, false, Fmt::None, {}, {} },
        { pmshape, "pmshape", "Shape A", "Poly Mod", Kind::Toggle, 0.0, 1.0, 0.0, false, Fmt::None, {}, {} },
        { pmlpf, "pmlpf", "Ladder", "Poly Mod", Kind::Toggle, 0.0, 1.0, 0.0, false, Fmt::None, {}, {} },
        { pmhpf, "pmhpf", "High-pass", "Poly Mod", Kind::Toggle, 0.0, 1.0, 0.0, false, Fmt::None, {}, {} },
        { hcut, "hcut", "Cutoff", "High-Pass", Kind::Knob, 20.0, 20000.0, 20.0, true, Fmt::Hz, {}, {} },
        { hres, "hres", "Resonance", "High-Pass", Kind::Knob, 0.0, 1.0, 0.0, false, Fmt::Pct, {}, {} },
        { henv, "henv", "EG amount", "High-Pass", Kind::Knob, -6.0, 6.0, 0.0, false, Fmt::Oct, {}, {} },
        { hkbd, "hkbd", "KB track", "High-Pass", Kind::Choice, 0.0, 1.0, 0.0, false, Fmt::None, { "Off", "Half", "Full" }, { 0.0, 0.5, 1.0 } },
        { o2lo, "o2lo", "Low freq", "Oscillator 2", Kind::Toggle, 0.0, 1.0, 0.0, false, Fmt::None, {}, {} },
        { o2kt, "o2kt", "Key track", "Oscillator 2", Kind::Toggle, 0.0, 1.0, 1.0, false, Fmt::None, {}, {} },
        { dist, "dist", "Distortion", "Effects", Kind::Knob, 0.0, 1.0, 0.0, false, Fmt::Pct, {}, {} },
        { spread, "spread", "Pan spread", "Effects", Kind::Knob, 0.0, 1.0, 0.5, false, Fmt::Pct, {}, {} },
        { fxa, "fxa", "FX A", "Effects", Kind::Choice, 0.0, 3.0, 0.0, false, Fmt::None, { "Off", "Chorus", "Phaser", "Flanger" }, { 0.0, 1.0, 2.0, 3.0 } },
        { fxam, "fxam", "Mix", "Effects", Kind::Knob, 0.0, 1.0, 0.4, false, Fmt::Pct, {}, {} },
        { fxar, "fxar", "Rate", "Effects", Kind::Knob, 0.05, 10.0, 0.6, true, Fmt::Hz, {}, {} },
        { fxad, "fxad", "Depth", "Effects", Kind::Knob, 0.0, 1.0, 0.5, false, Fmt::Pct, {}, {} },
        { fxb, "fxb", "FX B", "Effects", Kind::Choice, 0.0, 3.0, 0.0, false, Fmt::None, { "Off", "Delay", "Room", "Hall" }, { 0.0, 1.0, 2.0, 3.0 } },
        { fxbm, "fxbm", "Mix", "Effects", Kind::Knob, 0.0, 1.0, 0.25, false, Fmt::Pct, {}, {} },
        { fxbt, "fxbt", "Time", "Effects", Kind::Knob, 0.02, 1.5, 0.35, true, Fmt::Sec, {}, {} },
        { fxbf, "fxbf", "Feedback", "Effects", Kind::Knob, 0.0, 1.0, 0.45, false, Fmt::Pct, {}, {} },
        { arp, "arp", "Arp on", "Arpeggiator", Kind::Toggle, 0.0, 1.0, 0.0, false, Fmt::None, {}, {} },
        { arpl, "arpl", "Latch", "Arpeggiator", Kind::Toggle, 0.0, 1.0, 0.0, false, Fmt::None, {}, {} },
        { arpm, "arpm", "Mode", "Arpeggiator", Kind::Choice, 0.0, 4.0, 0.0, false, Fmt::None, { "Up", "Down", "Up/Dn", "Random", "Played" }, { 0.0, 1.0, 2.0, 3.0, 4.0 } },
        { arpo, "arpo", "Octaves", "Arpeggiator", Kind::Choice, 1.0, 4.0, 1.0, false, Fmt::None, { "1", "2", "3", "4" }, { 1.0, 2.0, 3.0, 4.0 } },
        { arpr, "arpr", "Rate", "Arpeggiator", Kind::Choice, 0.0, 5.0, 3.0, false, Fmt::None, { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, { 0.0, 1.0, 2.0, 3.0, 4.0, 5.0 } },
        { tempo, "tempo", "Tempo", "Arpeggiator", Kind::Knob, 40.0, 240.0, 120.0, false, Fmt::Bpm, {}, {} },
        { plev, "plev", "Patch level", "Output", Kind::Knob, -24.0, 18.0, 0.0, false, Fmt::Db, {}, {} },
        { mvoices, "mvoices", "Multi voices", "Programs", Kind::Choice, 4.0, 6.0, 6.0, false, Fmt::None, { "4", "5", "6" }, { 4.0, 5.0, 6.0 } },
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
        case Fmt::Bip: return sg(v * 100, 0, " %");
        case Fmt::Semi: return sg(v, 2, " st");
        case Fmt::Oct: return sg(v, 1, " oct");
        case Fmt::Drive: std::snprintf(b, sizeof b, "%.1fx", v); return b;
        case Fmt::Cents: std::snprintf(b, sizeof b, "%.0f ct", v * 100); return b;
        case Fmt::Bpm: std::snprintf(b, sizeof b, "%.0f BPM", v); return b;
        case Fmt::Db: return sg(v, 1, " dB");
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

struct Preset { const char* name; std::vector<std::pair<const char*, double>> v; };
struct Category { const char* name; std::vector<Preset> presets; };

inline const std::vector<Category>& library() {
    static const std::vector<Category> L = {
        { "Bass", {
            { "Ladder Bass", { {"o2wave", 2.0}, {"o2oct", -1.0}, {"msub", 0.5}, {"m2", 0.6}, {"cut", 260.0}, {"res", 0.35}, {"drive", 3.0}, {"feg", 3.2}, {"fa", 0.002}, {"fd", 0.32}, {"fs", 0.15}, {"fr", 0.2}, {"aa", 0.002}, {"ad", 0.5}, {"as", 0.9}, {"ar", 0.12}, {"mode", 1.0}, {"gon", 1.0}, {"glide", 0.03}, {"kbd", 0.6}, {"plev", -4.0} } },
            { "Sub Thump", { {"o1wave", 0.0}, {"msub", 1.0}, {"m1", 0.7}, {"m2", 0.0}, {"cut", 180.0}, {"res", 0.1}, {"feg", 2.5}, {"fd", 0.18}, {"fs", 0.0}, {"ad", 0.6}, {"as", 0.7}, {"ar", 0.1}, {"drive", 2.0}, {"mode", 1.0}, {"kbd", 0.5}, {"plev", -2.8} } },
            { "Acid Squelch", { {"o1wave", 1.0}, {"m2", 0.0}, {"cut", 220.0}, {"res", 0.78}, {"feg", 4.5}, {"fd", 0.22}, {"fs", 0.05}, {"drive", 4.0}, {"mode", 1.0}, {"gon", 1.0}, {"glide", 0.06}, {"vel", 0.7}, {"ad", 0.4}, {"as", 0.8}, {"ar", 0.08}, {"plev", 0.0} } },
            { "Prophet Bass", { {"fxa", 1.0}, {"fxam", 0.2}, {"fxar", 0.6}, {"fxad", 0.5}, {"o2wave", 2.0}, {"o2freq", 0.06}, {"cut", 400.0}, {"res", 0.2}, {"feg", 3.0}, {"fd", 0.35}, {"fs", 0.2}, {"hcut", 60.0}, {"hres", 0.2}, {"ad", 0.6}, {"as", 0.85}, {"ar", 0.15}, {"plev", 8.9} } },
            { "Growl FM", { {"pmo2", 0.35}, {"pmfreq", 1.0}, {"o2wave", 0.0}, {"o2oct", -1.0}, {"m2", 0.2}, {"cut", 600.0}, {"res", 0.3}, {"feg", 2.0}, {"fd", 0.3}, {"fs", 0.3}, {"dist", 0.25}, {"mode", 1.0}, {"plev", -1.0} } },
            { "Feedback Rumble", { {"mfb", 0.7}, {"drive", 7.0}, {"cut", 350.0}, {"res", 0.4}, {"msub", 0.6}, {"feg", 2.0}, {"fd", 0.4}, {"fs", 0.3}, {"mode", 1.0}, {"plev", -4.4} } },
            { "Reese", { {"mode", 2.0}, {"udet", 0.18}, {"o2freq", 0.1}, {"cut", 500.0}, {"res", 0.15}, {"feg", 1.0}, {"fs", 0.6}, {"l1filt", 0.1}, {"l1rate", 0.25}, {"dist", 0.2}, {"spread", 0.9}, {"plev", -0.4} } },
            { "Pluck Bass", { {"o1wave", 2.2}, {"cut", 300.0}, {"res", 0.45}, {"feg", 4.0}, {"fd", 0.15}, {"fs", 0.0}, {"ad", 0.35}, {"as", 0.0}, {"ar", 0.2}, {"kbd", 1.0}, {"plev", 6.0} } },
            { "Sync Bass", { {"sync", 1.0}, {"o2freq", 3.0}, {"m1", 0.0}, {"m2", 1.0}, {"pmfe", 0.5}, {"pmfreq", 1.0}, {"fd", 0.4}, {"fs", 0.1}, {"cut", 2000.0}, {"res", 0.1}, {"feg", 1.0}, {"mode", 1.0}, {"plev", 1.3} } },
            { "Pedal Low", { {"o1oct", -1.0}, {"o2oct", -1.0}, {"o2freq", -0.12}, {"cut", 450.0}, {"res", 0.25}, {"feg", 1.5}, {"fa", 0.02}, {"fd", 1.0}, {"fs", 0.5}, {"aa", 0.01}, {"ar", 0.8}, {"kbd", 0.3}, {"plev", 5.8} } },
        } },
        { "Lead", {
            { "Kaskade Lead", { {"fxb", 1.0}, {"fxbm", 0.18}, {"fxbt", 0.38}, {"fxbf", 0.35}, {"o2wave", 2.0}, {"o2freq", 0.08}, {"cut", 1800.0}, {"res", 0.3}, {"drive", 3.0}, {"feg", 1.5}, {"fd", 0.6}, {"fs", 0.5}, {"mode", 1.0}, {"gon", 1.0}, {"glide", 0.08}, {"l2pitch", 0.25}, {"plev", -4.4} } },
            { "Sync Scream", { {"fxb", 1.0}, {"fxbm", 0.2}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"sync", 1.0}, {"o2oct", 1.0}, {"o2freq", 4.0}, {"m1", 0.0}, {"m2", 1.0}, {"pmfe", 0.55}, {"pmfreq", 1.0}, {"fd", 0.7}, {"fs", 0.3}, {"cut", 4000.0}, {"res", 0.2}, {"mode", 1.0}, {"dist", 0.3}, {"plev", -3.0} } },
            { "Fat Unison", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"mode", 2.0}, {"udet", 0.25}, {"cut", 2500.0}, {"res", 0.25}, {"feg", 1.0}, {"gon", 1.0}, {"glide", 0.05}, {"spread", 1.0}, {"plev", 4.3} } },
            { "Square Solo", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 2.6}, {"m2", 0.0}, {"l1pwm", 0.25}, {"l1rate", 4.0}, {"cut", 2600.0}, {"res", 0.1}, {"mode", 1.0}, {"gon", 1.0}, {"glide", 0.1}, {"l2pitch", 0.3}, {"plev", -0.6} } },
            { "Fifth Glide", { {"o2freq", 7.0}, {"m2", 0.5}, {"cut", 1500.0}, {"res", 0.35}, {"feg", 1.2}, {"fd", 1.0}, {"fs", 0.6}, {"gon", 1.0}, {"glide", 0.15}, {"mode", 1.0}, {"l2pitch", 0.3}, {"plev", 3.2} } },
            { "Whistle", { {"fxb", 3.0}, {"fxbm", 0.25}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 0.0}, {"m2", 0.0}, {"res", 0.1}, {"cut", 3000.0}, {"l1pitch", 0.15}, {"l1rate", 5.5}, {"aa", 0.05}, {"mode", 1.0}, {"gon", 1.0}, {"glide", 0.12}, {"plev", 1.0} } },
            { "Acid Lead", { {"fxb", 1.0}, {"fxbm", 0.25}, {"fxbt", 0.28}, {"fxbf", 0.5}, {"res", 0.82}, {"cut", 700.0}, {"feg", 3.0}, {"fd", 0.3}, {"fs", 0.2}, {"drive", 5.0}, {"mode", 1.0}, {"gon", 1.0}, {"glide", 0.04}, {"plev", -2.8} } },
            { "Cross Mod Lead", { {"pmo2", 0.3}, {"pmfreq", 1.0}, {"o2freq", -5.0}, {"cut", 2200.0}, {"res", 0.2}, {"mode", 1.0}, {"dist", 0.2}, {"plev", -2.8} } },
            { "Feedback Lead", { {"fxb", 1.0}, {"fxbm", 0.2}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"mfb", 0.55}, {"drive", 5.0}, {"cut", 2000.0}, {"res", 0.35}, {"mode", 1.0}, {"gon", 1.0}, {"glide", 0.06}, {"plev", -5.0} } },
            { "Dist Lead", { {"fxb", 1.0}, {"fxbm", 0.2}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"fxa", 3.0}, {"fxam", 0.2}, {"fxar", 0.15}, {"fxad", 0.6}, {"dist", 0.6}, {"o2wave", 2.0}, {"cut", 3000.0}, {"res", 0.2}, {"mode", 1.0}, {"plev", -6.7} } },
        } },
        { "Pad", {
            { "Warm Pad", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 1.55}, {"o2wave", 1.15}, {"o2freq", 0.13}, {"cut", 820.0}, {"res", 0.18}, {"feg", 1.3}, {"fa", 1.3}, {"fd", 2.2}, {"fs", 0.6}, {"fr", 2.6}, {"aa", 1.2}, {"ad", 2.0}, {"as", 0.9}, {"ar", 2.8}, {"l1rate", 0.35}, {"l1filt", 0.18}, {"analog", 0.8}, {"slope", 3.0}, {"plev", 3.5} } },
            { "Prophet Pad", { {"fxa", 1.0}, {"fxam", 0.35}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o2freq", 0.12}, {"cut", 1200.0}, {"res", 0.15}, {"feg", 0.8}, {"fa", 1.0}, {"fd", 2.0}, {"fs", 0.6}, {"aa", 0.9}, {"ad", 2.0}, {"as", 0.9}, {"ar", 2.5}, {"analog", 0.8}, {"hcut", 120.0}, {"hres", 0.1}, {"plev", 3.2} } },
            { "Glass Pad", { {"fxb", 3.0}, {"fxbm", 0.4}, {"fxbt", 0.2}, {"fxbf", 0.7}, {"o1wave", 0.0}, {"o2wave", 2.3}, {"o2oct", 1.0}, {"m2", 0.5}, {"cut", 3000.0}, {"res", 0.4}, {"l1filt", 0.12}, {"l1rate", 0.2}, {"aa", 1.5}, {"ar", 3.0}, {"plev", 1.6} } },
            { "Dark Matter", { {"fxb", 3.0}, {"fxbm", 0.45}, {"fxbt", 0.2}, {"fxbf", 0.8}, {"cut", 400.0}, {"res", 0.5}, {"mnoise", 0.2}, {"fa", 3.0}, {"feg", 2.0}, {"fd", 3.0}, {"fs", 0.5}, {"aa", 2.5}, {"ar", 4.0}, {"analog", 1.0}, {"plev", 2.4} } },
            { "Sweep Pad", { {"fxa", 2.0}, {"fxam", 0.4}, {"fxar", 0.15}, {"fxad", 0.6}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"cut", 300.0}, {"feg", 3.5}, {"fa", 4.0}, {"fd", 4.0}, {"fs", 0.4}, {"res", 0.55}, {"aa", 1.5}, {"ar", 3.0}, {"plev", 4.0} } },
            { "Choir Air", { {"fxa", 1.0}, {"fxam", 0.4}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 2.0}, {"o2wave", 2.0}, {"o2freq", 0.1}, {"hcut", 400.0}, {"hres", 0.3}, {"cut", 1800.0}, {"l1pwm", 0.3}, {"l1rate", 0.7}, {"aa", 1.2}, {"ar", 2.5}, {"plev", 3.9} } },
            { "Breathing", { {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"mnoise", 0.3}, {"m1", 0.6}, {"cut", 900.0}, {"res", 0.3}, {"l1filt", 0.3}, {"l1rate", 0.12}, {"aa", 2.0}, {"ar", 3.0}, {"plev", 3.3} } },
            { "Poly Shimmer", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.45}, {"fxbt", 0.2}, {"fxbf", 0.75}, {"pmo2", 0.2}, {"pmshape", 1.0}, {"o2oct", 1.0}, {"o2freq", 0.05}, {"cut", 2500.0}, {"aa", 1.0}, {"ar", 3.0}, {"plev", 1.9} } },
            { "Super Wall", { {"fxa", 1.0}, {"fxam", 0.5}, {"fxar", 0.5}, {"fxad", 0.8}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o2freq", 0.2}, {"analog", 1.0}, {"spread", 1.0}, {"cut", 2200.0}, {"res", 0.1}, {"aa", 0.6}, {"ar", 2.0}, {"plev", -0.2} } },
            { "Slow Phase", { {"fxa", 2.0}, {"fxam", 0.5}, {"fxar", 0.1}, {"fxad", 0.8}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 1.5}, {"l1pwm", 0.4}, {"l1rate", 0.3}, {"aa", 1.0}, {"ar", 2.5}, {"cut", 1500.0}, {"plev", -0.5} } },
            { "Analog Dawn", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o2freq", 0.11}, {"hcut", 90.0}, {"cut", 700.0}, {"res", 0.12}, {"feg", 1.6}, {"fa", 2.5}, {"fd", 3.0}, {"fs", 0.6}, {"aa", 1.8}, {"ad", 2.0}, {"as", 0.9}, {"ar", 3.0}, {"analog", 0.8}, {"plev", 2.0} } },
            { "Velvet Fog", { {"fxa", 2.0}, {"fxam", 0.35}, {"fxar", 0.07}, {"fxad", 0.7}, {"fxb", 3.0}, {"fxbm", 0.4}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 0.6}, {"o2wave", 1.0}, {"o2freq", 0.09}, {"hcut", 150.0}, {"cut", 900.0}, {"res", 0.1}, {"feg", 0.6}, {"fa", 1.5}, {"aa", 1.6}, {"ar", 3.2}, {"plev", 5.1} } },
            { "Frozen Lake", { {"fxb", 3.0}, {"fxbm", 0.5}, {"fxbt", 0.2}, {"fxbf", 0.85}, {"o1wave", 0.0}, {"o2wave", 2.0}, {"o2oct", 2.0}, {"m2", 0.35}, {"pmo2", 0.12}, {"pmshape", 1.0}, {"cut", 4000.0}, {"feg", 0.0}, {"aa", 1.2}, {"ad", 3.0}, {"as", 0.7}, {"ar", 4.5}, {"plev", 0.7} } },
            { "Pulse Clouds", { {"fxa", 1.0}, {"fxam", 0.4}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 2.3}, {"o2wave", 2.3}, {"o2freq", 0.07}, {"l1pwm", 0.45}, {"l1rate", 0.25}, {"cut", 1600.0}, {"res", 0.1}, {"aa", 1.0}, {"ar", 3.0}, {"plev", -2.3} } },
            { "Cathedral", { {"fxb", 3.0}, {"fxbm", 0.6}, {"fxbt", 0.4}, {"fxbf", 0.9}, {"o1oct", -1.0}, {"o2freq", 7.0}, {"m2", 0.6}, {"cut", 1100.0}, {"res", 0.15}, {"feg", 0.5}, {"aa", 2.0}, {"ad", 3.0}, {"as", 0.9}, {"ar", 5.0}, {"plev", 0.0} } },
            { "Nebula", { {"fxb", 3.0}, {"fxbm", 0.5}, {"fxbt", 0.2}, {"fxbf", 0.8}, {"mnoise", 0.25}, {"res", 0.6}, {"cut", 700.0}, {"l1wave", 0.0}, {"l1filt", 0.25}, {"l1rate", 0.08}, {"aa", 2.5}, {"ar", 4.0}, {"feg", 0.5}, {"fa", 2.0}, {"plev", 0.4} } },
            { "Brass Pad", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o2freq", 0.1}, {"cut", 550.0}, {"res", 0.1}, {"feg", 2.2}, {"fa", 0.6}, {"fd", 2.0}, {"fs", 0.5}, {"aa", 0.5}, {"ad", 2.0}, {"as", 0.85}, {"ar", 1.8}, {"plev", -0.1} } },
            { "Wide Choir", { {"fxa", 1.0}, {"fxam", 0.55}, {"fxar", 0.45}, {"fxad", 0.9}, {"fxb", 3.0}, {"fxbm", 0.4}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 1.7}, {"o2wave", 1.4}, {"o2freq", 0.15}, {"hcut", 350.0}, {"hres", 0.25}, {"cut", 2000.0}, {"analog", 1.0}, {"spread", 1.0}, {"aa", 1.4}, {"ar", 3.0}, {"plev", 9.3} } },
            { "Sync Bloom", { {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"sync", 1.0}, {"o2freq", 1.5}, {"m1", 0.2}, {"m2", 0.8}, {"pmfe", 0.3}, {"pmfreq", 1.0}, {"fa", 3.0}, {"fd", 4.0}, {"fs", 0.4}, {"feg", 0.5}, {"cut", 2600.0}, {"aa", 1.5}, {"ar", 3.0}, {"plev", 2.8} } },
            { "Ladder Pad", { {"fxa", 1.0}, {"fxam", 0.25}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"mfb", 0.2}, {"drive", 2.2}, {"slope", 2.0}, {"cut", 800.0}, {"res", 0.35}, {"feg", 1.2}, {"fa", 1.8}, {"fd", 2.5}, {"fs", 0.5}, {"aa", 1.2}, {"ar", 2.5}, {"plev", -1.9} } },
            { "Prophet Sweep", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"pmfe", 0.35}, {"pmlpf", 1.0}, {"cut", 400.0}, {"res", 0.3}, {"fa", 2.5}, {"fd", 3.0}, {"fs", 0.5}, {"feg", 1.5}, {"aa", 1.5}, {"ar", 3.0}, {"plev", 2.8} } },
            { "Tape Pad", { {"fxa", 1.0}, {"fxam", 0.35}, {"fxar", 0.3}, {"fxad", 0.7}, {"fxb", 1.0}, {"fxbm", 0.2}, {"fxbt", 0.45}, {"fxbf", 0.35}, {"l1pitch", 0.1}, {"l1rate", 0.3}, {"o2freq", 0.12}, {"cut", 1300.0}, {"aa", 1.0}, {"ar", 2.5}, {"analog", 0.9}, {"plev", 0.8} } },
            { "Aurora", { {"fxa", 3.0}, {"fxam", 0.3}, {"fxar", 0.05}, {"fxad", 0.7}, {"fxb", 3.0}, {"fxbm", 0.45}, {"fxbt", 0.2}, {"fxbf", 0.8}, {"o2oct", 1.0}, {"o2freq", 0.1}, {"hcut", 300.0}, {"cut", 2400.0}, {"res", 0.15}, {"aa", 2.0}, {"ar", 4.0}, {"plev", 4.6} } },
            { "Soft Saw Pad", { {"fxa", 1.0}, {"fxam", 0.35}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o2freq", 0.13}, {"slope", 2.0}, {"cut", 1800.0}, {"res", 0.05}, {"feg", 0.4}, {"aa", 0.9}, {"ad", 2.0}, {"as", 0.9}, {"ar", 2.2}, {"plev", -3.3} } },
            { "Dark Cave", { {"fxb", 3.0}, {"fxbm", 0.55}, {"fxbt", 0.2}, {"fxbf", 0.85}, {"o1oct", -1.0}, {"o2oct", -1.0}, {"o2freq", 0.08}, {"cut", 260.0}, {"res", 0.3}, {"feg", 1.0}, {"fa", 2.0}, {"aa", 2.0}, {"ar", 4.0}, {"plev", 0.7} } },
            { "Evolving Phase", { {"fxa", 2.0}, {"fxam", 0.55}, {"fxar", 0.05}, {"fxad", 1.0}, {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 2.2}, {"o2wave", 1.2}, {"l1pwm", 0.3}, {"l1rate", 0.15}, {"cut", 1500.0}, {"aa", 1.8}, {"ar", 3.5}, {"plev", 0.1} } },
            { "Hollow Pad", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 2.0}, {"o2wave", 2.0}, {"o2oct", 1.0}, {"m2", 0.6}, {"hcut", 500.0}, {"hres", 0.2}, {"cut", 3000.0}, {"aa", 1.0}, {"ar", 2.5}, {"plev", 4.9} } },
            { "Glacier", { {"fxb", 3.0}, {"fxbm", 0.55}, {"fxbt", 0.2}, {"fxbf", 0.9}, {"o1wave", 0.4}, {"l1wave", 4.0}, {"l1rate", 0.4}, {"l1filt", 0.15}, {"res", 0.35}, {"cut", 1100.0}, {"aa", 2.2}, {"ar", 4.5}, {"plev", 2.2} } },
            { "Sunset Saw", { {"fxa", 1.0}, {"fxam", 0.45}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o2freq", 0.18}, {"spread", 1.0}, {"analog", 0.9}, {"cut", 1500.0}, {"res", 0.1}, {"feg", 0.8}, {"fa", 1.0}, {"aa", 0.8}, {"ar", 2.5}, {"plev", 0.1} } },
            { "Ambient Swell", { {"fxa", 2.0}, {"fxam", 0.3}, {"fxar", 0.06}, {"fxad", 0.6}, {"fxb", 3.0}, {"fxbm", 0.6}, {"fxbt", 0.5}, {"fxbf", 0.9}, {"o1wave", 1.2}, {"o2wave", 0.5}, {"o2freq", 0.07}, {"cut", 900.0}, {"res", 0.2}, {"feg", 1.5}, {"fa", 4.0}, {"fd", 4.0}, {"fs", 0.6}, {"aa", 4.0}, {"ar", 6.0}, {"plev", 5.9} } },
        } },
        { "Keys", {
            { "Hollow Keys", { {"fxb", 2.0}, {"fxbm", 0.15}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 0.0}, {"o2wave", 2.0}, {"o2oct", 1.0}, {"m2", 0.45}, {"cut", 1900.0}, {"res", 0.1}, {"feg", 1.0}, {"fd", 0.9}, {"fs", 0.2}, {"ad", 1.6}, {"as", 0.25}, {"ar", 0.7}, {"slope", 3.0}, {"plev", -0.4} } },
            { "Analog EP", { {"fxa", 1.0}, {"fxam", 0.25}, {"fxar", 0.8}, {"fxad", 0.5}, {"fxb", 2.0}, {"fxbm", 0.15}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 0.0}, {"o2wave", 0.0}, {"o2oct", 1.0}, {"o2freq", 0.05}, {"m2", 0.35}, {"cut", 1600.0}, {"res", 0.1}, {"feg", 1.5}, {"fd", 1.2}, {"fs", 0.3}, {"ad", 2.0}, {"as", 0.2}, {"ar", 0.6}, {"vel", 0.8}, {"plev", 2.4} } },
            { "Clavi", { {"o1wave", 2.7}, {"m2", 0.0}, {"hcut", 300.0}, {"hres", 0.2}, {"cut", 2500.0}, {"res", 0.3}, {"feg", 2.0}, {"fd", 0.2}, {"fs", 0.1}, {"ad", 0.4}, {"as", 0.0}, {"ar", 0.1}, {"vel", 0.9}, {"plev", 5.800000000000001} } },
            { "Poly Organ", { {"fxa", 1.0}, {"fxam", 0.35}, {"fxar", 5.5}, {"fxad", 0.3}, {"o1wave", 2.0}, {"o2wave", 2.0}, {"o2oct", 1.0}, {"m2", 0.6}, {"msub", 0.5}, {"cut", 4000.0}, {"res", 0.0}, {"feg", 0.0}, {"aa", 0.005}, {"ad", 1.0}, {"as", 1.0}, {"ar", 0.08}, {"l1pitch", 0.08}, {"l1rate", 6.0}, {"plev", -7.5} } },
            { "Bell Keys", { {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"pmo2", 0.45}, {"pmfreq", 1.0}, {"o1wave", 0.0}, {"o2wave", 0.0}, {"o2oct", 1.0}, {"o2freq", 4.5}, {"m2", 0.0}, {"ad", 2.5}, {"as", 0.0}, {"ar", 2.0}, {"cut", 5000.0}, {"feg", 0.0}, {"plev", 4.1} } },
            { "Harpsi", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 2.5}, {"o2oct", 1.0}, {"m2", 0.4}, {"hcut", 200.0}, {"cut", 3000.0}, {"res", 0.2}, {"feg", 2.0}, {"fd", 0.25}, {"fs", 0.0}, {"ad", 1.0}, {"as", 0.0}, {"ar", 0.3}, {"plev", 1.9000000000000004} } },
            { "Mellow Tine", { {"fxa", 2.0}, {"fxam", 0.2}, {"fxar", 0.2}, {"fxad", 0.6}, {"fxb", 2.0}, {"fxbm", 0.15}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 0.0}, {"m2", 0.0}, {"pmo2", 0.15}, {"pmfreq", 1.0}, {"o2oct", 2.0}, {"ad", 1.5}, {"as", 0.1}, {"ar", 0.6}, {"vel", 0.9}, {"cut", 3000.0}, {"feg", 0.5}, {"plev", 1.7999999999999998} } },
            { "Stab Keys", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o2freq", 0.1}, {"cut", 900.0}, {"res", 0.3}, {"feg", 3.0}, {"fd", 0.25}, {"fs", 0.1}, {"ad", 0.4}, {"as", 0.3}, {"ar", 0.2}, {"plev", 6.9} } },
            { "Wurly Bite", { {"fxa", 1.0}, {"fxam", 0.2}, {"fxar", 0.6}, {"fxad", 0.5}, {"o1wave", 1.8}, {"m2", 0.4}, {"dist", 0.3}, {"cut", 1400.0}, {"feg", 1.5}, {"fd", 0.6}, {"fs", 0.3}, {"vel", 1.0}, {"ad", 1.5}, {"as", 0.4}, {"ar", 0.3}, {"plev", -3.9} } },
            { "Toy Piano", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 0.0}, {"o2wave", 3.0}, {"o2oct", 2.0}, {"m2", 0.3}, {"ad", 0.8}, {"as", 0.0}, {"ar", 0.5}, {"cut", 5000.0}, {"hcut", 400.0}, {"feg", 0.0}, {"plev", 10.1} } },
            { "Prophet Keys", { {"fxa", 1.0}, {"fxam", 0.25}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 2.0}, {"fxbm", 0.15}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o2wave", 2.0}, {"o2freq", 0.08}, {"cut", 1300.0}, {"res", 0.15}, {"feg", 2.0}, {"fd", 0.8}, {"fs", 0.3}, {"ad", 1.5}, {"as", 0.4}, {"ar", 0.4}, {"plev", 0.3} } },
            { "Funky Clav", { {"fxa", 2.0}, {"fxam", 0.2}, {"fxar", 0.4}, {"fxad", 0.6}, {"o1wave", 2.75}, {"m2", 0.0}, {"hcut", 400.0}, {"hres", 0.3}, {"cut", 1800.0}, {"res", 0.35}, {"feg", 2.5}, {"fd", 0.15}, {"fs", 0.1}, {"ad", 0.35}, {"as", 0.0}, {"ar", 0.08}, {"vel", 1.0}, {"plev", 7.9} } },
            { "Electric Grand", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 0.4}, {"o2wave", 0.0}, {"o2oct", 1.0}, {"m2", 0.3}, {"cut", 2500.0}, {"feg", 1.5}, {"fd", 1.5}, {"fs", 0.2}, {"ad", 3.0}, {"as", 0.0}, {"ar", 0.8}, {"vel", 1.0}, {"kbd", 1.0}, {"plev", 6.5} } },
            { "Vibes", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 5.0}, {"fxad", 0.25}, {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 0.0}, {"m2", 0.0}, {"pmo2", 0.2}, {"pmfreq", 1.0}, {"o2oct", 2.0}, {"cut", 5000.0}, {"feg", 0.0}, {"ad", 2.5}, {"as", 0.0}, {"ar", 1.5}, {"plev", 4.8} } },
            { "Synth Piano", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o2freq", 0.05}, {"cut", 2000.0}, {"res", 0.1}, {"feg", 2.5}, {"fd", 0.6}, {"fs", 0.1}, {"ad", 2.0}, {"as", 0.0}, {"ar", 0.5}, {"kbd", 1.0}, {"vel", 0.9}, {"plev", 1.4} } },
            { "Reed Organ", { {"fxa", 1.0}, {"fxam", 0.2}, {"fxar", 0.6}, {"fxad", 0.5}, {"o1wave", 2.0}, {"o2wave", 2.5}, {"o2oct", 1.0}, {"m2", 0.5}, {"drive", 2.5}, {"cut", 3000.0}, {"feg", 0.0}, {"aa", 0.02}, {"ad", 1.0}, {"as", 1.0}, {"ar", 0.1}, {"plev", -5.2} } },
            { "Digital Bell Keys", { {"fxb", 3.0}, {"fxbm", 0.25}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"pmo2", 0.4}, {"pmfreq", 1.0}, {"o1wave", 0.0}, {"o2wave", 0.0}, {"o2freq", 7.0}, {"m2", 0.0}, {"cut", 6000.0}, {"feg", 0.0}, {"ad", 1.8}, {"as", 0.1}, {"ar", 1.2}, {"plev", 0.2999999999999998} } },
            { "Dusty Keys", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 0.0}, {"o2wave", 0.0}, {"o2oct", 1.0}, {"m2", 0.25}, {"mnoise", 0.05}, {"dist", 0.15}, {"cut", 1500.0}, {"feg", 1.0}, {"fd", 1.0}, {"fs", 0.3}, {"ad", 1.8}, {"as", 0.3}, {"ar", 0.5}, {"plev", 1.2} } },
            { "Poly Stab 80s", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o2freq", 0.1}, {"cut", 1500.0}, {"res", 0.2}, {"feg", 2.5}, {"fd", 0.3}, {"fs", 0.2}, {"ad", 0.6}, {"as", 0.5}, {"ar", 0.25}, {"plev", 5.9} } },
            { "Lofi EP", { {"fxa", 1.0}, {"fxam", 0.35}, {"fxar", 0.5}, {"fxad", 0.5}, {"o1wave", 0.0}, {"o2wave", 0.0}, {"o2oct", 1.0}, {"m2", 0.3}, {"l1pitch", 0.06}, {"l1rate", 0.4}, {"dist", 0.1}, {"cut", 1200.0}, {"feg", 0.8}, {"fd", 1.2}, {"fs", 0.3}, {"ad", 2.0}, {"as", 0.3}, {"ar", 0.6}, {"plev", 2.4} } },
        } },
        { "Brass", {
            { "Brass Section", { {"fxb", 2.0}, {"fxbm", 0.18}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o2freq", 0.09}, {"cut", 640.0}, {"res", 0.12}, {"feg", 2.6}, {"fa", 0.08}, {"fd", 0.7}, {"fs", 0.5}, {"fr", 0.4}, {"aa", 0.045}, {"ad", 0.6}, {"as", 0.85}, {"ar", 0.45}, {"analog", 0.6}, {"vel", 0.65}, {"drive", 2.0}, {"plev", -0.9} } },
            { "Prophet Brass", { {"fxa", 1.0}, {"fxam", 0.2}, {"fxar", 0.6}, {"fxad", 0.5}, {"o2freq", 0.08}, {"cut", 500.0}, {"feg", 3.0}, {"fa", 0.07}, {"fd", 0.9}, {"fs", 0.45}, {"res", 0.15}, {"aa", 0.04}, {"ad", 1.0}, {"as", 0.85}, {"ar", 0.3}, {"analog", 0.7}, {"plev", -0.3} } },
            { "Synth Horns", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 1.3}, {"o2wave", 1.3}, {"o2freq", 0.12}, {"cut", 700.0}, {"res", 0.1}, {"feg", 2.5}, {"fa", 0.12}, {"fd", 1.0}, {"fs", 0.5}, {"l2pitch", 0.2}, {"vel", 0.7}, {"aa", 0.08}, {"ar", 0.4}, {"plev", 8.3} } },
            { "Bright Stab", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"cut", 900.0}, {"res", 0.25}, {"feg", 4.0}, {"fa", 0.005}, {"fd", 0.3}, {"fs", 0.2}, {"ad", 0.4}, {"as", 0.5}, {"ar", 0.2}, {"plev", 4.0} } },
            { "Sync Brass", { {"fxa", 1.0}, {"fxam", 0.2}, {"fxar", 0.6}, {"fxad", 0.5}, {"sync", 1.0}, {"o2freq", 2.0}, {"pmfe", 0.3}, {"pmfreq", 1.0}, {"fa", 0.05}, {"fd", 0.5}, {"fs", 0.3}, {"cut", 2500.0}, {"feg", 0.5}, {"aa", 0.04}, {"ar", 0.3}, {"plev", 1.5} } },
            { "Leap Brass", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o2freq", 0.1}, {"cut", 1100.0}, {"res", 0.1}, {"feg", 2.0}, {"fa", 0.03}, {"fd", 0.5}, {"fs", 0.6}, {"aa", 0.01}, {"ad", 0.5}, {"as", 0.9}, {"ar", 0.25}, {"plev", -0.9} } },
            { "Soft Horns", { {"fxb", 3.0}, {"fxbm", 0.25}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 1.5}, {"cut", 600.0}, {"feg", 1.8}, {"fa", 0.2}, {"fd", 1.2}, {"fs", 0.5}, {"aa", 0.15}, {"ar", 0.6}, {"plev", 4.4} } },
            { "Low Brass", { {"o1oct", -1.0}, {"o2oct", -1.0}, {"cut", 400.0}, {"feg", 2.0}, {"fa", 0.08}, {"fd", 0.6}, {"fs", 0.5}, {"aa", 0.06}, {"ar", 0.2}, {"mode", 1.0}, {"plev", -0.6} } },
            { "Fanfare", { {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"mode", 2.0}, {"udet", 0.12}, {"cut", 1200.0}, {"feg", 2.5}, {"fa", 0.04}, {"fd", 0.6}, {"fs", 0.5}, {"aa", 0.03}, {"ar", 0.4}, {"plev", 3.7} } },
            { "Brass Swell", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"fa", 1.5}, {"fd", 2.0}, {"feg", 3.0}, {"fs", 0.6}, {"cut", 400.0}, {"aa", 1.0}, {"ad", 2.0}, {"as", 0.9}, {"ar", 0.8}, {"plev", -0.9} } },
        } },
        { "Strings", {
            { "String Machine", { {"fxa", 1.0}, {"fxam", 0.4}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o2freq", 0.16}, {"l1rate", 5.4}, {"l1pitch", 0.12}, {"aa", 0.4}, {"ad", 0.5}, {"as", 0.9}, {"ar", 1.3}, {"cut", 2400.0}, {"res", 0.06}, {"feg", 0.6}, {"slope", 2.0}, {"analog", 0.7}, {"plev", -2.7} } },
            { "Ensemble", { {"fxa", 1.0}, {"fxam", 0.6}, {"fxar", 0.5}, {"fxad", 0.9}, {"fxb", 3.0}, {"fxbm", 0.25}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o2oct", 1.0}, {"o2freq", 0.1}, {"hcut", 250.0}, {"cut", 3500.0}, {"res", 0.0}, {"feg", 0.0}, {"aa", 0.3}, {"ar", 1.2}, {"plev", 2.8} } },
            { "Prophet Strings", { {"fxa", 1.0}, {"fxam", 0.35}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o2freq", 0.14}, {"cut", 2000.0}, {"res", 0.05}, {"feg", 0.5}, {"aa", 0.5}, {"ad", 1.0}, {"as", 0.9}, {"ar", 1.5}, {"l1pitch", 0.1}, {"l1rate", 5.0}, {"analog", 0.8}, {"plev", -2.2} } },
            { "Cello Section", { {"fxb", 3.0}, {"fxbm", 0.25}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1oct", -1.0}, {"o2freq", 0.1}, {"cut", 1400.0}, {"res", 0.1}, {"feg", 0.8}, {"fa", 0.3}, {"aa", 0.25}, {"ar", 0.8}, {"l1pitch", 0.1}, {"l1rate", 5.5}, {"plev", 0.2} } },
            { "Pizzicato", { {"fxb", 2.0}, {"fxbm", 0.25}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"cut", 1800.0}, {"res", 0.2}, {"feg", 2.0}, {"fd", 0.15}, {"fs", 0.0}, {"ad", 0.3}, {"as", 0.0}, {"ar", 0.25}, {"plev", 3.0} } },
            { "Slow Strings", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.4}, {"fxbt", 0.2}, {"fxbf", 0.75}, {"o2freq", 0.12}, {"cut", 1600.0}, {"feg", 0.5}, {"aa", 2.0}, {"ar", 3.0}, {"plev", 1.1} } },
            { "High Strings", { {"fxa", 1.0}, {"fxam", 0.45}, {"fxar", 0.6}, {"fxad", 0.5}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1oct", 1.0}, {"o2oct", 1.0}, {"o2freq", 0.1}, {"hcut", 400.0}, {"cut", 5000.0}, {"feg", 0.0}, {"aa", 0.4}, {"ar", 1.2}, {"plev", 6.7} } },
            { "Dark Strings", { {"fxa", 2.0}, {"fxam", 0.25}, {"fxar", 0.08}, {"fxad", 0.6}, {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"cut", 700.0}, {"res", 0.15}, {"feg", 0.5}, {"aa", 0.6}, {"ar", 1.5}, {"plev", 2.4} } },
            { "PWM Strings", { {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 2.4}, {"o2wave", 2.4}, {"l1pwm", 0.35}, {"l1rate", 0.5}, {"o2freq", 0.08}, {"aa", 0.4}, {"ar", 1.2}, {"cut", 2500.0}, {"feg", 0.3}, {"plev", -2.5} } },
            { "Orchestral Swell", { {"fxb", 3.0}, {"fxbm", 0.4}, {"fxbt", 0.2}, {"fxbf", 0.7}, {"fa", 2.0}, {"fd", 2.0}, {"fs", 0.6}, {"feg", 2.0}, {"cut", 500.0}, {"aa", 1.8}, {"ad", 2.0}, {"as", 0.9}, {"ar", 2.0}, {"plev", -0.3} } },
        } },
        { "Pluck", {
            { "Res Pluck", { {"fxb", 1.0}, {"fxbm", 0.18}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"o1wave", 2.45}, {"m2", 0.0}, {"cut", 260.0}, {"res", 0.72}, {"feg", 4.8}, {"fa", 0.001}, {"fd", 0.22}, {"fs", 0.0}, {"fr", 0.3}, {"ad", 0.9}, {"as", 0.0}, {"ar", 0.6}, {"kbd", 1.0}, {"plev", -2.4} } },
            { "Harp Pluck", { {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 0.0}, {"o2oct", 1.0}, {"m2", 0.3}, {"cut", 1200.0}, {"res", 0.4}, {"feg", 3.5}, {"fd", 0.25}, {"fs", 0.0}, {"ad", 1.2}, {"as", 0.0}, {"ar", 1.0}, {"plev", 2.8} } },
            { "Marimba", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 0.0}, {"m2", 0.0}, {"pmo2", 0.25}, {"pmfreq", 1.0}, {"o2oct", 2.0}, {"ad", 0.4}, {"as", 0.0}, {"ar", 0.35}, {"cut", 3000.0}, {"feg", 0.0}, {"hcut", 150.0}, {"plev", 7.0} } },
            { "Plucked String", { {"fxb", 1.0}, {"fxbm", 0.2}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"o1wave", 2.6}, {"cut", 1500.0}, {"res", 0.3}, {"feg", 3.0}, {"fd", 0.2}, {"fs", 0.0}, {"ad", 1.0}, {"as", 0.0}, {"ar", 0.5}, {"plev", -2.2} } },
            { "Bubble Pluck", { {"fxb", 1.0}, {"fxbm", 0.3}, {"fxbt", 0.25}, {"fxbf", 0.4}, {"res", 0.8}, {"cut", 400.0}, {"feg", 4.0}, {"fd", 0.12}, {"fs", 0.0}, {"ad", 0.3}, {"as", 0.0}, {"ar", 0.3}, {"plev", 1.7000000000000002} } },
            { "Glass Pluck", { {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"pmo2", 0.4}, {"pmfreq", 1.0}, {"o1wave", 0.0}, {"o2wave", 0.0}, {"o2oct", 1.0}, {"o2freq", 7.0}, {"m2", 0.0}, {"ad", 0.9}, {"as", 0.0}, {"ar", 0.8}, {"cut", 6000.0}, {"feg", 0.0}, {"plev", 1.7000000000000002} } },
            { "Short Synth", { {"cut", 600.0}, {"res", 0.3}, {"feg", 3.0}, {"fd", 0.1}, {"fs", 0.0}, {"ad", 0.2}, {"as", 0.0}, {"ar", 0.15}, {"plev", 3.5} } },
            { "Kalimba", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"o1wave", 0.0}, {"m2", 0.0}, {"pmo2", 0.3}, {"pmfreq", 1.0}, {"o2oct", 1.0}, {"o2freq", 5.0}, {"ad", 0.7}, {"as", 0.0}, {"ar", 0.6}, {"hcut", 200.0}, {"cut", 4000.0}, {"feg", 0.0}, {"plev", 6.9} } },
            { "Ping", { {"fxb", 1.0}, {"fxbm", 0.25}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"o1wave", 0.0}, {"m1", 0.3}, {"m2", 0.0}, {"res", 0.9}, {"cut", 1200.0}, {"feg", 3.0}, {"fd", 0.08}, {"fs", 0.0}, {"ad", 0.5}, {"as", 0.0}, {"ar", 0.4}, {"plev", 1.1} } },
            { "Mallet Delay", { {"fxb", 1.0}, {"fxbm", 0.35}, {"fxbt", 0.375}, {"fxbf", 0.45}, {"o1wave", 0.0}, {"o2wave", 2.0}, {"o2oct", 1.0}, {"m2", 0.4}, {"cut", 2500.0}, {"feg", 2.0}, {"fd", 0.2}, {"fs", 0.0}, {"ad", 0.6}, {"as", 0.0}, {"ar", 0.4}, {"plev", 0.5} } },
        } },
        { "Arp", {
            { "Arp Classic", { {"fxb", 1.0}, {"fxbm", 0.25}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"arp", 1.0}, {"arpm", 0.0}, {"arpo", 2.0}, {"arpr", 3.0}, {"tempo", 120.0}, {"cut", 900.0}, {"res", 0.4}, {"feg", 3.0}, {"fd", 0.15}, {"fs", 0.1}, {"ad", 0.3}, {"as", 0.2}, {"ar", 0.15}, {"plev", 6.300000000000001} } },
            { "Up Down Glass", { {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"arp", 1.0}, {"arpm", 2.0}, {"arpo", 3.0}, {"arpr", 3.0}, {"tempo", 112.0}, {"o1wave", 0.0}, {"m2", 0.0}, {"pmo2", 0.3}, {"pmfreq", 1.0}, {"o2oct", 1.0}, {"ad", 0.5}, {"as", 0.0}, {"ar", 0.3}, {"cut", 5000.0}, {"feg", 0.0}, {"plev", 7.699999999999999} } },
            { "Random Bleeps", { {"fxb", 1.0}, {"fxbm", 0.3}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"arp", 1.0}, {"arpm", 3.0}, {"arpo", 2.0}, {"arpr", 4.0}, {"tempo", 110.0}, {"o1wave", 2.5}, {"m2", 0.0}, {"res", 0.6}, {"cut", 1500.0}, {"feg", 2.0}, {"fd", 0.1}, {"fs", 0.0}, {"ad", 0.2}, {"as", 0.0}, {"ar", 0.1}, {"plev", 7.199999999999999} } },
            { "Bass Arp", { {"arp", 1.0}, {"arpm", 0.0}, {"arpo", 1.0}, {"arpr", 3.0}, {"tempo", 124.0}, {"mode", 1.0}, {"cut", 300.0}, {"res", 0.5}, {"feg", 3.0}, {"fd", 0.12}, {"fs", 0.05}, {"msub", 0.6}, {"ad", 0.3}, {"as", 0.5}, {"ar", 0.08}, {"plev", 1.7} } },
            { "Triplet Pluck", { {"fxb", 1.0}, {"fxbm", 0.3}, {"fxbt", 0.25}, {"fxbf", 0.45}, {"arp", 1.0}, {"arpm", 2.0}, {"arpo", 2.0}, {"arpr", 4.0}, {"tempo", 100.0}, {"cut", 1100.0}, {"feg", 2.5}, {"fd", 0.12}, {"fs", 0.0}, {"ad", 0.3}, {"as", 0.0}, {"ar", 0.2}, {"plev", 3.4000000000000004} } },
            { "Latch Sequence", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"arp", 1.0}, {"arpl", 1.0}, {"arpm", 4.0}, {"arpo", 1.0}, {"arpr", 3.0}, {"tempo", 100.0}, {"cut", 700.0}, {"res", 0.5}, {"feg", 3.0}, {"fd", 0.2}, {"fs", 0.1}, {"ad", 0.4}, {"as", 0.3}, {"ar", 0.2}, {"plev", 10.6} } },
            { "Octave Jumper", { {"fxa", 1.0}, {"fxam", 0.3}, {"fxar", 0.6}, {"fxad", 0.5}, {"arp", 1.0}, {"arpm", 0.0}, {"arpo", 4.0}, {"arpr", 2.0}, {"tempo", 110.0}, {"cut", 2000.0}, {"res", 0.3}, {"feg", 1.0}, {"fd", 0.2}, {"fs", 0.3}, {"ad", 0.3}, {"as", 0.5}, {"ar", 0.15}, {"plev", 9.8} } },
            { "Downward Spiral", { {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"arp", 1.0}, {"arpm", 1.0}, {"arpo", 3.0}, {"arpr", 5.0}, {"tempo", 90.0}, {"o1wave", 0.0}, {"m2", 0.3}, {"cut", 2500.0}, {"feg", 1.0}, {"fd", 0.1}, {"fs", 0.2}, {"ad", 0.2}, {"as", 0.3}, {"ar", 0.2}, {"plev", 9.5} } },
            { "Arp Pad", { {"fxb", 3.0}, {"fxbm", 0.4}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"arp", 1.0}, {"arpm", 0.0}, {"arpo", 2.0}, {"arpr", 1.0}, {"tempo", 96.0}, {"aa", 0.2}, {"ad", 1.0}, {"as", 0.8}, {"ar", 0.8}, {"cut", 1000.0}, {"feg", 1.5}, {"fd", 0.5}, {"fs", 0.5}, {"plev", 7.1} } },
            { "Acid Arp", { {"fxb", 1.0}, {"fxbm", 0.2}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"arp", 1.0}, {"arpm", 2.0}, {"arpo", 2.0}, {"arpr", 3.0}, {"tempo", 128.0}, {"mode", 1.0}, {"res", 0.8}, {"cut", 400.0}, {"feg", 4.0}, {"fd", 0.15}, {"fs", 0.05}, {"drive", 5.0}, {"ad", 0.3}, {"as", 0.6}, {"ar", 0.08}, {"plev", -2.6} } },
        } },
        { "Poly Mod", {
            { "Poly Mod Bells", { {"fxb", 3.0}, {"fxbm", 0.35}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"pmo2", 0.5}, {"pmfreq", 1.0}, {"o1wave", 0.0}, {"o2wave", 0.0}, {"o2oct", 1.0}, {"o2freq", 6.9}, {"m2", 0.0}, {"ad", 2.0}, {"as", 0.0}, {"ar", 1.5}, {"cut", 6000.0}, {"feg", 0.0}, {"plev", 4.9} } },
            { "Laser Drop", { {"fxb", 1.0}, {"fxbm", 0.2}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"pmfe", 0.8}, {"pmfreq", 1.0}, {"fd", 0.3}, {"fs", 0.0}, {"mode", 1.0}, {"cut", 3000.0}, {"feg", 0.0}, {"res", 0.2}, {"plev", -0.3} } },
            { "Growl Shape", { {"pmo2", 0.3}, {"pmshape", 1.0}, {"o2oct", -1.0}, {"o2wave", 0.0}, {"m2", 0.2}, {"cut", 1500.0}, {"res", 0.25}, {"feg", 1.0}, {"fd", 0.4}, {"fs", 0.5}, {"plev", 3.8} } },
            { "Metal Keys", { {"fxa", 2.0}, {"fxam", 0.3}, {"fxar", 0.2}, {"fxad", 0.6}, {"pmo2", 0.45}, {"pmfreq", 1.0}, {"pmlpf", 1.0}, {"o2freq", 3.3}, {"m2", 0.2}, {"ad", 1.0}, {"as", 0.2}, {"ar", 0.5}, {"cut", 2000.0}, {"feg", 1.0}, {"fd", 0.6}, {"fs", 0.3}, {"plev", 0.6000000000000001} } },
            { "Formant Talk", { {"pmo2", 0.35}, {"pmlpf", 1.0}, {"res", 0.7}, {"cut", 800.0}, {"o2wave", 0.0}, {"o2oct", -1.0}, {"m2", 0.3}, {"mode", 1.0}, {"gon", 1.0}, {"glide", 0.08}, {"feg", 0.5}, {"plev", 2.9} } },
            { "HPF Snap", { {"fxb", 2.0}, {"fxbm", 0.2}, {"fxbt", 0.1}, {"fxbf", 0.4}, {"pmfe", 0.5}, {"pmhpf", 1.0}, {"hcut", 100.0}, {"hres", 0.6}, {"fd", 0.15}, {"fs", 0.0}, {"cut", 3000.0}, {"feg", 0.0}, {"ad", 0.8}, {"as", 0.4}, {"plev", 4.0} } },
            { "Sync Sweep Keys", { {"fxa", 1.0}, {"fxam", 0.25}, {"fxar", 0.6}, {"fxad", 0.5}, {"sync", 1.0}, {"pmfe", 0.45}, {"pmfreq", 1.0}, {"fd", 0.6}, {"fs", 0.2}, {"o2freq", 1.0}, {"m1", 0.0}, {"m2", 1.0}, {"cut", 3500.0}, {"feg", 0.5}, {"plev", 3.5} } },
            { "Low Freq Wobble", { {"o2lo", 1.0}, {"o2kt", 0.0}, {"o2wave", 0.0}, {"o2freq", 0.0}, {"o2oct", 1.0}, {"m2", 0.0}, {"pmo2", 0.4}, {"pmlpf", 1.0}, {"res", 0.4}, {"cut", 900.0}, {"feg", 0.5}, {"plev", 4.6} } },
            { "Clang", { {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"pmo2", 0.7}, {"pmfreq", 1.0}, {"pmshape", 1.0}, {"o2freq", 6.5}, {"m2", 0.1}, {"ad", 1.2}, {"as", 0.0}, {"ar", 1.0}, {"hcut", 300.0}, {"cut", 5000.0}, {"feg", 0.0}, {"plev", 7.1} } },
            { "FM Bass Keys", { {"pmo2", 0.3}, {"pmfreq", 1.0}, {"o2freq", 0.0}, {"o2wave", 0.0}, {"m2", 0.0}, {"fd", 0.3}, {"feg", 2.0}, {"cut", 600.0}, {"fs", 0.2}, {"ad", 0.8}, {"as", 0.5}, {"plev", 4.5} } },
        } },
        { "Atmos", {
            { "S&H Bubbles", { {"fxb", 1.0}, {"fxbm", 0.25}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"o1wave", 2.0}, {"m2", 0.5}, {"l1wave", 4.0}, {"l1rate", 7.0}, {"l1filt", 0.65}, {"res", 0.78}, {"cut", 900.0}, {"feg", 0.8}, {"ar", 0.8}, {"plev", -1.5} } },
            { "Wind", { {"fxb", 3.0}, {"fxbm", 0.5}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"mnoise", 1.0}, {"m1", 0.0}, {"m2", 0.0}, {"cut", 900.0}, {"res", 0.7}, {"l1filt", 0.4}, {"l1rate", 0.1}, {"aa", 2.0}, {"ar", 3.0}, {"hcut", 200.0}, {"feg", 0.0}, {"plev", 10.3} } },
            { "Space Drone", { {"fxa", 2.0}, {"fxam", 0.4}, {"fxar", 0.07}, {"fxad", 0.6}, {"fxb", 3.0}, {"fxbm", 0.5}, {"fxbt", 0.2}, {"fxbf", 0.9}, {"o1oct", -1.0}, {"o2freq", 7.0}, {"cut", 600.0}, {"res", 0.5}, {"l1filt", 0.25}, {"l1rate", 0.05}, {"aa", 3.0}, {"ar", 5.0}, {"feg", 0.5}, {"plev", 1.7} } },
            { "Laser", { {"fxb", 1.0}, {"fxbm", 0.3}, {"fxbt", 0.375}, {"fxbf", 0.4}, {"pmfe", 0.9}, {"pmfreq", 1.0}, {"fd", 0.25}, {"fs", 0.0}, {"mode", 1.0}, {"res", 0.3}, {"cut", 4000.0}, {"feg", 0.0}, {"plev", 1.0} } },
            { "Sci-Fi Sweep", { {"fxb", 1.0}, {"fxbm", 0.35}, {"fxbt", 0.4}, {"fxbf", 0.6}, {"res", 0.9}, {"cut", 200.0}, {"feg", 5.0}, {"fa", 2.0}, {"fd", 3.0}, {"fs", 0.3}, {"aa", 1.0}, {"ar", 3.0}, {"plev", -1.6} } },
            { "Ring Bells", { {"fxb", 3.0}, {"fxbm", 0.5}, {"fxbt", 0.2}, {"fxbf", 0.8}, {"pmo2", 0.55}, {"pmfreq", 1.0}, {"o1wave", 0.0}, {"o2wave", 0.0}, {"o2freq", 3.86}, {"m2", 0.0}, {"ad", 4.0}, {"as", 0.0}, {"ar", 4.0}, {"cut", 6000.0}, {"feg", 0.0}, {"plev", 4.5} } },
            { "Haunted", { {"fxa", 3.0}, {"fxam", 0.4}, {"fxar", 0.15}, {"fxad", 0.6}, {"fxb", 3.0}, {"fxbm", 0.45}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o1wave", 0.0}, {"m2", 0.3}, {"l1pitch", 0.2}, {"l1rate", 0.3}, {"hcut", 300.0}, {"aa", 1.5}, {"ar", 3.0}, {"cut", 2000.0}, {"feg", 0.0}, {"plev", 10.8} } },
            { "Noise Sweep", { {"fxa", 2.0}, {"fxam", 0.4}, {"fxar", 0.2}, {"fxad", 0.6}, {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"mnoise", 1.0}, {"m1", 0.0}, {"m2", 0.0}, {"cut", 200.0}, {"feg", 5.0}, {"fa", 3.0}, {"fd", 3.0}, {"fs", 0.3}, {"res", 0.6}, {"aa", 2.0}, {"ar", 3.0}, {"plev", 9.0} } },
            { "Feedback Howl", { {"fxb", 3.0}, {"fxbm", 0.3}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"mfb", 1.0}, {"drive", 8.0}, {"res", 0.6}, {"cut", 800.0}, {"l1filt", 0.2}, {"l1rate", 0.2}, {"feg", 0.5}, {"plev", -3.2} } },
            { "Drone Machine", { {"fxb", 3.0}, {"fxbm", 0.4}, {"fxbt", 0.2}, {"fxbf", 0.6}, {"o2lo", 1.0}, {"o2kt", 0.0}, {"pmo2", 0.3}, {"pmlpf", 1.0}, {"mode", 2.0}, {"udet", 0.2}, {"cut", 500.0}, {"res", 0.5}, {"aa", 2.0}, {"ar", 4.0}, {"dist", 0.3}, {"feg", 0.5}, {"plev", -0.7} } },
        } },
    };
    return L;
}
inline int numPresets() { int n = 0; for (auto& c : library()) n += (int) c.presets.size(); return n; }
inline const Preset& presetAt(int i, int* cat = nullptr, int* slot = nullptr) {
    for (int c = 0; c < (int) library().size(); ++c) {
        const int n = (int) library()[(size_t) c].presets.size();
        if (i < n) { if (cat) *cat = c; if (slot) *slot = i; return library()[(size_t) c].presets[(size_t) i]; }
        i -= n;
    }
    return library()[0].presets[0];
}
inline void defaultValues(double* out) { for (auto& d : params()) out[d.index] = d.def; }
inline void presetValues(int i, double* out) {
    defaultValues(out);
    for (auto& kv : presetAt(i).v)
        for (auto& d : params()) if (std::string(kv.first) == d.id) out[d.index] = kv.second;
}

} // namespace kaskade
