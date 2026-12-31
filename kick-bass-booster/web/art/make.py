#!/usr/bin/env python3
"""Cuts the pictures of the interface out of the two reference images, which are not in the repository (Pillow with WebP). Usage: make.py <title image> <main page image>"""
import pathlib, random, sys
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter
here = pathlib.Path(__file__).parent; ref = Image.open(sys.argv[1]).convert("RGB"); main = Image.open(sys.argv[2]).convert("RGB")
ref.crop((437, 48, 907, 178)).save(here / "title.webp", quality=86, method=6)
ImageEnhance.Brightness(ref.crop((0, 206, 1344, 756))).enhance(.42).save(here / "texture.webp", quality=55, method=6)

# the whole skull with the scene around it, everything under the title plate: the scene stays dark, the skull lies over it at the same place, twice as fine
lair = ref.crop((0, 200, 1344, 756)); lit = Image.new("L", lair.size, 0); ImageDraw.Draw(lit).ellipse((372, -60, 972, 580), fill=255); Image.composite(lair, ImageEnhance.Brightness(lair).enhance(.58), lit.filter(ImageFilter.GaussianBlur(70))).save(here / "scene.webp", quality=74, method=6)
skull = ref.crop((437, 200, 907, 756)).resize((940, 1112), Image.LANCZOS).filter(ImageFilter.UnsharpMask(2.2, 70, 2)); w, h = skull.size; fade = Image.new("L", (w, h), 0); ImageDraw.Draw(fade).ellipse((-20, -60, w + 20, h + 40), fill=255); side = Image.new("L", (w, h), 0); ImageDraw.Draw(side).rectangle((44, 14, w - 45, h - 40), fill=255)
skull.putalpha(ImageChops.multiply(fade, side).filter(ImageFilter.GaussianBlur(17))); skull.save(here / "skull.webp", quality=84, method=6)

# fog, for the styles that have some: white, as thick as the noise says
random.seed(9); fog = Image.new("L", (672, 278), 0)
for size, part in ((5, .5), (11, .28), (25, .15), (60, .07)): layer = Image.new("L", (size, max(2, size // 3))); layer.putdata([random.randrange(256) for _ in range(layer.width * layer.height)]); fog = ImageChops.add(fog, layer.resize(fog.size, Image.BICUBIC).point(lambda v, part=part: int(v * part)))
fog = fog.point(lambda v: max(0, min(255, int((v - 96) * 2.6)))); mist = Image.new("RGBA", fog.size, "white"); mist.putalpha(fog); mist.save(here / "fog.webp", quality=50, method=6)

# the bone frame of the KICK panel, emptied: stretched around every panel with border-image
frame = main.crop((12, 137, 426, 531)); w, h = frame.size; random.seed(4); d = ImageDraw.Draw(frame)
plate = Image.new("RGB", (w, h)); px = plate.load()
for y in range(h):
    for x in range(w): v = 27 - 7 * y / h + random.uniform(-1.6, 1.6); px[x, y] = (int(v + 1), int(v), int(v))
hole = Image.new("L", (w, h), 0); ImageDraw.Draw(hole).rounded_rectangle((17, 15, w - 19, h - 19), 16, fill=255); hole = hole.filter(ImageFilter.GaussianBlur(1.2)); frame.paste(plate, (0, 0), hole)
edge = Image.new("L", (w, h), 0); ImageDraw.Draw(edge).rounded_rectangle((3, 3, w - 4, h - 4), 14, fill=255); frame.putalpha(edge.filter(ImageFilter.GaussianBlur(1.6))); frame.save(here / "frame.webp", quality=90, method=6)

# the engraved strip in the header of a panel
strip = main.crop((92, 149, 410, 176)); w, h = strip.size; fade = Image.new("L", (w, h), 0); ImageDraw.Draw(fade).polygon([(0, 0), (w, 0), (w, h), (22, h)], fill=255); strip.putalpha(fade.filter(ImageFilter.GaussianBlur(.8))); strip.save(here / "strip.webp", quality=86, method=6)
