"""Version 4: kicks for a mix, not for a trailer. Same rule as before: a sine that falls onto the played note and a tail that is over before the bass enters.
What changes from one to the next: length, height and curve of the fall, kind of click, and what the body is made of."""
from compact import book
from dsl import seq
from kick3 import FOUR, PUSH, ROLL

DUB = seq("0 . . . 0 . . . 0 . . 0 0 . . .", vel=[1, 1, 1, .7], gate=.85)
BASE = dict(f1="LP24 12000 r0", len=1.75, seq=FOUR, note=31)

N = book("Forest Kicks", **BASE, e1="0.0005 .2 0 .05 .44", e3="0.0005 .06 0 .05 .86", e4="0.0005 .02 0 .01 .5", v="mono pe38 vs.12 dr0")
N("Path Opener", "forest balanced punchy", "The reference: short front, straight back, silent before the bass arrives. Start here.", o1="Sine .62", o2="Triangle 0 o4 s7", noise="White 0 t.9", e1="0.0005 .17 0 .045 .5", e3="0.0005 .042 0 .04 .9", e4="0.0005 .014 0 .008 .5", v="mono pe46 vs.12 dr0", m="e4>n.lv .7, e4>o2.lv .8", fx="dist soft .35 .45 9000; eq 1200 3 .8 2")
N("Hoof", "forest dry woody", "Horn on hard ground: a dry knock at 700 Hz and nothing after the note.", o1="Sine .62", o2="Triangle 0 o4 c-30", e1="0.0005 .16 0 .04 .48", m="e4>o2.lv 1", fx="sat .45 .6 1; eq 720 3 1.4")
N("Green Thunder", "forest round full", "Round and generous, with the weight one octave above the note so that it stays audible.", o1="Sine .6", o2="Sine .22 o1", e1="0.0005 .24 0 .05 .42", noise="Pink 0 w0", m="e4>n.lv 1", fx="sat .5 .7 1; eq 280 -4 1", note=30)
N("Seed Pod", "forest clicky light short", "A pod that cracks: two clicks a few milliseconds apart over a light body.", o1="Sine .6", noise="White 0 t.9", e1="0.0005 .15 0 .04 .5", l1="Square 78 x", m="e4>n.lv 1, l1>n.lv .35", e4="0.0005 .026 0 .01 .4", fx="sat .35 .3 1; eq 3200 3 .8", note=33)
N("Camp Fire", "forest warm tube", "Tube warmth around a soft beater, for long and friendly passages.", o1="Sine .62", noise="Brown 0 w0", e4="0.0005 .035 0 .02 .5", m="e4>n.lv 1", v="mono pe30 vs.15 dr0", fx="dist tube .45 .7 4000; eq 300 -3 1")
N("Trail Marker", "forest tuned melodic", "The fall stops early, so the pitch of the tail is clear: tune it to the bass and it sings along.", o1="Sine .62", e3="0.0005 .032 0 .03 .9", e1="0.0005 .23 0 .05 .36", o2="Triangle 0 o4 s12", e4="0.0005 .01 0 .005 .5", m="e4>o2.lv .9", fx="sat .35 .5 1; eq 350 -5 1.2")

N = book("Deep Forest Kicks", **{**BASE, "note": 29}, e1="0.0006 .26 0 .06 .38", e3="0.0005 .085 0 .06 .84", e4="0.0005 .03 0 .015 .5", v="mono pe30 vs.12 dr0")
N("Underroot", "deep round dark", "Comes from under the ground: a slow fall and a beater wrapped in cloth.", o1="Sine .64", noise="Brown 0 w0", m="e4>n.lv 1", f1="LP24 2200 r0", fx="sat .45 .8 1; eq 250 -3 1")
N("Peat Hammer", "deep heavy soft", "A large hammer on wet peat: heavy, wide fall, no sting.", o1="Sine .64 f.08", e3="0.0005 .11 0 .07 .8", noise="Pink 0 w.1", m="e4>n.lv .9", f1="LP24 3000 r0", fx="sat .55 .8 1; eq 270 -4 1")
N("Blue Hour", "deep smooth long", "A smooth tail of a full eighth, for basses that enter late.", o1="Sine .64", e1="0.0006 .34 0 .08 .32", o2="Triangle 0 o4", e4="0.0005 .012 0 .008 .5", m="e4>o2.lv .8", fx="sat .35 .6 1; eq 300 -4 1")
N("Hollow Hill", "deep resonant wooden", "The hill is hollow: a short resonance a fifth above answers the beat.", o1="Sine .62", o2="Sine 0 o1 s7", e4="0.0005 .05 0 .03 .5", noise="Brown 0 w0", m="e4>o2.lv .6, e4>n.lv .8", fx="sat .45 .7 1; eq 420 2 1.5")
N("Ancient Trunk", "deep wide-body tribal", "A trunk as large as a room, struck with the flat of the hand.", o1="Sine .62", o2="@Hollow_Trunk 0 o1 p.2", e4="0.0005 .06 0 .03 .55", e1="0.001 .27 0 .06 .4", v="mono pe22 vs.25 dr0", m="e4>o2.lv .8", fx="sat .5 .8 1; eq 260 -3 1")
N("Low Tide", "deep sub minimal", "Almost only the fundamental. Give it a percussion to carry the attack.", o1="Sine .66", e3="0.0005 .05 0 .04 .88", o2="Sine 0 o3", e4="0.0005 .008 0 .005 .5", m="e4>o2.lv .6", v="mono pe26 vs.1 dr0", fx="sat .4 .9 1")

N = book("Organic Kicks", **BASE, e1="0.0006 .2 0 .05 .42", e3="0.0005 .065 0 .05 .8", e4="0.0005 .035 0 .02 .5", v="mono pe28 vs.25 dr.01")
N("Stretched Hide", "organic skin tribal", "An animal skin with its first two overtones, gone before the note settles.", o1="Sine .6", o2="Sine 0 s8 c-40", o3="Sine 0 s14", m="e4>o2.lv .8, e4>o3.lv .5, vel>v.pe 4st", fx="sat .45 .7 1; eq 420 2 1.2")
N("Gourd", "organic hollow short", "A dry calabash: all knock and a small belly.", o1="Sine .58", o2="@Seed_Pod 0 o2 p.3", e1="0.0005 .15 0 .04 .48", m="e4>o2.lv 1, nr>o2.p .2", fx="sat .4 .6 1; eq 620 3 1.3", note=33)
N("Wet Heart", "organic pulsing fleshy", "A heart with something extra in the second beat.", o1="Sine .62 f.15", noise="Brown 0 w0", e3="0.0005 .1 0 .06 .7", m="e4>n.lv 1, e4>o1.f .2", f1="LP24 2600 r.1", fx="sat .55 .9 1; eq 300 -3 1", seq=DUB)
N("Termite Drum", "organic gritty dusty", "Wood that has been eaten from the inside: dust flies out at every stroke.", o1="Sine .6", noise="Pink 0 t.4 w.2", o2="@Bark_Rub 0 o2 p.5", e4="0.0005 .045 0 .02 .6", m="e4>n.lv .8, e4>o2.lv .7, nr>o2.p .3", fx="sat .45 .7 1")
N("Cave Foot", "organic stomping low", "A bare foot in a cave, without the cave: the mix stays dry.", o1="Sine .64", noise="Pink 0 t-.2 w.1", e4="0.001 .05 0 .02 .5", v="mono pe18 vs.25 dr.01", m="e4>n.lv 1", fx="sat .55 .8 1; eq 240 -2 1", note=30)
N("Mandible", "organic insect clicky", "Two jaws closing on the front of the beat.", o1="Sine .6", o2="@Beetle_Click 0 o3 p.4", e4="0.0005 .018 0 .01 .5", m="e4>o2.lv 1, nr>o2.p .25", fx="sat .4 .4 1; eq 2600 3 .9")

N = book("Darkpsy Kicks", **BASE, e1="0.0005 .17 0 .045 .46", e3="0.0005 .05 0 .04 .88", e4="0.0005 .018 0 .01 .5", v="mono pe42 vs.1 dr0")
N("Night Watch", "dark balanced tight", "The everyday dark kick: tight, flat, quick to get out of the way.", o1="Sine .62", noise="White 0 t.8", m="e4>n.lv 1", fx="dist soft .4 .5 9000; eq 340 -5 1.1 1")
N("Hangman", "dark dry snapping", "The snap of the rope and the weight below it.", o1="Sine .62", o2="Saw 0 o4 s5", m="e4>o2.lv .9", e1="0.0005 .15 0 .04 .48", fx="dist asym .4 .45 8000; eq 1500 3 1")
N("Obsidian", "dark glassy hard", "Volcanic glass: a hard shine on a black body.", o1="Sine .62", o2="Sine 0 o4 s12 pmo:.3 x2", e4="0.0005 .012 0 .008 .5", m="e4>o2.lv 1", fx="sat .55 .3 1; eq 360 -5 1.2 2.5")
N("Vault", "dark heavy closed", "A steel door closing three floors down: weight, then silence.", o1="Sine .64", e1="0.0005 .21 0 .05 .44", noise="Brown 0 w0", m="e4>n.lv 1", e4="0.0005 .03 0 .015 .5", f1="LP24 3500 r0", fx="dist tube .5 .6 4500; comp -18 4 .006 3; eq 290 -4 1", note=30)
N("Scalpel", "dark sharp thin", "One incision at 4 kHz and a narrow body: for mixes that are already full.", o1="Sine .6", noise="White 0 t.95", e4="0.0005 .007 0 .004 .5", e1="0.0005 .13 0 .04 .5", m="e4>n.lv 1", fx="sat .45 .2 1; eq 4200 4 .9", note=32)

N = book("Fast Darkpsy Kicks", **{**BASE, "note": 33}, e1="0.0005 .11 0 .03 .52", e3="0.0005 .034 0 .03 .9", e4="0.0005 .012 0 .008 .5", v="mono pe44 vs.08 dr0")
N("Redline 170", "fast short tight", "Ninety milliseconds and out. Made for 165 to 180.", o1="Sine .62", noise="White 0 t.8", m="e4>n.lv 1", fx="dist soft .5 .55 9000; eq 360 -5 1.1 1")
N("Rabid Pulse", "fast nervous bouncing", "Rubber in the fall, nerves in the click.", o1="Sine .62", o2="Square 0 o4 s12", e3="0.0005 .045 0 .03 .75", m="e4>o2.lv .6", fx="dist soft .45 .5 9000; eq 400 -3 1", seq=ROLL)
N("Needle Drop", "fast clicky minimal", "Mostly click. At 180 the ear fills in the rest.", o1="Sine .6", o2="Sine 0 o4 s24 c0", e1="0.0005 .09 0 .025 .55", e4="0.0005 .01 0 .005 .5", m="e4>o2.lv 1", fx="sat .5 .3 1; eq 5000 3 .8")
N("Centipede Step", "fast light rolling", "Light enough to be written in sixteenths for a whole bar.", o1="Sine .6", noise="Pink 0 t.5", e1="0.0005 .1 0 .03 .55", m="e4>n.lv .9, vel>n.lv .2", fx="sat .5 .5 1; eq 320 -3 1", seq=seq("0 . . 0 0 . . . 0 . . 0 0 . 0 0", vel=[1, .8, 1, .7], gate=.7))
N("Bullet Train", "fast hard straight", "Straight, hard, on rails: the clip stays on for the whole note.", o1="Sine .62", o2="Triangle 0 o4", m="e4>o2.lv .9", fx="dist hard .55 .65 8500; eq 380 -4 1")
N("Short Fuse", "fast punchy compact", "Everything happens in the first thirty milliseconds, the fundamental included.", o1="Sine .64", noise="White 0 t.6", e3="0.0005 .024 0 .02 .9", e1="0.0005 .12 0 .03 .46", v="mono pe36 vs.08 dr0", m="e4>n.lv .9", fx="dist tube .5 .6 8000; eq 300 -4 1")

N = book("Hard Kicks", **BASE, e1="0.0005 .18 0 .045 .42", e3="0.0005 .05 0 .04 .86", e4="0.0005 .022 0 .012 .5", v="mono pe44 vs.08 dr0")
N("Sledge", "hard distorted heavy", "A hammer that has already broken two walls today.", o1="Sine .62", noise="White 0 t.6", m="e4>n.lv 1", fx="dist hard .65 .75 7500; eq 340 -4 1; comp -14 4 .004 1")
N("Skull Cracker", "hard mid knock aggressive", "The knock sits at 1 kHz and goes through everything.", o1="Sine .62", o2="Square 0 o4 s-3", m="e4>o2.lv .9, e4>o1.f .35", fx="dist asym .55 .6 8000; eq 1050 4 1.2")
N("Concrete", "hard flat dense", "Poured, dried, dropped: a dense block without decoration.", o1="Sine .64", e1="0.0005 .2 0 .045 .36", noise="Pink 0 w0", m="e4>n.lv 1", fx="mul .45 .5 .3; comp -20 6 .003 3; eq 300 -4 1")
N("Torn Speaker", "hard ripped dirty", "The cone is torn and nobody is going to replace it.", o1="Sine .62 f.15", e4="0.0005 .05 0 .02 .6", m="e4>o1.f .4", fx="dist fold .3 .5 6000; sat .6 .5 1; eq 320 -3 1")
N("Hydraulic", "hard machine pressing", "A press: the fall is slow, the landing is final.", o1="Sine .62 fm2:0", o2="Sine 0 x1.5", e3="0.0005 .09 0 .05 .78", e4="0.0005 .06 0 .03 .6", m="e4>o1.fm .2", fx="dist multi .55 .6 7000; eq 300 -3 1", seq=PUSH)
N("Blackout", "hard loud final", "Use it once and the lights go out. Use it all night and nobody will ask for them.", o1="Sine .62", o2="Saw 0 o4", noise="White 0 t.7", m="e4>o2.lv .5, e4>n.lv .8", fx="dist hard .5 .6 9000; comp -18 5 .005 3; eq 340 -5 1.1 2")
