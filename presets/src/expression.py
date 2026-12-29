"""Version 3.2: the mod wheel opens every sound, and playing harder changes the timbre, not only the level.
Both are ordinary lines of the matrix, so they can be seen and changed. At the wheel's rest position, and at an ordinary velocity, a sound is what it was."""
import json, os

USUAL = .82                                                                   # velocity at which nothing changes


def spots(par, info, kind):
    """places where a movement is heard, best first: (parameter, direction, room left in parts of its range)"""
    from voicing import norm
    get = lambda k: par.get(k, info[k]["def"])
    n = lambda k: norm(info[k], get(k))
    out = []
    for f in ("filter1", "filter2"):
        t = kind(f)
        if get(f + ".on") <= .5 or get(f + ".mix") < .3 or t.startswith("Comb") or t == "Notch":
            continue
        k = f + ".cutoff"
        if t == "Formant":
            out.append((f + ".morph", 1 if n(f + ".morph") < .5 else -1, .5))
        elif t.startswith("HP"):
            out.append((k, -1, n(k)))
        elif get(k) < 7000:
            out.append((k, 1, 1 - n(k)))
    for o in ("osc1", "osc2", "osc3"):
        if get(o + ".on") <= .5 or get(o + ".level") < .15:
            continue
        w = get(o + ".wave")
        if w == "Wavetable" or w == 6:
            out.append((o + ".position", 1 if n(o + ".position") < .5 else -1, .6))
        if get(o + ".pm") > .01 or get(o + ".fm") > .01:
            k = o + (".pm" if get(o + ".pm") >= get(o + ".fm") else ".fm")
            out.append((k, 1, 1 - n(k)))
        elif w in ("Sine", 0, "Triangle", 3):
            out.append((o + ".fold", 1, 1 - n(o + ".fold")))
        elif w in ("Pulse", 4, "Square", 2):
            out.append((o + ".pw", -1, n(o + ".pw")))
        else:
            out.append((o + ".fold", 1, 1 - n(o + ".fold")))
    return out


STEP = {"cutoff": (.2, .1), "morph": (.45, .15), "position": (.5, .15), "pm": (.28, .12), "fm": (.25, .1), "fold": (.35, .1), "pw": (.38, .12)}    # at full wheel, at full velocity


def apply(p, info, group, tune):
    par, mods = p["params"], p["mods"]
    get = lambda k: par.get(k, info[k]["def"])
    kind = lambda f: get(f + ".type") if isinstance(get(f + ".type"), str) else info[f + ".type"]["choices"][int(get(f + ".type"))]
    from voicing import norm, real
    have, places = {m["src"] for m in mods}, spots(par, info, kind)
    if "wheel" not in have and len(mods) < 22:
        if p["name"] in tune:
            mods += [{"src": "wheel", "dst": k, "amt": a} for k, a in tune[p["name"]]]
        elif group == "Kicks":
            mods += [{"src": "wheel", "dst": "filter1.drive", "amt": .6}, {"src": "wheel", "dst": "osc1.fold", "amt": .2}]
        else:
            for k, way, room in places[:1]:
                mods.append({"src": "wheel", "dst": k, "amt": round(way * min(room, STEP[k.split(".")[1]][0]), 3)})
            if not places:
                mods.append({"src": "wheel", "dst": "osc1.fold", "amt": .4})
    if "velocity" not in have and len(mods) < 24 and places and group != "Kicks":
        k, way, room = places[0]
        a = round(way * STEP[k.split(".")[1]][1], 3)
        rest = norm(info[k], get(k)) - a * USUAL                               # what the usual velocity adds is taken off the knob
        if 0 <= rest <= 1:
            mods.append({"src": "velocity", "dst": k, "amt": a})
            par[k] = float(f"{real(info[k], rest):.5g}")


FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wheel.json")
TUNE = json.load(open(FILE)) if os.path.exists(FILE) else {}                  # sounds where the rule was measured to do too little or too much: {name: [[parameter, amount]]}
