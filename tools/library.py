# Gemeinsame Datenquelle: Parameter und Preset-Bibliothek (10 Kategorien x 10 Presets).
# tools/gen_data.py erzeugt daraus Source/Params.h (Plugin) und web/data.js (Web).

K, C, T = 'knob', 'choice', 'toggle'
# id, Name, Sektion, Art, min, max, Grundwert, log, Format, Optionen, Werte
PARAMS = [
    ('l1wave', 'Wave', 'Mod 1 · LFO', C, 0, 4, 0, 0, '', ['Tri', 'Square', 'Saw', 'Ramp', 'S&H'], [0, 1, 2, 3, 4]),
    ('l1rate', 'Rate', 'Mod 1 · LFO', K, .05, 80, 5, 1, 'hz'),
    ('l1pitch', 'Pitch', 'Mod 1 · LFO', K, 0, 1, 0, 0, 'pct'),
    ('l1filt', 'Filter', 'Mod 1 · LFO', K, 0, 1, 0, 0, 'pct'),
    ('l1pwm', 'Wave', 'Mod 1 · LFO', K, 0, 1, 0, 0, 'pct'),
    ('l2wave', 'Wave', 'Mod 2 · Wheel', C, 0, 4, 0, 0, '', ['Tri', 'Square', 'Saw', 'Ramp', 'S&H'], [0, 1, 2, 3, 4]),
    ('l2rate', 'Rate', 'Mod 2 · Wheel', K, .05, 80, 5.5, 1, 'hz'),
    ('l2pitch', 'Pitch', 'Mod 2 · Wheel', K, 0, 1, .22, 0, 'pct'),
    ('l2filt', 'Filter', 'Mod 2 · Wheel', K, 0, 1, 0, 0, 'pct'),
    ('l2pwm', 'Wave', 'Mod 2 · Wheel', K, 0, 1, 0, 0, 'pct'),
    ('gon', 'Glide on', 'Glide', T, 0, 1, 0, 0, ''),
    ('glide', 'Time', 'Glide', K, .005, 3, .1, 1, 'sec'),
    ('o1oct', 'Octave', 'Oscillator 1', C, -1, 2, 0, 0, '', ["16'", "8'", "4'", "2'"], [-1, 0, 1, 2]),
    ('o1wave', 'Wave', 'Oscillator 1', K, 0, 3, 1, 0, 'wave'),
    ('o2oct', 'Octave', 'Oscillator 2', C, -1, 2, 0, 0, '', ["16'", "8'", "4'", "2'"], [-1, 0, 1, 2]),
    ('o2freq', 'Frequency', 'Oscillator 2', K, -7, 7, .07, 0, 'semi'),
    ('o2wave', 'Wave', 'Oscillator 2', K, 0, 3, 1, 0, 'wave'),
    ('sync', 'Hard sync', 'Oscillator 2', T, 0, 1, 0, 0, ''),
    ('m1', 'Osc 1', 'Mixer', K, 0, 1, 1, 0, 'pct'),
    ('msub', 'Sub osc', 'Mixer', K, 0, 1, 0, 0, 'pct'),
    ('m2', 'Osc 2', 'Mixer', K, 0, 1, .8, 0, 'pct'),
    ('mnoise', 'Noise', 'Mixer', K, 0, 1, 0, 0, 'pct'),
    ('mfb', 'Feedback', 'Mixer', K, 0, 1, 0, 0, 'pct'),
    ('cut', 'Cutoff', 'Ladder LPF', K, 20, 20000, 1200, 1, 'hz'),
    ('res', 'Resonance', 'Ladder LPF', K, 0, 1, .2, 0, 'pct'),
    ('drive', 'Multidrive', 'Ladder LPF', K, 1, 12, 1.5, 1, 'drive'),
    ('slope', 'Slope', 'Ladder LPF', C, 1, 4, 4, 0, '', ['6 dB', '12 dB', '18 dB', '24 dB'], [1, 2, 3, 4]),
    ('kbd', 'KB amount', 'Ladder LPF', K, 0, 2, .5, 0, 'pct'),
    ('feg', 'EG amount', 'Ladder LPF', K, -6, 6, 2, 0, 'oct'),
    ('fa', 'Attack', 'Filter EG', K, .001, 10, .005, 1, 'sec'),
    ('fd', 'Decay', 'Filter EG', K, .001, 10, .4, 1, 'sec'),
    ('fs', 'Sustain', 'Filter EG', K, 0, 1, .3, 0, 'pct'),
    ('fr', 'Release', 'Filter EG', K, .001, 10, .3, 1, 'sec'),
    ('aa', 'Attack', 'Amp EG', K, .001, 10, .003, 1, 'sec'),
    ('ad', 'Decay', 'Amp EG', K, .001, 10, .4, 1, 'sec'),
    ('as', 'Sustain', 'Amp EG', K, 0, 1, .8, 0, 'pct'),
    ('ar', 'Release', 'Amp EG', K, .001, 10, .3, 1, 'sec'),
    ('mode', 'Voices', 'Voice', C, 0, 2, 0, 0, '', ['Poly 8', 'Mono', 'Unison'], [0, 1, 2]),
    ('os', 'Quality', 'Voice', C, 2, 8, 4, 0, '', ['2× OS', '4× OS', '8× OS'], [2, 4, 8]),
    ('bendr', 'Bend', 'Voice', C, 2, 12, 2, 0, '', ['±2', '±7', '±12'], [2, 7, 12]),
    ('udet', 'Uni detune', 'Voice', K, 0, .6, .15, 0, 'cents'),
    ('analog', 'Slop', 'Voice', K, 0, 1, .4, 0, 'pct'),
    ('vel', 'Velocity', 'Voice', K, 0, 1, .5, 0, 'pct'),
    ('vol', 'Volume', 'Output', K, 0, 1, .7, 0, 'pct'),
    ('pmfe', 'Filter EG', 'Poly Mod', K, -1, 1, 0, 0, 'bip'),
    ('pmo2', 'Osc 2', 'Poly Mod', K, -1, 1, 0, 0, 'bip'),
    ('pmfreq', 'Freq A', 'Poly Mod', T, 0, 1, 0, 0, ''),
    ('pmshape', 'Shape A', 'Poly Mod', T, 0, 1, 0, 0, ''),
    ('pmlpf', 'Ladder', 'Poly Mod', T, 0, 1, 0, 0, ''),
    ('pmhpf', 'High-pass', 'Poly Mod', T, 0, 1, 0, 0, ''),
    ('hcut', 'Cutoff', 'High-Pass', K, 20, 20000, 20, 1, 'hz'),
    ('hres', 'Resonance', 'High-Pass', K, 0, 1, 0, 0, 'pct'),
    ('henv', 'EG amount', 'High-Pass', K, -6, 6, 0, 0, 'oct'),
    ('hkbd', 'KB track', 'High-Pass', C, 0, 1, 0, 0, '', ['Off', 'Half', 'Full'], [0, .5, 1]),
    ('o2lo', 'Low freq', 'Oscillator 2', T, 0, 1, 0, 0, ''),
    ('o2kt', 'Key track', 'Oscillator 2', T, 0, 1, 1, 0, ''),
    ('dist', 'Distortion', 'Effects', K, 0, 1, 0, 0, 'pct'),
    ('spread', 'Pan spread', 'Effects', K, 0, 1, .5, 0, 'pct'),
    ('fxa', 'FX A', 'Effects', C, 0, 3, 0, 0, '', ['Off', 'Chorus', 'Phaser', 'Flanger'], [0, 1, 2, 3]),
    ('fxam', 'Mix', 'Effects', K, 0, 1, .4, 0, 'pct'),
    ('fxar', 'Rate', 'Effects', K, .05, 10, .6, 1, 'hz'),
    ('fxad', 'Depth', 'Effects', K, 0, 1, .5, 0, 'pct'),
    ('fxb', 'FX B', 'Effects', C, 0, 3, 0, 0, '', ['Off', 'Delay', 'Room', 'Hall'], [0, 1, 2, 3]),
    ('fxbm', 'Mix', 'Effects', K, 0, 1, .25, 0, 'pct'),
    ('fxbt', 'Time', 'Effects', K, .02, 1.5, .35, 1, 'sec'),
    ('fxbf', 'Feedback', 'Effects', K, 0, 1, .45, 0, 'pct'),
    ('arp', 'Arp on', 'Arpeggiator', T, 0, 1, 0, 0, ''),
    ('arpl', 'Latch', 'Arpeggiator', T, 0, 1, 0, 0, ''),
    ('arpm', 'Mode', 'Arpeggiator', C, 0, 4, 0, 0, '', ['Up', 'Down', 'Up/Dn', 'Random', 'Played'], [0, 1, 2, 3, 4]),
    ('arpo', 'Octaves', 'Arpeggiator', C, 1, 4, 1, 0, '', ['1', '2', '3', '4'], [1, 2, 3, 4]),
    ('arpr', 'Rate', 'Arpeggiator', C, 0, 5, 3, 0, '', ['1/4', '1/8', '1/8T', '1/16', '1/16T', '1/32'], [0, 1, 2, 3, 4, 5]),
    ('tempo', 'Tempo', 'Arpeggiator', K, 40, 240, 120, 0, 'bpm'),
    ('plev', 'Patch level', 'Output', K, -24, 18, 0, 0, 'db'),
]
GLOBAL = ['os', 'vol', 'bendr']


def P(name, **v):
    return (name, v)


# Kurzformen für wiederkehrende Effekt-Einstellungen
def chorus(m=.35, r=.6, d=.5): return dict(fxa=1, fxam=m, fxar=r, fxad=d)
def phaser(m=.4, r=.2, d=.6): return dict(fxa=2, fxam=m, fxar=r, fxad=d)
def flanger(m=.35, r=.15, d=.6): return dict(fxa=3, fxam=m, fxar=r, fxad=d)
def delay(m=.22, t=.375, f=.4): return dict(fxb=1, fxbm=m, fxbt=t, fxbf=f)
def room(m=.2, f=.4): return dict(fxb=2, fxbm=m, fxbt=.1, fxbf=f)
def hall(m=.3, f=.6, pre=.2): return dict(fxb=3, fxbm=m, fxbt=pre, fxbf=f)
def X(*ds, **kw):
    out = {}
    for d in ds: out.update(d)
    out.update(kw); return out


LIBRARY = [
    ('Bass', [
        P('Ladder Bass', **X(o2wave=2, o2oct=-1, msub=.5, m2=.6, cut=260, res=.35, drive=3, feg=3.2, fa=.002, fd=.32, fs=.15, fr=.2, aa=.002, ad=.5, as_=.9, ar=.12, mode=1, gon=1, glide=.03, kbd=.6)),
        P('Sub Thump', **X(o1wave=0, msub=1, m1=.7, m2=0, cut=180, res=.1, feg=2.5, fd=.18, fs=0, ad=.6, as_=.7, ar=.1, drive=2, mode=1, kbd=.5)),
        P('Acid Squelch', **X(o1wave=1, m2=0, cut=220, res=.78, feg=4.5, fd=.22, fs=.05, drive=4, mode=1, gon=1, glide=.06, vel=.7, ad=.4, as_=.8, ar=.08)),
        P('Prophet Bass', **X(chorus(.2), o2wave=2, o2freq=.06, cut=400, res=.2, feg=3, fd=.35, fs=.2, hcut=60, hres=.2, ad=.6, as_=.85, ar=.15)),
        P('Growl FM', **X(pmo2=.35, pmfreq=1, o2wave=0, o2oct=-1, m2=.2, cut=600, res=.3, feg=2, fd=.3, fs=.3, dist=.25, mode=1)),
        P('Feedback Rumble', **X(mfb=.7, drive=7, cut=350, res=.4, msub=.6, feg=2, fd=.4, fs=.3, mode=1)),
        P('Reese', **X(mode=2, udet=.18, o2freq=.1, cut=500, res=.15, feg=1, fs=.6, l1filt=.1, l1rate=.25, dist=.2, spread=.9)),
        P('Pluck Bass', **X(o1wave=2.2, cut=300, res=.45, feg=4, fd=.15, fs=0, ad=.35, as_=0, ar=.2, kbd=1)),
        P('Sync Bass', **X(sync=1, o2freq=3, m1=0, m2=1, pmfe=.5, pmfreq=1, fd=.4, fs=.1, cut=2000, res=.1, feg=1, mode=1)),
        P('Pedal Low', **X(o1oct=-1, o2oct=-1, o2freq=-.12, cut=450, res=.25, feg=1.5, fa=.02, fd=1, fs=.5, aa=.01, ar=.8, kbd=.3)),
    ]),
    ('Lead', [
        P('Kaskade Lead', **X(delay(.18, .38, .35), o2wave=2, o2freq=.08, cut=1800, res=.3, drive=3, feg=1.5, fd=.6, fs=.5, mode=1, gon=1, glide=.08, l2pitch=.25)),
        P('Sync Scream', **X(delay(.2), sync=1, o2oct=1, o2freq=4, m1=0, m2=1, pmfe=.55, pmfreq=1, fd=.7, fs=.3, cut=4000, res=.2, mode=1, dist=.3)),
        P('Fat Unison', **X(chorus(.3), mode=2, udet=.25, cut=2500, res=.25, feg=1, gon=1, glide=.05, spread=1)),
        P('Square Solo', **X(room(.2), o1wave=2.6, m2=0, l1pwm=.25, l1rate=4, cut=2600, res=.1, mode=1, gon=1, glide=.1, l2pitch=.3)),
        P('Fifth Glide', **X(o2freq=7, m2=.5, cut=1500, res=.35, feg=1.2, fd=1, fs=.6, gon=1, glide=.15, mode=1, l2pitch=.3)),
        P('Whistle', **X(hall(.25), o1wave=0, m2=0, res=.1, cut=3000, l1pitch=.15, l1rate=5.5, aa=.05, mode=1, gon=1, glide=.12)),
        P('Acid Lead', **X(delay(.25, .28, .5), res=.82, cut=700, feg=3, fd=.3, fs=.2, drive=5, mode=1, gon=1, glide=.04)),
        P('Cross Mod Lead', **X(pmo2=.3, pmfreq=1, o2freq=-5, cut=2200, res=.2, mode=1, dist=.2)),
        P('Feedback Lead', **X(delay(.2), mfb=.55, drive=5, cut=2000, res=.35, mode=1, gon=1, glide=.06)),
        P('Dist Lead', **X(delay(.2), flanger(.2), dist=.6, o2wave=2, cut=3000, res=.2, mode=1)),
    ]),
    ('Pad', [
        P('Warm Pad', **X(chorus(.3), hall(.3), o1wave=1.55, o2wave=1.15, o2freq=.13, cut=820, res=.18, feg=1.3, fa=1.3, fd=2.2, fs=.6, fr=2.6, aa=1.2, ad=2, as_=.9, ar=2.8, l1rate=.35, l1filt=.18, analog=.8, slope=3)),
        P('Prophet Pad', **X(chorus(.35), hall(.3, .6), o2freq=.12, cut=1200, res=.15, feg=.8, fa=1, fd=2, fs=.6, aa=.9, ad=2, as_=.9, ar=2.5, analog=.8, hcut=120, hres=.1)),
        P('Glass Pad', **X(hall(.4, .7), o1wave=0, o2wave=2.3, o2oct=1, m2=.5, cut=3000, res=.4, l1filt=.12, l1rate=.2, aa=1.5, ar=3)),
        P('Dark Matter', **X(hall(.45, .8), cut=400, res=.5, mnoise=.2, fa=3, feg=2, fd=3, fs=.5, aa=2.5, ar=4, analog=1)),
        P('Sweep Pad', **X(phaser(.4, .15), hall(.3), cut=300, feg=3.5, fa=4, fd=4, fs=.4, res=.55, aa=1.5, ar=3)),
        P('Choir Air', **X(chorus(.4), hall(.35), o1wave=2, o2wave=2, o2freq=.1, hcut=400, hres=.3, cut=1800, l1pwm=.3, l1rate=.7, aa=1.2, ar=2.5)),
        P('Breathing', **X(hall(.35), mnoise=.3, m1=.6, cut=900, res=.3, l1filt=.3, l1rate=.12, aa=2, ar=3)),
        P('Poly Shimmer', **X(chorus(.3), hall(.45, .75), pmo2=.2, pmshape=1, o2oct=1, o2freq=.05, cut=2500, aa=1, ar=3)),
        P('Super Wall', **X(chorus(.5, .5, .8), hall(.3), o2freq=.2, analog=1, spread=1, cut=2200, res=.1, aa=.6, ar=2)),
        P('Slow Phase', **X(phaser(.5, .1, .8), hall(.3), o1wave=1.5, l1pwm=.4, l1rate=.3, aa=1, ar=2.5, cut=1500)),
    ]),
    ('Keys', [
        P('Hollow Keys', **X(room(.15), o1wave=0, o2wave=2, o2oct=1, m2=.45, cut=1900, res=.1, feg=1, fd=.9, fs=.2, ad=1.6, as_=.25, ar=.7, slope=3)),
        P('Analog EP', **X(chorus(.25, .8), room(.15), o1wave=0, o2wave=0, o2oct=1, o2freq=.05, m2=.35, cut=1600, res=.1, feg=1.5, fd=1.2, fs=.3, ad=2, as_=.2, ar=.6, vel=.8)),
        P('Clavi', **X(o1wave=2.7, m2=0, hcut=300, hres=.2, cut=2500, res=.3, feg=2, fd=.2, fs=.1, ad=.4, as_=0, ar=.1, vel=.9)),
        P('Poly Organ', **X(chorus(.35, 5.5, .3), o1wave=2, o2wave=2, o2oct=1, m2=.6, msub=.5, cut=4000, res=0, feg=0, aa=.005, ad=1, as_=1, ar=.08, l1pitch=.08, l1rate=6)),
        P('Bell Keys', **X(hall(.3), pmo2=.45, pmfreq=1, o1wave=0, o2wave=0, o2oct=1, o2freq=4.5, m2=0, ad=2.5, as_=0, ar=2, cut=5000, feg=0)),
        P('Harpsi', **X(room(.2), o1wave=2.5, o2oct=1, m2=.4, hcut=200, cut=3000, res=.2, feg=2, fd=.25, fs=0, ad=1, as_=0, ar=.3)),
        P('Mellow Tine', **X(phaser(.2), room(.15), o1wave=0, m2=0, pmo2=.15, pmfreq=1, o2oct=2, ad=1.5, as_=.1, ar=.6, vel=.9, cut=3000, feg=.5)),
        P('Stab Keys', **X(room(.2), o2freq=.1, cut=900, res=.3, feg=3, fd=.25, fs=.1, ad=.4, as_=.3, ar=.2)),
        P('Wurly Bite', **X(chorus(.2), o1wave=1.8, m2=.4, dist=.3, cut=1400, feg=1.5, fd=.6, fs=.3, vel=1, ad=1.5, as_=.4, ar=.3)),
        P('Toy Piano', **X(room(.2), o1wave=0, o2wave=3, o2oct=2, m2=.3, ad=.8, as_=0, ar=.5, cut=5000, hcut=400, feg=0)),
    ]),
    ('Brass', [
        P('Brass Section', **X(room(.18), o2freq=.09, cut=640, res=.12, feg=2.6, fa=.08, fd=.7, fs=.5, fr=.4, aa=.045, ad=.6, as_=.85, ar=.45, analog=.6, vel=.65, drive=2)),
        P('Prophet Brass', **X(chorus(.2), o2freq=.08, cut=500, feg=3, fa=.07, fd=.9, fs=.45, res=.15, aa=.04, ad=1, as_=.85, ar=.3, analog=.7)),
        P('Synth Horns', **X(room(.2), o1wave=1.3, o2wave=1.3, o2freq=.12, cut=700, res=.1, feg=2.5, fa=.12, fd=1, fs=.5, l2pitch=.2, vel=.7, aa=.08, ar=.4)),
        P('Bright Stab', **X(room(.2), cut=900, res=.25, feg=4, fa=.005, fd=.3, fs=.2, ad=.4, as_=.5, ar=.2)),
        P('Sync Brass', **X(chorus(.2), sync=1, o2freq=2, pmfe=.3, pmfreq=1, fa=.05, fd=.5, fs=.3, cut=2500, feg=.5, aa=.04, ar=.3)),
        P('Leap Brass', **X(chorus(.3), room(.2), o2freq=.1, cut=1100, res=.1, feg=2, fa=.03, fd=.5, fs=.6, aa=.01, ad=.5, as_=.9, ar=.25)),
        P('Soft Horns', **X(hall(.25), o1wave=1.5, cut=600, feg=1.8, fa=.2, fd=1.2, fs=.5, aa=.15, ar=.6)),
        P('Low Brass', **X(o1oct=-1, o2oct=-1, cut=400, feg=2, fa=.08, fd=.6, fs=.5, aa=.06, ar=.2, mode=1)),
        P('Fanfare', **X(hall(.3), mode=2, udet=.12, cut=1200, feg=2.5, fa=.04, fd=.6, fs=.5, aa=.03, ar=.4)),
        P('Brass Swell', **X(chorus(.3), fa=1.5, fd=2, feg=3, fs=.6, cut=400, aa=1, ad=2, as_=.9, ar=.8)),
    ]),
    ('Strings', [
        P('String Machine', **X(chorus(.4), hall(.3), o2freq=.16, l1rate=5.4, l1pitch=.12, aa=.4, ad=.5, as_=.9, ar=1.3, cut=2400, res=.06, feg=.6, slope=2, analog=.7)),
        P('Ensemble', **X(chorus(.6, .5, .9), hall(.25), o2oct=1, o2freq=.1, hcut=250, cut=3500, res=0, feg=0, aa=.3, ar=1.2)),
        P('Prophet Strings', **X(chorus(.35), hall(.3), o2freq=.14, cut=2000, res=.05, feg=.5, aa=.5, ad=1, as_=.9, ar=1.5, l1pitch=.1, l1rate=5, analog=.8)),
        P('Cello Section', **X(hall(.25), o1oct=-1, o2freq=.1, cut=1400, res=.1, feg=.8, fa=.3, aa=.25, ar=.8, l1pitch=.1, l1rate=5.5)),
        P('Pizzicato', **X(room(.25), cut=1800, res=.2, feg=2, fd=.15, fs=0, ad=.3, as_=0, ar=.25)),
        P('Slow Strings', **X(chorus(.3), hall(.4, .75), o2freq=.12, cut=1600, feg=.5, aa=2, ar=3)),
        P('High Strings', **X(chorus(.45), hall(.3), o1oct=1, o2oct=1, o2freq=.1, hcut=400, cut=5000, feg=0, aa=.4, ar=1.2)),
        P('Dark Strings', **X(phaser(.25, .08), hall(.35), cut=700, res=.15, feg=.5, aa=.6, ar=1.5)),
        P('PWM Strings', **X(hall(.3), o1wave=2.4, o2wave=2.4, l1pwm=.35, l1rate=.5, o2freq=.08, aa=.4, ar=1.2, cut=2500, feg=.3)),
        P('Orchestral Swell', **X(hall(.4, .7), fa=2, fd=2, fs=.6, feg=2, cut=500, aa=1.8, ad=2, as_=.9, ar=2)),
    ]),
    ('Pluck', [
        P('Res Pluck', **X(delay(.18), o1wave=2.45, m2=0, cut=260, res=.72, feg=4.8, fa=.001, fd=.22, fs=0, fr=.3, ad=.9, as_=0, ar=.6, kbd=1)),
        P('Harp Pluck', **X(hall(.3), o1wave=0, o2oct=1, m2=.3, cut=1200, res=.4, feg=3.5, fd=.25, fs=0, ad=1.2, as_=0, ar=1)),
        P('Marimba', **X(room(.2), o1wave=0, m2=0, pmo2=.25, pmfreq=1, o2oct=2, ad=.4, as_=0, ar=.35, cut=3000, feg=0, hcut=150)),
        P('Plucked String', **X(delay(.2), o1wave=2.6, cut=1500, res=.3, feg=3, fd=.2, fs=0, ad=1, as_=0, ar=.5)),
        P('Bubble Pluck', **X(delay(.3, .25, .4), res=.8, cut=400, feg=4, fd=.12, fs=0, ad=.3, as_=0, ar=.3)),
        P('Glass Pluck', **X(hall(.35), pmo2=.4, pmfreq=1, o1wave=0, o2wave=0, o2oct=1, o2freq=7, m2=0, ad=.9, as_=0, ar=.8, cut=6000, feg=0)),
        P('Short Synth', **X(cut=600, res=.3, feg=3, fd=.1, fs=0, ad=.2, as_=0, ar=.15)),
        P('Kalimba', **X(room(.2), o1wave=0, m2=0, pmo2=.3, pmfreq=1, o2oct=1, o2freq=5, ad=.7, as_=0, ar=.6, hcut=200, cut=4000, feg=0)),
        P('Ping', **X(delay(.25), o1wave=0, m1=.3, m2=0, res=.9, cut=1200, feg=3, fd=.08, fs=0, ad=.5, as_=0, ar=.4)),
        P('Mallet Delay', **X(delay(.35, .375, .45), o1wave=0, o2wave=2, o2oct=1, m2=.4, cut=2500, feg=2, fd=.2, fs=0, ad=.6, as_=0, ar=.4)),
    ]),
    ('Arp', [
        P('Arp Classic', **X(delay(.25), arp=1, arpm=0, arpo=2, arpr=3, tempo=120, cut=900, res=.4, feg=3, fd=.15, fs=.1, ad=.3, as_=.2, ar=.15)),
        P('Up Down Glass', **X(hall(.3), arp=1, arpm=2, arpo=3, arpr=3, tempo=112, o1wave=0, m2=0, pmo2=.3, pmfreq=1, o2oct=1, ad=.5, as_=0, ar=.3, cut=5000, feg=0)),
        P('Random Bleeps', **X(delay(.3), arp=1, arpm=3, arpo=2, arpr=4, tempo=110, o1wave=2.5, m2=0, res=.6, cut=1500, feg=2, fd=.1, fs=0, ad=.2, as_=0, ar=.1)),
        P('Bass Arp', **X(arp=1, arpm=0, arpo=1, arpr=3, tempo=124, mode=1, cut=300, res=.5, feg=3, fd=.12, fs=.05, msub=.6, ad=.3, as_=.5, ar=.08)),
        P('Triplet Pluck', **X(delay(.3, .25, .45), arp=1, arpm=2, arpo=2, arpr=4, tempo=100, cut=1100, feg=2.5, fd=.12, fs=0, ad=.3, as_=0, ar=.2)),
        P('Latch Sequence', **X(room(.2), arp=1, arpl=1, arpm=4, arpo=1, arpr=3, tempo=100, cut=700, res=.5, feg=3, fd=.2, fs=.1, ad=.4, as_=.3, ar=.2)),
        P('Octave Jumper', **X(chorus(.3), arp=1, arpm=0, arpo=4, arpr=2, tempo=110, cut=2000, res=.3, feg=1, fd=.2, fs=.3, ad=.3, as_=.5, ar=.15)),
        P('Downward Spiral', **X(hall(.35), arp=1, arpm=1, arpo=3, arpr=5, tempo=90, o1wave=0, m2=.3, cut=2500, feg=1, fd=.1, fs=.2, ad=.2, as_=.3, ar=.2)),
        P('Arp Pad', **X(hall(.4), arp=1, arpm=0, arpo=2, arpr=1, tempo=96, aa=.2, ad=1, as_=.8, ar=.8, cut=1000, feg=1.5, fd=.5, fs=.5)),
        P('Acid Arp', **X(delay(.2), arp=1, arpm=2, arpo=2, arpr=3, tempo=128, mode=1, res=.8, cut=400, feg=4, fd=.15, fs=.05, drive=5, ad=.3, as_=.6, ar=.08)),
    ]),
    ('Poly Mod', [
        P('Poly Mod Bells', **X(hall(.35), pmo2=.5, pmfreq=1, o1wave=0, o2wave=0, o2oct=1, o2freq=6.9, m2=0, ad=2, as_=0, ar=1.5, cut=6000, feg=0)),
        P('Laser Drop', **X(delay(.2), pmfe=.8, pmfreq=1, fd=.3, fs=0, mode=1, cut=3000, feg=0, res=.2)),
        P('Growl Shape', **X(pmo2=.3, pmshape=1, o2oct=-1, o2wave=0, m2=.2, cut=1500, res=.25, feg=1, fd=.4, fs=.5)),
        P('Metal Keys', **X(phaser(.3), pmo2=.45, pmfreq=1, pmlpf=1, o2freq=3.3, m2=.2, ad=1, as_=.2, ar=.5, cut=2000, feg=1, fd=.6, fs=.3)),
        P('Formant Talk', **X(pmo2=.35, pmlpf=1, res=.7, cut=800, o2wave=0, o2oct=-1, m2=.3, mode=1, gon=1, glide=.08, feg=.5)),
        P('HPF Snap', **X(room(.2), pmfe=.5, pmhpf=1, hcut=100, hres=.6, fd=.15, fs=0, cut=3000, feg=0, ad=.8, as_=.4)),
        P('Sync Sweep Keys', **X(chorus(.25), sync=1, pmfe=.45, pmfreq=1, fd=.6, fs=.2, o2freq=1, m1=0, m2=1, cut=3500, feg=.5)),
        P('Low Freq Wobble', **X(o2lo=1, o2kt=0, o2wave=0, o2freq=0, o2oct=1, m2=0, pmo2=.4, pmlpf=1, res=.4, cut=900, feg=.5)),
        P('Clang', **X(hall(.3), pmo2=.7, pmfreq=1, pmshape=1, o2freq=6.5, m2=.1, ad=1.2, as_=0, ar=1, hcut=300, cut=5000, feg=0)),
        P('FM Bass Keys', **X(pmo2=.3, pmfreq=1, o2freq=0, o2wave=0, m2=0, fd=.3, feg=2, cut=600, fs=.2, ad=.8, as_=.5)),
    ]),
    ('Atmos', [
        P('S&H Bubbles', **X(delay(.25), o1wave=2, m2=.5, l1wave=4, l1rate=7, l1filt=.65, res=.78, cut=900, feg=.8, ar=.8)),
        P('Wind', **X(hall(.5), mnoise=1, m1=0, m2=0, cut=900, res=.7, l1filt=.4, l1rate=.1, aa=2, ar=3, hcut=200, feg=0)),
        P('Space Drone', **X(phaser(.4, .07), hall(.5, .9), o1oct=-1, o2freq=7, cut=600, res=.5, l1filt=.25, l1rate=.05, aa=3, ar=5, feg=.5)),
        P('Laser', **X(delay(.3), pmfe=.9, pmfreq=1, fd=.25, fs=0, mode=1, res=.3, cut=4000, feg=0)),
        P('Sci-Fi Sweep', **X(delay(.35, .4, .6), res=.9, cut=200, feg=5, fa=2, fd=3, fs=.3, aa=1, ar=3)),
        P('Ring Bells', **X(hall(.5, .8), pmo2=.55, pmfreq=1, o1wave=0, o2wave=0, o2freq=3.86, m2=0, ad=4, as_=0, ar=4, cut=6000, feg=0)),
        P('Haunted', **X(flanger(.4), hall(.45), o1wave=0, m2=.3, l1pitch=.2, l1rate=.3, hcut=300, aa=1.5, ar=3, cut=2000, feg=0)),
        P('Noise Sweep', **X(phaser(.4), hall(.3), mnoise=1, m1=0, m2=0, cut=200, feg=5, fa=3, fd=3, fs=.3, res=.6, aa=2, ar=3)),
        P('Feedback Howl', **X(hall(.3), mfb=1, drive=8, res=.6, cut=800, l1filt=.2, l1rate=.2, feg=.5)),
        P('Drone Machine', **X(hall(.4), o2lo=1, o2kt=0, pmo2=.3, pmlpf=1, mode=2, udet=.2, cut=500, res=.5, aa=2, ar=4, dist=.3, feg=.5)),
    ]),
]


def presets():
    """Liefert [(kategorie, [(name, {param: wert})])] mit vollständigen Parametersätzen ('as_' -> 'as')."""
    out = []
    for cat, items in LIBRARY:
        lst = []
        for name, v in items:
            d = {('as' if k == 'as_' else k): val for k, val in v.items()}
            lst.append((name, d))
        out.append((cat, lst))
    return out
