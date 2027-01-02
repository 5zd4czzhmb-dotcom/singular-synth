#!/usr/bin/env python3
"""The raptor skull of KICK BOOSTER, sculpted from formulas: no picture and no scan of anyone else. Units: 10 for the length of the skull; x to its left, y towards the snout, z up.
Needs Blender as a module (pip install bpy OpenEXR scikit-image scipy). Usage: raptor.py <work folder> look [grid step] [samples]   one picture, to judge the shape
                                                                                 raptor.py <work folder> make                          every layer of the interface"""
import math, pathlib, random, sys
import numpy as np
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.interpolate import PchipInterpolator
from skimage.measure import marching_cubes
here = pathlib.Path(__file__).parent; out = pathlib.Path(sys.argv[1]); out.mkdir(exist_ok=True)

# ---------------------------------------------------------------- tools on the grid
sm = lambda a, b, k: np.minimum(a, b) - np.maximum(k - np.abs(a - b), 0) ** 2 / (4 * k)                 # the two together, with a soft seam
cut = lambda a, b, k: -sm(-a, -b, k)                                                                     # a where b is, soft
curve = lambda pts: PchipInterpolator(*zip(*pts), extrapolate=True)
def seg2(y, z, pts):
    """Distance to a line of points drawn on the side of the skull."""
    d = np.full(y.shape, 9., "f4")
    for (a, b), (c, e) in zip(pts, pts[1:]): t = np.clip(((y - a) * (c - a) + (z - b) * (e - b)) / max(1e-6, (c - a) ** 2 + (e - b) ** 2), 0, 1); d = np.minimum(d, np.hypot(y - a - t * (c - a), z - b - t * (e - b)))
    return d
def poly2(y, z, pts, r=0.):
    """Signed distance to a closed outline, its corners rounded by r."""
    d = seg2(y, z, pts + pts[:1]); inside = np.zeros(y.shape, bool)
    for (a, b), (c, e) in zip(pts, pts[1:] + pts[:1]): inside ^= ((b > z) != (e > z)) & (y < (c - a) * (z - b) / ((e - b) or 1e-9) + a)
    return np.where(inside, -d, d) - r
def oval2(y, z, cy, cz, ry, rz, turn=0.): c, s = math.cos(turn), math.sin(turn); u, v = (y - cy) * c + (z - cz) * s, (z - cz) * c - (y - cy) * s; k = np.hypot(u / ry, v / rz); return (k - 1) * min(ry, rz)
def rod(g, pts, radii, k=.12, flat=1.):
    """A bar of bone through points, thicker or thinner on its way."""
    X, Y, Z = g; d = np.full(X.shape, 9., "f4")
    for (a, r), (b, q) in zip(zip(pts, radii), list(zip(pts, radii))[1:]):
        lo = np.minimum(a, b) - max(r, q) - .8; hi = np.maximum(a, b) + max(r, q) + .8; s = tuple(slice(max(0, int((lo[i] - LOW[i]) / STEP)), max(0, int((hi[i] - LOW[i]) / STEP) + 1)) for i in range(3)); x, y, z = X[s], Y[s], Z[s]; v = np.subtract(b, a); t = np.clip(((x - a[0]) * v[0] + (y - a[1]) * v[1] + (z - a[2]) * v[2]) / (v @ v), 0, 1); d[s] = sm(d[s], np.sqrt(((x - a[0] - t * v[0]) / flat) ** 2 + (y - a[1] - t * v[1]) ** 2 + (z - a[2] - t * v[2]) ** 2) - (r + (q - r) * t), k)
    return d
def ball(g, c, r): X, Y, Z = g; k = np.sqrt(((X - c[0]) / r[0]) ** 2 + ((Y - c[1]) / r[1]) ** 2 + ((Z - c[2]) / r[2]) ** 2); return (k - 1) * min(r)
def grain(shape, size, seed): n = gaussian_filter(np.random.default_rng(seed).standard_normal(shape).astype("f4"), size / STEP); return n / n.std()

LOW, STEP = (0, 0, 0), .05
def space(lo, hi, step):
    global LOW, STEP; LOW, STEP = lo, step; return np.meshgrid(*[np.arange(lo[i], hi[i], step, "f4") for i in range(3)], indexing="ij")
def skin(f, colour=None):
    """The mesh where f is 0, both sides of it, with how hollow each point is."""
    from scipy.ndimage import label
    parts_, _ = label(f < 0); loose = (parts_ > 0) & (parts_ != np.bincount(parts_.ravel())[1:].argmax() + 1); f = np.where(loose, STEP, f); solid = (f < 0).astype("f4"); near = gaussian_filter(solid, .07 / STEP), gaussian_filter(solid, .22 / STEP); v, q, _, _ = marching_cubes(f, 0); hollow = .55 * map_coordinates(near[0], v.T, order=1) + .45 * map_coordinates(near[1], v.T, order=1); v = v * STEP + np.array(LOW); return v.astype("f4"), q, hollow.astype("f4")
def mirrored(f): return np.concatenate([f[:0:-1], f], 0)


# ---------------------------------------------------------------- the skull without its jaw
TOP = curve([(-.6, 3.5), (0, 4.0), (1, 4.35), (2, 4.45), (3, 4.40), (4, 4.02), (5, 3.36), (6, 2.85), (7, 2.62), (8, 2.55), (9, 2.45), (9.6, 2.15), (10, 1.55), (10.4, .9)])
FOOT = curve([(-.6, .7), (0, .7), (1, .85), (2, 1.0), (3, .95), (4, .78), (5, .55), (6, .38), (7, .30), (8, .38), (9, .5), (9.6, .62), (10, .9), (10.4, 1.2)])
LOWSIDE = curve([(-.6, 1.9), (0, 2.0), (1, 2.12), (2, 2.08), (3, 1.85), (4, 1.55), (5, 1.32), (6, 1.15), (7, 1.02), (8, .92), (9, .76), (9.6, .52), (10, .16), (10.4, -.3)])
MIDSIDE = curve([(-.6, 1.7), (0, 1.9), (1, 2.15), (2, 2.1), (3, 1.72), (4, 1.3), (5, 1.06), (6, .92), (7, .83), (8, .77), (9, .66), (9.6, .46), (10, .12), (10.4, -.3)])
TOPSIDE = curve([(-.6, .9), (0, 1.2), (1, 1.72), (2, 1.85), (3, 1.72), (4, 1.24), (5, .78), (6, .56), (7, .48), (8, .46), (9, .42), (9.6, .3), (10, .06), (10.4, -.3)])
ORBIT = (3.15, 2.72, 1.02, 1.12, .1)
ANT = [(4.72, 1.30), (4.82, 2.42), (5.25, 2.50), (6.55, 1.55), (6.45, 1.22)]; FOSSA = [(4.55, 1.12), (4.66, 2.72), (5.5, 2.62), (7.9, 1.62), (7.8, 1.12), (6.4, .98)]
SUTURES = [[(7.95, 2.5), (8.15, 2.1), (8.0, 1.7), (8.3, 1.25), (8.15, .9), (8.35, .45)], [(4.1, 3.75), (4.4, 3.3), (4.25, 2.95), (4.5, 2.65)], [(3.85, .8), (4.05, 1.1), (3.9, 1.35), (4.3, 1.6)], [(1.75, 1.05), (1.9, 1.5), (1.7, 1.85), (1.95, 2.3)], [(4.5, 2.95), (5.4, 2.82), (6.3, 2.35), (7.4, 2.2), (8.1, 2.1)], [(6.9, .95), (7.1, .7), (6.95, .35)], [(2.0, 3.6), (2.2, 3.95), (2.05, 4.3)]]


def side(y, z, rough=True):
    """Half the width of the head at each point of its profile, with everything that can be drawn on its side."""
    zt, zb = TOP(y), FOOT(y); t = (z - zb) / (zt - zb); a, b, c = LOWSIDE(y), MIDSIDE(y), TOPSIDE(y); u = np.clip(t, 0, 1); h = np.where(u < .5, a + (b - a) * (u / .5) ** 1.3, b + (c - b) * ((u - .5) / .5) ** 1.5)
    r = np.clip((t - .78) / .22, 0, None); h = h * np.sqrt(np.clip(1 - np.minimum(r, 1) ** 2, 0, 1)) - 3 * np.clip(t - 1, 0, None); h = h - .10 * np.exp(-((z - zb) / .10) ** 2)
    orbit = oval2(y, z, *ORBIT); ant = poly2(y, z, ANT, .1); fossa = poly2(y, z, FOSSA, .12); maxil = oval2(y, z, 7.15, 1.42, .30, .17, -.15); nose = oval2(y, z, 9.05, 1.80, .52, .25, -.32); back = oval2(y, z, 1.02, 2.25, .5, .98, -.12); holes = [orbit, ant, maxil, nose, back]
    h = h - .17 / (1 + np.exp(fossa / .045)) - .13 / (1 + np.exp((nose - .26) / .05)); h = h + .10 * np.exp(-((orbit - .12) / .15) ** 2) + .05 * np.exp(-((ant - .05) / .09) ** 2) + .07 * np.exp(-((back - .1) / .13) ** 2) + .05 * np.exp(-((fossa - .07) / .08) ** 2)
    if rough:
        rng = random.Random(3); w = .05 * np.sin(y * 9 + 3 * np.sin(z * 7)) + .03 * np.sin(z * 23 + y * 11)
        for line in SUTURES: h = h - .075 * np.exp(-(seg2(y + w, z + .7 * w, line) / .024) ** 2)
        for k in range(15): cy = 5.1 + k * .315; h = h - .11 * np.exp(-(np.hypot(y - cy - rng.uniform(-.05, .05), z - FOOT(cy) - .30 - rng.uniform(-.03, .09)) / rng.uniform(.035, .06)) ** 2)       # where nerves came out, over the teeth
        for k in range(22): cy, cz = rng.uniform(7.7, 9.8), rng.uniform(.9, 2.3); h = h - .05 * np.exp(-(np.hypot(y - cy, z - cz) / rng.uniform(.02, .045)) ** 2)
        for k in range(14): cy = 5.25 + k * .335; h = h + .035 * np.exp(-((y - cy) / .10) ** 2) * np.exp(-((z - FOOT(cy) - .16) / .16) ** 2)                                                              # the roots of the teeth
        for sign in (1, -1):                                                                          # the signs of the other skull, cut by the same hand
            for k in (0, .16): h = h - .05 * np.exp(-(seg2(y, z, [(4.9 + k, 2.98), (5.25 + k * .2, 2.98 + sign * (.17 - k * .5)), (5.6 - k, 2.98)]) / .016) ** 2)
        for a_, b_, c_, d_ in ((3.0, 1.18, 3.1, 1.36), (3.1, 1.36, 3.22, 1.14), (3.34, 1.12, 3.34, 1.34), (3.34, 1.24, 3.5, 1.32), (3.6, 1.10, 3.72, 1.30), (3.72, 1.30, 3.82, 1.08), (8.45, 1.5, 8.6, 1.15), (8.6, 1.15, 8.75, 1.45), (8.45, 1.1, 8.75, 1.05)): h = h - .045 * np.exp(-(seg2(y, z, [(a_, b_), (c_, d_)]) / .016) ** 2)
    return h, holes


def cranium(step):
    g = space((0, -.9, -.2), (2.9, 10.5, 5.1), step); X, Y, Z = g; y, z = Y[0], Z[0]; h, holes = side(y, z); hy, hz = np.gradient(h, step); slope = np.sqrt(1 + np.minimum(hy ** 2 + hz ** 2, 12)); f = ((X - h) / slope).astype("f4")
    thick = .20; h2, _ = side(y, np.minimum(z + .24, 9), False); inner = ((X - h2 + thick) / slope).astype("f4"); f = cut(f, -inner, .05); f = cut(f, (FOOT(y) - z).astype("f4")[None], .07); f = cut(f, (-.35 - y).astype("f4")[None], .1)
    for d, deep in zip(holes, (TOPSIDE(y) * .80, .30, .30, .10, .8)): f = cut(f, -np.maximum(d.astype("f4")[None], np.asarray(deep, "f4") - X), .10)      # each window goes in only as far as the bones of the roof
    f = cut(f, -ball(g, (.98, 1.05, 4.5), (.55, .78, .62)), .12)                                          # the upper window behind the eye
    f = sm(f, ball(g, (0, 1.2, 3.2), (.72, 1.55, .85)), .15); f = sm(f, np.maximum(np.abs(X) - .09, np.maximum(np.abs(Y - 3.9) - 1.5, np.abs(Z - 2.6) - .75)), .2)                                  # braincase, and the wall between the eyes
    f = sm(f, rod(g, [(.86, 5.25, 2.98), (1.36, 4.5, 3.50), (1.80, 3.75, 4.02), (2.02, 3.0, 4.22), (2.12, 2.2, 4.16), (2.16, 1.6, 3.72)], [.08, .22, .30, .25, .27, .18]), .30)                                            # brow
    f = sm(f, rod(g, [(2.06, 2.15, 4.05), (2.14, 1.98, 3.1), (2.16, 2.05, 2.2), (2.1, 2.35, 1.45)], [.22, .15, .15, .19]), .30); f = sm(f, rod(g, [(2.12, 2.2, 1.35), (1.92, 3.3, 1.28), (1.62, 4.2, 1.22), (1.38, 4.9, 1.0)], [.20, .17, .15, .08]), .28)      # behind the eye, and the cheek under it
    f = sm(f, rod(g, [(1.22, 4.42, 3.45), (1.34, 4.36, 2.4), (1.5, 4.35, 1.4)], [.16, .12, .16]), .30); f = sm(f, rod(g, [(1.5, -.2, 4.0), (2.0, .1, 3.3), (2.05, .25, 1.9), (1.95, .1, .75)], [.2, .2, .17, .27]), .28); f = sm(f, rod(g, [(1.95, .1, .95), (2.15, 1.1, 1.08), (2.12, 2.2, 1.32)], [.16, .14, .16]), .14)
    f = sm(f, rod(g, [(0, 5.0, 3.18), (0, 7, 2.56), (0, 8.9, 2.42)], [.05, .08, .06], flat=1.6), .28); f = sm(f, rod(g, [(.45, 4.6, 3.45), (.42, 6, 2.74), (.36, 7.6, 2.44)], [.05, .09, .05]), .26)                # ridges of the nose
    f = sm(f, rod(g, [(.55, 8.9, .75), (.55, 7, .75), (.75, 5, .95), (1.0, 3, 1.15), (1.3, 1, 1.0)], [.10, .12, .12, .14, .16]), .15)                                                              # palate
    w = .035 * np.sin(Y * 8) + .025 * np.sin(Y * 21); mid = np.exp(-((X - np.abs(w)) / .022) ** 2) * (Z > 2.2) * (Y > 2); f = f + .05 * mid                                                       # the seam down the middle
    return f + .020 * grain(f.shape, .17, 1) + .009 * grain(f.shape, .06, 2) + .0035 * grain(f.shape, .025, 3)


# ---------------------------------------------------------------- the jaw, closed; it turns around HINGE
HINGE = (.12, .55)
JAW_X = curve([(-1, 1.75), (0, 1.86), (1.5, 1.9), (3, 1.68), (4.5, 1.34), (6, 1.06), (7.5, .84), (8.7, .62), (9.4, .38), (9.8, .12), (10.2, -.1)]); JAW_Z = curve([(-1, .15), (0, .05), (1.5, .12), (3, -.10), (5, -.30), (7, -.34), (8.5, -.24), (9.8, -.02), (10.2, .05)]); JAW_H = curve([(-1, .12), (-.5, .22), (.3, .38), (1.6, .84), (2.6, .78), (4, .60), (6, .48), (8, .44), (9.2, .40), (9.8, .25), (10.2, .05)])
def jaw(step):
    g = space((0, -1.1, -1.4), (2.5, 10.2, 1.2), step); X, Y, Z = g; y, z = Y[0], Z[0]; u = (z - JAW_Z(y)) / JAW_H(y); h = JAW_X(y) + .12 * (1 - np.clip(np.abs(u), 0, 1.2) ** 2.5) - .05 * u; hole = oval2(y, z, 2.95, -.02, .52, .20, .12); h = h + .05 * np.exp(-((hole - .06) / .09) ** 2)
    for k in range(16): cy = 4.6 + k * .32; h = h - .10 * np.exp(-(np.hypot(y - cy, u + .05 - .12 * math.sin(k * 2.4)) / .05) ** 2)
    for line in ([(4.3, .5), (4.1, .15), (4.35, -.1), (4.0, -.45), (4.2, -.9)], [(1.9, -.1), (2.5, -.45), (3.4, -.5), (4.1, -.45)], [(4.5, -.62), (6, -.66), (7.5, -.6)]): h = h - .07 * np.exp(-(seg2(y + .05 * np.sin(z * 14), z + .04 * np.sin(y * 13), line) / .025) ** 2)
    thick = curve([(-1, .14), (0, .26), (2, .21), (6, .22), (9.3, .27), (10.2, .2)])(y); f = np.maximum(np.abs(X - h + thick) - thick, (np.abs(u) - 1) * JAW_H(y)).astype("f4"); body = cut(np.abs(X - h + thick).astype("f4") - thick.astype("f4"), ((np.abs(u) - 1) * JAW_H(y)).astype("f4")[None], .13); f = cut(body, -hole.astype("f4")[None], .07)
    f = sm(f, ball(g, (1.78, .12, .33), (.42, .30, .2)), .12); f = sm(f, rod(g, [(1.8, -.1, .15), (1.7, -.75, .12), (1.62, -1.0, .32)], [.22, .16, .09]), .15)
    return f + .018 * grain(f.shape, .16, 5) + .009 * grain(f.shape, .06, 6) + .0035 * grain(f.shape, .025, 7)


def tooth(at, way, length, wide, lean, seed, sides=26, rings=26):
    """A blade that curves back, with a fine saw on its rear edge. `lean`: how far its tip goes back, towards -y."""
    rng = random.Random(seed); v, f, hollow = [], [], []; at = np.array(at, "f4"); way = np.array(way, "f4") / np.linalg.norm(way); back = np.array([0, -1, 0], "f4"); over = np.cross(way, back); over /= np.linalg.norm(over); back = np.cross(over, way)
    for i in range(rings):
        t = i / (rings - 1); c = at + way * length * (t - .12) + back * lean * length * t ** 2.1; r = wide * (1 - t ** 1.75) ** .72 * (1 + .10 * math.exp(-(t / .12) ** 2)) + .004
        for k in range(sides): a = 2 * math.pi * k / sides; saw = .035 * (1 if (i * 3 + k) % 2 else -1) * (math.cos(a) > .93) * (t > .15); v.append(c + back * math.cos(a) * r * (1.15 + saw) + over * math.sin(a) * r * .68 * (1 - .15 * math.cos(a))); hollow.append(t)
        if i: f += [((i - 1) * sides + k, (i - 1) * sides + (k + 1) % sides, i * sides + (k + 1) % sides, i * sides + k) for k in range(sides)]
    return v, f, hollow
def teeth(upper):
    rng = random.Random(8 if upper else 9); all_ = []; sizes = [.52, .62, .66, .60, .50, .78, .98, 1.06, .84, 1.0, .88, .70, .76, .58, .48, .36] if upper else [.50, .62, .60, .66, .58, .70, .60, .66, .56, .60, .50, .52, .44, .40, .32]
    for k, s in enumerate(sizes):
        y = (9.86 - .30 * k - .006 * k * k) if upper else (9.66 - .31 * k - .004 * k * k); 
        if upper: x = float(LOWSIDE(y)) - .13; z = float(FOOT(y)) + .03; way = (.10 + .05 * rng.random(), .18 * max(0, 1 - k / 4) - .10, -1)
        else: x = float(JAW_X(y)) - .10; z = float(JAW_Z(y) + JAW_H(y)) - .05; way = (.10, .16 * max(0, 1 - k / 4) - .06, 1)
        s *= (1.12 if upper else 1.05) * rng.uniform(.94, 1.05)
        for m in (1, -1):
            v, f, t = tooth((max(.09, x), y, z), way, s * (1 if m > 0 else rng.uniform(.93, 1.04)), .128 + .06 * s, .34, k); all_.append(([(m * p[0], p[1], p[2]) for p in v], f if m > 0 else [q[::-1] for q in f], t))
    return all_


# ---------------------------------------------------------------- the scene
import bpy
from mathutils import Vector as V, Matrix, noise
def mesh(name, v, f, mat, hollow=None, smooth=True):
    me = bpy.data.meshes.new(name); f = np.asarray(f); me.vertices.add(len(v)); me.vertices.foreach_set("co", np.asarray(v, "f4").ravel()); n = f.shape[1]; me.loops.add(f.size); me.loops.foreach_set("vertex_index", f.ravel().astype("i4")); me.polygons.add(len(f)); me.polygons.foreach_set("loop_start", np.arange(0, f.size, n, "i4")); me.update(); me.validate()
    if smooth: me.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
    if hollow is not None: a = me.attributes.new("hollow", "FLOAT", "POINT"); a.data.foreach_set("value", np.asarray(hollow, "f4"))
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(mat); return ob
class Nodes:
    def __init__(self, name): self.m = bpy.data.materials.new(name); self.m.use_nodes = True; self.t = self.m.node_tree; self.p = next(x for x in self.t.nodes if x.type == "BSDF_PRINCIPLED")
    def add(self, kind, inputs=None, **kw):
        x = self.t.nodes.new(kind)
        for k, v in kw.items(): setattr(x, k, v)
        for k, v in (inputs or {}).items():
            if hasattr(v, "is_output"): self.t.links.new(v, x.inputs[k])
            else: x.inputs[k].default_value = v
        return x
    def ramp(self, value, *stops):
        x = self.add("ShaderNodeValToRGB", {0: value}); e = x.color_ramp.elements
        while len(e) < len(stops): e.new(.5)
        for q, (at, c) in zip(e, stops): q.position = at; q.color = (*(c if isinstance(c, tuple) else (c,) * 3), 1)
        return x.outputs[0]
    def math(self, how, a, b): return self.add("ShaderNodeMath", {0: a, 1: b}, operation=how).outputs[0]
    def mix(self, a, b, by, how="MIX"): return self.add("ShaderNodeMix", {0: by, 6: a, 7: b}, data_type="RGBA", blend_type=how).outputs[2]
def bone():
    """Old bone: ivory on the crests, brown in the hollows, stains, hairline cracks, fibres."""
    n = Nodes("bone"); at = n.add("ShaderNodeTexCoord").outputs["Object"]; hollow = n.add("ShaderNodeAttribute", attribute_name="hollow").outputs["Fac"]
    big = n.add("ShaderNodeTexNoise", {"Vector": at, "Scale": .9, "Detail": 9, "Roughness": .6}).outputs[0]; fine = n.add("ShaderNodeTexNoise", {"Vector": at, "Scale": 7, "Detail": 12, "Roughness": .68}).outputs[0]
    long_ = n.add("ShaderNodeMapping", {"Vector": at, "Scale": (9, 1.6, 9)}).outputs[0]; fibre = n.add("ShaderNodeTexNoise", {"Vector": long_, "Scale": 3, "Detail": 9, "Roughness": .7}).outputs[0]
    warp = n.mix(at, n.add("ShaderNodeTexNoise", {"Vector": at, "Scale": 2.2, "Detail": 6}).outputs[1], .28); cells = n.add("ShaderNodeTexVoronoi", {"Vector": warp, "Scale": 1.35}, feature="DISTANCE_TO_EDGE").outputs[0]; crack = n.ramp(cells, (0, 1.), (.011, 0.)); few = n.ramp(n.add("ShaderNodeTexNoise", {"Vector": at, "Scale": .7}).outputs[0], (.47, 0.), (.60, 1.)); crack = n.math("MULTIPLY", crack, few)
    base = n.ramp(big, (.30, (.13, .098, .068)), (.48, (.33, .27, .20)), (.66, (.56, .485, .385))); base = n.mix(base, n.ramp(fine, (.34, (.30, .23, .16)), (.62, (1., .95, .86))), .62, "MULTIPLY"); base = n.mix(base, n.ramp(fibre, (.36, (.45, .36, .27)), (.55, (1., 1., 1.))), .5, "MULTIPLY")
    base = n.mix(base, n.ramp(hollow, (.40, (1.28, 1.22, 1.12)), (.52, (.92, .88, .82)), (.66, (.16, .105, .07))), 1, "MULTIPLY"); ao = n.add("ShaderNodeAmbientOcclusion", {"Distance": .55}, samples=6).outputs["AO"]; base = n.mix(base, n.ramp(ao, (.25, (.10, .06, .045)), (.85, (1., 1., 1.))), .9, "MULTIPLY"); base = n.mix(base, (.018, .011, .008, 1), crack)
    high = n.math("SUBTRACT", n.math("ADD", n.math("MULTIPLY", fine, .55), n.math("MULTIPLY", fibre, .5)), n.math("MULTIPLY", crack, .9)); n.t.links.new(n.add("ShaderNodeBump", {"Strength": .62, "Distance": .045, "Height": high}).outputs[0], n.p.inputs["Normal"]); n.t.links.new(base, n.p.inputs["Base Color"]); n.t.links.new(n.ramp(fine, (.3, .42), (.7, .72)), n.p.inputs["Roughness"]); return n.m
def ivory():
    n = Nodes("ivory"); at = n.add("ShaderNodeTexCoord").outputs["Object"]; t = n.add("ShaderNodeAttribute", attribute_name="hollow").outputs["Fac"]; grain_ = n.add("ShaderNodeTexNoise", {"Vector": n.add("ShaderNodeMapping", {"Vector": at, "Scale": (14, 14, 1.6)}).outputs[0], "Scale": 2.4, "Detail": 8, "Roughness": .65}).outputs[0]
    c = n.ramp(t, (.02, (.07, .04, .025)), (.2, (.28, .19, .115)), (.5, (.56, .45, .32)), (1., (.80, .71, .57))); c = n.mix(c, n.ramp(grain_, (.35, (.40, .30, .21)), (.58, (1., 1., 1.))), .6, "MULTIPLY"); n.t.links.new(c, n.p.inputs["Base Color"]); n.p.inputs["Roughness"].default_value = .27; n.t.links.new(n.add("ShaderNodeBump", {"Strength": .25, "Distance": .03, "Height": grain_}).outputs[0], n.p.inputs["Normal"]); n.p.inputs["Coat Weight"].default_value = .25; return n.m
def plain(name, colour, rough, metal=0.): n = Nodes(name); n.p.inputs["Base Color"].default_value = (*colour, 1); n.p.inputs["Roughness"].default_value = rough; n.p.inputs["Metallic"].default_value = metal; return n.m

def tube(path, r, mat, sides=18, ring=0., name="hose"):
    """A hose, or a strand of flesh, through the points."""
    pts = [V(path[0])] + [V(p) for p in path] + [V(path[-1])]; line = []
    for i in range(1, len(pts) - 2):
        for s in range(30): t = s / 30; a, b, c, d = pts[i - 1:i + 3]; line.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    v, f = [], []; sidev = None; along = 0
    for i, p in enumerate(line):
        t = (line[min(len(line) - 1, i + 1)] - line[max(0, i - 1)]).normalized(); sidev = (sidev - t * sidev.dot(t)).normalized() if sidev else t.cross(V((1, .1, .2))).normalized(); over = t.cross(sidev); along += (p - line[i - 1]).length if i else 0; e = r * (1 + ring * math.tanh(3 * math.sin(along / r * 3.6)))
        for k in range(sides): a = 2 * math.pi * k / sides; w = e * (1 + (0 if ring else .35 * noise.noise(p * 3 + V((a, 0, 0))))); v.append(p + (sidev * math.cos(a) + over * math.sin(a)) * w)
        if i: f += [((i - 1) * sides + k, (i - 1) * sides + (k + 1) % sides, i * sides + (k + 1) % sides, i * sides + k) for k in range(sides)]
    return mesh(name, [tuple(q) for q in v], f, mat)
def lamp(at, aim, colour, power, size):
    d = bpy.data.lights.new("l", "AREA"); d.energy = power; d.color = colour; d.shape = "DISK"; d.size = size; o = bpy.data.objects.new("l", d); o.location = at; o.rotation_euler = (V(aim) - V(at)).to_track_quat("-Z", "Y").to_euler(); bpy.context.scene.collection.objects.link(o); return o
def glow(at, colour, power, size): d = bpy.data.lights.new("g", "POINT"); d.energy = power; d.color = colour; d.shadow_soft_size = size; o = bpy.data.objects.new("g", d); o.location = at; bpy.context.scene.collection.objects.link(o); return o

OPEN = 24.                                                                # degrees between the jaws, at rest
def parts(step):
    f = out / f"raptor-{step}.npz"
    if not f.exists():
        def half(f_): v, q, h = skin(mirrored(f_)); v[:, 0] -= (f_.shape[0] - 1) * STEP + LOW[0]; return v, q[:, ::-1], h
        a = half(cranium(step)); c = half(jaw(step)); np.savez(f, av=a[0], af=a[1], ah=a[2], cv=c[0], cf=c[1], ch=c[2])
    return np.load(f)
def scene(step, eye=(10.5, 24, 4.2), aim=(.42, 4.9, -.18), lens=70, size=(470, 556), scale=1.):
    bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True; next(x for x in w.node_tree.nodes if x.type == "BACKGROUND").inputs[0].default_value = (.016, .013, .013, 1); b, e = bone(), ivory(); d = parts(step); up, low = [], []
    up.append(mesh("cranium", d["av"], d["af"], b, d["ah"])); low.append(mesh("jaw", d["cv"], d["cf"], b, d["ch"]))
    for where, group in ((True, up), (False, low)):
        for v, f, t in teeth(where): group.append(mesh("tooth", v, f, e, t))
    rubber = plain("rubber", (.012, .011, .011), .33); flesh = plain("flesh", (.16, .012, .012), .38); dark = plain("dark", (.004, .003, .003), .9); up.append(mesh("back", [(-1.5, .2, 3.6), (1.5, .2, 3.6), (1.5, .1, .85), (-1.5, .1, .85)], [(0, 1, 2, 3)], dark))
    for m in (1, -1):
        for k, x in enumerate((.35, .8)): up.append(tube([(m * x, .3, .4 - .3 * k), (m * x * .9, 2.0, .3 - .3 * k), (m * x * 1.3, 3.4, .95)], .13, rubber, 16, .09))
    turn = Matrix.Translation((0, HINGE[0], HINGE[1])) @ Matrix.Rotation(-math.radians(OPEN), 4, "X") @ Matrix.Translation((0, -HINGE[0], -HINGE[1]))
    for o in low: o.matrix_world = turn
    rng = random.Random(2)
    for m in (1, -1):
        for k in range(13): x = 1.20 + .05 * k; y = .85 + .21 * k; a = turn @ V((m * (1.58 - .014 * k), y + .42, .5)); mid = V((m * (x - .12), y + .2 + rng.uniform(-.1, .1), (1.1 + a.z) / 2)); low.append(tube([(m * x, y, 1.25), tuple(mid), tuple(a)], rng.choice((.028, .045, .065)), flesh, 10))      # what still holds the jaw
    cam = bpy.data.cameras.new("c"); cam.lens = lens; cam.sensor_width = 36; cam.sensor_fit = "VERTICAL"; cam.sensor_height = 36; o = bpy.data.objects.new("c", cam); o.location = eye; o.rotation_euler = (V(aim) - V(eye)).to_track_quat("-Z", "Y").to_euler(); s.collection.objects.link(o); s.camera = o; r = s.render; r.engine = "CYCLES"; r.resolution_x, r.resolution_y = int(size[0] * scale), int(size[1] * scale); r.film_transparent = True; c = s.cycles; c.use_denoising = True; c.max_bounces = 5; r.threads_mode = "AUTO"
    s.view_settings.view_transform = "Standard"; return s, up, low
def shine(s):
    """The light of the reference: warm from above, cold on the sides, red from below."""
    return [lamp((-2.5, 15, 13), (0, 5.5, 2), (1, .93, .84), 2300, 1.3), lamp((11, 8, 5), (0, 4, 1.5), (1, .9, .8), 420, 1.5), lamp((-10, 1, 7), (0, 3, 2), (.72, .82, 1), 700, 1.5), lamp((1, 6, -9), (0, 4, 0), (1, .05, .03), 330, 2.), lamp((-7, 2, -3), (0, 4, 0), (1, .05, .03), 420, 1.2), lamp((8, 0, -3), (0, 2, 0), (1, .05, .03), 260, 1.2)]
def shot(s, name, samples): s.cycles.samples = samples; s.render.filepath = str(out / name); s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"; bpy.ops.render.render(write_still=True)

def grade(a):
    """From the light of the scene to the picture: dark, with crests that stand out, like the reference."""
    from PIL import Image
    c, al = a[..., :3].astype("f4") / 255, a[..., 3:].astype("f4") / 255; lum = c @ np.array([.3, .59, .11], "f4"); big = gaussian_filter(lum, 14); fine = gaussian_filter(lum, 1.3); more = (1.10 * lum + .50 * (lum - big) + .9 * (lum - fine)); k = np.clip(more, 0, None) / np.maximum(lum, 1e-3); c = c * np.clip(k, 0, 2.2)[..., None]; c = np.clip(c, 0, 1); c = c * c * (3 - 2 * c) * .55 + c * .45; g = (c @ np.array([.3, .59, .11], "f4"))[..., None]; c = g + (c - g) * .92
    return np.concatenate([np.clip(c * 255 + .5, 0, 255), al * 255], -1).astype("u1")
def make(step=.022, samples=110, scale=2., quick=False):
    """skull-raptor.webp: both layers as they rest, for a browser without WebGL.  raptor.webp: the head, then the jaw.  raptor-light.webp: what the eyes (red) and the throat (green) light on each.  raptor.json: how the jaw turns on the picture, and where things are."""
    import json
    from PIL import Image
    from bpy_extras.object_utils import world_to_camera_view as see
    s, up, low = scene(step, scale=scale); cam = s.camera; W, H = 470, 556; bpy.context.view_layer.update(); at = lambda p: (lambda q: (q.x * W, (1 - q.y) * H))(see(s, cam, V(p)))
    hinge = V((0, *HINGE)); pts = [low[0].matrix_world @ v.co for v in list(low[0].data.vertices)[::997]]; spin = lambda p, deg: hinge + Matrix.Rotation(-math.radians(deg), 3, "X") @ (p - hinge); flat = np.array([at(p) for p in pts]); fits = {}
    for deg in (-8, -4, 4, 8): to = np.array([at(spin(p, deg)) for p in pts]); m, *_ = np.linalg.lstsq(np.c_[flat, np.ones(len(flat))], to - flat, rcond=None); fits[deg] = m; print("jaw", deg, "worst", float(np.abs(np.c_[flat, np.ones(len(flat))] @ m + flat - to).max()))
    turn_ = (fits[4] - fits[-4]) / 8; json.dump({"turn": [[round(float(x), 6) for x in r] for r in turn_.T], "eye": at((1.3, 3.1, 2.75)), "nose": at((.6, 9.05, 1.8)), "throat": at((0, 3.0, -.3)), "hinge": at((1.8, *HINGE))}, open(here / "raptor.json", "w"))
    lamps = shine(s); layers, lights = [], []; eyes = [glow((m * .95, 3.3, 2.5), (1, 1, 1), 90, .12) for m in (1, -1)]; throat = [glow((0, 4.2, -.1), (1, 1, 1), 150, .3), glow((0, 1.6, .2), (1, 1, 1), 90, .2)]; world = next(x for x in s.world.node_tree.nodes if x.type == "BACKGROUND").inputs[1]
    def see_(group, others):
        for o in group: o.visible_camera = True
        for o in others: o.visible_camera = False
    def read(name): return np.asarray(Image.open(out / name))
    for name, group, others in (("head", up, low), ("jaw", low, up)):
        see_(group, others); pair = []
        for way, on in (("lit", lamps), ("eyes", eyes), ("throat", throat)):
            for l in lamps + eyes + throat: l.hide_render = l not in on
            world.default_value = 1. if way == "lit" else 0.; shot(s, f"{name}-{way}.png", samples if way == "lit" else samples // 2)
            if way == "lit": layers.append(grade(read(f"{name}-{way}.png")))
            else: a = read(f"{name}-{way}.png").astype("f4"); pair.append((a[..., :3].mean(-1) * a[..., 3] / 255))
        lights.append(np.stack([pair[0], pair[1], pair[0] * 0], -1).astype("u1"))
    head, jaw_ = (Image.fromarray(x, "RGBA") for x in layers); both = Image.alpha_composite(jaw_, head); both.save(here / "skull-raptor.webp", quality=86, method=6); Image.fromarray(np.concatenate(layers, 1), "RGBA").save(here / "raptor.webp", quality=84, method=6); Image.fromarray(np.concatenate(lights, 1)).resize((940, 556), Image.LANCZOS).save(here / "raptor-light.webp", quality=72, method=6)

if __name__ == "__main__" and sys.argv[2] == "look":
    step = float(sys.argv[3]) if len(sys.argv) > 3 else .05; n = int(sys.argv[4]) if len(sys.argv) > 4 else 24
    views = {"a": {}, "b": dict(eye=(8.2, 24.5, 1.2), aim=(.3, 5, -.05), lens=74), "c": dict(eye=(7, 25, 6.5), aim=(.2, 5.2, -.1), lens=74)}
    for k in (sys.argv[5] if len(sys.argv) > 5 else "abc"): s, up, low = scene(step, **views[k]); shine(s); shot(s, f"look-{k}.png", n)
if __name__ == "__main__" and sys.argv[2] == "make": make(*(float(x) for x in sys.argv[3:4]), *(int(x) for x in sys.argv[4:5]), *(float(x) for x in sys.argv[5:6]))
