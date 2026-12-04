# Gemeinsames Frontplatten-Layout (logische Pixel, 1760 x 820).
# Wird von render.py (Grafiken), der Web-Version und dem Plugin genutzt.
import json

W, H = 1760, 820
KS = {'L': 104, 'M': 50, 'S': 38, 'X': 34}   # Knopfdurchmesser

sections = [  # x, y, w, h, Titel
    (60, 242, 230, 160, 'Program'), (60, 414, 230, 159, 'Voice'),
    (305, 88, 255, 240, 'Mod 1 · LFO'), (305, 340, 255, 233, 'Mod 2 · Wheel'),
    (575, 88, 225, 105, 'Oscillator 1'), (575, 203, 225, 235, 'Oscillator 2'),
    (815, 88, 90, 350, 'Mixer'), (920, 88, 260, 350, 'Ladder LPF'),
    (575, 450, 250, 123, 'Filter EG'), (835, 450, 250, 123, 'Amp EG'), (1095, 450, 85, 123, 'Output'),
    (1195, 88, 250, 180, 'Poly Mod'), (1455, 88, 260, 180, 'High-Pass'),
    (1195, 280, 520, 172, 'Effects'),
    (1195, 464, 400, 109, 'Arpeggiator'), (1605, 464, 110, 109, 'Glide'),
]

# Bedienelemente: id, x, y, Größe, Beschriftung, Beschriftungsposition
knobs = [
    ('udet', 100, 528, 'S', 'Uni detune'), ('analog', 175, 528, 'S', 'Slop'), ('vel', 250, 528, 'S', 'Velocity'),
    ('l1rate', 420, 145, 'M', 'Rate'), ('l1pitch', 505, 145, 'S', 'Pitch'), ('l1filt', 420, 262, 'S', 'Filter'), ('l1pwm', 505, 262, 'S', 'Wave'),
    ('l2rate', 420, 397, 'M', 'Rate'), ('l2pitch', 505, 397, 'S', 'Pitch'), ('l2filt', 420, 514, 'S', 'Filter'), ('l2pwm', 505, 514, 'S', 'Wave'),
    ('o1wave', 730, 138, 'M', 'Wave'),
    ('o2freq', 690, 252, 'M', 'Frequency'), ('o2wave', 765, 252, 'M', 'Wave'),
    ('m1', 860, 124, 'X', 'Osc 1'), ('msub', 860, 190, 'X', 'Sub osc'), ('m2', 860, 256, 'X', 'Osc 2'), ('mnoise', 860, 322, 'X', 'Noise'), ('mfb', 860, 388, 'X', 'Feedback'),
    ('cut', 1050, 168, 'L', 'Cutoff'), ('res', 960, 300, 'M', 'Resonance'), ('drive', 1035, 300, 'M', 'Multidrive'),
    ('kbd', 985, 392, 'S', 'KB amount'), ('feg', 1085, 392, 'S', 'EG amount'),
    ('fa', 610, 500, 'S', 'Attack'), ('fd', 670, 500, 'S', 'Decay'), ('fs', 730, 500, 'S', 'Sustain'), ('fr', 790, 500, 'S', 'Release'),
    ('aa', 870, 500, 'S', 'Attack'), ('ad', 930, 500, 'S', 'Decay'), ('as', 990, 500, 'S', 'Sustain'), ('ar', 1050, 500, 'S', 'Release'),
    ('vol', 1137, 497, 'M', 'Volume'),
    ('pmfe', 1240, 132, 'S', 'Filter EG'), ('pmo2', 1240, 214, 'S', 'Osc 2'),
    ('hcut', 1500, 145, 'M', 'Cutoff'), ('hres', 1580, 145, 'S', 'Resonance'), ('henv', 1655, 145, 'S', 'EG amount'),
    ('fxam', 1310, 330, 'S', 'Mix'), ('fxar', 1365, 330, 'S', 'Rate'), ('fxad', 1420, 330, 'S', 'Depth'),
    ('fxbm', 1565, 330, 'S', 'Mix'), ('fxbt', 1620, 330, 'S', 'Time'), ('fxbf', 1675, 330, 'S', 'Feedback'),
    ('dist', 1310, 404, 'S', 'Distortion'), ('spread', 1420, 404, 'S', 'Pan spread'),
    ('tempo', 1555, 510, 'S', 'Tempo'),
    ('glide', 1680, 535, 'S', 'Time', 'left'),
]
sels = [  # id, Pad-Mitte x, y, LED-Texte, Beschriftung
    ('mode', 76, 455, ['Poly 8', 'Mono', 'Unison', 'Multi'], 'Voices'),
    ('mvoices', 76, 350, ['4', '5', '6'], 'Multi'),
    ('os', 150, 455, ['2×', '4×', '8×'], 'Quality'),
    ('bendr', 222, 455, ['±2', '±7', '±12'], 'Bend'),
    ('l1wave', 328, 190, ['Tri', 'Square', 'Saw', 'Ramp', 'S&H'], 'Wave'),
    ('l2wave', 328, 442, ['Tri', 'Square', 'Saw', 'Ramp', 'S&H'], 'Wave'),
    ('o1oct', 597, 140, ["16'", "8'", "4'", "2'"], 'Octave'),
    ('o2oct', 597, 255, ["16'", "8'", "4'", "2'"], 'Octave'),
    ('slope', 1095, 300, ['6 dB', '12 dB', '18 dB', '24 dB'], 'Slope'),
    ('hkbd', 1490, 228, ['Off', 'Half', 'Full'], 'KB track'),
    ('fxa', 1215, 335, ['Off', 'Chorus', 'Phaser', 'Flanger'], 'FX A'),
    ('fxb', 1470, 335, ['Off', 'Delay', 'Room', 'Hall'], 'FX B'),
    ('arpm', 1300, 515, ['Up', 'Down', 'Up/Dn', 'Random', 'Played'], 'Mode'),
    ('arpo', 1390, 515, ['1', '2', '3', '4'], 'Octaves'),
    ('arpr', 1460, 509, ['1/4', '1/8', '1/8T', '1/16', '1/16T', '1/32'], 'Rate'),
]
togs = [  # id, x, y, Beschriftung (rechts daneben)
    ('sync', 598, 388, 'Sync'), ('o2lo', 598, 421, 'Low freq'), ('o2kt', 700, 388, 'Key track'),
    ('pmfreq', 1320, 125, 'Freq A'), ('pmshape', 1320, 160, 'Shape A'), ('pmlpf', 1320, 195, 'Ladder'), ('pmhpf', 1320, 230, 'High-pass'),
    ('arp', 1218, 492, 'On'), ('arpl', 1218, 535, 'Latch'),
    ('gon', 1625, 492, 'On'),
]
LED_DY = 13
presets = []
PB = (38, 28)
# Bearbeitungsziel: Alle Stimmen oder eine der 6 Multi-Stimmen (LED darüber = Stimme klingt)
targets = [(85 + 30 * i, 310) for i in range(7)]
TB = (27, 24)
TGT_LED_Y = 291
buttons = {'prev': (84, 268, 38, 28, '◀'), 'next': (128, 268, 38, 28, '▶'), 'browse': (219, 268, 100, 24, 'Browse'),
           'copy': (145, 350, 52, 24, 'Copy'), 'paste': (203, 350, 52, 24, 'Paste'), 'store': (260, 350, 52, 24, 'Store'),
           'oup': (162, 655, 38, 30, '+'), 'odn': (162, 742, 38, 30, '−'),
           'panic': (1590, 44, 74, 30, 'Panic'), 'pow': (1672, 44, 78, 30, 'Power')}
# Preset-Browser (Overlay über den Bedienfeldern)
browser = (303, 74, 1414, 503)
lcd = (62, 88, 226, 140)
wheels = {'wb': (62, 622, 32, 152, 'Pitch'), 'wm': (104, 622, 32, 152, 'Mod')}
keys = (195, 614, 1505, 178)   # x, y, w, h  (49 Tasten C–C, 29 weiße)
LOW_NOTE, NUM_KEYS, WHITES = 36, 49, 29
SUBTITLE = 'P8 · hybrid poly synthesizer'


def knob_label_y(y, s):
    return y + KS[s] / 2 + max(8, KS[s] * .22) + 9


def dump():
    d = dict(W=W, H=H, KS=KS, LED_DY=LED_DY, PB=PB, lcd=lcd, keys=keys, LOW_NOTE=LOW_NOTE, NUM_KEYS=NUM_KEYS, WHITES=WHITES,
             knobs=[dict(id=k[0], x=k[1], y=k[2], s=k[3]) for k in knobs],
             sels=[dict(id=s[0], x=s[1], y=s[2], n=len(s[3])) for s in sels],
             togs=[dict(id=t[0], x=t[1], y=t[2]) for t in togs],
             sections=[list(x) for x in sections], presets=presets, targets=targets, TB=TB, TGT_LED_Y=TGT_LED_Y, browser=browser, buttons={k: v[:4] for k, v in buttons.items()}, wheels={k: v[:4] for k, v in wheels.items()})
    return d


if __name__ == '__main__':
    print(json.dumps(dump()))
