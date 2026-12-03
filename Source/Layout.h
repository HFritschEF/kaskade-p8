// Automatisch erzeugt aus art/spec.py – Frontplatten-Layout in logischen Pixeln (1240 x 820)
#pragma once
namespace kaskade::layout {
constexpr int W = 1240, H = 820, LED_DY = 13, LOW_NOTE = 41, NUM_KEYS = 37, WHITES = 22;
struct Knob { const char* id; float x, y; char size; };
struct Sel { const char* id; float x, y; int n; };
struct Tog { const char* id; float x, y; };
struct Rect { float x, y, w, h; };
inline float knobSize(char s) { return s == 'L' ? 104 : s == 'M' ? 50 : s == 'S' ? 38 : 34; }
constexpr Knob knobs[] = {{"udet", 100, 528, 'S'}, {"analog", 175, 528, 'S'}, {"vel", 250, 528, 'S'}, {"l1rate", 420, 145, 'M'}, {"l1pitch", 505, 145, 'S'}, {"l1filt", 420, 262, 'S'}, {"l1pwm", 505, 262, 'S'}, {"l2rate", 420, 397, 'M'}, {"l2pitch", 505, 397, 'S'}, {"l2filt", 420, 514, 'S'}, {"l2pwm", 505, 514, 'S'}, {"o1wave", 730, 138, 'M'}, {"o2freq", 690, 252, 'M'}, {"o2wave", 765, 252, 'M'}, {"glide", 745, 404, 'S'}, {"m1", 860, 124, 'X'}, {"msub", 860, 190, 'X'}, {"m2", 860, 256, 'X'}, {"mnoise", 860, 322, 'X'}, {"mfb", 860, 388, 'X'}, {"cut", 1050, 168, 'L'}, {"res", 960, 300, 'M'}, {"drive", 1035, 300, 'M'}, {"kbd", 985, 392, 'S'}, {"feg", 1085, 392, 'S'}, {"fa", 610, 500, 'S'}, {"fd", 670, 500, 'S'}, {"fs", 730, 500, 'S'}, {"fr", 790, 500, 'S'}, {"aa", 870, 500, 'S'}, {"ad", 930, 500, 'S'}, {"as", 990, 500, 'S'}, {"ar", 1050, 500, 'S'}, {"vol", 1137, 497, 'M'}};
constexpr Sel sels[] = {{"mode", 76, 455, 3}, {"os", 150, 455, 3}, {"bendr", 222, 455, 3}, {"l1wave", 328, 190, 5}, {"l2wave", 328, 442, 5}, {"o1oct", 597, 140, 4}, {"o2oct", 597, 255, 4}, {"slope", 1095, 300, 4}};
constexpr Tog togs[] = {{"sync", 690, 330}, {"gon", 600, 404}};
constexpr float presets[][2] = {{89, 276}, {146, 276}, {203, 276}, {260, 276}, {89, 314}, {146, 314}, {203, 314}, {260, 314}, {89, 352}, {146, 352}, {203, 352}, {260, 352}};
constexpr float PBW = 48, PBH = 30;
constexpr Rect lcd { 62, 88, 226, 140 };
constexpr Rect keys { 195, 614, 985, 178 };
constexpr Rect btn_store { 117, 384, 106, 24 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_fact { 232, 384, 106, 24 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_oup { 162, 655, 38, 30 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_odn { 162, 742, 38, 30 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_panic { 1065, 44, 74, 30 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_pow { 1148, 44, 78, 30 }; // Mitte x/y, Breite, Höhe
constexpr Rect wb { 62, 622, 32, 152 };
constexpr Rect wm { 104, 622, 32, 152 };
}
