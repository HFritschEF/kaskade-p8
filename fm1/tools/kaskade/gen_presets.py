#!/usr/bin/env python3
"""Erzeugt app/kaskade_presets.inc aus der Kaskade-P8-Bibliothek (library.py + levels.json).
Die Werte werden auf die Reglerstellungen der FM-1-Version abgebildet."""
import json, math, os, re, sys
here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, here)
import library as L
from osc3 import OSC3
from fm_voicing import VOICING

D = {p[0]: p[6] for p in L.PARAMS}
trim_f = os.path.join(here, 'fm_trim.json')
trim = json.load(open(trim_f)) if os.path.exists(trim_f) else {}
lev = {(c['cat'], l['name']): l['plev'] for c in json.load(open(os.path.join(here, 'levels.json'))) for l in c['levels']}

def cl(v, lo, hi): return max(lo, min(hi, int(round(v))))
def lg(v, lo, ratio, steps): return cl(steps * math.log(max(v, lo) / lo) / math.log(ratio), 0, steps)

# Resonanz ab B5 auf der Minimoog-Kurve (kaskade.c: kres = 1,25 · res^1,6); die Bibliothek zählt linear zur
# Singschwelle (k = res · 1,02): umgerechnet, damit jedes Preset dieselbe Rückkopplung behält
def res_ab(r): return 0 if r <= 0 else cl(100 * (r * 1.02 / 1.25) ** 0.625, 0, 100)

def layer(v, cat, name):
    g = lambda k: v.get(k, v.get(k + '_', D[k])) if k != 'as' else v.get('as_', v.get('as', D['as']))
    f = g('o2freq'); semi = cl(f, -7, 7)
    hc = g('hcut')
    out = [
        cl(g('o1oct') + 2, 0, 4), cl(g('o1wave') * 20, 0, 60), cl(g('o2oct') + 2, 0, 4),
        semi + 7, cl((f - semi) * 100 + 50, 0, 100), cl(g('o2wave') * 20, 0, 60), cl(g('sync'), 0, 1),
        cl(g('m1') * 100, 0, 100), cl(g('msub') * 100, 0, 100), cl(g('m2') * 100, 0, 100), cl(g('mnoise') * 100, 0, 100), cl(g('mfb') * 100, 0, 100),
        lg(g('cut'), 20, 1000, 127), res_ab(g('res')), lg(g('drive'), 1, 12, 100), cl(g('slope') - 1, 0, 3),
        cl(g('kbd') * 50, 0, 100), cl(g('feg') * 10 + 60, 0, 120), 0 if hc <= 20.5 else lg(hc, 20, 1000, 127),
    ]
    for k in ('fa', 'fd', 'fs', 'fr', 'aa', 'ad', 'as', 'ar'):
        out.append(cl(g(k) * 100, 0, 100) if k in ('fs', 'as') else lg(g(k), .001, 10000, 127))
    out += [cl(g('l1wave'), 0, 4), lg(g('l1rate'), .05, 1600, 127), cl(g('l1pitch') * 100, 0, 100),
            cl(g('l1filt') * 100, 0, 100), cl(g('l1pwm') * 100, 0, 100)]
    out.append(cl(1 + 99 * math.log(max(g('glide'), .005) / .005) / math.log(600), 1, 100) if g('gon') else 0)
    out += [cl(g('analog') * 100, 0, 100), cl(g('vel') * 100, 0, 100),
            cl(g('pmfe') * 50 + 50, 0, 100), cl(g('pmo2') * 50 + 50, 0, 100),
            int(g('pmfreq')) | int(g('pmshape')) << 1 | int(g('pmlpf')) << 2,
            cl(lev.get((cat, name), 0) * 2 + 48, 0, 84)]
    assert len(out) == 39, len(out)
    o3 = VOICING[name]['o3'] if 'o3' in VOICING.get(name, {}) else OSC3.get(name)   # dritter Oszillator (fm_voicing.py, osc3.py), sonst aus
    out += [cl(o3[0] + 2, 0, 4), cl(o3[1] * 20, 0, 60), cl(o3[2] * 10 + 70, 0, 140), cl(o3[3] * 100, 0, 100)] if o3 else [2, 20, 70, 0]
    return out

def glob(v):
    g = lambda k: v.get(k, D[k])
    return [cl(g('mode'), 0, 3), cl(g('mvoices') - 4, 0, 2), cl(g('udet') * 100, 0, 60), cl(g('dist') * 100, 0, 100),
            cl(g('spread') * 100, 0, 100), cl(g('fxa'), 0, 3), cl(g('fxam') * 100, 0, 100),
            lg(g('fxar'), .05, 200, 127), cl(g('fxad') * 100, 0, 100), 89, {2: 0, 7: 1, 12: 2}.get(g('bendr'), 0),
            GDEF[11], GDEF[12], GDEF[13]] + hall_g(v)

# Hall der Bibliothek (hall(Mix, Fahne)) -> REVERB / DECAY (B6, nur Kaskade Raw hört ihn)
def hall_g(v):
    if v.get('fxb') != 3: return [GDEF[14], GDEF[15]]
    return [cl(v.get('fxbm', .3) * 100, 0, 100), cl(v.get('fxbf', .6) * 100, 0, 100)]

def short(n):
    n = n.upper()
    if len(n) <= 12: return n
    w = n.split()
    while len(' '.join(w)) > 12 and any(len(x) > 4 for x in w):
        i = max(range(len(w)), key=lambda k: len(w[k])); w[i] = w[i][:len(w[i]) - 1]
    return ' '.join(w)[:12]

# Auswahl für den FM-1 (Programmspeicher): Kategorie=Anzahl, in Bibliotheksreihenfolge
KEEP = os.environ.get('KASKADE_KEEP') or open(os.path.join(here, 'keep.txt')).read().strip()
# Zeilen „KATEGORIE: Name, Name, …“ oder „KATEGORIE=Anzahl“
quota, chosen = {}, {}
if KEEP.strip().upper() == 'ALL':
    KEEP = '\n'.join('%s=999' % c for c, _ in L.LIBRARY + [('Juno', 0)])
for line in KEEP.splitlines():
    if ':' in line:
        c, n = line.split(':', 1); chosen[c.strip().upper()] = [x.strip() for x in n.split(',') if x.strip()]
    else:
        for x in line.split(';'):
            if '=' in x: k, v = x.split('='); quota[k.strip().upper()] = int(v)
src = open(os.path.join(here, '..', '..', 'app', 'kaskade.c')).read()
def defs(table):
    body = src[src.index(table):]; body = body[body.index('{') + 1: body.index('};')]
    # {"NAME", max, default, …} – max darf ein Ausdruck sein (z. B. KASKADE_HAS_MULTI ? 3 : 2)
    # MV_ALL: „alle Stimmen“, in den Presets als 2 (= 6 im FM1-Open-Build) gespeichert
    return [int({'MV_ALL': '2'}.get(m.group(1), m.group(1))) for m in re.finditer(r'\{"[^"]*", [^,]+, (\w+)', body)]
LDEF = defs('layer_params[KL_COUNT]'); GDEF = defs('global_params[KG_COUNT]')
assert len(LDEF) == 43 and len(GDEF) == 16, (len(LDEF), len(GDEF))
cats, pres, names, full, fullidx = [], [], set(), 0, []
from juno import JUNO
import drums
FM1 = not os.environ.get('KASKADE_NO_DRUMS')   # Drum-Kits in der FM-1-/SMK-Tabelle
def drum_presets(lst):
    out = []
    for p in lst:
        gv, lv = drums.preset_values(p, LDEF, GDEF)
        s = short(p[0]); names.add(s); out.append((s, gv, lv))
    return out
for cname, plist in L.LIBRARY + [JUNO]:   # Juno: nur FM-1 (B12)
    base = full; full += len(plist)
    if FM1 and cname.upper() == 'BRASS':
        # B22: statt BRASS die Drum-Kits 1–10 an denselben Indizes (70–79): gespeicherte Werk-Kopien und
        # Klänge behalten ihre Nummern; Kits 11–20 hängen als DRUMS 2 hinten an (140–149)
        cats.append(('DRUMS', len(pres), 10)); pres += drum_presets(drums.PRESETS[:10]); fullidx += [-1] * 10
        continue
    named = {nm: i for i, (nm, _) in enumerate(plist)}
    if cname.upper() in chosen:
        sel = [named[n] for n in chosen[cname.upper()]]
    else:
        sel = list(range(min(quota.get(cname.upper(), 0), len(plist))))
    if not sel: continue
    plist = [plist[i] for i in sel]
    cats.append((cname.upper(), len(pres), len(plist)))
    for k0, (nm, v) in zip(sel, plist):
        s = short(nm); k = 2
        while s in names: s = s[:10] + str(k); k += 1
        names.add(s)
        v = {**v, **{k: x for k, x in VOICING.get(nm, {}).items() if k != 'o3'}}
        lv = layer(v, cname, nm); lv[38] = cl(lv[38] + 2 * trim.get(str(base + k0), 0), 0, 84)   # 38 = LEVEL
        gv = glob(v)
        if 'fm_dly' in v: gv[11:14] = list(v['fm_dly'])
        pres.append((s, gv, lv)); fullidx.append(base + k0)

if FM1:
    cats.append(('DRUMS 2', len(pres), 10)); pres += drum_presets(drums.PRESETS[10:]); fullidx += [-1] * 10
    # in der Liste direkt hinter DRUMS zeigen (Indizes bleiben hinten)
    d2 = cats.pop(); cats.insert([c[0] for c in cats].index('DRUMS') + 1, d2)
# Kompakt: je Preset nur die Abweichungen von den Grundwerten aus kaskade.c
# (Programmspeicher des FM-1 ist knapp). Paare (Parameter, Wert), 0xff = Ende;
# Parameter 0..42 = Stimmen-Ebene, 64+i = Instrument.
blob, offs = [], []
for s_, gv, lv in pres:
    offs.append(len(blob))
    blob += [ord(ch) for ch in s_.ljust(12)]
    for i, v in enumerate(lv):
        if v != LDEF[i]: blob += [i, v]
    for i, v in enumerate(gv):
        if i != 9 and v != GDEF[i]: blob += [64 + i, v]
    blob.append(255)
o = ['/* Erzeugt von tools/kaskade/gen_presets.py – nicht von Hand ändern. */',
     'enum { KP_COUNT = %d, KP_CATEGORIES = %d, KP_BYTES = %d };' % (len(pres), len(cats), len(blob)),
     'struct kp_category { const char *name; uint8_t first, size; };',
     '_Static_assert(KG_COUNT == 16 && KL_COUNT == 43, "Preset-Tabelle passt nicht zu kaskade.h");',
     'static const struct kp_category kp_categories[KP_CATEGORIES] = {']
o += ['    {"%s", %d, %d},' % c for c in cats] + ['};']
o.append('static const uint8_t kp_data[KP_BYTES] = {')
for i in range(0, len(blob), 32): o.append('    ' + ','.join(map(str, blob[i:i + 32])) + ',')
o.append('};')
json.dump(fullidx, open(os.path.join(here, 'kp_map.json'), 'w'))
dst = os.path.join(here, '..', '..', 'app', 'kaskade_presets.inc')
open(dst, 'w').write('\n'.join(o) + '\n')
print(len(pres), 'Presets,', len(cats), 'Kategorien,', len(blob), 'Bytes')
