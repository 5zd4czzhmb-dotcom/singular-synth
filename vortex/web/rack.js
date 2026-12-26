// The spectral page and the effects page. Joined in front of app.js by build.py: functions and plain data only.
const RACK = [["Crusher", "crush", ["mix", "bits", "rate"]], ["Resonator", "comb", ["mix", "tune", "ring", "tone"]], ["Phaser", "phaser", ["mix", "rate", "depth", "res"]], ["Punch", "punch", ["amount", "attack", "release"]], ["Tone", "eq", ["low", "mid", "freq", "high"]], ["Stereo", "wide", ["width", "mono"]], ["Delay", "delay", ["mix", "time", "fb", "tone", "spread", "duck"]], ["Reverb", "reverb", ["mix", "size", "decay", "damp", "cut", "pre", "duck"]]];
const IDLE = { crush: ["mix"], comb: ["mix"], phaser: ["mix"], punch: ["amount"], eq: ["low", "mid", "high"], wide: ["width", "mono"], delay: ["mix"], reverb: ["mix"] };      // at their default value, the effect does nothing
let film = null, filmAt = 0;
function buildSpectral() {
  const I = (n) => id["spc_" + n], K = (n) => knob(I(n)), page = $("#spectral"), bar = el("div", "bar"), late = el("span", "late"), c = el("canvas"); c.id = "spc-film"; c.setAttribute("role", "img"); c.setAttribute("aria-label", "Spectre du son au fil du temps, graves en bas");
  const on = toggle(I("on"), "On"), freeze = toggle(I("freeze"), "Freeze"); on.classList.add("side"); freeze.classList.add("side", "freeze"); const size = choice(I("size"), "Window", "side"), speed = choice(I("rate"), "Speed", "side"); bar.append(el("h2", "", "Spectral"), on, freeze, size, speed, late);
  const row = el("div", "line"); row.id = "spc-knobs"; row.append(...["mix", "hold", "blur", "isolate", "formant", "stretch", "scramble", "move", "density"].map(K)); page.append(bar, c, row);
  const draw = () => { const rate = native ? nativeRate : ctx?.sampleRate || 48000, n = 512 << val[I("size")]; late.textContent = val[I("on")] ? `Latency ${((n * 1000) / rate).toFixed(0)} ms${native ? ", compensated by the host" : ""}` : "Off: no latency"; page.classList.toggle("off", !val[I("on")]); }; watchers[I("on")].push(draw); watchers[I("size")].push(draw); draw();
}
/** Moving a control of the spectral page by hand switches the engine on. */
const wakeSpectral = (i) => { const g = P[i].group; if (g === "SPECTRAL" && P[i].id !== "spc_on" && !val[id.spc_on]) set(id.spc_on, 1); };
const INKS = Array.from({ length: 64 }, (_, k) => { const v = k / 63, mix = (a, b, t) => a.map((x, i) => Math.round(x + (b[i] - x) * t)), c = v < 0.45 ? mix([15, 15, 14], [92, 66, 116], v / 0.45) : v < 0.8 ? mix([92, 66, 116], [214, 158, 104], (v - 0.45) / 0.35) : mix([214, 158, 104], [255, 243, 220], (v - 0.8) / 0.2); return `rgb(${c})`; });
const FILM = [640, 128];
function shootFilm() {                                           // one column for each picture, whatever the page on screen
  const [W, H] = FILM; if (!film) { film = document.createElement("canvas"); film.width = W; film.height = H; } const f = film.getContext("2d");
  for (let y = 0; y < H; y++) { let v = 0; for (let k = 0; k < 4; k++) v = Math.max(v, spectrum[y * 4 + k]); f.fillStyle = INKS[Math.min(63, Math.floor(Math.pow(v, 1.7) * 84))]; f.fillRect(filmAt, H - 1 - y, 2, 1); } filmAt = (filmAt + 2) % W;
}
function drawFilm() {                                            // the sound of the last seconds: time to the right, low notes at the bottom
  const [g, w, h] = sheet($("#spc-film")), [W, H] = FILM; if (!w || !film) return;
  g.imageSmoothingEnabled = true; const cut = (filmAt / W) * w; g.drawImage(film, filmAt, 0, W - filmAt, H, 0, 0, w - cut, h); if (filmAt) g.drawImage(film, 0, 0, filmAt, H, w - cut, 0, cut, h);
  g.fillStyle = "#a39b8a"; for (const [hz, t] of [[100, "100"], [1000, "1k"], [10000, "10k"]]) { const y = h - (Math.log10(hz / 20) / 3) * h; g.fillStyle = "#ffffff14"; g.fillRect(0, y, w, 1); g.fillStyle = "#a39b8a"; g.fillText(t, 6, y - 4); }
  if (val[id.spc_on] && val[id.spc_freeze]) { g.fillStyle = "#f0bd84"; g.fillRect(0, 0, w, 2); g.fillText("FROZEN", w - 60, 18); }
}
function buildFx() {
  const page = $("#fx"), order = choice(id.fx_order, "Order", "side"), chain = el("p", "chain"), bar = el("div", "bar"); bar.append(el("h2", "", "Effects"), chain, order); page.append(bar);
  const boxes = RACK.map(([title, key, list]) => { const s = box("unit u-" + key, title), on = toggle(id[key + "_on"], "On"); on.classList.add("tag"); s.firstChild.append(on); const line = el("div", "line"); line.append(...list.map((n) => (P[id[key + "_" + n]].choices ? choice(id[key + "_" + n]) : knob(id[key + "_" + n])))); s.append(line); page.append(s);
    const works = () => { const yes = val[id[key + "_on"]] > 0 && IDLE[key].some((n) => Math.abs(eff(id[key + "_" + n]) - P[id[key + "_" + n]].def) > 1e-3); s.classList.toggle("works", yes); return yes; }; return { title, key, works }; });
  const draw = () => { const state = boxes.map((b) => [b, b.works()]), list = val[id.fx_order] ? [...state.slice(6), ...state.slice(0, 6)] : state; chain.replaceChildren(...list.flatMap(([b, yes], k) => [...(k ? [el("i", "", ">")] : []), el("span", yes ? "on" : "", b.title)])); }; watchers[id.fx_order].push(draw); for (const b of RACK) for (const n of ["on", ...IDLE[b[1]]]) watchers[id[b[1] + "_" + n]].push(draw); drawFx = draw; draw();
}
let drawFx = () => {};
