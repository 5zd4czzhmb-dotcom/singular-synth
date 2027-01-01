"""Version 4: percussion and rhythmic sound design, without a single sample. These sounds live between the kick and the bass, so most of them have no lows,
end within a sixteenth and land slightly elsewhere on every hit."""
from compact import book
from dsl import seq, warp, trig

DRY, AIRY, ECHO = "rev .06 .8", "rev .12 1.2", "del 1/16D .2 .4 4000; rev .1 1.2"
HIT = dict(e1="0.0005 .07 0 .04", e2="0.0005 .03 0 .03", note=60, len=.9)


def S(pattern, **kw):
    return seq(pattern, **{"on": 1, "mode": "Key Held", "gate": .4, **kw})


N = book("Organic Percussion", **HIT)
N("Twig Under Foot", "organic snap dry", "Somebody is walking behind you. Dry, short, never twice the same twig.", o1="@Bark_Rub .6 p.6", noise="Pink .35 t.3", f1="BP12 2200 r.35 e.2", m="nr>f1.cut 1.2o, nr>o1.p .4, nr>o1.n .5", e1="0.0005 .035 0 .02", fx="sat .45 .5; "+DRY)
N("Mud Tom", "organic low wet", "A tom made of river mud, still full of water.", o1="Sine .75 f.2", noise="Brown .15", f1="LP24 900 r.4 e.25", v="pe9", e1="0.0008 .14 0 .07", m="nr>v.pe 5st, nr>f1.cut .4o", fx="sat .5 .8; eq 200 -4 1; "+DRY, note=45)
N("Gourd Shaker", "organic shaker airy", "Dry seeds in a small gourd; the velocity decides how far they travel.", noise="White .6 t.35", o1="Sine .0", f1="BP12 5200 r.3", e1=".004 .045 0 .03", m="nr>f1.cut .5o, vel>f1.cut .8o, nr>n.lv .15", fx="sat .3 .4; "+DRY, x={"osc1.on": 0})
N("Leaf Clap", "organic clap wide", "Four large leaves, not quite together.", noise="Pink .7 t.3 w.8", f1="BP12 1700 r.3", l1="Rev_Saw 78 x", e1="0.0005 .09 0 .05", e4="0.0005 .03 0 .01", m="l1>n.lv .5, nr>f1.cut .5o", fx="sat .4 .5; "+AIRY, x={"osc1.on": 0})
N("Seed Rattle", "organic rattle loose", "A pod with eleven seeds. Each hit throws them differently.", o1="@Seed_Pod .6 p.5", noise="White .2 t.5", f1="BP12 2800 r.4 e.1", l1="Random 48", m="l1>o1.lv .5, l1>f1.cut 1o, l1>n.lv .3", e1="0.0005 .1 0 .05", fx="sat .35 .4; "+DRY)

N = book("Biological Percussion", **HIT)
N("Knuckle Crack", "biological bone snap", "Ten of them, if you play a whole bar.", o1="@Scratched_Bone .7 p.5", o2="Triangle .4 o1", f1="BP12 1900 r.4 e.25", e1="0.0005 .03 0 .02", m="nr>f1.cut 1o, nr>o1.p .4", fx="sat .5 .4; "+DRY)
N("Eyelid", "biological wet tiny", "You can hear it blink.", o1="Sine .7 f.25", noise="White .12 t.4", f1="LP24 2600 r.65 e-.25", e1="0.0008 .04 0 .025", e3="0.0005 .02 0 .02", v="pe-10", m="nr>v.pe 6st, nr>f1.cut .8o", fx="sat .35 .6; "+DRY)
N("Heart Valve", "biological pulse low", "Opens with a thud, closes with a click.", o1="Sine .75 f.12", noise="Pink 0 t.4", f1="LP24 1100 r.3", v="pe8", e4=".055 .012 0 .01", e1="0.001 .1 0 .04", m="e4>n.lv .9, e4>f1.cut 2o", fx="sat .5 .8; "+DRY, note=41)
N("Joint Pop", "biological dry pop", "Pops out, pops back in, feels better.", o1="Sine .8", o2="@Cartilage .3 p.5 o1", f1="LP24 3000 r.2", v="pe18", e3="0.0005 .008 0 .01", e1="0.0005 .03 0 .02", m="nr>v.pe 10st, nr>o2.p .4", fx="sat .45 .5; "+DRY)
N("Tongue Click", "biological vocal click", "A mouth very close to the microphone.", o1="Sine .6", noise="White .3 t.3", f1="Formant 1300 r.7 m.6", e1="0.0005 .035 0 .02", e3="0.0005 .015 0 .01", v="pe7", m="nr>f1.m .5, nr>f1.cut .5o", fx="sat .45 .5; "+AIRY)

N = book("Metallic Percussion", **HIT)
N("Spoon On Skull", "metallic tuned short", "A kitchen instrument, in the wrong kitchen.", o1="Sine .7 pmo:.3 x3.7", o2="Sine .3 x5.43", f1="HP12 500", m="e2>o1.pm .3, nr>o1.ratio .05", fx="sat .35 .3; "+AIRY)
N("Bolt", "metallic dry hard", "Falls on a steel table and stays there.", o1="@Struck_Pipe .65 p.5", noise="White .1 t.6", f1="BP12 3200 r.35 e.1", e1="0.0005 .04 0 .025", m="nr>o1.p .4, nr>f1.cut .6o", fx="dist hard .25 .4 10000; "+DRY)
N("Ride Of The Dead", "metallic cymbal tight", "A ride cymbal reduced to its edge.", o1="@Cracked_Cymbal .55 p.5 o1", o2="Square .25 ring1:.8 x7.3", f1="HP24 3800 r.15", e1="0.0005 .11 0 .06", m="nr>o1.p .3, vel>f1.cut -.4o", fx="sat .3 .3; "+AIRY)
N("Closed Hat Insect", "metallic hat tight", "A closed hat with six legs.", o1="@Stridulation .7 p.6 o2", noise="White .2 t.7", f1="BP12 6800 r.45", e1="0.0005 .022 0 .012", m="nr>f1.cut .3o, nr>o1.p .4, nr>n.lv .12", fx="sat .3 .2; "+DRY)
N("Open Hat Steam", "metallic hat hissing", "Pressure let out between two kicks.", o1="@Steel_Rain .45 p.5 o2", noise="White .45 t.6", f1="HP24 5200 r.25", e1=".001 .14 0 .05", m="nr>f1.cut .3o, e2>o1.p .3", fx="sat .3 .2; "+DRY)
N("Anvil Ant", "metallic tiny tuned", "The smallest blacksmith of the forest.", o1="@Anvil .65 p.5 o1", f1="BP12 3600 r.45 k.5", e1="0.0005 .055 0 .04", m="nr>o1.n .7, nr>f1.cut .5o", fx="sat .3 .3; "+ECHO)

N = book("Wooden Percussion", **HIT)
N("Dry Block", "wooden block tuned", "A block of dead wood: tuned, hard, done.", o1="Sine .8", o2="Triangle .3 x2.76", f1="BP12 1400 r.3 k.5", v="pe5", e1="0.0005 .04 0 .025", m="nr>f1.cut .3o, vel>o2.lv .2", fx="sat .5 .4; "+DRY)
N("Claves Of The Hanged", "wooden claves dark", "Two branches that used to be one.", o1="Sine .75 o1", o2="@Hollow_Trunk .4 p.4", f1="BP12 2100 r.35 k.4", e1="0.0005 .05 0 .03", m="nr>o2.p .3", fx="sat .45 .5; "+AIRY)
N("Empty Tree", "wooden hollow low", "Nobody lives in this tree. Nobody answers either.", o1="@Hollow_Trunk .8 p.25", noise="Brown .15", f1="LP24 1100 r.45 e.25", e1="0.0006 .09 0 .05", v="pe4", m="nr>f1.cut .4o, nr>o1.p .15", fx="sat .5 .7; "+DRY, note=48)
N("Loose Floorboard", "wooden creak strange", "Creaks up when you step on it, down when you leave.", o1="@Bark_Rub .7 p.4", f1="BP12 1500 r.5", e3="0.0005 .07 0 .03", l1="Triangle 1/32T", m="e3>v.pitch -7st, l1>o1.lv .4, nr>o1.p .4, nr>f1.cut .6o", e1=".002 .1 0 .03", fx="sat .5 .6; "+AIRY, note=53)
N("Xylophone Ribs", "wooden bone tuned", "Play a scale on something that was alive.", o1="Sine .75 pmo:.08 x4", o2="@Bone_Flute .3 p.4 o1", f1="LP12 5500", e1="0.0005 .1 0 .07", m="e2>o1.pm .25, nr>o1.n .4", fx="sat .4 .5; "+ECHO)

N = book("Dark Percussion", **HIT)
N("Coffin Lid", "dark snare short", "A snare made of a lid, a nail and bad timing.", o1="Sine .55", noise="White .55 t.1", f1="BP12 1500 r.25 d.4", v="pe10", e1="0.0005 .08 0 .04", m="nr>f1.cut .3o, vel>f1.dr .3", fx="dist hard .3 .5 8500; "+AIRY, note=52)
N("Low Verdict", "dark tom heavy", "A floor tom for a court that never acquits.", o1="Sine .8", o2="@Ritual_Drum .35 p.4", f1="LP24 1000 r.2 e.2 d.3", v="pe12", e1="0.0006 .17 0 .08", m="nr>o2.p .3", fx="dist tube .35 .6 5000; eq 180 -3 1; "+DRY, note=40)
N("Rim Of The Well", "dark rim echo", "You drop a stone. You never hear the bottom.", o1="Triangle .7", o2="Sine .4 x1.7", f1="BP12 1700 r.4", e1="0.0005 .03 0 .02", v="pe6", m="nr>f1.cut .4o", fx="sat .45 .4; del 1/8D .28 .5 2200; rev .16 2", note=62)
N("Crow Clap", "dark clap distorted", "Applause from the branches.", noise="White .7 w.5", f1="BP24 1300 r.35 d.5", l1="Rev_Saw 70 x", e1="0.0005 .1 0 .04", m="l1>n.lv .5, nr>f1.cut .4o", fx="dist asym .35 .6 8000; "+AIRY, x={"osc1.on": 0})
N("Shovel", "dark noise gritty", "Once into the ground, once onto the lid.", o1="@Grave_Soil .5 p.5", noise="Digital .35", f1="BP12 1800 r.25 e.15", e1=".003 .075 0 .04", m="nr>f1.cut .6o, nr>o1.p .4", fx="dist bark .3 .5 7500; "+DRY)

N = book("Glitch Percussion", **HIT)
N("Bad Sector", "glitch digital click", "Your drive is fine. It is a feature.", o1="@Data_Leak .6 p.5", noise="Digital .25", f1="BP12 2600 r.3", e1="0.0005 .035 0 .02", v="sh64 hs0", m="sh>f1.cut 1.3o, nr>o1.p .6, sh>o1.p .3, nr>o1.n .7", fx="crush 6 11000 .5; "+DRY)
N("Zipper Tick", "glitch falling fast", "Twelve ticks in a tenth of a second.", o1="Square .6 o1", f1="BP12 3000 r.4", l1="Rev_Saw 76 x", e3="0.0005 .07 0 .03", e1="0.0005 .08 0 .03", m="l1>o1.lv .5, e3>f1.cut 1.5o, e3>l1.rate .15, nr>f1.cut .6o", fx="sat .35 .3; "+DRY)
N("Dropped Frame", "glitch crushed snare", "A snare with half of its samples missing.", o1="Sine .6", noise="White .7", f1="BP12 1500 r.1", v="pe9 lv1", e1="0.0005 .1 0 .04", m="nr>f1.cut .5o, nr>x.crush.rate .2", fx="crush 6 9000 .6 .2; "+DRY, note=53)
N("Modem Teeth", "glitch fm chattering", "Forty bits of an old conversation.", o1="Sine .7 pm2:.5", o2="Sine 0 x3.1", f1="BP12 2400 r.25", v="sh78 hs0", m="sh>o2.ratio .3, sh>o1.pm .3, nr>o1.n .6", e1="0.0005 .07 0 .03", fx="sat .35 .3; "+ECHO)
N("Static Snare", "glitch electric snappy", "Discharge. Keep your hands off the microphone.", o1="@Static_Bloom .5 p.6", noise="White .45 t.3", f1="BP12 2000 r.3 e.2 d.4", v="pe8", e1="0.0005 .06 0 .03", m="nr>o1.p .4", fx="dist hard .3 .5 9500; "+DRY, note=54)

N = book("Short Impacts", **{**HIT, "note": 45}, v="pe14")
N("Meteor Pebble", "impact short punchy", "A large event, seen from very far away: hit, no tail.", o1="Sine .7", noise="White .3 t-.1", f1="LP24 2400 r.2 e.25 d.4", e1="0.0005 .13 0 .06", m="nr>f1.cut .4o", fx="dist tube .4 .6 7000; "+DRY)
N("Door Slam Dimension", "impact short dark", "Somewhere a door closes that has never been open.", o1="Sine .7", o2="@Deep_Cavern .4 p.4", noise="Brown .4", f1="LP24 1500 r.15 e.2", e1="0.0005 .16 0 .07", fx="dist soft .4 .6 6000; "+AIRY)
N("Ricochet", "impact metallic bending", "Hits the steel and leaves upwards.", o1="Sine .65 pmo:.4 x2.7", noise="White .2 t.4", f1="BP12 2200 r.35", e3="0.0005 .12 0 .06", v="pe0", m="e3>v.pitch -12st, e2>o1.pm .3, nr>o1.n .6", e1="0.0005 .14 0 .05", fx="sat .4 .3; "+ECHO, note=64)
N("Fist In Moss", "impact soft organic", "All the force, none of the noise.", o1="Sine .6 f.1", o2="@Muscle_Fibre .5 p.4", noise="Pink .2 t-.2", f1="LP24 900 r.2 e.2", e1="0.0008 .11 0 .05", fx="sat .55 .9; "+DRY)
N("Plate Crash Mini", "impact metallic bright", "A cymbal for people who have neighbours.", o1="@Cracked_Cymbal .5 p.45 o1", noise="White .3 t.3", f1="HP12 900", v="pe0", e1="0.0005 .2 0 .1", m="nr>o1.p .3, nr>o1.n .4", fx="dist soft .3 .5 9500; "+AIRY, note=57)

N = book("Clicks & Ticks", **HIT)
N("Needle Tick", "click tiny precise", "One sample of truth and five of decay.", o1="Sine .8 o3", f1="HP12 1500", e1="0.0005 .008 0 .006", m="nr>o1.n .8, nr>v.pitch 4st", fx="sat .5 .2; "+DRY)
N("Clockwork Beetle", "tick insect mechanical", "Winds itself up with its back legs.", o1="@Beetle_Click .75 p.4", f1="BP12 3200 r.4", e1="0.0005 .02 0 .015", m="nr>o1.p .5, nr>f1.cut .7o, nr>o1.n .7", fx="sat .45 .3; "+DRY)
N("Water Tick", "tick liquid round", "A drop, close to your ear.", o1="Sine .8", f1="LP12 6000", e3="0.0005 .02 0 .01", v="pe-14", e1="0.0005 .03 0 .02", m="nr>v.pe 8st, nr>o1.n .7", fx="sat .35 .5; "+ECHO, note=76)
N("Psychedelic Pin", "click psychedelic stereo", "Falls left, lands right.", o1="Sine .75 o2 pmo:.3 x2.3", f1="HP12 900", e1="0.0005 .018 0 .012", l1="Random 30", m="l1>o1.n .8, nr>o1.ratio .2", fx="sat .4 .2; del .037 .3 .55 7000; "+DRY)
N("Relay", "click electric dry", "A switch in a machine you cannot see.", o1="Square .6 o2", noise="White .2 t.6", f1="BP12 3800 r.3", e1="0.0005 .01 0 .008", e4=".022 .004 0 .004", m="e4>o1.lv .7, nr>f1.cut .5o", fx="sat .5 .2; "+DRY)
N("Dust On Vinyl", "click random crackling", "Held key: a crackle that never repeats. Short key: one speck.", o1="@Dust_Layer .5 p.6 o1", noise="White .15 t.5", f1="BP12 2800 r.3", e1="0.0005 .2 .8 .03", v="sh40 hs0", l1="Random 27", m="l1>v.lv .48, sh>o1.p .5, sh>f1.cut 1o, sh>o1.n .8", fx="sat .4 .3; "+DRY)

RUN = dict(e1="0.0005 .055 0 .03", e2="0.0005 .025 0 .02", v="mono", note=57, len=3.2)
N = book("Pulsations", **{**RUN, "e1": "0.002 .2 .9 .06", "len": 2.6})
N("Sub Woofer Lung", "pulsation low breathing", "A low pulse that bows to the kick on every beat.", o1="Triangle .7 f.2", f1="LP24 420 r.35", l1="Saw 1/4 x", l2="Sine 1/1", m="l1>v.lv .48, l2>f1.cut .8o, l2>o1.f .15", fx="sat .45 .8; "+DRY, note=41)
N("Power Station", "pulsation electric humming", "The transformer hums in sixteenths because you asked it to.", o1="@Hot_Wire .62 p.35", o2="Saw .35 o-1", f1="BP12 900 r.4", l1="Rev_Saw 1/16 x", l2="Triangle 1/2", m="l1>v.lv .48, l2>o1.p .45, l2>f1.cut .8o", fx="sat .4 .4; "+DRY, note=45)
N("Jellyfish Engine", "pulsation liquid soft", "Opens and closes, opens and closes, arrives.", o1="@Liquid_Phase .7 p.3", f1="LP24 700 r.6", l1="Triangle 1/8 x", l2="Triangle 2/1", m="l1>f1.cut 1.5o, l1>v.lv .3, l2>o1.p .5", fx="sat .35 .7; "+ECHO, note=50)
N("Quasar", "pulsation triplet alien", "Blinks at exactly the wrong speed for a star.", o1="@Cold_Signal .65 p.3", o2="Sine .3 pmo:.2 x3", f1="BP12 1600 r.4", l1="Rev_Saw 1/16T x", l2="Triangle 1/1", m="l1>v.lv .48, l2>f1.cut 1.2o, l2>o1.p .4, l2>o2.ratio .1", fx="sat .35 .3; "+ECHO)

N = book("Synthetic Rhythms", **RUN)
N("Forest Floor Kit", "rhythm organic busy", "Knocks, ticks and dust from one patch. Hold a low key for wood, a high one for insects.", o1="@Seed_Pod .6 p.4", noise="Pink .25 t.3", f1="BP12 1500 r.4 k.4 e.2", v="mono sh1/16 hs0", m="sh>f1.cut 1.8o, sh>o1.p .5, sh>n.lv .25, sh>o1.n .4", fx="sat .45 .5; "+DRY, seq=S("0 . 12 0 . 0 7 . 0 12 . 0 . 7 0 12", vel=[1, 0, .6, .8], chance=.85, ratchet=.15))
N("Shaker Automaton", "rhythm shaker steady", "Sixteenths with a human wrist, made by a machine.", noise="White .6 t.45", f1="BP12 5500 r.25", e1=".003 .035 0 .02", m="vel>f1.cut 1o, nr>f1.cut .3o, nr>n.lv .1", fx="sat .3 .3; "+DRY, x={"osc1.on": 0}, seq=S("0 0 0 0", vel=[.6, .45, 1, .5], swing=.08))
N("Bone Kit Shuffle", "rhythm bones swinging", "The skeleton brought its own drums.", o1="@Scratched_Bone .65 p.5", o2="Sine .4 pmo:.2 x2.6", f1="BP12 1700 r.4 e.15", v="mono sh1/16 hs0", m="sh>f1.cut 1.2o, sh>o2.ratio .12, nr>o1.p .4", fx="sat .5 .4; "+DRY, seq=S("0 . 0 5 . 0 . 12 0 . 7 0 . 0 12 .", swing=.15, vel=[1, 0, .6, .75], ratchet=.2))
N("Tribal Circuit", "rhythm tribal tuned", "Hand drums drawn by somebody who only knew voltages.", o1="Sine .75 pmo:.12 x1.8", f1="LP24 2200 r.25 e.15", v="mono pe8", e1="0.0005 .1 0 .04", m="e2>o1.pm .35, vel>v.pe 5st, nr>o1.ratio .05", fx="sat .5 .6; "+DRY, seq=S("0 . 0 7 0 . 5 0 . 0 7 . 3 0 12 .", vel=[1, 0, .55, .8], wander=.2), note=45)
N("Nervous Hats", "rhythm hats fast", "Hats in thirty-seconds that breathe in and out.", o1="@Stridulation .4 p.6 o2", noise="White .4 t.6", f1="HP24 5800 r.2", e1="0.0005 .02 0 .012", l1="Triangle 1/2", m="l1>f1.cut -.4o, nr>n.lv .1, nr>o1.p .4", fx="sat .3 .2; "+DRY, seq=S("0 0 0 0 . 0 0 0 0 . 0 0 0 0 0 .", div="1/32", vel=[1, .5, .7, .5]))

N = book("Machine Sounds", **{**RUN, "e1": "0.001 .15 .6 .05", "len": 2.6}) 
N("Conveyor Belt", "machine looping mechanical", "Carries something heavy past you, twice per bar.", o1="@Folded_Steel .55 p.3", noise="Pink .15", f1="BP12 1100 r.35", l1="Saw 1/2", l2="Square 1/16 s.1", m="l1>o1.p .6, l1>f1.cut 1o, l2>v.lv .35", fx="dist tube .3 .5 7000; "+DRY, note=45)
N("Servo", "machine robotic short", "A joint moves, stops, corrects itself.", o1="Saw .6", o2="Square .35 s7", f1="BP12 1600 r.5", v="mono sh1/8 hs.25", m="sh>v.pitch 10st, sh>f1.cut .8o", l1="Rev_Saw 1/8 x", fx="sat .4 .3; "+DRY, e1="0.002 .1 .5 .04")
N("Hydraulic Lung", "machine breathing heavy", "Pssh. Clank. Pssh.", noise="Pink .6 t.1", o1="@Anvil .0 p.4", f1="BP12 1300 r.35", l1="Rev_Saw 1/4 x", e4="0.0005 .05 0 .03", l2="Custom 1/2 s.01", shape={2: [-1, -1, -1, -1, 1, -1, -1, -1]}, m="l1>n.lv .6, l1>f1.cut 1.2o, l2>o1.lv .6", fx="sat .45 .5; "+AIRY, note=50, x={"osc1.level": .3})
N("Sewing Machine Of Doom", "machine fast stitching", "Stitches the bar together with thirty-two holes.", o1="@Struck_Pipe .6 p.4", noise="White .2 t.5", f1="BP12 2300 r.4", l1="Rev_Saw 1/32 x", l2="Triangle 1/1", m="l1>v.lv .48, l2>f1.cut .8o, l2>o1.p .4", fx="sat .45 .3; "+DRY)
N("Reactor Tick", "machine fm pulsing", "As long as it ticks, we are fine.", o1="Sine .7 pm2:.3", o2="Sine 0 x2.9", f1="BP12 1500 r.3", l1="Rev_Saw 1/8D x", l2="Triangle 1/2", m="l1>v.lv .48, l1>o1.pm .4, l2>o2.ratio .15", fx="sat .4 .4; "+ECHO)

N = book("Creature Sounds", **{**HIT, "len": 1.4}, v="mono dr.1")
N("Tree Goblin Laugh", "creature vocal rhythmic", "Ha. Ha-ha. He saw you trip over the root.", o1="Saw .65", f1="Formant 1200 r.65 m.5", l1="Rev_Saw 1/16 x", e1="0.002 .4 .2 .08", e3="0.0005 .3 0 .1", m="l1>v.lv .48, e3>v.pitch 7st, l1>f1.m .4, nr>f1.m .25", fx="dist bark .25 .5 8000; "+AIRY, note=50)
N("Swamp Burp", "creature wet low", "The swamp has eaten well.", o1="@Toad_Choir .7 p.35", f1="Formant 500 r.55 m.6", l1="Triangle 29", e1=".006 .22 0 .07", e3=".05 .12 0 .05", m="l1>o1.lv .4, e3>f1.m -.5, e3>v.pitch 4st, nr>v.pitch 2st", fx="sat .5 .8; "+AIRY, note=38)
N("Night Shriek", "creature scream short", "It was only an owl. Owls do not have hands.", o1="Saw .6 fm2:.25", o2="Sine 0 x1.5", f1="BP24 1700 r.5 d.5", e1=".004 .22 0 .06", e3=".04 .14 0 .05", m="e3>v.pitch 9st, e3>o1.fm .25, nr>o2.ratio .05", fx="dist asym .35 .6 9000; del 1/8D .25 .45 2800; rev .16 2.2", note=62)
N("Larva Chatter", "creature insect chewing", "Young ones. Hungry ones.", o1="@Larva_Chew .7 p.5", f1="BP12 2000 r.45", l1="Random 34", e1="0.002 .3 .3 .06", m="l1>o1.lv .5, l1>f1.cut 1.2o, l1>o1.n .5, nr>o1.p .4", fx="sat .45 .5; "+DRY)
N("Hiss Of The Green One", "creature snake airy", "Two metres, maybe three. Do not move.", noise="White .55 t.2", o1="@Serpent_Coil .25 p.5", f1="BP12 3200 r.45", l1="Triangle 1/16T", e1=".03 .3 .2 .1", e3=".06 .25 0 .1", m="e3>f1.cut .9o, l1>n.lv .25, l1>f1.cut .3o", fx="sat .35 .4; "+AIRY)
N("Something Small And Fast", "creature scurrying stereo", "From the left wall to the right wall in one beat.", o1="@Centipede .65 p.4", f1="BP12 2400 r.45", l1="Square 1/32 s.1", l2="Saw 1/2 x", e1="0.001 .35 0 .06", m="l1>o1.lv .48, l2>o1.n 1, l2>f1.cut .9o, l1>o1.p .3", fx="sat .4 .4; "+DRY)

N = book("Rhythmic Fillers", **RUN)
N("Between Kick And Bass", "filler ghost subtle", "Ghost notes on the second and fourth sixteenth. You miss it when it stops.", o1="@Hollow_Trunk .6 p.35", noise="Pink .15 t.2", f1="BP12 1600 r.35 e.15", m="nr>f1.cut .8o, nr>o1.p .35, nr>o1.n .5", fx="sat .4 .5; "+DRY, seq=S(". 0 . 0 . 0 . 7 . 0 . 0 . 3 . 12", vel=[0, .6, 0, .9], chance=.92))
N("Offbeat Steam", "filler hat offbeat", "The eighth note between two kicks, blown through a pipe.", noise="White .55 t.35", o1="@Steel_Rain .25 p.5 o2", f1="HP12 3000 r.3", e1=".004 .1 0 .03", m="nr>f1.cut .4o, vel>f1.cut .4o", fx="sat .3 .3; "+DRY, seq=S(". . 0 . . . 0 . . . 0 . . . 0 0", vel=[1, 1, 1, .6], gate=.9))
N("Talkative Roots", "filler vocal glitchy", "Comments on your bassline under its breath.", o1="@Larynx .65 p.4", f1="Formant 1300 r.6 m.4", v="mono sh1/16 hs0", m="sh>f1.m .5, sh>v.pitch 4st, nr>o1.n .5", fx="sat .45 .6; "+ECHO, seq=S(". . 0 . . 7 . . . 0 . 0 . . 12 .", vel=[.9, .6, .8], chance=.75, ratchet=.3, cycle="2 Passes"), note=50)
N("Spark Filler", "filler fm bright random", "Sparks fall into the holes you leave.", o1="Sine .7 pm2:.3", o2="Sine 0 x3.7", f1="HP12 700", m="e2>o1.pm .4, nr>o2.ratio .2, nr>o1.n .8", fx="sat .35 .3; "+ECHO, seq=S(". 0 . . 12 . . 7 . . 0 . . 15 . 0", vel=[.9, .6], chance=.7, jump=.35, ratchet=.2, cycle="1 Pass"))
N("Drip Logic Filler", "filler liquid triplet", "Three drips against four beats.", o1="Sine .75", f1="LP24 2600 r.5", v="mono pe-9", m="nr>v.pe 8st, nr>o1.n .7, nr>f1.cut .7o", e1="0.0005 .04 0 .025", f2="HP12 300", fx="sat .35 .5; "+ECHO, seq=S(". 0 . . 7 . 0 . . 12 . 3", div="1/16T", vel=[.9, .6, .75], chance=.85), note=67)
