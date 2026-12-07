#!/usr/bin/env python3
"""Erzeugt app/kaskade_presets.inc aus der Kaskade-P8-Bibliothek (library.py + levels.json).
Die Werte werden auf die Reglerstellungen der FM-1-Version abgebildet."""
import json, math, os, re, sys
here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, here)
import library as L

D = {p[0]: p[6] for p in L.PARAMS}
trim_f = os.path.join(here, 'fm_trim.json')
trim = json.load(open(trim_f)) if os.path.exists(trim_f) else {}
lev = {(c['cat'], l['name']): l['plev'] for c in json.load(open(os.path.join(here, 'levels.json'))) for l in c['levels']}

def cl(v, lo, hi): return max(lo, min(hi, int(round(v))))
def lg(v, lo, ratio, steps): return cl(steps * math.log(max(v, lo) / lo) / math.log(ratio), 0, steps)

def layer(v, cat, name):
    g = lambda k: v.get(k, v.get(k + '_', D[k])) if k != 'as' else v.get('as_', v.get('as', D['as']))
    f = g('o2freq'); semi = cl(f, -7, 7)
    hc = g('hcut')
    out = [
        cl(g('o1oct') + 1, 0, 3), cl(g('o1wave') * 20, 0, 60), cl(g('o2oct') + 1, 0, 3),
        semi + 7, cl((f - semi) * 100 + 50, 0, 100), cl(g('o2wave') * 20, 0, 60), cl(g('sync'), 0, 1),
        cl(g('m1') * 100, 0, 100), cl(g('msub') * 100, 0, 100), cl(g('m2') * 100, 0, 100), cl(g('mnoise') * 100, 0, 100), cl(g('mfb') * 100, 0, 100),
        lg(g('cut'), 20, 1000, 127), cl(g('res') * 100, 0, 100), lg(g('drive'), 1, 12, 100), cl(g('slope') - 1, 0, 3),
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
    return out

def glob(v):
    g = lambda k: v.get(k, D[k])
    return [cl(g('mode'), 0, 3), cl(g('mvoices') - 4, 0, 2), cl(g('udet') * 100, 0, 60), cl(g('dist') * 100, 0, 100),
            cl(g('spread') * 100, 0, 100), cl(g('fxa'), 0, 3), cl(g('fxam') * 100, 0, 100),
            lg(g('fxar'), .05, 200, 127), cl(g('fxad') * 100, 0, 100), 89, {2: 0, 7: 1, 12: 2}.get(g('bendr'), 0)]

def short(n):
    n = n.upper()
    if len(n) <= 12: return n
    w = n.split()
    while len(' '.join(w)) > 12 and any(len(x) > 4 for x in w):
        i = max(range(len(w)), key=lambda k: len(w[k])); w[i] = w[i][:len(w[i]) - 1]
    return ' '.join(w)[:12]

cats, pres, names = [], [], set()
for cname, plist in L.LIBRARY:
    cats.append((cname.upper(), len(pres), len(plist)))
    for nm, v in plist:
        s = short(nm); k = 2
        while s in names: s = s[:10] + str(k); k += 1
        names.add(s)
        lv = layer(v, cname, nm); lv[-1] = cl(lv[-1] + 2 * trim.get(str(len(pres)), 0), 0, 84)
        pres.append((s, glob(v), lv))

o = ['/* Erzeugt von tools/kaskade/gen_presets.py – nicht von Hand ändern. */',
     'enum { KP_COUNT = %d, KP_CATEGORIES = %d };' % (len(pres), len(cats)),
     'struct kp_category { const char *name; uint8_t first, size; };',
     'struct kp_preset { char name[13]; uint8_t g[KG_COUNT]; uint8_t l[KL_COUNT]; };',
     '_Static_assert(KG_COUNT == 11 && KL_COUNT == 39, "Preset-Tabelle passt nicht zu kaskade.h");',
     'static const struct kp_category kp_categories[KP_CATEGORIES] = {']
o += ['    {"%s", %d, %d},' % c for c in cats] + ['};', 'static const struct kp_preset kp_presets[KP_COUNT] = {']
for s, gv, lv in pres:
    o.append('    {"%s", {%s}, {%s}},' % (s, ','.join(map(str, gv)), ','.join(map(str, lv))))
o.append('};')
dst = os.path.join(here, '..', '..', 'app', 'kaskade_presets.inc')
open(dst, 'w').write('\n'.join(o) + '\n')
print(len(pres), 'Presets,', len(cats), 'Kategorien')
