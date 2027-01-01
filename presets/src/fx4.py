"""Version 4: effects. Hold the key for the whole gesture; the note sets the key of the effect. Bodies are mono below 150 Hz and the tails leave room for the drop."""
from compact import book
from dsl import seq, warp, trig

back = lambda size: (lambda x: 2 * (x - x % size) + size - x)
ROOM, HALL, ECHO = "rev .14 1.8", "rev .26 4 .5 .8 .01 lo180", "del 1/8D .25 .5 3000; rev .16 2.5"

UP = dict(e1="1.5 1 1 .15 .3", e4="5.5 1 1 .3 0", note=45, len=6)
N = book("Risers", **UP)
N("Throat Opening", "riser vocal growling", "A closed mouth, a growl, a scream: four bars of something waking up.", o1="@Root_Throat .6 p.3", o2="Saw .4", f1="Formant 420 r.5 m.9", l1="Triangle 1/16", v="pe12 pi-5", m="e4>f1.m -.8, e4>f1.cut 1.5o, e4>l1.amount .6, l1>v.lv .3, e4>o1.p .5", fx="dist bark .35 .5 8000; "+HALL)
N("Ratchet To Heaven", "riser rhythmic accelerating", "Quarter notes, eighths, sixteenths, thirty-seconds, gone.", o1="Saw .65", o2="Square .35 c8", f1="LP24 320 r.45 e0", l1="Rev_Saw 2.5 x", v="pe14", m="e4>l1.rate .42, l1>v.lv .48, e4>f1.cut 4o", fx="dist tube .3 .5 9000; "+HALL)
N("FM Panic Climb", "riser fm metallic", "The index goes up, the ratio goes wrong, everybody runs.", o1="Sine .7 fm2:.05", o2="Sine 0 x1.5", f1="LP24 1500 r.3", l1="Triangle 1/16T", v="pe12", m="e4>o1.fm .7, e4>o2.ratio .15, l1>o1.fm .1, e4>f1.cut 2o", fx="sat .35 .4; "+HALL)

DOWN = dict(e1="0.002 5 0 .3 .5", e4="0.001 5 0 .3 .5", note=52, len=5)
N = book("Downlifters", **DOWN)
N("Elevator To The Roots", "downlifter deep smooth", "Down past the soil, past the stones, past the last light.", o1="Saw .6 u3 d12 w.6 r", o2="Sine .5", f1="LP24 300 r.35", v="pi-12", m="e4>v.pitch 24st, e4>f1.cut 4.5o", fx="pha .25 .1; "+HALL)
N("Power Cut", "downlifter electric slowing", "The generator dies slowly, and takes the lights with it.", o1="@Hot_Wire .6 p.4", o2="Saw .4", f1="LP24 350 r.4", l1="Rev_Saw 1.5 x", m="e4>l1.rate .45, l1>v.lv .45, e4>f1.cut 3.5o, e4>v.pitch 12st", v="pi-7", fx="dist tube .3 .5 7000; "+ROOM)
N("Wing Collapse", "downlifter noise airy", "A very large wing folds over your head.", noise="Pink .8 w.9", o1="@Migration .3 p.4 u2 d12", f1="BP12 220 r.35", l1="Triangle 3", m="e4>f1.cut 5o, l1>n.lv .2, e4>l1.rate .2, e4>o1.p .5", fx="fla .25 .1 .5 .3; "+HALL)
N("Acid Drain", "downlifter acid squelch", "Everything green goes down the hole, spinning.", o1="Saw .7", f1="Acid 180 r.72 d.3", l1="Triangle 2", m="e4>f1.cut 4o, e4>l1.rate .35, l1>f1.cut .7o", v="pi-5", fx="dist tube .35 .55 9000; "+ECHO)
N("Spirit Leaving", "downlifter vocal haunted", "It does not fall. It is let go.", o1="@Spirit_Breath .6 p.4 u3 d14 w.8 r", f1="Formant 1000 r.45 m.2", l1="Triangle 4.5", m="e4>v.pitch 14st, e4>f1.m .6, l1>v.pitch .4st, e4>l1.rate .15", v="pi-12", fx="cho .3; "+HALL)

HIT = dict(e1="0.0005 1.1 0 .6", e2="0.0005 .2 0 .15", e3="0.0005 .1 0 .08", note=36, len=3)
N = book("Impacts", **HIT)
N("Crater", "impact deep controlled", "Large but tidy: the lows end after one beat, only the dust stays.", o1="Sine .9", noise="Brown .5", f1="LP24 220 r.1 e.45", e1="0.0005 .42 0 .2", v="pe26", fx="dist tube .35 .6 6000; rev .2 2.5 .6 .8 .01 lo250")
N("Iron Gate Falls", "impact metallic dark", "Tons of bars and a lock that was not needed.", o1="@Folded_Steel .6 p.5", o2="Sine .6 o-1", noise="Digital .2", f1="LP24 1200 r.2 e.35", v="pe9", m="e2>o1.p .4, nr>o1.p .15", fx="dist hard .3 .5 8000; "+HALL, note=40)
N("Gut Punch", "impact organic dry", "No reverb, no excuse.", o1="Sine .8 f.15", o2="@Muscle_Fibre .5 p.5", f1="LP24 500 r.25 e.4 d.4", e1="0.0005 .3 0 .12", v="pe18", fx="dist bark .4 .6 6000; rev .05 .7")

REV = dict(e1="1.6 .02 0 .05 0", e4="1.6 .02 0 .05 0", note=45, len=1.8)
N = book("Reverse FX", **REV)
N("Inhale The Forest", "reverse organic breath", "One bar of air going the wrong way, straight into the drop.", o1="@Night_Wind .5 p.4 u2 d12 w.8", noise="Pink .6 w.8", f1="BP12 350 r.35", m="e4>f1.cut 3.5o, e4>o1.p .4", fx="sat .35 .6; rev .18 2")
N("Backwards Sting", "reverse metallic sharp", "The ring comes first, the blow comes last.", o1="Sine .6 pm2:.1", o2="Sine 0 x3.5", o3="@Struck_Pipe .4 p.4", f1="HP12 200", m="e4>o1.pm .5, e4>o3.p .4", fx="sat .35 .4; rev .16 2")
N("Swallowed Scream", "reverse vocal dark", "A scream that goes back into the mouth.", o1="Saw .6", o2="@Shredder .35 p.4", f1="Formant 700 r.6 m.9", m="e4>f1.m -.8, e4>v.pitch 7st, e4>f1.cut 1o", fx="dist asym .35 .6 8000; rev .18 2.5")
N("Acid Rewind", "reverse acid fast", "Half a bar of tape, rewound with the filter open.", o1="Saw .7", f1="Acid 250 r.7 d.3", l1="Rev_Saw 1/16", e1=".8 .02 0 .04 0", e4=".8 .02 0 .04 0", m="e4>f1.cut 3.5o, e4>v.pitch 12st, l1>v.lv .3", fx="dist tube .35 .55 9000; "+ROOM, len=1)

GL = dict(e1="0.001 .3 .8 .08", e2="0.0005 .1 0 .06", v="mono", note=50, len=2.4)
N = book("Glitches", **GL)
N("Corrupted Organism", "glitch organic random", "DNA with read errors.", o1="@Cell_Division .62 p.4", o2="@Glitch_Seed .45 p.5", f1="LP24 2400 r.4", v="mono sh1/32 hs0", m="sh>o1.p .5, sh>f1.cut 1.4o, sh>o2.s 12st, sh>v.lv .3, sh>o1.n .5", fx="crush 9 14000 .35; "+ROOM)
N("Parser Error", "glitch digital stepping", "Unexpected token: you.", o1="@Modulo .65 p.4", o2="Sine .35 pmo:.3 x4", f1="BP12 1800 r.35", steps=[1, 1, -1, .2, -.5, .8, 0, 0, -1, .6, .6, -.2], v="mono st1/32 ss0", m="steps>v.pitch 19st, steps>o1.p .4, sh>o2.ratio .2", fx="crush 7 12000 .4; "+ROOM)
N("Haunted Cursor", "glitch stereo nervous", "It moves by itself and it has found your mix.", o1="Square .6 o1", o2="@Random_Stairs .4 p.5", f1="BP12 2400 r.45", v="mono sh1/16T hs.02", m="sh>o1.n .8, sh>f1.cut 1.2o, sh>v.pitch 7st, sh>o2.n -.8", l1="Square 1/32", fx="sat .35 .3; del 1/16D .25 .5 5000; "+ROOM)

N = book("Stutters", **GL)
N("Needle Stuck", "stutter rhythmic clean", "Play it before the drop: quarter, eighth, sixteenth, silence.", o1="Saw .6", o2="@Trance_Spiral .4 p.4", f1="LP24 2200 r.3", l1="Square 2.47 x", e4="2 .1 1 .1 0", m="e4>l1.rate .35, l1>v.lv .5, e4>f1.cut .8o", fx="sat .4 .5; "+ROOM)
N("Machine Gun Monk", "stutter vocal aggressive", "Om, thirty-two times per bar.", o1="@Overtone_Chant .7 p.4", o2="Saw .35", f1="Formant 900 r.55 m.4", l1="Square 1/32 x s.05", l2="Triangle 1/2", m="l1>v.lv .48, l2>f1.m .5", fx="dist bark .3 .5 8000; "+ROOM, note=45)
N("Shredded Hour", "stutter triplet metallic", "Sixteenth triplets cut from sheet metal.", o1="@Saw_Blade .62 p.4", o2="Saw .4 o-1", f1="LP24 2600 r.35 d.3", l1="Square 1/16T x", l2="Saw 1/1", m="l1>v.lv .48, l2>o1.p .6, l2>f1.cut -1.5o", fx="dist hard .3 .5 9000; "+ROOM)
N("Loop Hunger", "stutter warped falling", "The same eighth note, chewed until it is gone.", o1="@Self_Eater .6 p.35", o2="Saw .45", f1="LP24 2400 r.35", l1="Rev_Saw 1/16 x", m="l1>v.lv .4, e4>f1.cut -2o, e4>v.pitch -7st", e4="2.2 1 1 .1", warp=warp(heard=lambda x: x % 2, length="1 Bar"), fx="sat .4 .5; "+ROOM)

DROP = dict(e1="0.001 1.4 0 .1", e4="0.0005 1.2 0 .1 .6", note=45, len=1.6)
N = book("Pitch Drops", **DROP)
N("Trapdoor", "pitch-drop deep fast", "Three octaves in one beat. Watch your step.", o1="Saw .6", o2="Sine .5", f1="LP24 400 r.3", v="pi-12", e1="0.001 .7 0 .1", e4="0.0005 .45 0 .05 .6", m="e4>v.pitch 24st, e4>f1.cut 3.5o", fx="dist soft .35 .55 8000; "+ROOM)
N("Tape Death", "pitch-drop tape warm", "Somebody put a thumb on the reel.", o1="@Broken_Amp .6 p.3", o2="Saw .4 c9", f1="LP24 1200 r.2", l1="Sine 7", v="pi-19", m="e4>v.pitch 19st, l1>v.pitch .5st, e4>f1.cut 1.5o", fx="sat .5 .9; "+ROOM)
N("Falling Operator", "pitch-drop fm alien", "The carrier falls faster than the modulator.", o1="Sine .7 pm2:.4", o2="Sine 0 s7", f1="LP12 6000", m="e4>o1.s 24st, e4>o2.s 12st, e4>o1.pm .3", fx="sat .35 .4; "+ECHO)
N("Dive Of The Nightjar", "pitch-drop organic screaming", "Wings closed, beak open.", o1="Saw .55", o2="@Stag_Horn .5 p.5", f1="BP24 600 r.5 d.5", v="pi-7", l1="Triangle 29", m="e4>v.pitch 20st, e4>f1.cut 2o, l1>o1.lv .25", fx="dist asym .35 .6 8500; "+ECHO)

SW = dict(e1=".3 1 1 .3", note=45, len=4)
N = book("Psychedelic Sweeps", **SW)
N("Peeling The Sky", "sweep psychedelic phasing", "The sky has layers, and the filter knows how many.", o1="Saw .5 u3 d14 w.7 r", noise="Pink .35 w.8", f1="Notch 400 r.4", f2="BP12 900 r.25", l1="Triangle 1/1", l2="Triangle 2/1", m="l1>f1.cut 2.5o, l2>f2.cut 2o", fx="pha .5 .15 .7 .5; "+HALL)
N("Green Comet", "sweep resonant liquid", "Passes once every two bars, leaves a wet trail.", o1="@Liquid_Mirror .6 p.3", o2="Saw .4", f1="LP24 300 r.72", l1="Triangle 2/1 h.75", l2="Triangle 1/8T", m="l1>f1.cut 2.5o, l2>f1.cut .4o, l1>o1.p .5", fx="fla .25 .1 .5 .4; "+ECHO)
N("Eyes Rolling Back", "sweep vocal dark", "The vowels turn inside out, slowly.", o1="@Third_Eye .55 p.4 u2 d9", o2="Saw .4", f1="Formant 700 r.6 m.5", l1="Triangle 1/1", l2="Sine 1/4D", m="l1>f1.m .6, l1>f1.cut 1o, l2>o1.p .35", fx="dist bark .2 .4 7500; "+HALL)
N("Comb Through Time", "sweep comb metallic", "A very fine comb through very long hair.", o1="Saw .55", noise="White .3 w.6", f1="Comb+ 200 r.75 m.5 x.8", f2="LP24 5000", l1="Saw 2/1", l2="Sine 1/2T", m="l1>f1.cut 3o, l2>f1.cut .3o", fx="sat .3 .4; "+HALL)

N = book("Modulation FX", **{**SW, "e1": ".01 1 1 .1", "len": 2.8})
N("LFO On Fire", "modulation aggressive accelerating", "The speed is the melody.", o1="Saw .7", o2="Square .35 c9", f1="LP24 500 r.55 d.45", l1="Triangle 3", l2="Saw 1/1 x", m="l2>l1.rate .4, l1>f1.cut 2.5o", fx="dist tube .4 .6 8500; "+ROOM)
N("Ring Cycle", "modulation ring metallic", "The distance between two tones, measured out loud.", o1="Saw .65 ring2:.8", o2="Sine 0", f1="LP24 3500 r.25", l1="Triangle 1/1", l2="Triangle 1/8", m="l1>o2.s 24st, l2>o1.ring -.3, l2>f1.cut .6o", fx="sat .4 .4; "+ECHO)
N("Seasick Operator", "modulation fm unstable", "Left, right, up, and nobody at the helm.", o1="Sine .7 fm2:.3", o2="Sine 0 x1.5", f1="LP24 3200 r.3", l1="Triangle 1/4T", l2="Sine 1/2T", m="l1>o1.fm .35, l2>o2.ratio .2, l2>v.pitch 2st, l1>o1.n .4", fx="sat .35 .4; "+ECHO)
N("Siren Of The Mycelium", "modulation siren gliding", "An emergency, several kilometres of it, under your feet.", o1="@Mycelium .6 p.4", o2="Saw .4", f1="BP24 1100 r.5 d.4", l1="Triangle 1/2", l2="Triangle 1/16", m="l1>v.pitch 12st, l1>f1.cut 1o, l2>v.lv .3, l1>o1.p .4", fx="dist soft .3 .55 8000; "+ECHO)

N = book("Granular FX", **{**SW, "e1": ".05 1 1 .3", "len": 3.2})
N("Crushed Crystals", "granular glassy bright", "Ground between two bars of four.", o1="@Glass_Shard .5 p.5", f1="HP12 500", v="poly sh1/32 hs0", m="sh>o1.p .5, sh>v.pitch 12st, sh>v.lv .4, sh>o1.n .9", l1="Random 31", fx="sat .3 .3; del 1/16D .3 .55 6000; "+HALL, note=57)
N("Sand Of Voices", "granular vocal dusty", "Every grain used to be a word.", o1="@Larynx .6 p.4", f1="Formant 1100 r.5 m.4", v="sh28 hs0", l1="Random 23", m="sh>f1.m .6, sh>v.lv .45, l1>o1.p .5, sh>o1.n .9, l1>v.pitch 5st", fx="sat .4 .6; del .061 .3 .5 5000; "+HALL)
N("Gravel Cloud", "granular organic dark", "Small stones, thrown upwards in slow motion.", o1="@Pebble_Stream .6 p.4", noise="Digital .2", f1="BP12 1100 r.4", v="sh34 hs0", l1="Triangle 2/1", m="sh>v.lv .48, sh>f1.cut 1.6o, sh>o1.p .5, sh>o1.n .9, l1>g.shrate .2", fx="sat .45 .6; "+HALL)
N("Swarm Of Grains", "granular insect moving", "Half rain, half wings.", o1="@Wing_Beat .55 p.5", o2="@Rain_On_Leaves .45 p.5 o1", f1="BP12 2000 r.35", f2="HP12 250", v="sh50 hs0", l1="Triangle 1/1", m="sh>v.lv .45, sh>o1.p .5, sh>o1.n .9, sh>o2.n -.9, l1>f1.cut 1o, l1>g.shrate .15", fx="sat .35 .4; "+ECHO)

N = book("Acid FX", **{**SW, "e1": ".002 1 1 .1", "len": 2.8}, v="mono")
N("Acid Geyser", "acid fx rising squelch", "Builds pressure for a bar, then wets everyone.", o1="Saw .72", f1="Acid 220 r.72 d.35", l1="Rev_Saw 1/16 x", e4="1.6 .3 .2 .1", m="e4>f1.cut 3.2o, l1>f1.cut .7o, e4>v.pitch 7st", fx="dist tube .4 .6 9000; "+ECHO)
N("Squelch Spiral", "acid fx spinning", "Turns around the note until the note gets dizzy.", o1="Square .7", f1="Acid 600 r.74 d.25", l1="Triangle 5", l2="Triangle 1/1", m="l1>f1.cut 1.3o, l2>l1.rate .3, l1>o1.n .5", fx="dist soft .35 .55 9000; "+ECHO)
N("Dissolving Face", "acid fx falling vocal", "Nose first.", o1="@Peel .7 p.3", f1="Acid 900 r.66 d.3", f2="Formant 900 r.5 m.3 x.6", e4="0.001 2.2 0 .1 .4", l1="Triangle 1/8T", m="e4>f1.cut 1.5o, e4>v.pitch 12st, l1>f2.m .4, e4>o1.p .5", v="mono pi-7", fx="dist bark .3 .5 8500; "+ECHO)
N("Random Acid Generator", "acid fx random bubbling", "Thirty-two drops, thirty-two holes, no pattern.", o1="Saw .72", f1="Acid 500 r.74", v="mono sh1/16 hs0", l1="Rev_Saw 1/16 x", m="sh>f1.cut 2o, sh>v.pitch 12st, l1>v.lv .35", fx="dist tube .35 .6 9000; "+ECHO)

N = book("Transitions", **{**SW, "e1": ".01 1 1 .3", "len": 4})
N("One Bar Of Doubt", "transition stuttering dark", "Everything hesitates, then agrees.", o1="@Undertow .6 p.35", o2="Saw .4", f1="LP24 2600 r.35", l1="Square 1/8 x", l2="Saw 1/1 x", m="l1>v.lv .4, l2>f1.cut -3o, l2>l1.rate .2, l2>o1.p .4", fx="sat .4 .5; "+ECHO, len=1.8)
N("Through The Hollow Tree", "transition organic tunnel", "In on one side, out on the other, in another part of the forest.", o1="@Hollow_Trunk .6 p.4", noise="Pink .4 w.7", f1="Comb+ 130 r.6 m.5 x.6", f2="BP12 700 r.3", l1="Triangle 2/1", m="l1>f2.cut 2o, l1>f1.cut 1o, l1>o1.p .5", fx="fla .3 .08 .6 .4; "+HALL)
