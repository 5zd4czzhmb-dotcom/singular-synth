"""Tiny authoring language for the factory library. Values are real units; choices are written by name."""
PRESETS = []
ALIAS = {"o1": "osc1", "o2": "osc2", "o3": "osc3", "f1": "filter1", "f2": "filter2", "sub": "sub", "noise": "noise",
         "l1": "lfo1", "l2": "lfo2", "l3": "lfo3", "l4": "lfo4", "v": "voice", "g": "gen", "m": "master"}
SHORT = {"oct": "octave", "semi": "coarse", "uni": "unison", "det": "detune", "pos": "position", "mix2": "tablemix", "A": "tableA", "B": "tableB", "src": "source",
         "shape2": "shapeamt", "cut": "cutoff", "res": "resonance", "sat": "saturation", "key": "keytrack", "div": "division", "amt": "amount", "prand": "phaserand"}
NOTES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def seq(pattern, vel=None, gate=.55, accent="", slide="", time=None, div="1/16", **kw):
    """pattern: 16 tokens, '.' = rest, number = semitones from the root; accent / slide: 16-char masks with 'x'."""
    out, tokens = {"seq.division": div}, pattern.split()
    out["seq.length"] = len(tokens)
    for i in range(16):
        t = tokens[i % len(tokens)]
        out[f"seq{i+1}.on"] = 0 if t == "." else 1
        out[f"seq{i+1}.pitch"] = 0 if t == "." else int(t)
        out[f"seq{i+1}.vel"] = (vel[i % len(vel)] if vel else .8)
        out[f"seq{i+1}.gate"] = gate[i % len(gate)] if isinstance(gate, (list, tuple)) else gate
        out[f"seq{i+1}.accent"] = 1 if accent and accent[i % len(accent)] == "x" else 0
        out[f"seq{i+1}.slide"] = 1 if slide and slide[i % len(slide)] == "x" else 0
        out[f"seq{i+1}.time"] = time[i % len(time)] if time else 0
    for k, v in kw.items():
        out["seq." + k] = v
    return out


def P(name, category, tags, about, mods=(), e1=None, e2=None, e3=None, e4=None, fx=None, order=None, seq=None, steps=None, shape=None, route=None, note=None, length=None, macros=None, **blocks):
    p = {}
    for block, values in blocks.items():
        for k, v in values.items():
            p[ALIAS[block] + "." + SHORT.get(k, k)] = v
    for b in ("o2", "o3"):
        if b in blocks:
            p.setdefault(ALIAS[b] + ".on", 1)
    if "f2" in blocks:
        p.setdefault("filter2.on", 1)
    for i, e in enumerate((e1, e2, e3, e4), 1):
        if e:
            for k, v in zip(("attack", "decay", "sustain", "release", "curve"), e):
                p[f"env{i}.{k}"] = v
    for name_, values in (fx or {}).items():
        p[f"fx.{name_}.on"] = 1
        for k, v in values.items():
            p[f"fx.{name_}.{SHORT.get(k, k) if k != 'mix' else 'mix'}"] = v
    if seq:
        p.update(seq)
    if steps:
        for i in range(16):
            p[f"step.{i+1}"] = steps[i % len(steps)]
    if shape:                                   # {lfo number: points}
        for l, pts in shape.items():
            for i in range(16):
                p[f"lfo{l}.p{i+1}"] = pts[i * len(pts) // 16]
    if route:
        p["filter.routing"] = route
    PRESETS.append({"name": name, "category": category, "tags": tags.split(), "description": about, "params": p,
                    "mods": [{"src": s, "dst": d, "amt": a} for s, d, a in mods], "order": order, "note": note, "length": length})
