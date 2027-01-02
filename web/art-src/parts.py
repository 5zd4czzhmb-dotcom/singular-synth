"""Carves the controls out of the same matter as the skull: knob caps, knob rings, frames and a tile of engraved bone.
Everything is a height map lit by one lamp from above.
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

def cap(f=320):
    """smooth and plain: a low dome of dark bone with a chamfered edge. It is round, so it never has to turn; the needle does"""
    n = f * S; r, t = polar(n); px = n / 2
    h = .20 * np.sqrt(np.clip(1 - (r * .80) ** 2, 0, 1)) - .085 * step(.80, .97, r) + .012 * np.exp(-((r - .79) / .03) ** 2)
    c = light(h * px, 1.15, [.27, .315, .305], rough=26) * (1 - .55 * step(.92, 1., r))[..., None]
    c += GREEN * (.05 * np.exp(-((r - .86) / .05) ** 2) * np.clip(.4 + .6 * np.sin(t), 0, 1))[..., None]      # a breath of green on the lower edge
    return save(c, 1 - step(.975, .995, r), "cap", (f, f))

def ring(f=352):
    """the seat of the knob: a dark channel for the light and a slim plain lip around it"""
    n = f * S; r, t = polar(n); r = r * 54; px = n / 108; w = 1.5; d = (r - 46.6) / w; lip = np.sqrt(np.clip(1 - d * d, 0, 1))
    h = lip * 1.5 - 3. * step(34.5, 36.5, r) * (1 - step(43.2, 45.1, r)); c = light(h * px, .55, [.22, .26, .25])
    c *= (1 - .84 * step(34, 36.5, r) * (1 - step(43.6, 45.1, r)))[..., None]; c *= (1 - .6 * (r < 34.5))[..., None]
    a = 1 - step(47.6, 48.2, r); return save(c, np.maximum(a, .32 * (1 - step(46, 53.5, r))), "ring", (f, f))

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
    cap(), ring(), frame(), cell(), bone()
