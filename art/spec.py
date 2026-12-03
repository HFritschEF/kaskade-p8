# Gemeinsames Frontplatten-Layout (logische Pixel, 1240 x 820).
# Wird von render.py (Grafiken), der Web-Version und dem Plugin genutzt.
import json

W, H = 1240, 820
KS = {'L': 104, 'M': 50, 'S': 38, 'X': 34}   # Knopfdurchmesser

sections = [  # x, y, w, h, Titel
    (60, 242, 230, 160, 'Presets'), (60, 414, 230, 159, 'Voice'),
    (305, 88, 255, 240, 'Mod 1 · LFO'), (305, 340, 255, 233, 'Mod 2 · Wheel'),
    (575, 88, 225, 105, 'Oscillator 1'), (575, 203, 225, 157, 'Oscillator 2'), (575, 370, 225, 68, 'Glide'),
    (815, 88, 90, 350, 'Mixer'), (920, 88, 260, 350, 'Filter'),
    (575, 450, 250, 123, 'Filter EG'), (835, 450, 250, 123, 'Amp EG'), (1095, 450, 85, 123, 'Output'),
]

# Bedienelemente: id, Typ, x, y, Größe/Optionen, Beschriftung, Beschriftungsposition
knobs = [
    ('udet', 100, 528, 'S', 'Uni detune'), ('analog', 175, 528, 'S', 'Drift'), ('vel', 250, 528, 'S', 'Velocity'),
    ('l1rate', 420, 145, 'M', 'Rate'), ('l1pitch', 505, 145, 'S', 'Pitch'), ('l1filt', 420, 262, 'S', 'Filter'), ('l1pwm', 505, 262, 'S', 'Wave'),
    ('l2rate', 420, 397, 'M', 'Rate'), ('l2pitch', 505, 397, 'S', 'Pitch'), ('l2filt', 420, 514, 'S', 'Filter'), ('l2pwm', 505, 514, 'S', 'Wave'),
    ('o1wave', 730, 138, 'M', 'Wave'),
    ('o2freq', 690, 252, 'M', 'Frequency'), ('o2wave', 765, 252, 'M', 'Wave'),
    ('glide', 745, 404, 'S', 'Time', 'left'),
    ('m1', 860, 124, 'X', 'Osc 1'), ('msub', 860, 190, 'X', 'Sub osc'), ('m2', 860, 256, 'X', 'Osc 2'), ('mnoise', 860, 322, 'X', 'Noise'), ('mfb', 860, 388, 'X', 'Feedback'),
    ('cut', 1050, 168, 'L', 'Cutoff'), ('res', 960, 300, 'M', 'Resonance'), ('drive', 1035, 300, 'M', 'Multidrive'),
    ('kbd', 985, 392, 'S', 'KB amount'), ('feg', 1085, 392, 'S', 'EG amount'),
    ('fa', 610, 500, 'S', 'Attack'), ('fd', 670, 500, 'S', 'Decay'), ('fs', 730, 500, 'S', 'Sustain'), ('fr', 790, 500, 'S', 'Release'),
    ('aa', 870, 500, 'S', 'Attack'), ('ad', 930, 500, 'S', 'Decay'), ('as', 990, 500, 'S', 'Sustain'), ('ar', 1050, 500, 'S', 'Release'),
    ('vol', 1137, 497, 'M', 'Volume'),
]
sels = [  # id, Pad-Mitte x, y, LED-Texte, Beschriftung
    ('mode', 76, 455, ['Poly 8', 'Mono', 'Unison'], 'Voices'),
    ('os', 150, 455, ['2×', '4×', '8×'], 'Quality'),
    ('bendr', 222, 455, ['±2', '±7', '±12'], 'Bend'),
    ('l1wave', 328, 190, ['Tri', 'Square', 'Saw', 'Ramp', 'S&H'], 'Wave'),
    ('l2wave', 328, 442, ['Tri', 'Square', 'Saw', 'Ramp', 'S&H'], 'Wave'),
    ('o1oct', 597, 140, ["16'", "8'", "4'", "2'"], 'Octave'),
    ('o2oct', 597, 255, ["16'", "8'", "4'", "2'"], 'Octave'),
    ('slope', 1095, 300, ['6 dB', '12 dB', '18 dB', '24 dB'], 'Slope'),
]
togs = [  # id, x, y, Beschriftung (rechts daneben)
    ('sync', 690, 330, 'Hard sync'), ('gon', 600, 404, 'Glide on'),
]
LED_DY = 13
presets = [(89 + 57 * (i % 4), 276 + 38 * (i // 4)) for i in range(12)]
PB = (48, 30)
buttons = {'store': (117, 384, 106, 24, 'Store'), 'fact': (232, 384, 106, 24, 'Factory'),
           'oup': (162, 655, 38, 30, '+'), 'odn': (162, 742, 38, 30, '−'),
           'panic': (1065, 44, 74, 30, 'Panic'), 'pow': (1148, 44, 78, 30, 'Power')}
lcd = (62, 88, 226, 140)
wheels = {'wb': (62, 622, 32, 152, 'Pitch'), 'wm': (104, 622, 32, 152, 'Mod')}
keys = (195, 614, 985, 178)   # x, y, w, h  (37 Tasten F–F, 22 weiße)
LOW_NOTE, NUM_KEYS, WHITES = 41, 37, 22


def knob_label_y(y, s):
    return y + KS[s] / 2 + max(8, KS[s] * .22) + 9


def dump():
    d = dict(W=W, H=H, KS=KS, LED_DY=LED_DY, PB=PB, lcd=lcd, keys=keys, LOW_NOTE=LOW_NOTE, NUM_KEYS=NUM_KEYS, WHITES=WHITES,
             knobs=[dict(id=k[0], x=k[1], y=k[2], s=k[3]) for k in knobs],
             sels=[dict(id=s[0], x=s[1], y=s[2], n=len(s[3])) for s in sels],
             togs=[dict(id=t[0], x=t[1], y=t[2]) for t in togs],
             sections=[list(x) for x in sections], presets=presets, buttons={k: v[:4] for k, v in buttons.items()}, wheels={k: v[:4] for k, v in wheels.items()})
    return d


if __name__ == '__main__':
    print(json.dumps(dump()))
