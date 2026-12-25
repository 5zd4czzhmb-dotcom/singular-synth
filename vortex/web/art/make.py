#!/usr/bin/env python3
"""Cuts the interface pictures out of the reference image. Usage: make.py <reference image>   (needs Pillow and numpy)"""
import sys, pathlib, numpy as np
from PIL import Image, ImageFilter
out = pathlib.Path(__file__).parent; im = Image.open(sys.argv[1]).convert("RGB"); cx, cy = 672, 385
# the moving part: the spiral arms alone, on transparency, edges feathered between two of its cables
R = 178; a = im.crop((cx - R, cy - R, cx + R, cy + R)).resize((760, 760), Image.LANCZOS).filter(ImageFilter.UnsharpMask(2, 60, 2)); y, x = np.mgrid[0:760, 0:760]; r = np.hypot(x - 379.5, y - 379.5) / 380
m = np.clip((.985 - r) / .13, 0, 1); a.putalpha(Image.fromarray((m * m * (3 - 2 * m) * 255).astype("uint8"))); a.save(out / "rotor.webp", quality=84, method=6)
# the housing that stays still, without the name plate of the reference
b = im.crop((112, 138, 1232, 756)); b = b.resize((1400, round(618 * 1.25)), Image.LANCZOS); b.save(out / "housing.webp", quality=76, method=6)
for f in ("rotor.webp", "housing.webp"): print(f, (out / f).stat().st_size)
