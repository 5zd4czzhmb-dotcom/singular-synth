#!/usr/bin/env python3
"""Builds and renders the dark place behind the skull, one for each style: nothing in it comes from a photo or from someone else's picture.
Needs Blender as a module (pip install bpy). Usage: places.py <output folder> [size in %] [samples] [style ...]
Writes <style>.npz with the light and the distance of every point of the right half; lair.py then mirrors, adds the air and the skull's own cables."""
import math, pathlib, random, sys
import bpy, numpy as np
from mathutils import Vector, noise
V = Vector; out = pathlib.Path(sys.argv[1]); size = int(sys.argv[2]) if len(sys.argv) > 2 else 50; samples = int(sys.argv[3]) if len(sys.argv) > 3 else 48


# ---------------------------------------------------------------- matter
def matter(name, dark, lit, rough=.75, scale=3., bump=.6, metal=0., glow=None, grain="noise", stretch=(1, 1, 1)):
    """Two colours by the relief, a bump at three sizes, the hollows darker. glow: (colour, strength, how much of the surface) shines through the cracks."""
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; n, l = t.nodes, t.links; p = next(x for x in n if x.type == "BSDF_PRINCIPLED")
    def add(kind, **kw):
        x = n.new(kind)
        for k, v in kw.items(): setattr(x, k, v)
        return x
    at = add("ShaderNodeNewGeometry"); mp = add("ShaderNodeMapping"); mp.inputs["Scale"].default_value = stretch; l.new(at.outputs["Position"], mp.inputs[0])
    big = add("ShaderNodeTexNoise"); big.inputs["Scale"].default_value = scale; big.inputs["Detail"].default_value = 14; big.inputs["Roughness"].default_value = .62; l.new(mp.outputs[0], big.inputs["Vector"])
    cells = add("ShaderNodeTexVoronoi", feature="DISTANCE_TO_EDGE"); cells.inputs["Scale"].default_value = scale * (1.3 if glow else 2.6)
    warp = add("ShaderNodeMix", data_type="RGBA"); warp.inputs[0].default_value = .42; l.new(mp.outputs[0], warp.inputs[6]); l.new(big.outputs["Color"], warp.inputs[7]); l.new(warp.outputs[2], cells.inputs["Vector"])
    crack = add("ShaderNodeMapRange"); crack.inputs["From Max"].default_value = .035; l.new(cells.outputs["Distance"], crack.inputs["Value"])
    high = add("ShaderNodeMath", operation="MULTIPLY_ADD"); l.new(crack.outputs[0], high.inputs[0]); high.inputs[1].default_value = .16 if grain == "cracks" else .03; l.new(big.outputs[0], high.inputs[2])
    b = add("ShaderNodeBump"); b.inputs["Strength"].default_value = bump; b.inputs["Distance"].default_value = .55 / scale; l.new(high.outputs[0], b.inputs["Height"]); l.new(b.outputs[0], p.inputs["Normal"])
    ramp = add("ShaderNodeValToRGB"); ramp.color_ramp.elements[0].position = .36; ramp.color_ramp.elements[1].position = .68; ramp.color_ramp.elements[0].color = (*dark, 1); ramp.color_ramp.elements[1].color = (*lit, 1); l.new(big.outputs[0], ramp.inputs[0])
    ao = add("ShaderNodeAmbientOcclusion", samples=4); ao.inputs["Distance"].default_value = .5; l.new(ramp.outputs[0], ao.inputs["Color"])
    deep = add("ShaderNodeMix", data_type="RGBA", blend_type="MULTIPLY"); deep.inputs[0].default_value = .8; l.new(ramp.outputs[0], deep.inputs[6]); l.new(ao.outputs["Color"], deep.inputs[7]); l.new(deep.outputs[2], p.inputs["Base Color"])
    p.inputs["Roughness"].default_value = rough; p.inputs["Metallic"].default_value = metal
    if glow:
        c, power, much = glow; low = add("ShaderNodeMapRange"); low.inputs["From Min"].default_value = much; low.inputs["From Max"].default_value = 0; l.new(cells.outputs["Distance"], low.inputs["Value"])
        some = add("ShaderNodeMath", operation="MULTIPLY"); l.new(low.outputs[0], some.inputs[0]); patch = add("ShaderNodeTexNoise"); patch.inputs["Scale"].default_value = scale * .35; l.new(at.outputs["Position"], patch.inputs["Vector"]); where = add("ShaderNodeMapRange"); where.inputs["From Min"].default_value = .54; where.inputs["From Max"].default_value = .74; l.new(patch.outputs[0], where.inputs["Value"]); l.new(where.outputs[0], some.inputs[1])
        st = add("ShaderNodeMath", operation="MULTIPLY"); l.new(some.outputs[0], st.inputs[0]); st.inputs[1].default_value = power; l.new(st.outputs[0], p.inputs["Emission Strength"]); p.inputs["Emission Color"].default_value = (*c, 1)
    return m


def shine(name, colour, power):
    m = bpy.data.materials.new(name); m.use_nodes = True; p = next(x for x in m.node_tree.nodes if x.type == "BSDF_PRINCIPLED"); p.inputs["Base Color"].default_value = (0, 0, 0, 1); p.inputs["Emission Color"].default_value = (*colour, 1); p.inputs["Emission Strength"].default_value = power; return m


BONE = lambda: matter("bone", (.19, .15, .105), (.45, .375, .28), .55, 8, 1., grain="cracks")
CABLE = lambda: matter("cable", (.012, .011, .011), (.06, .052, .048), .52, 9, .5, .3)


# ---------------------------------------------------------------- shapes
def put(name, verts, faces, mat, smooth=True):
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in verts], [], faces); me.update(); ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); me.materials.append(mat)
    if smooth: me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
    return ob


def wave(p, scale, depth=4): return noise.fractal(p * scale, 1, 2.1, depth)


def tube(path, radii, mat, sides=18, rough=0., freq=1.5, twist=0., flute=0., rings=0., seed=0):
    """A skin around a path. rough: bumps, flute: lengthwise folds like bark or muscle, rings: the ribs of a hose."""
    verts, faces = [], []; n = len(path); up = V((0, 0, 1)); off = V((seed * 7.3, seed * 3.1, seed * 5.7))
    along = 0; side = None
    for i, p in enumerate(path):
        t = (path[min(n - 1, i + 1)] - path[max(0, i - 1)]).normalized(); side = (side - t * side.dot(t)).normalized() if side is not None else t.cross(up if abs(t.dot(up)) < .9 else V((1, 0, 0))).normalized(); over = t.cross(side)
        if i: along += (p - path[i - 1]).length
        for k in range(sides):
            a = 2 * math.pi * k / sides + twist * along; d = side * math.cos(a) + over * math.sin(a); r = radii[i]
            r *= 1 + flute * (abs(math.sin(a * 2.5 + 2 * noise.noise(p * .7 + off))) - .5) + (rings * (1 if int(along / (radii[i] * .55 + 1e-4)) % 2 else -1) if rings else 0)
            if rough: r += rough * radii[i] * wave(p + d * radii[i] + off, freq)
            verts.append(p + d * r)
        if i: faces += [((i - 1) * sides + k, (i - 1) * sides + (k + 1) % sides, i * sides + (k + 1) % sides, i * sides + k) for k in range(sides)]
    faces += [tuple(range(sides))[::-1], tuple((n - 1) * sides + k for k in range(sides))]
    return put("tube", verts, faces, mat)


def bend(points, steps):
    """A smooth path through the points."""
    p = [V(points[0])] + [V(q) for q in points] + [V(points[-1])]; r = []
    for i in range(1, len(p) - 2):
        for s in range(steps):
            t = s / steps; a, b, c, d = p[i - 1:i + 3]; r.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return r + [V(points[-1])]


def horn(points, thick, mat, steps=14, seed=0, tip=.02): path = bend(points, steps); n = len(path); return tube(path, [thick * (1 - i / (n - 1)) ** .75 + tip * thick for i in range(n)], mat, 28, .16, 3.5, flute=.16, seed=seed)
def hose(points, thick, mat, steps=40): path = bend(points, steps); return tube(path, [thick] * len(path), mat, 14, rings=.055)


def tree(x, y, tall, thick, mat, seed, lean=0., reach=1., depth=4, limbs=4, roots=6):
    rng = random.Random(seed)
    def grow(at, way, length, r, level):
        steps = 70 if level == 0 else 26 if level == 1 else 12; path, radii, p, d = [], [], V(at), V(way).normalized()
        for i in range(steps + 1):
            t = i / steps; path.append(p.copy()); radii.append(r * (1 - .62 * t) * (1 + (1.1 * math.exp(-t * 9) if level == 0 else 0)) if level < depth else r * (1 - .95 * t)); d_ = 22 / steps if level == 0 else 13 / steps; w = V((noise.noise(p * .55 + V((seed * 9, level * 5, 0))), noise.noise(p * .55 + V((0, seed * 9, level * 3))), noise.noise(p * .55 + V((level * 7, 0, seed * 9))) * .6)); d = (d + (w * (.34 if level == 0 else .62) + V((lean * .03, 0, .05 if level < 2 else -.01))) * d_).normalized(); p = p + d * length / steps
        tube(path, radii, mat, 44 if level == 0 else 16 if level < 3 else 6, .30 if level < 2 else .15, 2.6, twist=.5, flute=.42 if level == 0 else .25, seed=seed + level)
        if level >= depth: return
        for k in range(limbs if level else limbs + 2):
            i = int(steps * rng.uniform(.42 if level == 0 else .25, .98)); a = rng.uniform(0, 2 * math.pi); d = (path[i] - path[max(0, i - 1)]).normalized(); s = V((math.cos(a), math.sin(a) * .7, rng.uniform(-.25, .75)))
            grow(path[i], d * .45 + s, length * rng.uniform(.42, .68) * reach, radii[i] * rng.uniform(.45, .7), level + 1)
    grow((x, y, -.15), (lean, 0, 1), tall, thick, 0)
    for k in range(roots):
        a = 2 * math.pi * (k + rng.random() * .7) / roots; pts = [(x, y, thick * 1.5)]
        for j in range(1, 6): a += rng.uniform(-.45, .45); s = thick * (1 + j * 1.25); pts.append((x + math.cos(a) * s, y + math.sin(a) * s, max(-.05, thick * (.75 - .2 * j)) + rng.uniform(-.02, .06)))
        path = bend(pts, 8); n = len(path); tube(path, [thick * .55 * (1 - .8 * i / n) for i in range(n)], mat, 12, .3, 2.6, flute=.3, seed=seed + k)


def ground(mat, high=.25, freq=.5, fine=.05, base=0., to=40., bowl=0., sharp=False, res=(260, 220)):
    """Finer near the eye. bowl lifts the sides."""
    verts, faces = [], []; nx, ny = res
    for j in range(ny):
        y = -5.6 + (to + 5.6) * (j / (ny - 1)) ** 1.8
        for i in range(nx):
            x = (i / (nx - 1) * 2 - .5) * (3.2 + (y + 6) * .9); p = V((x, y, 0)); h = wave(p + V((3, 1, 8)), freq, 5); h = (1 - abs(h)) ** 2 - .5 if sharp else h; verts.append((x, y, base + high * h + fine * wave(p, freq * 7, 4) + bowl * (x / (3 + .6 * (y + 6))) ** 2))
    for j in range(ny - 1): faces += [(j * nx + i, j * nx + i + 1, (j + 1) * nx + i + 1, (j + 1) * nx + i) for i in range(nx - 1)]
    return put("ground", verts, faces, mat)


def rock(at, r, mat, seed=0, stretch=(1, 1, 1), jag=.45, freq=.9, cuts=5, smooth=True):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=cuts, radius=1); ob = bpy.context.object; me = ob.data; off = V((seed * 3.7, seed * 1.9, seed * 2.3))
    for v in me.vertices: p = v.co.copy(); v.co = p * (1 + jag * wave(p + off, freq, 5)) * r
    ob.location = at; ob.scale = stretch; me.materials.append(mat); me.polygons.foreach_set("use_smooth", [smooth] * len(me.polygons)); return ob


def box(at, dims, mat, bevel=.02, turn=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at, rotation=turn); ob = bpy.context.object; ob.scale = dims; bpy.ops.object.transform_apply(location=False, rotation=False, scale=True); ob.data.materials.append(mat)
    if bevel: m = ob.modifiers.new("b", "BEVEL"); m.width = bevel; m.segments = 2
    return ob


def turned(at, profile, mat, sides=40, notch=0, deep=0.):
    """A column: a profile of (radius, height) turned around."""
    verts, faces = [], []
    for r, z in profile: verts += [V(at) + V((math.cos(2 * math.pi * k / sides) * r * (1 - deep * (notch and abs(math.cos(math.pi * k * notch / sides)) ** 3)), math.sin(2 * math.pi * k / sides) * r * (1 - deep * (notch and abs(math.cos(math.pi * k * notch / sides)) ** 3)), z)) for k in range(sides)]
    for i in range(1, len(profile)): faces += [((i - 1) * sides + k, (i - 1) * sides + (k + 1) % sides, i * sides + (k + 1) % sides, i * sides + k) for k in range(sides)]
    return put("turned", verts, faces, mat, True)


def ring(at, r, thick, mat, turn=(math.pi / 2, 0, 0), minor=12, major=128):
    bpy.ops.mesh.primitive_torus_add(location=at, rotation=turn, major_radius=r, minor_radius=thick, major_segments=major, minor_segments=minor); ob = bpy.context.object; ob.data.materials.append(mat); bpy.ops.object.shade_smooth(); return ob


def field(f, lo, hi, step, mat):
    """The skin of a formula, where f changes sign."""
    from skimage.measure import marching_cubes
    ax = [np.arange(lo[i], hi[i], step) for i in range(3)]; g = np.meshgrid(*ax, indexing="ij"); v, q, _, _ = marching_cubes(f(*g), 0, spacing=(step,) * 3); return put("field", v + np.array(lo), [tuple(int(i) for i in a) for a in q], mat)


def lamp(at, colour, power, size=1., aim=None):
    d = bpy.data.lights.new("l", "AREA" if aim else "POINT"); d.energy = power; d.color = colour
    if aim: d.shape = "DISK"; d.size = size
    else: d.shadow_soft_size = size
    ob = bpy.data.objects.new("l", d); ob.location = at; bpy.context.scene.collection.objects.link(ob)
    if aim: ob.rotation_euler = (V(aim) - V(at)).to_track_quat("-Z", "Y").to_euler()


def growth(seed, root, much=1., tusk=True):
    """What every place shares with the reference: thin roots that creep in from the lower corners, hoses that hang from the upper ones, a horn."""
    rng = random.Random(seed); cable = CABLE()
    for k in range(int(13 * much)):
        y = rng.uniform(-3.4, -2.0); d = y + 6; z = rng.uniform(-.34, -.10) * d; end = rng.uniform(.40, .62); pts = [(.80 * d, y, 1.7 + z)]
        for j in range(1, 9): t = j / 8; pts.append(((.78 + (end - .78) * t) * d + rng.uniform(-.02, .02) * d, y + .3 * t, 1.7 + z + (-.30 * d - z) * t ** .6 + rng.uniform(-.022, .022) * d))
        path = bend(pts, 12); n = len(path); w = rng.uniform(.008, .030) * d
        if k % 4 == 3: hose(pts, .010 * d, cable, 30)
        else: tube(path, [w * (1.1 - i / n) for i in range(n)], root, 18, .45, 9, flute=.4, twist=2, seed=seed + k)
    for k in range(int(4 * much)):
        y = rng.uniform(-3.2, -2.0); d = y + 6; a, b = rng.uniform(.46, .66), rng.uniform(.10, .30); hose([(a * d, y, 1.7 + .36 * d), (a * d + .05 * d, y, 1.7 + b * d + .03 * d), ((a + .80) / 2 * d, y, 1.7 + (b - .03) * d), (.80 * d, y, 1.7 + (b + .05) * d)], rng.uniform(.006, .013) * d, cable, 70)
    if tusk: y = -2.6; d = y + 6; horn([(.64 * d, y, 1.7 - .34 * d), (.60 * d, y, 1.7 - .20 * d), (.52 * d, y, 1.7 - .10 * d), (.46 * d, y, 1.7 - .075 * d)], .030 * d, BONE(), 30, seed=seed)


# ---------------------------------------------------------------- the nine places. The eye is at (0, -6, 1.7) and looks along y; the skull hides the middle, |x| < .26 of the distance
def progressive():
    """A long walk through the ribs of something enormous, sand, a last ember of light."""
    sand = matter("sand", (.07, .045, .03), (.20, .135, .09), .95, 1.2, .35, stretch=(1, 3, 1)); bone = BONE(); ground(sand, .28, .35, .03, -.1, 60)
    for k in range(9): y = -1.6 + k * 2.5 + k * k * .12; s = 1 + .03 * k; horn([(3.1 * s, y, -.5), (4.0 * s, y + .1, 1.4), (3.75 * s, y + .05, 3.2), (2.4 * s, y - .1, 4.6), (.7 * s, y - .2, 5.15)], .27, bone, 46, seed=k, tip=.25)
    for k in range(26): y = -2 + k * 1.02; rock((0, y, 5.35 + .01 * k), .42, bone, k, (1.1, .8, .8), .5)
    for k, (x, y) in enumerate([(1.9, -1.2), (2.3, 1.2), (1.7, 4), (4.9, -1)]): rock((x, y, -.02), .32, bone, 40 + k, (1.3, .8, .55), .6)
    horn([(2.0, 7, -.3), (2.6, 7, .8), (2.3, 7.1, 1.7)], .2, bone); lamp((0, 30, 5), (1, .33, .10), 2600, 7, (0, 0, 1)); lamp((-2.5, -2.6, 6.8), (1, .78, .58), 1350, 1.1, (3.3, 1, 1.2)); lamp((0, 3, .3), (1, .12, .04), 40, .8); growth(1, matter("root", (.022, .017, .014), (.14, .11, .085), .8, 5, 1.))


def twilight():
    """Night, standing ruins, thorns, and a sun that has gone out behind the skull."""
    stone = matter("stone", (.026, .023, .025), (.15, .132, .135), .85, 1.6, .8, grain="cracks"); thorn = matter("thorn", (.02, .016, .02), (.09, .075, .08), .7, 4, .7); ground(stone, .45, .45, .08, -.15, 50)
    def arch(x, y, w, h, t, broken=1.):
        for s in (-1, 1):
            for k in range(int(h / .55)): box((x + s * w, y, .28 + k * .55), (t * random.uniform(.9, 1.12), t * 1.1, .53), stone, .05, (0, 0, random.uniform(-.08, .08)))
        n = 13
        for k in range(n):
            a = k / (n - 1)
            if a > broken: continue
            side = 1 if a < .5 else -1; u = (a if a < .5 else 1 - a) * 2; c = V((x - side * w * .55, 0, h)); ang = u * 1.15; box((c.x + side * w * 1.55 * math.cos(ang), y, h + w * 1.55 * math.sin(ang)), (t * .95, t * 1.05, .265), stone, .05, (0, -side * ang, 0))
    random.seed(5); arch(2.95, 1.4, .95, 2.4, .5); arch(5.2, .2, 1.0, 2.7, .55, .62); arch(3.6, 6.5, 1.2, 3.6, .6); arch(7.2, 7.5, 1.3, 3.2, .6, .4); arch(1.6, 13, 1.3, 4.2, .7)
    rng = random.Random(3)
    for k in range(7): y = rng.uniform(-2.4, 1); x = .35 * (y + 6) + rng.uniform(.2, 2.5); horn([(x, y, -.2), (x + rng.uniform(-.3, .2), y, .5), (x + rng.uniform(-.7, .1), y, rng.uniform(.9, 1.6))], rng.uniform(.06, .12), thorn, seed=k)
    for k in range(14): rock((rng.uniform(1.2, 6), rng.uniform(-2, 9), .02), rng.uniform(.12, .4), stone, k, (1.3, 1, .7), .7)
    ring((0, 45, 5.3), 12.6, .10, shine("corona", (1, .16, .20), 14), major=200); ring((0, 46, 5.3), 13.0, .5, shine("corona2", (1, .05, .12), .9), major=200)
    lamp((0, 34, 9), (1, .22, .26), 5000, 9, (1, 0, 0)); lamp((-2.5, -2.6, 6.8), (.95, .88, .95), 1200, 1.1, (3.3, 1, 1.2)); lamp((0, 2, .3), (1, .05, .10), 40, .8); growth(2, matter("root", (.022, .017, .014), (.14, .11, .085), .8, 5, 1.))


def forest():
    """Old trees that no longer have leaves, roots over everything, mushrooms that still glow."""
    bark = matter("bark", (.022, .019, .013), (.15, .125, .085), .9, 2.4, 1., stretch=(1.6, 1.6, .5)); moss = matter("moss", (.018, .02, .010), (.085, .09, .045), 1, 3, .9); ground(moss, .35, .5, .09, -.12, 40)
    tree(2.95, .7, 7.5, .30, bark, 3, .02, .8); tree(4.9, -.8, 7, .46, bark, 11, -.03)
    for k, (x, y, r) in enumerate([(3.05, 2.9, .21), (4.3, 3.8, .28), (3.55, 5.2, .2), (5.9, 4.6, .36), (4.7, 7.4, .27), (3.6, 9, .24), (7.2, 7.5, .36), (5.6, 10.5, .3), (4.6, 13, .28), (6.9, 13, .34)]): tree(x, y, 9 + .3 * y, r, bark, 21 + k * 5, (k % 3 - 1) * .03, .8, depth=3, limbs=3, roots=5)
    for k in range(9): tree(1.2 + k * 1.25, 14 + (k * 7 % 5) * 1.6, 11, .34, bark, 50 + k, 0, depth=2, limbs=3, roots=0)
    tree(-1.5, 15, 11, .4, bark, 80, depth=2, roots=0)
    hat, foot = matter("hat", (.20, .035, .012), (.48, .10, .03), .4, 14, .4), matter("foot", (.1, .08, .05), (.3, .25, .17)); rng = random.Random(8)
    for k in range(64):
        c = rng.choice([(1.75, .2), (2.0, -.6), (3.3, -1.4), (2.9, .4), (2.2, 3), (4.2, 2.4), (2.5, -1.9)]); x, y = c[0] + rng.gauss(0, .22), c[1] + rng.gauss(0, .22); h = rng.uniform(.08, .27); tube(bend([(x, y, -.1), (x + .02, y, h * .5), (x + .04, y, h)], 4), [h * .09] * 9, foot, 8); r = h * rng.uniform(.28, .46)
        turned((x + .04, y, h), [(.05 * r, .75 * r), (.4 * r, .66 * r), (.8 * r, .34 * r), (r, -.05 * r), (.93 * r, -.12 * r), (.1 * r, .05 * r)], hat, 20)
        if k % 3 == 0: lamp((x + .04, y - .02, h - .25 * r), (1, .22, .06), .35, .02)
    horn([(3.35, -2.2, -.2), (3.1, -2.1, .55), (2.55, -2.0, 1.0)], .17, BONE()); lamp((-1, 20, 6), (.80, .86, .66), 4200, 6, (2, 0, 1)); lamp((-2.5, -2.6, 6.8), (1, .93, .78), 2100, 1.1, (3.3, 1, 1.2)); lamp((0, 2, .2), (1, .14, .04), 50, .8); growth(3, bark, tusk=False)


def darkpsy():
    """Underground: stone that hangs like teeth, chains, a pool that gives back what little light there is."""
    stone = matter("wet", (.018, .013, .013), (.10, .075, .07), .32, 1.5, .9, grain="cracks"); ground(stone, .3, .5, .07, -.32, 30, .55); pool = matter("pool", (.01, .002, .002), (.02, .003, .003), .04, 1, .04); box((0, 8, -.12), (30, 40, .02), pool, 0); rng = random.Random(12)
    def spike(x, y, z, h, r, down): s = -1 if down else 1; path = [V((x + .25 * r * noise.noise(V((x, i * .2, y))), y, z + s * h * i / 30)) for i in range(31)]; tube(path, [r * ((1 - i / 30) ** 1.5 * .9 + .05) * (1 + .13 * math.sin(i * 1.9)) for i in range(31)], stone, 24, .35, 1.4, flute=.22, seed=x + y)
    for k in range(70):
        y = rng.uniform(-2.2, 14); near = .25 * (y + 6); x = near + rng.random() ** .8 * (.65 * (y + 6)) if k % 5 else rng.uniform(0, near); top = 1.8 + .36 * (y + 6); spike(x, y, top, rng.uniform(.9, 3.0) * (1 if x > near else .5), rng.uniform(.14, .42), True)
    for k in range(34): y = rng.uniform(-1.8, 13); x = (.27 + rng.random() * .6) * (y + 6); spike(x, y, -.4, rng.uniform(.5, 2.1), rng.uniform(.16, .42), False)
    for x, y, h, r in ((3.9, 2.2, 7, .36), (5.6, -.2, 7, .5), (4.6, 7, 7, .6)): path = [V((x + .2 * math.sin(i * .2), y, -.5 + h * i / 40)) for i in range(41)]; tube(path, [r * (1 + 1.3 * (abs(i - 19) / 20) ** 3) for i in range(41)], stone, 30, .4, 1.3, flute=.3, seed=x)
    verts = ground(stone, .9, .45, .25, 0, 30); verts.scale = (1, 1, -1); verts.location = (0, 0, 5.6); iron = matter("iron", (.02, .012, .01), (.10, .06, .045), .5, 8, .4, .7)
    for x, y, h in ((2.0, -.9, 2.3), (2.75, .6, 3.2), (3.5, -1.6, 2.6)):
        for k in range(int(h / .15)): o = ring((x + .02 * math.sin(k * .3), y, 4.6 - k * .15), .075, .020, iron, (math.pi / 2, 0, math.pi / 2 * (k % 2)), 8, 20); o.scale = (.75, 1.25, 1)
    lamp((0, 15, 1.2), (1, .07, .03), 420, 3, (0, 0, 2)); lamp((.2, -4.4, 3.5), (1, .84, .76), 430, .8, (3.2, 1.5, 2.2)); lamp((3.6, 4.5, 3.2), (1, .84, .76), 90, .5); lamp((0, 2.5, .25), (1, .05, .02), 5, .6); growth(4, matter("root", (.022, .017, .014), (.14, .11, .085), .8, 5, 1.))


def hitech():
    """The inside of a machine: plates, pipes, vents, hundreds of small lamps."""
    steel = matter("steel", (.022, .023, .026), (.11, .115, .125), .38, 3, .25, .85); black = matter("black", (.008, .008, .009), (.03, .03, .032), .3, 4, .2, .5); red, white = shine("led", (1, .04, .03), 4), shine("ledw", (1, .75, .6), 3); cable = CABLE(); rng = random.Random(4)
    box((0, 14, -.25), (16, 44, .2), black, 0)
    for k in range(20): box((0, -4.5 + k * 1.15, -.1), (13, 1.02, .08), steel, .02)
    def wall(x, turn):
        for k in range(330):
            y = -3.4 + rng.random() ** 1.3 * 24; z = rng.uniform(-.1, 6.3); w = rng.choice([.3, .5, .8, 1.2, 1.9]); h = rng.choice([.14, .25, .4, .8]); d = rng.uniform(.05, .5); box((x + .06 * y + .3 - d / 2, y, z), (d, w, h), steel if rng.random() < .7 else black, .018)
            if rng.random() < .30:
                for j in range(rng.randint(2, 7)): box((x + .06 * y + .28 - d, y - w * .35 + j * .07, z + h * .2), (.015, .03, .018), red if rng.random() < .88 else white, 0)
    wall(3.3, 0)
    for k in range(9):
        y = -1.9 + k * 2.6; s = 2.95 + .06 * y; path = bend([(s, y, -.1), (s + .05, y, 2.6), (s - .5, y, 4.2), (s - 1.8, y, 5.1), (-.2, y, 5.3)], 8); tube(path, [.17] * len(path), steel, 4, twist=0); tube([q + V((-.1, .22, -.05)) for q in path], [.05] * len(path), black, 10); box((s - .19, y - .02, 1.5), (.012, .02, .5), red, 0)
    for k in range(13): z = .5 + .36 * k; x = 3.02 - (.0 if k < 9 else .2 * (k - 8)); hose([(x, -5, z + .1), (x - .06 + .05 * math.sin(k), -1, z - .12), (x + .2, 4, z + .06), (x + 1.1, 22, z)], rng.choice([.045, .07, .11]), cable, 70)
    for k in range(7): x = .5 + k * .36; hose([(x, -4.5, 5.0 + .05 * k), (x + .1, 1, 4.55 + .1 * k), (x, 6, 5.0), (x, 20, 5.2)], .07, cable, 60)
    for r in (1.1, 1.5, 1.95, 2.45): ring((0, 19, 2.6), r, .09, steel)
    ring((0, 19.1, 2.6), 1.72, .05, shine("core", (1, .07, .04), 22)); lamp((0, 17, 2.6), (1, .10, .07), 420, 2, (1, 0, 1)); lamp((-2.5, -2.6, 6.8), (.90, .94, 1), 1350, 1.1, (3.3, 1, 1.2)); lamp((0, 2, .3), (1, .08, .05), 40, .8); lamp((1, 8, 4.8), (.75, .86, 1), 150, 1); growth(5, matter("root", (.016, .015, .015), (.10, .09, .085), .5, 5, 1.), 1.3)


def psycore():
    """Broken ground, blades of rock thrown up by the heat, fire under the crust."""
    crust = matter("crust", (.012, .008, .007), (.075, .045, .036), .8, 1.3, 1., grain="cracks", glow=((1, .13, .015), 9, .022)); ground(crust, .55, .6, .12, -.2, 40, .25, True); blade = matter("blade", (.018, .011, .010), (.11, .07, .058), .55, 1.7, .9, grain="cracks", glow=((1, .10, .012), 5, .012)); rng = random.Random(9)
    for k in range(75):
        y = rng.uniform(-2.4, 16); d = y + 6; x = (.27 + rng.random() ** 1.2 * .65) * d; h = rng.uniform(.9, 3.6) * (1 + .03 * d); tilt = rng.uniform(.0, .75); o = rock((x, y, h * .25), 1, blade, k, (rng.uniform(.14, .34), rng.uniform(.14, .4), h), .75, .8, 4, False); o.rotation_euler = (rng.uniform(-.2, .2), tilt * (1 if k % 4 else -.5), rng.uniform(0, 3))
    for k in range(10): x = 1 + k * 1.9; rock((x * 1.5, 26 + k % 3, 1), 1, blade, 200 + k, (1.6, 1, rng.uniform(4, 8.5)), .8, .8, 4, False)
    bone = BONE()
    for x, y, s in ((2.55, -1.6, 1), (4.4, -2.2, 1.25), (3.3, 2.6, 1.5)): horn([(x + .8 * s, y, -.3), (x + .75 * s, y, .8 * s), (x + .1, y - .1, 1.7 * s), (x - .35 * s, y - .1, 1.95 * s)], .17 * s, bone, seed=x)
    lamp((0, 20, 1.5), (1, .16, .02), 2600, 6, (1, 0, 1.5)); lamp((-2.5, -2.6, 6.8), (1, .76, .62), 1200, 1.1, (3.3, 1, 1.2)); lamp((0, 2, .1), (1, .13, .02), 90, 1); lamp((4.5, 2, .2), (1, .12, .02), 40, .6); growth(6, matter("root", (.022, .017, .014), (.14, .11, .085), .8, 5, 1.), .7, False)


def hypnotic():
    """Almost nothing: tall black stones with one circle each, still water, a ring that never closes."""
    slab = matter("slab", (.026, .029, .034), (.115, .125, .14), .6, 1.1, .45, stretch=(1, 1, .6)); bright = matter("edge", (.10, .11, .12), (.30, .31, .32), .5, 3, .3); water = matter("water", (.004, .005, .006), (.008, .009, .011), .035, .7, .05); box((0, 30, -.05), (120, 90, .05), water, 0); rng = random.Random(2)
    for k, (x, y, w, h) in enumerate([(2.35, .4, .62, 4.1), (4.05, -.5, .8, 3.0), (3.55, 3.6, .9, 6.2), (5.9, 2.6, 1.1, 5.0), (3.3, 9.5, 1.2, 8.2), (6.8, 9, 1.4, 7), (1.9, 16, 1.2, 9), (9.5, 15, 1.8, 11), (5.4, 20, 1.6, 12), (2.6, 27, 1.6, 13)]):
        box((x, y, h / 2 - .2), (w, w * .55, h), slab, .025, (rng.uniform(-.015, .015), rng.uniform(-.035, .035), rng.uniform(-.1, .1)))
        for j in range(4): ring((x, y - w * .30, h * .66), w * (.36 - .085 * j), .012 * (1 + .3 * w), bright, minor=8, major=90)
    for k in range(6): ring((0, 38, 4.6), 11.2 + k * 1.45, .10 if k else .2, shine(f"halo{k}", (.9, .22, .25) if k == 0 else (.42, .52, .62), (3.5, .5, .35, .25, .18, .12)[k]), major=220)
    for k in range(9): ring((2.35, .4, -.02), .7 + k * .42, .006, bright, (0, 0, 0), 6, 120)
    lamp((-2, 30, 10), (.62, .76, 1), 3200, 8, (2, 0, 1)); lamp((-2.5, -2.6, 6.8), (.88, .94, 1), 930, 1.1, (3.3, 1, 1.2)); lamp((0, 3, .3), (1, .10, .10), 45, .8)


def classic():
    """A temple cut in the rock: turned columns, a great wheel, small oil lamps."""
    stone = matter("temple", (.05, .034, .022), (.25, .175, .115), .85, 1.9, .7, grain="cracks"); fire = shine("fire", (1, .42, .10), 30); gold = matter("gold", (.10, .05, .015), (.38, .21, .07), .42, 4, .4, .8); rng = random.Random(6)
    for k in range(17): box((0, -4.6 + k * 1.55, -.12), (14, 1.5, .2), stone, .03)
    def column(x, y, r, h):
        p = [(1.55, 0), (1.55, .16), (1.35, .2), (1.35, .34), (1.5, .4), (1.5, .5), (1.12, .58), (1.0, .7)]; z = .7
        for b in range(4):
            s = (h - 2.0) / 4; p += [(1.0, z + s * .1), (1.0, z + s * .62), (1.16, z + s * .68), (1.22, z + s * .76), (1.16, z + s * .84), (1.0, z + s * .9)]; z += s
        p += [(1.05, h - 1.2), (1.5, h - .95), (1.62, h - .8), (1.2, h - .68), (1.75, h - .4), (1.9, h - .3), (1.9, h)]; turned((x, y, 0), [(a * r, b) for a, b in p], stone, 64, 16, .10); box((x, y, .0), (r * 3.5, r * 3.5, .2), stone, .03)
    for k in range(6):
        y = -.6 + k * 3.2; s = 2.75 + .22 * k; column(s, y, .30, 4.3); column(s + 2.2, y - .6, .34, 4.3); box((s + 1, y, 4.55), (4.4, .9, .5), stone, .05)
        for j in range(3): box((s - .55 - .42 * j, y, 4.45 + .24 * j), (.5, .8, .22), stone, .04)
        box((0, y, 5.25), (7, .9, .3), stone, .05)
        for j in range(5): o = rock((s - .28 + .02 * j, y - .42, .25 + 0 * j), .05, fire, j, (1, 1, 1.7), .1, cuts=2) if j == 0 else None
        turned((s - .28, y - .42, .1), [(.03, 0), (.10, .03), (.13, .1), (.02, .1)], gold, 24); lamp((s - .30, y - .48, .42), (1, .45, .14), 16, .05)
    c = V((0, 20, 3.1))
    for r, t in ((3.3, .16), (2.95, .05), (2.35, .10), (1.6, .06)): ring(c, r, t, gold)
    for k in range(24): a = 2 * math.pi * k / 24; box(c + V((math.cos(a), 0, math.sin(a))) * 2.45, (1.6, .10, .09), gold, .02, (0, -a, 0)); rock(c + V((math.cos(a), 0, math.sin(a))) * 3.65, .2, gold, k, (1, .5, 1), .1, cuts=3)
    box((0, 23, 3), (30, .5, 14), stone, 0); lamp((0, 21.5, 3.1), (1, .40, .12), 700, 2, (0, 0, 2)); lamp((-2.5, -2.6, 6.8), (1, .88, .72), 1275, 1.1, (3.3, 1, 1.2)); lamp((0, 2, .3), (1, .16, .05), 40, .8); growth(8, matter("root", (.022, .017, .014), (.14, .11, .085), .8, 5, 1.), .8, False)


def experimental():
    """A place that follows a formula and not a builder: one skin folded without end, cut by spheres."""
    flesh = matter("fold", (.04, .026, .034), (.24, .19, .175), .5, 2.3, .5); bone = BONE(); hot = shine("hot", (1, .06, .12), 1.2)
    def skin(x, y, z):
        s = 4.0 + .8 * np.sin(x * .33 + 1) ; g = np.sin(x * s) * np.cos(y * s) + np.sin(y * s) * np.cos(z * s + .6 * np.sin(x * .7)) + np.sin(z * s) * np.cos(x * s); way = np.sqrt((x / (.285 * (y + 6.4))) ** 2 + ((z - 1.9) / (.25 * (y + 7.5))) ** 2); return np.maximum(np.abs(g) - .36, 1.05 - way)
    field(skin, (-.6, -3.0, -1.3), (9.5, 10, 6.8), .034, flesh); rng = random.Random(3)
    for k in range(46):
        y = rng.uniform(-1.5, 11); a = rng.uniform(-1.3, 1.3); d = y + 6.4; r = rng.uniform(.06, .26); rock((.33 * d * math.cos(a), y, 1.9 + .30 * d * math.sin(a)), r, hot if k % 6 == 0 else bone, k, jag=.04, cuts=4)
    for k in range(7): o = ring((0, 13 + k * 1.1, 2.2), 2.1 + .55 * k, .07, bone); o.rotation_euler = (math.pi / 2 + .28 * k, .33 * k, 0)
    lamp((0, 16, 2), (1, .07, .10), 120, 3, (0, 0, 2)); lamp((.4, -4.6, 3.3), (1, .9, .97), 120, .8, (3.2, 1, 1.4)); lamp((0, 2, 1), (1, .05, .16), 30, .8); lamp((6, 5, 2), (1, .06, .1), 30, .6); growth(9, matter("root", (.022, .017, .014), (.14, .11, .085), .8, 5, 1.), .8)


# ---------------------------------------------------------------- the picture
def shoot(name, build):
    bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True; next(x for x in w.node_tree.nodes if x.type == "BACKGROUND").inputs[0].default_value = (.0022, .002, .0024, 1); build()
    cam = bpy.data.cameras.new("c"); cam.lens = 24; cam.sensor_width = 36; cam.clip_end = 300; eye = bpy.data.objects.new("c", cam); eye.location = (0, -6, 1.7); eye.rotation_euler = (math.radians(92.5), 0, 0); s.collection.objects.link(eye); s.camera = eye
    r = s.render; r.engine = "CYCLES"; r.resolution_x, r.resolution_y, r.resolution_percentage = 1344, 556, size; r.use_border = r.use_crop_to_border = True; r.border_min_x, r.border_max_x, r.border_min_y, r.border_max_y = .5, 1, 0, 1
    c = s.cycles; c.samples = samples; c.use_adaptive_sampling = True; c.adaptive_threshold = .03; c.use_denoising = True; c.max_bounces = 4; c.diffuse_bounces = 2; c.sample_clamp_indirect = 4; s.view_layers[0].use_pass_mist = True; w.mist_settings.start = 0; w.mist_settings.depth = 60; w.mist_settings.falloff = "LINEAR"
    i = r.image_settings
    if hasattr(i, "media_type"): i.media_type = "MULTI_LAYER_IMAGE"
    i.file_format = "OPEN_EXR_MULTILAYER"; i.color_depth = "16"; r.filepath = str(out / f"{name}.exr"); bpy.ops.render.render(write_still=True)
    import OpenEXR
    got = {k: v.pixels for part in OpenEXR.File(r.filepath).parts for k, v in part.channels.items()}; np.savez_compressed(out / f"{name}.npz", rgb=got["ViewLayer.Combined"][..., :3].astype("f4"), z=60 * next(v for k, v in got.items() if "Mist" in k).astype("f4")); pathlib.Path(r.filepath).unlink()


if __name__ == "__main__":
    out.mkdir(exist_ok=True); all_ = {f.__name__: f for f in (progressive, twilight, forest, darkpsy, hitech, psycore, hypnotic, classic, experimental)}
    for name in sys.argv[4:] or all_: shoot(name, all_[name]); print("done", name, flush=True)
