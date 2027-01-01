#!/usr/bin/env python3
"""Puts the interface together as self-contained pages. Usage: build.py <folder with vortex.wasm> <table.json>
index.html is the web version (engine included); plugin.html is what the VST3 embeds (no WebAssembly)."""
import base64, json, pathlib, sys
here = pathlib.Path(__file__).parent; out = pathlib.Path(sys.argv[1]); b64 = lambda p: base64.b64encode(p.read_bytes()).decode(); read = lambda n: (here / n).read_text("utf-8")
uri = lambda n, t: f"data:{t};base64,{b64(here / 'art' / n)}"
css = read("style.css").replace("url(FONT500)", f"url({uri("barlow-semi-condensed-latin-500-normal.woff2", "font/woff2")})").replace("url(FONT600)", f"url({uri("barlow-semi-condensed-latin-600-normal.woff2", "font/woff2")})").replace("url(RIG)", f"url({uri("rig.webp", "image/webp")})").replace("url(LOGO)", f"url({uri("logo.webp", "image/webp")})").replace("url(METAL)", f"url({uri("metal.webp", "image/webp")})").replace("url(CAP)", f"url({uri("cap.webp", "image/webp")})")
page = read("index.html").replace("/*STYLE*/", css)
app = read("mutation.js") + read("shred.js") + read("skull.js").replace("DIAL_PICTURE", uri("dial.webp", "image/webp")) + read("rack.js") + read("matrix.js") + read("library.js") + read("bass.js") + read("create.js") + read("lab.js") + read("app.js").replace('"use strict";\n', "", 1); worklet = read("worklet.js"); table = json.dumps(json.loads(pathlib.Path(sys.argv[2]).read_text("utf-8")), separators=(",", ":"), ensure_ascii=False)
assert "</script" not in app + worklet + table
# pure ASCII: some web views do not read the declared encoding
script = lambda s: "".join(c if ord(c) < 128 else "".join(f"\\u{u:04x}" for u in ([ord(c)] if ord(c) < 65536 else [0xD800 + (ord(c) - 65536 >> 10), 0xDC00 + (ord(c) - 65536 & 1023)])) for c in s)
markup = lambda s: s.encode("ascii", "xmlcharrefreplace").decode()
def make(name, data):
    text = markup(page).replace("<!--DATA-->", script(data)).replace("/*APP*/", script(app)); text.encode("ascii"); (out / name).write_text(text, "utf-8"); print(name, len(text) // 1024, "KB")
make("plugin.html", "")
if (out / "vortex.wasm").exists(): make("index.html", f'<script type="application/json" id="table">{table}</script>\n<script id="worklet">{worklet}</script>\n<script type="text/plain" id="wasm">{b64(out / "vortex.wasm")}</script>')
