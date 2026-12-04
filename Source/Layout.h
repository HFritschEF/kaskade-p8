// Automatisch erzeugt aus art/spec.py – Frontplatten-Layout in logischen Pixeln (1240 x 820)
#pragma once
namespace kaskade::layout {
constexpr int W = 1760, H = 820, LED_DY = 13, LOW_NOTE = 36, NUM_KEYS = 49, WHITES = 29;
struct Knob { const char* id; float x, y; char size; };
struct Sel { const char* id; float x, y; int n; };
struct Tog { const char* id; float x, y; };
struct Rect { float x, y, w, h; };
inline float knobSize(char s) { return s == 'L' ? 104 : s == 'M' ? 50 : s == 'S' ? 38 : 34; }
constexpr Knob knobs[] = {{"udet", 100, 528, 'S'}, {"analog", 175, 528, 'S'}, {"vel", 250, 528, 'S'}, {"l1rate", 420, 145, 'M'}, {"l1pitch", 505, 145, 'S'}, {"l1filt", 420, 262, 'S'}, {"l1pwm", 505, 262, 'S'}, {"l2rate", 420, 397, 'M'}, {"l2pitch", 505, 397, 'S'}, {"l2filt", 420, 514, 'S'}, {"l2pwm", 505, 514, 'S'}, {"o1wave", 730, 138, 'M'}, {"o2freq", 690, 252, 'M'}, {"o2wave", 765, 252, 'M'}, {"m1", 860, 124, 'X'}, {"msub", 860, 190, 'X'}, {"m2", 860, 256, 'X'}, {"mnoise", 860, 322, 'X'}, {"mfb", 860, 388, 'X'}, {"cut", 1050, 168, 'L'}, {"res", 960, 300, 'M'}, {"drive", 1035, 300, 'M'}, {"kbd", 985, 392, 'S'}, {"feg", 1085, 392, 'S'}, {"fa", 610, 500, 'S'}, {"fd", 670, 500, 'S'}, {"fs", 730, 500, 'S'}, {"fr", 790, 500, 'S'}, {"aa", 870, 500, 'S'}, {"ad", 930, 500, 'S'}, {"as", 990, 500, 'S'}, {"ar", 1050, 500, 'S'}, {"vol", 1137, 497, 'M'}, {"pmfe", 1240, 132, 'S'}, {"pmo2", 1240, 214, 'S'}, {"hcut", 1500, 145, 'M'}, {"hres", 1580, 145, 'S'}, {"henv", 1655, 145, 'S'}, {"fxam", 1310, 330, 'S'}, {"fxar", 1365, 330, 'S'}, {"fxad", 1420, 330, 'S'}, {"fxbm", 1565, 330, 'S'}, {"fxbt", 1620, 330, 'S'}, {"fxbf", 1675, 330, 'S'}, {"dist", 1310, 404, 'S'}, {"spread", 1420, 404, 'S'}, {"tempo", 1555, 510, 'S'}, {"glide", 1680, 535, 'S'}};
constexpr Sel sels[] = {{"mode", 76, 455, 4}, {"mvoices", 76, 350, 3}, {"os", 150, 455, 3}, {"bendr", 222, 455, 3}, {"l1wave", 328, 190, 5}, {"l2wave", 328, 442, 5}, {"o1oct", 597, 140, 4}, {"o2oct", 597, 255, 4}, {"slope", 1095, 300, 4}, {"hkbd", 1490, 228, 3}, {"fxa", 1215, 335, 4}, {"fxb", 1470, 335, 4}, {"arpm", 1300, 515, 5}, {"arpo", 1390, 515, 4}, {"arpr", 1460, 509, 6}};
constexpr Tog togs[] = {{"sync", 598, 388}, {"o2lo", 598, 421}, {"o2kt", 700, 388}, {"pmfreq", 1320, 125}, {"pmshape", 1320, 160}, {"pmlpf", 1320, 195}, {"pmhpf", 1320, 230}, {"arp", 1218, 492}, {"arpl", 1218, 535}, {"gon", 1625, 492}};
constexpr float targets[][2] = {{85, 310}, {115, 310}, {145, 310}, {175, 310}, {205, 310}, {235, 310}, {265, 310}};
constexpr float TBW = 27, TBH = 24, TGT_LED_Y = 291;
constexpr Rect browser { 303, 74, 1414, 503 };
constexpr float PBW = 38, PBH = 28;
constexpr Rect lcd { 62, 88, 226, 140 };
constexpr Rect keys { 195, 614, 1505, 178 };
constexpr Rect btn_prev { 84, 268, 38, 28 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_next { 128, 268, 38, 28 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_browse { 219, 268, 100, 24 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_copy { 145, 350, 52, 24 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_paste { 203, 350, 52, 24 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_store { 260, 350, 52, 24 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_oup { 162, 655, 38, 30 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_odn { 162, 742, 38, 30 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_panic { 1590, 44, 74, 30 }; // Mitte x/y, Breite, Höhe
constexpr Rect btn_pow { 1672, 44, 78, 30 }; // Mitte x/y, Breite, Höhe
constexpr Rect wb { 62, 622, 32, 152 };
constexpr Rect wm { 104, 622, 32, 152 };
}
