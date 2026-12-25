#!/usr/bin/env python3
"""Draws the header banner: the original skull, pixel for pixel (only resized), with its cables carried on to both edges.
   python3 banner.py  ->  ../src/art/banner.webp      (needs numpy and Pillow)"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 4000, 240                                  # twice the size on screen
src = Image.open(os.path.join(HERE, "skull-wide-source.webp")).convert("RGB")
S = H / 406.0                                     # the source is 1370 x 406 and the skull sits at x = 685
HALF = W // 2
X = np.arange(HALF, dtype=np.float32)             # one half is drawn, x = distance from the centre, then mirrored
Y = np.arange(H, dtype=np.float32)[:, None]
smooth = lambda t: np.clip(t, 0, 1) ** 2 * (3 - 2 * np.clip(t, 0, 1))
MINT, GREEN, CYAN, VIOLET = np.array([95, 240, 182.]), np.array([70, 205, 120.]), np.array([70, 190, 215.]), np.array([128, 118, 220.])

PATHS = None


def half(seed):
    r = np.random.default_rng(seed)
    rgb = np.zeros((H, HALF, 3), np.float32)
    alpha = np.zeros((H, HALF), np.float32)
    glow = np.zeros((H, HALF, 3), np.float32)

    def wave(x0, x1, y0, y1, amp, turns):
        """A height for every x: leaves y0, wanders, arrives at y1."""
        u = np.clip((X - x0) / (x1 - x0), 0, 1)
        y = y0 + (y1 - y0) * smooth(u)
        for k in range(3):
            y = y + amp / (1 + k) * np.sin(2 * np.pi * (turns * (1 + .8 * k) * u + r.random())) * smooth(u * 4) * (1 - .3 * u)
        return y

    def cable(x0, x1, y, rad, kind, light=1.0, tint=MINT):
        nonlocal rgb, alpha, glow
        if PATHS is not None:
            PATHS.append((x0, x1, np.array(y, np.float32), rad, kind))   # read by branches.py
        u = np.clip((X - x0) / (x1 - x0), 0, 1)
        rr = rad * (1 - .62 * u ** 1.3) + .5
        slope = np.gradient(y)
        cos = 1 / np.sqrt(1 + slope ** 2)
        d = (Y - y) * cos / rr
        inside = np.clip((1 - np.abs(d)) * rr + .5, 0, 1) * ((X >= x0) & (X <= x1))
        fade = smooth((X - x0) / 130) * (1 - smooth((X - x1 + 420) / 420))
        # contact shadow on what lies behind
        sh = np.exp(-np.clip(np.abs((Y - y - rr * .7) / (rr * 1.9)), 0, 9) ** 2) * fade * ((X >= x0) & (X <= x1)) * .6
        rgb *= (1 - sh)[..., None]
        nz = np.sqrt(np.clip(1 - d ** 2, 0, 1))
        arc = np.cumsum(1 / cos)
        if kind == "fibre":
            core = np.exp(-(d * 1.15) ** 2)
            col = tint[None, None] * (.25 + .85 * core)[..., None] + 120 * (np.exp(-(d * 3.2) ** 2))[..., None] * light
            fade = fade * (.55 + .45 * np.sin(arc / 190 + rad * 9) ** 2)
            glow += (tint / 255)[None, None] * (inside * fade * core * light)[..., None] * 255
        else:
            lam = .16 + .62 * np.clip(nz * .72 - d * .62, 0, 1) + .55 * np.clip(nz * .75 - d * .66, 0, 1) ** 14
            if kind == "ribbed":
                period = max(5.0, rad * .95)
                lam = lam * (.62 + .38 * np.clip(1.6 * np.cos(2 * np.pi * arc / period) + .7, 0, 1))
            else:                                  # bark: strands twisted around the axis, like the cables of the original
                a = np.arcsin(np.clip(d, -1, 1))
                lam = lam * (.72 + .28 * np.sin(a * 5 + arc / (rad * 1.6))) * (.9 + .1 * np.sin(a * 11 - arc / 9))
            col = np.array([84, 110, 104.])[None, None] * lam[..., None] * 1.3
            rim = np.clip(d, 0, 1) ** 3 * nz ** .5     # light coming from the glowing fibres below
            col = col + tint[None, None] * (rim * .55 * light)[..., None]
        a = inside * fade
        rgb = rgb * (1 - a[..., None]) + col * a[..., None]
        alpha = np.maximum(alpha, np.maximum(a, sh * .8))

    def node(x, y, tint, size=3.0):
        g = np.exp(-((X - x) ** 2 + (Y - y) ** 2) / (2 * size ** 2))
        nonlocal rgb, alpha, glow
        rgb = rgb + (tint[None, None] * .8 + 90) * g[..., None]; alpha = np.maximum(alpha, g); glow += tint[None, None] * g[..., None] * 1.5

    tints = [MINT, GREEN, MINT, CYAN, GREEN, CYAN, MINT, VIOLET]
    # back: thin dark roots filling the depth
    for k in range(34):
        x0 = r.uniform(100, 420) if k % 2 else r.uniform(300, 900); x1 = min(HALF - 1, x0 + r.uniform(700, 1500))
        cable(x0, x1, wave(x0, x1, r.uniform(15, H - 40), r.uniform(-10, H + 10), r.uniform(14, 40), r.uniform(.8, 2.2)), r.uniform(2.5, 6), "bark", .25, tints[k % 8])
        rgb *= .95
    # middle: the main conduits, leaving where the original ones leave
    starts = [(205, 14, 10), (225, 46, 12), (240, 72, 14), (225, 104, 13), (205, 132, 12), (170, 150, 10), (180, 4, 9)]
    ends = [30, 14, 96, 70, 188, 150, 120]
    for k, (x0, y0, rad) in enumerate(starts):
        x1 = r.uniform(1500, 1980)
        y = wave(x0, x1, y0, ends[k], r.uniform(24, 44), r.uniform(1.2, 2.2))
        cable(x0, x1, y, rad, "ribbed" if k % 3 == 1 else "bark", .8, tints[k])
        for b in range(2):                         # each one lets go of thinner branches
            xb = r.uniform(x0 + 250, x1 - 500); yb = float(np.interp(xb, X, y)); xe = min(HALF - 1, xb + r.uniform(400, 800))
            cable(xb, xe, wave(xb, xe, yb, r.uniform(0, H), r.uniform(6, 16), r.uniform(.6, 1.4)), rad * .42, "bark", .6, tints[(k + b) % 8])
    # front: living fibres
    for k in range(8):
        x0 = r.uniform(170, 300); x1 = r.uniform(1350, 1990)
        y = wave(x0, x1, r.uniform(20, 165), r.uniform(8, H - 14), r.uniform(26, 50), r.uniform(1.1, 2.6))
        cable(x0, x1, y, r.uniform(1.0, 2.2), "fibre", .42 if k % 3 else .7, tints[k % 8])
        for _ in range(2):
            xn = r.uniform(x0 + 200, x1 - 350); node(xn, float(np.interp(xn, X, y)), tints[k % 8], r.uniform(2, 3.4))
    return rgb, alpha, glow


def blur(a, rad):
    k = np.exp(-np.arange(-3 * rad, 3 * rad + 1) ** 2 / (2 * rad ** 2)); k /= k.sum()
    for axis in (0, 1):
        a = np.apply_along_axis(lambda v: np.convolve(v, k, "same"), axis, a)
    return a


L = R = half(7)
rgb, alpha, glow = [np.concatenate([a[:, ::-1], b], 1) for a, b in zip(L, R)]
rgb = np.clip(rgb + blur(glow, 4) * .6 + blur(glow, 14) * .5, 0, 255)
alpha = np.maximum(alpha, np.clip((blur(glow, 12) * .7).max(-1) / 90, 0, .8))
xs = np.abs(np.arange(W) - W / 2)
edge = 1 - smooth((xs - 1250) / 720)                # melts into the chassis
low = 1 - smooth((Y - H * .80) / (H * .2)) * .85
alpha = np.clip(alpha * edge * low, 0, 1)
rgb *= (.95 - .35 * smooth((xs - 500) / 1200))[None, :, None]

# the original, inside its own outline
w = round(1370 * S)
face = np.asarray(src.resize((w, H), Image.LANCZOS), np.float32)
m = Image.new("L", (1370, 406), 0)
d = ImageDraw.Draw(m)
d.polygon([(70, 92), (300, 58), (232, 0), (1138, 0), (1070, 58), (1300, 92), (1200, 270), (948, 270), (895, 343), (475, 343), (422, 270), (170, 270)], fill=255)
soft = np.asarray(m.filter(ImageFilter.GaussianBlur(20)).resize((w, H), Image.LANCZOS), np.float32) / 255
dx = np.abs(np.arange(w) / S - 685)
soft = np.clip(soft * 1.5 - .3, 0, 1) * (1 - smooth((dx - 330) / 330))
core = Image.new("L", (1370, 406), 0)
ImageDraw.Draw(core).polygon([(548, 0), (822, 0), (838, 90), (826, 200), (800, 262), (788, 330), (745, 384), (700, 402), (670, 402), (625, 384), (582, 330), (570, 262), (544, 200), (532, 90)], fill=255)
core = np.asarray(core.filter(ImageFilter.GaussianBlur(3)).resize((w, H), Image.LANCZOS), np.float32) / 255
soft = np.maximum(soft, core)
x0 = W // 2 - round(685 * S)
a = soft[..., None]
rgb[:, x0:x0 + w] = rgb[:, x0:x0 + w] * alpha[:, x0:x0 + w, None] * (1 - a) + face * a
al = alpha[:, x0:x0 + w].copy()
out_a = np.clip(soft + al * (1 - soft), 0, 1)
rgb[:, x0:x0 + w] /= np.maximum(out_a, 1e-3)[..., None]
alpha[:, x0:x0 + w] = out_a
out = Image.fromarray(np.dstack([np.clip(rgb, 0, 255), alpha * 255]).astype(np.uint8), "RGBA")
out.save(os.path.join(HERE, "..", "src", "art", "banner.webp"), quality=86, method=6)
