"""Version 4: stabs, plucks, chords and short synths. Each attack is drawn on purpose; tails end early or are low in the mix, so that two bars of them do not turn to fog."""
from compact import book
from dsl import seq, warp, trig

SLAP, TAIL, DRY = "del 1/16D .16 .35 3500; rev .1 1.3", "del 1/8D .24 .48 2800; rev .14 2", "rev .08 1"
STAB = dict(e1="0.0008 .2 0 .1", e2="0.0005 .12 0 .08", note=45, len=1.3)

N = book("Psychedelic Stabs", **STAB)
N("Kaleido Punch", "stab psychedelic bright", "A fist through a kaleidoscope: the colours arrive after the impact.", o1="@Kaleidoscope .72 p.3", o2="Saw .4 s7", f1="LP24 1100 r.4 e.35", e4="0.002 .16 0 .1", m="e4>o1.p .5, nr>o1.p .15", fx="sat .35 .5; pha .35 .3; "+TAIL)
N("Wormhole Jab", "stab psychedelic falling", "Falls into the note from the wrong side.", o1="@Wormhole .7 p.35", o2="Saw .4", f1="LP24 1400 r.45 e.3", e3="0.0005 .06 0 .05", v="pe-9", m="e3>o1.p .4, vel>v.pe -5st", fx="dist soft .3 .5 8500; "+SLAP)
N("Third Eye Slap", "stab psychedelic resonant", "Opens your forehead for a sixteenth.", o1="@Third_Eye .7 p.4", o2="Square .3 s12", f1="LP24 800 r.68 e.35", l1="Triangle 1/16T x", m="l1>f1.cut .7o, nr>f1.cut .5o", fx="sat .35 .5; "+TAIL)
N("Warped Brass Ghost", "stab psychedelic wide", "What a brass section leaves behind when it walks through a wall.", o1="@Warped_Mirror .6 p.3 u3 d12 w.6", o2="Saw .45 o-1", f1="LP24 900 r.35 e.38", e2="0.008 .14 0 .08", m="e2>o1.p .35", fx="sat .4 .6; "+TAIL)
N("Hypno Clap Back", "stab psychedelic rhythmic", "One hit that answers itself three times, each time lower.", o1="Saw .7", o2="@Ego_Drift .4 p.4", f1="BP24 1200 r.45 e.25 d.3", l1="Rev_Saw 1/16 x", e1="0.0008 .3 0 .15", e3="0.0005 .3 0 .2 .3", m="l1>v.lv .45, e3>f1.cut 1o", fx="sat .4 .4; "+SLAP)

N = book("Dark Stabs", **STAB)
N("Judgement", "stab dark heavy", "Two low notes a tritone apart. Case closed.", o1="Saw .65", o2="Saw .55 s6", o3="Square .3 o-1", f1="LP24 620 r.35 e.4 d.5", fx="dist tube .4 .6 7000; "+DRY)
N("Crypt Door Stab", "stab dark woody", "Wood, iron, dust.", o1="@Catacomb .7 p.4", o2="Saw .4 c9", f1="LP24 900 r.3 e.3 d.3", e1="0.0008 .15 0 .08", noise="Brown 0", e4="0.0005 .03 0 .02", m="e4>n.lv .6, nr>o1.p .2", fx="dist bark .3 .5 6000; "+SLAP)
N("Black Chorale Hit", "stab dark vocal", "A choir that only knows one syllable, and it is not a friendly one.", o1="@Pale_Fear .6 p.4 u2 d9", o2="Saw .5 s3", o3="Saw .4 s8", f1="Formant 800 r.4 m.3 x.7", m="e2>f1.m .45", fx="sat .4 .5; "+TAIL)
N("Guillotine", "stab dark sharp", "Short. Very short.", o1="Saw .7", o2="@Saw_Blade .4 p.5", f1="LP24 1600 r.3 e.35 d.5", e1="0.0005 .07 0 .03", e2="0.0005 .04 0 .03", fx="dist hard .4 .6 9000; "+DRY)
N("Widow's Knock", "stab dark hollow", "Three knocks are politeness. This is the fourth.", o1="Square .7", o2="Sine .4 s19", f1="Comb+ 220 r.55 k1 m.4 x.5", f2="LP24 1200 r.3 e.3", e1="0.0006 .13 0 .07", fx="sat .45 .6; "+SLAP)

N = book("Organic Stabs", **STAB)
N("Wet Slap", "stab organic fleshy", "A wet hand on a big animal. The animal did not move.", o1="@Muscle_Fibre .72 p.4", o2="Saw .3", f1="LP24 700 r.6 e.38", e1="0.0006 .11 0 .06", v="pe6", m="nr>o1.p .2, nr>f1.cut .4o", fx="sat .5 .8; "+DRY)
N("Root Snap", "stab organic woody", "A root under tension finally lets go.", o1="@Gut_String .7 p.5", o2="@Hollow_Trunk .45 p.3", f1="LP24 1500 r.35 e.3", e1="0.0005 .12 0 .07", e3="0.0005 .025 0 .02", v="pe9", m="nr>o1.p .25", fx="sat .45 .6; "+SLAP)
N("Bark Shot", "stab organic vocal", "Somewhere between a dog and a tree, both angry.", o1="@Root_Throat .65 p.45", o2="Saw .45", f1="Formant 750 r.6 m.2", e1="0.0008 .13 0 .06", m="e2>f1.m .6, nr>f1.m .15", fx="dist bark .35 .5 7000; "+DRY)
N("Spore Burst", "stab organic airy", "The cap opens and the whole clearing sneezes.", o1="@Spore .65 p.4", noise="Pink .15 t.2", f1="BP12 1100 r.3 e.3", e1="0.0008 .16 0 .1", m="nr>o1.p .3, e2>n.lv .2", fx="sat .35 .6; "+TAIL)

N = book("Metallic Stabs", **STAB)
N("Girder", "stab metallic heavy", "Dropped from the third floor, and tuned.", o1="@Folded_Steel .65 p.4", o2="Sine .4 pmo:.3 x1.41", f1="LP24 2000 r.25 e.25", e1="0.0006 .26 0 .14", m="e2>o1.p .35, e2>o2.pm .3", fx="dist tube .3 .5 8000; "+TAIL)
N("Spring Loaded", "stab metallic bouncing", "A spring, a lid, a surprise.", o1="@Copper_Coil .7 p.3", o2="Saw .3", f1="Comb+ 330 r.7 k1 m.5 x.5", f2="LP24 2800 r.25 e.2", l1="Rev_Saw 1/32 x", m="l1>v.lv .3, e2>f1.cut .7o", fx="sat .35 .4; "+SLAP)
N("Bell Without Church", "stab metallic fm dark", "Rings once, and nobody comes.", o1="Sine .72 pm2:.3", o2="Sine 0 x3.14", o3="Saw .25 o-1", f1="LP24 3000 r.2 e.15", e1="0.0006 .32 0 .2", m="e2>o1.pm .35, nr>o2.ratio .05", fx="sat .35 .5; "+TAIL)
N("Cutter", "stab metallic sharp", "Sheet metal, clean edge, no gloves.", o1="@Saw_Blade .68 p.4", o2="Square .3 s7", f1="HP12 200", f2="LP24 2600 r.35 e.25", e1="0.0005 .09 0 .05", m="nr>o1.p .25", fx="dist hard .3 .45 9500; "+DRY)

N = book("Acid Stabs", **STAB, v="ac.8")
N("One Drop Of Acid", "stab acid squelch", "One drop, one hole in the table.", o1="Saw .75", f1="Acid 480 r.72 e.42 d.3", m="nr>f1.cut .6o", fx="dist tube .35 .6 9000; "+SLAP)
N("Battery Slap", "stab acid hard", "Leaking batteries make the best percussion.", o1="@Battery_Acid .72 p.4", o2="Square .3 o-1", f1="Acid 900 r.7 e.38 d.5", e1="0.0005 .14 0 .06", l1="Rev_Saw 1/32 x", m="l1>v.lv .35, l1>f1.cut .8o", fx="dist asym .4 .6 8500; "+DRY)
N("Sour Chord", "stab acid chord", "Three saws and one lemon.", o1="Saw .55", o2="Saw .5 s3", o3="Saw .5 s10", f1="Acid 560 r.62 e.4 d.25", m="nr>f1.cut .4o", fx="dist soft .3 .5 9000; "+TAIL)
N("Reverse Lemon", "stab acid upward strange", "The squelch goes up, as if somebody put the drop back in the bottle.", o1="Square .7", f1="Acid 500 r.7 e.1", e4=".07 .05 0 .04", e1="0.0008 .15 0 .05", m="e4>f1.cut 2.4o", fx="dist tube .35 .55 9000; "+SLAP)

PLUCK = dict(e1="0.0006 .2 0 .13", e2="0.0005 .08 0 .07", note=57, len=1.3)
N = book("FM Plucks", **PLUCK)
N("Quartz Spit", "pluck fm sharp", "A bright bite, five milliseconds of it, over a dark drop.", o1="Sine .78 pm2:.1", o2="Sine 0 x7", o3="Sine .3 o-1", f1="LP12 7000", e2="0.0005 .025 0 .02", m="e2>o1.pm .45, nr>o2.ratio .05", fx="sat .3 .4; "+TAIL)
N("Kalimba From Hell", "pluck fm woody dark", "The thumb piano of somebody with too many thumbs.", o1="Sine .78 pmo:.1 x5.4", o2="@Hollow_Trunk .3 p.3", f1="LP24 3000 r.15 e.1", e1="0.0006 .26 0 .2", m="e2>o1.pm .3, nr>o1.ratio .03, vel>o1.pm .15", fx="sat .4 .6; "+TAIL)
N("Atom Flick", "pluck fm tiny percussive", "Flick an atom with your fingernail. It rings a fifth too high.", o1="Sine .75 pm2:.15", o2="Sine 0 x1.5", f1="LP12 6500", e1="0.0005 .09 0 .05", e2="0.0005 .03 0 .03", m="e2>o1.pm .45, nr>o1.n .5", fx="sat .3 .3; "+SLAP, note=64)
N("Growl Seed", "pluck fm growling low", "Plant it low, harvest it dirty.", o1="Sine .75 fm2:.35", o2="Sine 0 x1", f1="LP24 1800 r.3 e.2", m="e2>o1.fm .35, vel>o1.fm .15", fx="dist tube .3 .5 7500; "+SLAP, note=45)

N = book("Liquid Plucks", **PLUCK)
N("Dew On A Wire", "pluck liquid clean", "Slides down the wire and lets go.", o1="Triangle .78 f.1", f1="LP24 700 r.72 e.35 k.4", m="nr>f1.cut .6o", v="pe-2", fx="sat .3 .5; "+TAIL)
N("Blob", "pluck liquid rubber", "It has a nucleus and a bad sense of direction.", o1="@Rubber_Band .78 p.25", f1="LP24 420 r.66 e.35 k.4", e2="0.003 .07 0 .05", v="pe4", m="nr>f1.cut .5o, nr>v.pe 4st", fx="sat .4 .7; "+SLAP, note=50)
N("Bubble Chamber", "pluck liquid rising", "Physics, but wet: each particle goes up.", o1="Sine .78 f.15", f1="LP24 1400 r.6 k.5", e3="0.0005 .09 0 .05 .3", m="e3>v.pitch -9st, nr>f1.cut .8o, nr>o1.n .5", e1="0.001 .12 0 .05", fx="sat .3 .5; "+TAIL, note=64)
N("Syrup String", "pluck liquid thick", "A string tuned in honey.", o1="@Resin_Drip .7 p.35", o2="Saw .3 c7", f1="LP24 650 r.6 e.3 k.3", m="e2>o1.p .3, nr>f1.cut .4o", fx="sat .4 .8; "+TAIL, note=50)

N = book("Wooden Plucks", **PLUCK)
N("Termite Koto", "pluck wooden buzzing", "A koto with inhabitants.", o1="@Gut_String .65 p.45", o2="@Bark_Rub .35 p.5", f1="Comb+ 220 r.72 k1 m.35 x.45", f2="LP24 2600 r.15 e.25", l1="Triangle 43", m="l1>o2.lv .3, nr>o1.p .2", fx="sat .4 .6; "+TAIL)
N("Hollow Log Talk", "pluck wooden vocal", "The log says 'oh'. It has always said 'oh'.", o1="@Hollow_Trunk .8 p.3", f1="Formant 700 r.5 m.5 x.7", e1="0.0006 .15 0 .08", m="e2>f1.m -.4, nr>f1.m .15", fx="sat .45 .7; "+SLAP, note=50)
N("Acorn Rain", "pluck wooden small random", "From forty metres, on a tin roof, in tune.", o1="@Seed_Pod .75 p.35", o2="Triangle .3 o1", f1="BP12 1600 r.35 k.4 e.2", e1="0.0005 .07 0 .05", m="nr>o1.p .4, nr>f1.cut .7o, nr>o1.n .6", fx="sat .35 .5; "+TAIL, note=62)
N("Splinter Harp", "pluck wooden sharp", "Every string leaves something in your finger.", o1="@Splinter .6 p.3", o2="@Hollow_Reed .4 p.4", f1="LP24 2000 r.3 e.3", e1="0.0005 .17 0 .1", m="e2>o1.p .3, nr>o1.p .15", fx="sat .4 .4; "+SLAP)

N = book("Distorted Plucks", **PLUCK)
N("Torn String", "pluck distorted dirty", "It broke last week and it still plays.", o1="@Torn_Speaker .68 p.3", o2="Saw .4", f1="LP24 1000 r.4 e.35 d.5", fx="dist tube .45 .65 7500; "+SLAP, note=45)
N("Hornet Pick", "pluck distorted buzzing", "Picked with a hornet. The hornet objects.", o1="Saw .65", o2="@Wasp_Nest .45 p.4", f1="BP24 1400 r.35 e.25 d.5", e1="0.0005 .12 0 .06", m="nr>o2.p .35", fx="dist asym .4 .6 9000; "+SLAP)
N("Fold And Flick", "pluck distorted folded", "Folded eight times, flicked once.", o1="Triangle .7 f.3", f1="LP24 3200 r.3 e.15", m="e2>o1.f .55, vel>o1.f .2", e1="0.0005 .14 0 .07", fx="dist fold .25 .5 8500; "+SLAP, note=50)
N("Concrete Banjo", "pluck distorted short punchy", "Do not play it near children or musicologists.", o1="Saw .65", o2="Pulse .4 v.2 s12", f1="LP24 1200 r.45 e.38 d.6", e1="0.0005 .1 0 .05", e2="0.0005 .05 0 .04", fx="dist hard .4 .6 9000; "+DRY)

CHORD = dict(e1="0.0015 .35 .25 .14", e2="0.0005 .2 .1 .12", note=45, len=1.6)
N = book("Psychedelic Chords", **CHORD)
N("Stained Glass Mushroom", "chord psychedelic moving", "A minor ninth where every window turns at its own speed.", o1="@Third_Eye .5 p.3", o2="@Mandala_Spin .45 s3 p.4", o3="Saw .4 s14", f1="LP24 1300 r.35 e.2", l1="Triangle 1/4T", l2="Triangle 1/2", m="l1>f1.cut .9o, l2>o1.p .4, l2>o2.p -.4", fx="pha .35 .15; sat .3 .5; "+TAIL)
N("Chord That Blinks", "chord psychedelic gated", "Held chord, drawn gate: write one note and get a bar of rhythm.", o1="Saw .5 u2 d8", o2="Saw .45 s3", o3="Saw .45 s10", f1="LP24 1100 r.45 e.1", e1="0.001 .3 .8 .06", l1="Custom 1/2 s.02", shape={1: [1, -1, .6, -1, 1, .4, -1, .8]}, l2="Triangle 2/1", m="l1>v.lv .48, l2>f1.cut 1.4o, l1>f1.cut .4o", fx="sat .35 .5; "+SLAP, len=2.6)
N("Ego Triad", "chord psychedelic detuned", "Three versions of you, all slightly flat.", o1="@Ego_Drift .5 p.35 c-8", o2="@Ego_Drift .45 p.45 s5 c6", o3="Saw .4 s12 c3", f1="LP24 1500 r.35 e.22", l1="Sine 1/2T", m="l1>o1.p .4, l1>o2.p -.3, l1>f1.cut .6o", fx="cho .3; sat .35 .5; "+TAIL)
N("Melted Organ Grinder", "chord psychedelic warped strange", "The monkey holds the handle now.", o1="@Organ_Of_Roots .55 p.4", o2="@Organ_Of_Roots .45 p.5 s7", f1="LP24 1600 r.4 e.2 d.35", l1="Triangle 1/4T", m="l1>v.pitch .5st, l1>f1.cut .7o, l1>o1.p .3", fx="dist tube .3 .5 7000; "+SLAP)

N = book("Dark Chords", **CHORD)
N("Funeral For A Machine", "chord dark industrial", "Full honours, no flowers.", o1="Saw .55 c-7", o2="Saw .5 s3 c5", o3="Square .35 s8", f1="LP24 700 r.35 e.3 d.55", l1="Triangle 1/8D", m="l1>f1.cut .6o", fx="dist tube .4 .6 6500; "+TAIL)
N("Diminished Hope", "chord dark tense", "Every note wants to leave the room first.", o1="@Black_Sun .5 p.3", o2="@Black_Sun .45 s3 p.4", o3="Saw .4 s6", f1="LP24 950 r.4 e.25 d.3", l1="Sine 1/4", m="l1>o1.p .35, l1>f1.cut .7o", fx="dist soft .3 .5 8000; "+TAIL)
N("Bad Neighbours", "chord dark dissonant hard", "Three neighbours who should not share a wall.", o1="Saw .55", o2="Saw .5 s1", o3="Saw .45 s6", f1="LP24 1100 r.35 e.35 d.5", e1="0.0008 .2 0 .08", fx="dist multi .4 .6 8500; "+SLAP, m="nr>f1.cut .4o")
N("Procession Chord", "chord dark slow pulsing", "Walks past your window once per beat.", o1="@Catacomb .55 p.3", o2="Saw .4 s7 c6", o3="Square .3 o-1", f1="Ladder 800 r.4 e.15 d.4", e1="0.002 .4 .8 .1", l1="Rev_Saw 1/4 x", l2="Triangle 4/1", m="l1>v.lv .4, l1>f1.cut 1o, l2>o1.p .4", fx="sat .45 .6; "+TAIL, len=2.4)

N = book("Rhythmic Synths", e1="0.001 .2 .85 .05", e2="0.0005 .12 .1 .06", v="mono", note=45, len=2.6)
N("Chopper Blades", "rhythmic gated driving", "A held note cut in sixteenths by a blade that changes length.", o1="Saw .7", o2="Saw .35 c9", f1="LP24 1300 r.4 e.1 d.3", l1="Rev_Saw 1/16 x", l2="Triangle 1/2", m="l1>v.lv .48, l1>f1.cut .9o, l2>f1.cut 1o", fx="sat .4 .5; "+SLAP)
N("Binary Breath", "rhythmic vocal pulsing", "Breathes in ones and zeros.", o1="@Warm_Lung .65 p.4", o2="Saw .4", f1="Formant 900 r.5 m.4", l1="Custom 1/2 s.03", shape={1: [1, 1, -1, .6, -1, 1, .3, -1]}, l2="Triangle 1/1", m="l1>v.lv .48, l2>f1.m .45", fx="sat .4 .6; "+SLAP)
N("Tremor Grid", "rhythmic triplet dark", "Triplets in the filter, sixteenths in the level, one earthquake.", o1="@Undertow .68 p.35", o2="Square .3", f1="LP24 900 r.5 d.35", l1="Triangle 1/8T", l2="Square 1/16 s.15", m="l1>f1.cut 1.3o, l2>v.lv .4, l1>o1.p .25", fx="dist soft .35 .5 8500; "+SLAP)
N("Pump Station", "rhythmic pumping wide", "The sidechain is built in: it makes room for your kick by itself.", o1="Saw .5 u3 d11 w.7 r", o2="@Migration .4 p.3", f1="LP24 1400 r.3", f2="HP12 180", l1="Saw 1/4 x", l2="Triangle 2/1", m="l1>v.lv .45, l2>o2.p .5, l2>f1.cut .9o", fx="sat .35 .5; "+DRY)
N("Morse Engine", "rhythmic coded metallic", "Message repeats: the forest is awake, stop.", o1="@Impulse_Code .6 p.35", o2="Saw .35", f1="BP12 1400 r.4", l1="Custom 1/1 s.02", shape={1: [1, -1, 1, 1, -1, 1, -1, -1]}, l2="Triangle 1/4D", m="l1>v.lv .48, l2>o1.p .45, l2>f1.cut .7o", fx="dist asym .25 .4 9000; "+SLAP)

N = book("Percussive Synths", e1="0.0005 .12 0 .06", e2="0.0005 .05 0 .05", note=45, len=1)
N("Knuckle Synth", "percussive punchy tuned", "A conga that went to engineering school.", o1="Sine .8 pmo:.15 x2.2", f1="LP24 2400 r.2 e.2", v="pe7", m="e2>o1.pm .35, vel>v.pe 4st", fx="sat .45 .6; "+DRY)
N("Ceramic Dog", "percussive hollow funny", "Guards the door, sounds like a cup.", o1="@Seed_Pod .75 p.4", o2="Sine .4 s19", f1="BP12 1300 r.45 e.2", m="nr>o1.p .3, nr>f1.cut .5o", fx="sat .4 .5; "+SLAP)
N("Resin Tom Synth", "percussive round deep", "Round, sticky, tuned to the key.", o1="Triangle .78 f.12", o2="Sine .3 o1", f1="LP24 900 r.35 e.25", v="pe10", e1="0.0006 .18 0 .1", m="nr>v.pe 4st", fx="sat .45 .8; "+DRY, note=40)

N = book("Short FM Synths", e1="0.0005 .09 0 .04", e2="0.0005 .04 0 .03", note=45, len=1)
N("Spark Plug", "fm short electric", "Ignition on every step.", o1="Sine .76 pm2:.25", o2="Sine 0 x2.5", f1="LP12 6500", m="e2>o1.pm .45, nr>o2.ratio .08", fx="dist soft .25 .4 9000; "+DRY)
N("Mandible Click Bass", "fm short dark", "Half bass, half beetle. Fills the holes between both.", o1="Sine .75 fm2:.4", o2="Sine 0 x1", f1="LP24 2200 r.25 e.2", m="e2>o1.fm .45, nr>o1.fm .15", fx="sat .45 .5; "+DRY, note=38)
N("Plasma Peck", "fm short bright alien", "Small, hot, and aimed at you.", o1="Sine .74 pm2:.2", o2="Sine 0 x3.3 pmo:.3", f1="HP12 200", e3="0.0005 .03 0 .03", v="pe12", m="e2>o1.pm .5, nr>o2.ratio .1, nr>o1.n .5", fx="sat .35 .3; "+SLAP, note=57)
N("Nail Operator", "fm short hard", "Operator: a nail. Carrier: your head.", o1="Sine .76 pmo:.3 x11", o2="Saw .3", f1="LP24 3600 r.2 e.2 d.4", m="e2>o1.pm .4, vel>o1.pm .15", fx="dist hard .3 .5 9000; "+DRY)
N("Rubber Operator", "fm short bouncy", "The index is soft, the ground is hard.", o1="Sine .78 pm2:.1", o2="Sine 0 x.5", f1="LP24 1600 r.4 e.25", v="pe5", m="e2>o1.pm .4, nr>f1.cut .4o", e1="0.0006 .13 0 .06", fx="sat .4 .7; "+SLAP)

N = book("Experimental Synths", e1="0.001 .3 .4 .12", e2="0.0005 .14 .1 .1", note=50, len=1.8)
N("Broken Theremin Robot", "experimental gliding electric", "Two metal hands, no body, great feeling.", o1="@Spectral_Slide .68 p.3", o2="Sine .35 fm1:.25", f1="LP24 2400 r.35", v="leg g.12 sh1/8 hs.3", m="sh>v.pitch 3st, sh>o1.p .5, sh>o2.fm .2", fx="sat .35 .5; "+TAIL)
N("Inverse Piano", "experimental backward dark", "The hammer leaves the string and the note gets louder.", o1="@Inverse_Law .65 p.35", o2="Saw .35", f1="LP24 1600 r.35", e1=".12 .03 0 .04", e4=".12 .03 0 .03", m="e4>f1.cut 1.6o, e4>o1.p .4", fx="dist soft .3 .5 8000; "+TAIL)
N("Chebyshev's Cat", "experimental folded purring", "A polynomial that purrs when the velocity is low.", o1="@Chebyshev .7 p.3", f1="LP24 2000 r.35 e.1", l1="Triangle 23", l2="Triangle 1/4", m="l1>o1.lv .35, l2>o1.p .45, vel>o1.p .3, vel>f1.cut 1o", fx="sat .4 .5; "+SLAP)
N("Smeared Signal", "experimental blurred glitchy", "Somebody wiped the sound while it was still wet.", o1="@Smear .68 p.4", o2="@Glitch_Seed .35 p.5", f1="BP12 1500 r.35", v="sh1/16 hs.1", m="sh>o1.p .5, sh>f1.cut .9o, sh>o2.p .5", fx="crush 10 15000 .25; "+TAIL)
