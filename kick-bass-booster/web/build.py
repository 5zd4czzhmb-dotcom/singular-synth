#!/usr/bin/env python3
"""Puts the interface together as self-contained pages. Usage: build.py <output folder> [table.json]
plugin.html is what the VST3 embeds. With kbb.wasm in the folder and the table (kbb_render --table), index.html is the web version."""
import base64, json, pathlib, sys
here = pathlib.Path(__file__).parent; out = pathlib.Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True); read = lambda n: (here / n).read_text("utf-8")
b64 = lambda p: base64.b64encode(p.read_bytes()).decode(); uri = lambda n, t: f"data:{t};base64,{b64(here / 'art' / n)}"
art = {"ART_TITLE": uri("title.webp", "image/webp"), "ART_SKULL": uri("skull.webp", "image/webp"), "ART_FOG": uri("fog.webp", "image/webp"), "ART_TEXTURE": uri("texture.webp", "image/webp"), "ART_FRAME": uri("frame.webp", "image/webp"), "ART_STRIP": uri("strip.webp", "image/webp"), "url(FONT)": f"url({uri('saira-latin.woff2', 'font/woff2')})"}
art |= {f"LAIR_{p.stem[5:].upper()}": uri(p.name, "image/webp") for p in sorted((here / "art").glob("lair-*.webp"))}   # one place behind the skull for each style
page = read("index.html").replace("/*STYLE*/", read("style.css"))
for name, data in art.items(): assert name in page, name; page = page.replace(name, data)
ABOUT = '\n<meta name="claude:search" content="Playable web version of Kick Bass Booster, a psytrance kick and bass synthesizer. Pick one of nine styles, press Play and shape the kick, the bass and the way they share the low end with knobs and pages for each. Black and red interface with bone frames and a T-Rex skull. Groovebox, drum synth, bass synth, VST prototype.">'
# pure ASCII: some web views do not read the declared encoding
script = lambda s: "".join(c if ord(c) < 128 else f"\\u{ord(c):04x}" for c in s)
def make(name, data, about=""):
    text = page.replace("</title>", "</title>" + about).encode("ascii", "xmlcharrefreplace").decode().replace("<!--DATA-->", data).replace("/*APP*/", script(read("app.js").replace("//PATTERN//", read("mix.js") + "\n" + read("brain.js") + "\n" + read("graphs.js") + "\n" + read("rex.js") + "\n" + read("styles.js") + "\n" + read("presets.js") + "\n" + read("fills.js") + "\n" + read("groove.js") + "\n" + read("pattern.js") + "\n" + read("sequencer.js")))); text.encode("ascii"); (out / name).write_text(text, "utf-8"); print(name, len(text) // 1024, "KB")
make("plugin.html", "")
if (out / "kbb.wasm").exists() and len(sys.argv) > 2:
    table = json.dumps(json.loads(pathlib.Path(sys.argv[2]).read_text("utf-8")), separators=(",", ":"))
    make("index.html", f'<script type="application/json" id="table">{table}</script>\n<script id="worklet">{script(read("worklet.js"))}</script>\n<script id="analyst">{script(read("worker.js"))}</script>\n<script type="text/plain" id="wasm">{b64(out / "kbb.wasm")}</script>', ABOUT)
