#!/usr/bin/env python3
"""Draws the header: the original skull, pixel for pixel, in the middle of a forest of roots and cables drawn here in the same light.
   python3 banner.py  ->  ../src/art/banner.webp      (needs numpy and Pillow)
   The picture is as high as the original (406 pixels) and twice the size it has on screen: nothing is enlarged on a fine display."""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
H, HALF = 406, 2100                                # one half is drawn, x = distance from the centre, then mirrored
W = HALF * 2
S = 1.0                                            # the original is used at its own size
src = Image.open(os.path.join(HERE, "skull-wide-source.webp")).convert("RGB")
smooth = lambda t: np.clip(t, 0, 1) ** 2 * (3 - 2 * np.clip(t, 0, 1))
MINT, GREEN, CYAN, VIOLET = [np.array(c, np.float32) for c in ([95, 240, 182], [60, 215, 130], [70, 190, 225], [140, 120, 235])]
yy, xx = np.mgrid[0:H, 0:HALF].astype(np.float32)
rng = np.random.default_rng(11)


def blur(a, r):
    """Gaussian, by resizing the work down for the wide ones."""
    out = []
    for c in (a[..., None] if a.ndim == 2 else a).transpose(2, 0, 1):
        pad = int(r * 3) + 1
        p = np.pad(c, pad, mode="edge"); k = np.exp(-np.arange(-pad + 1, pad) ** 2 / (2 * r * r)); k /= k.sum(); n = p.shape
        size = [n[0] + len(k), n[1] + len(k)]
        for ax in (0, 1):
            m = size[ax]; f = np.fft.rfft(p, m, axis=ax); g = np.fft.rfft(k, m); f *= g[:, None] if ax == 0 else g[None]
            p = np.fft.irfft(f, m, axis=ax); p = np.take(p, range(pad - 1, pad - 1 + n[ax]), axis=ax)
        out.append(p[pad:-pad, pad:-pad])
    o = np.array(out, np.float32).transpose(1, 2, 0)
    return o[..., 0] if a.ndim == 2 else o


# smooth noise that repeats, read at any place
GRID = rng.random((64, 64)).astype(np.float32)
def noise(u, v):
    i, j = np.floor(u).astype(int), np.floor(v).astype(int); a, b = smooth(u - i), smooth(v - j); g = lambda p, q: GRID[p % 64, q % 64]
    return (g(i, j) * (1 - a) + g(i + 1, j) * a) * (1 - b) + (g(i, j + 1) * (1 - a) + g(i + 1, j + 1) * a) * b


def curve(points):
    """Catmull-Rom, a sample every pixel; positions and distance travelled."""
    p = np.array([points[0]] + list(points) + [points[-1]], np.float64); out = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        t = np.linspace(0, 1, max(2, int(np.hypot(*(c - b)))), endpoint=False)[:, None]
        out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    out = np.concatenate(out + [p[-1:]]); return out, np.concatenate([[0], np.cumsum(np.hypot(*np.diff(out, axis=0).T))])


CABLES = []                                        # read by branches.py: points, radius at both ends, branch, strength, kind
rgb = np.zeros((H, HALF, 3), np.float32)
glow = np.zeros((H, HALF, 3), np.float32)


def near(points, r0, r1, reach):
    """For every pixel close to the curve: signed distance to its middle over the radius, distance along it, radius, direction."""
    c, s = curve(points); rad = r0 + (r1 - r0) * (s / s[-1]) ** 1.15; d = np.gradient(c, axis=0); d /= np.hypot(*d.T)[:, None] + 1e-6
    q = np.full((H, HALF), 99., np.float32); along, r, tx, ty = [np.zeros((H, HALF), np.float32) for _ in range(4)]; r += 1; R = int(max(r0, r1) * reach) + 3
    for k in range(0, len(c), 32):
        part = slice(k, k + 33); x0, x1 = int(c[part, 0].min()) - R, int(c[part, 0].max()) + R; y0, y1 = int(c[part, 1].min()) - R, int(c[part, 1].max()) + R
        x0, x1, y0, y1 = max(0, x0), min(HALF, x1), max(0, y0), min(H, y1)
        if x0 >= x1 or y0 >= y1: continue
        w = np.s_[y0:y1, x0:x1]; dx, dy = xx[w][..., None] - c[part, 0], yy[w][..., None] - c[part, 1]; d2 = np.hypot(dx, dy); i = d2.argmin(-1); pick = lambda a: np.take_along_axis(a, i[..., None], -1)[..., 0]
        t = d[part][i]; side = np.sign(pick(dx) * -t[..., 1] + pick(dy) * t[..., 0]); rr = rad[part][i]; v = pick(d2) / rr; m = v < np.abs(q[w])
        for a, b in ((q, v * np.where(side == 0, 1, side)), (along, s[part][i]), (r, rr), (tx, t[..., 0]), (ty, t[..., 1])): a[w][m] = b[m]
    return q, along, r, tx, ty, s[-1]


def cable(points, r0, r1, depth, seed, branch, twist=1.0, force=.85, kind="root", birth=150.):
    """depth 0 = far in the mist, 1 = in front."""
    global rgb
    CABLES.append((points, r0, r1, branch, force, kind))
    q, s, r, tx, ty, length = near(points, r0, r1, 4); far = np.abs(q); tip = smooth((length - s) / 260) * smooth((s - 4) / birth)
    cover = np.clip((1 - far) * r + .5, 0, 1) * np.clip(tip * 1.6, 0, 1)
    # what lies behind falls into shadow, a little lower than the cable
    sh = np.exp(-(np.clip(far - .55, 0, 9) / .95) ** 2) * tip * (.55 + .3 * depth); g = int(2 + r0 * .3); sh[g:] = sh[:-g].copy(); rgb *= (1 - sh)[..., None]
    a = np.arcsin(np.clip(q, -1, 1))
    def skin(a, s):                                # strands twisted around each other, cracked bark between them
        u = a * 1.55 + s / (r0 * 5.5) * twist + seed; strand = np.abs(np.sin(u * 1.5)) ** .7
        return strand * .62 + .5 * noise(a * 3.2 + s / (r0 * 2.2) * twist + seed * 7, s / (r0 * 2.6) + seed) + .32 * noise(a * 8 + s / (r0 * 1.1) * twist, s / (r0 * .9) + seed * 3) + .16 * noise(a * 17 + s / (r0 * .7), s / (r0 * .42))
    h = skin(a, s); e = .09; ga = (skin(a + e, s) - h) / e; gs = (skin(a, s + e * r0) - h) / e
    nz = np.cos(a); bump = .62 * np.clip(r / 7, .25, 1); nq = q * 1. - ga * bump * nz; nt = -gs * bump * .8; nz = np.clip(nz, .05, 1)
    # from the cable to the picture
    nx, ny = nq * -ty + nt * tx, nq * tx + nt * ty; n = np.sqrt(nx ** 2 + ny ** 2 + nz ** 2); nx, ny, nz = nx / n, ny / n, nz / n
    hollow = np.clip(h * 1.15 - .12, .12, 1.15)
    lit = lambda l: np.clip((nx * l[0] + ny * l[1] + nz * l[2]) / np.sqrt(sum(v * v for v in l)), 0, 1)
    key, shine = lit((-.25, -.85, .55)), lit((-.15, -.6, .9)) ** 26
    dx, dy = -xx, 150 - yy; dist = np.hypot(dx, dy) + 1; back = np.clip((nx * dx / dist + ny * dy / dist) * .9 + nz * .22, 0, 1) * np.exp(-dist / 620)   # the green light of the skull itself
    under = lit((.1, .9, .25)) ** 2
    col = np.array([74, 90, 86.]) * (key ** 1.25 * hollow * .95 + .045)[..., None] + np.array([150, 182, 172.]) * (shine * hollow ** 2 * .62)[..., None]
    col = col + MINT * (back * hollow * .8)[..., None] + np.array([12, 52, 47.]) * (under * hollow * .8)[..., None]
    col *= np.clip(1.25 - far ** 4 * .8, 0, 1)[..., None] * (.30 + .70 * depth)
    col = col * (.55 + .45 * depth) + np.array([10, 24, 24.]) * (1 - depth)
    rgb = rgb * (1 - cover[..., None]) + col * cover[..., None]


def fibre(points, r0, r1, tint, light, branch):
    """A living fibre: light inside a thin glassy sheath."""
    global rgb, glow
    CABLES.append((points, r0 + 2, r1 + 2, branch, 1., "fibre"))
    q, s, r, *_, length = near(points, r0, r1, 5); far = np.abs(q); tip = smooth((length - s) / 420) * smooth(s / 190)
    pulse = .35 + .65 * (.5 + .5 * np.sin(s / 118 + branch * 5)) ** 2 * (.6 + .4 * noise(s / 60 + branch, s * 0 + 3)); body = np.clip((1 - far) * r + .5, 0, 1) * tip; core = np.exp(-(far * 2.1) ** 2) * tip
    rgb *= (1 - np.exp(-(np.clip(far - .6, 0, 9) / 1.1) ** 2) * tip * .7)[..., None]
    rgb += tint * (body * (.16 + .75 * pulse * light))[..., None] + np.array([190, 255, 228.]) * (core * pulse ** 2 * light * .8)[..., None]
    glow += tint * (core * pulse * light)[..., None] * 1.1


def road(r, x, y, far, drop=0., wild=1.):
    """Points of a root that leaves (x, y) outwards: slow bends, a curl now and then."""
    p, a = [(x, y)], r.uniform(-.25, .25) + drop
    while p[-1][0] < far:
        step = r.uniform(62, 120); a = a * .62 + r.normal(0, .42) * wild + (203 - p[-1][1]) / 900; a = np.clip(a, -.85, .85); p.append((p[-1][0] + step * np.cos(a), p[-1][1] + step * np.sin(a)))
    return p


# ---- the depth of the forest: mist, then roots from the farthest to the nearest
mist = np.zeros((H, HALF), np.float32)
for k, a in ((150, .5), (70, .3), (32, .2)): mist += a * noise(xx / k + k, yy / (k * .55) + k)
heart = np.exp(-((xx / 620) ** 2 + ((yy - 150) / 230) ** 2)); wide = np.exp(-(xx / 1350) ** 2)
air = np.array([9, 14, 16.]) + np.array([5, 34, 27.]) * (heart * (.3 + .9 * mist))[..., None] + np.array([5, 21, 25.]) * (wide * mist ** 1.5)[..., None]
rgb += air.astype(np.float32)
# circles of sacred geometry, barely there
ring = np.zeros((H, HALF), np.float32); d0 = np.hypot(xx, yy - 160)
for R in (430, 560, 575, 740, 930, 945): ring += np.exp(-((d0 - R) / 1.1) ** 2)
ang = np.arctan2(yy - 160, xx); ring += np.exp(-((d0 - 655) / 14) ** 2) * (np.cos(ang * 180) > .55) * .5 + np.exp(-((d0 - 1040) / 9) ** 2) * (np.cos(ang * 240) > .7) * .4
rgb += MINT * (ring * .11 * np.exp(-d0 / 900))[..., None]
r = np.random.default_rng(29)
for k in range(46):                                # far, out of focus
    x = r.uniform(250, 1500); cable(road(r, x, r.uniform(-30, H + 30), x + r.uniform(500, 1000), wild=1.2), r.uniform(4, 9), 1.2, r.uniform(.05, .25), k, 20 + k, force=.35)
rgb = blur(rgb, 2.2); veil = np.array([12, 30, 30.]) * (.35 + .8 * mist)[..., None]; rgb = rgb * .72 + veil * .28
for k in range(20):                                # middle
    x = r.uniform(330, 1100); cable(road(r, x, r.uniform(0, H - 40), x + r.uniform(700, 1100)), r.uniform(7, 13), 2, r.uniform(.4, .62), 60 + k, 70 + k, force=.6)
rgb = blur(rgb, .7)
STARTS = [(330, 40, 12), (380, 96, 14), (430, 150, 15), (400, 205, 13), (350, 236, 12), (300, 20, 10)]
ENDS = [1900, 1750, 1980, 1700, 1850, 1500]
mains = []
for k, ((x, y, rad), far) in enumerate(zip(STARTS, ENDS)):   # the great roots, leaving where those of the original leave
    p = road(r, x, y, far, wild=.8); mains.append(p)
    for b in range(3):                             # thinner ones let go of them
        i = r.integers(1, max(2, len(p) - 5)); x1, y1 = p[i]; cable(road(r, x1, y1, x1 + r.uniform(260, 620), r.choice([-.7, .7]), 1.1), rad * .5, 1.2, .72, 200 + k * 5 + b, 1 + k + .15 * (b + 1), force=.8)
    cable(p, rad, 4, .88 + .03 * k, 300 + k * 3.3, 1 + k, twist=1 if k % 2 else -1)
for k, (x, y, far, tint, light) in enumerate([(330, 70, 1900, MINT, 1.), (340, 240, 1700, GREEN, .9), (420, 120, 1980, CYAN, .75), (500, 190, 1500, MINT, .9), (560, 40, 1650, VIOLET, .7), (600, 230, 1950, CYAN, .5), (640, 160, 1400, GREEN, .7)]):
    fibre(road(r, x, y, far, wild=.75), 3.4 if k < 2 else 2.2, 1, tint, light, 110 + k)
# spores in the air
for _ in range(150):
    x, y, z = r.uniform(300, 2000), r.uniform(0, H), r.random() ** 3; s = .7 + 2.4 * z; x0, x1, y0, y1 = int(max(0, x - 12)), int(min(HALF, x + 13)), int(max(0, y - 12)), int(min(H, y + 13)); w = np.s_[y0:y1, x0:x1]
    rgb[w] += [MINT, CYAN, GREEN][int(r.integers(3))] * (np.exp(-((xx[w] - x) ** 2 + (yy[w] - y) ** 2) / (2 * s * s)) * (.55 - .32 * z))[..., None]
rgb += blur(glow, 5) * .75 + blur(glow, 20) * .9
rgb *= (1 - .55 * smooth((xx - 700) / 1000))[..., None]                                     # calmer under the controls
rgb *= (1 - .6 * smooth((yy - 285) / 120) * smooth((xx - 150) / 200))[..., None]            # and under the tabs
rgb = np.clip(255 * (1 - np.exp(-np.clip(rgb, 0, None) / 255 * 1.35)) / (1 - np.exp(-1.35)), 0, 255)

# ---- the original, untouched inside its own outline
m = Image.new("L", (1370, 406), 0)
ImageDraw.Draw(m).polygon([(95, 96), (335, 58), (300, -40), (1070, -40), (1035, 58), (1275, 96), (1175, 262), (938, 262), (888, 338), (482, 338), (432, 262), (195, 262)], fill=255)
soft = np.asarray(m.filter(ImageFilter.GaussianBlur(24)), np.float32) / 255
dx = np.abs(np.arange(1370) - 685.)
soft = smooth(soft * 1.7 - .55) * (1 - smooth((dx - 400) / 190))
core = Image.new("L", (1370, 406), 0)
ImageDraw.Draw(core).polygon([(548, 0), (822, 0), (838, 90), (826, 200), (800, 262), (788, 330), (745, 384), (700, 402), (670, 402), (625, 384), (582, 330), (570, 262), (544, 200), (532, 90)], fill=255)
soft = np.maximum(soft, np.asarray(core.filter(ImageFilter.GaussianBlur(3)), np.float32) / 255)
face = np.asarray(src, np.float32)
full = np.concatenate([rgb[:, ::-1], rgb], 1)
x0 = HALF - 685; a = soft[..., None]
full[:, x0:x0 + 1370] = full[:, x0:x0 + 1370] * (1 - a) + face * a
alpha = np.broadcast_to(1 - smooth((np.abs(np.arange(W) + .5 - HALF) - 1500) / 580), (H, W))  # melts into the chassis
out = Image.fromarray(np.dstack([np.clip(full, 0, 255), alpha * 255]).astype(np.uint8), "RGBA")
if __name__ == "__main__":
    out.save(os.path.join(HERE, "..", "src", "art", "banner.webp"), quality=90, method=6)
