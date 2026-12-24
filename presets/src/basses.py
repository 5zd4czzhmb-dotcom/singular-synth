from dsl import P, seq
KBBB = seq(". 0 0 0 . 0 0 0 . 0 0 0 . 0 0 0", vel=[0, .75, .85, 1])
MONO = {"mode": "Mono"}

F, D = "Forest Bass", "Darkpsy Bass"

P("Root System", F, "deep round rolling classic", "La basse forest ronde de référence : saw filtrée, sub solide, attaque courte.",
  o1=dict(wave="Saw", level=.8), sub=dict(level=.62, wave="Sine", octave=0), f1=dict(type="LP 24", cut=170, res=.22, env=.27, key=.3, drive=.2),
  e1=(.0008, .16, .55, .03), e2=(.0005, .11, 0, .05), v=dict(mode="Mono", drift=0, velsens=.35), fx=dict(sat=dict(drive=.35, warmth=.6), width=dict(width=1, monobass=180)), seq=KBBB)
P("Moss Roller", F, "soft deep hypnotic", "Triangle repliée et sub arrondi, pour rouler longtemps sans fatiguer.",
  o1=dict(wave="Triangle", fold=.32, level=.82), o2=dict(wave="Sine", oct=1, level=.32, src="Osc 1", pm=.3), sub=dict(level=.55, octave=0, wave="Rounded"),
  f1=dict(type="Ladder", cut=260, res=.3, env=.18, key=.4), e1=(.001, .2, .4, .04), e2=(.0005, .16, 0, .05, .4), v=dict(mode="Mono", drift=.02), fx=dict(sat=dict(drive=.28, warmth=.8)),
  seq=seq(". 0 0 0 . 0 0 -2 . 0 0 0 . 0 3 0", vel=[0, .8, .6, .95], gate=.6), mods=[("velocity", "osc1.fold", .12)])
P("Hollow Oak", F, "woody hollow organic", "Corps boisé creux : table Hollow Trunk et résonance fixe basse.",
  o1=dict(wave="Wavetable", A="Hollow Trunk", B="Swamp Reed", pos=.18, mix2=.25, level=.85), sub=dict(level=.6, octave=0), f1=dict(type="LP 24", cut=300, res=.42, env=.16, sat=.35),
  f2=dict(type="Notch", cut=620, res=.2, env=.2), e1=(.0008, .18, .3, .03), e2=(.0005, .07, 0, .04), v=dict(MONO, drift=.03), fx=dict(eq=dict(midfreq=210, midgain=3, midq=1.4)),
  seq=seq(". 0 0 0 . 0 0 0 . 0 0 0 . 0 5 3", vel=[0, .7, .85, .9]), mods=[("noterandom", "osc1.position", .06)])
P("Undergrowth", F, "evolving moving organic", "Basse évolutive : la position de table et le cutoff dérivent sur huit mesures.",
  o1=dict(wave="Wavetable", A="Mycelium", B="Black Sap", pos=.2, level=.82), sub=dict(level=.6, octave=0), f1=dict(type="LP 24", cut=240, res=.3, env=.24, drive=.3),
  l1=dict(wave="Sine", sync=1, div="8/1"), l2=dict(wave="Triangle", sync=1, div="4/1", phase=.25), e1=(.0008, .17, .45, .03), e2=(.0005, .1, 0, .05), v=dict(MONO, drift=0),
  mods=[("lfo1", "filter1.cutoff", .09), ("lfo2", "osc1.position", .22), ("lfo1", "osc1.tablemix", .4)], fx=dict(sat=dict(drive=.4, warmth=.5), width=dict(width=1.1, monobass=200)), seq=KBBB)
P("Peat Bog", F, "dark sub muffled", "Tourbière : presque tout en sub, avec un claquement de filtre très court.",
  o1=dict(wave="Square", level=.6), sub=dict(level=.85, octave=0, wave="Rounded"), f1=dict(type="LP 36", cut=120, res=.15, env=.3, key=.2), e1=(.0015, .22, .7, .04, .4), e2=(.0005, .035, 0, .03),
  v=dict(MONO, drift=0), fx=dict(multi=dict(lowdrive=.3, middrive=.25, highdrive=0, highgain=-8)), seq=seq(". 0 . 0 . 0 0 . . 0 . 0 . 0 0 -5", gate=.8))
P("Fern Pulse", F, "plucky bouncy pwm", "PWM lente et enveloppe élastique, attaque bien lisible au-dessus du kick.",
  o1=dict(wave="Pulse", pw=.32, level=.8), o2=dict(wave="Saw", fine=-6, level=.35, phase=.25), sub=dict(level=.5, octave=0), f1=dict(type="LP 24", cut=200, res=.48, env=.3, drive=.15),
  l1=dict(wave="Triangle", rate=.13), e1=(.0006, .12, .25, .03), e2=(.0005, .085, 0, .04, .75), v=dict(MONO, drift=.02), mods=[("lfo1", "osc1.pw", .16)], seq=KBBB, fx=dict(comp=dict(threshold=-16, ratio=3, attack=.008, makeup=2)))
P("Tree Frog Bass", F, "vowel organic talking", "Formant court en parallèle d'un grave propre : la basse coasse sans perdre le sub.",
  o1=dict(wave="Saw", level=.8), sub=dict(level=.72, octave=0), f1=dict(type="LP 24", cut=260, res=.2, env=.15), f2=dict(type="Formant", cut=640, res=.55, env=.12, morph=.15), route="Parallel",
  e1=(.001, .16, .35, .03), e2=(.0005, .09, 0, .04), g=dict(stepdiv="1/16", stepsmooth=.15), steps=[-.8, .2, .9, -.3, .5, -1, .1, .7], mods=[("steps", "filter2.morph", .4)], v=dict(MONO, drift=.02), seq=KBBB, fx=dict(sat=dict(drive=.3)))
P("Mist Walker", F, "minimal deep clean", "Sinus en modulation de phase légère, minimal et profond.",
  o1=dict(wave="Sine", src="Osc 2", pm=.34, level=.9), o2=dict(wave="Sine", oct=1, level=0), sub=dict(level=.35, octave=0), f1=dict(type="LP 12", cut=1800, res=.05), e1=(.001, .2, .35, .04), e2=(.0005, .06, 0, .03),
  v=dict(MONO, drift=0), mods=[("env2", "osc1.pm", .3), ("velocity", "osc1.pm", .08)], seq=seq(". 0 0 0 . 0 0 0 . 0 0 3 . 0 -2 0", vel=[0, .6, .75, .95]))

P("Black Marrow", D, "aggressive driven rolling", "Darkpsy franche : saw poussée dans un ladder saturé puis distorsion multibande.",
  o1=dict(wave="Saw", level=.85), o2=dict(wave="Saw", oct=1, level=.3, fine=4), sub=dict(level=.55, octave=0), f1=dict(type="Ladder", cut=210, res=.42, env=.33, drive=.55, sat=.3),
  e1=(.0006, .13, .5, .02), e2=(.0005, .07, 0, .03), v=dict(MONO, drift=0), fx=dict(multi=dict(lowdrive=.2, middrive=.55, highdrive=.35, split1=150), width=dict(width=1.1, monobass=200)), seq=KBBB)
P("Gravel Throat", D, "growl fm aggressive", "Growl FM : l'oscillateur 2 module la fréquence du 1, l'enveloppe referme l'index.",
  o1=dict(wave="Sine", src="Osc 2", fm=.42, level=.88), o2=dict(wave="Triangle", oct=0, semi=7, level=0, src="Osc 1", pm=.35), sub=dict(level=.6, octave=0), f1=dict(type="LP 24", cut=900, res=.25, env=.12, drive=.4),
  e1=(.0006, .14, .5, .025), e2=(.0005, .08, .1, .03), v=dict(MONO, drift=0), mods=[("env2", "osc1.fm", .28), ("accent", "osc1.fm", .1)], fx=dict(dist=dict(algo="Bark", drive=.35, tone=5000, mix=.6)), seq=KBBB)
P("Nerve Root", D, "fm metallic fast", "FM nerveuse rapport 3:1, courte, pensée pour 160 BPM et plus.",
  o1=dict(wave="Sine", src="Osc 2", pm=.5, level=.86), o2=dict(wave="Sine", oct=1, semi=7, level=0), o3=dict(wave="Saw", level=.3), sub=dict(level=.6, octave=0), f1=dict(type="LP 24", cut=520, res=.35, env=.22),
  e1=(.0005, .09, .3, .02), e2=(.0005, .05, 0, .02, .8), v=dict(MONO, drift=0), mods=[("env2", "osc1.pm", .25), ("noterandom", "osc2.fine", .04)],
  seq=seq(". 0 0 0 . 0 0 0 . 0 0 0 . 0 0 0", vel=[0, .85, .7, 1], gate=.42), fx=dict(sat=dict(drive=.5, warmth=.3)))
P("Tar Pit", D, "thick folded saturated", "Sinus repliée épaisse comme du goudron, saturation tube.",
  o1=dict(wave="Wavetable", A="Black Sap", pos=.3, level=.85), sub=dict(level=.6, octave=0, wave="Triangle"), f1=dict(type="LP 24", cut=330, res=.2, env=.2, sat=.6), e1=(.001, .2, .6, .03), e2=(.0005, .13, 0, .05),
  v=dict(MONO, drift=.02), mods=[("env2", "osc1.position", .35)], fx=dict(dist=dict(algo="Tube", drive=.42, tone=3800, bias=.2), eq=dict(lowfreq=70, lowgain=2, highgain=-3)), seq=KBBB)
P("Acid Grave", D, "acid resonant slide", "Basse acide funèbre avec accents et slides.",
  o1=dict(wave="Saw", level=.85), sub=dict(level=.42, octave=0), f1=dict(type="Acid", cut=190, res=.72, env=.28, drive=.45), e1=(.0008, .2, .6, .03), e2=(.0005, .12, 0, .05), v=dict(MONO, drift=.02, accent=.8),
  fx=dict(dist=dict(algo="Asymmetric", drive=.3, tone=7000, mix=.7)), seq=seq("0 0 12 0 . 0 3 0 0 . 0 10 0 0 -2 0", accent="x..x..x...x..x..", slide="..x...x....x....", vel=[.9, .6, .8, .7]))
P("Razor Bark", D, "hard clipped bright", "Attaque en lame de rasoir : hard clip et pulse étroite.",
  o1=dict(wave="Pulse", pw=.18, level=.8), o2=dict(wave="Square", oct=-1, level=.4), sub=dict(level=.45, octave=0), f1=dict(type="LP 36", cut=420, res=.38, env=.28, drive=.35), e1=(.0005, .11, .4, .02), e2=(.0005, .055, 0, .02),
  v=dict(MONO, drift=0), fx=dict(dist=dict(algo="Hard Clip", drive=.45, tone=9000, mix=.65), comp=dict(threshold=-14, ratio=5, attack=.004, release=.06)), seq=KBBB)
P("Possessed", D, "evolving formant experimental", "Voix possédée : formants pilotés par le séquenceur de pas et le hasard.",
  o1=dict(wave="Wavetable", A="Root Throat", B="Rusted Thorn", pos=.4, mix2=.3, level=.85), sub=dict(level=.68, octave=0), f1=dict(type="LP 24", cut=700, res=.35, env=.18, drive=.3), f2=dict(type="Formant", cut=560, res=.6, mix=.55, morph=.4),
  e1=(.0008, .15, .5, .02), e2=(.0005, .08, 0, .03), g=dict(stepdiv="1/16", stepsmooth=.05, rndrate=1), steps=[1, -.2, .5, -.9, .1, .8, -.6, .3, -1, .6, 0, .9, -.4, .2, -.7, .4],
  mods=[("steps", "filter2.morph", .35), ("random", "osc1.position", .25), ("steps", "osc1.tablemix", .2)], v=dict(MONO, drift=.03), fx=dict(sat=dict(drive=.5)), seq=KBBB)
P("Ritual Sub", D, "sub kick-like pitch", "Impact de hauteur très court suivi d'un sub pur, pour les breaks et les fins de phrase.",
  o1=dict(wave="Sine", level=.9), o2=dict(wave="Triangle", oct=1, level=.3), noise=dict(type="Brown", level=.2), f1=dict(type="LP 24", cut=300, res=.1, env=.35), e1=(.0005, .5, .3, .1), e2=(.0005, .03, 0, .03), e3=(.0005, .06, 0, .03),
  v=dict(MONO, pitchenv=19, drift=0), fx=dict(sat=dict(drive=.45, warmth=.7)), seq=seq("0 . . . . . 0 . . . 0 . . -3 . .", gate=.95))
