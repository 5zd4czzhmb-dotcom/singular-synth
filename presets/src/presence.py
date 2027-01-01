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


def front(p, s):
    """Version 4, leads: less of the lowest octave, more between 1 and 5 kHz, where a lead is heard over kick and bass."""
    get = lambda k: p.get(k, BASE[k])
    return {"filter1.cutoff": min(20000, get("filter1.cutoff") * 2 ** (1.1 * s)), "fx.eq.on": 1, "fx.eq.midfreq": 1900, "fx.eq.midgain": 5 * s, "fx.eq.midq": .6, "fx.eq.highgain": 5 * s, "fx.eq.lowgain": -6 * s}


def apply(name, p, ways, s):
    if ways == "front":
        p.update({k: float(f"{v:.5g}") for k, v in front(p, s).items()})
        return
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
# version 4
NEED.update({"Third Path": ("bite", 0.6), "Bark Engine": ("edge", 0.5), "Night Path": ("bands", 0.4), "Hedgehog": ("bite", 0.5), "Iron Caravan": ("edge", 0.4), "Long Haul": ("bands", 0.7), "Under The Peat": ("bands", 0.5), "Sleeping Root": ("bands", 0.5), "Cellar Door": ("bite", 0.5), "Loam": ("bands", 0.4), "Wet Hide": ("bite", 0.5), "Slug Trail": ("edge", 0.5), "Swamp Gas": ("edge", 0.5), "Green Resonance": ("bite", 0.8), "Phosphor Line": ("edge", 0.4), "Operator Mud": ("bands", 0.5), "Quartz Tooth": ("bands", 0.7), "Index Walker": ("bands", 0.9), "Chrome Gut": ("bands", 0.8), "Twelfth Gate": ("edge", 0.6), "Neural Root": ("bands", 0.9), "Belly Growl": ("bands", 0.8), "Mercury Drop": ("bite", 0.6), "Oil Slick": ("bands", 0.6), "Tadpole": ("edge", 0.5), "Crypt Roller": ("edge", 0.6), "Plague Cart": ("edge+bands", 0.5), "Shapeshifter": ("bands", 0.8), "Slow Mutation": ("bands", 0.7), "Glacier Root": ("bands", 0.5), "Three Legged": ("edge", 0.7), "Syrup Triplet": ("bite", 0.6), "Hexfoot": ("bands", 0.9), "Chest Hit": ("bite", 0.6), "Drowned Reese": ("bands", 0.6), "Seismic": ("bands", 0.3), "Phantom Floor": ("bands", 0.6), "Two Faces": ("bands", 0.4), "Rubber Acid": ("bite", 0.5), "Skipping Root": ("bands", 0.5)})
# leads that sat too low in the measurements, and by how much they come forward
NEED.update({n: ("front", s) for n, s in {"Vine Whisper": 0.42, "Bone Pipe": 0.63, "Canopy Serpent": 0.25, "Root Whisperer": 0.35, "Bramble": 1, "Funeral Saw": 0.54, "Ritual Horn": 0.59, "Tar Violin": 1, "Low Priestess": 0.81, "Undertow Lead": 0.67, "Black Procession": 0.77, "Fever Dream Lead": 0.29, "Serotonin Saw": 0.27, "Ayahuasca Line": 0.32, "Eleven Eight": 0.38, "Pendulum Saint": 0.52, "Slow Hypnotist": 0.37, "Ratio Thief": 0.67, "Silver Tongue": 0.58, "Slow Neutron": 0.4, "Nervous Operator": 0.72, "Brass Centipede": 0.71, "Glass Scorpion": 0.65, "Carrier Bird": 0.59, "Toxic 3O3": 0.41, "Rubber Serpent": 0.25, "Battery Drinker": 0.27, "Acid Rain Dance": 0.55, "Limestone Acid": 0.61, "Green Mercury": 0.54, "Chlorophyll Burn": 0.9, "Acid Centrifuge": 0.47, "Molten Lime": 0.37, "Embryo Speech": 0.33, "Skin Flute Of The Swamp": 0.25, "Muscle Memory": 0.28, "Sap Scream": 0.95, "Clockwork Wasp": 0.47, "Moth To Circuit": 0.83, "Gong Whisper": 0.95, "Tuned Chain": 0.76, "Shredder": 0.59, "Toad Choir": 0.71, "Black Lung Voice": 0.44, "Throat Engine": 0.43, "Old God Cough": 0.47, "Vowel Machine": 0.44, "Two Headed Singer": 0.56, "Nasal Oracle": 0.29, "Sung Saw": 0.29, "Mouth Of Metal": 0.63, "Wooden Tongue": 0.45, "Voltage Priest": 1, "Interrogation": 0.25, "Last Warning": 0.6, "Mercury Vein": 0.64, "Dropbear": 0.25, "Quicksilver Tongue": 0.32, "Underwater Acid": 0.36, "Saliva": 0.46, "Werewolf Hour": 0.69, "Bit Graveyard": 0.31, "Neuro Sprout": 0.84, "Crossfire": 0.58, "Broken Amp Riff": 0.72, "Scorched Earth": 0.41, "Torn Velvet": 0.71, "Rectified Anger": 0.41, "Rust Sermon": 0.27, "Cog In The Forest": 0.25}.items()})
