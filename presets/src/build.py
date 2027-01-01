#!/usr/bin/env python3
"""Builds presets/factory.json from the preset sources and checks every sound on the real engine.

  python3 build.py <path to singular_render> [--wav DIR]

Each preset is rendered, level-matched (voice.level / master.volume) and compared with all the others."""
import json, math, os, subprocess, sys
import concurrent.futures as cf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
RENDER = sys.argv[1]
WAV = sys.argv[sys.argv.index("--wav") + 1] if "--wav" in sys.argv else None
TABLE = json.loads(subprocess.run([RENDER, "table"], capture_output=True, text=True, check=True).stdout)
INDEX = {p["id"]: i for i, p in enumerate(TABLE["params"])}
FX = TABLE["fxIds"]
import dsl, basses, leads, spaces, strange, mutants  # noqa: E402,F401  (register the presets)
VERSION2 = len(dsl.PRESETS)
import kick3, bass3, lead3, texture3, synth3, fx3, atmos3  # noqa: E402,F401
VERSION3 = len(dsl.PRESETS)
import rework, bass4, kick4, lead4, seq4, synth4, perc4, fx4  # noqa: E402,F401
import catalog  # noqa: E402
import voicing  # noqa: E402

# loudness of the loudest 400 ms, K-weighted. Basses count half by weighted loudness, half by level: their sub hardly shows on the first scale.
TARGET = {"Kicks": -6, "Bass": -15.2, "Leads": -14.5, "Sequences": -15, "Synths": -14.5, "Percussion": -18, "Textures": -19, "FX": -15, "Atmospheres": -19}
BY_CATEGORY = {"Insect Textures": -20, "Risers": -14.5, "Reverse FX": -16, "Percussive Synths": -15.5, "Glitches": -15, "Impacts": -14, "Short Impacts": -15.5, "Clicks & Ticks": -21, "Rhythmic Fillers": -19, "Pulsations": -16.5, "Machine Sounds": -17, "Creature Sounds": -16}
PEAK = .84


def loudness(p, s):
    return (s[1] + s[LUFS]) / 2 if catalog.GROUP[p["home"]] == "Bass" else s[LUFS]


def error_db(p, s):
    """How far a sound is from its target level; short hits are bounded by their peak instead of their average."""
    return min(BY_CATEGORY.get(p["home"], TARGET[catalog.GROUP[p["home"]]]) - loudness(p, s), 20 * math.log10(PEAK / max(s[0], 1e-6)))


LUFS, MONO, SIDELOW, DC, TAIL, HIGH, STEP, LOAD = range(36, 44)            # places in a statistics line, see render_tool.cpp


def value(pid, v):
    if pid not in INDEX:
        raise SystemExit(f"unknown parameter {pid}")
    info = TABLE["params"][INDEX[pid]]
    if isinstance(v, str):
        if v not in info["choices"]:
            raise SystemExit(f"{pid}: unknown choice {v!r} (one of {info['choices']})")
        return info["choices"].index(v)
    if not info["min"] - 1e-6 <= v <= info["max"] + 1e-6:
        raise SystemExit(f"{pid}={v} outside {info['min']}..{info['max']}")
    return v


def job(p, wav="-"):
    vals = {INDEX[k]: value(k, v) for k, v in p["params"].items()}
    for n, m in enumerate(p["mods"], 1):
        info = TABLE["params"][INDEX[m["dst"]]]
        if not info["mod"]:
            raise SystemExit(f"{p['name']}: {m['dst']} cannot be modulated")
        vals[INDEX[f"mod{n}.src"]] = TABLE["sourceIds"].index(m["src"])
        vals[INDEX[f"mod{n}.dst"]] = INDEX[m["dst"]]
        vals[INDEX[f"mod{n}.amt"]] = m["amt"]
    pv = p["preview"]
    secs = pv["seconds"] + (1.5 if pv["seconds"] > 1.5 else 1.0)
    return f"{wav} {secs} {pv['seconds']} {p.get('bpm', 148)} {pv['note']} {int(pv['sequence'])} " + " ".join(f"{k}={v}" for k, v in vals.items())


def render(ps, wav=False):
    def one(chunk):
        lines = "\n".join(job(p, os.path.join(WAV, f"{p['home']}-{p['name']}.wav".replace(" ", "_")) if wav else "-") for p in chunk) + "\n"
        out = subprocess.run([RENDER, "render"], input=lines, capture_output=True, text=True, check=True).stdout.splitlines()
        return [[float(x) for x in l.split()] for l in out]
    n = os.cpu_count() or 2
    parts = [ps[i::n] for i in range(n) if ps[i::n]]
    res = {}
    with cf.ThreadPoolExecutor(n) as ex:
        for part, stats in zip(parts, ex.map(one, parts)):
            for p, s in zip(part, stats):
                res[p["name"]] = s
    return res


for i, p in enumerate(dsl.PRESETS):
    p["home0"] = catalog.MOVED[p["name"]] if i < VERSION2 else p["category"]
    p["new"] = i >= VERSION3
presets = rework.apply(dsl.PRESETS, VERSION3)
names = [p["name"] for p in presets]
assert len(set(names)) == len(names), "duplicate names"
for p in presets:
    bass = p["category"] in ("Forest Bass", "Darkpsy Bass", "Acid Sounds") or catalog.GROUP[p["home"]] in ("Bass", "Kicks") or (p["home0"] == "Acid Leads" and p["note"] is None)
    p["preview"] = {"note": p.pop("note") or (29 if bass else 57), "seconds": p.pop("length") or (3.25 if bass else 1.6), "sequence": bass}
    order = p.pop("order")
    if order:
        p["fxOrder"] = order + [f for f in FX if f not in order]
    if len(p["mods"]) > 24:
        raise SystemExit(p["name"] + ": too many modulations")

import presence, expression, trims  # noqa: E402
INFO = {p["id"]: p for p in TABLE["params"]}
for p in presets:
    if "--plain" not in sys.argv and p["name"] in presence.NEED:
        presence.apply(p["name"], p["params"], *presence.NEED[p["name"]])
voicing.apply(presets, TABLE)
for p in presets:
    expression.apply(p, INFO, catalog.GROUP[p["home"]], expression.TUNE)
    p["params"]["macro.steady"] = 1
    if len(p["mods"]) > 24:
        raise SystemExit(p["name"] + ": too many modulations")
    trims.apply(p)

wrong = []
for p in presets:                                                             # stops at a wrong name or value before the long part
    try:
        job(p)
    except (SystemExit, KeyError) as e:
        wrong.append(f"{p['name']}: {e}")
if wrong:
    raise SystemExit("\n".join(wrong))

# loudness matching: iterate because drive stages react to level. Results are cached per engine build and preset.
import hashlib, tempfile  # noqa: E402
CACHE = os.path.join(tempfile.gettempdir(), "singular-preset-levels-4.json")
engine = hashlib.sha1(open(RENDER, "rb").read()).hexdigest()
cache = json.load(open(CACHE)) if os.path.exists(CACHE) else {}
key = {p["name"]: hashlib.sha1((engine + json.dumps({k: v for k, v in p.items() if k != "new"}, sort_keys=True)).encode()).hexdigest() for p in presets}
stats, todo = {}, []
for p in presets:
    hit = cache.get(key[p["name"]])
    if hit:
        p["params"]["master.volume"], stats[p["name"]] = hit[:2]
        p["params"].update(hit[2])
    else:
        p["params"]["master.volume"] = cache.get(p["name"], -6)
        todo.append(p)
if todo or WAV:
    print(f"rendering {len(todo)} presets")
for step in range(8):
    stats.update(render(todo))
    todo = [p for p in todo if abs(error_db(p, stats[p["name"]])) > .6 and step < 7]
    for p in todo:
        delta = error_db(p, stats[p["name"]])
        if stats[p["name"]][0] > .93:                                          # held by the limiter: the real peak is higher
            delta -= 2
        want = p["params"]["master.volume"] + delta
        if want > 12:                                                          # narrow bands of noise and tiny clicks: the rest comes from the makeup gain of the compressor
            c = p["params"]
            if not c.get("fx.comp.on"):
                c.update({"fx.comp.on": 1, "fx.comp.threshold": 0, "fx.comp.ratio": 1, "fx.comp.makeup": 0})
            c["fx.comp.makeup"] = round(min(24, c["fx.comp.makeup"] + want - 12), 1)
        p["params"]["master.volume"] = round(max(-30, min(12, want)), 1)
for p in presets:
    cache[key[p["name"]]] = [p["params"]["master.volume"], stats[p["name"]], {k: v for k, v in p["params"].items() if k.startswith("fx.comp.")}]
    cache[p["name"]] = p["params"]["master.volume"]
json.dump(cache, open(CACHE, "w"))
if WAV:
    render(presets, True)
# quality control: every sound is measured; what stands out is printed and has to be looked at
QUIET_END = ("Atmospheres", "Textures")
bad = 0
for p in presets:
    s, home, wrong = stats[p["name"]], p["home"], []
    group = catalog.GROUP[home]
    e = error_db(p, s)
    if not all(map(math.isfinite, s)):
        wrong.append("not a number")
    if abs(e) > 1:
        wrong.append(f"level {-e:+.1f} dB, volume {p['params']['master.volume']}")
    if s[0] > .9:
        wrong.append(f"peak {s[0]:.2f}")
    if s[MONO] < (-1 if group in ("Bass", "Kicks") else -4.5):
        wrong.append(f"loses {-s[MONO]:.1f} dB in mono")
    if s[SIDELOW] > (-12 if group in ("Bass", "Kicks") else -2.5) and max(s[4:8]) > -20:
        wrong.append(f"lows in stereo {s[SIDELOW]:.1f} dB")
    if s[DC] > .004:
        wrong.append(f"offset {s[DC]:.4f}")
    if s[HIGH] > -5 and home not in ("Insect Textures", "Insect Leads") and group != "Percussion" and "bright" not in p["tags"]:
        wrong.append(f"bright {s[HIGH]:.1f} dB")
    if s[TAIL] > -18 and group not in QUIET_END:
        wrong.append(f"still {s[TAIL]:.0f} dB at the end")
    if s[LOAD] > 30:
        wrong.append(f"load {s[LOAD]:.0f} %")
    if wrong:
        print(f"CHECK  {home:22s} {p['name']:24s} " + "; ".join(wrong))
        bad += 1


def feature(s):
    env = s[20:36]
    top = max(env) or 1
    return [max(b, -50) / 9 for b in s[4:20]] + [4 * e / top for e in env] + [6 * min(s[2], 1), s[3] / 3]


feats = {n: feature(stats[n]) for n in names}
pairs = sorted((math.dist(feats[a], feats[b]), a, b) for i, a in enumerate(names) for b in names[i + 1:])
print("closest pairs:", *(f"\n  {d:.2f}  {a} / {b}" for d, a, b in pairs[:6]))
cats = {}
for p in presets:
    cats.setdefault(p["home"], []).append(p["name"])
print(f"{len(presets)} presets, {len(cats)} categories:", {k: len(v) for k, v in cats.items()})
presets.sort(key=lambda p: (catalog.ORDER.index(p["home"]), not p["new"]))             # the newest sounds of a drawer come first
DEFAULT = {q["id"]: q["choices"][int(q["def"])] if q.get("choices") else q["def"] for q in TABLE["params"]}
for p in presets:                                                            # what a new patch already has is not written
    p["params"] = {k: v for k, v in p["params"].items() if v != DEFAULT[k]}
    assert all(k in DEFAULT for k in p["params"])
out = [{"format": "singular-preset", "version": 1, "name": p["name"], "category": p["home"], "tags": p["tags"], "author": "SINGULAR", "description": p["description"], "bpm": p["bpm"],
        "params": p["params"], "mods": p["mods"], **({"fxOrder": p["fxOrder"]} if "fxOrder" in p else {}), "preview": p["preview"]} for p in presets]
with open(os.path.join(HERE, "..", "factory.json"), "w", encoding="utf-8") as f:
    f.write("[\n" + ",\n".join(json.dumps(p, ensure_ascii=False) for p in out) + "\n]\n")
sys.exit(0)
