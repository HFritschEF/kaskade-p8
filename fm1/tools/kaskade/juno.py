# Juno-Klänge (nur FM-1, B12): Roland Juno-60/106 nachempfunden.
# Ein DCO mit Säge und Puls gleichzeitig (hier Osc 1 + Osc 2 auf gleicher Tonhöhe), Suboszillator eine Oktave
# tiefer (Rechteck), Rauschen, nicht-resonanter Hochpass, 24-dB-Filter, eine Hüllkurve für Filter und VCA,
# Chorus I (~0,5 Hz) / II (~0,8 Hz). PWM per LFO nur bei reinen Puls-Klängen (der LFO-Wave-Weg wirkt auf alle
# Oszillatoren). Einheiten wie library.py.
from library import X, chorus, hall
# fm_dly = (DLY MIX, DLY TIME 0..4 = 1/16 1/8T 1/8 1/8D 1/4, FEEDBACK) direkt in FM-1-Werten

def J(**v):
    base = dict(slope=4, drive=1, vel=.15, analog=.15, kbd=.5, fa=.003, aa=.003)
    return X(base, v)
CH1 = chorus(m=.5, r=.5, d=.45)
CH2 = chorus(m=.55, r=.83, d=.6)

JUNO = ('Juno', [
    ('Juno Strings', J(o1wave=1, m1=1, m2=0, msub=.35, hcut=120, cut=2600, res=.05, feg=0, kbd=.3,
                       aa=.35, ad=1, as_=1, ar=.9, fs=1, fr=.9, **CH2, **hall(.25, .55))),
    ('Juno PWM Pad', J(o1wave=2.35, m1=1, m2=0, msub=.45, l1rate=.7, l1pwm=.32, cut=1500, res=.12, feg=1.2,
                       fa=.6, fd=1.5, fs=.4, fr=1, aa=.5, ad=1, as_=1, ar=1.1, **CH1, **hall(.25, .6))),
    ('Juno Brass',   J(o1wave=1, m1=1, o2wave=2.3, m2=.45, msub=.3, cut=420, res=.12, feg=3.2,
                       fa=.04, fd=.45, fs=.45, fr=.25, aa=.03, ad=.4, as_=.85, ar=.25, **CH1)),
    ('Juno Bass',    J(o1wave=2.4, m1=.9, m2=0, msub=1, cut=260, res=.25, feg=3, kbd=.6,
                       fa=.001, fd=.28, fs=.1, fr=.08, aa=.001, ad=.6, as_=.85, ar=.08, vel=.3)),
    ('Juno Lead',    J(o1wave=1, m1=1, m2=0, msub=.6, cut=900, res=.5, feg=1.8, kbd=.8, gon=1, glide=.05,
                       fa=.005, fd=.4, fs=.55, fr=.2, ar=.2, mode=1, l1rate=5.5, l1pitch=.03,
                       **CH1, fm_dly=(20, 3, 35))),
    ('Juno Organ',   J(o1wave=2, m1=1, m2=0, msub=.8, cut=3500, res=0, feg=0, fs=1,
                       aa=.002, ad=.1, as_=1, ar=.06, **CH2)),
    ('Juno Keys',    J(o1wave=2.6, m1=1, o2wave=1, m2=.35, msub=.3, cut=700, res=.15, feg=2.6, kbd=.7,
                       fa=.001, fd=.9, fs=.15, fr=.45, aa=.001, ad=1.6, as_=.25, ar=.45, vel=.45,
                       **CH1, **hall(.18, .45))),
    ('Juno Sweep',   J(o1wave=1, m1=1, m2=0, msub=.4, cut=180, res=.78, feg=4.5, fa=2.2, fd=3, fs=.2, fr=1.5,
                       aa=.4, ad=1, as_=1, ar=1.4, **CH2, **hall(.3, .7))),
    ('Juno Stab',    J(o1wave=1, m1=1, o2wave=2.2, m2=.6, msub=.25, hcut=90, cut=1100, res=.2, feg=2.5,
                       fa=.001, fd=.22, fs=0, fr=.15, aa=.001, ad=.3, as_=0, ar=.15, vel=.35, **CH2)),
    ('Juno Pluck',   J(o1wave=2.5, m1=1, m2=0, msub=.35, cut=500, res=.35, feg=3.6, kbd=.7,
                       fa=.001, fd=.18, fs=0, fr=.2, aa=.001, ad=.35, as_=0, ar=.25, vel=.4,
                       **CH1, fm_dly=(22, 3, 40))),
])
