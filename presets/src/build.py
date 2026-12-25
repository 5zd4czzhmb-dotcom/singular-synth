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
import voicing  # noqa: E402

BASS = ("Forest Bass", "Darkpsy Bass", "Acid Sounds")
HOLD = {"Atmospheres": 4, "Drones": 5, "Risers": 5.6, "Dark FX": 3}
TARGET = {"Forest Bass": -15, "Darkpsy Bass": -14.5, "Drones": -20, "Atmospheres": -20.5, "Organic Textures": -22, "Insects": -23, "Impacts": -14, "Percussive Synths": -15}


def error_db(p, s):
    """How far a sound is from its target level; short hits are bounded by their peak instead of their average."""
    return min(TARGET.get(p["category"], -17) - s[1], 20 * math.log10(.8 / max(s[0], 1e-6)))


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
        lines = "\n".join(job(p, os.path.join(WAV, f"{p['category']}-{p['name']}.wav".replace(" ", "_")) if wav else "-") for p in chunk) + "\n"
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


presets = dsl.PRESETS
names = [p["name"] for p in presets]
assert len(set(names)) == len(names), "duplicate names"
for p in presets:
    bass = p["category"] in BASS
    p["preview"] = {"note": p.pop("note") or (29 if bass else 57), "seconds": p.pop("length") or (3.25 if bass else 1.6), "sequence": bass}
    order = p.pop("order")
    if order:
        p["fxOrder"] = order + [f for f in FX if f not in order]
    if len(p["mods"]) > 24:
        raise SystemExit(p["name"] + ": too many modulations")

voicing.apply(presets, TABLE)

# loudness matching: iterate because drive stages react to level. Results are cached per engine build and preset.
import hashlib, tempfile  # noqa: E402
CACHE = os.path.join(tempfile.gettempdir(), "singular-preset-levels.json")
engine = hashlib.sha1(open(RENDER, "rb").read()).hexdigest()
cache = json.load(open(CACHE)) if os.path.exists(CACHE) else {}
key = {p["name"]: hashlib.sha1((engine + json.dumps(p, sort_keys=True)).encode()).hexdigest() for p in presets}
stats, todo = {}, []
for p in presets:
    hit = cache.get(key[p["name"]])
    if hit:
        p["params"]["master.volume"], stats[p["name"]] = hit
    else:
        p["params"]["master.volume"] = cache.get(p["name"], -6)
        todo.append(p)
if todo or WAV:
    print(f"rendering {len(todo)} presets")
for step in range(3):
    stats.update(render(todo))
    todo = [p for p in todo if abs(error_db(p, stats[p["name"]])) > .7 and step < 2]
    for p in todo:
        delta = error_db(p, stats[p["name"]])
        p["params"]["master.volume"] = round(max(-30, min(12, p["params"]["master.volume"] + delta)), 1)
for p in presets:
    cache[key[p["name"]]] = [p["params"]["master.volume"], stats[p["name"]]]
    cache[p["name"]] = p["params"]["master.volume"]
json.dump(cache, open(CACHE, "w"))
if WAV:
    render(presets, True)
bad = 0
for p in presets:
    peak, rms, width, move = stats[p["name"]][:4]
    if abs(error_db(p, stats[p["name"]])) > 5 or not math.isfinite(rms) or peak > .97:
        print(f"LEVEL  {p['category']:20s} {p['name']:20s} peak {peak:.2f} rms {rms:.1f} dB vol {p['params']['master.volume']}")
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
    cats.setdefault(p["category"], []).append(p["name"])
print(f"{len(presets)} presets, {len(cats)} categories:", {k: len(v) for k, v in cats.items()})
out = [{"format": "singular-preset", "version": 1, "name": p["name"], "category": p["category"], "tags": p["tags"], "author": "SINGULAR", "description": p["description"], "bpm": p["bpm"],
        "params": p["params"], "mods": p["mods"], **({"fxOrder": p["fxOrder"]} if "fxOrder" in p else {}), "preview": p["preview"]} for p in presets]
with open(os.path.join(HERE, "..", "factory.json"), "w", encoding="utf-8") as f:
    f.write("[\n" + ",\n".join(json.dumps(p, ensure_ascii=False) for p in out) + "\n]\n")
sys.exit(1 if bad else 0)
