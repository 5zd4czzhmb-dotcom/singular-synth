#!/usr/bin/env python3
"""The skull narrows its eyes: a strip of pictures, from almost open to a slit of light. Every pixel comes from the original drawing:
   the brow comes down over the socket, the cheekbone rises, the gaze behind stays where it is, and the shadows follow.
   python3 squint.py  ->  ../src/art/squint-{banner,phone}.webp   and the numbers for ../src/ui/art.tsx (SQUINTS).   (numpy, Pillow)"""
import os
import sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); ART = os.path.join(HERE, "..", "src", "art")
N, COLS, Z = 20, 5, 3                              # pictures, pictures in a row, fineness of the drawing
# left half of the face, in pixels of the picture; axis: the middle of the face. upper and lower: edge of the socket from the outer corner to the inner one
FACES = {
    "banner": dict(file="banner.webp", box=(2100 - 150, 0, 2100 + 150, 232), axis=2100.1, view=(2100 - 685, 0, 1370, 406), iris=(618.5, 168), sink=15., lift=9.,
                   upper=[(575.5, 168), (577, 156), (583.5, 141), (597, 133), (614, 132), (632, 136.5), (645, 145), (657, 154), (665, 158)],
                   lower=[(575.5, 168), (577, 179), (584, 192), (597, 201), (617, 203.5), (635, 199), (651, 189), (660, 175), (665, 158)], off=2100 - 685, top=0),
    "phone": dict(file="skull-phone.webp", box=(524 - 146, 36, 524 + 146, 232), axis=524.2, view=(0, 0, 1048, 348), iris=(462.3, 165), sink=10., lift=3.,
                  upper=[(421, 164), (423, 152), (432, 138.5), (446, 133.5), (460, 133), (475, 136), (488, 142), (497, 149), (504, 154)],
                  lower=[(421, 164), (423, 175), (433, 189), (447, 195), (461, 195.5), (477, 193), (490, 184), (499, 170), (504, 154)], off=0, top=0),
}
smooth = lambda t: np.clip(t, 0, 1) ** 2 * (3 - 2 * np.clip(t, 0, 1))


def blur(a, r):
    k = np.exp(-np.arange(-int(3 * r) - 1, int(3 * r) + 2) ** 2 / (2 * r * r)); k /= k.sum(); p = np.pad(a, len(k) // 2, mode="edge")
    for ax in (0, 1): p = np.apply_along_axis(lambda v: np.convolve(v, k, "valid"), ax, p)
    return p


def sample(img, x, y):
    """Bicubic (Catmull-Rom), at any place."""
    h, w = img.shape[:2]; x, y = np.clip(x, 0, w - 1.001), np.clip(y, 0, h - 1.001); i, j = np.floor(x).astype(int), np.floor(y).astype(int); u, v = x - i, y - j
    c = lambda t: (-.5 * t + t * t - .5 * t ** 3, 1 - 2.5 * t * t + 1.5 * t ** 3, .5 * t + 2 * t * t - 1.5 * t ** 3, -.5 * t * t + .5 * t ** 3)
    cu, cv = c(u), c(v); out = 0
    for m in range(4):
        row = 0
        for n in range(4): row = row + img[np.clip(j + m - 1, 0, h - 1), np.clip(i + n - 1, 0, w - 1)] * cu[n][..., None]
        out = out + row * cv[m][..., None]
    return out


def line(points, x):
    """A height for each x, without corners. The ends are upright, so they are read along the curve."""
    p = np.array([points[0]] + points + [points[-1]], float); q = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        t = np.linspace(0, 1, 40, endpoint=False)[:, None]; q.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    q = np.concatenate(q + [p[-1:]]); q = q[np.argsort(q[:, 0])]; return np.interp(x, q[:, 0], q[:, 1])


def draw(name, k, ts):
    pic = Image.open(os.path.join(ART, k["file"])).convert("RGBA"); x0, y0, x1, y1 = k["box"]; w, h = x1 - x0, y1 - y0
    img = np.asarray(pic.crop(k["box"]), np.float32)[..., :3]
    Y, X = np.mgrid[0:h * Z, 0:w * Z].astype(np.float32); X = (X + .5) / Z - .5; Y = (Y + .5) / Z - .5           # place in the crop
    m = k["axis"] - x0; fx = m - np.abs(X - m) + x0 - k["off"]; fy = Y + y0                                        # both halves folded on the left one, in the coordinates of the lists
    a, b = k["upper"][0][0], k["upper"][-1][0]; xs = fx[0]; U, L = line(k["upper"], xs), line(k["lower"], xs)
    ix, iy = k["iris"]; u = np.clip((xs - a) / (b - a), 0, 1); inside = (xs > a) & (xs < b); arch = np.where(inside, np.clip(np.sin(np.pi * u), 0, 1) ** .5, 0)
    corner = k["upper"][0][1] * (1 - u) + k["upper"][-1][1] * u                                                       # from corner to corner
    # the slit: a hard, slightly slanted edge above, a tense one below
    Ut = corner + arch * (-14.5 + 20 * u); Lt = corner + arch * (17.5 + 3 * u)
    Ut, Lt = np.maximum(Ut, U), np.minimum(Lt, L)
    lum = img @ np.array([.3, .59, .11], np.float32); green = np.clip(img[..., 1] - 1.05 * img[..., 0] - 14, 0, 255) / 255
    frames = []
    for t in ts:
        # the whole brow frowns: its inner ends sink and come together
        frown = t * np.exp(-((fx - b + 2) / 24) ** 2); sink = k["sink"] * frown * np.exp(-((fy - 148) / 29) ** 2) - k["lift"] * t * np.exp(-((fx - a + 2) / 17) ** 2 - ((fy - 158) / 32) ** 2); pinch = 3.2 * frown * np.exp(-((fy - 138) / 22) ** 2)
        up, low = U + (Ut - U) * t, L + (Lt - L) * t
        wide = np.where(inside, 1, 0)
        du, dl = (up - U), (low - L)
        k0 = np.exp(-np.arange(-60, 61) ** 2 / (2 * 14. ** 2)); k0 /= k0.sum(); su = np.convolve(du, k0, "same"); sl = np.convolve(dl, k0, "same")
        # above: the ridge moves in one piece, the forehead gives way little by little. Below: the same for the cheekbone
        near_u = np.clip((U - 20 - (fy - du)) / 74, 0, 1); soft_u = np.clip((U - (fy - du)) / 16, 0, 1); move_u = (du * (1 - soft_u) + su * soft_u) * (1 - smooth(near_u))
        near_l = np.clip(((fy - dl) - L - 9) / 64, 0, 1); soft_l = np.clip(((fy - dl) - L) / 14, 0, 1); move_l = (dl * (1 - soft_l) + sl * soft_l) * (1 - smooth(near_l))
        sx = X + np.where(X < m, -1, 1) * pinch * 1.; cut = lambda d: np.clip(d * Z / 1.6 + .5, 0, 1)
        bone_u = sample(img, sx, Y - move_u - sink); bone_l = sample(img, sx, Y - move_l - sink)
        gy = fy - sink; over = cut(up - gy); under = cut(gy - low); hole = np.where(inside, np.clip(1 - over - under, 0, 1), 0.)
        side = np.where(fy < (up + low) / 2, 1., 0.); mid = blur(side, 2.5 * Z) if t > 0 else side
        bone = bone_u * mid[..., None] + bone_l * (1 - mid[..., None])
        # the gaze: the same drawing, deeper in the shade, its heart burning harder
        eye = sample(img, X, Y); r = np.hypot((fx - ix) / 1.25, fy - iy); heart = np.exp(-(r / 8.5) ** 2); ring = np.exp(-(r / 21) ** 2)
        shade = smooth((gy - up) / (4 + 9 * t) + .12); shade2 = smooth((low - gy) / 6 + .25)
        eye = eye * (1 - .62 * t * (1 - ring))[..., None]; eye = eye * (1 + .5 * t * heart[..., None]) + np.array([70, 215, 150.]) * (t * (.38 * ring ** 1.5 + .25 * heart))[..., None]
        # red wells up from the pupil and spreads through the slit; a little of the green stays at the far end
        red = smooth((t * 1.45 - .25) - np.hypot((fx - ix) / 2.1, (fy - iy) / 1.5) / 17 * .8); v = np.clip(eye @ np.array([.25, .6, .15], np.float32), 0, 255) / 255
        blood = np.dstack([np.clip(v * 1.65, 0, 1) ** 1.25 * 245, np.clip(v * 2.1 - 1.2, 0, 1) ** 1.5 * 200, np.clip(v * 2.1 - 1.2, 0, 1) ** 1.5 * 165 + np.clip(v * 2, 0, 1) * 30])
        eye = eye * (1 - .92 * red[..., None]) + blood * (.92 * red)[..., None]
        eye = eye * (1 - t * .8 * (1 - shade))[..., None] * (1 - t * .45 * (1 - shade2))[..., None]
        # darkness gathers around the sockets and between the brows
        d = np.where(fy < (up + low) / 2, up - gy, gy - low); ex = np.hypot((fx - ix) / 62, (fy - iy) / 52)
        dark = .66 * np.exp(-np.clip(ex, 0, 9) ** 2.4) + .36 * np.exp(-((fx - b - 8) / 17) ** 2 - ((fy - 146) / 26) ** 2)
        crease = np.exp(-((np.abs(fx - (b + 8)) - (fy - 150) * .10 - 3) / 1.5) ** 2) * np.exp(-((fy - 138) / 13) ** 2) * .5
        g = np.clip((bone[..., 1] - 1.05 * bone[..., 0] - 14) / 70, 0, 1)
        bone = bone * (1 - t * np.clip(dark + crease, 0, .8) * (1 - .55 * g))[..., None]
        bone = bone + (bone - blur3(bone)) * (.35 * t * np.exp(-ex ** 2))[..., None]                                   # tension: the relief gets harder
        # what is left of the light touches the two edges of the slit, strongest near the gaze
        edge = np.exp(-np.clip(d, 0, 99) / 2.1) * np.exp(-((fx - ix) / 24) ** 2) * inside; halo = np.exp(-np.clip(d, 0, 99) / 11) * np.exp(-((fx - ix) / 20) ** 2) * inside
        hot = smooth(t * 1.7 - .55); bone = bone + (np.array([88, 235, 172.]) * (1 - hot) + np.array([235, 52, 44.]) * hot) * (t * (.50 * edge + .13 * halo))[..., None]
        out = bone * (1 - hole[..., None]) + eye * hole[..., None]
        out = np.clip(out, 0, 255).reshape(h, Z, w, Z, 3).mean((1, 3))
        # fades into the picture all around; where nothing moved it is the picture itself
        px, py = np.meshgrid(np.arange(w) + .5, np.arange(h) + .5); e = np.hypot((px - m) / (w * .5), (py + y0 - 152) / 84) ; al = 1 - smooth((e - .78) / .2)
        frames.append(np.dstack([out, al * 255]).astype(np.uint8))
    return frames


def blur3(a): return np.dstack([blur(a[..., c], 2.2 * Z) for c in range(3)])


if __name__ == "__main__":
    only = sys.argv[1:]                            # with an amount: one picture of each, to look at it
    for name, k in FACES.items():
        ts = [float(v) for v in only] or [(i + 1) / N for i in range(N)]; f = draw(name, k, ts); h, w = f[0].shape[:2]
        if only:
            base = Image.open(os.path.join(ART, k["file"])).convert("RGBA").crop(k["box"]); s = Image.new("RGBA", (w * (len(f) + 1), h)); s.paste(base, (0, 0))
            for i, a in enumerate(f): b = base.copy(); b.alpha_composite(Image.fromarray(a, "RGBA")); s.paste(b, (w * (i + 1), 0))
            s.convert("RGB").resize((s.width * 2, s.height * 2), 3).save(f"/tmp/squint-{name}.png"); continue
        s = Image.new("RGBA", (w * COLS, h * (N // COLS)))
        for i, a in enumerate(f): s.paste(Image.fromarray(a, "RGBA"), (i % COLS * w, i // COLS * h))
        out = os.path.join(ART, f"squint-{name}.webp"); s.save(out, quality=84, method=6); vx, vy, vw, vh = k["view"]; x0, y0, *_ = k["box"]
        print(name, os.path.getsize(out) // 1024, "KB", dict(x=round((x0 - vx) / vw * 100, 3), y=round((y0 - vy) / vh * 100, 3), w=round(w / vw * 100, 3), h=round(h / vh * 100, 3), px=[w, h]))
