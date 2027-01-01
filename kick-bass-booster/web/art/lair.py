#!/usr/bin/env python3
"""The places behind the skull, finished: places.py gives the light and the distance, this adds the air, the fire under the skull, embers, and the skull's own cables out of the reference image (not in the repository).
Needs numpy, scipy and Pillow with WebP. Usage: lair.py <folder of places.py> <title image> [output folder] [style ...]"""
import pathlib, sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
here = pathlib.Path(__file__).parent; src = pathlib.Path(sys.argv[1]); to = pathlib.Path(sys.argv[3]) if len(sys.argv) > 3 else here
W, H = 1344, 556; y, x = np.mgrid[0:H, 0:W].astype("f4"); u, v = (x - W / 2) / (W / 2), y / H

# light: of the whole picture. air: its colour, the distance at which it hides half, how much it lies on the ground. fire: the glow under the skull. embers: how many
LOOK = {
    "progressive": dict(light=1.0, air=(.055, .016, .008), far=24, low=.4, fire=(.16, .016, .006), embers=40, hot=(1, .45, .2)),
    "twilight": dict(light=1.0, air=(.042, .012, .020), far=24, low=.9, fire=(.14, .007, .012), embers=16, hot=(1, .3, .3)),
    "forest": dict(light=1.0, air=(.058, .058, .040), far=17, low=.9, fire=(.13, .012, .006), embers=26, hot=(1, .45, .2)),
    "darkpsy": dict(light=1.0, air=(.045, .004, .004), far=18, low=.6, fire=(.15, .005, .004), embers=12, hot=(1, .2, .1)),
    "hitech": dict(light=1.0, air=(.040, .011, .011), far=20, low=.4, fire=(.13, .007, .006), embers=8, hot=(1, .3, .2)),
    "psycore": dict(light=1.0, air=(.11, .013, .004), far=20, low=.5, fire=(.24, .020, .005), embers=150, hot=(1, .45, .12)),
    "hypnotic": dict(light=1.0, air=(.026, .030, .037), far=26, low=.7, fire=(.09, .007, .008), embers=0, hot=(1, 1, 1)),
    "classic": dict(light=1.0, air=(.060, .027, .012), far=26, low=.5, fire=(.15, .018, .006), embers=36, hot=(1, .55, .25)),
    "experimental": dict(light=1.0, air=(.040, .008, .018), far=16, low=.3, fire=(.14, .005, .016), embers=20, hot=(1, .3, .4)),
}


def mist(seed, sizes=((4, .5), (9, .28), (20, .15), (50, .07))):
    rng = np.random.default_rng(seed); a = np.zeros((H, W), "f4")
    for n, part in sizes: a += part * np.asarray(Image.fromarray((rng.random((max(2, n // 2), n)) * 255).astype("u1")).resize((W, H), Image.BICUBIC), "f4") / 255
    return np.clip((a - .3) / .4, 0, 1)


def blur(a, r): return gaussian_filter(a, (r, r, 0) if a.ndim == 3 else r)


def whole(a):
    """The right half, and the same one seen in a mirror, as in the reference image."""
    half = np.stack([np.asarray(Image.fromarray(a[..., i]).resize((W // 2, H), Image.LANCZOS)) for i in range(a.shape[2])], 2); return np.concatenate([half[:, ::-1], half], 1)


def finish(name, ref):
    k = LOOK[name]; f = np.load(src / f"{name}.npz"); c = np.maximum(whole(f["rgb"]), 0) * k["light"]; z = whole(np.minimum(f["z"], 200)[..., None])[..., 0]; fog = mist(len(name) * 7 + 1); rng = np.random.default_rng(len(name))
    c += .5 * blur(np.minimum(np.maximum(c - .55, 0), 4), 9) + .25 * blur(np.minimum(np.maximum(c - .55, 0), 4), 32)                      # bright things bleed into the air
    thick = 1 - np.exp(-np.maximum(z - 5, 0) / k["far"] * .7 * (.45 + 1.1 * fog)); middle = np.exp(-(u / .62) ** 2 - ((v - .52) / .55) ** 2); shine = .35 + 1.0 * middle
    c = c * (1 - .8 * thick[..., None]) + np.array(k["air"], "f4") * (thick * shine)[..., None]
    c += np.array(k["air"], "f4") * (k["low"] * np.clip((v - .62) / .4, 0, 1) ** 1.3 * fog * .9)[..., None]                                # what lies on the ground
    c += np.array(k["fire"], "f4") * (np.exp(-(u / .36) ** 2 - ((v - .92) / .42) ** 2) * (.5 + .7 * fog))[..., None]
    for _ in range(k["embers"]):
        ex, ey = rng.normal(0, .42) * W / 2 + W / 2, H * (1 - rng.random() ** 1.4 * .95); r = rng.uniform(.5, 1.5); x0, x1, y0, y1 = int(max(0, ex - 9)), int(min(W, ex + 9)), int(max(0, ey - 9)), int(min(H, ey + 9))
        if x0 < x1 and y0 < y1: q = ((x[y0:y1, x0:x1] - ex) ** 2 + (y[y0:y1, x0:x1] - ey) ** 2) / r ** 2; c[y0:y1, x0:x1] += np.array(k["hot"], "f4") * (rng.uniform(.3, 1) * np.exp(-q) + .05 * np.exp(-q / 9))[..., None]
    c *= .8 * (1 - .55 * np.clip(np.abs(u) - .55, 0, 1) ** 1.2 - .25 * np.clip(.25 - v, 0, 1))[..., None]
    c = np.clip(c, 0, None); c = c * (2.51 * c + .03) / (c * (2.43 * c + .59) + .14); c = np.clip(c, 0, 1) ** (1 / 2.2)                       # film curve, then the screen
    c += .9 * (c - blur(c, 1.3)) + .35 * (c - blur(c, 14)); g = c.mean(2, keepdims=True); c = np.clip(g + (c - g) * .82, 0, 1)                         # crisp and a little dusty, as the drawing of the reference
    # the skull and the cables that hold it, cut softly out of the reference: they belong to every place
    a = np.exp(-np.clip((np.sqrt((u / .415) ** 2 + ((v - .44) / .74) ** 2) - .74) / .20, 0, None) ** 2 * 2); lum = ref.max(2); a = a * np.clip((lum - .035) / .10 + np.clip(1.25 - np.sqrt((u / .30) ** 2 + ((v - .48) / .56) ** 2), 0, 1) * 2, 0, 1); a = blur(a.astype("f4"), 1.1)[..., None]
    c = c * (1 - a) + ref * a; c += rng.normal(0, .006, c.shape[:2])[..., None]
    Image.fromarray((np.clip(c, 0, 1) * 255 + .5).astype("u1")).save(to / f"lair-{name}.webp", quality=72, method=6); return c


if __name__ == "__main__":
    ref = np.asarray(Image.open(sys.argv[2]).convert("RGB").crop((0, 200, 1344, 756)), "f4") / 255
    for name in sys.argv[4:] or LOOK:
        if (src / f"{name}.npz").exists(): finish(name, ref)
