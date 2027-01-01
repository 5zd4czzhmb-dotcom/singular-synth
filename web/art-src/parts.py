"""Carves the controls out of the same matter as the skull: knob caps, knob rings, frames and a tile of engraved bone.
Everything is a height map lit by one lamp from above, so that a cap can turn while its light stays still.
Run: python3 web/art-src/parts.py   (writes web/src/art/{cap,ring,frame,cell,bone}.webp)"""
import os
import numpy as np
from PIL import Image, ImageFilter
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "art")
S = 3                                                    # supersampling
step = lambda a, b, x: (lambda u: u * u * (3 - 2 * u))(np.clip((x - a) / (b - a), 0, 1))
GREEN = np.array([.37, .94, .71])

def light(h, scale, tint, glow=0., rough=18, wrap=False):
    """height in pixels -> lit metal-bone; glow: 0..1 map of light that comes out of the grooves"""
    gy, gx = (((np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 2, (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2) if wrap else np.gradient(h))
    nx, ny, nz = -gx * scale, -gy * scale, np.ones_like(h); n = np.sqrt(nx * nx + ny * ny + 1); nx, ny, nz = nx / n, ny / n, nz / n
    key = np.clip(-.42 * nx - .68 * ny + .60 * nz, 0, 1); rim = np.clip(.55 * nx + .62 * ny + .25 * nz, 0, 1) ** 2
    half = np.array([-.24, -.39, .89]); spec = np.clip(nx * half[0] + ny * half[1] + nz * half[2], 0, 1) ** rough
    c = np.asarray(tint)[None, None] * (.10 + .95 * key[..., None] ** 1.25) + spec[..., None] * np.array([.30, .36, .34]) + rim[..., None] * np.array([.02, .15, .11])
    g = np.asarray(glow)
    return c if g.ndim == 0 else c * (1 - .5 * g[..., None]) + GREEN * g[..., None]

def save(rgb, a, name, size, q=90):
    im = Image.fromarray((np.dstack([np.clip(rgb, 0, 1), np.clip(a, 0, 1)]) * 255).astype("uint8"), "RGBA").resize(size, Image.LANCZOS)
    im.save(os.path.join(OUT, name + ".webp"), quality=q, method=6); print(name, im.size, os.path.getsize(os.path.join(OUT, name + ".webp")) // 1024, "KB"); return im

def polar(n):
    y, x = (np.mgrid[:n, :n] + .5) / n * 2 - 1; return np.hypot(x, y), np.arctan2(y, x)

def cap(turn, n):
    """six-fold, like the drawing on the forehead: 24 pictures over a sixth of a turn are enough for the whole circle"""
    r, t = polar(n); t = t - turn; px = n / 2
    knurl = .5 + .5 * np.cos(30 * t); band = step(.80, .84, r) * (1 - step(.93, .99, r))
    h = .30 * np.sqrt(np.clip(1 - (r * .93) ** 2, 0, 1))                                # dome
    h += .035 * band * (knurl ** .6) - .05 * np.exp(-((r - .785) / .022) ** 2)            # ribbed edge, like the cables
    lines = [np.abs(r * np.cos(t - k * np.pi / 3) - .365) for k in range(6)]; star = np.exp(-(np.min(lines, 0) / .021) ** 2) * (1 - step(.715, .735, r)) * step(.25, .30, r); h -= .034 * star     # the star of the forehead
    hexa = r * np.cos((t + np.pi / 6) % (np.pi / 3) - np.pi / 6); field = (hexa * .55 + r * .45) * 9.5 + .55 * np.cos(6 * t); fine = np.exp(-(((field % 1) - .5) / .17) ** 2) * step(.27, .33, r) * (1 - step(.68, .75, r)) * (1 - star); h -= .013 * fine   # bone lines around it
    iris = 1 - step(.215, .25, r); h += .05 * np.exp(-((r - .245) / .03) ** 2) - .07 * iris * (1 - r / .25 * .4)
    glow = .50 * star * (1 - step(.3, .75, r) * .35) + iris * (.14 + .62 * np.exp(-(r / .085) ** 2) + .10 * (.5 + .5 * np.cos(18 * t)) * step(.08, .14, r))
    c = light(h * px, .95, [.315, .345, .335], np.clip(glow, 0, .95)); shade = 1 - .62 * step(.90, 1., r)
    return c * shade[..., None], 1 - step(.975, .995, r)

def caps(f=176):
    sheet = Image.new("RGBA", (f * 6, f * 4))
    for k in range(24):
        c, a = cap(k * np.pi / 72, f * S); sheet.paste(Image.fromarray((np.dstack([np.clip(c, 0, 1), a]) * 255).astype("uint8"), "RGBA").resize((f, f), Image.LANCZOS), (f * (k % 6), f * (k // 6)))
    p = os.path.join(OUT, "cap.webp"); sheet.save(p, quality=78, method=6); print("cap", sheet.size, os.path.getsize(p) // 1024, "KB"); return sheet

def ring(f=352):
    """the seat of the knob: a dark channel for the light and a twisted root around it, open at the bottom"""
    n = f * S; r, t = polar(n); r = r * 54; px = n / 108; a = (np.degrees(t) - 135) % 360; on = step(-1, 5, a) * (1 - step(265, 271, a)); gap = np.minimum(np.abs(a - 270), np.abs(a - 360)); ends = np.exp(-((np.minimum(a, 360 - a)) / 5) ** 2) + np.exp(-((a - 270) / 5) ** 2)
    w = 3.1 + 1.3 * ends; d = (r - 48.3) / w; root = np.sqrt(np.clip(1 - d * d, 0, 1)) * np.clip(on + ends, 0, 1)
    twist = np.cos(46 * t + d * 1.5); h = root * (3.2 + .75 * twist) + .5 * root * np.cos(138 * t - d * 2)
    h -= 3.4 * step(34.5, 36.2, r) * (1 - step(43.6, 45.2, r)); h += 1.1 * np.exp(-((r - 33.4) / 1.1) ** 2)
    glow = .34 * np.clip(-twist - .35, 0, 1) * (root > .2) * root
    c = light(h * px, .62, [.31, .35, .34], glow); deep = step(34.5, 36.5, r) * (1 - step(43.4, 45, r)); c *= (1 - .80 * deep)[..., None]; c *= (1 - .55 * (r < 34))[..., None]
    alpha = np.maximum(1 - step(44.6, 45.4, r), np.clip(root * 3, 0, 1)); alpha = alpha * (r < 53.8); shadow = .5 * (1 - step(44, 53, r)); return save(c, np.maximum(alpha, shadow * .6), "ring", (f, f))

def box(x, y, w, h, rad):
    qx, qy = np.abs(x) - w + rad, np.abs(y) - h + rad; return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - rad   # < 0 inside

def frame(f=192):
    """nine-slice around the displays: a root runs along the edge and knots in the corners"""
    n = f * S; y, x = (np.mgrid[:n, :n] + .5) / S - f / 2; d = box(x, y, f / 2 - 3, f / 2 - 3, 20); corner = np.hypot(f / 2 - np.abs(x), f / 2 - np.abs(y))
    k = np.exp(-(corner / 30) ** 2); w = 3.0 + 4.6 * k; u = (d + w) / w; root = np.sqrt(np.clip(1 - u * u, 0, 1)); ang = np.arctan2(y, x)
    along = np.where(np.abs(x) > np.abs(y), y, x); tw = np.cos(along * 2 * np.pi / 12 + u * 1.6); vein = np.cos(u * 6.5 + 2.2 * np.sin(ang * 8)) * k
    h = root * (w * .8 + .7 * tw * (1 - k) + 1.7 * vein); inner = np.exp(-((d + 2 * w + 1.4) / 1.2) ** 2); h += .9 * inner
    glow = np.clip(-vein - .35, 0, 1) * .75 * (root > .15) + .22 * np.clip(-tw - .5, 0, 1) * (1 - k) * (root > .3)
    c = light(h * S, .55, [.29, .335, .325], glow); inside = d < -2 * w; fall = np.exp(np.clip(d + 2 * w, -60, 0) / 7)
    a = np.where(inside, .62 * fall, (root > 0) * 1.); a = np.maximum(a, .8 * inner * (d < 0)); return save(np.where(inside[..., None] & (inner < .3)[..., None], .01, c), a * (d < .4), "frame", (f, f))

def cell(f=96):
    """nine-slice of a small socket: the eye sockets of the steps, and the body of the buttons"""
    n = f * S; y, x = (np.mgrid[:n, :n] + .5) / S - f / 2; d = box(x, y, f / 2 - 2, f / 2 - 2, 17); w = 6.; u = (d + w) / w; root = np.sqrt(np.clip(1 - u * u, 0, 1)); ang = np.arctan2(y, x)
    h = root * (5.2 + .9 * np.cos(ang * 24 + u * 2)); inside = d < -2 * w; fall = np.exp(np.clip(d + 2 * w, -60, 0) / 9)
    c = light(h * S, .5, [.30, .345, .335], .28 * np.clip(-np.cos(ang * 24 + u * 2) - .5, 0, 1) * (root > .3)); a = np.where(inside, .75 * fall, (d < 0) * 1.); return save(np.where(inside[..., None], .01, c), a, "cell", (f, f))

def bone(f=420):
    """a tile without a seam: the lines that flow over the skull"""
    n = f * 2; y, x = (np.mgrid[:n, :n]) / n * 2 * np.pi; rng = np.random.default_rng(11); F = np.zeros((n, n))
    for _ in range(26):
        a, b = rng.integers(-4, 5, 2); m = np.hypot(a, b)
        if m: F += rng.normal() / m ** 1.15 * np.cos(a * x + b * y + rng.uniform(0, 2 * np.pi))
    F = F / F.std(); g = np.cos(2 * np.pi * F * 2.6); h = np.sign(g) * np.abs(g) ** .7; fine = np.cos(2 * np.pi * F * 7.8) * .16
    return save(light((h + fine) * 5.2, .5, [.27, .31, .30], .20 * np.clip(-h - .55, 0, 1), wrap=True), np.ones((n, n)), "bone", (f, f), 80)

if __name__ == "__main__":
    s, r, fr, ce, bo = caps(), ring(), frame(), cell(), bone(); o = Image.new("RGB", (1560, 820), (26, 32, 37))
    k = r.resize((400, 400)); o.paste(k, (0, 0), k); c = s.crop((0, 0, 176, 176)).resize((236, 236)); o.paste(c, (82, 82), c)
    o.paste(fr.resize((400, 400)), (420, 0), fr.resize((400, 400))); o.paste(ce.resize((300, 300)), (840, 0), ce.resize((300, 300))); o.paste(bo.convert("RGB"), (1140, 0)); q = s.resize((1056 * 400 // 704, 400)); o.paste(q, (0, 420), q); o.save("/tmp/parts.png")
