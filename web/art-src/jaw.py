#!/usr/bin/env python3
"""Cuts the lower jaw out of the two skull pictures, so that it can move. The pictures themselves are only read, never written.
   python3 jaw.py  ->  ../src/art/jaw-{banner,phone}.webp : left half the jaw, right half the dark of the open mouth, same outline
                       ../src/art/glow-{banner,phone}.webp : the parts that already shine (eyes, forehead, fibres), to be added as light
   The numbers printed at the end go into ../src/ui/art.tsx (JAWS).                                  (needs numpy and Pillow)"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "..", "src", "art")
S, MID = 1, 2100                                     # banner.webp shows the original at this scale, around this column

# Outlines of the left half, drawn on enlarged crops: outside edge downwards, the line between the teeth, the inner edge of the bone downwards
SKULLS = {
    "banner": dict(file="banner.webp", map=lambda x, y: (MID + (520 + x / 4 - 685) * S, (130 + y / 4) * S), mid=656,
                   out=[(212, 470), (222, 560), (242, 680), (248, 770), (300, 840), (345, 890), (400, 950), (470, 1020), (545, 1078), (656, 1080)],
                   bite=[(405, 692), (440, 712), (490, 732), (560, 748), (620, 756), (656, 758)],
                   inner=[(290, 478), (318, 560), (335, 640), (352, 700), (385, 752), (400, 742)], hinge=470, rigid=720,
                   view=(MID - 685, 0, MID + 685, 406)),
    "phone": dict(file="skull-phone.webp", map=lambda x, y: (330 + x / 3, 60 + y / 3), mid=583,
                  out=[(288, 545), (299, 640), (302, 715), (345, 766), (398, 818), (436, 864), (583, 864)],
                  bite=[(420, 682), (470, 700), (530, 712), (583, 717)],
                  inner=[(345, 545), (368, 620), (384, 690), (404, 728), (415, 716)], hinge=545, rigid=700,
                  view=(0, 0, 1048, 348)),
}

for name, k in SKULLS.items():
    img = Image.open(os.path.join(ART, k["file"])).convert("RGBA")
    mirror = lambda p: [(2 * k["mid"] - x, y) for x, y in p]
    outline = k["out"] + mirror(k["out"])[::-1] + mirror(k["inner"]) + mirror(k["bite"]) + k["bite"][::-1] + k["inner"][::-1]
    pts = [k["map"](x, y) for x, y in outline]
    x0, x1 = int(min(p[0] for p in pts)) - 3, int(max(p[0] for p in pts)) + 4
    y0, y1 = int(min(p[1] for p in pts)) - 3, min(img.height, int(max(p[1] for p in pts)) + 4)
    w, h = x1 - x0, y1 - y0
    m = Image.new("L", (w * 8, h * 8), 0)
    ImageDraw.Draw(m).polygon([((x - x0) * 8, (y - y0) * 8) for x, y in pts], fill=255)
    m = np.asarray(m.resize((w, h), Image.LANCZOS).filter(ImageFilter.GaussianBlur(.45 if name == "phone" else .75)), np.float32) / 255
    px = np.asarray(img.crop((x0, y0, x1, y1)), np.float32)
    jaw = np.dstack([px[..., :3], px[..., 3] * m])
    X, Y = np.meshgrid(np.linspace(-1, 1, w), np.linspace(0, 1, h))
    depth = np.clip(1 - np.abs(X) * 1.9, 0, 1) * np.clip((Y - .35) * 2.2, 0, 1)
    dark = np.array([5, 11, 11.]) + np.array([5, 17, 14.]) * depth[..., None]      # the tone of the hollow cheeks
    hole = np.dstack([dark, px[..., 3] * m])
    out = Image.fromarray(np.clip(np.concatenate([jaw, hole], 1), 0, 255).astype(np.uint8), "RGBA")
    out.save(os.path.join(ART, f"jaw-{name}.webp"), quality=92, method=6, exact=True)

    v = k["view"]
    p = np.asarray(img.crop(v), np.float32)
    lit = np.clip((p[..., 1] - 1.12 * p[..., 0] - 24) / 90, 0, 1) * np.clip((p[..., 1] - 95) / 110, 0, 1) * p[..., 3] / 255
    fx = np.abs(np.linspace(-1, 1, p.shape[1])); lit *= np.clip((1 - fx) * 4, 0, 1)[None]
    soft = np.asarray(Image.fromarray((lit * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(3)), np.float32) / 255
    a = np.clip(lit * .65 + soft * .8, 0, 1)
    g = np.dstack([np.full_like(a, 120), np.full_like(a, 255), np.full_like(a, 200), a * 255]).astype(np.uint8)
    Image.fromarray(g, "RGBA").resize((p.shape[1] * 3 // 4, p.shape[0] * 3 // 4), Image.LANCZOS).save(os.path.join(ART, f"glow-{name}.webp"), quality=70, method=6)
    vw, vh = v[2] - v[0], v[3] - v[1]
    row = lambda y: k["map"](0, y)[1] - y0
    print(name, dict(x=round((x0 - v[0]) / vw * 100, 3), y=round((y0 - v[1]) / vh * 100, 3), w=round(w / vw * 100, 3), h=round(h / vh * 100, 3), px=[w, h], hinge=round(row(k["hinge"]), 1), rigid=round(row(k["rigid"]), 1), max=round((k["map"](0, k["hinge"] + (104 if name == "banner" else 74))[1] - y0) - row(k["hinge"]), 1)))
