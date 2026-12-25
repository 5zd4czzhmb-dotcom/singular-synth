"""Sounds built around the last three stages: Psychedelic Engine, Time & Volume patterns, Random Trigger."""
from dsl import P, psy, seq, trig, warp

MONO = dict(mode="Mono", glide=.02)
KBBB = seq(". 0 0 0 . 0 0 0 . 0 0 0 . 0 0 0", vel=[0, .75, .85, 1])
GATE = "1011011010110110"


def stutter(x):
    return x if x < 24 else 24 + (x % 4 if x < 28 else x % 2)


P("Rolling Third Eye", "Forest Bass", "psychedelic rolling moving", "Rolling forest bass through the Psychedelic Engine: the filter breathes with the bar while the lows stay solid.",
  o1=dict(wave="Saw", level=.85), sub=dict(level=.55, octave=0), f1=dict(type="LP 24", cut=340, res=.3, env=.3, drive=.25), e1=(.0006, .13, .45, .025), e2=(.0005, .08, 0, .03), v=dict(MONO, drift=0),
  extra=psy("Forest", .55, .6, .7, "1/4", 120), seq=KBBB)
P("Mind Eater", "Darkpsy Bass", "dark aggressive psychedelic", "A growl that never repeats exactly: Dark character, with a distortion burst and a glitch dropped in now and then.",
  o1=dict(wave="Saw", level=.85), o2=dict(wave="Square", oct=-1, level=.3), sub=dict(level=.5, octave=0), f1=dict(type="Ladder", cut=260, res=.35, env=.3, drive=.4), e1=(.0005, .12, .5, .02), e2=(.0005, .07, 0, .03), v=dict(MONO, drift=0),
  extra=psy("Dark", .65, .65, .6, "1/8", 110) | trig(("Glitch", "4 Bars", .8, .7, 1, .2), ("Distortion", "2 Bars", .5, .6, .5, .4), seed=7), seq=KBBB)
P("Liquid Serpent", "Acid Sounds", "acid squelch psychedelic", "Acid line pushed through the Acid character: a second, stepped resonance answers the first.",
  o1=dict(wave="Saw", level=.85), sub=dict(level=.35, octave=0), f1=dict(type="Acid", cut=300, res=.6, env=.3, drive=.35), e1=(.0008, .2, .6, .03), e2=(.0005, .13, 0, .05), v=dict(MONO, drift=.02, accent=.8),
  extra=psy("Acid", .7, .6, .8, "1/8", 100), seq=seq("0 0 12 0 . 0 3 0 0 . 7 10 0 0 -2 0", accent="x..x..x...x..x..", slide="..x...x....x....", vel=[.9, .6, .8, .7]))
P("Fold In Time", "Psychedelic Leads", "psychedelic hypnotic moving", "A held lead that stumbles into faster and faster repeats on the last beat of every bar.",
  o1=dict(wave="Saw", uni=3, det=9, level=.7), o2=dict(wave="Square", oct=1, level=.3), f1=dict(type="LP 24", cut=2200, res=.35, env=.1), e1=(.004, .3, .85, .12), length=3.3,
  mods=[("lfo1", "filter1.cutoff", .18)], l1=dict(sync=1, div="1/2"), fx=dict(delay=dict(mix=.18)), extra=warp(heard=stutter))
P("Gated Canopy", "Atmospheres", "organic wide hypnotic", "A wide pad cut into a forest gate by the volume pattern.",
  o1=dict(wave="Wavetable", A="Mycelium", pos=.35, uni=4, det=14, level=.7), o2=dict(wave="Triangle", oct=-1, level=.4), f1=dict(type="LP 12", cut=2600, res=.15), e1=(.4, .5, .9, 1.4), mods=[("lfo1", "osc1.position", .3)], l1=dict(rate=.12), fx=dict(reverb=dict(size=.7, mix=.3), chorus=dict(mix=.4)),
  extra=warp(level=lambda x: float(GATE[int(x // 2)]), smooth=.012, volume=.9))
P("Reversed Moss", "Organic Textures", "organic natural evolving", "Living texture in which every second beat plays backwards.",
  o1=dict(wave="Wavetable", A="Spore", pos=.5, level=.7, uni=2, det=8), noise=dict(type="Pink", level=.18), f1=dict(type="BP 24", cut=1300, res=.4), e1=(.02, .5, .8, .5), length=3.3, mods=[("random", "filter1.cutoff", .3), ("random", "osc1.position", .3)], fx=dict(reverb=dict(size=.6, mix=.28)),
  extra=warp(heard=lambda x: x if x % 16 < 8 else 2 * (x - x % 8) - x, smooth=.01) | psy("Organic", .5, .5, .7, "1/4", 60))
P("Signal From Below", "Alien Sounds", "metallic random unstable", "Alien character on a bare sine: all the harmonics you hear are made by the Psychedelic Engine.",
  o1=dict(wave="Sine", level=.9), o2=dict(wave="Sine", semi=7, level=.4), f1=dict(type="LP 12", cut=9000, res=.05), e1=(.01, .4, .8, .5), length=3, extra=psy("Alien", .75, .85, .9, "1/2", 30))
P("Poltergeist", "Experimental Sounds", "random glitch unstable", "Four kinds of accident take turns: scratch, pitch jump, reverse and tape stop. Change Variation for another sequence.",
  o1=dict(wave="Saw", level=.7, uni=2, det=10), o2=dict(wave="Pulse", pw=.3, oct=1, level=.35), f1=dict(type="LP 24", cut=1900, res=.4, env=.15), e1=(.002, .4, .8, .3), length=4.5,
  extra=trig(("Scratch", "Bar", .6, .8, 1, .5), ("Pitch Shift", "Beat", .3, .9, .5, .3), ("Reverse", "2 Bars", .7, .8, 1, .4), ("Tape Stop", "4 Bars", .8, 1, 1.5, .1), seed=42))
P("Pump Ritual", "Drones", "dark deep hypnotic", "A dark drone that pumps on every beat, ready to sit behind a kick.",
  o1=dict(wave="Saw", oct=-1, level=.7, uni=3, det=11), o2=dict(wave="Triangle", oct=-2, level=.6), f1=dict(type="LP 24", cut=700, res=.3, drive=.3), e1=(.2, .5, 1, 1), mods=[("lfo1", "filter1.cutoff", .22)], l1=dict(rate=.09), fx=dict(reverb=dict(size=.75, mix=.25)),
  extra=warp(level=lambda x: .04 + .96 * min(1, (x % 8) / 6) ** 1.4, smooth=.008) | psy("Dark", .35, .4, .5, "1/1", 90))
P("Ego Collapse", "Dark FX", "dark random aggressive", "Everything at once: Chaotic character, slices in time and random bursts. Hold a low note and let it fall apart.",
  o1=dict(wave="Wavetable", A="Rusted Thorn", pos=.5, level=.75), o2=dict(wave="Saw", oct=-1, level=.4), noise=dict(type="White", level=.08), f1=dict(type="LP 24", cut=3200, res=.3), e1=(.01, .5, .9, .8), length=3.4, mods=[("random", "osc1.position", .4)], fx=dict(reverb=dict(size=.7, mix=.25)),
  extra=psy("Chaotic", .7, .7, .9, "1/4", 70) | warp(heard=lambda x: [0, 0, 1, 3, 2, 4, 4, 1][int(x // 4)] * 4 + x % 4, time=.8) | trig(("Crush", "Bar", .6, .7, 1, .4), ("Ring Mod", "Bar", .5, .8, 1, .5), seed=13))
