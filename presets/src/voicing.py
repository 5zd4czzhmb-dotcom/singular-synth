"""Gives every factory sound a tempo, starting positions for the macros and working mixes for the insert effects.

The macro positions do not change the sound: whatever a macro adds at its starting position is taken off the parameters it drives,
so the knob can be turned both ways from there. Where a parameter has no room for that, the macro starts lower."""
import math

DARK, ORGANIC, MOVE, ACID, AGGR, PSY, SPACE, CHAOS = NAMES = ("darkness", "organic", "movement", "acid", "aggression", "psychedelic", "space", "chaos")
BY_CATEGORY = {
    "Forest Bass": {DARK: .25, ORGANIC: .2, ACID: .15, AGGR: .15}, "Darkpsy Bass": {DARK: .3, AGGR: .4, ACID: .15}, "Acid Sounds": {ACID: .6, PSY: .25, AGGR: .2, SPACE: .15},
    "Psychedelic Leads": {PSY: .5, MOVE: .35, SPACE: .35, ACID: .2}, "Organic Leads": {ORGANIC: .5, MOVE: .3, SPACE: .4}, "FM Leads": {PSY: .35, AGGR: .25, SPACE: .3}, "Plucks": {SPACE: .4, ORGANIC: .2, ACID: .25},
    "Atmospheres": {SPACE: .65, MOVE: .4, DARK: .35, ORGANIC: .3}, "Drones": {DARK: .5, MOVE: .35, SPACE: .5}, "Organic Textures": {ORGANIC: .6, MOVE: .3, SPACE: .4}, "Insects": {ORGANIC: .5, MOVE: .3, CHAOS: .25, SPACE: .25},
    "Alien Sounds": {PSY: .5, CHAOS: .4, MOVE: .3, SPACE: .3}, "Dark FX": {DARK: .5, SPACE: .55, CHAOS: .25, MOVE: .3}, "Risers": {MOVE: .5, SPACE: .45, PSY: .3}, "Impacts": {AGGR: .45, DARK: .4, SPACE: .4},
    "Experimental Sounds": {CHAOS: .5, PSY: .45, MOVE: .35, SPACE: .3}, "Sequences": {ACID: .35, PSY: .3, MOVE: .25, SPACE: .3}, "Percussive Synths": {AGGR: .3, ORGANIC: .25, SPACE: .25}}
BY_TAG = {"dark": DARK, "deep": DARK, "organic": ORGANIC, "natural": ORGANIC, "evolving": MOVE, "moving": MOVE, "acid": ACID, "squelch": ACID, "resonant": ACID, "aggressive": AGGR, "driven": AGGR, "distorted": AGGR,
          "hypnotic": PSY, "wide": SPACE, "random": CHAOS, "glitch": CHAOS, "unstable": CHAOS}
TEMPI = {"Forest Bass": (148, 146, 147, 150, 145, 149), "Darkpsy Bass": (156, 160, 166, 152, 158, 170, 154, 150), "Acid Sounds": (148, 146, 158, 142, 150, 155), "Psychedelic Leads": (148, 150, 145, 152, 149),
         "Organic Leads": (146, 148, 144, 150), "FM Leads": (152, 158, 148, 164, 146), "Plucks": (148, 150, 146, 152), "Atmospheres": (145, 142, 140, 148), "Drones": (150, 140, 144, 160, 142), "Organic Textures": (146, 144, 148, 150),
         "Insects": (148, 150, 152, 156), "Alien Sounds": (155, 160, 150, 168), "Dark FX": (150, 148, 160, 166), "Risers": (148, 150, 166, 152), "Impacts": (150, 158, 142, 160), "Experimental Sounds": (160, 154, 168, 145),
         "Sequences": (148, 152, 156, 145, 170), "Percussive Synths": (148, 150, 154, 158)}
INSERT_ON, INSERT_OFF = {"sat": .9, "dist": .85, "crush": .85}, {"sat": .75, "dist": .5, "crush": .4}


def norm(info, v):
    lo, hi = info["min"], info["max"]
    if info["curve"] == 1:
        return math.log(v / lo) / math.log(hi / lo)
    return ((v - lo) / (hi - lo)) ** (1 / info["power"] if info["curve"] == 2 else 1)


def real(info, n):
    lo, hi = info["min"], info["max"]
    if info["curve"] == 1:
        return lo * math.exp(n * math.log(hi / lo))
    return lo + (hi - lo) * n ** (info["power"] if info["curve"] == 2 else 1)


def apply(presets, table):
    info, links, sources, count = {p["id"]: p for p in table["params"]}, table["macroLinks"], table["sourceIds"], {}
    ids = [p["id"] for p in table["params"]]
    for p in presets:
        par, cat = p["params"], p["category"]
        k = count[cat] = count.get(cat, -1) + 1
        p["bpm"] = TEMPI[cat][k % len(TEMPI[cat])]
        for f in INSERT_ON:
            par.setdefault(f"fx.{f}.mix", (INSERT_ON if par.get(f"fx.{f}.on") else INSERT_OFF)[f])
        get = lambda pid: par.get(pid, info[pid]["def"])

        def audible(pid):
            block = pid.rsplit(".", 1)[0]
            return not (block + ".on") in info or get(block + ".on") > .5

        want = dict(BY_CATEGORY[cat])
        for t in p["tags"]:
            if t in BY_TAG:
                want[BY_TAG[t]] = min(.7, want.get(BY_TAG[t], .1) + .1)
        m = [want.get(n, 0) for n in NAMES]
        mods = {(sources.index(x["src"]), x["dst"]): x for x in p["mods"]}
        kind = lambda f: get(f + ".type") if isinstance(get(f + ".type"), str) else info[f + ".type"]["choices"][int(get(f + ".type"))]
        delicate = {f + ".cutoff" for f in ("filter1", "filter2") if kind(f).startswith("Comb") or get(f + ".resonance") > .68}   # pitched resonances: a small shift is heard as another note
        bass = cat in ("Forest Bass", "Darkpsy Bass", "Acid Sounds")

        def problems():
            """(macro, by how much it is too high) for every parameter without the room to compensate"""
            still, out = {}, []
            for a, src, d, amt in links:
                pid = ids[d]
                if not m[a] or not audible(pid):
                    continue
                if src == 0:
                    still.setdefault(pid, []).append((a, amt * m[a]))
                else:
                    have = mods.get((src, pid))
                    room = max(0, have["amt"] / amt) * abs(amt) if have else 0
                    if abs(amt * m[a]) > room + (.004 if pid in delicate else .02 if bass else .05):
                        out.append(a)
            for pid, l in still.items():
                n = norm(info[pid], get(pid)) - sum(x for _, x in l)
                if n < -.03:
                    out += [a for a, x in l if x > 0]
                elif n > 1.03:
                    out += [a for a, x in l if x < 0]
            return set(out)

        while bad := problems():
            for a in bad:
                m[a] = round(m[a] - .01, 2) if m[a] > .01 else 0
        m = [math.floor(x * 20 + 1e-6) / 20 for x in m]
        total = {}
        for a, src, d, amt in links:
            pid = ids[d]
            if not m[a] or not audible(pid):
                continue
            if src == 0:
                total[pid] = total.get(pid, 0) + amt * m[a]
            elif (src, pid) in mods:
                x = mods[(src, pid)]
                left = x["amt"] - amt * m[a]
                x["amt"] = round(left, 4) if left * x["amt"] > 0 else 0
        for pid, x in total.items():
            par[pid] = float(f"{real(info[pid], min(1, max(0, norm(info[pid], get(pid)) - x))):.5g}")
        p["mods"] = [x for x in p["mods"] if x["amt"]]
        for n, x in zip(NAMES, m):
            if x:
                par["macro." + n] = x
