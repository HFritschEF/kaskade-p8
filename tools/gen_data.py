# Erzeugt Source/Params.h und web/data.js aus tools/library.py (+ tools/levels.json für die Lautheit).
import json, os, subprocess, sys
sys.path.insert(0, os.path.dirname(__file__))
import library as LB
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
P = [dict(id=p[0], name=p[1], sec=p[2], kind=p[3], min=p[4], max=p[5], d=p[6], log=bool(p[7]), fmt=p[8], opts=p[9] if len(p) > 9 else [], vals=p[10] if len(p) > 10 else []) for p in LB.PARAMS]
ids = [p['id'] for p in P]
defaults = {p['id']: p['d'] for p in P}
lib = {'defaults': defaults, 'cats': [{'name': c, 'presets': [{'name': n, 'v': v} for n, v in items]} for c, items in LB.presets()]}
for c in lib['cats']:
    assert len(c['presets']) == 10, c['name']
    for pr in c['presets']:
        for k in pr['v']: assert k in ids, (pr['name'], k)
tmp = os.path.join(R, 'tools/.lib.json'); json.dump(lib, open(tmp, 'w'))
if '--measure' in sys.argv or not os.path.exists(os.path.join(R, 'tools/levels.json')):
    lv = subprocess.check_output(['node', os.path.join(R, 'tools/normalize.js'), tmp]).decode()
    open(os.path.join(R, 'tools/levels.json'), 'w').write(lv)
levels = json.load(open(os.path.join(R, 'tools/levels.json')))
for c, lc in zip(lib['cats'], levels):
    for pr, l in zip(c['presets'], lc['levels']):
        assert pr['name'] == l['name']; pr['v']['plev'] = l['plev']
os.remove(tmp)
# ---------- Web ----------
open(os.path.join(R, 'web/data.js'), 'w').write('const PDEF=' + json.dumps(P, ensure_ascii=False) + ';\nconst LIB=' + json.dumps(lib['cats'], ensure_ascii=False) + ';\nconst GLOBALS=' + json.dumps(LB.GLOBAL) + ';\n')
# ---------- C++ ----------
def cs(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
fmtmap = {'hz': 'Hz', 'sec': 'Sec', 'pct': 'Pct', 'semi': 'Semi', 'oct': 'Oct', 'drive': 'Drive', 'wave': 'Wave', 'cents': 'Cents', 'bip': 'Bip', 'bpm': 'Bpm', 'db': 'Db', '': 'None'}
kindmap = {'knob': 'Knob', 'choice': 'Choice', 'toggle': 'Toggle'}
rows = []
for p in P:
    opts = '{ ' + ', '.join(cs(o) for o in p['opts']) + ' }' if p['opts'] else '{}'
    vals = '{ ' + ', '.join(repr(float(v)) for v in p['vals']) + ' }' if p['vals'] else '{}'
    rows.append(f"        {{ {p['id']}, {cs(p['id'])}, {cs(p['name'])}, {cs(p['sec'])}, Kind::{kindmap[p['kind']]}, {float(p['min'])!r}, {float(p['max'])!r}, {float(p['d'])!r}, {str(p['log']).lower()}, Fmt::{fmtmap[p['fmt']]}, {opts}, {vals} }},")
cats = []
for c in lib['cats']:
    ps = []
    for pr in c['presets']:
        kv = ', '.join('{%s, %r}' % (cs(k), float(v)) for k, v in pr['v'].items())
        ps.append(f"            {{ {cs(pr['name'])}, {{ {kv} }} }},")
    cats.append(f"        {{ {cs(c['name'])}, {{\n" + '\n'.join(ps) + "\n        } },")
glob = ' || '.join(f'i == {g}' for g in LB.GLOBAL)
h = open(os.path.join(R, 'tools/Params.h.in')).read()
h = h.replace('@PARAMS@', '\n'.join(rows)).replace('@LIBRARY@', '\n'.join(cats)).replace('@GLOBAL@', glob)
open(os.path.join(R, 'Source/Params.h'), 'w').write(h)
tot = sum(len(c['presets']) for c in lib['cats'])
print(f'{len(P)} Parameter, {len(lib["cats"])} Kategorien, {tot} Presets')
