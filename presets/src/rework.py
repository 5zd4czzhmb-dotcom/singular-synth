"""Version 4: what the audit of the 542 earlier sounds led to. Four answers, one per sound that needed one:
HOME      a good sound in the wrong drawer gets a new one
REWRITE   a flute, a violin or a horn becomes an instrument of this music: same idea, same name where it still fits, new sound
EDIT      a good but still or dull sound gets movement and mids, on top of its own patch
RETIRED   near-copies of another sound, and polite instruments with no place in a track. Projects that use them keep them: a project stores the whole sound."""
import dsl
from compact import book, mods as read_mods, lfo

T = lambda text: {n.strip(): c for c, names in text.items() for n in names.split(",")}
HOME = T({
    "Psychedelic Bass": "Rolling Third Eye, Mind Eater", "Rolling Bass": "Nettle Drive, Root Ladder, Canopy Runner", "Organic Bass": "Wet Bark", "Sub Bass": "Ritual Sub, Deep Current",
    "Metallic Bass": "Buried Bell, Copper Snake, Clang Seed, Broken Gear, Ring Of Mud", "Acid Bass": "Acid Grave", "Guttural Bass": "Possessed, Gravel Throat, Throat Operator, Larynx Hum, Bullfrog",
    "Aggressive Darkpsy Bass": "Hex Engine, Coffin Nail, Night Terror, Chainsaw Root, Split Skull", "Liquid Bass": "Liquid Index, Root Water", "Glitch Bass": "Bit Crawler, Stair Machine, Stutter Root, Morse Forest",
    "Morphing Bass": "Alien Tide, Half Asleep, Spectral Slip", "Triplet Bass": "Polyrhythm Worm",
    "Deep Forest Kicks": "Long Shadow, Night Procession", "Organic Kicks": "Wet Clay Kick, Old Drum Skin, Barefoot", "Fast Darkpsy Kicks": "Nail Gun, Panic Kick", "Hard Kicks": "Bone Crusher, Rust Hammer, Iron Lung Kick, Grave Bass Drum",
    "Talking Leads": "Hex Sequence, Wooden Tongue, Voltage Priest, Radio Demon, Plasma Tongue", "Sequence Leads": "Fractal Staircase", "Hypnotic Leads": "Hypno Drill, Dream Ladder Lead", "Liquid Leads": "Liquid Eyelid, Mercury Vein",
    "Guttural Leads": "Toad Choir, Black Lung Voice, Gravel Choir", "Insect Leads": "Cricket Flute, Glass Hornet, Clockwork Wasp", "Forest Leads": "Swamp Flute, Bone Pipe, Vine Whisper, Night Bird, Third Eye", "Neuro Leads": "Neuro Sprout, Neuro Gel Lead, Crossfire",
    "Formant Leads": "Xeno Larynx, Uncanny Valley, Tin Oracle", "Screaming Leads": "Ganymede Siren, Steel Harpy, Void Caller, Shredder", "Morphing Leads": "Melting Oracle, Fold In Time", "Glitch Leads": "Bit Graveyard, Transmission 9",
    "Distorted Leads": "Broken Amp Riff, Hot Wire, Folded Steel, Splinter, Scorched Earth, Rectified Priest, Torn Velvet, Red Line, Executioner Lead", "Experimental Leads": "Zero G Singer, Star Eater Lead",
    "Darkpsy Leads": "Funeral Saw, Pale Fear Lead, Undertow Lead, Eclipse Theme, Ritual Horn, Shadow Puppet, Tar Violin, Obsidian Mirror, Sleepless, Hexagram Bell, Low Priestess",
    "Liquid Plucks": "Dew Drop, Resin String, Mushroom Bounce, Rubber Root", "Wooden Plucks": "Twig Snap, Acorn, Spider Pizzicato, Mycelium Pluck", "FM Plucks": "Glass Bead, Black Harp", "Distorted Plucks": "Static Pluck",
    "Dark Stabs": "Minor Verdict, Tritone Slap, Brass Knuckle, Fuzz Bite", "Psychedelic Stabs": "Hoover Imp, Reverse Slap", "Organic Stabs": "Organ Of Roots, Vowel Shot", "Acid Stabs": "Acid Slap", "Metallic Stabs": "Metal Chord, FM Dagger",
    "Dark Chords": "Ghost Fifth, Deep Dub Root, Fifth Column, Every Third, Warm Tilt, Velvet Chord", "Psychedelic Chords": "Collapsing Star, Overtone Organ, Fibonacci Keys, Seventh Gate, Crossing Voices, Climbing Vine", "Experimental Synths": "Octave Pillar, Prime Bells, Double Reed, Diesel Moth",
    "Hypnotic Sequences": "Forest Machine, Ritual Circle", "Metallic Sequences": "Clockwork Spores", "Rhythmic Sequences": "Goblin March", "Evolving Sequences": "Tidal Pattern, Sleepwalker", "Psychedelic Sequences": "Machine Elf Code", "Darkpsy Sequences": "Night Train, Descending Order",
    "Fast Sequences": "Spider Loom", "Organic Sequences": "Swamp Machine", "FM Sequences": "Hornet Math", "Random Sequences": "Broken Loom", "Acid Sequences": "Acid Procession",
    "Wooden Percussion": "Log Drum, Hollow Knock", "Organic Percussion": "Bone Rattle, Skin Tabla, Swamp Tom, Snare Of Leaves", "Metallic Percussion": "Metal Seed, Shell Hat, Open Fern, Iron Clave", "Biological Percussion": "Frog Conga", "Glitch Percussion": "Zap",
    "Acid FX": "Acid Ascension, Overflow", "Pitch Drops": "Bass Drop Moss, Tape Chewer, Ego Collapse", "Stutters": "Packet Loss, Buffer Dance, Glitch Bridge", "Granular FX": "Granular Hiccup, Fractal Rain", "Downlifters": "Descent, Falling Leaves, Submerge, Kaleidoscope Fall, Spiral Staircase Down",
    "Modulation FX": "Chain Ghost, Third Ear, Mescaline Radio, Hall Of Teeth, Gravity Lens", "Glitches": "Time Tear", "Reverse FX": "Bar Line Vacuum"})
# whole drawers that only change their label
DRAWER = {"Reverse Effects": "Reverse FX", "Psychedelic Effects": "Psychedelic Sweeps", "Insect Sounds": "Insect Textures", "Dark Leads": "Darkpsy Leads",
          "Forest Atmospheres": "Forest Intros", "Dark Ambient": "Dark Breaks", "Alien Environments": "Alien Scenes", "Evolving Soundscapes": "Cinematic Transitions"}
USE = {"Forest Intros": ["intro"], "Dark Breaks": ["break"], "Organic Drones": ["layer", "break"], "Alien Scenes": ["break"], "Cinematic Transitions": ["transition", "intro"]}
RETIRED = {"Tape Goblin": "Stutter Root", "Silt": "Underground River", "Living Clay": "Sub Tooth", "Tube Worm": "Sub Tooth", "Venom Roll": "Black Marrow", "Resin Pulse": "Root Ladder", "Mud Kick": "Kick of Clay", "Liquid Serpent": "Quicksilver Tongue", "Silver Venom": "Toxic 3O3",
           "Triangular Keys": "Chord That Blinks", "Glass Harmonica": "Bell Without Church", "Tuning Fork": "Glass Scorpion", "Hollow Reed Flute": "Swamp Flute", "Bone Ocarina": "Bone Pipe", "Amber Horn": "Twisted Druid", "Kelp Violin": "Gut String Demon",
           "Temple Mallet": "Spoon On Skull", "Moon Koto": "Termite Koto", "Clay Marimba": "Xylophone Ribs", "Rain Harp": "Dew On A Wire"}

OLD = {p["name"]: p for p in dsl.PRESETS}
ECHO, DOTS, ROOM = "del 1/8D .22 .42 3200; rev .1 1.8", "del 1/16D .2 .45 3600; rev .1 1.6", "del 1/8 .14 .3 3000; rev .1 1.4"
LEAD = dict(e1="0.002 .3 .7 .12", e2="0.001 .18 .15 .1", v="leg g.045 dr.04", note=57)

N = book("Organic Leads", **LEAD)
N("Swamp Flute", "forest breathing growling", "It was a flute once. The reed now growls in triplets and the breath fights back.", o1="@Swamp_Reed .72 p.35", o2="Saw .25 o-1", noise="Pink .08 t.2", f1="LP24 1700 r.42 e.18 d.3", l1="Triangle 1/8T", l2="Random 1/4 s.2", m="l1>o1.p .3, l1>n.lv .15, l2>f1.cut .9o, vel>o1.fold .25, l1>v.pitch .15st", fx="dist bark .25 .45 7500; "+ECHO)
N("Bone Pipe", "forest resonant hollow", "A pipe of bone that overblows on every off-beat: the comb jumps to the octave and falls back.", o1="@Bone_Flute .5 p.5", noise="Pink .35 w0", f1="Comb+ 261.6 r.8 k1 m.4 x.75", f2="LP24 3400 r.25", l1="Square 1/8 s.1", l2="Triangle 1/2", m="l1>f1.m .3, l2>o1.p .45, l1>n.lv .15, l2>f2.cut .8o", fx="dist tube .3 .5 7000; "+DOTS, note=60)
N("Moss Cello", "organic scraping dark", "The bow is a saw blade wrapped in moss: it scrapes in sixteenths and never lifts.", o1="@Gut_String .65 p.4", o2="Saw .4 o-1", f1="LP24 1300 r.4 e.25 d.45", f2="Notch 1500 r.3", l1="Saw 1/16", l2="Triangle 1/1", m="l1>o1.lv .25, l1>o1.p .25, l2>f2.cut 1.4o, vel>f1.cut .8o", fx="dist asym .3 .5 7000; "+ROOM, note=45)
N("Cricket Flute", "insect chirping fast", "Half flute, half cricket, and the cricket is winning.", o1="@Cricket_Leg .75 p.3", f1="BP12 1900 r.45 k.5 e.1", l1="Square 1/32 s.1", l2="Triangle 1/2T", m="l1>o1.lv .4, l2>o1.p .45, l2>f1.cut .6o, l1>v.pitch .5st", fx="sat .4 .4; "+DOTS, note=64)
N("Fern Whistle", "organic spiralling bright", "Uncurls upwards with every note, and curls back in sixteenths.", o1="Triangle .6 f.25", o2="@Fern_Unfold .5 p.3", f1="BP12 1600 r.5 k.4", e3="0.001 .16 0 .1", l1="Triangle 1/16D", m="e3>v.pitch -5st, l1>o2.p .4, l1>o1.f .25, e3>f1.cut -1o", fx="sat .35 .4; "+ECHO, note=64)
N("Tree Spirit", "organic vocal hypnotic", "The spirit has a rhythm now: two vowels, one growl, every half bar.", o1="@Spirit_Breath .6 p.35 u2 d9 r", o2="@Root_Throat .4 p.4", f1="Formant 950 r.55 m.3 x.85", l1="Custom 1/2 s.1", shape={1: [-1, .4, -.3, 1, -.7, .7, .1, -.5]}, l2="Triangle 1/8T", m="l1>f1.m .45, l2>o2.p .3, l1>o1.p .25", fx="sat .4 .6; "+ECHO)
N = book("Darkpsy Leads", **LEAD)
N("Ritual Horn", "dark growling ritual", "The horn from the other side of the valley has arrived, and it is not alone.", o1="@Stag_Horn .68 p.45", o2="Saw .45 c-9", f1="LP24 850 r.4 e.25 d.55", f2="Formant 700 r.35 m.5 x.5", l1="Triangle 1/8T", l2="Triangle 1/1", m="l1>f1.cut .8o, l2>f2.m .45, l1>o1.p .2, vel>f1.dr .2", fx="dist tube .4 .6 6500; "+ECHO, note=45)
N("Tar Violin", "dark scraping distorted", "Bowed with barbed wire, sixteen strokes per bar.", o1="Saw .65 f.2", o2="@Gut_String .5 p.6", f1="LP24 2600 r.4 e.2 d.5", l1="Triangle 1/16", l2="Triangle 1/2T", m="l1>o1.lv .3, l2>o2.p .5, l2>f1.cut .9o, vel>o1.fold .2", fx="dist asym .4 .6 7500; "+ROOM)
N("Low Priestess", "dark vocal hypnotic", "Still low, still smoky. Now she speaks in tongues, in dotted eighths.", o1="@Velvet_Night .6 p.4", o2="Saw .45", f1="Formant 620 r.55 m.6", l1="Triangle 1/8D", l2="Triangle 1/1", m="l1>f1.m .35, l2>f1.cut .6o, l1>o1.p .3", fx="dist tube .35 .55 6500; "+ECHO, note=45)
N("Undertow Lead", "dark resonant pulling", "Every beat the filter dives and the resonance comes up for air.", o1="@Undertow .7 p.35", o2="Square .4", f1="LP24 1900 r.45 d.4", l1="Saw 1/4 x", l2="Triangle 1/16T", m="l1>f1.cut -1.6o, l1>f1.r .25, l2>o1.p .3", fx="dist soft .35 .55 8000; "+ECHO)
N("Sleepless", "dark nervous vocal", "Eyes open since Thursday: random vowels over a pulse that will not slow down.", o1="@Catacomb .7 p.35", o2="Saw .3", f1="Formant 950 r.6 m.4", v="leg sh1/8 hs.06", l1="Rev_Saw 1/16 x", m="sh>f1.m .5, sh>v.pitch .7st, l1>v.lv .35, sh>o1.p .3", e1="0.001 .25 .8 .08", fx="dist bark .3 .5 7500; "+DOTS)
N("Eclipse Theme", "dark bright-edged circling", "The ring of light turns around the black disc, three times per bar.", o1="@Eclipse .7 p.35", o2="Saw .35 o-1", f1="LP24 1800 r.45 e.2 d.3", l1="Sine 1/4T", l2="Triangle 1/1", m="l1>o1.p .35, l1>f1.cut .7o, l2>f1.r .15", fx="dist tube .3 .5 8000; "+ECHO)
N = book("FM Leads", **LEAD)
N("Mutant Trumpet", "fm aggressive growling", "A trumpet with three valves too many; all of them leak.", o1="@FM_Mutant .7 p.3", o2="Saw .4 fm1:.1", f1="LP24 1200 r.4 e.35 d.5", l1="Triangle 1/16T", l2="Triangle 1/2", m="l1>o1.p .25, l2>f1.cut .9o, e2>o2.fm .25, vel>f1.dr .2", fx="dist tube .4 .6 7500; "+ROOM)
N("Silver Tongue", "fm talking sharp", "It talks fast and it lies well. The wheel opens the mouth further.", o1="Sine .72 fm2:.25", o2="Sine 0 x1", f1="Formant 1000 r.45 m.4 x.7", l1="Triangle 1/8T", l2="Triangle 1/2", m="l1>o1.fm .2, l2>f1.m .45, whl>o1.fm .3, e2>o1.fm .2", fx="sat .4 .4; "+DOTS)
N("Slow Neutron", "fm heavy moving", "The heavy modulator below the note takes half a bar to turn around, and the ground turns with it.", o1="Sine .72 fm2:.35", o2="Sine 0 x.5", f1="LP24 2600 r.3 e.15 d.3", l1="Triangle 1/2", l2="Triangle 1/8D", m="l1>o1.fm .25, l2>f1.cut .9o, e2>o1.fm .2", fx="dist tube .35 .5 8000; "+ECHO)
N("Mercury Vein", "fm liquid twisting", "Index up, ratio down, every dotted eighth: metal that refuses to set.", o1="Sine .75 pm2:.3", o2="Sine 0 x2", f1="LP24 2400 r.5 e.15", l1="Triangle 1/8D", l2="Triangle 1/1", m="l1>o1.pm .3, l1>o2.ratio -.06, l2>f1.cut 1o", fx="sat .35 .5; "+DOTS)
N = book("Metallic Leads", **LEAD)
N("Gong Whisper", "metallic fast shimmering", "The gong is struck backwards, sixteen times per bar, by very small hands.", o1="@Gong_Bath .7 p.4", o2="Saw .25", f1="LP24 2600 r.35 e.2", l1="Saw 1/16 x", l2="Triangle 1/1", m="l1>v.lv .35, l1>o1.p .3, l2>f1.cut .9o", fx="sat .4 .4; "+ECHO)
N("Tuned Chain", "metallic rattling moving", "Every link finds its own note, then argues about it.", o1="@Ring_Mail .65 p.4", o2="Saw .35", f1="Comb- 225 r.6 k1 m.45 x.6", f2="LP24 3400 r.25", v="leg sh1/16 hs.03", l1="Triangle 1/2", m="sh>o1.p .4, l1>f1.cut .8o, sh>f2.cut .8o", fx="dist soft .3 .5 8500; "+DOTS)
N = book("Experimental Synths", e1="0.002 .3 .7 .1", e2="0.001 .18 .1 .1", note=50, len=1.8)
N("Double Reed", "experimental beating buzzing", "Two reeds that hate each other, one player, one growl.", o1="@Swamp_Reed .6 p.35 c-12", o2="@Swamp_Reed .55 p.55 c12", f1="BP12 1400 r.45 d.4", l1="Triangle 1/8T", l2="Triangle 1/1", m="l1>o1.p .35, l1>o2.p -.35, l2>f1.cut 1o, vel>o1.fold .2", fx="dist asym .3 .5 7500; "+ROOM)
N = book("Dark Stabs", e1="0.0008 .2 0 .1", e2="0.0005 .1 0 .08", note=45, len=1.3)
N("Brass Knuckle", "stab dark punchy", "No orchestra. A fist, four rings, one tooth.", o1="Saw .65 c-8", o2="Pulse .5 v.25 c8", f1="LP24 620 r.45 e.42 d.6", e3="0.0005 .025 0 .02", v="pe6", m="nr>f1.cut .3o", fx="dist hard .4 .6 8000; "+ROOM)
N = book("FM Plucks", e1="0.0006 .24 0 .15", e2="0.0005 .07 0 .07", note=50, len=1.3)
N("Black Harp", "pluck fm dark", "The strings are made of night. The attack is made of glass.", o1="Sine .72 pm2:.15", o2="Sine 0 x3", o3="@Glass_Moth .3 p.35", f1="LP24 2200 r.35 e.25", m="e2>o1.pm .4, nr>o3.p .35, nr>f1.cut .4o", fx="sat .4 .5; "+ECHO)


def edit(name, m="", cut=1, l4=None, **put):
    """Adds movement to an existing sound; l4 and the modulations use a slot the sound left free."""
    p = OLD[name]
    used = {x["src"] for x in p["mods"]}
    if l4:
        assert "lfo4" not in used, name
        for k, v in lfo(l4).items():
            p["params"]["lfo4." + k] = v
    for s, d, a in read_mods(m):
        p["mods"].append({"src": s, "dst": d, "amt": a})
    if cut != 1:
        p["params"]["filter1.cutoff"] = min(20000, p["params"]["filter1.cutoff"] * cut)
    p["params"].update({k.replace("__", "."): v for k, v in put.items()})


edit("Toad Choir", "l4>f1.m .35, l4>f1.cut .4o", 1.25, "Triangle 1/4D")
edit("Neuro Sprout", "l4>f1.cut .9o", 1.8, "Triangle 1/2")
edit("Voltage Priest", "l4>f1.m .35", 2, "Triangle 1/4T")
edit("Serpent Tongue", "l4>o1.pm .3, l4>f1.cut -1.6o", .8, "Triangle 1/8D")
edit("Cobra Operator", "l4>o1.pm .32, l4>f1.cut -1.6o", .7, "Triangle 1/8T")
edit("Crystal Fang", "l4>o1.p .6, l4>o1.f .3", 1, "Triangle 1/4D")
edit("Toxic 3O3", "l4>f1.cut 1.2o, l4>f1.r .06", 1.9, "Triangle 1/2")
edit("Burning Sap", "l4>f1.cut 1o, l4>o1.f .2", 1.8, "Triangle 1/4T")
edit("Slow Venom", "l4>f1.cut .7o", 2, "Triangle 1/8D")
edit("Twin Fangs", "l4>f1.cut 1.3o, l4>f2.cut -1.3o", 1.6, "Triangle 1/2")
edit("Rubber Serpent", "l4>o1.p .45, l4>f1.cut .8o", 1.9, "Triangle 1/4D")
edit("Battery Drinker", "l4>o1.p .35, l4>f1.cut .9o", 1.7, "Triangle 1/8T")
edit("Acid Rain Dance", "l4>f1.cut .8o", 1.9, "Triangle 1/8T")
edit("Double Tongue", "l4>f1.cut 1o, l4>o1.p .35", 2, "Triangle 1/2T")
edit("Limestone Acid", "l4>f1.cut 1.1o, l4>o1.p .3", 1.9, "Triangle 1/4T")
edit("Rust Bell Lead", "l4>o1.p .4, l4>f1.cut -.8o", .8, "Triangle 1/4D")
edit("Cymbal Ghost", "l4>o1.p .35, l4>f1.cut .7o", 1.3, "Triangle 1/8D", env1__attack=.004)
edit("Transmission 9", "l4>f1.cut .9o", 1.3, "Triangle 1/8T", env1__attack=.002)
edit("Signal From Below", "l4>o1.f .35", 1, "Triangle 1/4T", env1__attack=.003)
edit("Neuro Gel Lead", "l4>f1.m .35, l4>o1.p .25", 1.1, "Triangle 1/8T", env1__attack=.004)
edit("Uncanny Valley", "l4>f1.m .35", 1.15, "Triangle 1/4D", env1__attack=.006)
edit("Executioner Lead", "l4>f1.cut 1o, l4>o1.p .35", 1.2, "Triangle 1/8D")
edit("Mandala Voice", "l4>f1.cut .5o", 1.1, "Triangle 1/8D", env1__attack=.003)
edit("Hex Sequence", "", 1, None, env1__attack=.003)
edit("Overtone Organ", "l4>o1.p .4, l4>o1.f .25", .6, "Triangle 1/8D")
edit("Every Third", "l4>o1.p .5, l4>f1.cut .9o", 1.4, "Triangle 1/4T")
edit("Broken Amp Riff", "l4>o1.p .55, l4>f1.cut 1.6o", 1.3, "Triangle 1/8D")
edit("Bit Graveyard", "l4>o1.p .4, l4>f1.cut .8o", 1.3, "Random 1/8")
edit("Splinter", "l4>o1.p .45, l4>f1.cut .8o", 1.6, "Triangle 1/8T")
edit("Red Line", "l4>f1.cut 1.3o", 1.3, "Triangle 1/4D")
edit("Organ Of Roots", "l4>o1.p .35", 1.2, "Triangle 1/8T")
edit("Torn Velvet", "l4>f1.cut .9o", 1.3, "Triangle 1/8D")
edit("Reverse Slap", "nr>f1.cut .5o", 1.1)
edit("Tritone Slap", "nr>f1.cut .5o", 1.1)
edit("Fuzz Bite", "nr>f1.cut .6o", 1.1)
# basses whose note was weaker than its dirt
for name, low in (("Moss Roller", .2), ("Wendigo Step", .14), ("Obsidian Edge", .24), ("Gravel Throat", .26), ("Nerve Root", .24), ("Reactor Core", .2), ("Cross Mod Imp", .16), ("Wavefold Beast", .16), ("Overload", .16)):
    p = OLD[name]["params"]
    p.update({"sub.octave": p.get("sub.octave", 0), "sub.level": min(1, round(p.get("sub.level", .5) + low, 3)), "osc1.level": round(p.get("osc1.level", .8) * (1 - low), 3)})


def apply(presets, is_old):
    """Keeps the new version of a rewritten sound, drops the retired ones and says where the others live."""
    last = {p["name"]: p for p in presets}                                      # a later sound of the same name replaces the earlier one
    kept = [p for p in presets if last[p["name"]] is p and p["name"] not in RETIRED]
    for p in kept:
        p["home"] = HOME.get(p["name"]) or DRAWER.get(p["home0"], p["home0"])
        if p["home"] in USE:
            p["tags"] = (USE[p["home"]] + [t for t in p["tags"] if t not in USE[p["home"]]])[:5]
    return kept
