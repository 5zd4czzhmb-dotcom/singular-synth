#!/usr/bin/env python3
"""The plates of KICK BOOSTER and BASS BOOSTER, from the letters of title.webp: one word of the first line goes, the other takes the middle.
The metal under them is made from the bare strip between the two words. Writes title-kick.webp and title-bass.webp. Needs Pillow and numpy."""
import pathlib
import numpy as np
from PIL import Image, ImageFilter
here = pathlib.Path(__file__).parent; plate = np.asarray(Image.open(here / "title.webp").convert("RGB"), "f4"); H, W, _ = plate.shape
TOP, FOOT, LEFT, RIGHT = 11, 67, 20, 450; WORDS = {"kick": (21, 213), "bass": (222, 449)}; dice = np.random.default_rng(3)
bare = plate[TOP:FOOT, 211:225]; rows = np.array(Image.fromarray(bare.mean(1, keepdims=True).astype("u1")).filter(ImageFilter.GaussianBlur(2)), "f4"); grain = bare - bare.mean((0, 1)); 
def cloud(blur): x = np.asarray(Image.fromarray((dice.random((FOOT - TOP, RIGHT - LEFT)) * 255).astype("u1")).filter(ImageFilter.GaussianBlur(blur)), "f4"); return (x - x.mean()) / x.std()
metal = np.repeat(bare.mean((0, 1))[None, None], FOOT - TOP, 0).repeat(RIGHT - LEFT, 1) + (.55 * cloud(.6) + .5 * cloud(3) + .4 * cloud(8))[..., None] * grain.std() * .6 - 7
def feather(h, w, by): y, x = np.mgrid[0:h, 0:w]; return np.clip(np.minimum(np.minimum(x + 1, w - x), np.minimum(y + 1, h - y)) / by, 0, 1)[..., None]
for name, (a, b) in WORDS.items():
    out = plate.copy(); f = feather(FOOT - TOP, RIGHT - LEFT, 10); f[:3] *= np.array([.2, .5, .8])[:, None, None]; out[TOP:FOOT, LEFT:RIGHT] = out[TOP:FOOT, LEFT:RIGHT] * (1 - f) + metal * f
    word = plate[TOP:FOOT, a:b]; f = feather(FOOT - TOP, b - a, 4); at = round(W / 2 - (b - a) / 2); out[TOP:FOOT, at:at + b - a] = out[TOP:FOOT, at:at + b - a] * (1 - f) + word * f
    Image.fromarray(out.clip(0, 255).astype("u1")).save(here / f"title-{name}.webp", quality=90, method=6)
