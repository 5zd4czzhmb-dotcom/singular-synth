#!/usr/bin/env python3
"""The cables between the skull and the wall. Each one leaves the skull and enters the wall through a socket that can be seen; none leaves the picture or passes under a panel.
Builds them in 3D with the matter of places.py, over the background of the reference image (not in the repository). Left half only, the other one is its mirror.
Needs Blender as a module (pip install bpy OpenEXR scikit-image). Usage: cables.py <work folder> <title image> [samples]
Writes scene.webp (background, cables and skull) and flow.webp (lossless, for the light of cables.js): upper half  red: way from the skull along the cable, in pixels / 2   green: which cable
                                                                                                       lower half  red: relief of the cable   green: soft light around it   blue: how close to its middle"""
import math, pathlib, random, sys
here = pathlib.Path(__file__).parent; out = pathlib.Path(sys.argv[1]); title = sys.argv[2]; samples = int(sys.argv[3]) if len(sys.argv) > 3 else 48; other = sys.argv[4] if len(sys.argv) > 4 else ""      # raptor: the cables of KICK BOOSTER. That skull is narrower, so they begin further in
sys.argv = ["places.py", str(out)]; sys.path.insert(0, str(here))
import bpy, numpy as np
from mathutils import Vector
from PIL import Image, ImageDraw, ImageFilter
from scipy.ndimage import gaussian_filter
import places as pl
V = Vector; FINE = 1.5; W, H = 672, 556

# In pixels of the picture, from the skull outwards: thickness, kind, points; the last point is the socket. The KICK panel begins at x = 347, so what starts at the skull ends before it
NEAR = [
    (11, "hose", [(548, 62), (512, 58), (478, 84), (448, 92), (424, 70)]),
    (15, "hose", [(530, 104), (488, 112), (452, 140), (420, 156), (386, 134)]),
    (9, "bark", [(520, 160), (482, 166), (462, 196), (444, 214), (424, 204)]),
    (13, "hose", [(512, 206), (474, 222), (446, 262), (414, 284), (382, 262)]),
    (8, "hose", [(512, 246), (478, 262), (462, 308), (446, 340), (420, 330)]),
    (13, "bark", [(520, 300), (484, 322), (468, 372), (430, 408), (386, 392)]),
    (9, "hose", [(534, 360), (502, 392), (490, 436), (464, 462), (436, 446)]),
    (7, "hose", [(584, 424), (540, 440), (516, 476), (494, 496), (470, 484)]),
    (8, "bark", [(606, 440), (580, 476), (562, 506), (540, 512), (524, 494)]),
    (3.4, "line", [(540, 84), (500, 84), (470, 50), (440, 120), (404, 100)]),
    (3.0, "line", [(520, 130), (476, 150), (440, 120), (420, 182), (384, 186)]),
    (3.6, "line", [(516, 180), (470, 192), (440, 170), (414, 232), (400, 226)]),
    (3.0, "line", [(510, 226), (466, 262), (440, 232), (410, 318), (374, 322)]),
    (3.6, "line", [(510, 262), (470, 300), (452, 380), (428, 372), (410, 366)]),
    (3.0, "line", [(520, 320), (474, 350), (450, 440), (408, 452), (388, 446)]),
    (3.4, "line", [(534, 380), (498, 420), (476, 404), (458, 420), (452, 404)]),
    (3.0, "line", [(548, 410), (510, 470), (470, 470), (440, 502), (420, 490)]),
]
# from the wall to the wall, where only the Easy page and a wide screen look
FAR = [
    (9, "hose", [(338, 196), (326, 244), (292, 262), (264, 244)]),
    (4, "line", [(342, 62), (322, 24), (290, 40), (276, 30)]),
    (12, "bark", [(330, 486), (296, 520), (250, 508), (226, 470)]),
    (4, "line", [(306, 448), (280, 486), (242, 430), (214, 428)]),
]
if other: NEAR = [(r, kind, [(654 - 5 * (k % 4), .62 * points[0][1] + 96 - 7 * (k % 3))] + points) for k, (r, kind, points) in enumerate(NEAR)]
# the left edge of the skull, from the top to the chin, in the 470 x 556 pixels of its picture
BONE_EDGE = [(235, 13), (220, 18), (200, 19), (182, 19), (170, 27), (158, 35), (145, 35), (132, 27), (122, 23), (112, 25), (103, 33), (93, 40), (87, 49), (85, 59), (77, 67), (69, 81), (63, 95), (56, 107), (51, 121), (47, 134), (48, 148), (51, 160), (45, 175), (39, 190), (37, 205), (33, 219), (32, 234), (41, 247), (46, 251), (43, 262), (46, 275), (57, 291), (63, 307), (69, 326), (77, 346), (86, 365), (93, 385), (101, 401), (119, 417), (133, 431), (147, 447), (159, 463), (171, 479), (183, 491), (199, 504), (220, 510), (235, 508)]
at = lambda x, y, deep=0.: V((x / 100, deep, (H - y) / 100))


def skin(path, r, kind, number, start, mat):
    """One cable. Its points know how far from the skull they are and whose they are."""
    sides = 28 if r > .05 else 14; verts, faces, way = [], [], []; side = None; along = 0; n = len(path)
    for i, p in enumerate(path):
        t = (path[min(n - 1, i + 1)] - path[max(0, i - 1)]).normalized(); side = (side - t * side.dot(t)).normalized() if side is not None else t.cross(V((0, 1, 0))).normalized(); over = t.cross(side)
        if i: along += (p - path[i - 1]).length
        for k in range(sides):
            a = 2 * math.pi * k / sides; f = 1.
            if kind == "hose": f += .085 * math.tanh(3 * math.sin(along / r * 4.4))                                                       # ribs
            if kind == "bark": f += .13 * (abs(math.sin(a * 2 + along / r * .75)) - .6) + .05 * pl.wave(p + side * math.cos(a) * r, 9)    # twisted strands
            verts.append(p + (side * math.cos(a) + over * math.sin(a)) * r * f); way.append((start + along * 100) / 512)
        if i: faces += [((i - 1) * sides + k, (i - 1) * sides + (k + 1) % sides, i * sides + (k + 1) % sides, i * sides + k) for k in range(sides)]
    ob = pl.put("cable", verts, faces, mat); c = ob.data.attributes.new("way", "FLOAT_COLOR", "POINT"); c.data.foreach_set("color", [v for w in way for v in (w, number / 64, 1, 1)]); return ob


def socket(p, way, r, seed, stuff):
    """Where a cable enters the wall: a mound that has grown around a cuff of metal, bone over its edge, roots that hold on."""
    bone, iron, flesh = stuff; rng = random.Random(seed); big = max(r, .055); n = V(way).normalized(); cuff = [p - n * .5 * big, p + n * .2 * big, p + n * .25 * big, p + n * 1.1 * big, p + n * 1.15 * big, p + n * 1.5 * big, p + n * 1.52 * big]
    pl.tube([V(q) for q in cuff], [1.75 * big, 1.75 * big, 1.5 * big, 1.5 * big, 1.72 * big, 1.72 * big, 1.25 * big], iron, 30)
    side = n.cross(V((0, 0, 1))).normalized(); over = n.cross(side); edge = [p + n * .12 * big + (side * math.cos(a) + over * math.sin(a)) * 2.05 * big for a in [2 * math.pi * k / 48 for k in range(50)]]; pl.tube(edge, [.52 * big * (1 + .35 * pl.noise.noise(q * 9 + V((seed, 0, 0)))) for q in edge], bone, 14, .35, 9, seed=seed)
    o = pl.rock(p - n * .9 * big + V((0, .10, 0)), 2.9 * big, flesh, seed, (.82, .36, .82), .45, 1.9, 5)
    for k in range(7):
        a = 2 * math.pi * (k + rng.random() * .6) / 7; d = V((math.cos(a), 0, math.sin(a))); pts = [p + d * 2.0 * big + V((0, -.02, 0))]
        for j in range(1, 6): a += rng.uniform(-.55, .55); pts.append(pts[-1] + V((math.cos(a), 0, math.sin(a))) * big * 1.15); pts[-1].y = .10 + .025 * j
        q = pl.bend(pts, 9); pl.tube(q, [.26 * big * (1 - .85 * i / len(q)) for i in range(len(q))], flesh, 12, .35, 12, flute=.3, seed=seed + k)


def build():
    rubber = pl.matter("rubber", (.018, .016, .016), (.10, .09, .085), .36, 9, .25, .25); bark = pl.matter("strand", (.020, .015, .012), (.115, .085, .066), .5, 12, .7); bone = pl.matter("bone", (.16, .12, .085), (.44, .36, .265), .5, 10, .9, grain="cracks"); iron = pl.matter("iron", (.03, .026, .024), (.15, .125, .11), .34, 12, .4, .8); flesh = pl.matter("flesh", (.035, .025, .019), (.17, .125, .092), .65, 11, 1.)
    stuff = (bone, iron, flesh); cables = []; random.seed(1)
    def lay(number, r, kind, points, start, both):
        r = r / 100; n = len(points); deep = lambda k: .12 - .42 * math.sin(math.pi * min(1, (k + .3) / n)) - (.10 if r < .05 else 0)
        pts = [at(*q, deep(k)) for k, q in enumerate(points)]; flat = V((pts[-2].x - pts[-1].x, 0, pts[-2].z - pts[-1].z)).normalized(); way = V((flat.x * .78, -.62, flat.z * .78)); pts[-1].y = .08; big = max(r, .055); pts[-1:] = [pts[-1] + way * 2.6 * big, pts[-1] + way * .9 * big, pts[-1] - way * .6 * big]; socket(at(*points[-1], .08), way, r, number * 5 + 1, stuff)
        if both: flat = V((pts[1].x - pts[0].x, 0, pts[1].z - pts[0].z)).normalized(); way = V((flat.x * .78, -.62, flat.z * .78)); p = at(*points[0], .08); pts[:1] = [p - way * .6 * big, p + way * .9 * big, p + way * 2.6 * big]; socket(p, way, r, number * 5 + 3, stuff)
        cables.append(skin(pl.bend(pts, 70 if r > .05 else 40), r, kind, number, start, bark if kind == "bark" else rubber))
    for k, (r, kind, points) in enumerate(NEAR): lay(k + 1, r, kind, points, 0, False)
    for k, (r, kind, points) in enumerate(FAR): lay(k + 1 + len(NEAR), r, kind, points, 120, True)
    wall = pl.box((3.36, .36, 2.78), (12, .1, 9), flesh, 0); wall.is_shadow_catcher = True
    pl.lamp((5.2, -6, 9.5), (1, .86, .72), 620, 1.4, (3.9, 0, 2.6)); pl.lamp((1.5, -7, 5), (.85, .88, 1), 110, 3, (3.5, 0, 2.5)); pl.lamp((6.3, -.9, .6), (1, .10, .05), 46, .5); pl.lamp((6.4, .0, 3.9), (1, .10, .05), 14, .3); return cables


def render(name, n, raw=False):
    s = bpy.context.scene; r, c = s.render, s.cycles; r.engine = "CYCLES"; r.resolution_x, r.resolution_y = int(W * FINE), int(H * FINE); r.film_transparent = True; c.samples = n; c.use_denoising = not raw; c.use_adaptive_sampling = not raw; r.filter_size = .01 if raw else 1.3; c.max_bounces = 4; i = r.image_settings; i.media_type = "MULTI_LAYER_IMAGE"; i.file_format = "OPEN_EXR_MULTILAYER"; i.color_depth = "32"; r.filepath = str(out / f"{name}.exr"); bpy.ops.render.render(write_still=True)
    import OpenEXR
    return next(v.pixels for p in OpenEXR.File(r.filepath).parts for k, v in p.channels.items() if "Combined" in k).astype("f4")


def main():
    out.mkdir(exist_ok=True); bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True; next(x for x in w.node_tree.nodes if x.type == "BACKGROUND").inputs[0].default_value = (.010, .008, .009, 1); cables = build()
    cam = bpy.data.cameras.new("c"); cam.type = "ORTHO"; cam.ortho_scale = W / 100; eye = bpy.data.objects.new("c", cam); eye.location = (W / 200, -15, H / 200); eye.rotation_euler = (math.pi / 2, 0, 0); s.collection.objects.link(eye); s.camera = eye
    lit = render("lit", samples)
    # the same view, where the colour of a point is its place on the cable, and everything else is black
    def flat(name, attribute):
        m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; end = next(x for x in t.nodes if x.type == "OUTPUT_MATERIAL"); e = t.nodes.new("ShaderNodeEmission"); e.inputs[0].default_value = (0, 0, 0, 1); t.links.new(e.outputs[0], end.inputs[0])
        if attribute: a = t.nodes.new("ShaderNodeAttribute"); a.attribute_name = "way"; t.links.new(a.outputs["Color"], e.inputs[0])
        return m
    told, dark = flat("told", True), flat("dark", False)
    for o in s.objects:
        if o.type == "MESH": o.data.materials[0] = told if o in cables else dark; o.hide_render = o.is_shadow_catcher
    way = render("way", 1, True); np.savez_compressed(out / "cables.npz", lit=lit, way=way)


def finish():
    """Background of the reference without its own hoses, then the cables, then the skull."""
    f = np.load(out / "cables.npz"); lit, way = f["lit"], f["way"]; h, w = lit.shape[:2]; y, x = np.mgrid[0:h, 0:w].astype("f4") / FINE
    sheet = Image.open(title).convert("RGB"); ref = np.asarray(sheet.crop((0, 200, 1344, 756)).resize((2 * w, h), Image.LANCZOS), "f4") / 255; ref = .5 * (ref[:, :w] + ref[:, ::-1][:, :w])      # the two halves of the reference are the same picture
    lit_ = np.exp(-np.clip((330 - x) / 90, 0, None) ** 2); near = 1 / (1 + np.exp(-(x - 408 - 22 * np.sin(y / 41)) / 11)); near = near * np.clip(1.2 - np.clip((y - 430) / 90, 0, 1), 0, 1)
    ground = ref * (.58 + .34 * lit_)[..., None] * (1 - .93 * np.clip(near, 0, 1))[..., None] * (1 - .97 * np.clip((x - 520) / 50, 0, 1))[..., None]; fog = gaussian_filter(np.random.default_rng(5).random((h, w)).astype("f4"), 26 * FINE); fog = np.clip((fog - fog.mean()) / fog.std() * .25 + .6, 0, 1.3)
    ground += np.array([.20, .018, .014], "f4") * (np.clip((x - 400) / 120, 0, 1) * np.clip((y - 200) / 330, 0, 1) * fog)[..., None]
    a = np.clip(lit[..., 3:], 0, 1); c = np.clip(lit[..., :3] / np.maximum(a, 1e-3), 0, None); c = c * (2.51 * c + .03) / (c * (2.43 * c + .59) + .14); c = np.clip(c, 0, 1) ** (1 / 2.2); c = np.clip(c + .8 * (c - gaussian_filter(c, (1.4, 1.4, 0))), 0, 1)
    half = ground * (1 - a) + c * a; both = np.concatenate([half, half[:, ::-1]], 1)
    tail = f"-{other}" if other else ""
    # the skull alone, every bone as it was: the hoses that hung around it and ended nowhere are left out
    if not other: full = sheet.crop((437, 200, 907, 756)).resize((940, 1112), Image.LANCZOS).filter(ImageFilter.UnsharpMask(2.2, 70, 2)); mask = Image.new("L", (1880, 2224), 0); ImageDraw.Draw(mask).polygon([(4 * q[0], 4 * q[1]) for q in BONE_EDGE] + [(4 * (469.5 - q[0]), 4 * q[1]) for q in BONE_EDGE[::-1]], fill=255); full.putalpha(mask.resize((940, 1112), Image.LANCZOS).filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(1.8))); full.save(here / "skull.webp", quality=84, method=6)
    both += np.random.default_rng(1).normal(0, .005, both.shape[:2])[..., None]; Image.fromarray((np.clip(both, 0, 1) * 255 + .5).astype("u1")).save(here / f"scene{tail}.webp", quality=76, method=6)
    on = way[..., 2] > .5; lum = (c.mean(2) * on); lum = np.clip(lum / np.quantile(lum[on], .985), 0, 1); soft = gaussian_filter(on.astype("f4"), 4.5 * FINE); inside = np.clip(gaussian_filter(on.astype("f4"), 1.6 * FINE) * 2 - 1, 0, 1) * on
    from scipy.ndimage import distance_transform_edt
    i = distance_transform_edt(~on, return_distances=False, return_indices=True); d, n = way[..., 0][i[0], i[1]], way[..., 1][i[0], i[1]]; seen = soft > .012                 # the light around a cable belongs to the nearest one
    top = np.stack([np.clip(d * 256, 0, 255) * seen, n * 64 * 4 * seen, 0 * d], 2); low = np.round(np.stack([lum, soft, inside], 2) * seen[..., None] * 31) * (255 / 31); Image.fromarray((np.concatenate([top, low]) + .5).clip(0, 255).astype("u1")).save(here / f"flow{tail}.webp", lossless=True, quality=100, method=6)


if __name__ == "__main__":
    if samples: main()
    finish()
