# Rendert alle Grafiken der Frontplatte (2x Auflösung) aus spec.py.
import math, os, json
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from scipy.ndimage import gaussian_filter, zoom
import spec as S

SC = 2
OUT = os.path.join(os.path.dirname(__file__), 'out')
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(37)
FR = '/usr/share/fonts/truetype/google-fonts/ofl/roboto/Roboto[wdth,wght].ttf'
FRI = '/usr/share/fonts/truetype/google-fonts/ofl/roboto/Roboto-Italic[wdth,wght].ttf'


def font(size, wght=500, wdth=75, italic=False):
    f = ImageFont.truetype(FRI if italic else FR, int(size * SC))
    f.set_variation_by_axes([wght, wdth])
    return f


def fbm(h, w, scales, amps):
    out = np.zeros((h, w), np.float32)
    for s, a in zip(scales, amps):
        n = gaussian_filter(rng.standard_normal((h, w)).astype(np.float32), s)
        n /= n.std() + 1e-9
        out += a * n
    return out


def save(img, name):
    img.save(os.path.join(OUT, name), optimize=True)


W, H = S.W * SC, S.H * SC
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)

# ---------------- Frontplatte: schwarzer Pulverlack ----------------
light = 1 + .22 * np.exp(-((yy / SC + 40) / 520) ** 2) - .08 * (xx / W - .5) ** 2
grain = fbm(H, W, [.6, 1.4, 40], [2.2, 1.2, 1.6])
base = 19 * light + grain
panel = np.stack([base, base * .985 + .2, base * .97 + .5], -1)

# Tastaturwanne
kb_top, kb_bot = 598 * SC, 800 * SC
well = (yy >= kb_top) & (yy < kb_bot)
wl = 9 + fbm(H, W, [.8], [1.2]) - 7 * np.exp(-(yy - kb_top) / (10 * SC)) * well
panel[well] = np.stack([wl, wl, wl * 1.02], -1)[well]
# Lippe der Frontplatte über der Tastatur
lip = (yy >= kb_top - 7 * SC) & (yy < kb_top)
t = (yy - (kb_top - 7 * SC)) / (7 * SC)
lipv = 26 + 30 * np.exp(-((t - .25) / .18) ** 2) - 18 * t
panel[lip] = np.stack([lipv] * 3, -1)[lip]
# vordere Leiste unter den Tasten
rail = yy >= kb_bot
rv = 16 + 22 * np.exp(-((yy - kb_bot) / (3 * SC)) ** 2) + grain * .8 - 6 * ((yy - kb_bot) / (20 * SC))
panel[rail] = np.stack([rv] * 3, -1)[rail]
# Filzstreifen
kx, ky, kw, kh = [v * SC for v in S.keys]
felt = (xx >= kx - 6 * SC) & (xx < kx + kw + 6 * SC) & (yy >= 603 * SC) & (yy < 616 * SC)
fib = fbm(H, W, [.5, 1.0], [10, 6])
fr = np.clip(78 + fib, 30, 140)
panel[felt] = np.stack([fr, fr * .16, fr * .22], -1)[felt]
# Ober- und Unterkante oben
panel[:3 * SC] *= np.linspace(1.6, 1.1, 3 * SC)[:, None, None]

img = np.clip(panel, 0, 255)

# ---------------- Druck (Siebdruck) als Maske ----------------
ink = Image.new('L', (W, H), 0)
d = ImageDraw.Draw(ink)
ao = Image.new('L', (W, H), 0)     # Schattenmaske (Ambient Occlusion)
da = ImageDraw.Draw(ao)
lab = font(13, 520)
small = font(12, 500)
leg = font(14, 640)


def ctext(x, y, s, f, anchor='mm'):
    d.text((x * SC, y * SC), s, font=f, fill=235, anchor=anchor)


for (x, y, w, h, title) in S.sections:
    d.rounded_rectangle([x * SC, y * SC, (x + w) * SC, (y + h) * SC], radius=7 * SC, outline=170, width=int(1.3 * SC))
    tw = d.textlength(title, font=leg)
    d.rectangle([(x + 9) * SC, (y - 2) * SC - 2, (x + 15) * SC + tw, (y + 2) * SC + 2], fill=0)
    d.text(((x + 12) * SC, y * SC), title, font=leg, fill=240, anchor='lm')

# Knöpfe: Skalen, Beschriftung, Schatten
bip = {'o2freq', 'feg', 'pmfe', 'pmo2', 'henv'}
for k in S.knobs:
    kid, x, y, sz, label = k[:5]
    side = k[5] if len(k) > 5 else None
    D = S.KS[sz]; r = D / 2
    r0, r1 = r + (5 if sz == 'L' else 3.5), r + (12 if sz == 'L' else 7.5)
    for i in range(11):
        a = math.radians(-135 + 27 * i)
        rr1 = r1 + (3 if (i in (0, 10) or (kid in bip and i == 5)) else 0)
        sx, sy = math.sin(a), -math.cos(a)
        d.line([((x + sx * r0) * SC, (y + sy * r0) * SC), ((x + sx * rr1) * SC, (y + sy * rr1) * SC)], fill=215, width=int(1.5 * SC) if sz == 'L' else int(1.2 * SC))
    if side == 'left':
        d.text(((x - r - 12) * SC, y * SC), label, font=lab, fill=235, anchor='rm')
    else:
        ctext(x, S.knob_label_y(y, sz), label, lab)
    da.ellipse([(x - r * 1.04 + 1.5) * SC, (y - r * 1.04 + 3) * SC, (x + r * 1.04 + 1.5) * SC, (y + r * 1.04 + 3) * SC], fill=255)

leds = []
for (sid, x, y, opts, label) in S.sels:
    n = len(opts); y0 = y - (n - 1) * S.LED_DY / 2
    for i, o in enumerate(opts):
        ly = y0 + i * S.LED_DY
        leds.append((x + 21, ly))
        d.text(((x + 29) * SC, ly * SC), o, font=small, fill=225, anchor='lm')
    ctext(x + 18, y0 + (n - 1) * S.LED_DY + 21, label, lab)
    da.rounded_rectangle([(x - 12) * SC, (y - 10) * SC, (x + 14) * SC, (y + 15) * SC], radius=4 * SC, fill=200)
for (tid, x, y, label) in S.togs:
    d.text(((x + 25) * SC, y * SC), label, font=lab, fill=235, anchor='lm')
    da.rounded_rectangle([(x - 18) * SC, (y - 11) * SC, (x + 20) * SC, (y + 15) * SC], radius=4 * SC, fill=200)
for (px, py) in S.targets:
    bw, bh = S.TB
    da.rounded_rectangle([(px - bw / 2) * SC, (py - bh / 2 + 1) * SC, (px + bw / 2 + 1) * SC, (py + bh / 2 + 4) * SC], radius=4 * SC, fill=210)
ctext(175, 329, 'Edit voice', small)
for (px, py) in S.targets[1:]:
    leds.append((px, S.TGT_LED_Y))
for (px, py) in S.presets:
    bw, bh = S.PB
    da.rounded_rectangle([(px - bw / 2) * SC, (py - bh / 2 + 1) * SC, (px + bw / 2 + 1) * SC, (py + bh / 2 + 4) * SC], radius=4 * SC, fill=210)
for k, (x, y, w, h, t) in S.buttons.items():
    if k in ('panic', 'pow'):
        continue
    da.rounded_rectangle([(x - w / 2) * SC, (y - h / 2 + 1) * SC, (x + w / 2 + 1) * SC, (y + h / 2 + 4) * SC], radius=4 * SC, fill=210)
for k, (x, y, w, h, t) in S.wheels.items():
    ctext(x + w / 2, y + h + 12, t, lab)
ctext(162, 699, 'Octave', small)

# Markenzeichen
bf = font(38, 820, 75, True)
d.text((62 * SC, 46 * SC), 'Kaskade', font=bf, fill=245, anchor='ls')
tw = d.textlength('Kaskade', font=bf)
d.text((62 * SC + tw + 12 * SC, 45 * SC), S.SUBTITLE, font=font(15, 520), fill=150, anchor='ls')

inkA = np.asarray(ink, np.float32) / 255
inkA *= np.clip(1 - .18 * np.abs(fbm(H, W, [.7], [1])), .5, 1)   # leicht unregelmäßiger Druck
ink_col = np.array([226, 221, 210], np.float32)
aoA = gaussian_filter(np.asarray(ao, np.float32) / 255, 3.2 * SC)
img = img * (1 - .78 * aoA[..., None])
img = img * (1 - inkA[..., None]) + ink_col * inkA[..., None]

# ---------------- LED-Fassungen ----------------
def disc(cx, cy, r):
    return np.clip(r - np.hypot(xx - cx, yy - cy), 0, 1)


for (lx, ly) in leds:
    cx, cy = lx * SC, ly * SC
    ring = disc(cx, cy, 4.2 * SC)
    core = disc(cx, cy, 3.0 * SC)
    img = img * (1 - ring[..., None]) + np.array([4, 4, 4]) * ring[..., None]
    shade = np.clip(1 - np.hypot(xx - cx + 1 * SC, yy - cy + 1 * SC) / (3 * SC), 0, 1)
    col = np.stack([45 + 40 * shade, 8 + 8 * shade, 7 + 6 * shade], -1)
    img = img * (1 - core[..., None]) + col * core[..., None]

# ---------------- Räder-Mulden ----------------
for k, (x, y, w, h, t) in S.wheels.items():
    m = (xx >= (x - 3) * SC) & (xx < (x + w + 3) * SC) & (yy >= (y - 3) * SC) & (yy < (y + h + 3) * SC)
    img[m] = img[m] * .25
    m2 = (xx >= x * SC) & (xx < (x + w) * SC) & (yy >= y * SC) & (yy < (y + h) * SC)
    img[m2] = 3

# ---------------- LCD-Rahmen ----------------
lx, ly, lw, lh = [v * SC for v in S.lcd]
b = 7 * SC
m = (xx >= lx - b) & (xx < lx + lw + b) & (yy >= ly - b) & (yy < ly + lh + b)
edge = np.minimum.reduce([xx - (lx - b), (lx + lw + b) - xx, yy - (ly - b), (ly + lh + b) - yy])
bez = 10 + 14 * np.clip(1 - edge / (2.5 * SC), 0, 1) * (yy > ly + lh / 2) - 6 * np.clip(1 - edge / (2.5 * SC), 0, 1) * (yy <= ly + lh / 2)
img[m] = np.stack([bez] * 3, -1)[m]
inner = (xx >= lx) & (xx < lx + lw) & (yy >= ly) & (yy < ly + lh)
img[inner] = [10, 18, 60]

# ---------------- Schrauben ----------------
for (sx, sy) in [(51, 20), (S.W - 51, 20), (51, 586), (S.W - 51, 586)]:
    cx, cy = sx * SC, sy * SC
    rr = np.hypot(xx - cx, yy - cy) / (5.2 * SC)
    m = rr < 1.15
    sh = np.clip(1 - rr, 0, 1)
    nx, ny = (xx - cx) / (5.2 * SC), (yy - cy) / (5.2 * SC)
    lam = np.clip(.55 - .5 * nx - .6 * ny, 0, 1.2)
    v = 60 + 110 * lam * (rr < 1)
    slot = ((np.abs(xx - cx) < .6 * SC) | (np.abs(yy - cy) < .6 * SC)) & (rr < .75)
    v = np.where(slot, 25, v)
    v = np.where(rr >= 1, img[..., 0] * .4, v)
    img[m] = np.stack([v, v * .98, v * .95], -1)[m]

# ---------------- Holzwangen (Nussbaum) ----------------
def wood(w, h, seed):
    r2 = np.random.default_rng(seed)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    warp = gaussian_filter(r2.standard_normal((h, w)), (220, 30)) * 900 + gaussian_filter(r2.standard_normal((h, w)), (40, 2)) * 14
    g = np.sin((x + warp) * .42 + 2 * np.sin(y / 410.0)) * .5 + .5
    g2 = np.sin((x + warp * 1.3) * 1.9) * .5 + .5
    pores = gaussian_filter(r2.standard_normal((h, w)), (7, .5))
    pores = (pores < -.12).astype(np.float32) * .35
    t = .55 * g + .25 * g2 + .2 * gaussian_filter(r2.standard_normal((h, w)), (90, 6)) * 6
    t = np.clip(t, 0, 1)
    c0, c1, c2 = np.array([46, 22, 10]), np.array([104, 56, 28]), np.array([146, 88, 46])
    col = np.where(t[..., None] < .5, c0 + (c1 - c0) * (t[..., None] / .5), c1 + (c2 - c1) * ((t[..., None] - .5) / .5))
    col = col * (1 - pores[..., None])
    u = (x + .5) / w
    shape = .55 + .65 * np.sin(np.clip(u, 0, 1) * np.pi) ** .6
    hl = np.exp(-((u - .38) / .12) ** 2) * 55 * (.6 + .4 * np.cos(y / h * 3))
    return col * shape[..., None] + hl[..., None] * np.array([1, .85, .7])


cw = 40 * SC
for side, x0, seed in (('l', 0, 3), ('r', W - cw, 9)):
    wd = wood(cw, H, seed)
    if side == 'r':
        wd = wd[:, ::-1]
    img[:, x0:x0 + cw] = wd
    # Schatten der Wange auf die Platte
    sh = np.exp(-np.arange(14 * SC) / (5 * SC))
    if side == 'l':
        img[:, cw:cw + 14 * SC] *= (1 - .55 * sh)[None, :, None]
    else:
        img[:, W - cw - 14 * SC:W - cw] *= (1 - .55 * sh[::-1])[None, :, None]

# abgerundete Außenecken
alpha = np.ones((H, W), np.float32)
R = 18 * SC
for (cx, cy) in [(R, R), (W - R, R), (R, H - R), (W - R, H - R)]:
    cm = ((xx < R) if cx == R else (xx >= W - R)) & ((yy < R) if cy == R else (yy >= H - R))
    alpha[cm] = np.clip(R - np.hypot(xx - cx, yy - cy), 0, 1)[cm]
bg = np.array([214, 208, 198], np.float32)  # Hintergrund für JPEG-Ecken (Web überdeckt mit Seitenfarbe)
Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(os.path.join(OUT, 'panel_sq.jpg'), quality=92, subsampling=0, optimize=True)
out = img * alpha[..., None] + bg * (1 - alpha[..., None])
Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).save(os.path.join(OUT, 'panel.jpg'), quality=90, subsampling=0, optimize=True)
Image.fromarray((alpha * 255).astype(np.uint8)).resize((S.W, S.H)).save(os.path.join(OUT, 'panel_alpha.png'))

# ---------------- Knöpfe: Drehebene + feste Lichtebene ----------------
def knob(sz):
    D = S.KS[sz]
    N = int(D * SC * 4)            # 4x Supersampling
    pad = 1.0
    y, x = (np.mgrid[0:N, 0:N].astype(np.float32) + .5) / N * 2 - 1
    x *= pad; y *= pad
    r = np.hypot(x, y); th = np.arctan2(x, -y)
    rc = .70
    grooves = 72 if sz == 'L' else 36
    ridge = .5 + .5 * np.cos(grooves * th)
    ridge = ridge ** 3
    alb = np.where(r < rc, 30.0, 18 + 30 * ridge * np.clip((r - rc) / .05, 0, 1))
    alb += np.where(r < rc, 3 * np.sin(r * 180) * (r > .1), 0)   # feine Drehrillen
    # Zeiger
    pw = .06 if sz == 'L' else .085
    pt = (np.abs(x) < pw / 2) & (y < -.10) & (y > -rc + .05)
    pt |= np.hypot(x, y + rc - .05) < pw / 2
    col = np.stack([alb] * 3, -1)
    col[pt] = [238, 235, 226]
    edge = np.clip((1 - r) * N / 4, 0, 1)
    rot = np.dstack([col, edge * 255])
    rot = Image.fromarray(np.clip(rot, 0, 255).astype(np.uint8), 'RGBA').resize((N // 4, N // 4), Image.LANCZOS)
    # Licht: Höhenfeld -> Normalen
    h = np.where(r < rc, 1 - .10 * (r / rc) ** 2, .84 - np.where(r > .9, .9 * ((r - .9) / .1) ** 2, 0))
    h = gaussian_filter(h, N * .006)
    gy, gx = np.gradient(h, 2 / N)
    nx, ny, nz = -gx * .35, -gy * .35, np.ones_like(h)
    nl = np.sqrt(nx ** 2 + ny ** 2 + nz ** 2); nx /= nl; ny /= nl; nz /= nl
    L = np.array([-.42, -.62, .66]); L /= np.linalg.norm(L)
    dif = np.clip(nx * L[0] + ny * L[1] + nz * L[2], 0, 1) / L[2]
    Hh = L + np.array([0, 0, 1]); Hh /= np.linalg.norm(Hh)
    spec = np.clip(nx * Hh[0] + ny * Hh[1] + nz * Hh[2], 0, 1) ** 60 * .9
    broad = np.exp(-(((x + .28) / .5) ** 2 + ((y + .35) / .4) ** 2)) * .22 * (r < rc)
    s = dif + spec + broad - .12 * np.clip(x + y, 0, 2)
    rim = np.exp(-((r - .985) / .02) ** 2) * np.clip(-(x * .6 + y * .8), 0, 1) * .5
    s += rim
    white = np.clip(s - 1, 0, 1); black = np.clip(1 - s, 0, 1) * .85
    a = np.where(s >= 1, white, black)
    c = np.where(s >= 1, 255, 0)
    li = np.dstack([c, c, c, a * 255 * edge])
    li = Image.fromarray(np.clip(li, 0, 255).astype(np.uint8), 'RGBA').resize((N // 4, N // 4), Image.LANCZOS)
    return rot, li


for sz in S.KS:
    rot, li = knob(sz)
    save(rot, f'knob_{sz}_rot.png'); save(li, f'knob_{sz}_light.png')

# ---------------- Gummitasten ----------------
def pad(w, h, pressed=False, led=False):
    N = 4
    W2, H2 = int(w * SC * N), int(h * SC * N)
    y, x = np.mgrid[0:H2, 0:W2].astype(np.float32)
    rr = 4 * SC * N
    dx = np.maximum(np.maximum(rr - x, x - (W2 - 1 - rr)), 0)
    dy = np.maximum(np.maximum(rr - y, y - (H2 - 1 - rr)), 0)
    dist = rr - np.hypot(dx, dy)          # >0 innen
    inside = np.clip(dist / N, 0, 1)
    hgt = np.clip(dist / (3.2 * SC * N), 0, 1) ** .5
    gy, gx = np.gradient(gaussian_filter(hgt, N))
    nx, ny = -gx * N * 2.2, -gy * N * 2.2
    nz = np.ones_like(nx); nl = np.sqrt(nx ** 2 + ny ** 2 + 1)
    lam = np.clip((-.42 * nx - .62 * ny + .66) / nl, 0, 1) / .66
    top = 1 - .25 * (y / H2)
    v = (46 if not pressed else 36) * lam * top
    v += (10 if not pressed else 5) * np.exp(-((y / H2 - .18) / .14) ** 2) * (dist > 3 * SC * N)
    v += 2.5 * gaussian_filter(rng.standard_normal(v.shape), N * .6) * 3
    col = np.stack([v, v, v * 1.02], -1)
    if led:
        cx, cy = W2 / 2, H2 / 2
        rl = np.hypot(x - cx, y - cy)
        ring = rl < 4.6 * SC * N; core = rl < 3.2 * SC * N
        col[ring] = [6, 6, 6]; col[core] = [52, 10, 8]
    img = np.dstack([col, inside * 255])
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), 'RGBA').resize((W2 // N, H2 // N), Image.LANCZOS)


pads = {'preset': S.PB, 'sel': (24, 24), 'tog': (36, 24), 'wide': (100, 24), 'oct': (38, 30), 'top': (78, 30), 'tgt': S.TB, 'small': (52, 24)}
for name, (w, h) in pads.items():
    save(pad(w, h, False, name == 'tog'), f'btn_{name}.png')
    save(pad(w, h, True, name == 'tog'), f'btn_{name}_dn.png')

# ---------------- LED-Leuchten ----------------
N = 32 * SC
y, x = np.mgrid[0:N, 0:N].astype(np.float32) - N / 2 + .5
r = np.hypot(x, y) / SC
core = np.clip(3.2 - r, 0, 1)
halo = np.exp(-(r / 4.5) ** 2) * .75 + np.exp(-(r / 10) ** 2) * .25
hot = np.clip(1 - r / 2.2, 0, 1)
rgb = np.stack([255 * np.ones_like(r), 70 + 150 * hot, 50 + 120 * hot], -1)
a = np.clip(np.maximum(core, halo), 0, 1)
save(Image.fromarray(np.dstack([rgb, a * 255]).astype(np.uint8), 'RGBA'), 'led_on.png')

# ---------------- Tasten ----------------
kwid = S.keys[2] / S.WHITES
def key(white, down):
    N = 3
    w = int(round((kwid - 1.2 if white else kwid * .6) * SC * N)); h = int(round((S.keys[3] if white else S.keys[3] * .61) * SC * N))
    y, x = (np.mgrid[0:h, 0:w].astype(np.float32) + .5)
    u, v = x / w, y / h
    if white:
        lipH = (9 if not down else 6) * SC * N
        base = np.array([241, 237, 227], np.float32)
        sh = .96 + .04 * (1 - v) - .06 * (np.abs(u - .5) * 2) ** 6
        lipm = y > h - lipH
        sh = np.where(lipm, .80 - .12 * ((y - (h - lipH)) / lipH), sh)
        sh += np.where(lipm & (y < h - lipH + 1.2 * SC * N), .12, 0)
        sh *= (.93 if down else 1)
        sh -= .25 * np.clip(1 - y / (14 * SC * N), 0, 1) ** 2   # Schatten unter der Leiste
        col = base * sh[..., None]
        corner = np.ones_like(u)
        rr = 3 * SC * N
        cm = y > h - rr
        for cx in (rr, w - rr):
            m = cm & ((x < rr) if cx == rr else (x > w - rr))
            corner[m] = np.clip(rr - np.hypot(x - cx, y - (h - rr)), 0, 1)[m]
        a = corner
    else:
        bev = 3.2 * SC * N; front = (11 if not down else 7) * SC * N
        inx = np.minimum(x, w - x); top_face = (inx > bev) & (y < h - front)
        val = np.where(top_face, 34 + 10 * (1 - v), 14 + 10 * np.clip(inx / bev, 0, 1))
        val = np.where(y >= h - front, 22 - 10 * ((y - (h - front)) / front) + 6 * (inx > bev), val)
        val += np.where(top_face, 26 * np.exp(-((u - .32) / .1) ** 2) * (1 - v) ** 2, 0)
        val *= (.85 if down else 1)
        col = np.stack([val] * 3, -1)
        a = np.ones_like(u)
        m = int(6 * SC * N)
        big = np.zeros((h + m, w + m, 4), np.float32)
        sha = np.zeros((h + m, w + m), np.float32); sha[int(2*SC*N):h + int(4*SC*N), int(2*SC*N):w + int(3*SC*N)] = 1
        sha = gaussian_filter(sha, 2.2 * SC * N) * (.55 if not down else .35)
        big[..., 3] = sha * 255
        big[:h, :w, :3] = col; big[:h, :w, 3] = 255
        return Image.fromarray(np.clip(big, 0, 255).astype(np.uint8), 'RGBA').resize(((w + m) // N, (h + m) // N), Image.LANCZOS)
    img = np.dstack([col, a * 255])
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), 'RGBA').resize((w // N, h // N), Image.LANCZOS)


for wkey, nm in ((True, 'white'), (False, 'black')):
    save(key(wkey, False), f'key_{nm}.png'); save(key(wkey, True), f'key_{nm}_dn.png')

# ---------------- Räder ----------------
ww, wh = 32 * SC, 152 * SC
y, x = np.mgrid[0:wh * 3, 0:ww].astype(np.float32)
rid = 24 + 9 * np.clip(np.sin(y / (2.2 * SC)) * 3, 0, 1) + 3 * gaussian_filter(rng.standard_normal(y.shape), 1)
save(Image.fromarray(np.stack([rid] * 3, -1).astype(np.uint8)), 'wheel_ridges.png')
y, x = np.mgrid[0:wh, 0:ww].astype(np.float32)
edgex = np.clip(np.minimum(x, ww - x) / (7 * SC), 0, 1) ** 1.5
curv = np.cos((y / wh - .5) * np.pi * .96)
hl = np.exp(-((y / wh - .42) / .2) ** 2) * .13 * edgex
dark = (1 - curv ** .7) * .95 + (1 - edgex) * .5
a = np.clip(np.maximum(hl, dark), 0, 1)
c = np.where(hl > dark, 255, 0)
save(Image.fromarray(np.dstack([c, c, c, np.clip(a, 0, 1) * 255]).astype(np.uint8), 'RGBA'), 'wheel_shade.png')

# ---------------- LCD-Glas ----------------
lw, lh = S.lcd[2] * SC, S.lcd[3] * SC
y, x = np.mgrid[0:lh, 0:lw].astype(np.float32)
g = np.clip(.10 - ((x / lw) * .6 + (y / lh) * .5 - .25) * .25, 0, .14) * (x / lw + .2 > y / lh * 1.1)
edge = np.minimum.reduce([x, lw - x, y, lh - y]) / SC
shadow = np.clip(1 - edge / 6, 0, 1) ** 2 * .6
rgba = np.dstack([np.where(shadow > g, 0, 255) * np.ones_like(x)] * 3 + [np.maximum(g, shadow) * 255])
save(Image.fromarray(rgba.astype(np.uint8), 'RGBA'), 'lcd_glass.png')

json.dump(S.dump(), open(os.path.join(OUT, 'spec.json'), 'w'))
print('ok', sorted(os.listdir(OUT)))
