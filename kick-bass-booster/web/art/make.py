#!/usr/bin/env python3
"""Cuts the pictures of the interface out of the two reference images, which are not in the repository (Pillow with WebP). Usage: make.py <title image> <main page image>"""
import pathlib, random, sys
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter
here = pathlib.Path(__file__).parent; ref = Image.open(sys.argv[1]).convert("RGB"); main = Image.open(sys.argv[2]).convert("RGB")
ref.crop((437, 48, 907, 178)).save(here / "title.webp", quality=86, method=6)
ImageEnhance.Brightness(ref.crop((0, 206, 1344, 756))).enhance(.42).save(here / "texture.webp", quality=55, method=6)

# the skull between the two panels, fading out on its sides and top
box = (430, 126, 916, 404); skull = main.crop(box); w, h = skull.size; fade = Image.new("L", (w, h), 0); ImageDraw.Draw(fade).rectangle((12, 6, w - 13, h), fill=255); fade = fade.filter(ImageFilter.GaussianBlur(5)); skull.putalpha(fade); skull.save(here / "skull.webp", quality=88, method=6)

# the bone frame of the KICK panel, emptied: stretched around every panel with border-image
frame = main.crop((12, 137, 426, 531)); w, h = frame.size; random.seed(4); d = ImageDraw.Draw(frame)
plate = Image.new("RGB", (w, h)); px = plate.load()
for y in range(h):
    for x in range(w): v = 27 - 7 * y / h + random.uniform(-1.6, 1.6); px[x, y] = (int(v + 1), int(v), int(v))
hole = Image.new("L", (w, h), 0); ImageDraw.Draw(hole).rounded_rectangle((17, 15, w - 19, h - 19), 16, fill=255); hole = hole.filter(ImageFilter.GaussianBlur(1.2)); frame.paste(plate, (0, 0), hole)
edge = Image.new("L", (w, h), 0); ImageDraw.Draw(edge).rounded_rectangle((3, 3, w - 4, h - 4), 14, fill=255); frame.putalpha(edge.filter(ImageFilter.GaussianBlur(1.6))); frame.save(here / "frame.webp", quality=90, method=6)

# the engraved strip in the header of a panel
strip = main.crop((92, 149, 410, 176)); w, h = strip.size; fade = Image.new("L", (w, h), 0); ImageDraw.Draw(fade).polygon([(0, 0), (w, 0), (w, h), (22, h)], fill=255); strip.putalpha(fade.filter(ImageFilter.GaussianBlur(.8))); strip.save(here / "strip.webp", quality=86, method=6)
