"""Version 3.2: basses that a phone can play too. Most of a deep bass lies below what a small speaker gives back; each sound listed here gets
harmonics of its own notes above 250 Hz, by one of three ways, just as much as it was measured to need. The lows stay as they were."""
import zlib

BASE = {"filter1.env": 0, "filter1.cutoff": 20000, "filter1.drive": 0, "fx.sat.drive": .35}


def bite(p, s):
    """The filter opens further at the start of each note."""
    get = lambda k: p.get(k, BASE[k])
    q = {"filter1.env": min(.6, get("filter1.env") + .16 * s), "filter1.cutoff": max(get("filter1.cutoff"), min(4000, get("filter1.cutoff") * 2 ** (.7 * s))), "filter1.drive": max(get("filter1.drive"), .45 * s)}
    if p.get("fx.sat.on"):
        q["fx.sat.drive"] = min(.95, get("fx.sat.drive") + .35 * s)
    else:
        q.update({"fx.sat.on": 1, "fx.sat.drive": .3 + .35 * s, "fx.sat.warmth": .35, "fx.sat.mix": .9})
    return q


def bands(p, s):
    """Clean lows, driven middle and top."""
    get = lambda k: p.get(k, BASE[k])
    return {"fx.multi.on": 1, "fx.multi.mix": 1, "fx.multi.lowdrive": .05, "fx.multi.middrive": .35 + .55 * s, "fx.multi.highdrive": .3 + .6 * s, "fx.multi.split1": 150, "fx.multi.split2": 1400, "fx.multi.highgain": 6 * s,
            "filter1.cutoff": min(20000, get("filter1.cutoff") * 2 ** (.5 * s)), "filter1.env": min(.6, get("filter1.env") + .08 * s)}


def edge(p, s, name):
    """A rough skin beside the clean sound."""
    get = lambda k: p.get(k, BASE[k])
    return {"fx.dist.on": 1, "fx.dist.algo": ["Soft Clip", "Tube", "Asymmetric"][zlib.crc32(name.encode()) % 3], "fx.dist.drive": .3 + .35 * s, "fx.dist.mix": .15 + .45 * s, "fx.dist.tone": 3500 + 3500 * s,
            "filter1.cutoff": min(20000, get("filter1.cutoff") * 2 ** (.6 * s)), "filter1.env": min(.6, get("filter1.env") + .08 * s)}


def apply(name, p, ways, s):
    if not p.get("fx.eq.on"):
        p.update({"fx.eq.on": 1, "fx.eq.midfreq": [900, 1200, 700, 1500][zlib.crc32(name[::-1].encode()) % 4], "fx.eq.midgain": 5 * s, "fx.eq.midq": .7, "fx.eq.highgain": 4 * s})
    for way in ways.split("+"):
        p.update(edge(p, s, name) if way == "edge" else {"bite": bite, "bands": bands}[way](p, s))
    for k, v in p.items():
        if isinstance(v, float):
            p[k] = float(f"{v:.5g}")


# measured by hand-run comparison on the real engine: which way, and how far
NEED = {
    "Root System": ("bands", 0.8),
    "Moss Roller": ("bands", 1.0),
    "Hollow Oak": ("edge+bands", 0.5),
    "Undergrowth": ("bite+bands", 0.85),
    "Rolling Third Eye": ("bite+bands", 0.5),
    "Canopy Runner": ("edge", 0.6),
    "Wet Bark": ("edge", 0.4),
    "Hollow Way": ("edge+bands", 0.7),
    "Root Ladder": ("edge", 0.6),
    "Badger Trot": ("edge", 0.4),
    "Resin Pulse": ("edge", 0.6),
    "Old Path": ("bands", 0.6),
    "Peat Bog": ("edge", 0.8),
    "Ritual Sub": ("bands", 0.6),
    "Underground River": ("bands+edge", 0.85),
    "Night Soil": ("bite", 0.6),
    "Black Moss": ("edge+bands", 0.5),
    "Cave Breath": ("bite+bands", 0.5),
    "Seventh Root": ("bite+bands", 0.7),
    "Slow Giant": ("bite", 0.6),
    "Humus": ("bands", 0.8),
    "Deep Current": ("edge", 1.0),
    "Owl Weight": ("bands+edge", 0.7),
    "Buried Bell": ("bands", 0.4),
    "Silt": ("bands+edge", 1.0),
    "Mind Eater": ("edge+bands", 0.7),
    "Catacomb Run": ("bands", 0.2),
    "Ossuary": ("bite+bands", 0.7),
    "Iron Root": ("bands", 0.8),
    "Clang Seed": ("bands", 0.2),
    "Throat Operator": ("edge", 0.6),
    "Third Harmonic": ("bite+bands", 1.0),
    "Liquid Index": ("edge+bands", 0.85),
    "Broken Gear": ("bands+edge", 0.85),
    "Cross Mod Imp": ("edge", 0.8),
    "Hollow Operator": ("bands", 0.6),
    "Sub Tooth": ("edge", 0.8),
    "Phantom Ratio": ("edge", 0.2),
    "Seed Pod Roll": ("edge", 0.6),
    "Warm Animal": ("bands", 0.6),
    "Tendon": ("bite", 0.4),
    "Root Water": ("edge", 1.0),
    "Hide Drum Bass": ("bite+bands", 1.0),
    "Larynx Hum": ("edge", 0.4),
    "Swamp Reed Bass": ("edge+bands", 1.0),
    "Living Clay": ("edge", 0.6),
    "Beetle Belly": ("edge", 0.8),
    "Heartwood": ("edge", 0.8),
    "Torn Cone": ("bite+bands", 0.5),
    "Rectifier": ("bite", 0.2),
    "Fuzz Fungus": ("bite", 0.2),
    "Gravel Pit": ("bands", 0.2),
    "Chaos Orbit": ("bite+bands", 0.85),
    "Polyrhythm Worm": ("edge", 0.8),
    "Vacuum": ("bands", 0.2),
    "Morse Forest": ("edge", 0.2),
    "Ring Of Mud": ("edge+bands", 1.0),
    "Half Asleep": ("edge", 0.4),
}
