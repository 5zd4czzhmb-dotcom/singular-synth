from dsl import P, seq
PL, OL, FM, AC, PK = "Psychedelic Leads", "Organic Leads", "FM Leads", "Acid Sounds", "Plucks"

P("Third Eye", PL, "hypnotic squelch delay", "Hypnotic hard-sync lead swept by a synced LFO.", note=57,
  o1=dict(wave="Saw", src="Osc 2", sync=1, semi=9, level=.75, uni=3, det=8), o2=dict(wave="Saw", level=.35), f1=dict(type="LP 24", cut=1500, res=.45, env=.15), e1=(.002, .3, .5, .12), e2=(.001, .2, 0, .1),
  l1=dict(wave="Sine", sync=1, div="1/2"), l2=dict(wave="Triangle", sync=1, div="4/1"), mods=[("lfo1", "osc1.coarse", .16), ("lfo2", "filter1.cutoff", .12)], v=dict(mode="Legato", glide=.05),
  fx=dict(phaser=dict(rate=.1, feedback=.5, mix=.5), delay=dict(division="1/8D", feedback=.5, mix=.28), reverb=dict(decay=3, mix=.16)))
P("Spiral Mantis", PL, "arp gated stepped", "Quantised motif: the steps transpose the oscillator in semitones.", note=57, length=3,
  o1=dict(wave="Wavetable", A="Fracture", pos=.35, level=.8), o2=dict(wave="Square", oct=1, level=.22, fine=7), f1=dict(type="Ladder", cut=1900, res=.4, env=.1), e1=(.001, .3, .7, .1), l1=dict(wave="Rev Saw", sync=1, div="1/16", smooth=.08),
  g=dict(stepdiv="1/16", stepsmooth=0), steps=[0, 0, .25, 0, -.42, 0, .5, .25, 0, -.17, 0, .58, 0, .25, -.42, 0], mods=[("steps", "osc1.coarse", .5), ("steps", "osc2.coarse", .5), ("lfo1", "filter1.cutoff", .14), ("lfo1", "voice.level", .2)],
  fx=dict(delay=dict(division="1/8D", feedback=.55, mix=.3), flanger=dict(mix=.35, feedback=-.5)))
P("Melting Oracle", PL, "pitch bend liquid", "Melting notes: a long pitch envelope and a late vibrato.", note=60,
  o1=dict(wave="Square", level=.7, uni=2, det=10), o2=dict(wave="Triangle", oct=-1, level=.5, src="Osc 1", pm=.2), f1=dict(type="LP 24", cut=2400, res=.35, key=.4), e1=(.006, .5, .7, .3), e3=(.0005, .9, 0, .3, .3), e4=(1.2, 1, 1, .3),
  l3=dict(wave="Sine", rate=5.5), mods=[("lfo3", "voice.pitch", .012), ("env4", "filter1.resonance", .3)], v=dict(mode="Legato", glide=.12, pitchenv=-7), fx=dict(chorus=dict(mix=.5), delay=dict(division="1/4T", feedback=.5, mix=.3), reverb=dict(mix=.2)))
P("Kaleido Saw", PL, "wide supersaw hypnotic", "A wall of detuned saws opened by a deep phaser, dark in spite of its size.", note=57,
  o1=dict(wave="Saw", uni=7, det=26, spread=1, level=.75, prand=1), o2=dict(wave="Saw", oct=-1, uni=3, det=12, level=.45, prand=1), f1=dict(type="LP 24", cut=1300, res=.25, env=.18, key=.3), e1=(.004, .6, .7, .25), e2=(.002, .5, .2, .3),
  l1=dict(wave="Triangle", sync=1, div="2/1"), mods=[("lfo1", "filter1.cutoff", .1), ("lfo1", "fx.phaser.center", .2)], fx=dict(phaser=dict(stages=8, feedback=.6, mix=.7, depth=.4), reverb=dict(mix=.22, decay=4), width=dict(width=1.4)))
P("Hex Sequence", PL, "talking vowel rhythmic", "Rhythmic vowels in dotted eighths, almost a language.", note=52,
  o1=dict(wave="Saw", level=.8, uni=2, det=9), o2=dict(wave="Pulse", pw=.2, oct=1, level=.3), f1=dict(type="Formant", cut=1100, res=.65, morph=.2), l1=dict(wave="Custom", sync=1, div="1/2"), l2=dict(wave="Sine", sync=1, div="1/8D"),
  shape={1: [-1, -.2, .9, .3, -.7, .5, 1, -.4]}, mods=[("lfo1", "filter1.morph", .45), ("lfo2", "voice.level", .15)], e1=(.003, .4, .8, .12), fx=dict(dist=dict(algo="Soft Clip", drive=.25, mix=.5), delay=dict(division="1/8D", mix=.32, feedback=.5)))
P("Lucid Wire", PL, "thin resonant screaming", "A burning wire: a band-pass filter close to self-oscillation.", note=64,
  o1=dict(wave="Saw", level=.8), o2=dict(wave="Saw", fine=9, level=.6), f1=dict(type="BP 24", cut=1500, res=.78, env=.14, drive=.5, key=.6), e1=(.002, .3, .75, .15), e2=(.04, .35, .2, .2), l1=dict(wave="Sine", rate=.27), l2=dict(wave="Sine", rate=6.2),
  mods=[("lfo1", "filter1.cutoff", .1), ("lfo2", "voice.pitch", .008), ("wheel", "filter1.cutoff", .2)], v=dict(mode="Legato", glide=.07), fx=dict(dist=dict(algo="Tube", drive=.4, tone=8000), delay=dict(mix=.3, division="1/8T", feedback=.55), reverb=dict(mix=.15)))

P("Swamp Flute", OL, "breath wind natural", "Marsh flute: hollow reed, real filtered breath, irregular vibrato.", note=64,
  o1=dict(wave="Wavetable", A="Swamp Reed", pos=.12, level=.75), o2=dict(wave="Sine", oct=1, level=.25), noise=dict(type="Pink", level=.34, tone=.3, width=.3), f1=dict(type="LP 12", cut=2600, res=.3, key=.5), e1=(.05, .4, .75, .2), e4=(.0005, .09, .15, .1),
  g=dict(rndrate=4.5, rndsmooth=1), mods=[("random", "voice.pitch", .006), ("env4", "noise.level", .25), ("random", "osc1.position", .15), ("velocity", "filter1.cutoff", .1)], v=dict(mode="Legato", glide=.04, drift=.2), fx=dict(reverb=dict(mix=.3, decay=4, damp=.6), delay=dict(mix=.15)))
P("Night Bird", OL, "chirp call animal", "Call of a night bird: the pitch jumps, then falls back.", note=76,
  o1=dict(wave="Sine", src="Osc 2", pm=.18, level=.85), o2=dict(wave="Sine", oct=1, level=0), f1=dict(type="BP 12", cut=850, res=.2, key=.8), e1=(.01, .22, .2, .12), e3=(.03, .12, .1, .08), e4=(.0005, .4, 0, .1),
  l1=dict(wave="Triangle", rate=17, retrig=1), mods=[("lfo1", "voice.pitch", .05), ("noterandom", "voice.pitchenv", .12), ("env4", "lfo1.rate", .1)], v=dict(pitchenv=9, level=1), fx=dict(delay=dict(division="1/4", mix=.32, feedback=.5, tone=3000), reverb=dict(mix=.4, size=.9, decay=6, damp=.5)))
P("Vine Whisper", OL, "soft breathy evolving", "A soft stem that whispers, with a wandering table position.", note=60,
  o1=dict(wave="Wavetable", A="Moon Bloom", B="Lichen", pos=.3, mix2=.3, level=.7, uni=3, det=9, prand=1), noise=dict(type="White", level=.16, tone=.5), f1=dict(type="LP 24", cut=1700, res=.25, key=.3), e1=(.08, .8, .7, .5),
  g=dict(rndrate=.8), mods=[("random", "osc1.position", .4), ("random", "filter1.cutoff", .08)], v=dict(drift=.3), fx=dict(chorus=dict(mix=.4), reverb=dict(mix=.35, decay=5)))
P("Bone Pipe", OL, "hollow ritual flute", "Bone pipe: a positive comb tuned to the note and excited by breath.", note=57,
  o1=dict(wave="Noise", oct=3, level=.35), noise=dict(type="Pink", level=.55, tone=.1, width=.2), f1=dict(type="Comb +", cut=261.6, res=.93, key=1, morph=.45), f2=dict(type="LP 12", cut=3800, res=.1), e1=(.06, .5, .8, .25), e4=(.001, .08, .4, .1),
  mods=[("env4", "noise.level", .3), ("random", "filter1.cutoff", .004)], g=dict(rndrate=5, rndsmooth=1), v=dict(mode="Mono"), fx=dict(reverb=dict(mix=.35, decay=4.5, damp=.6)))
P("Toad Choir", OL, "croak voices swamp", "A choir of toads: low formants, each note takes a vowel at random.", note=45,
  o1=dict(wave="Pulse", pw=.12, level=.8, uni=2, det=14, prand=.5), f1=dict(type="Formant", cut=780, res=.7, morph=.6), e1=(.004, .18, .45, .1), e3=(.0005, .1, 0, .05), l1=dict(wave="Rev Saw", rate=23, retrig=1),
  mods=[("noterandom", "filter1.morph", .4), ("lfo1", "voice.level", .3), ("noterandom", "voice.pitch", .02)], v=dict(pitchenv=5, drift=.4), fx=dict(reverb=dict(mix=.22, decay=2.5), delay=dict(mix=.18, division="1/8T")))

P("Serpent Tongue", FM, "fm bright cutting", "Classic 1:2 FM with a lively index, hissing and precise.", note=60,
  o1=dict(wave="Sine", src="Osc 2", fm=.45, level=.8), o2=dict(wave="Sine", oct=1, level=0), o3=dict(wave="Triangle", oct=-1, level=.35), e1=(.002, .35, .6, .12), e2=(.001, .25, .25, .1), f1=dict(type="LP 12", cut=9000, res=.1), l1=dict(wave="Sine", sync=1, div="1/4D"),
  mods=[("env2", "osc1.fm", .25), ("lfo1", "osc1.fm", .12)], v=dict(mode="Legato", glide=.04), fx=dict(delay=dict(division="1/8D", mix=.28), reverb=dict(mix=.15)))
P("Glass Hornet", FM, "metallic inharmonic buzzing", "Inharmonic 3.5:1 ratio, a hornet made of glass.", note=57,
  o1=dict(wave="Sine", src="Osc 2", pm=.42, level=.7, uni=2, det=7), o2=dict(wave="Sine", oct=2, semi=-2, fine=31, level=0, src="Osc 3", pm=.3), o3=dict(wave="Sine", semi=5, level=0), f1=dict(type="HP 12", cut=220, res=.1), e1=(.001, .4, .4, .15), e2=(.0005, .18, .1, .1),
  l2=dict(wave="Triangle", rate=.2), mods=[("env2", "osc1.pm", .25), ("lfo2", "osc2.fine", .15)], fx=dict(chorus=dict(mix=.35), delay=dict(division="1/8", mix=.25), reverb=dict(mix=.2, decay=3.5)))
P("Iron Orchid", FM, "bell dark detuned", "A cracked iron bell, two carriers beating against each other.", note=60,
  o1=dict(wave="Sine", src="Osc 3", pm=.4, level=.7), o2=dict(wave="Sine", semi=0, fine=8, level=.6, src="Osc 3", pm=.32, pan=.4), o3=dict(wave="Sine", oct=1, semi=6, level=0), e1=(.001, 1.6, 0, .8), e2=(.0005, .7, 0, .4), f1=dict(type="LP 12", cut=6500),
  mods=[("env2", "osc1.pm", .2), ("env2", "osc2.pm", .25), ("velocity", "osc1.pm", .1)], fx=dict(phaser=dict(mix=.4, rate=.07), reverb=dict(mix=.35, decay=6, damp=.4)))
P("Neuro Sprout", FM, "growl rhythmic modern", "A crossed FM loop chopped by a drawn LFO shape.", note=48,
  o1=dict(wave="Sine", src="Osc 2", fm=.35, level=.82), o2=dict(wave="Sine", semi=0, level=.2, src="Osc 1", fm=.35), f1=dict(type="LP 24", cut=1800, res=.4, drive=.4), l1=dict(wave="Custom", sync=1, div="1/4", smooth=.05), shape={1: [1, .2, -.6, .8, -1, -.2, .6, -.8]},
  mods=[("lfo1", "osc1.fm", .28), ("lfo1", "filter1.cutoff", .12)], e1=(.002, .3, .85, .08), v=dict(mode="Legato", glide=.06), fx=dict(multi=dict(middrive=.55, highdrive=.4), width=dict(width=1.3), delay=dict(mix=.14)))
P("Dryad Bell Lead", FM, "pure mystical", "Dark crystalline lead whose bell partials die away.", note=69,
  o1=dict(wave="Sine", src="Osc 2", pm=.25, level=.8), o2=dict(wave="Sine", oct=2, level=0), o3=dict(wave="Wavetable", A="Glass Moth", pos=.2, level=.22, oct=-1), e1=(.002, .9, .25, .5), e2=(.0005, .3, 0, .2), f1=dict(type="LP 12", cut=7000), mods=[("env2", "osc1.pm", .2), ("lfo3", "osc3.position", .3)],
  fx=dict(delay=dict(division="1/4D", mix=.35, feedback=.55, tone=3500), reverb=dict(mix=.35, decay=7, size=.85)))

ACIDSEQ = seq("0 0 12 0 3 0 0 10 0 -2 0 12 0 0 7 5", accent="x..x..x...x..x..", slide="..x...x....x..x.", vel=[.8, .6, .9, .7])
P("Toxic 3O3", AC, "303 classic squelch", "The canonical acid line: saw and diode filter.", note=45, o1=dict(wave="Saw", level=.9), f1=dict(type="Acid", cut=320, res=.82, env=.3, drive=.3), e1=(.001, .3, .6, .03), e2=(.0005, .2, 0, .1), v=dict(mode="Mono", accent=.9, drift=.02),
  fx=dict(dist=dict(algo="Tube", drive=.35, tone=9000), delay=dict(division="1/8D", mix=.2)), seq=ACIDSEQ)
P("Acid Lichen", AC, "square rubbery", "Rubbery square, with a resonance that breathes over four bars.", note=45, o1=dict(wave="Square", level=.85), f1=dict(type="Acid", cut=260, res=.7, env=.34, drive=.2), l1=dict(wave="Sine", sync=1, div="4/1"), e1=(.001, .25, .5, .04), e2=(.0005, .14, 0, .06),
  mods=[("lfo1", "filter1.cutoff", .16), ("lfo1", "filter1.resonance", .12)], v=dict(mode="Mono", accent=.7), fx=dict(phaser=dict(mix=.3), delay=dict(mix=.18, division="1/8T")), seq=seq("0 . 0 12 . 0 -5 0 0 . 3 0 . 7 0 .", accent="...x..x...x.....", slide="..x..........x.."))
P("Burning Sap", AC, "distorted screaming", "Burnt acid: a wavefolder after a pushed filter.", note=45, o1=dict(wave="Saw", level=.9), o2=dict(wave="Pulse", pw=.3, oct=-1, level=.4), f1=dict(type="Acid", cut=420, res=.88, env=.26, drive=.6), e1=(.001, .3, .7, .04), e2=(.0005, .17, 0, .08), v=dict(mode="Mono", accent=1),
  fx=dict(dist=dict(algo="Wavefold", drive=.4, tone=7500, mix=.7), comp=dict(threshold=-18, ratio=6), delay=dict(mix=.15)), seq=ACIDSEQ)
P("Slow Venom", AC, "slow evolving sinister", "Slow venom: a ladder filter that opens over eight bars.", note=41, o1=dict(wave="Saw", level=.85, uni=2, det=6), sub=dict(level=.4, octave=0), f1=dict(type="Ladder", cut=350, res=.75, env=.15, key=.3), l1=dict(wave="Triangle", sync=1, div="8/1"), e1=(.002, .4, .8, .08), e2=(.0005, .3, .1, .1),
  mods=[("lfo1", "filter1.cutoff", .22)], v=dict(mode="Legato", glide=.09), fx=dict(sat=dict(drive=.4), delay=dict(division="1/4T", mix=.25, feedback=.6)), seq=seq("0 0 0 1 0 0 -4 0 0 0 7 6 0 0 1 0", slide="...x..x...xx..x.", gate=.8))
P("Twin Fangs", AC, "dual filter resonant", "Two resonant filters in parallel that cross each other.", note=48, o1=dict(wave="Saw", level=.85), o2=dict(wave="Square", fine=-7, level=.4), f1=dict(type="Acid", cut=500, res=.75, env=.24), f2=dict(type="BP 24", cut=1800, res=.75, env=-.16), route="Parallel", e1=(.001, .28, .55, .06), e2=(.0005, .22, 0, .1), l1=dict(wave="Sine", sync=1, div="2/1"),
  mods=[("lfo1", "filter1.cutoff", .1), ("lfo1", "filter2.cutoff", -.12)], v=dict(mode="Mono", accent=.8), fx=dict(dist=dict(algo="Asymmetric", drive=.3), delay=dict(mix=.22)), seq=ACIDSEQ)
P("Acid Mosquito", AC, "high thin nervous", "Very high, nervous acid with a resonant high-pass in series.", note=69, o1=dict(wave="Saw", level=.85), f1=dict(type="Acid", cut=900, res=.85, env=.24, drive=.4), f2=dict(type="HP 24", cut=500, res=.4), e1=(.001, .15, .4, .04), e2=(.0005, .09, 0, .05), l2=dict(wave="Sine", rate=9), mods=[("lfo2", "voice.pitch", .01)],
  v=dict(mode="Mono", accent=.9, glide=.02), fx=dict(crush=dict(bits=9, rate=16000, mix=.4), delay=dict(division="1/16D", mix=.3, feedback=.6), reverb=dict(mix=.12)), seq=seq("0 12 0 3 0 0 15 0 -2 0 12 0 7 0 0 10", accent=".x....x...x...x.", slide=".x....x.......x.", gate=.45))

P("Dew Drop", PK, "water small clean", "A dew drop: a fast pitch jump and a long wet tail.", note=72, o1=dict(wave="Sine", level=.9), o2=dict(wave="Sine", oct=1, semi=7, level=.2), e1=(.0008, .18, 0, .15), e3=(.0005, .05, 0, .04), v=dict(pitchenv=-14, drift=.1), mods=[("noterandom", "voice.pitchenv", .08)], f1=dict(type="LP 12", cut=8000),
  fx=dict(delay=dict(division="1/8D", mix=.4, feedback=.6, tone=4000), reverb=dict(mix=.4, decay=5, size=.8)))
P("Twig Snap", PK, "wood short percussive", "A snapped twig: very dry wooden pluck.", note=60, o1=dict(wave="Wavetable", A="Hollow Trunk", pos=.5, level=.85), noise=dict(type="Crackle", level=.5), v=dict(level=1), f1=dict(type="LP 24", cut=1100, res=.5, env=.34, key=.5), e1=(.0005, .11, 0, .06), e2=(.0005, .045, 0, .04), mods=[("noterandom", "osc1.position", .2), ("velocity", "filter1.cutoff", .1)],
  fx=dict(delay=dict(division="1/16D", mix=.2, feedback=.35), reverb=dict(mix=.14, size=.3, decay=1.2)))
P("Resin String", PK, "karplus string dark", "Resin string: a tuned comb excited by a short burst of noise.", note=45, o1=dict(wave="Saw", level=.3), noise=dict(type="White", level=.8, tone=-.15), e4=(.0005, .012, 0, .01), f1=dict(type="Comb +", cut=261.6, res=.97, key=1, morph=.5), f2=dict(type="LP 12", cut=4200), e1=(.0005, 1.4, 0, .5), e2=(.0005, .02, 0, .02),
  mods=[("env4", "noise.level", .3), ("env2", "osc1.level", .3)], fx=dict(chorus=dict(mix=.25), delay=dict(mix=.22, division="1/8D"), reverb=dict(mix=.2)))
P("Mushroom Bounce", PK, "psy bouncy fun", "Springy pluck with a rising resonance.", note=57, o1=dict(wave="Pulse", pw=.35, level=.8), o2=dict(wave="Saw", oct=1, level=.3, fine=6), f1=dict(type="LP 24", cut=2200, res=.72, env=-.24, key=.4), e1=(.0008, .24, 0, .1), e2=(.0005, .14, 0, .1), fx=dict(phaser=dict(mix=.35), delay=dict(division="1/8D", mix=.32, feedback=.5), reverb=dict(mix=.12)))
P("Black Harp", PK, "melodic gothic wide", "Black harp: a glass attack and a wide body.", note=57, o1=dict(wave="Wavetable", A="Glass Moth", B="Moon Bloom", pos=.35, mix2=.4, level=.7, uni=3, det=7, prand=.6), o2=dict(wave="Triangle", oct=-1, level=.45), f1=dict(type="LP 24", cut=900, res=.2, env=.24, key=.5), e1=(.001, .8, 0, .5), e2=(.0005, .4, 0, .3),
  fx=dict(chorus=dict(mix=.35), delay=dict(division="1/4D", mix=.25), reverb=dict(mix=.32, decay=5)))
