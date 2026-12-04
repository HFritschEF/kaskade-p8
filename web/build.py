# Baut die Web-Version nach web/dist (index.html + assets) aus template.html, engine.js und art/out.
import os, shutil, glob
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W = os.path.join(R, 'web'); D = os.path.join(W, 'dist')
os.makedirs(os.path.join(D, 'assets'), exist_ok=True)
t = open(os.path.join(W, 'template.html')).read()
t = t.replace('/*DATA*/', open(os.path.join(W, 'data.js')).read()).replace('/*ENGINE*/', open(os.path.join(W, 'engine.js')).read()).replace('/*SPEC*/', open(os.path.join(R, 'art/out/spec.json')).read())
open(os.path.join(D, 'index.html'), 'w').write(t)
for f in glob.glob(os.path.join(R, 'art/out/*')):
    n = os.path.basename(f)
    if n in ('spec.json', 'panel_alpha.png', 'panel_sq.jpg'): continue
    shutil.copy(f, os.path.join(D, 'assets', n))
print('web/dist gebaut')
