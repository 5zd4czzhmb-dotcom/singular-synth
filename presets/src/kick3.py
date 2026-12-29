"""Version 3.2: kicks. One sine that falls onto the played note, a click of its own for each, and a tail that ends before the third sixteenth,
where the bass comes in. The note played is the note of the tail, so a kick is tuned to the bass by playing the same key."""
from compact import book
from dsl import seq

FOUR = seq("0 . . . 0 . . . 0 . . . 0 . . .", vel=[1], gate=.95)
PUSH = seq("0 . . . 0 . . . 0 . . . 0 . . 0", vel=[1, 1, 1, .8], gate=.9)
ROLL = seq("0 . . . 0 . . . 0 . . . 0 . 0 0", vel=[1, 1, .85, .75], gate=.8)
KICK = dict(e3="0.0005 .07 0 .05 .85", e4="0.0005 .034 0 .01 .5", f1="LP24 12000 r0", len=1.75)

N = book("Forest Kicks", **KICK, e1="0.0005 .26 0 .06 .42", v="mono pe36 vs.15 dr0", seq=FOUR, note=31)
N("Forest Floor", "round deep classic", "The everyday forest kick: soft click, round fall, tail on the note.", o1="Sine .62", noise="White 0 t.7", m="e4>n.lv 1", fx="sat .35 .5 1; eq 320 -4 1.1")
N("Mossy Thump", "soft warm muffled", "Felt on the beater: almost no click, a warm chest and a short tail.", o1="Sine .62", e1="0.001 .22 0 .06 .4", e3="0.0005 .05 0 .05 .8", v="mono pe28 vs.15 dr0", f1="LP24 1400 r.05", fx="sat .5 .8 1; eq 260 -3 1")
N("Hollow Trunk", "woody resonant tuned", "A knock of hollow wood in front of the sine: it says which tree it came from.", o1="Sine .62", o2="@Hollow_Trunk 0 o2 p.3", e4="0.0005 .035 0 .02 .6", m="e4>o2.lv 0.95", fx="sat .3 .6 1; eq 420 2 1.6")
N("Beetle Tap", "clicky precise light", "A small hard tick on top of a clean body, easy to follow through dense textures.", o1="Sine .62", o2="Triangle 0 o4 s7", e1="0.0005 .2 0 .05 .45", e4="0.0005 .013 0 .008 .6", m="e4>o2.lv 1", fx="sat .25 .3 1; eq 3800 4 .8")
N("Wet Clay Kick", "wet squashy organic", "The pitch lands slowly, as if the ground gave way under the beat.", o1="Sine .62 f.12", e3="0.0005 .13 0 .06 .72", v="mono pe30 vs.15 dr0", noise="Brown 0 w0", m="e4>n.lv 1", e4="0.0005 .045 0 .02 .6", fx="sat .45 .7 1; eq 300 -3 1.2")
N("Old Drum Skin", "acoustic loose tribal", "A second skin a sixth above the first, gone in fifty milliseconds.", o1="Sine .62", o2="Sine 0 s9 c12", e4="0.0005 .05 0 .03 .5", noise="Pink 0 w.2", m="e4>o2.lv 1, e4>n.lv 0.66", v="mono pe22 vs.25 dr0", fx="sat .4 .7 1; eq 500 2 1")
N("Long Shadow", "long deep sub", "A tail that lasts the whole beat, for passages where the bass is away.", o1="Sine .62", e1="0.0005 .5 0 .12 .3", e3="0.0005 .09 0 .06 .85", noise="White 0 t.4", m="e4>n.lv 0.76", note=29, fx="sat .3 .6 1; eq 240 -3 1")
N("Root Knock", "dry short tight", "Dry and very short: leaves the bass every sixteenth but the first.", o1="Sine .62", e1="0.0005 .15 0 .04 .5", e3="0.0005 .045 0 .04 .85", o2="Square 0 o3", m="e4>o2.lv 0.57", v="mono pe34 vs.15 dr0", note=33, fx="sat .4 .5 1; eq 350 -4 1")
N("Barefoot", "soft dusty natural", "Skin on packed earth: a puff of dust before a quiet, round note.", o1="Sine .62", noise="Pink 0 w.2 t.35", e4="0.0005 .05 0 .02 .5", m="e4>n.lv 1", v="mono pe20 vs.3 dr0", e1="0.0015 .24 0 .06 .4", fx="sat .45 .9 1")
N("Glowworm Pulse", "electronic smooth fm", "The sine modulates itself for the first instants and calms down on the way.", o1="Sine .62 pmo:0 x2", e4="0.0005 .05 0 .03 .6", m="e4>o1.pm .8", fx="sat .3 .5 1; eq 300 -3 1")
N("Night Procession", "slow heavy ritual", "Big, slow and slightly overdriven, for tempos around 145.", o1="Sine .62", e1="0.0005 .33 0 .08 .36", e3="0.0005 .1 0 .06 .82", noise="Brown 0 w0", m="e4>n.lv 1", note=30, fx="mul .35 .4 .2; eq 280 -3 1", seq=PUSH)
N("Quartz Kick", "clean modern punchy", "Clean and polished, with a glassy edge that small speakers keep.", o1="Sine .62", o2="Sine 0 o4 s12", e4="0.0005 .013 0 .008 .5", m="e4>o2.lv 0.95", e3="0.0005 .06 0 .05 .88", v="mono pe42 vs.15 dr0", fx="sat .3 .3 1; eq 350 -5 1.2 2")

N = book("Darkpsy Kicks", **KICK, e1="0.0005 .19 0 .05 .45", v="mono pe42 vs.1 dr0", seq=FOUR, note=31)
N("Coffin Drop", "hard tight dark", "Hard front, dead stop: made for 160 and above.", o1="Sine .62", noise="White 0 t.75", m="e4>n.lv 1", fx="dist soft 0.4 .5 9000; eq 320 -4 1.1")
N("Bone Crusher", "distorted aggressive loud", "Clipped until the sine is nearly square; the click cuts through anything.", o1="Sine .62", o2="Saw 0 o4", m="e4>o2.lv 0.95", fx="dist hard 0.6 .7 8000; eq 380 -3 1")
N("Black Heart", "dark round heavy", "No brightness at all: a black weight that is felt more than heard.", o1="Sine .62", e1="0.0008 .23 0 .06 .42", e3="0.0005 .055 0 .05 .85", v="mono pe30 vs.1 dr0", f1="LP24 900 r.1", fx="dist tube 0.45 .7 2500", note=30)
N("Machine Priest", "metallic industrial fm", "A struck plate hides inside the attack, out of tune on purpose.", o1="Sine .62", o2="Sine 0 x3.71 pmo:.5", e4="0.0005 .045 0 .02 .6", m="e4>o2.lv 0.95", fx="dist asym 0.45 .5 7000; eq 300 -3 1")
N("Nail Gun", "clicky fast sharp", "Two octaves in five milliseconds: more nail than drum.", o1="Sine .62", noise="White 0 t.95", e1="0.0005 .14 0 .04 .5", e3="0.0005 .03 0 .03 .9", e4="0.0005 .02 0 .005 .6", v="mono pe48 vs.1 dr0", m="e4>n.lv 1", note=33, fx="sat .5 .2 1; eq 4500 3 .8", seq=ROLL)
N("Grave Bass Drum", "deep long distorted", "The tail growls: overdriven low sine with its third harmonic up front.", o1="Sine .62", e1="0.0005 .34 0 .08 .35", noise="Pink 0 w.2", m="e4>n.lv 0.95", note=29, fx="dist tube 0.65 .7 3500; eq 260 -2 1")
N("Rust Hammer", "gritty lofi crushed", "Few bits, much weight. The grit fades before the note does.", o1="Sine .62", noise="Digital 0", e4="0.0005 .025 0 .02 .6", m="e4>n.lv 0.95", fx="crush 9 9000 .5 0; sat .5 .6 1; eq 350 -3 1")
N("Panic Kick", "fast nervous short", "The shortest of them all, for tempos where every sixteenth counts.", o1="Sine .62", e1="0.0005 .11 0 .03 .55", e3="0.0005 .035 0 .03 .88", o2="Square 0 o4", m="e4>o2.lv 0.66", note=34, fx="dist soft 0.5 .6 9000; eq 330 -4 1", seq=ROLL)
N("Demon Knuckle", "knock mid aggressive", "A knock around 400 Hz that phones and laptops can reproduce.", o1="Sine .62", o2="Triangle 0 o3 s2", e4="0.0005 .045 0 .02 .55", m="e4>o2.lv 1, e4>o1.f .3", fx="dist soft 0.5 .5 7000; eq 420 3 1.3")
N("Iron Lung Kick", "pumping compressed thick", "Compressed so that the body swells right after the click.", o1="Sine .62", noise="White 0 t.6", m="e4>n.lv 1", e1="0.0005 .24 0 .05 .4", fx="sat .55 .6 1; comp -24 6 .004 8; eq 300 -3 1")
N("Folded Skull", "wavefold psychedelic weird", "The attack is a sine folded on itself; the folds open and close within the hit.", o1="Sine .62", e4="0.0005 .06 0 .03 .5", m="e4>o1.f .6", fx="sat .35 .5 1; eq 300 -2 1", seq=PUSH)
N("Final Beat", "huge club finished", "Every stage used a little: click, fold, tube and a dip where the bass speaks.", o1="Sine .62", noise="White 0 t.7", m="e4>n.lv 1, e4>o1.f .3", e1="0.0005 .21 0 .05 .43", fx="mul .3 .35 .4; dist tube 0.35 .4 9000; eq 300 -5 1.1 2")
