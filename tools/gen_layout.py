# Erzeugt Source/Layout.h aus art/out/spec.json (nach jedem Lauf von art/render.py ausführen).
import json, os
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
d = json.load(open(os.path.join(R, 'art/out/spec.json')))
o = ['// Automatisch erzeugt aus art/spec.py – Frontplatten-Layout in logischen Pixeln (1240 x 820)', '#pragma once', 'namespace kaskade::layout {',
     f"constexpr int W = {d['W']}, H = {d['H']}, LED_DY = {d['LED_DY']}, LOW_NOTE = {d['LOW_NOTE']}, NUM_KEYS = {d['NUM_KEYS']}, WHITES = {d['WHITES']};",
     'struct Knob { const char* id; float x, y; char size; };', 'struct Sel { const char* id; float x, y; int n; };', 'struct Tog { const char* id; float x, y; };', 'struct Rect { float x, y, w, h; };',
     "inline float knobSize(char s) { return s == 'L' ? %d : s == 'M' ? %d : s == 'S' ? %d : %d; }" % (d['KS']['L'], d['KS']['M'], d['KS']['S'], d['KS']['X']),
     'constexpr Knob knobs[] = {' + ', '.join('{"%s", %s, %s, \'%s\'}' % (k['id'], k['x'], k['y'], k['s']) for k in d['knobs']) + '};',
     'constexpr Sel sels[] = {' + ', '.join('{"%s", %s, %s, %d}' % (k['id'], k['x'], k['y'], k['n']) for k in d['sels']) + '};',
     'constexpr Tog togs[] = {' + ', '.join('{"%s", %s, %s}' % (k['id'], k['x'], k['y']) for k in d['togs']) + '};',
     'constexpr float targets[][2] = {' + ', '.join('{%s, %s}' % (x, y) for x, y in d['targets']) + '};',
     'constexpr float TBW = %s, TBH = %s, TGT_LED_Y = %s;' % (*d['TB'], d['TGT_LED_Y']),
     'constexpr Rect browser { %s, %s, %s, %s };' % tuple(d['browser']),
     'constexpr float PBW = %s, PBH = %s;' % tuple(d['PB']),
     'constexpr Rect lcd { %s, %s, %s, %s };' % tuple(d['lcd']), 'constexpr Rect keys { %s, %s, %s, %s };' % tuple(d['keys'])]
for k, v in d['buttons'].items(): o.append('constexpr Rect btn_%s { %s, %s, %s, %s }; // Mitte x/y, Breite, Höhe' % (k, *v))
for k, v in d['wheels'].items(): o.append('constexpr Rect %s { %s, %s, %s, %s };' % (k, *v))
o.append('}')
open(os.path.join(R, 'Source/Layout.h'), 'w').write('\n'.join(o) + '\n')
print('Layout.h geschrieben')
