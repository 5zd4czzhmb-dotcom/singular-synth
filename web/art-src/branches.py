#!/usr/bin/env python3
"""Maps the branches of the two skull pictures, so that light can travel along them. The pictures are only read.
   python3 branches.py  ->  ../src/art/flow-{banner,phone}.webp (lossless, left half only: the shader mirrors it)
     upper half   red, green: distance from the skull along the branch, 16 bits, in pixels / RANGE     blue: where light may show, with the relief of the picture
     lower half   red: which branch     green: soft halo around it     blue: closeness to the middle of the branch
   In the banner the outer cables come from the curves banner.py draws; everything near the skull, and the whole phone picture, was traced by hand.  (numpy, Pillow)"""
import os
import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "..", "src", "art")
RANGE = 2600.0
GOLD = .61803398875

# From the skull outwards, left side. (branch number, distance already travelled, radius at the start, at the end, points)
BANNER = [                                             # in pixels of skull-wide-source.webp
    (1, 0, 9, 6, [(538, 63), (515, 52), (495, 42), (480, 28), (472, 12), (467, -8)]),
    (2, 0, 12, 9, [(540, 104), (520, 98), (500, 88), (480, 82), (455, 76), (435, 64), (420, 45), (410, 22), (403, -8)]),
    (3, 0, 16, 11, [(540, 149), (500, 150), (470, 154), (440, 155), (410, 147), (388, 132), (372, 112), (358, 92), (345, 72), (332, 50), (318, 28), (303, -8)]),
    (3, 262, 9, 7, [(322, 40), (290, 27), (260, 18), (235, 8), (203, -5)]),
    (2.3, 118, 4, 4, [(438, 93), (410, 90), (390, 82), (375, 65), (367, 45), (364, 20), (364, -8)]),
    (4, 0, 12, 7, [(540, 194), (515, 197), (490, 208), (465, 225), (445, 243), (420, 257), (390, 263), (360, 260), (335, 250), (318, 240), (300, 223), (281, 202), (262, 185), (243, 171), (222, 163), (200, 148), (180, 130), (160, 112)]),
    (4, 262, 8, 7, [(318, 243), (295, 236), (270, 222), (250, 203), (235, 178), (220, 148), (205, 122), (190, 108), (172, 94), (150, 82)]),
    (3.4, 140, 9, 8, [(412, 176), (395, 183), (380, 195), (362, 206), (340, 213), (318, 214), (300, 210), (285, 202)]),
    (5.3, 110, 4, 3, [(438, 180), (410, 202), (398, 225), (385, 245), (372, 262), (358, 280)]),
    (5, 0, 9, 6, [(550, 224), (525, 236), (512, 252), (500, 272), (488, 292), (470, 305), (448, 310)]),
    (6, 0, 11, 9, [(568, 262), (548, 275), (532, 290), (520, 315), (512, 340), (498, 360)]),
    (1.4, 0, 5, 4, [(542, 52), (522, 35), (512, 15), (508, -8)]),
    (3.7, 200, 11, 10, [(355, 155), (330, 138), (310, 120), (295, 102), (280, 82), (264, 60)]),
]
PHONE = [                                              # in pixels of skull-phone.webp
    (1, 0, 9, 7, [(388, 107), (360, 99), (340, 84), (322, 72)]),
    (1, 77, 4, 3.5, [(322, 72), (300, 50), (280, 37), (258, 28), (225, 26), (195, 30), (170, 42), (150, 56), (138, 65)]),
    (1.3, 77, 4, 3.5, [(322, 72), (300, 57), (262, 41), (222, 36), (190, 43), (165, 58), (148, 67)]),
    (1.6, 77, 4, 3.5, [(322, 74), (300, 64), (256, 49), (222, 45), (195, 50), (175, 60), (156, 69)]),
    (1, 262, 6, 6, [(180, 79), (158, 73), (130, 70), (112, 66), (98, 52), (82, 36), (66, 28), (40, 28), (-6, 28)]),
    (2, 0, 11, 6, [(388, 160), (360, 160), (330, 160), (290, 161)]),
    (2.2, 98, 4, 4, [(290, 161), (275, 158), (256, 150), (240, 142), (220, 136), (200, 135), (180, 137), (165, 144), (150, 151), (128, 160), (110, 161), (60, 161), (-6, 161)]),
    (2.5, 98, 4, 4, [(290, 161), (262, 172), (240, 180), (215, 187), (190, 186), (172, 178), (150, 170), (128, 161)]),
    (3, 0, 4, 4, [(388, 131), (362, 129), (345, 122), (328, 119), (310, 122), (290, 133), (270, 144), (250, 156), (235, 161), (215, 170), (195, 178), (175, 181), (150, 188), (120, 189), (100, 180), (85, 175), (60, 174), (-6, 174)]),
    (4, 0, 4, 4, [(388, 191), (372, 193), (345, 202), (325, 203), (305, 198), (280, 181), (262, 172), (240, 162), (225, 155), (200, 147), (178, 141), (150, 134), (130, 133), (110, 138), (95, 146), (70, 149), (-6, 149)]),
    (3.4, 0, 3.5, 3, [(385, 145), (372, 144), (355, 141), (342, 133), (325, 130), (305, 135), (285, 150)]),
    (4.4, 0, 3.5, 3, [(388, 178), (365, 180), (345, 190), (325, 192), (308, 186), (288, 170)]),
    (5, 0, 9, 7, [(395, 212), (370, 217), (350, 227), (335, 239), (322, 248)]),
    (5, 82, 4, 3.5, [(322, 248), (300, 257), (270, 271), (255, 273), (225, 277), (200, 275), (180, 267), (156, 254)]),
    (5.3, 82, 4, 3.5, [(322, 250), (300, 264), (260, 281), (222, 287), (190, 280), (165, 268), (145, 257)]),
    (5.6, 82, 4, 3.5, [(322, 252), (300, 272), (262, 290), (225, 297), (195, 292), (170, 280), (140, 258)]),
    (5, 265, 6, 6, [(180, 243), (158, 249), (130, 251), (112, 254), (98, 268), (82, 284), (68, 292), (40, 293), (-6, 293)]),
    (6, 240, 5, 4, [(190, 204), (165, 212), (140, 219), (112, 222), (98, 216), (82, 202), (66, 191), (50, 189), (-6, 189)]),
    (7, 240, 5, 4, [(187, 114), (165, 108), (140, 100), (115, 97), (100, 102), (85, 114), (70, 127), (58, 133), (-6, 133)]),
    (6.4, 0, 5, 4, [(412, 243), (392, 260), (376, 275), (366, 295), (357, 328)]),
    (7.3, 0, 4, 4, [(406, 80), (380, 70), (358, 58), (345, 42), (340, 20), (338, -6)]),
    (7.6, 0, 4, 3, [(388, 49), (370, 40), (362, 28), (354, -6)]),
    (1.8, 330, 4, 4, [(102, 74), (86, 89), (72, 76), (58, 66), (30, 64), (-6, 64)]),
    (5.8, 330, 4, 4, [(102, 250), (85, 233), (70, 248), (56, 257), (30, 258), (-6, 258)]),
]


def curve(points):
    """Catmull-Rom through the points, a sample every half pixel; returns positions and distance travelled."""
    p = np.array([points[0]] + points + [points[-1]], np.float64)
    out = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        t = np.linspace(0, 1, max(2, int(np.hypot(*(c - b)) * 2)), endpoint=False)[:, None]
        out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    out = np.concatenate(out + [p[-1:]])
    return out, np.concatenate([[0], np.cumsum(np.hypot(*np.diff(out, axis=0).T))])


class Map:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.near = np.full((h, w), 9., np.float32)    # distance to the closest branch, 1 = its edge
        self.dist, self.id, self.core, self.force = [np.zeros((h, w), np.float32) for _ in range(4)]

    def put(self, q, along, branch, force, where):
        """q: distance to the middle of this branch over its radius. The branch that is closest in this measure owns the pixel."""
        m = q < np.minimum(self.near[where], 3.2)
        for a, v in ((self.near, q), (self.dist, along), (self.id, branch), (self.force, force)):
            t = a[where]; t[m] = v[m] if isinstance(v, np.ndarray) else v

    def trace(self, branch, start, r0, r1, points, force=1.):
        c, s = curve(points)
        rad = r0 + (r1 - r0) * s / s[-1]
        R = int(max(r0, r1) * 3.4) + 2
        for k in range(0, len(c), 24):                 # piece by piece, each on its own small window
            part = slice(k, k + 25)
            x0, x1 = int(c[part, 0].min()) - R, int(c[part, 0].max()) + R + 1
            y0, y1 = int(c[part, 1].min()) - R, int(c[part, 1].max()) + R + 1
            x0, x1, y0, y1 = max(0, x0), min(self.w, x1), max(0, y0), min(self.h, y1)
            if x0 >= x1 or y0 >= y1:
                continue
            Y, X = np.mgrid[y0:y1, x0:x1].astype(np.float32)
            d = np.hypot(X[..., None] - c[part, 0], Y[..., None] - c[part, 1])
            i = d.argmin(-1)
            q = np.take_along_axis(d, i[..., None], -1)[..., 0] / rad[part][i]
            self.put(q.astype(np.float32), (start + s[part][i]).astype(np.float32), (branch * GOLD) % 1, force, np.s_[y0:y1, x0:x1])


def blur(a, r):
    k = np.exp(-np.arange(-3 * r, 3 * r + 1) ** 2 / (2 * r * r)); k /= k.sum()
    p = np.pad(a, 3 * r, mode="edge")
    for ax in (0, 1):
        p = np.apply_along_axis(lambda v: np.convolve(v, k, "valid"), ax, p)
    return p


def save(name, m, picture, limit, scale):
    px = np.asarray(picture, np.float32)
    light = (px[..., :3] @ np.array([.3, .59, .11], np.float32)) / 255
    inside = np.clip((1.12 - m.near) / .3, 0, 1)
    relief = np.clip(.07 + 1.55 * light, 0, 1)
    show = inside * relief * m.force * px[..., 3] / 255 * limit
    halo = blur(show, 5) * 1.5
    far = np.clip((3.2 - m.near) / 1.2, 0, 1)
    core = np.exp(-(m.near * 1.9) ** 2)
    size = (round(m.w * scale), round(m.h * scale))
    pick = lambda a: np.asarray(Image.fromarray(a.astype(np.float32)).resize(size, Image.NEAREST))      # distances and names are never averaged
    mean = lambda a: np.asarray(Image.fromarray(a.astype(np.float32)).resize(size, Image.BOX if scale < 1 else Image.NEAREST))
    near, show, halo = pick(m.near), mean(show), mean(halo)
    d = np.clip(pick(m.dist) / RANGE, 0, 1) * 65535
    b = lambda a: np.clip(a * 255 + .5, 0, 255).astype(np.uint8) & 0xFC      # finer steps are invisible and would only make the file bigger
    hi = (d // 256).astype(np.uint8); lo = np.floor(d % 256).astype(np.uint8) & 0xF0
    hi[halo * 255 < 4] = 0; lo[halo * 255 < 4] = 0
    top = np.dstack([hi, lo, b(show)]); low = np.dstack([b(pick(m.id)), b(halo * mean(far)), b(mean(core * inside))])
    out = os.path.join(ART, f"flow-{name}.webp")
    Image.fromarray(np.concatenate([top, low], 0), "RGB").save(out, lossless=True, quality=100, method=6)
    print(name, m.w, m.h, os.path.getsize(out) // 1024, "KB, longest way", int(m.dist.max()))
    return show


def main():
    # ---- header: run the drawing of the banner again, without saving it, to get its curves and the outline of the original inside it
    code = open(os.path.join(HERE, "banner.py")).read().replace("PATHS = None", "PATHS = []").replace("L = R = half(7)", "L = R = half(7); PATHS = list(PATHS)").split("out = Image.fromarray")[0]
    g = {"__file__": os.path.join(HERE, "banner.py")}
    exec(compile(code, "banner.py", "exec"), g)
    H, HALF, S = g["H"], g["HALF"], g["S"]
    soft = np.zeros((H, HALF), np.float32); part = g["soft"][:, :g["soft"].shape[1] // 2][:, ::-1]; soft[:, :part.shape[1]] = part   # x = distance from the centre
    outer = Map(HALF, H); Y = np.arange(H, dtype=np.float32)[:, None]; X = np.arange(HALF, dtype=np.float32)
    main_branch = 0; order = 0
    for x0, x1, y, rad, kind in g["PATHS"]:
        order += 1
        if order <= 34: branch, force = 20 + order, .5     # dark roots at the back
        elif order <= 34 + 21:                             # a conduit, then its two branches
            main_branch = 1 + (order - 35) // 3; branch, force = main_branch + .15 * ((order - 35) % 3), .85
        else: branch, force = 60 + order, 1.
        u = np.clip((X - x0) / (x1 - x0), 0, 1); r = rad * (1 - .62 * u ** 1.3) + (.5 if kind != "fibre" else 1.6)
        cos = 1 / np.sqrt(1 + np.gradient(y) ** 2); along = (x0 - 86) + np.cumsum(1 / cos) - np.interp(x0, X, np.cumsum(1 / cos))
        q = np.abs(Y - y) * cos / r; on = ((X >= x0) & (X <= x1))
        q = np.where(on, q, 9).astype(np.float32)
        front = q < 1                                      # what is drawn later lies in front
        outer.near[front] = 9
        outer.put(q, np.broadcast_to(along.astype(np.float32), q.shape), (branch * GOLD) % 1, force, np.s_[:, :])
    inner = Map(HALF, H)
    for b, start, r0, r1, pts in BANNER:
        inner.trace(b, start * S, r0 * S, r1 * S, [((685 - x) * S, y * S) for x, y in pts])
    use = (soft > .5) & (inner.near < 3.2) | (soft > .92)
    for a in ("near", "dist", "id", "core", "force"):
        t = getattr(outer, a); t[use] = getattr(inner, a)[use]
    pic = Image.open(os.path.join(ART, "banner.webp")).convert("RGBA").crop((0, 0, 2000, 240)).transpose(Image.FLIP_LEFT_RIGHT)
    save("banner", outer, pic, .3 + .7 * np.clip(np.abs(soft - .5) * 6, 0, 1), .7)      # calmer where the two drawings meet
    # ---- phone
    pic = Image.open(os.path.join(ART, "skull-phone.webp")).convert("RGBA").crop((0, 0, 524, 348)).transpose(Image.FLIP_LEFT_RIGHT)
    m = Map(524, 348)
    for b, start, r0, r1, pts in PHONE:
        m.trace(b, start, r0, r1, [(523 - x, y) for x, y in pts])
    save("phone", m, pic, 1, 1)


if __name__ == "__main__":
    main()
