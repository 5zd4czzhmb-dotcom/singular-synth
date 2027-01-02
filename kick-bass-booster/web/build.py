#!/usr/bin/env python3
"""Puts the interface together as self-contained pages. Usage: build.py <output folder> [table.json] [kick | bass]
plugin.html is what the VST3 embeds. With kbb.wasm in the folder and the table (kbb_render --table), index.html is the web version.
With kick or bass they are the pages of KICK BOOSTER or BASS BOOSTER: the same interface with one half, see solo()."""
import base64, json, pathlib, sys
here = pathlib.Path(__file__).parent; PARTS = ("kick", "bass"); part = sys.argv[-1] if len(sys.argv) > 2 and sys.argv[-1] in PARTS else ""; args = [a for a in sys.argv[1:] if a not in PARTS]; out = pathlib.Path(args[0]); out.mkdir(parents=True, exist_ok=True); read = lambda n: (here / n).read_text("utf-8")
b64 = lambda p: base64.b64encode(p.read_bytes()).decode(); uri = lambda n, t: f"data:{t};base64,{b64(here / 'art' / n)}"
skull, title, tail = ("skull-raptor.webp" if part == "kick" else "skull.webp"), (f"title-{part}.webp" if part else "title.webp"), ("-raptor" if part == "kick" else "")
art = {"ART_TITLE": uri(title, "image/webp"), "ART_SKULL": uri(skull, "image/webp"), "ART_SCENE": uri(f"scene{tail}.webp", "image/webp"), "ART_FLOW": uri(f"flow{tail}.webp", "image/webp"), "ART_FOG": uri("fog.webp", "image/webp"), "ART_TEXTURE": uri("texture.webp", "image/webp"), "ART_FRAME": uri("frame.webp", "image/webp"), "ART_STRIP": uri("strip.webp", "image/webp"), "url(FONT)": f"url({uri('saira-latin.woff2', 'font/woff2')})"}
def solo(page, part):
    """One half of the interface. Every change names the text it replaces, so that a change of index.html that breaks one is seen here."""
    def put(old, new, count=1):
        nonlocal page; assert page.count(old) == count, (page.count(old), old); page = page.replace(old, new)
    kick, name = part == "kick", f"{part.title()} Booster"
    put("<title>Kick Bass Booster</title>", f"<title>{name}</title>"); put('alt="Kick Bass Booster"', f'alt="{name}"'); put("<body>", f'<body class="only only-{part}">')
    put('class="star-page">SMART MIX', ">MIX"); put("Save this pair", f"Save this {part}"); put(f"Choose another {part}. The {'bass' if kick else 'kick'} does not change", f"Choose another {part}")
    if kick: put('alt="Tyrannosaurus skull"', 'alt="Raptor skull" data-move="ART_MOVE" data-light="ART_LIGHT"')
    knobs = "k_round:Round k_sub:Sub k_click:Click k_texture:Noise k_body:Body" if kick else "b_res:Reso b_fenv:Envelope b_flfo:LFO b_move:Movement b_sub:Sub"
    legend = '<span>20 Hz</span><span>Spectrum</span><span>20 kHz</span>' if kick else '<span>20 Hz</span><span>Spectrum and filter</span><span>20 kHz</span>'
    second = f'''<article class="panel second {part}"><div class="head"><h2>TONE</h2><span id="secondNote"></span></div><canvas data-draw="second" aria-label="{name}: spectrum" role="img"></canvas><p class="legend ends">{legend}</p><div class="knobs" data-knobs="{knobs}"></div>
          <div class="two"><button type="button" class="shelfdoor" data-browse="{part}">{part} presets</button><button type="button" class="open pro" data-page="fills">Fills</button></div></article>
      </div>
      <div class="panel" id="chooser"'''
    put('</div>\n      <div class="panel" id="chooser"', second); put('data-knobs="w_groove:Groove w_energy:Energy"', 'data-knobs="w_groove:Groove w_energy:Energy x_boost:Low_Boost"')
    put("KICK AGAINST BASS", "LOW BOOST"); put("Where the low end passes from the kick to the bass", "What Low Boost adds to the low end"); put('data-knobs="x_freq:Crossover x_boost:Booster x_phase:Phase"', 'data-knobs="x_boost:Amount x_freq:Up_To"' if kick else 'data-knobs="x_boost:Amount x_freq:Up_To x_phase:Phase"')
    put("Booster: the bass steps back while the kick sounds", "Brings the low end up without letting it run away"); put("Spectra of the kick, the bass and both", "Spectrum of what you hear")
    put("Kick and bass timeline.", f"{part.title()} timeline."); put("A keyboard to play the bass and the kick", f"A keyboard to play the {part}"); put('aria-label="Bass keys"', f'aria-label="{part.title()} keys"'); put("Kicks and basses. Arrow keys", "Notes. Arrow keys")
    if kick: put('data-knobs="g_gate:Length g_swing g_human"', 'data-knobs="g_swing g_human"')
    if not kick: put('<h2>DRUMS</h2><div class="knobs" data-knobs="g_fill:Fills d_level:Volume d_tune:Pitch d_decay:Length d_drive:Drive">', '<h2>FILLS</h2><div class="knobs" data-knobs="g_fill:Fills">')
    put("Full</button>", "Kick + drums</button>" if kick else "Full</button>"); put("All parts and full mix (zip)", "All parts (zip)")
    put("A kick or a bass from the list is tuned to the note of the bass you have now", f"A {part} from the list is tuned to the note you have now")
    return page
page = solo(read("index.html"), part) if part else read("index.html"); page = page.replace("/*STYLE*/", read("style.css") + (read("solo.css") if part else ""))
if part == "kick": art |= {"ART_MOVE": uri("raptor.webp", "image/webp"), "ART_LIGHT": uri("raptor-light.webp", "image/webp")}
for name, data in art.items(): assert name in page, name; page = page.replace(name, data)
ABOUT = '\n<meta name="claude:search" content="Playable web version of Kick Bass Booster, a psytrance kick and bass synthesizer. Pick one of nine styles, press Play and shape the kick, the bass and the way they share the low end with knobs and pages for each. Black and red interface with bone frames and a T-Rex skull. Groovebox, drum synth, bass synth, VST prototype.">'
# pure ASCII: some web views do not read the declared encoding
script = lambda s: "".join(c if ord(c) < 128 else f"\\u{ord(c):04x}" for c in s)
code = lambda n: script(read(n).replace("/*PART*/", part).replace("/*LANE*/-1", str(PARTS.index(part)) if part else "-1"))
def make(name, data, about=""):
    text = page.replace("</title>", "</title>" + about).encode("ascii", "xmlcharrefreplace").decode().replace("<!--DATA-->", data).replace("/*APP*/", script(read("app.js").replace("/*PART*/", part).replace("//PATTERN//", read("mix.js") + "\n" + read("brain.js") + "\n" + read("graphs.js") + "\n" + read("rex.js") + "\n" + read("cables.js") + "\n" + read("styles.js") + "\n" + read("presets.js") + "\n" + read("chooser.js") + "\n" + read("fills.js") + "\n" + read("groove.js") + "\n" + read("pattern.js") + "\n" + read("sequencer.js")))); text.encode("ascii"); (out / name).write_text(text, "utf-8"); print(name, len(text) // 1024, "KB")
if part:
    shape = ("a raptor skull" if part == "kick" else "a T-Rex skull");
    ABOUT = f'\n<meta name="claude:search" content="Playable web version of {part.title()} Booster, a psytrance {part} synthesizer. Pick one of nine styles, press Play and shape the {part} with knobs and pages. Black and red interface with bone frames and {shape}. {part.title()} synth, groovebox, VST prototype.">'
make("plugin.html", "")
if (out / "kbb.wasm").exists() and len(args) > 1:
    table = json.dumps(json.loads(pathlib.Path(args[1]).read_text("utf-8")), separators=(",", ":"))
    make("index.html", f'<script type="application/json" id="table">{table}</script>\n<script id="worklet">{code("worklet.js")}</script>\n<script id="analyst">{code("worker.js")}</script>\n<script type="text/plain" id="wasm">{b64(out / "kbb.wasm")}</script>', ABOUT)
