// Pictures one can take hold of: the envelopes of the kick, and the filter of the bass as the engine really bends it.
let gripping = null; const gripLists = {};
/** Makes a picture answer the hand. `list()` gives the handles: { x, y, to(x, y from 0 to 1), colour, name }. */
function gripsOn(name, list) {
  const c = $(`[data-draw="${name}"]`); gripLists[name] = list; const place = (e) => { const r = c.getBoundingClientRect(); return [(e.clientX - r.left) / r.width * c.clientWidth, (e.clientY - r.top) / r.height * c.clientHeight]; }, near = (e) => { const [x, y] = place(e); return list().map((q, k) => [Math.hypot(q.x - x, q.y - y), k]).sort((a, b) => a[0] - b[0])[0] || [1e9]; };
  c.style.touchAction = "none"; c.addEventListener("pointerdown", (e) => { const [d, k] = near(e); if (e.button || d > 34) return; const q = list()[k], [x, y] = place(e); remember(q.name); gripping = { name, k, dx: q.x - x, dy: q.y - y }; c.setPointerCapture(e.pointerId); drawn = ""; });
  c.addEventListener("pointermove", (e) => { if (!gripping || gripping.name !== name) { c.style.cursor = near(e)[0] < 34 ? "grab" : "default"; return; } const [x, y] = place(e); list()[gripping.k]?.to(Math.min(1, Math.max(0, (x + gripping.dx) / c.clientWidth)), Math.min(1, Math.max(0, (y + gripping.dy) / c.clientHeight))); });
  const stop = () => { if (gripping?.name === name) { gripping = null; endEdit(); drawn = ""; } }; c.addEventListener("pointerup", stop); c.addEventListener("pointercancel", stop);
}
/** The parameter of the handle under a right click, the one the hand moves from left to right; -1 away from the handles. */
function gripParam(e) { const c = e.target, r = c.getBoundingClientRect(), x = (e.clientX - r.left) / r.width * c.clientWidth, y = (e.clientY - r.top) / r.height * c.clientHeight, [best] = (gripLists[c.dataset.draw]?.() || []).map((q) => [Math.hypot(q.x - x, q.y - y), q.id]).sort((a, b) => a[0] - b[0]); return best && best[0] <= 34 ? index[best[1]] : -1; }
function drawGrips(g, name) { gripLists[name]?.().forEach((q, k) => { const on = gripping?.name === name && gripping.k === k; g.fillStyle = "#0b0809"; g.beginPath(); g.arc(q.x, q.y, on ? 9 : 7, 0, 7); g.fill(); g.strokeStyle = q.colour; g.lineWidth = 2.4; g.stroke(); g.fillStyle = q.colour; g.beginPath(); g.arc(q.x, q.y, 2.6, 0, 7); g.fill(); if (on) { g.font = "600 13px Saira,sans-serif"; const w = g.measureText(q.text()).width + 14, x = Math.min(g.canvas.clientWidth - w - 4, Math.max(4, q.x + 12)), y = Math.max(22, q.y - 10); g.fillStyle = "#0b0809e8"; g.fillRect(x, y - 16, w, 22); g.fillStyle = "#fff"; g.textAlign = "left"; g.fillText(q.text(), x + 7, y); } }); }
/** The knob goes where the hand asks for a heard value: macros and morphs are taken out of it first. */
function setHeard(id, v) { const i = index[id], now = heardState()[i], s = Math.min(1, Math.max(0, norm(i, v))) - norm(i, now); set(i, real(i, norm(i, state[i]) + s)); }

function kickGrips() {
  const c = $('[data-draw="kick"]'), p = pictures.kick; if (!p) return []; const w = c.clientWidth, h = c.clientHeight, ms = p.seconds * 1000, x = (t) => Math.min(w - 8, Math.max(8, w * t / ms)), hzAt = (y) => 20 * 1000 ** ((h - 4 - y * h) / (h - 8)), v = heardState(), at = (id) => v[index[id]], both = (...ids) => () => ids.map((id) => `${P[index[id]].name} ${format(index[id], heardNow(id))}`).join(", ");
  return [
    { x: 8, y: octaves(at("k_start"), h), colour: HOT, name: "Pitch start", id: "k_start", text: both("k_start"), to: (_, y) => setHeard("k_start", hzAt(y)) },
    { x: x(at("k_sweep")), y: octaves(at("k_end"), h), colour: HOT, name: "Pitch sweep", id: "k_sweep", text: both("k_sweep", "k_end"), to: (X, y) => { setHeard("k_sweep", Math.max(1, X * ms)); setHeard("k_end", hzAt(y)); } },
    { x: x(at("k_tail")), y: h * .5 - h * .16, colour: BONE, name: "Length", id: "k_tail", text: both("k_tail"), to: (X) => setHeard("k_tail", Math.max(1, X * ms)) },
    { x: x(at("k_tail") + at("k_release")), y: h * .5, colour: DIM, name: "Release", id: "k_release", text: both("k_release"), to: (X) => setHeard("k_release", Math.max(1, X * ms - heardNow("k_tail"))) }];
}

// ---------------------------------------------------------------- the filter
let filterCurves = null, filterKey = "", askFilter = () => {}; const FILTER_COUNT = 120, LFO_TURNS = [1 / 16, 1 / 8, 1 / 4, 1 / 2, 1, 2, 3, 4, 6, 8];
const filterX = (hz) => Math.log(Math.max(20, hz) / 20) / Math.log(1000), filterHz = (x) => 20 * 1000 ** x;
/** The same shapes as filterLfo in Bass.cpp. */
const lfoShape = (shape, turn) => { const t = turn - Math.floor(turn); return shape === 0 ? Math.sin(2 * Math.PI * t) : shape === 1 ? t < .25 ? 4 * t : t < .75 ? 2 - 4 * t : 4 * t - 4 : shape === 2 ? 1 - 2 * t : t < .5 ? 1 : -1; };
function filterPlaces() { const cut = heardNow("b_cutoff"), top = cut * 2 ** heardNow("b_fenv"), lfo = heardNow("b_flfo"); return { cut, top: Math.min(20000, top), low: Math.max(20, cut * 2 ** -lfo), high: Math.min(20000, top * 2 ** lfo), lfo }; }
function watchFilter() { if (page !== "bass" && !(ONLY === "bass" && page === "main")) return; const f = filterPlaces(), key = [f.cut, f.top, f.low, f.high, ...["b_fmode", "b_res", "b_slope", "b_circuit", "b_fdrive"].map(heardNow)].join(); if (key === filterKey) return; filterKey = key; askFilter([f.cut, f.top, f.low, f.high], FILTER_COUNT); }
function takeFilter(curves) { filterCurves = curves; drawn = ""; }
function filterGrips() {
  const c = $('[data-draw="filter"]'), w = c.clientWidth, h = c.clientHeight - 20, f = filterPlaces(), res = heardNow("b_res"), y = 14 + (1 - res) * (h - 60); if (!w) return []; const say2 = (...ids) => () => ids.map((id) => `${P[index[id]].name.replace("Filter ", "")} ${format(index[id], heardNow(id))}`).join(", ");
  return [{ x: w * filterX(f.top), y: 14 + (1 - norm(index.b_ftime, heardNow("b_ftime"))) * (h - 60), colour: "#ffc9a8", name: "Filter envelope", id: "b_fenv", text: say2("b_fenv", "b_ftime"), to: (X, Y) => { setHeard("b_fenv", Math.max(0, Math.log2(filterHz(X) / heardNow("b_cutoff")))); setHeard("b_ftime", real(index.b_ftime, 1 - (Y * (h + 20) - 14) / (h - 60))); } },
    { x: w * filterX(f.cut), y, colour: "#fff", name: "Filter", id: "b_cutoff", text: say2("b_cutoff", "b_res"), to: (X, Y) => { setHeard("b_cutoff", filterHz(X)); setHeard("b_res", 1 - (Y * (h + 20) - 14) / (h - 60)); } }];
}
function drawFilter() {
  const s = surface($('[data-draw="filter"]')); if (!s) return; const [g, w, h] = s, floor = h - 20, y = (v) => 14 + Math.min(1, Math.max(0, (24 - v) / 72)) * (floor - 14), hz = (f) => w * filterX(f); scale20(g, w, h, floor, hz); g.strokeStyle = "#ffffff18"; g.beginPath(); g.moveTo(0, y(0)); g.lineTo(w, y(0)); g.stroke(); g.fillStyle = "#8f8580"; g.fillText("0 dB", 6, y(0) - 4);
  const b = pictures.bass; if (b) { g.fillStyle = "#e8444b20"; g.beginPath(); g.moveTo(0, floor); b.spectrum.forEach((v, i) => g.lineTo(w * i / (b.spectrum.length - 1), y(v * .66 + 6))); g.lineTo(w, floor); g.fill(); }
  const f = filterPlaces(), c = filterCurves; if (c) {
    const X = (i, l) => w * i / (l.length - 1); if (f.lfo > .01) { g.fillStyle = "#ff9a6b22"; g.beginPath(); c[2].forEach((v, i) => g.lineTo(X(i, c[2]), y(v))); for (let i = c[3].length - 1; i >= 0; i--) g.lineTo(X(i, c[3]), y(c[3][i])); g.fill(); line(g, c[2], w, y, "#ff9a6b88", 1, [3, 4]); line(g, c[3], w, y, "#ff9a6b88", 1, [3, 4]); }
    if (heardNow("b_fenv") > .01) line(g, c[1], w, y, "#ffc9a8aa", 1.6, [7, 5]); const fill = g.createLinearGradient(0, 0, 0, floor); fill.addColorStop(0, "#ff5a5f55"); fill.addColorStop(1, "#5a141a22"); g.fillStyle = fill; g.beginPath(); g.moveTo(0, floor); c[0].forEach((v, i) => g.lineTo(X(i, c[0]), y(v))); g.lineTo(w, floor); g.fill(); line(g, c[0], w, y, "#ff6a66", 2.6);
  }
  const at = filterNow(); if (at > 0) { g.strokeStyle = "#fff"; g.lineWidth = 1.5; g.beginPath(); g.moveTo(hz(at), 0); g.lineTo(hz(at), floor); g.stroke(); } drawGrips(g, "filter"); drawMotion();
}
/** Where the cutoff is while the loop plays: the curve drawn on the loop, the envelope since the last bass note, the LFO in step with the song. */
function filterNow() {
  const head = headAt(); if (head < 0 || meters[4] < 0) return 0; const p = current(), i = index.b_cutoff, c = p.curves[i], cell = c?.[Math.floor(head / CELL)], long = p.bars * BAR; let last = null, since = 1e9; for (const n of p.notes) if (n.lane === BASS && !covered(n, p)) { const d = (head - n.at + long) % long; if (d < since) { since = d; last = n; } } if (!last || since > last.length) return 0;
  const b = pictures.bass, t = since / BEAT * 60 / bpm, base = cell !== undefined ? real(i, cell) : last.look?.[i] ?? 0, bend = base ? base / heardNow("b_cutoff") : 1, k = b ? Math.min(b.pitch.length - 1, Math.round(t / b.seconds * (b.pitch.length - 1))) : 0; return b ? b.pitch[k] * bend * 2 ** (heardNow("b_flfo") * lfoShape(get("b_fshape"), meters[4] * LFO_TURNS[get("b_fsync")])) : 0;
}
/** Below the curves: the cutoff over the loop, with what was drawn for it, the envelope of each note and the LFO. */
function drawMotion() {
  const s = surface($('[data-draw="motion"]')), b = pictures.bass; if (!s || !b) return; const [g, w, h] = s, p = current(), bars = Math.min(p.bars, 4), long = bars * BAR, x = (t) => w * t / long, y = (f) => h - 4 - filterX(f) * (h - 8), i = index.b_cutoff, c = p.curves[i] || {}, lfo = heardNow("b_flfo"), turns = LFO_TURNS[get("b_fsync")], shape = get("b_fshape"), cut0 = heardNow("b_cutoff");
  for (let q = 0; q <= bars * 4; q++) { g.fillStyle = q % 4 ? "#ffffff10" : "#ffffff30"; g.fillRect(x(q * BEAT), 0, 1, h); } const base = (t) => { const v = c[Math.floor(t / CELL)]; return v === undefined ? cut0 : real(i, v); };
  g.strokeStyle = "#ffffff66"; g.lineWidth = 1; g.setLineDash([4, 4]); g.beginPath(); for (let X = 0; X <= w; X += 3) { const t = X / w * long; g.lineTo(X, y(base(t) * 2 ** (lfo * lfoShape(shape, t / BEAT * turns)))); } g.stroke(); g.setLineDash([]); g.strokeStyle = "#ff6a66"; g.lineWidth = 2; const list = p.notes.filter((n) => n.lane === BASS && !covered(n, p));
  for (const n of list) { if (n.at >= long) continue; g.beginPath(); const from = x(n.at), to = Math.min(w, x(n.at + n.length * get("g_gate"))); for (let X = from; X <= to; X += 1.5) { const t = X / w * long, since = (t - n.at) / BEAT * 60 / bpm, k = Math.min(b.pitch.length - 1, Math.round(since / b.seconds * (b.pitch.length - 1))), own = n.look?.[i]; g.lineTo(X, y(b.pitch[k] * (own ?? base(t)) / cut0 * 2 ** (lfo * lfoShape(shape, t / BEAT * turns)))); } g.stroke(); }
  const head = headAt(); if (head >= 0) { g.fillStyle = "#fff"; g.fillRect(x(head % long), 0, 2, h); }
}
function buildGraphs() { gripsOn("kick", kickGrips); gripsOn("filter", filterGrips); $("#drawfilter").onclick = () => { own(); curve = index.b_cutoff; go("pattern"); showPattern(); say("Draw how the filter moves over the loop. The Bass page shows it too."); }; for (const [where, id] of [["#lfosync", "b_fsync"], ["#lfoshape", "b_fshape"], ["#clicktype", "k_ctype"]]) { linked(where, id); P[index[id]].choices.forEach((n, v) => option($(where), v, n)); $(where).onchange = (e) => { remember(P[index[id]].name); set(index[id], +e.target.value); endEdit(); }; } }
function showGraphs() { for (const [where, id] of [["#lfosync", "b_fsync"], ["#lfoshape", "b_fshape"], ["#clicktype", "k_ctype"]]) $(where).value = get(id); for (const id of ["kl_sub", "kl_body", "kl_click", "kl_noise"]) { const b = $(`[data-toggle="${id}"]`), off = get(id) === 1; b.textContent = off ? "Off" : "On"; b.setAttribute("aria-pressed", !off); b.closest(".panel").classList.toggle("silent", off); } }
