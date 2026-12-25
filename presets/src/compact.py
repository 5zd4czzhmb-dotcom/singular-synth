"""Shorthand for the sounds of version 3: one line of text per oscillator, filter, envelope or effect chain.

  o1="Saw .8 u5 d18"          wave or @Wave_Table, level, then letters: u unison, d detune, w spread, o octave, s semitones, c cents, p position,
                              b mix towards the table after '>', v pulse width, f fold, n pan, h phase, r random phase, x free ratio,
                              fm/pm/am/ring + source(1 2 3 s=sub n=noise o=operator) + ':' amount, sync + source, bend: squeeze: mirror: stairs: drive: asym: crush:
  f1="LP24 900 r.3 e.2"       type, cutoff, then r resonance, e envelope, k key tracking, d drive, s saturation, m morph, x mix
  e1="a d s r [curve]"        l1="Sine 1/4" (synced) or "Sine .3" (Hz) + x retrigger, s smooth, h phase
  m="l1>o1.p .2, e2>f1.cut 1o"   amounts in parts of the range, or 2st semitones, 20c cents, 1o octaves
  fx="rev .3 5; del 1/8D .25 .5"  see FX below; air / psy = character, intensity, mix, options"""
import re
from dsl import P

WAVES = {"Sine", "Saw", "Square", "Triangle", "Pulse", "Noise"}
OSC = {"u": "unison", "d": "detune", "w": "spread", "o": "octave", "s": "coarse", "c": "fine", "p": "position", "b": "tablemix", "v": "pw", "f": "fold", "n": "pan", "h": "phase", "r": "phaserand", "x": "ratio"}
SHAPES = {"bend": "Bend", "squeeze": "Squeeze", "mirror": "Mirror", "stairs": "Stairs", "drive": "Drive", "asym": "Asym", "crush": "Crush"}
SRC = {"1": "Osc 1", "2": "Osc 2", "3": "Osc 3", "s": "Sub", "n": "Noise", "o": "Operator"}
FLT = {"r": "resonance", "e": "env", "k": "keytrack", "d": "drive", "s": "saturation", "m": "morph", "x": "mix"}
TYPES = {"LP12": "LP 12", "LP24": "LP 24", "LP36": "LP 36", "HP12": "HP 12", "HP24": "HP 24", "BP12": "BP 12", "BP24": "BP 24", "Comb+": "Comb +", "Comb-": "Comb -"}
SOURCES = {"l": "lfo", "e": "env"}
NAMES = {"rnd": "random", "vel": "velocity", "nr": "noterandom", "acc": "accent", "whl": "wheel"}
DEST = {"cut": "cutoff", "r": "resonance", "p": "position", "b": "tablemix", "v": "pw", "f": "fold", "s": "coarse", "c": "fine", "lv": "level", "n": "pan", "m": "morph", "sh": "shapeamt", "d": "detune", "e": "env", "dr": "drive"}
BLOCK = {"o": "osc", "f": "filter", "l": "lfo", "e": "env", "v": "voice", "n": "noise", "s": "sub", "g": "gen", "a": "atmos", "y": "psy", "x": "fx"}
FX = {"rev": ("reverb", "mix decay damp size predelay lowcut mod"), "del": ("delay", "division mix feedback tone mod offset"), "dist": ("dist", "algo drive mix tone bias"), "sat": ("sat", "drive warmth mix"),
      "crush": ("crush", "bits rate mix jitter"), "cho": ("chorus", "mix depth rate voices"), "pha": ("phaser", "mix rate depth feedback center stages"), "fla": ("flanger", "mix rate depth feedback manual"), "wid": ("width", "width monobass"),
      "eq": ("eq", "midfreq midgain midq highgain lowgain"), "comp": ("comp", "threshold ratio attack makeup"), "mul": ("multi", "lowdrive middrive highdrive split1")}
ALGO = {"soft": "Soft Clip", "hard": "Hard Clip", "fold": "Wavefold", "tube": "Tube", "asym": "Asymmetric", "multi": "Multiband Sat", "rect": "Rectify", "bark": "Bark"}
AIR = {"mv": "movement", "de": "density", "te": "texture", "sp": "space", "dk": "darkness", "or": "organic", "wd": "width", "sd": "speed", "ha": "harmonic", "gr": "granular", "rv": "reverb", "dp": "depth", "k": "keep"}
VOICE = {"g": "glide", "pe": "pitchenv", "dr": "drift", "vs": "velsens", "lv": "level", "ac": "accent", "pi": "pitch"}
GEN = {"rnd": "rndrate", "rs": "rndsmooth", "hs": "shsmooth", "ss": "stepsmooth"}
split = lambda t: re.fullmatch(r"([a-z]+)(-?[\d.]+)", t).groups()


def osc(t):
    p, level = {}, False
    for k in t.split():
        if k in WAVES:
            p["wave"] = k
        elif k[0] in "@>":
            p["wave"] = "Wavetable"
            p["tableA" if k[0] == "@" else "tableB"] = k[1:].replace("_", " ")
        elif m := re.fullmatch(r"(fm|pm|am|ring)(.):([\d.]+)", k):
            p["source"], p[m[1]] = SRC[m[2]], float(m[3])
        elif m := re.fullmatch(r"sync(.)", k):
            p["source"], p["sync"] = SRC[m[1]], 1
        elif m := re.fullmatch(r"([a-z]+):([\d.]+)", k):
            p["shape"], p["shapeamt"] = SHAPES[m[1]], float(m[2])
        elif k == "r":
            p["phaserand"] = 1
        elif re.fullmatch(r"[\d.]+", k):
            p["level"] = float(k)
        else:
            a, b = split(k)
            p[OSC[a]] = float(b)
    return p


def flt(t):
    kind, cut, *rest = t.split()
    p = {"type": TYPES.get(kind, kind), "cutoff": float(cut)}
    for k in rest:
        a, b = split(k)
        p[FLT[a]] = float(b)
    return p


def lfo(t):
    wave, rate, *rest = t.replace("Rev Saw", "Rev_Saw").split()
    p = {"wave": wave.replace("_", " ")}
    p.update({"sync": 1, "division": rate} if "/" in rate else {"rate": float(rate)})
    for k in rest:
        if k == "x":
            p["retrig"] = 1
        else:
            a, b = split(k)
            p[{"s": "smooth", "h": "phase"}[a]] = float(b)
    return p


def dest(t):
    head, tail = t.split(".", 1)
    if head == "x":
        fx, k = tail.split(".")
        return f"fx.{FX[fx][0]}.{ {'fb': 'feedback'}.get(k, k)}"
    if head in ("v", "n", "g", "a", "y"):
        return BLOCK[head] + "." + (AIR if head == "a" else VOICE | GEN | {"lv": "level"}).get(tail, tail)
    if head == "sub":
        return "sub." + {"lv": "level"}.get(tail, tail)
    return BLOCK[head[0]] + head[1:] + "." + DEST.get(tail, tail)


def amount(t):
    for end, size in (("st", 48), ("c", 200), ("o", 9.9658)):
        if t.endswith(end):
            return round(float(t[:-len(end)]) / size, 5)
    return float(t)


def mods(t):
    out = []
    for m in filter(None, (x.strip() for x in t.split(","))):
        path, amt = m.split()
        s, d = path.split(">")
        out.append((NAMES.get(s) or (SOURCES[s[0]] + s[1] if len(s) == 2 and s[0] in SOURCES and s[1].isdigit() else s), dest(d), amount(amt)))
    return out


def effects(t):
    out = {}
    for part in filter(None, (x.strip() for x in t.split(";"))):
        name, *vals = part.split()
        block, keys = FX[name]
        p, plain = {}, [v for v in vals if not re.match(r"(lo|hi|lf|hf|pp)\d", v)]
        for k, v in zip(keys.split(), plain):
            if k == "division" and "/" not in v:
                p.update(sync=0, time=float(v))
            else:
                p[k] = v if k == "division" else ALGO[v] if k == "algo" else float(v)
        for v in vals:
            if m := re.match(r"(lo|hi|lf|hf|pp)([\d.]+)", v):
                p[{"lo": "lowcut", "hi": "highcut", "lf": "lowfreq", "hf": "highfreq", "pp": "pingpong"}[m[1]]] = float(m[2])
        out[block] = p
    return out


def air(t):
    c, i, x, *rest = t.split()
    return {"atmos.on": 1, "atmos.character": c, "atmos.intensity": float(i), "atmos.mix": float(x), **{"atmos." + AIR[a]: float(b) for a, b in map(split, rest)}}


def psy_(t):
    c, i, x, rate, *rest = t.split()
    p = {"psy.on": 1, "psy.character": c, "psy.intensity": float(i), "psy.mix": float(x), "psy.rate": rate, "psy.motion": .6, "psy.keep": 110}
    for k, v in zip(("psy.motion", "psy.keep"), rest):
        p[k] = float(v)
    return p


def book(category, **base):
    """A function that adds sounds to one category, with shared settings for the parts a sound does not mention."""
    def N(name, tags, about, **a):
        a = {**base, **a}
        k, extra = {}, {}
        for o in ("o1", "o2", "o3"):
            if a.get(o):
                k[o] = osc(a[o])
        for f in ("f1", "f2"):
            if a.get(f):
                k[f] = flt(a[f])
        for l in ("l1", "l2", "l3", "l4"):
            if a.get(l):
                k[l] = lfo(a[l])
        for e in ("e1", "e2", "e3", "e4"):
            if a.get(e):
                k[e] = tuple(float(x) for x in a[e].split())
        if a.get("sub"):
            lv, *r = a["sub"].split()
            k["sub"] = {"level": float(lv), "octave": 0, **{("wave" if x[0].isalpha() else "octave"): x if x[0].isalpha() else float(x) for x in r}}
        if a.get("noise"):
            kind, lv, *r = a["noise"].split()
            k["noise"] = {"type": kind, "level": float(lv), **{{"t": "tone", "w": "width"}[x]: float(y) for x, y in map(split, r)}}
        voice, gen = {}, {}
        for t in a.get("v", "").split():
            if t in ("mono", "leg", "poly"):
                voice["mode"] = {"mono": "Mono", "leg": "Legato", "poly": "Poly"}[t]
            elif t[:2] in ("sh", "st") and "/" in t:
                gen[{"sh": "shdiv", "st": "stepdiv"}[t[:2]]] = t[2:]
            elif t[:2] == "sh":
                gen.update(shsync=0, shrate=float(t[2:]))
            else:
                x, y = split(t)
                (gen if x in GEN else voice)[GEN.get(x) or VOICE[x]] = float(y)
        k["v"], k["g"] = voice, gen
        if a.get("air"):
            extra.update(air(a["air"]))
        if a.get("psy"):
            extra.update(psy_(a["psy"]))
        for x in ("warp", "trig", "x"):
            extra.update(a.get(x) or {})
        P(name, category, tags, about, mods=mods(a.get("m", "")), fx=effects(a.get("fx", "")), extra=extra, seq=a.get("seq"), steps=a.get("steps"), shape=a.get("shape"), route=a.get("route"), note=a.get("note"), length=a.get("len"), order=a.get("order"), **k)
    return N
