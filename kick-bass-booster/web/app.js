"use strict";
// The interface. In the plugin it talks to the C++ editor; on the web it runs the same engine as WebAssembly.
const $ = (s, e = document) => e.querySelector(s), $$ = (s, e = document) => [...e.querySelectorAll(s)], native = window.__JUCE__?.backend;
/** Which instrument this page is: "" both halves, "kick" or "bass" for the plugins that hold one only. build.py writes it. What belongs to the other half stays out of sight, out of the loops and out of the host's list. */
const ONLY = "/*PART*/", LANE = ONLY ? +(ONLY === "bass") : -1, TITLE = ONLY ? `${ONLY === "kick" ? "Kick" : "Bass"} Booster` : "Kick Bass Booster";
/** What is said of a style where the words of the engine speak of the other half too. */
const ABOUT_HALF = {
  kick: { Progressive: "Round and controlled.", Twilight: "Driving and dark, with busy endings.", Forest: "Organic and never still. Wooden kicks.", Darkpsy: "Deep, tense, distorted. Kicks that land hard.", Classic: "The late nineties school. A straight kick." },
  bass: { Progressive: "Clean, and rolls without a gap in the low end.", Forest: "Organic and never still. Basses that move and answer.", Darkpsy: "Deep, tense, distorted. Resonant basses.", Psycore: "Extreme on purpose. Broken rhythms, metal.", Classic: "The late nineties school. Tight, between the beats." },
};
/** The same as ownParam in Part.h. */
const ownParam = (id) => !ONLY || (ONLY === "kick" ? !/^(bs?_|m_b|w_b|x_phase|g_gate)/.test(id) : !/^(k[sl]?_|m_k|m_dmute|d_|w_k)/.test(id));
const ownLane = (lane) => LANE < 0 || (lane === 1) === (LANE === 1);
const BONE = "#eadfcb", RED = "#e8444b", HOT = "#ff5a5f", DIM = "#b0a69f", NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const noteName = (n) => NOTES[n % 12] + (Math.floor(n / 12) - 1), KICK_KEY = 60;
let P = [], starters = [], sounds = { kicks: [], basses: [] }, index = {}, state = [], names = { kick: "Init", bass: "Init", style: "" }, bpm = 145, playing = false, page = "main", pictures = {}, meters = [0, 0, 0, 0, -1, 0], past = [], future = [], knobs = [], post = () => {}, dirtyPictures = { kick: true, bass: true };

// ---------------------------------------------------------------- values
const about = (i) => P[i] ?? i;                                   // the number of a parameter, or a description like one
const norm = (i, v) => { const p = about(i); return p.curve === 1 ? Math.log(v / p.min) / Math.log(p.max / p.min) : (v - p.min) / (p.max - p.min); };
const real = (i, n) => { const p = about(i); n = Math.min(1, Math.max(0, n)); const v = p.curve === 1 ? p.min * (p.max / p.min) ** n : p.min + n * (p.max - p.min); return p.curve === 2 ? Math.round(v) : v; };
function format(i, v) {
  const p = about(i);
  if (p.choices) return p.choices[v];
  switch (p.unit) {
    case "note": return noteName(v);
    case "%": return `${Math.round(v * 100)} %`;
    case "Hz": return v >= 1000 ? `${(v / 1000).toFixed(2)} kHz` : `${v.toFixed(v < 100 ? 1 : 0)} Hz`;
    case "ms": return `${v.toFixed(v < 10 ? 1 : 0)} ms`;
    case "dB": return v <= -60 ? "Off" : `${v.toFixed(1)} dB`;
    case "x": return `${v.toFixed(2)} x`;
    case "sixteenth": return `${+(v / 240).toFixed(2)} /16`;
    case "times": return `${v} x`;
    case "semitones": return `${v > 0 ? "+" : ""}${v} st`;
    case "deg": return `${Math.round(v)}°`;
    default: return `${v.toFixed(1)} ${p.unit}`;
  }
}
const get = (id) => state[index[id]];
function set(i, v, tell = true) { state[i] = v; if (tell) post({ t: "p", i, v }); touch(i); }
function touch(i) { const g = P[i].id.startsWith("m_") ? P[i].id[2] : P[i].id[0]; if (g === "k") dirtyPictures.kick = true; if (g === "b" || g === "g") dirtyPictures.bass = true; for (const k of knobs) if (k.i === i) k.show(); if (g === "w" || scene.routes.some((l) => l.some((r) => r[0] === i))) dirtyPictures = { kick: true, bass: true }; showChoices(); }
const endEdit = () => post({ t: "end" });
// Undo: a copy of the sound is kept before every gesture
const copy = () => ({ state: [...state], names: { ...names }, loops: [...loops], scene });
/** `what`: said in the history. */
function remember(what = "Edit") { stopListening(); past.push({ ...copy(), what, at: performance.now() }); if (past.length > 150) past.shift(); future = []; showUndo(); }
function showUndo() { $("#undo").disabled = !past.length; $("#redo").disabled = !future.length; if (!$("#history").hidden) showHistory(true); }
function travel(from, to) { const s = from.pop(); if (!s) return; to.push({ ...copy(), what: s.what, at: s.at }); jump(s); }

// ---------------------------------------------------------------- knobs
class Knob {
  constructor(i, red, name) {
    this.i = i; const e = this.e = document.createElement("div"), p = about(i); e.className = "knob"; e.tabIndex = 0; e.setAttribute("role", "slider"); e.setAttribute("aria-label", p.name); e.setAttribute("aria-valuemin", 0); e.setAttribute("aria-valuemax", 100);
    e.innerHTML = `<svg viewBox="0 0 56 56" aria-hidden="true"><path d="${this.arc(0, 1)}" stroke="#474142" stroke-width="4" fill="none"/><path class="v" stroke="${red ? RED : "#e9cfb6"}" stroke-width="4" fill="none"/><circle cx="28" cy="29" r="19" fill="#000" opacity=".55"/><circle cx="28" cy="28" r="18.5" fill="url(#rim)"/><circle cx="28" cy="28" r="14" fill="url(#cap)"/><path class="h" stroke="#f4ece0" stroke-width="2.4" stroke-linecap="round"/></svg><span></span><b></b>`;
    $("span", e).textContent = name || p.name; if (TIPS[p.id]) e.title = TIPS[p.id]; this.v = $(".v", e); this.h = $(".h", e); this.b = $("b", e); let y = 0, n = 0, on = false;
    e.addEventListener("pointerdown", (ev) => { if (ev.button) return; if (ev.altKey && P[i]) return pin(i); on = true; this.keep(); y = ev.clientY; n = norm(i, this.read()); e.setPointerCapture(ev.pointerId); });
    e.addEventListener("pointermove", (ev) => { if (!on) return; n = Math.min(1, Math.max(0, n + (y - ev.clientY) / (ev.shiftKey ? 1400 : 190))); y = ev.clientY; this.to(n); });
    const stop = () => { if (on) { on = false; endEdit(); } }; e.addEventListener("pointerup", stop); e.addEventListener("pointercancel", stop);
    e.addEventListener("dblclick", () => { this.keep(); this.reset(); endEdit(); });
    e.addEventListener("wheel", (ev) => { ev.preventDefault(); if (!this.wait) this.keep(); this.to(norm(i, this.read()) - Math.sign(ev.deltaY) * this.step(ev.shiftKey)); clearTimeout(this.wait); this.wait = setTimeout(() => { this.wait = 0; endEdit(); }, 300); }, { passive: false });
    e.addEventListener("keydown", (ev) => { const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[ev.key]; if (d) { ev.preventDefault(); if (!ev.repeat) this.keep(); this.to(norm(i, this.read()) + d * this.step(ev.shiftKey)); endEdit(); } });
    if (P[i] && this.write === Knob.prototype.write) e.dataset.p = i;
    this.show();
  }
  keep() { remember(this.info().name); }
  info() { return P[this.i]; }
  read() { return state[this.i]; }
  write(v) { set(this.i, v); }
  reset() { this.write(about(this.i).def); }
  step(fine) { const p = this.info(); return p.curve === 2 ? 1 / (p.max - p.min) : fine ? .002 : .02; }
  to(n) { const v = real(this.i, n); if (v !== this.read()) this.write(v); }
  arc(a, b) { const at = (x) => { const r = (135 + 270 * x) * Math.PI / 180; return `${(28 + 24.5 * Math.cos(r)).toFixed(2)} ${(28 + 24.5 * Math.sin(r)).toFixed(2)}`; }; return `M${at(a)}A24.5 24.5 0 ${b - a > .667 ? 1 : 0} 1 ${at(b)}`; }
  show() {
    const n = norm(this.i, this.read()), text = format(this.i, this.read()), r = (135 + 270 * n) * Math.PI / 180, c = Math.cos(r), s = Math.sin(r), two = this.info().min === -this.info().max;
    this.v.setAttribute("d", two ? this.arc(Math.min(.5, n), Math.max(.5, n) + .002) : this.arc(0, Math.max(n, .002))); this.h.setAttribute("d", `M${28 + 6 * c} ${28 + 6 * s}L${28 + 13.5 * c} ${28 + 13.5 * s}`);
    this.b.textContent = text; if (P[this.i]) this.e.classList.toggle("pinned", pinned(this.i)); this.e.setAttribute("aria-valuenow", Math.round(n * 100)); this.e.setAttribute("aria-valuetext", text);
  }
}

// ---------------------------------------------------------------- right click
/** In the plugin, a right click on anything that carries `data-p` opens the host's own menu for that parameter: in FL Studio, "Create automation clip", "Link to controller"... */
const linked = (where, id) => { for (const e of $$(where)) e.dataset.p = index[id]; };
function hostMenu(e) {
  if (e.target.closest?.("input, textarea")) return; e.preventDefault();
  const box = e.target.closest?.("[data-p]"), i = box ? +box.dataset.p : e.target.dataset?.draw ? gripParam(e) : -1;
  if (i >= 0) post({ t: "menu", i, x: Math.round(e.clientX), y: Math.round(e.clientY) }); else if (e.target.closest?.(".knob")) say("This one is not a parameter of the host, so it cannot be automated");
}
/** The host has no menu to offer: its own list of parameters has everything, under the name said here. */
const noMenu = (i) => say(`No menu here. Look for "${P[i].group} ${P[i].name}" in the parameter list of your host`);
if (native) {
  addEventListener("contextmenu", hostMenu);
  if (/Mac/.test(navigator.platform)) for (const t of ["pointerdown", "mousedown"]) addEventListener(t, (e) => { if (e.ctrlKey && !e.button) { e.preventDefault(); e.stopImmediatePropagation(); } }, true);      // Ctrl and a click is a right click on a Mac: it must not take hold of the control
}

// Said when the pointer rests on a control
const TIPS = {
  k_start: "Where the pitch of the kick starts: higher gives a sharper attack", k_end: ONLY ? "The note the kick settles on" : "The note the kick settles on. Smart Mix tunes it to the bass", k_sweep: "How long the pitch takes to fall", k_curve: "How the pitch falls: fast first, or evenly", k_round: "Rounder: the pitch lingers in the low end on its way to the note, as in real psytrance kicks. Give it a longer Sweep", k_punch: "A push of volume and pitch at the very start", k_tail: "How long the body of the kick lasts", k_drive: "Saturation of the whole kick", k_sub: "A clean sine under the kick", k_sublen: "How much of the kick the sub follows", k_subphase: "Where the wave of the sub starts, against the body", k_body: "Warm harmonics just above the note", k_click: "The click on top of the attack", k_ctime: "How long the click rings", k_ctone: "How high the click is", k_cdrive: "Dirt on the click alone", k_texture: "Noise through the kick", k_ntime: "How fast the noise dies", k_metal: "Turns the noise into metal",
  b_cutoff: "Where the filter closes. The Bass page shows it", b_res: "How much the filter rings at its cutoff", b_fenv: "How far each note opens the filter", b_ftime: "How fast the filter falls back", b_flfo: "How far the filter moves in step with the song", b_drive: "Saturation after the filter", b_fdrive: "Drive into the filter", b_phase: "Where the wave starts at each note", b_mono: "Everything under this frequency stays in the middle",
  x_freq: ONLY ? "How high Low Boost reaches" : "Where the low end passes from the kick to the bass", x_boost: ONLY ? "Brings the low end up, softly bent so that it does not run away" : "The bass steps back while the kick sounds", x_phase: ONLY ? "Turns the phase of the low end, to fit what plays beside it" : "Turns the low end of the bass so that it adds to the kick", g_gate: "How long the bass notes are held", g_swing: "Delays every other step", g_human: "Small differences in time and strength", g_fill: "How much of the fills is heard",
  w_kick: "Right: harder and sharper. Left: rounder and warmer. Assign says what it moves", w_bass: "Right: dirtier, more open. Left: rounder and warmer", w_groove: "Right: more swing and life. Left: straighter", w_energy: ONLY === "kick" ? "Right: harder, louder in feel, more fills. Left: calmer" : "Right: more open, louder in feel, more fills. Left: calmer", w_kmorph: "From your kick to the one chosen in the list", w_bmorph: "From your bass to the one chosen in the list", m_limit: ONLY ? "Holds the peaks back" : "Holds the peaks back. Smart Mix never uses it to sound louder", amount: "How much of the corrections is applied" };

//PATTERN//

// ---------------------------------------------------------------- choices
function choices(where, id) { const i = index[id]; linked(where, id); P[i].choices.forEach((name, v) => { const b = document.createElement("button"); b.type = "button"; b.textContent = name; b.dataset.v = v; b.onclick = () => { remember(P[i].name); set(i, v); endEdit(); }; $(where).append(b); }); }
function showChoices() {
  for (const [where, id] of [["#wave", "b_wave"], ["#types", "b_type"], ["#fmode", "b_fmode"]]) for (const b of $$(`${where} button`)) b.setAttribute("aria-pressed", +b.dataset.v === get(id));
  for (const b of $$("[data-toggle]")) { if (b.dataset.toggle.startsWith("kl_")) continue; const p = P[index[b.dataset.toggle]], v = get(p.id); b.textContent = b.dataset.name || p.choices[1]; b.setAttribute("aria-pressed", v === 1); }
  for (const e of $$("[data-for]")) e.hidden = !e.dataset.for.split(/[ ,]/).includes(String(get("b_type")));
  $$(".sample").forEach((e) => { const s = samples[+e.dataset.slot]; $(".file", e).textContent = s ? `${s.name}, ${s.seconds.toFixed(2)} s` : "Import a file, or drop it here"; $(".remove", e).hidden = !s; $(".import", e).textContent = s ? "Replace" : "Import"; });
  showGraphs(); showPattern(); $("#kickName").textContent = names.kick; $("#bassName").textContent = names.bass; $("#kickFrom").textContent = placeOf("kick"); $("#bassFrom").textContent = placeOf("bass");
  const now = nowIn("pair"); $("#pairName").textContent = now ? now.mine ? now.name : "Ready-made pair" : "Your own mix"; $("#pairStyle").textContent = now ? placeOf("pair") : "Touch for ready-made pairs"; showPower(); showChooser();
}
const label = () => post({ t: "names", names });
function refresh() { dirtyPictures = { kick: true, bass: true }; knobs.forEach((k) => k.show()); showChoices(); showBrain(); }

// ---------------------------------------------------------------- imported sounds: 0 the kick, 1 the bass
let samples = [null, null], importing = 0, bring = () => {}, drop = () => {};
/** A sound has arrived: it is heard at once. The kick synth steps aside (turn Synth up again to layer both), the bass switches to its Sample type, on the key that was recognised. */
function imported(slot, s) {
  samples[slot] = s; remember(); const to = slot ? { b_type: 7, bs_key: s.key, bs_start: 0, bs_end: 1, b_osc: 1 } : { ks_synth: 0, ks_level: .8, ks_start: 0, ks_end: 1, ks_tune: 0, ks_stretch: 1 };
  for (const [id, v] of Object.entries(to)) set(index[id], v); endEdit(); names[slot ? "bass" : "kick"] = s.name.replace(/\.[^.]*$/, "").slice(0, 24); label(); refresh();
}
let hush; function say(text) { $("#note").textContent = text; $("#note").classList.add("on"); clearTimeout(hush); hush = setTimeout(() => $("#note").classList.remove("on"), 5000); }
for (const box of $$(".sample")) { const slot = +box.dataset.slot; $(".import", box).onclick = () => { importing = slot; bring(slot); }; $(".remove", box).onclick = () => { samples[slot] = null; drop(slot); refresh(); if (!slot && get("ks_synth") === 0) { remember(); set(index.ks_synth, 1); endEdit(); } }; }
addEventListener("dragover", (e) => { e.preventDefault(); }); addEventListener("drop", (e) => { e.preventDefault(); const f = e.dataTransfer.files[0], slot = ONLY ? LANE : page === "bass" ? 1 : page === "kick" ? 0 : e.target.closest?.("article.bass") ? 1 : 0; if (f) accept(slot, f); });
$("#file").onchange = (e) => { const f = e.target.files[0]; e.target.value = ""; if (f) accept(importing, f); };
/** A newer version exists: the plugin says so, downloads it on a click and starts its installer. Later hides it until the window is opened again. */
function showUpdate(m) {
  $("#update").hidden = m.state === "idle"; $("#upnow").hidden = m.state !== "available" && m.state !== "failed"; $("#uplater").hidden = m.state === "downloading"; $("#upnow").textContent = m.state === "failed" ? "Try again" : "Update"; $("#uplater").textContent = m.state === "ready" ? "Close" : "Later";
  $("#uptext").textContent = { available: `Version ${m.version} is available.`, downloading: m.text || `Downloading version ${m.version}: ${Math.round((m.progress || 0) * 100)} %`, ready: m.text || "Accept the Windows prompt. Then save your project, close FL Studio and open it again: the new version will be there.", failed: m.text }[m.state] || "";
}
$("#upnow").onclick = () => post({ t: "update" }); $("#uplater").onclick = () => { $("#update").hidden = true; };
let accept = () => {}, recall = () => {};

// ---------------------------------------------------------------- drawing
function surface(c) { const w = c.clientWidth, h = c.clientHeight, k = Math.min(3, (window.devicePixelRatio || 1) * scale); if (!w || !h) return null; const W = Math.round(w * k), H = Math.round(h * k); if (c.width !== W || c.height !== H) { c.width = W; c.height = H; } const g = c.getContext("2d"); g.setTransform(k, 0, 0, k, 0, 0); g.clearRect(0, 0, w, h); return [g, w, h]; }
function grid(g, w, h, nx, ny) { g.strokeStyle = "#ffffff12"; g.lineWidth = 1; g.beginPath(); for (let i = 1; i < nx; i++) { g.moveTo(w * i / nx, 0); g.lineTo(w * i / nx, h); } for (let i = 1; i < ny; i++) { g.moveTo(0, h * i / ny); g.lineTo(w, h * i / ny); } g.stroke(); }
function line(g, list, w, y, color, width = 1.5, dash = []) { g.strokeStyle = color; g.lineWidth = width; g.setLineDash(dash); g.lineJoin = "round"; g.beginPath(); list.forEach((v, i) => g.lineTo(w * i / (list.length - 1), y(v))); g.stroke(); g.setLineDash([]); }
const octaves = (hz, h) => h - 4 - (h - 8) * Math.log2(Math.max(20, hz) / 20) / Math.log2(1000);
function drawWave(c, p, color, curves) {
  const s = p && surface(c); if (!s) return; const [g, w, h] = s; grid(g, w, h, 10, 4); const top = Math.max(.05, ...p.wave.map(Math.abs)), y = (v) => h / 2 - v / top * (h / 2 - 4);
  if (curves === "fill") { const f = g.createLinearGradient(0, 0, 0, h); f.addColorStop(0, color + "66"); f.addColorStop(.5, color + "0a"); f.addColorStop(1, color + "66"); g.fillStyle = f; g.beginPath(); g.moveTo(0, h / 2); p.wave.forEach((v, i) => g.lineTo(w * i / (p.wave.length - 1), y(v))); g.lineTo(w, h / 2); g.fill(); return line(g, p.wave, w, y, color, 2); }
  line(g, p.wave, w, y, color); if (!curves) return;
  if (curves === "kick") { const most = Math.max(...p.amp); line(g, p.amp, w, (v) => h / 2 - v / most * (h / 2 - 4), DIM, 1.5, [5, 4]); line(g, p.pitch, w, (v) => octaves(v, h), HOT, 2.2); } else line(g, p.pitch, w, (v) => octaves(v, h), BONE, 2, [5, 4]);
}
function drawSpectrum(c, p, color) { const s = p && surface(c); if (!s) return; const [g, w, h] = s; grid(g, w, h, 6, 4); const y = (v) => -v / 72 * (h - 4) + 3; g.fillStyle = color; g.globalAlpha = .25; g.beginPath(); g.moveTo(0, h); p.spectrum.forEach((v, i) => g.lineTo(w * i / (p.spectrum.length - 1), y(v))); g.lineTo(w, h); g.fill(); g.globalAlpha = 1; line(g, p.spectrum, w, y, color, 1.8); }
function cell(g, x, y, w, h, fill, glow) { g.fillStyle = fill; if (glow) { g.shadowColor = glow; g.shadowBlur = 7; } g.beginPath(); g.roundRect(x, y, w, h, 2.5); g.fill(); g.shadowBlur = 0; }
/** The real curves of the crossover: what the kick keeps (bone) and what is left to the bass while it sounds (red), for the Booster as it is set. */
function drawCross(c) {
  if (ONLY) return drawLift(c); const s = surface(c); if (!s) return; const [g, w, h] = s, f0 = get("x_freq"), amount = get("x_boost"), at = (i) => 20 * 50 ** (i / 80), y = (v) => h - 6 - v * (h - 14); grid(g, w, h, 5, 2);
  const low = [], high = []; for (let i = 0; i <= 80; i++) { const r = at(i) / f0, l = 1 / Math.sqrt(1 + r * r); low.push(l); high.push(Math.hypot((1 - amount) + r * r, amount * r) / (1 + r * r)); }
  const x = w * Math.log(f0 / 20) / Math.log(50); g.strokeStyle = "#fff8"; g.setLineDash([3, 3]); g.beginPath(); g.moveTo(x, 0); g.lineTo(x, h); g.stroke(); g.setLineDash([]); line(g, low, w, y, BONE, 2); line(g, high, w, y, RED, 2);
}
/** One half alone: what Low Boost really adds, by frequency, for a sound that is not loud enough to bend it. */
function drawLift(c) {
  const s = surface(c); if (!s) return; const [g, w, h] = s, f0 = get("x_freq"), by = .98 * get("x_boost"), y = (v) => h - 8 - v / 6.5 * (h - 18), list = []; grid(g, w, h, 5, 2); for (let i = 0; i <= 80; i++) { const r = 20 * 50 ** (i / 80) / f0, q = 1 + r * r; list.push(20 * Math.log10(Math.hypot(1 + by / q, by * r / q))); }
  const colour = ONLY === "kick" ? BONE : RED, x = w * Math.log(f0 / 20) / Math.log(50); g.strokeStyle = "#fff8"; g.setLineDash([3, 3]); g.beginPath(); g.moveTo(x, 0); g.lineTo(x, h); g.stroke(); g.setLineDash([]); g.fillStyle = colour + "33"; g.beginPath(); g.moveTo(0, y(0)); list.forEach((v, i) => g.lineTo(w * i / 80, y(v))); g.lineTo(w, y(0)); g.fill(); line(g, list, w, y, colour, 2);
}
/** One half alone: the second picture of the main page. The spectrum, and for the bass the curve of its filter over it. */
function drawSecond(c) {
  const p = pictures[ONLY]; if (!p) return; drawSpectrum(c, p, ONLY === "kick" ? BONE : RED); const n = ONLY === "kick" ? 69 + 12 * Math.log2(get("k_end") / 440) : get("b_root") + get("b_pitch") + get("b_fine") / 100; $("#secondNote").textContent = `${ONLY === "kick" ? "Ends on" : "Plays"} ${noteName(Math.round(n))}, ${(440 * 2 ** ((n - 69) / 12)).toFixed(1)} Hz`;
  if (ONLY === "bass" && filterCurves && c.clientWidth) { const g = c.getContext("2d"), w = c.clientWidth, h = c.clientHeight, l = filterCurves[0]; line(g, l, w, (v) => 10 + Math.min(1, Math.max(0, (24 - v) / 72)) * (h - 14), BONE, 2.2); }
}
function drawMeter(c) { const s = surface(c); if (!s) return; const [g, w, h] = s, n = Math.floor(h / 5), db = 20 * Math.log10(shown[2] + 1e-6), lit = Math.round(n * Math.max(0, (db + 42) / 42)); for (const x of [6, w / 2 + 3]) for (let i = 0; i < n; i++) { g.fillStyle = i < lit ? (i > n * .9 ? "#ffd9cf" : "#ff5a5a") : "#35181b"; g.fillRect(x, h - 5 * (i + 1) + 1, w / 2 - 9, 3); } if (shown[3] > .005) { g.fillStyle = "#fff"; g.fillRect(4, 1 + Math.min(1, shown[3]) * h * .5, w - 8, 2); } }
function draw() {
  const c = (n) => $(`[data-draw="${n}"]`), k = pictures.kick, b = pictures.bass;
  if (page === "main") { drawWave(c("kick-small"), k, BONE, "fill"); drawWave(c("bass-small"), b, RED, "fill"); if (ONLY) drawSecond(c("second")); drawSequencer(c("sequencer")); drawMeter(c("meter")); $("#db").textContent = shown[2] < .004 ? "Silent" : `${(20 * Math.log10(shown[2])).toFixed(1)} dB`; }
  if (page === "mix") drawMix(); if (page === "pattern") drawEditor(); if (page === "fills") drawFills();
  if (page === "kick" && k) { drawWave(c("kick"), k, BONE, "kick"); { const s = c("kick").getContext("2d"); drawGrips(s, "kick"); } drawSpectrum(c("kick-spectrum"), k, BONE); $("#kickTitle").textContent = `${names.kick.toUpperCase()}, ${Math.round(k.seconds * 1000)} MS`; const n = 69 + 12 * Math.log2(get("k_end") / 440); $("#kickNote").textContent = `Ends on ${format(index.k_end, get("k_end"))}, ${noteName(Math.round(n))} ${((n - Math.round(n)) * 100).toFixed(0).replace(/^(?=\d)/, "+")} ct`; }
  if (page === "bass" && b) { drawFilter(); drawWave(c("bass"), b, RED, "bass"); drawSpectrum(c("bass-spectrum"), b, RED); $("#bassTitle").textContent = `${names.bass.toUpperCase()}, ONE NOTE, ${Math.round(b.seconds * 1000)} MS`; const n = get("b_root") + get("b_pitch") + get("b_fine") / 100; $("#bassNote").textContent = `Note ${noteName(Math.round(n))}, ${(440 * 2 ** ((n - 69) / 12)).toFixed(1)} Hz`; }
}
let scale = 1, drawn = "";
function fit() { const w = innerWidth, h = innerHeight, phone = !native && w < 900; document.body.classList.toggle("phone", phone); scale = phone ? 1 : Math.min(w / 1344, h / 896); if (!phone) $("#stage").style.transform = `translate(${(w - 1344 * scale) / 2}px,${(h - 896 * scale) / 2}px) scale(${scale})`; drawn = ""; }
const shown = [0, 0, 0, 0];
function frame() {
  requestAnimationFrame(frame); if (!P.length) return;
  if (ONLY) dirtyPictures[ONLY === "kick" ? "bass" : "kick"] = false; if (dirtyPictures.kick || dirtyPictures.bass) picture(); watchHearing(); watchFilter(); watchBest();
  settleMeters(); drawRex(performance.now()); drawCables(performance.now()); climbing(performance.now()); shown.forEach((_, i) => { shown[i] = level[i]; });
  const key = [page, pictures.serial, page === "main" ? meters[4] + shown[2] + (ONLY ? filterKey : "") : page === "pattern" || page === "fills" || page === "bass" ? meters[4] : 0, mixKey(), scale, gripping?.k, state.join()].join("|"); if (key !== drawn) { drawn = key; draw(); }
}
function go(to) { if (names.view === "easy" && !EASY_PAGES.includes(to)) setEasy(false); if (to !== "main") closeChooser(); if (to !== "fills") stopTrial(); if (to !== "presets") stopListening(); if ((to === "mix") !== watching) { watching = to === "mix"; scan.spectrum = scan.peaks = null; post({ t: "watch", on: watching }); } page = to; rex.awake = true; for (const s of $$(".page")) s.classList.toggle("on", s.id === to); for (const b of $$("nav button")) b.dataset.page === to ? b.setAttribute("aria-current", "page") : b.removeAttribute("aria-current"); drawn = ""; scrollTo(0, 0); if (to === "presets") openLibrary(); if (to === "mix") showSmart(); if (to !== "main" && creating && listening) stopListening(); }
function tempo(v) { bpm = Math.min(300, Math.max(60, v || 145)); $("#bpm").value = native ? bpm.toFixed(1) : +bpm.toFixed(2); post({ t: "tempo", bpm }); dirtyPictures.bass = true; }
function play(on) { if (!on && listening) { startedByListening = false; stopListening(); } if (!on && trial) { startedByTrial = false; stopTrial(); } playing = on; post({ t: "play", on }); showPlay(); }
function showPlay() { $("#play").textContent = playing ? "Stop" : "Play"; $("#play").setAttribute("aria-pressed", playing); }
function hit(what) { rex.own = performance.now(); rexNote(what === "kick"); if (what === "kick") post({ t: "on", n: KICK_KEY, v: 1 }); else { const n = get("b_root"); post({ t: "on", n, v: 1 }); setTimeout(() => post({ t: "off", n }), 60000 / bpm * (TYPES[get("g_groove")][0]?.[1] ?? 240) / BEAT * get("g_gate")); } }

function build(table, values) {
  if (ONLY) for (const s of table.styles) s.about = ABOUT_HALF[ONLY][s.id] || s.about; P = table.params; starters = table.starters; sounds = table; const order = styles(); starters.sort((a, b) => order.indexOf(a.style) - order.indexOf(b.style)); index = Object.fromEntries(P.map((p, i) => [p.id, i])); state = values || P.map((p) => p.def);
  if (!knobs.length) {
    for (const box of $$("[data-knobs]")) for (const word of box.dataset.knobs.split(" ")) { const [id, only] = word.split("@"), [key, name] = id.split(":"), k = new Knob(index[key], "bdgxw".includes(key[0]) && key !== "w_kick" && key !== "w_kmorph" && key !== "x_freq" || key.startsWith("m_b"), name?.replaceAll("_", " ")); if (only) k.e.dataset.for = only; knobs.push(k); box.append(k.e); }
    makeFactory(); buildPattern(); buildSequencer(); choices("#wave", "b_wave"); choices("#types", "b_type"); choices("#fmode", "b_fmode"); for (const b of $$("[data-toggle]")) { const i = index[b.dataset.toggle]; b.dataset.p = i; b.setAttribute("aria-label", P[i].name); b.onclick = () => { remember(P[i].name); set(i, 1 - state[i]); endEdit(); }; } buildBrain(); buildGraphs(); buildGroove(); buildPresets(); buildChooser(); buildMix(); buildRex(); buildCables(); buildKeyboard();
    for (const [where, id] of [["#groove, #egroove, #ptype", "g_groove"], ["#sqslot, #pslot", "g_slot"], ["#edown, #eup, #enote", ONLY === "kick" ? "k_end" : "b_root"], ['[data-draw="cross"]', "x_freq"]]) linked(where, id);
  }
  if (ONLY) for (const p of P) if (p.group === "BLEND") { p.group = "LOW END"; p.name = { x_freq: "Low Boost Up To", x_boost: "Low Boost" }[p.id] || p.name; }
  refresh();
}
$("#turnover").onclick = () => { const on = $("#color").classList.toggle("over"); $("#turnover").setAttribute("aria-pressed", on); };
for (const b of $$("[data-page]")) b.onclick = () => go(b.dataset.page);
for (const b of $$("[data-browse]")) b.onclick = () => browse(b.dataset.browse);
for (const b of $$("[data-pick]")) b.onclick = () => pick(b.dataset.pick, +b.dataset.by);
for (const b of $$("[data-hit]")) b.onclick = () => hit(b.dataset.hit);
$("#undo").onclick = () => travel(past, future); $("#redo").onclick = () => travel(future, past); $("#play").onclick = () => play(!playing); $("#bpm").onchange = (e) => tempo(+e.target.value); addEventListener("resize", () => { fit(); rex.awake = true; if (P.length) showKeyboard(); }); fit(); go("main");

// ---------------------------------------------------------------- the two hosts
const FIELDS = [["wave", 1024], ["pitch", 1024], ["amp", 1024], ["spectrum", 160], ["seconds", 0], ["strongest", 0]];
function unpack(all) { const p = {}; let at = 0; for (const [name, n] of FIELDS) { p[name] = n ? Array.from(all.slice(at, at + n)) : all[at]; at += n || 1; } return p; }
let picture = () => {};
showUndo();
if (native) {
  $("#bpm").readOnly = true; $("#source").textContent = "Host tempo"; post = (m) => native.emitEvent("msg", m); let asked = 0;
  exportLoop = (what) => post({ t: "export", what: ["kick", "bass", "both", "full"].indexOf(what) }); $$("[data-export=all]").forEach((b) => b.remove());
  bring = (slot) => post({ t: "import", slot }); drop = (slot) => post({ t: "remove", slot });
  store = (what, x, on) => post(what === "save" ? { t: "preset-save", preset: x } : what === "delete" ? { t: "preset-delete", id: x } : { t: what, id: x, on }); soundsOf = (p) => post({ t: "preset-sounds", id: p.id }); exportPreset = (p) => post({ t: "preset-export", id: p.id, preset: onFile(p) }); importPresets = () => post({ t: "preset-import" });
  hearing = (h) => post(h ? { t: "audition", ...h } : { t: "audition" }); brain = (m) => post(m); askFilter = (hz, count) => post({ t: "filter", hz, count });
  accept = (slot, f) => { if (f.size > 60e6) return say("This file is larger than 60 MB."); const r = new FileReader(); r.onload = () => post({ t: "file", slot, name: f.name, data: r.result.split(",")[1] }); r.readAsDataURL(f); };
  picture = () => { const now = performance.now(); if (now - asked < 60) return; asked = now; const what = dirtyPictures.kick ? "kick" : "bass"; dirtyPictures[what] = false; post({ t: "picture", what }); };
  native.addEventListener("host", (m) => {
    if (m.t === "init") { names = { ...names, ...m.names }; loops = m.patterns.map(unflat); chosen.clear(); anchor = null; if (m.samples) samples = m.samples.map((s) => s || null); if (m.scene) scene = sceneFrom(m.scene); build(JSON.parse(m.table), m.state); playing = m.playing; showPlay(); showUndo(); }
    else if (m.t === "p") m.list.forEach(([i, v]) => { state[i] = v; touch(i); });
    else if (m.t === "picture") { pictures[m.what] = unpack(m.data); pictures.serial = (pictures.serial || 0) + 1; }
    else if (m.t === "library") takeLibrary(m.data);
    else if (m.t === "saved") { filter.id = m.id; showPresets(); }
    else if (m.t === "samples") { samples = m.samples.map((s) => s || null); refresh(); }
    else if (m.t === "imported-presets") importedPresets(m.good, m.bad, m.id);
    else if (["hear", "smart", "scores", "make"].includes(m.t)) answered(m.t, m.serial, m.data);
    else if (m.t === "filter") takeFilter(m.curves);
    else if (m.t === "imported") imported(m.slot, m.sample);
    else if (m.t === "update") showUpdate(m);
    else if (m.t === "error") say(m.text);
    else if (m.t === "nomenu") noMenu(m.i);
    else if (m.t === "m") { takeMeters(m.d, m.s); if (Math.abs(m.bpm - bpm) > .01) { bpm = m.bpm; $("#bpm").value = bpm.toFixed(1); dirtyPictures.bass = true; } }
  });
  addEventListener("pointerup", () => setTimeout(() => post({ t: "focus" }), 0)); post({ t: "ready" });
} else {
  const bytes = Uint8Array.from(atob($("#wasm").textContent.trim()), (c) => c.charCodeAt(0)), module = new WebAssembly.Module(bytes), imports = {}; for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ||= {})[i.name] = () => 0;
  const x = new WebAssembly.Instance(module, imports).exports; x._initialize?.(); x.kb_only(LANE); let ctx, waiting, keep, send = () => {}, way = "";
  picture = () => { for (const what of ["kick", "bass"]) if (dirtyPictures[what]) { dirtyPictures[what] = false; new Float32Array(x.memory.buffer, x.kb_state(), state.length).set(state); const at = what === "kick" ? x.kb_kick() : x.kb_bass(bpm); pictures[what] = unpack(new Float32Array(x.memory.buffer, at, x.kb_picture_size())); } pictures.serial = (pictures.serial || 0) + 1; };
  const own2 = [null, null]; $$("[data-export]:not([data-export=all])").forEach((b) => b.remove());
  const tellPage = (data) => { new Float32Array(x.memory.buffer, x.kb_incoming(data.length), data.length).set(data); x.kb_pattern(0, data.length); };
  const renderAll = () => ["Kick", "Bass", "Kick and bass", "Full pattern"].map((name, what) => [name, what]).filter(([, what]) => !ONLY || what === LANE || ONLY === "kick" && what === 3).map(([name, what]) => { tellPage(flat(loop)); new Float32Array(x.memory.buffer, x.kb_state(), state.length).set(state); const n = x.kb_export(what, bpm, 48000), a = new Float32Array(x.memory.buffer, x.kb_export_left(), n).slice(), b = new Float32Array(x.memory.buffer, x.kb_export_right(), n).slice(); return [`${name} ${+bpm.toFixed(2)} BPM.wav`, wav(a, b, 48000)]; });
  const saveFile = async (filename, data) => {
    try { if (window.claude?.use) { const d = await window.claude.use("downloads"); if (!d) return say("Saving files is not possible in this view. Open the page in a browser."); await d.save({ filename, data }); } else { const a = document.createElement("a"); a.href = URL.createObjectURL(data); a.download = filename; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 60000); } } catch (e) { if (e.code !== "declined") say("The file could not be saved here."); }
  };
  // the library stays in this browser, when it allows it
  const SHELF = ONLY ? `${ONLY}-booster` : "kick-bass-booster", raw = { presets: [], favourites: [], recent: [] }; let told = false;
  const shelve = () => { try { localStorage.setItem(SHELF, JSON.stringify(raw)); } catch { if (!told) { told = true; say("This view cannot keep presets. Export those you want to keep."); } } takeLibrary(raw); };
  recall = () => { try { const had = JSON.parse(localStorage.getItem(SHELF)); for (const k in raw) if (Array.isArray(had?.[k])) raw[k] = had[k]; } catch {} takeLibrary(raw); };
  const put = (list, id, on) => { raw[list] = [...(on ? [id] : []), ...raw[list].filter((x) => x !== id)].slice(0, 400); }, add = (p) => { const id = `u-${Date.now().toString(36)}-${Math.random().toString(36).slice(2, 8)}`; raw.presets.push({ ...p, id }); return id; };
  store = (what, x, on) => { if (what === "save") { filter.id = add(x); put("recent", filter.id, true); } else if (what === "delete") raw.presets = raw.presets.filter((p) => p.id !== x); else if (what === "used") { put("recent", x, true); raw.recent.length = Math.min(40, raw.recent.length); } else put("favourites", x, on); shelve(); };
  exportPreset = (p) => saveFile(`${p.name.replace(/[^\w +-]/g, "")}.json`, new Blob([JSON.stringify(onFile(p), null, 1)], { type: "application/json" })); importPresets = () => $("#presetFile").click();
  $("#presetFile").onchange = async (e) => { const files = [...e.target.files]; e.target.value = ""; let good = 0, bad = 0, last = ""; for (const f of files) { try { const p = JSON.parse(await f.text()); if (p.format !== "kick-bass-booster-preset" || !p.name || !tidy(p) || !Object.keys(p.values).length || p.samples) throw 0; delete p.id; last = add(p); good++; } catch { bad++; } } if (good) shelve(); importedPresets(good, bad, last); };
  hearing = (h) => start().then(() => { if (ctx.state !== "running") ctx.resume(); const s = h ? h.state : state; send({ t: "load", state: [...s] }); send({ t: "pattern", slot: s[index.g_slot], data: h ? h.pattern : flat(loop) }); send({ t: "tempo", bpm: h ? h.bpm : bpm }); });
  // the assistants work in a thread of their own, or in the page when there is none
  let analyst = null, slow = null; try { analyst = new Worker(URL.createObjectURL(new Blob([$("#analyst").textContent], { type: "text/javascript" }))); analyst.onmessage = ({ data: m }) => answered(m.t, m.serial, m.data); analyst.onerror = (e) => { e.preventDefault?.(); analyst = null; for (const k in asking) if (asking[k]) brain(asking[k].m); }; analyst.postMessage({ bytes }); } catch { analyst = null; }
  const toAnalyst = (m) => { if (analyst) analyst.postMessage(m); else { slow ||= analystOf(module); return analyseWith(slow, m); } }, wishList = (w) => [w.kick, w.bass, w.near, w.wild, w.intensity, w.complexity, w.aggression, w.organic, w.clean, w.variation, w.type, w.seed, w.count].map(Number);
  brain = (m) => { const kind = m.t === "hear" || m.t === "smart" ? "ear" : m.t; if (asking[kind]) asking[kind].m = m; const full = { ...m, style: sounds.styles.findIndex((q) => q.id === m.style), bpm, state: [...state], scene: sceneList(scene), loop: flat(loop), wish: m.wish && wishList(m.wish) }; if (analyst) analyst.postMessage(full); else setTimeout(() => { if (asking[kind]?.serial === m.serial) answered(m.t, m.serial, toAnalyst(full)); }, 40); };
  askFilter = (hz, count) => { new Float32Array(x.memory.buffer, x.kb_state(), state.length).set(state); takeFilter(hz.map((f) => Array.from(new Float32Array(x.memory.buffer, x.kb_filter(f, count), count)))); };
  exportLoop = async () => {
    if (!get("g_groove")) return say("Choose a pattern first"); const filename = `${TITLE} ${+bpm.toFixed(2)} BPM.zip`, data = zip(renderAll());
    await saveFile(filename, data);
  };
  bring = () => $("#file").click(); drop = (slot) => { own2[slot] = null; x.kb_sample(slot, 0, 0); toAnalyst({ t: "sample", slot, data: new Float32Array(0), rate: 0 }); send({ t: "sample", slot, data: new Float32Array(0), rate: 0 }); };
  accept = async (slot, f) => {
    let b; try { b = await new OfflineAudioContext(1, 1, 44100).decodeAudioData(await f.arrayBuffer()); } catch { return say(`No sound could be read from ${f.name}`); }
    const n = Math.min(b.length, 10 * b.sampleRate), data = new Float32Array(n); for (let c = 0; c < b.numberOfChannels; c++) { const d = b.getChannelData(c); for (let i = 0; i < n; i++) data[i] += d[i] / b.numberOfChannels; }
    new Float32Array(x.memory.buffer, x.kb_incoming(n), n).set(data); const key = x.kb_sample(slot, n, b.sampleRate); if (key < 0) return say(`${f.name} is silent`);
    own2[slot] = { data, rate: b.sampleRate }; toAnalyst({ t: "sample", slot, data, rate: b.sampleRate }); send({ t: "sample", slot, data, rate: b.sampleRate }); imported(slot, { name: f.name, seconds: n / b.sampleRate, key });
  };
  const start = () => waiting ||= (async () => {                 // a browser only lets sound start from a touch or a click
    try { if (navigator.audioSession) navigator.audioSession.type = "playback"; } catch {}       // or the silent switch of an iPhone mutes the page
    ctx = new (window.AudioContext || window.webkitAudioContext)({ latencyHint: "interactive" }); ctx.resume();
    const code = $("#worklet").textContent, receive = ({ d, s }) => { let bands; if (s) { new Float32Array(x.memory.buffer, x.kb_incoming(s.length), s.length).set(s); bands = new Float32Array(x.memory.buffer, x.kb_spectrum(ctx.sampleRate), x.kb_spectrum_size()); } takeMeters(d, bands); };
    try {
      try { await ctx.audioWorklet.addModule(URL.createObjectURL(new Blob([code], { type: "text/javascript" }))); } catch { await ctx.audioWorklet.addModule("data:text/javascript;base64," + btoa(code)); }     // a page opened from a file refuses the first way
      const node = new AudioWorkletNode(ctx, "kick-bass", { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { bytes } }); node.port.onmessage = (e) => receive(e.data); node.connect(ctx.destination); send = (m) => node.port.postMessage(m); way = "worklet";
    } catch {                                                    // plays from the page itself
      const core = new KickBassCore(module, ctx.sampleRate, receive), node = keep = ctx.createScriptProcessor(1024, 0, 2); node.onaudioprocess = (e) => core.render(e.outputBuffer.getChannelData(0), e.outputBuffer.getChannelData(1)); node.connect(ctx.destination); send = (m) => core.message(m); way = "page";
    }
    own2.forEach((s, slot) => s && send({ t: "sample", slot, ...s })); send({ t: "scene", data: sceneList(scene) }); send({ t: "load", state: [...state] }); loops.forEach((l, slot) => send({ t: "pattern", slot, data: flat(l) })); tellLoops([get("g_slot")]); send({ t: "tempo", bpm }); send({ t: "watch", on: watching });
  })();
  post = (m) => { if (m.t === "scene") { new Float32Array(x.memory.buffer, x.kb_incoming(m.data.length), m.data.length).set(m.data); x.kb_scene(m.data.length); dirtyPictures = { kick: true, bass: true }; } if (["play", "on"].includes(m.t)) { if (ctx && ctx.state !== "running") ctx.resume(); start().then(() => send(m)); } else send(m); };
  build(JSON.parse($("#table").textContent)); recall(); if (ONLY) { const first = sounds.starters[0]; tempo(first.bpm); for (const id of ["k_end", "b_root"]) state[index[id]] = first.values[index[id]]; } loadPreset(factory[0]); past = []; showUndo(); globalThis.renderForTest = (what) => { tellPage(flat(loop)); new Float32Array(x.memory.buffer, x.kb_state(), state.length).set(state); const n = x.kb_export(what, bpm, 48000); return [new Float32Array(x.memory.buffer, x.kb_export_left(), n).slice(), 48000]; }; globalThis.heardForTest = () => { new Float32Array(x.memory.buffer, x.kb_state(), state.length).set(state); return Array.from(new Float32Array(x.memory.buffer, x.kb_heard(), state.length)); }; window.kickBass = { get state() { return state; }, get meters() { return shown; }, get audio() { return way; }, get position() { return meters[4]; } };
}
requestAnimationFrame(frame);
