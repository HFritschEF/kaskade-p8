#!/usr/bin/env python3
"""Drum-Kits für Kaskade (kaskade_drums.inc): erzeugt app/kaskade_drumkits.inc.
Ein Kit = 12 Instrumente in Tastenreihenfolge einer Oktave:
  C Bassdrum, C# Rim, D Snare, D# Clap, E Tom tief, F Tom mittel, F# Hi-Hat zu, G Tom hoch,
  G# Shaker, A Hi-Hat offen, A# Cowbell/Perc, B Becken.
Je Instrument: (Modell, Frequenz Hz, Ausklang ms bis -60 dB, Ton 0..100, Snap 0..100, Pegel 0..100, Pan -50..50, Choke)
Modelle: KICK SNARE CLAP TOM HAT CYM RIM COW FM SHAKER (Bedeutung von Ton/Snap je Modell in kaskade_drums.inc).
Dazu die Klang-Einstellungen der 20 Drum-Presets (PRESETS): Name, Kit, Ebenen-/Instrument-Werte in FM-1-Stufen."""
import os

KICK, SNARE, CLAP, TOM, HAT, CYM, RIM, COW, FM, SHAKER = range(10)

def I(m, f, dec, tone, snap, lev, pan=0, choke=0): return (m, choke, f, dec, tone, snap, lev, pan)

def kit(name, **o):
    """808 als Grundlage; Schlüsselwörter ersetzen einzelne Instrumente."""
    base = dict(
        kick=I(KICK, 50, 900, 25, 45, 100),
        rim=I(RIM, 1700, 45, 50, 40, 60, -10),
        snare=I(SNARE, 180, 230, 55, 55, 85, 5),
        clap=I(CLAP, 0, 350, 45, 40, 80, 8),
        tlo=I(TOM, 90, 600, 10, 40, 80, -25),
        tmid=I(TOM, 130, 500, 10, 40, 75, 0),
        hhc=I(HAT, 400, 70, 60, 20, 55, 15, 1),
        thi=I(TOM, 180, 400, 10, 40, 70, 25),
        shk=I(SHAKER, 0, 120, 60, 0, 45, -15),
        hho=I(HAT, 400, 600, 55, 20, 50, 15, 1),
        cow=I(COW, 540, 300, 30, 30, 50, -20),
        cym=I(CYM, 400, 2200, 50, 35, 45, 20),
    )
    base.update(o)
    order = ('kick', 'rim', 'snare', 'clap', 'tlo', 'tmid', 'hhc', 'thi', 'shk', 'hho', 'cow', 'cym')
    return (name, [base[k] for k in order])

KITS = [
    kit('808 CLASSIC'),
    kit('909 HOUSE', kick=I(KICK, 55, 450, 70, 70, 100), snare=I(SNARE, 200, 200, 75, 75, 85, 5),
        clap=I(CLAP, 0, 300, 50, 45, 80, 8), hhc=I(HAT, 430, 60, 70, 55, 55, 15, 1), hho=I(HAT, 430, 450, 70, 55, 50, 15, 1),
        cym=I(CYM, 450, 1800, 65, 55, 45, 20), tlo=I(TOM, 100, 450, 25, 55, 80, -25), tmid=I(TOM, 145, 400, 25, 55, 75),
        thi=I(TOM, 200, 350, 25, 55, 70, 25)),
    kit('606 TIGHT', kick=I(KICK, 60, 300, 30, 40, 100), snare=I(SNARE, 230, 140, 65, 60, 85, 5),
        hhc=I(HAT, 470, 40, 80, 15, 55, 15, 1), hho=I(HAT, 470, 350, 80, 15, 50, 15, 1),
        tlo=I(TOM, 120, 350, 10, 35, 75, -25), tmid=I(TOM, 160, 300, 10, 35, 72), thi=I(TOM, 210, 260, 10, 35, 70, 25),
        cym=I(CYM, 470, 1400, 70, 30, 42, 20)),
    kit('VINTAGE 78', kick=I(KICK, 60, 250, 10, 20, 100), snare=I(SNARE, 220, 150, 40, 40, 80, 5),
        rim=I(RIM, 2500, 60, 30, 20, 65, -10), hhc=I(HAT, 520, 45, 85, 0, 50, 15, 1), hho=I(HAT, 520, 300, 85, 0, 45, 15, 1),
        cow=I(TOM, 320, 160, 0, 15, 60, -20), shk=I(SHAKER, 0, 180, 40, 0, 45, -15),
        cym=I(HAT, 560, 320, 90, 60, 45, 20), clap=I(CLAP, 0, 200, 30, 20, 60, 8)),
    kit('LINN 80S', kick=I(KICK, 55, 350, 55, 55, 100), snare=I(SNARE, 190, 300, 60, 70, 90, 5),
        clap=I(CLAP, 0, 450, 45, 55, 85, 8), tlo=I(TOM, 85, 700, 30, 80, 80, -25), tmid=I(TOM, 120, 600, 30, 80, 76),
        thi=I(TOM, 165, 500, 30, 80, 72, 25), hhc=I(HAT, 420, 60, 65, 60, 55, 15, 1), hho=I(HAT, 420, 500, 65, 60, 50, 15, 1),
        cym=I(CYM, 430, 2500, 60, 70, 45, 20)),
    kit('ELECTRO', kick=I(KICK, 45, 700, 30, 80, 100), snare=I(SNARE, 210, 220, 60, 60, 85, 5),
        tlo=I(FM, 110, 400, 30, 20, 70, -25), tmid=I(FM, 160, 350, 30, 20, 68), thi=I(FM, 230, 300, 30, 20, 66, 25),
        cow=I(FM, 820, 500, 40, 41, 50, -20), rim=I(FM, 1500, 60, 50, 70, 55, -10)),
    kit('TECHNO DARK', kick=I(KICK, 48, 500, 60, 60, 100), snare=I(SNARE, 170, 140, 50, 80, 80, 5),
        clap=I(CLAP, 0, 420, 30, 60, 80, 8), hhc=I(HAT, 380, 55, 75, 40, 55, 15, 1), hho=I(HAT, 380, 380, 75, 40, 50, 15, 1),
        tlo=I(TOM, 70, 500, 20, 50, 75, -25), tmid=I(TOM, 95, 450, 20, 50, 72), thi=I(TOM, 125, 400, 20, 50, 70, 25),
        cym=I(CYM, 390, 1500, 75, 50, 45, 20), cow=I(FM, 330, 250, 60, 70, 50, -20)),
    kit('MINIMAL', kick=I(KICK, 58, 250, 40, 40, 100), rim=I(RIM, 1900, 30, 60, 60, 65, -10),
        snare=I(SNARE, 240, 100, 60, 50, 75, 5), clap=I(CLAP, 0, 200, 55, 30, 70, 8),
        hhc=I(HAT, 450, 35, 80, 30, 50, 15, 1), hho=I(HAT, 450, 250, 80, 30, 45, 15, 1),
        tlo=I(FM, 300, 120, 20, 50, 60, -25), tmid=I(FM, 450, 110, 20, 50, 58), thi=I(FM, 650, 100, 20, 50, 56, 25),
        cow=I(FM, 1200, 150, 30, 30, 45, -20), shk=I(SHAKER, 0, 80, 70, 0, 40, -15)),
    kit('HIPHOP BOOM', kick=I(KICK, 47, 600, 35, 35, 100), snare=I(SNARE, 170, 260, 45, 65, 90, 5),
        clap=I(CLAP, 0, 300, 35, 45, 80, 8), hhc=I(HAT, 380, 60, 45, 35, 50, 15, 1), hho=I(HAT, 380, 400, 45, 35, 45, 15, 1),
        rim=I(RIM, 1500, 50, 35, 40, 65, -10)),
    kit('LOFI DUSTY', kick=I(KICK, 52, 380, 15, 30, 100), snare=I(SNARE, 175, 200, 25, 60, 85, 5),
        clap=I(CLAP, 0, 260, 20, 40, 70, 8), hhc=I(HAT, 360, 55, 25, 50, 50, 15, 1), hho=I(HAT, 360, 300, 25, 50, 45, 15, 1),
        rim=I(RIM, 1400, 45, 25, 30, 60, -10), cym=I(CYM, 360, 1200, 25, 60, 40, 20), shk=I(SHAKER, 0, 140, 30, 0, 40, -15)),
    kit('TRAP 808', kick=I(KICK, 42, 1800, 20, 30, 100), snare=I(SNARE, 210, 180, 70, 70, 85, 5),
        clap=I(CLAP, 0, 380, 55, 50, 85, 8), hhc=I(HAT, 450, 40, 80, 25, 55, 15, 1), hho=I(HAT, 450, 300, 80, 25, 48, 15, 1),
        rim=I(RIM, 1800, 35, 60, 50, 60, -10), tlo=I(KICK, 65, 700, 15, 35, 80, -25), tmid=I(KICK, 80, 600, 15, 35, 76),
        thi=I(KICK, 100, 500, 15, 35, 72, 25)),
    kit('DNB BREAK', kick=I(KICK, 55, 250, 70, 60, 100), snare=I(SNARE, 220, 200, 80, 70, 90, 5),
        hhc=I(HAT, 430, 50, 75, 45, 55, 15, 1), hho=I(HAT, 430, 350, 75, 45, 48, 15, 1),
        cym=I(CYM, 440, 1600, 70, 40, 48, 20), shk=I(SHAKER, 0, 90, 75, 0, 45, -15),
        tlo=I(TOM, 110, 350, 40, 45, 75, -25), tmid=I(TOM, 150, 300, 40, 45, 72), thi=I(TOM, 200, 260, 40, 45, 70, 25)),
    kit('INDUSTRIAL', kick=I(KICK, 50, 400, 90, 70, 100), snare=I(SNARE, 160, 260, 30, 100, 90, 5),
        clap=I(CLAP, 0, 600, 25, 80, 85, 8), tlo=I(FM, 70, 500, 90, 95, 75, -25), tmid=I(FM, 95, 450, 90, 95, 72),
        thi=I(FM, 130, 400, 90, 95, 70, 25), cow=I(FM, 210, 700, 100, 77, 60, -20), cym=I(CYM, 300, 3000, 40, 90, 50, 20),
        hhc=I(HAT, 330, 70, 50, 70, 55, 15, 1), hho=I(HAT, 330, 600, 50, 70, 50, 15, 1)),
    kit('ACOUSTIC', kick=I(KICK, 60, 300, 50, 25, 100), snare=I(SNARE, 190, 280, 65, 80, 90, 5),
        tlo=I(TOM, 100, 700, 20, 20, 80, -25), tmid=I(TOM, 140, 650, 20, 20, 77), thi=I(TOM, 190, 600, 20, 20, 74, 25),
        hhc=I(HAT, 410, 80, 65, 60, 50, 15, 1), hho=I(HAT, 410, 700, 65, 60, 45, 15, 1),
        cym=I(CYM, 420, 3000, 70, 70, 50, 20), rim=I(RIM, 1600, 70, 45, 70, 65, -10), clap=I(CLAP, 0, 280, 40, 40, 70, 8)),
    kit('JAZZ BRUSH', kick=I(KICK, 65, 220, 10, 15, 85), snare=I(SHAKER, 0, 300, 40, 0, 75, 5),
        clap=I(SHAKER, 0, 650, 30, 0, 65, 8), hhc=I(HAT, 400, 90, 55, 40, 45, 15, 1), hho=I(HAT, 400, 800, 55, 40, 40, 15, 1),
        cym=I(CYM, 470, 2500, 70, 50, 50, 20), rim=I(RIM, 1500, 60, 40, 30, 55, -10),
        tlo=I(TOM, 95, 500, 30, 15, 70, -25), tmid=I(TOM, 135, 450, 30, 15, 68), thi=I(TOM, 180, 400, 30, 15, 66, 25)),
    kit('PERCUSSION', kick=I(TOM, 160, 300, 10, 15, 90), rim=I(RIM, 2500, 70, 30, 20, 70, -10),
        snare=I(TOM, 260, 250, 20, 15, 85, 5), clap=I(HAT, 650, 250, 95, 70, 55, 8),
        tlo=I(TOM, 300, 200, 15, 20, 75, -25), tmid=I(TOM, 380, 180, 15, 20, 72), hhc=I(SHAKER, 0, 70, 75, 0, 55, 15, 1),
        thi=I(TOM, 480, 160, 15, 20, 70, 25), shk=I(SHAKER, 0, 160, 55, 0, 50, -15), hho=I(SHAKER, 0, 400, 70, 0, 50, 15, 1),
        cow=I(COW, 560, 280, 35, 30, 55, -20), cym=I(FM, 2600, 2000, 8, 0, 40, 20)),
    kit('FM DRUMS', kick=I(KICK, 52, 450, 40, 55, 100), rim=I(FM, 1800, 60, 60, 89, 60, -10),
        snare=I(SNARE, 200, 220, 55, 65, 85, 5), tlo=I(FM, 100, 500, 50, 29, 75, -25), tmid=I(FM, 140, 450, 50, 29, 72),
        thi=I(FM, 190, 400, 50, 29, 70, 25), cow=I(FM, 600, 900, 70, 41, 55, -20), cym=I(FM, 900, 2500, 90, 100, 45, 20),
        hhc=I(HAT, 500, 50, 80, 30, 50, 15, 1), hho=I(HAT, 500, 450, 80, 30, 45, 15, 1)),
    kit('GLITCH', kick=I(KICK, 70, 180, 80, 100, 100), rim=I(FM, 3000, 30, 80, 100, 60, -10),
        snare=I(SNARE, 300, 90, 90, 90, 80, 5), clap=I(CLAP, 0, 120, 80, 80, 75, 8),
        tlo=I(FM, 200, 120, 100, 60, 65, -30), tmid=I(FM, 400, 100, 100, 75, 62, 10), thi=I(FM, 800, 80, 100, 90, 60, 30),
        hhc=I(HAT, 700, 25, 100, 80, 50, 25, 1), hho=I(HAT, 700, 150, 100, 80, 45, 25, 1),
        shk=I(SHAKER, 0, 40, 100, 0, 45, -30), cow=I(FM, 1500, 200, 60, 100, 50, -20), cym=I(CYM, 800, 800, 100, 80, 45, 20)),
    kit('TOY KIT', kick=I(KICK, 80, 200, 30, 50, 95), rim=I(RIM, 2200, 80, 50, 30, 65, -10),
        snare=I(SNARE, 300, 150, 60, 50, 80, 5), clap=I(CLAP, 0, 200, 60, 30, 70, 8),
        tlo=I(TOM, 220, 300, 10, 60, 75, -25), tmid=I(TOM, 300, 280, 10, 60, 72), thi=I(TOM, 400, 260, 10, 60, 70, 25),
        hhc=I(HAT, 600, 40, 85, 10, 45, 15, 1), hho=I(HAT, 600, 300, 85, 10, 40, 15, 1),
        shk=I(SHAKER, 0, 100, 80, 0, 45, -15), cow=I(FM, 1046, 900, 25, 0, 55, -20), cym=I(FM, 1568, 1500, 30, 100, 45, 20)),
    kit('DISCO', kick=I(KICK, 55, 350, 50, 50, 100), snare=I(SNARE, 200, 250, 60, 60, 88, 5),
        clap=I(CLAP, 0, 330, 50, 45, 82, 8), hhc=I(HAT, 440, 60, 70, 40, 55, 15, 1), hho=I(HAT, 440, 400, 70, 40, 50, 15, 1),
        tlo=I(TOM, 110, 600, 20, 100, 80, -25), tmid=I(TOM, 150, 550, 20, 100, 76), thi=I(TOM, 200, 500, 20, 100, 72, 25),
        cym=I(CYM, 440, 2600, 60, 50, 48, 20)),
]
assert len(KITS) == 20 and all(len(k[1]) == 12 for k in KITS)

# Presets (FM-1-Reglerwerte): Kit, Pegel, Velocity, Drive, Tune (OSC2 SEM 0..14, 7 = 0), Decay (A DECAY, 83 = Original),
# Tone (CUTOFF, 92 = Original), Snap (RESO, 20 = Original); global: Hall, Delay
PRESETS = [
    # Name           kit lev vel drive  sem  dec  cut  res  reverb decay
    ('808 Classic',   1, 52, 60, 16,    7,  83,  92,  20,   10, 50),
    ('909 House',     2, 52, 60, 22,    7,  83,  92,  20,   12, 45),
    ('606 Tight',     3, 52, 60, 16,    7,  83,  92,  20,    8, 40),
    ('CR78 Vintage',  4, 52, 55, 16,    7,  83,  92,  20,   18, 50),
    ('Linn 80s',      5, 52, 60, 16,    7,  83,  92,  20,   30, 60),
    ('Electro',       6, 52, 60, 25,    7,  83,  92,  20,   10, 50),
    ('Techno Dark',   7, 52, 60, 40,    7,  83,  92,  20,   18, 65),
    ('Minimal',       8, 52, 55, 16,    7,  83,  92,  20,   12, 45),
    ('HipHop Boom',   9, 52, 65, 30,    7,  83,  92,  20,    8, 40),
    ('Lofi Dusty',   10, 52, 55, 45,    7,  83,  84,  20,   14, 45),
    ('Trap 808',     11, 52, 65, 28,    7,  83,  92,  20,    8, 40),
    ('DnB Break',    12, 52, 60, 20,    7,  83,  92,  20,   12, 45),
    ('Industrial',   13, 52, 60, 85,    7,  83,  92,  20,   25, 75),
    ('Acoustic',     14, 52, 75, 16,    7,  83,  92,  20,   22, 55),
    ('Jazz Brush',   15, 52, 75, 16,    7,  83,  92,  20,   20, 55),
    ('Percussion',   16, 52, 70, 16,    7,  83,  92,  20,   18, 50),
    ('FM Drums',     17, 52, 60, 16,    7,  83,  92,  20,   14, 55),
    ('Glitch',       18, 52, 55, 35,    7,  83,  92,  20,   10, 40),
    ('Toy Kit',      19, 52, 60, 16,    7,  83,  92,  20,   20, 50),
    ('Disco',        20, 52, 60, 20,    7,  83,  92,  20,   15, 50),
]
assert len(PRESETS) == 20

def preset_values(p, LDEF, GDEF):
    """(gv, lv) in FM-1-Reglerstellungen für gen_presets.py"""
    name, k, lev, vel, drive, sem, dec, cut, res, rv, rvd = p
    lv = list(LDEF); gv = list(GDEF)
    lv[1] = 60 + k            # KL_O1WAVE: Kit
    lv[3] = sem; lv[4] = 50   # KL_O2FREQ, KL_O2FINE (50 = genau)
    lv[12] = cut; lv[13] = res; lv[14] = drive
    lv[24] = dec              # KL_AD
    lv[34] = vel; lv[38] = lev
    gv[0] = 0                 # POLY
    gv[14] = rv; gv[15] = rvd
    return gv, lv

def write_inc(dst):
    names = ['DK_KICK', 'DK_SNARE', 'DK_CLAP', 'DK_TOM', 'DK_HAT', 'DK_CYM', 'DK_RIM', 'DK_COW', 'DK_FM', 'DK_SHAKER']
    o = ['/* Erzeugt von tools/kaskade/drums.py – nicht von Hand ändern. */',
         'enum { DK_KITS = %d };' % len(KITS),
         'static const struct dk_kit dk_kits[DK_KITS] = {']
    for nm, ins in KITS:
        o.append('    {"%s", {' % nm[:11])
        for m, ch, f, dec, tone, snap, lev, pan in ins:
            o.append('        {%s, %d, %d, %d, %d, %d, %d, %d},' % (names[m], ch, f, dec, tone, snap, lev, pan))
        o.append('    }},')
    o.append('};')
    open(dst, 'w').write('\n'.join(o) + '\n')

if __name__ == '__main__':
    here = os.path.dirname(os.path.abspath(__file__))
    write_inc(os.path.join(here, '..', '..', 'app', 'kaskade_drumkits.inc'))
    print(len(KITS), 'Kits')
