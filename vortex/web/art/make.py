#!/usr/bin/env python3
"""Cuts the interface pictures out of Theo's reference image. Usage: make.py <reference image, 1344 x 756>   (needs Pillow and numpy)"""
import sys, pathlib, numpy as np
from PIL import Image, ImageFilter
out = pathlib.Path(__file__).parent; ref = Image.open(sys.argv[1]).convert("RGB"); assert ref.size == (1344, 756); rng = np.random.default_rng(4)
def save(im, name, q): im.save(out / name, quality=q, method=6); print(name, (out / name).stat().st_size)
def grain(h, w, deep): n = rng.normal(0, 1, (h, w)); n = (n + np.roll(n, 1, 1) + np.roll(n, 2, 1)) / 1.7; return (n * deep)[..., None]
a = np.asarray(ref).astype(float)
def plate(x0, y0, x1, y1, ink):                                    # bare metal where live controls go
    h, w = y1 - y0, x1 - x0; edge = np.minimum.reduce([np.broadcast_to(np.arange(w), (h, w)), np.broadcast_to(np.arange(w)[::-1], (h, w)), np.broadcast_to(np.arange(h)[:, None], (h, w)), np.broadcast_to(np.arange(h)[::-1][:, None], (h, w))]); m = np.clip(edge / 7, 0, 1)[..., None]
    a[y0:y1, x0:x1] = a[y0:y1, x0:x1] * (1 - m) + (np.array(ink) + grain(h, w, 1.7)) * m
plate(908, 7, 1324, 76, (40, 38, 34)); plate(1312, 54, 1338, 80, (38, 36, 32))
im = Image.fromarray(np.clip(a, 0, 255).astype("uint8"))
big = im.resize((2688, 1512), Image.LANCZOS).filter(ImageFilter.UnsharpMask(2.2, 90, 2)); b = np.asarray(big).astype(float); big = Image.fromarray(np.clip(b + grain(1512, 2688, 1.6), 0, 255).astype("uint8"))
save(big, "rig.webp", 80); save(big.crop((880, 150, 1812, 900)), "dial.webp", 80); save(big.crop((40, 34, 720, 160)), "logo.webp", 84)
save(Image.fromarray(np.clip(np.array((35, 34, 31.)) + grain(256, 256, 1.5) + 0, 0, 255).astype("uint8")), "metal.webp", 88)
# knob: black skirt, turned metal cap lit from above
S = 240; y, x = np.mgrid[0:S, 0:S]; X, Y = (x - S / 2 + .5) / (S / 2), (y - S / 2 + .5) / (S / 2); r = np.hypot(X, Y); t = np.arctan2(Y, X); img = np.zeros((S, S, 4)); lit = np.clip(.5 - Y * .5, 0, 1)
skirt = 14 + 34 * lit * (.6 + .4 * np.cos(t * 44)); shine = .5 + .5 * np.cos(2 * (t + 1.2)); cap = 62 + 92 * shine ** 2 + 26 * lit + 9 * np.cos(r * 190); rim = 24 + 150 * lit ** 2
v = np.where(r < .60, cap, np.where(r < .66, rim, np.where(r < .70, 8, skirt))); img[..., 0] = v; img[..., 1] = v * .985; img[..., 2] = v * .95; img[..., 3] = np.clip((.985 - r) * S / 2.4, 0, 1) * 255
save(Image.fromarray(np.clip(img, 0, 255).astype("uint8")).resize((160, 160), Image.LANCZOS), "cap.webp", 90)
