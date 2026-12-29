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
/** The order of the effects, as the engine works it out (Fx::chain): numbers of RACK. */
const placeOf = (k) => id[RACK[k][1] + "_place"], usualPlaces = () => RACK.every((_, k) => val[placeOf(k)] === k);
function chainNow() { const all = RACK.map((_, k) => k); return usualPlaces() ? (val[id.fx_order] ? [6, 7, 0, 1, 2, 3, 4, 5] : all) : all.sort((a, b) => val[placeOf(a)] - val[placeOf(b)] || a - b); }
function setChain(list) { set(id.fx_order, 0); list.forEach((k, at) => set(placeOf(k), at)); gestureEnd(); }
function moveEffect(from, to) { const c = chainNow(); if (to < 0 || to > 7 || to === from) return; c.splice(to, 0, ...c.splice(from, 1)); setChain(c); }
/** The two ready-made orders; it says "My order" once an effect has been moved by hand. */
function orderList() {
  const i = id.fx_order, box = el("label", "side"), s = el("select"); s.id = "c-fx_order"; box.title = tip(i); [...P[i].choices, "My order"].forEach((c, k) => { const o = el("option", "", c); o.value = k; o.disabled = k === 2; s.append(o); }); box.append(el("span", "name", "Order"), s);
  s.onchange = () => { const want = +s.value; RACK.forEach((_, k) => set(placeOf(k), k)); set(i, want); gestureEnd(); draw(); s.blur(); }; const draw = () => (s.value = usualPlaces() ? val[i] : 2); watchers[i].push(draw); RACK.forEach((_, k) => watchers[placeOf(k)].push(draw)); draw(); return box;
}
function buildFx() {
  const page = $("#fx"), order = orderList(), chain = el("div", "chain"), bar = el("div", "bar"); bar.append(el("h2", "", "Effects"), chain, order); page.append(bar);
  const belt = el("div", "belt"), left = press("<", "Avance l'effet choisi d'une place", () => shift(-1), "fx-left"), right = press(">", "Recule l'effet choisi d'une place", () => shift(1), "fx-right"); let picked = -1; chain.append(belt); order.prepend(left, right); bar.title = "Glisse un effet pour le changer de place, ou touche-le puis utilise les flèches";
  const pick = (k) => { picked = k; left.disabled = right.disabled = k < 0; draw(); }, shift = (d) => { const c = chainNow(), at = c.indexOf(picked); if (at >= 0) moveEffect(at, at + d); };
  const chip = (b, yes, at) => {
    const k = RACK.findIndex((r) => r[1] === b.key), c = el("button", (yes ? "on" : "") + (k === picked ? " picked" : ""), b.title); c.type = "button"; c.dataset.fx = b.key; c.setAttribute("aria-label", `${b.title}, place ${at + 1}`); let from = null;
    c.addEventListener("pointerdown", (e) => { if (e.button) return; from = [e.clientX, e.clientY, false]; c.setPointerCapture(e.pointerId); }); c.addEventListener("pointermove", (e) => { if (!from) return; const dx = e.clientX - from[0], dy = e.clientY - from[1]; if (Math.hypot(dx, dy) > 6) from[2] = true; if (from[2]) c.style.transform = `translate(${dx / scale}px,${dy / scale}px)`; });
    c.addEventListener("pointerup", (e) => { if (!from) return; const moved = from[2]; from = null; c.style.transform = ""; if (!moved) return pick(picked === k ? -1 : k); let best = at, near = 1e9; [...belt.querySelectorAll("button")].forEach((x, n) => { const r = x.getBoundingClientRect(), d = Math.hypot(e.clientX - (r.left + r.right) / 2, 2 * (e.clientY - (r.top + r.bottom) / 2)); if (d < near) { near = d; best = n; } }); picked = k; pick(k); moveEffect(at, best); }); c.addEventListener("pointercancel", () => { from = null; c.style.transform = ""; });
    c.addEventListener("keydown", (e) => { const d = { ArrowLeft: -1, ArrowRight: 1 }[e.key]; if (!d) return; e.preventDefault(); e.stopPropagation(); picked = k; moveEffect(at, at + d); belt.querySelector(`[data-fx=${b.key}]`)?.focus(); }); return c;
  };
  const boxes = RACK.map(([title, key, list]) => { const s = box("unit u-" + key, title), on = toggle(id[key + "_on"], "On"); on.classList.add("tag"); if (id[key + "_clean"] !== undefined) { const c = toggle(id[key + "_clean"], "Clean"); c.classList.add("tag", "clean"); s.firstChild.append(c); } s.firstChild.append(on); const line = el("div", "line"); line.append(...list.map((n) => (P[id[key + "_" + n]].choices ? choice(id[key + "_" + n]) : knob(id[key + "_" + n])))); s.append(line); page.append(s);
    const works = () => { const yes = val[id[key + "_on"]] > 0 && IDLE[key].some((n) => Math.abs(eff(id[key + "_" + n]) - P[id[key + "_" + n]].def) > 1e-3); s.classList.toggle("works", yes); return yes; }; return { title, key, works }; });
  const draw = () => { const state = boxes.map((b) => [b, b.works()]), list = chainNow().map((k) => state[k]); belt.replaceChildren(...list.flatMap(([b, yes], k) => [...(k ? [el("i", "", ">")] : []), chip(b, yes, k)])); }; watchers[id.fx_order].push(draw); for (const b of RACK) for (const n of ["on", "place", ...IDLE[b[1]]]) watchers[id[b[1] + "_" + n]].push(draw); drawFx = draw; pick(-1);
}
let drawFx = () => {};
