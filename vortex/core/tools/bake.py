# Writes src/Bank.cpp from the candidates that forge.cpp kept: python3 bake.py chosen.json ../src/Bank.cpp
import json, re, sys
from pathlib import Path
NAMES = {
    "kick clinic": "Bone Scalpel|White Tile|Autopsy Knock|Sterile Fist",
    "kick dry": "Knuckle Box|Dry Socket|Short Fuse|Concrete Jab",
    "kick metal": "Anvil Tooth|Rivet Driver|Chain Hammer|Steel Molar",
    "kick forest": "Root Stomp|Black Moss|Hollow Trunk|Swamp Heel",
    "kick fm": "Torque Bite|Bent Piston|Gear Punch|Magnet Kick",
    "kick crushed": "Rust Boot|Gravel Heart|Broken Pump|Bit Stomper",
    "bass roller": "Tunnel Runner|Rail Grinder|Night Conveyor|Spine Roller",
    "bass pm": "Nerve Pipe|Tight Coil|Sine Leech|Marrow Drill",
    "bass phase": "Twisted Rail|Phase Leech|Split Tendon|Slanted Pulse",
    "bass offbeat": "Gap Surgeon|Counter Bite|Hollow Step|Click Artery",
    "bass granular": "Gravel Vein|Dust Engine|Crumbling Sub|Sand Turbine",
    "bass resonant": "Rubber Fang|Wet Cable|Gum Reactor|Elastic Jaw",
    "bass growl": "Cellar Beast|Throat Engine|Mud Predator|Growl Shaft",
    "bass comb": "Pipe Crawler|Drain Ghost|Tin Bowel|Copper Gut",
    "bass cut": "Cut Artery|Fault Line|Severed Rail|Trapdoor Sub",
    "lead cross": "Synapse Burn|Crossed Wires|Neuron Shredder|Short Circuit Saint",
    "lead wide": "Split Skull|Two Headed Drill|Wide Razorback|Stereo Mantis",
    "lead swarm": "Hornet Logic|Locust Choir|Wasp Protocol|Hive Panic",
    "lead ring": "Ring Butcher|Bell Predator|Iron Tongue|Alloy Shriek",
    "lead unstable": "Fever Line|Drunk Laser|Unstable Isotope|Melting Compass",
    "lead scream": "Banshee Fold|Paper Throat|Screaming Hinge|Folded Siren",
    "lead chatter": "Teeth Machine|Morse Demon|Chatter Box Nine|Nervous Relay",
    "lead sequence": "Ladder Virus|Broken Abacus|Jumping Vertebra|Code Runner",
    "lead long note": "One Note Riot|Long Scalpel|Ribbon Saw|Endless Incision",
    "lead shift": "Sideways Laser|Frequency Thief|Drifting Blade|Doppler Insect",
    "formant pair": "Two Mouths|Goblin Vowel|Talking Wound|Alien Consonant",
    "acid razor": "Acid Barb|Vitriol Loop|Corroded Smile|Battery Tongue",
    "acid hollow": "Hollow Acid|Reed Venom|Empty Cocoon|Larva Whistle",
    "spectral mouth": "Ghost Larynx|Glass Vocal Cord|Phantom Syllable|Frozen Whisper",
    "throat slide": "Sliding Uvula|Reptile Yawn|Shaman Valve|Gargoyle Speech",
    "liquid notch": "Mercury Worm|Liquid Seam|Eel Current|Oil Spiral",
    "worm triplet": "Triple Worm|Limping Caterpillar|Spiral Maggot|Circular Leech",
    "bubble": "Swamp Bubble|Toad Capsule|Popping Gland|Amoeba Jump",
    "drone metal": "Rusted Orbit|Foundry Mantra|Hull Resonance|Iron Fog",
    "comb cave": "Cave Radiator|Stalactite Code|Cistern Pulse|Mine Shaft Eleven",
    "spectral machine": "Broken Prism|Shuffled Fossil|Frost Machine|Memory Leak",
    "ring reactor": "Reactor Hum|Cooling Tower|Uranium Bell|Substation",
    "void pulse": "Void Lung|Black Breathing|Abyss Metronome|Dead Planet Radio",
    "glitch loops": "Skipping Disc|Needle Trap|Loop Parasite|Stuck Cog",
    "glitch grains": "Pixel Sand|Shattered Grain|Confetti Bones|Atom Spill",
    "glitch stutter": "Stammer Unit|Hiccup Engine|Jammed Printer|Error Tongue",
    "glitch total": "Total Collapse|Panic Switch|Cut Up Monk|Overloaded Oracle",
    "glitch steps": "Random Priest|Dice Machine|Numbers Station|Lottery Spider",
    "glitch data": "Corrupt Sector|Modem Seizure|Floppy Ghost|Eight Bit Plague",
    "perc hat": "Needle Hat|Sizzle Plate|Cricket Wire|Tin Rain",
    "perc zap": "Zap Tom|Pocket Laser|Falling Bolt|Static Drop",
    "perc snap": "Whip Crack|Bone Snare|Snap Trap",
    "perc clank": "Spanner Drop|Cage Door|Chain Link",
    "fx climb": "Pressure Climb|Elevator Fever|Ascending Swarm|Launch Panic",
    "fx dive": "Trapdoor Dive|Falling Satellite|Gravity Leak",
    "fx impact": "Bunker Impact|Crash Relic|Seismic Door",
}
here = Path(__file__).parent
body = re.sub(r"//.*", "", (here / "../include/vortex/Params.h").read_text().split("enum Param {")[1].split("};")[0])
ENUM, at = {}, 6 * 14
for part in body.split(","):
    if part.strip().startswith("P_") and "=" not in part: ENUM[at] = part.strip(); at += 1
    elif "P_ALGO" in part: ENUM[at] = "P_ALGO"; at += 1
    elif "P_MACRO_LAST" in part: at += 7
    elif "P_LFO_LAST" in part: at += 23
    elif "P_DEPTH_LAST" in part: at += 15
at_of = {n: i for i, n in ENUM.items()}
SOURCES = ["NoSource", "Lfo1", "Lfo2", "Lfo3", "Lfo4", "ModEnv", "FromVelocity", "FromWheel", "FromTouch", "FromBend", "FromKey", "FromRandom"]
LFO, OP = ["Shape", "Speed", "Rate", "Start", "Phase", "Rise"], ["On", "Wave", "Ratio", "Fine", "Phase", "Level", "Pan", "Feedback", "Mode", "Mod", "A", "D", "S", "R"]
def key(i):
    if i < 84: return f"opParam ({i // 14}, op::{OP[i % 14]})"
    if at_of["P_LFO"] <= i < at_of["P_LFO"] + 24: k = i - at_of["P_LFO"]; return f"lfoParam ({k // 6}, lfo::{LFO[k % 6]})"
    if at_of["P_DEPTH"] < i < at_of["P_DEPTH"] + 16: return f"P_DEPTH + {i - at_of['P_DEPTH']}"
    return ENUM[i]
def num(v):
    s = f"{v:.7g}"
    if "e" in s: s = f"{v:.8f}".rstrip("0")
    s = re.sub(r"^(-?)0\.", r"\1.", s); return s + "f" if "." in s else s
turn, rows = {}, {}
for c in json.load(open(sys.argv[1])):
    n = turn[c["plan"]] = turn.get(c["plan"], -1) + 1; v = dict(map(tuple, c["values"])); ops = []; rest = []
    for o in range(6):
        g = lambda f, d=0: v.get(o * 14 + OP.index(f), d)
        if not g("On"): continue
        row = [str(o + 1)] + [num(g(f)) for f in ("Ratio", "Level", "Mod", "A", "D", "S", "R")] + [["Sine", "Triangle", "Saw", "Square"][int(g("Wave"))], num(g("Feedback")), ["PM", "FM", "AM", "Ring"][int(g("Mode"))], num(g("Pan")), num(g("Fine"))]
        for default in ("0", "0", "PM", "0", "Sine"):
            if row[-1] == default: row.pop()
            else: break
        ops.append("{ " + ", ".join(row) + " }")
        if g("Phase"): rest.append(f"{{ {key(o * 14 + 4)}, {num(g('Phase'))} }}")
    if not v.get(0): rest.insert(0, "{ opParam (0, op::On), 0 }")
    rest += [f"{{ {key(i)}, {num(x)} }}" for i, x in sorted(v.items()) if i >= 84 and ENUM.get(i) != "P_ALGO"] + [f"{{ P_VOLUME, {num(c['volume'])} }}"]
    links = ", ".join(f"{{ {SOURCES[s]}, {SOURCES[via]}, {key(p)} }}" for s, via, p in c["links"])
    rows.setdefault(c["family"], []).append(f'        {{ "{NAMES[c["plan"]].split("|")[n]}", "{c["family"]}", make ({int(v[at_of["P_ALGO"]])}, {{ {", ".join(ops)} }},\n            {{ {", ".join(rest)} }}), false, {c["pattern"]}, {{ {links} }} }},'.replace("{  }", "{}"))
out = """// The 200: made by tools/forge.cpp, written here by tools/bake.py. These are delivered sounds: do not run the tools over them again, add new ones elsewhere.
#include "Make.h"
namespace vortex {
"""
parts = []
for family, lines in rows.items():
    f = re.sub(r"[^a-z]", "", family.lower()); parts.append(f); out += f"static std::vector<Preset> {f}() {{\n    return {{\n" + "\n".join(lines) + "\n    };\n}\n"
out += "void addBank (std::vector<Preset>& all) { for (auto part : { " + ", ".join(parts) + " }) for (auto& p : part()) all.push_back (std::move (p)); }\n}\n"
Path(sys.argv[2]).write_text(out)
