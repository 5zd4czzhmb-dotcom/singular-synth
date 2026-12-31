"use strict";
// The glitch sequencer and the macro table. Joined in front of app.js by build.py, so only functions and plain data here.
const FIELDS = [["amount", 5, 0, 100, "%"], ["volume", 1, 0, 100, "%"], ["pitch", 2, -24, 24, "st"], ["pan", 3, -100, 100, ""], ["chance", 4, 0, 100, "%"], ["gate", 6, 0, 100, "%"], ["filter", 7, -100, 100, ""], ["fm", 8, -100, 100, "%"], ["bands", 9, 0, 6, ""]], PLAIN = [0, 100, 0, 0, 100, 50, 100, 0, 0, 0], BANDS = 8, MASKS = [7, 1, 2, 4, 3, 6, 5], STEPS = 128;
const LANES = { amount: "Intensité de l'action choisie", volume: "Volume du pas : 0 le rend muet", pitch: "Hauteur du pas en demi-tons", pan: "Place entre gauche et droite", chance: "Probabilité que le pas agisse ; sinon le son passe tel quel", gate: "Durée du pas : court, il découpe le son", filter: "Filtre du pas. Vers le bas : garde les graves. Vers le haut : garde les aigus. Au milieu : ouvert", fm: "Ajoute ou retire de la modulation FM pendant ce pas : le timbre change à chaque pas", bands: "Fréquences que le pas touche : aigus, médiums, graves. Les autres passent sans être coupées" };
const INK = ["#77705f", "#f0bd84", "#e39a62", "#9f7ccb", "#d0644c", "#c78aa6", "#86b98a", "#a9c08a", "#cfc6b2", "#b9a3e0"];
const GLYPHS = ["M3 8H19", "M4 3V13M9 3V13M14 3V13M19 3V13", "M2 3V13M10 3V13M15 3V13M18 3V13M20 3V13", "M20 8H4M9 3L4 8L9 13", "M2 3C9 3 15 6 20 14", "M1 8C4 0 8 0 11 8S18 16 21 8", "M16 8A5 5 0 1 1 13 3.4M10 2.4L14 3.6L12.6 7", "M3 5H4.5M8 11H9.5M12 4H13.5M17 9H18.5M7 7H8.5M13 12.5H14.5M19 4H20.5", "M2 4H7L15 12H20M2 12H7L15 4H20", "M3 13L8 5L13 13M9 9L14 1L19 9"];
const HINTS = ["Laisse passer le son", "Répète le début du pas", "Répète de plus en plus vite", "Rejoue à l'envers ce qui précède", "Ralentit jusqu'à l'arrêt", "Va-et-vient, comme sur un vinyle", "Boucle si courte qu'elle devient une note", "Nuage de grains pris dans ce qui précède", "Rejoue une tranche plus ancienne, au hasard", "Décale toutes les fréquences : métallique"];
let ACTIONS = [], PATTERNS = [], ROUTES = [], steps = Array.from({ length: STEPS }, () => [...PLAIN]), routes = [], lane = 0, brush = 1, bank = 0, past = [], clip = null, chosenSteps = null, macroShown = 0;
const trace = Array.from({ length: STEPS }, () => ({ peak: new Float32Array(16), last: -1, did: 0 })); let playing = -1;
const stepCount = () => 16 << val[id.mut_len], perBank = () => (small.matches ? 16 : 32), banks = () => Math.max(1, Math.ceil(stepCount() / perBank()));

// ---------------------------------------------------------------- the steps
function sendSteps(at = 0, n = STEPS) { post({ t: "steps", at, list: steps.slice(at, at + n) }); }
function sendPatch() { sendSteps(); routes.forEach(([param, depth], i) => post({ t: "route", i, param, depth })); sendLinks(); }
function touched(at, n) { sendSteps(at, n); if (!dirty) { dirty = true; title(); } patternName(); keep(); }
function remember() { past.push(JSON.stringify([steps, val[id.mut_len], val[id.mut_rate]])); if (past.length > 40) past.shift(); $("#q-undo").disabled = false; }
function undo() { const s = past.pop(); if (!s) return; let l, q; [steps, l, q] = JSON.parse(s); if (l !== val[id.mut_len]) set(id.mut_len, l); if (q !== val[id.mut_rate]) set(id.mut_rate, q); gestureEnd(); $("#q-undo").disabled = !past.length; touched(0, STEPS); }
const fullStep = (s) => PLAIN.map((v, j) => s?.[j] ?? v);
const longOn = () => val[id.mut_retrig] > 0 && val[id.mut_notes] > 0 && val[id.mut_start] > 0;
/** One held note is enough: every step plays it again, at its own pitch, from the first step. */
function longNote(on) { set(id.mut_retrig, on ? 1 : 0); set(id.mut_notes, on ? 1 : 0); set(id.mut_start, on ? 1 : 0); if (on) set(id.mut_on, 1); gestureEnd(); if (riffOn) riff(true); }
function longButton(name) { const b = press("Long note", "Tiens une seule note : chaque pas la rejoue, avec sa hauteur, son filtre et sa FM", () => longNote(!longOn()), name); const draw = () => b.setAttribute("aria-pressed", longOn()); ["mut_retrig", "mut_notes", "mut_start"].forEach((n) => watchers[id[n]].push(draw)); draw(); return b; }
const samePattern = (p) => p.length === val[id.mut_len] && p.steps.every((s, k) => s.every((v, j) => v === steps[k][j]));
function patternName() { const k = PATTERNS.findIndex(samePattern); document.querySelectorAll(".patterns").forEach((s) => (s.value = k)); }
function usePattern(k) { if (k < 0) return; remember(); const p = PATTERNS[k]; steps = Array.from({ length: STEPS }, (_, i) => [...p.steps[i % p.steps.length]]); set(id.mut_len, p.length); set(id.mut_rate, p.rate); if (p.held) longNote(true); if (k && !val[id.mut_on]) set(id.mut_on, 1); gestureEnd(); bank = 0; touched(0, STEPS); }
/** A new pattern that stays musical: a motif of eight steps that comes back, strong beats mostly free, a fill at the end. */
function randomPattern() {
  remember(); const R = Math.random, n = stepCount(), pick = (l) => l[Math.floor(R() * l.length)], family = pick([[1, 1, 2, 3], [1, 6, 6, 9], [3, 8, 1, 5], [7, 1, 8, 3], [1, 2, 4, 9], [6, 1, 3, 7]]);
  const one = (k) => { const strong = k % 4 === 0, s = [...PLAIN]; if (R() > (strong ? 0.18 : 0.62)) { if (!strong && R() < 0.12) s[1] = 0; else if (R() < 0.2) s[6] = pick([30, 45, 60]); return s; } s[0] = pick(family); s[5] = Math.round(15 + R() * 75); if (R() < 0.22) s[2] = pick([12, 12, -12, 7, -5]); if (R() < 0.2) s[4] = pick([50, 70, 85]); if (R() < 0.15) s[3] = pick([-60, 60]); return s; }, long = longOn();
  const tint = (s) => { if (R() < 0.45) s[7] = Math.round((R() < 0.7 ? -1 : 1) * (20 + R() * 55)); if (R() < 0.4) s[8] = Math.round(R() * 140 - 50); if (R() < 0.14 && (s[0] || s[1] === 0)) s[9] = pick([2, 3, 5]); if (long && R() < 0.35) s[2] = pick([12, 12, 3, 7, 10, -12]); return s; };
  const motif = Array.from({ length: 8 }, (_, k) => tint(one(k))); for (let i = 0; i < STEPS; i++) steps[i] = i % 8 && i % 16 > 8 && R() < 0.3 ? tint(one(i)) : [...motif[i % 8]]; for (let i = 0; i < n; i += 16) { const at = i + 14 + Math.round(R()); steps[at] = [2, 100, 0, 0, 100, Math.round(40 + R() * 60), 100, 0, Math.round(R() * 60), 0]; }
  if (!steps.slice(0, n).some((s) => s[0])) steps[6][0] = 1; set(id.mut_on, 1); gestureEnd(); touched(0, STEPS);
}
const picked = () => chosenSteps || [bank * perBank(), Math.min(stepCount(), (bank + 1) * perBank())];
function copySteps() { const [a, b] = picked(); clip = steps.slice(a, b).map((s) => [...s]); $("#q-paste").disabled = false; }
function pasteSteps() { if (!clip) return; remember(); const a = picked()[0], n = Math.min(clip.length, STEPS - a); for (let i = 0; i < n; i++) steps[a + i] = [...clip[i]]; touched(a, n); }
function clearSteps() { remember(); const [a, b] = chosenSteps || [0, STEPS]; for (let i = a; i < b; i++) steps[i] = [...PLAIN]; touched(a, b - a); }
function turnSteps(d) { remember(); const n = stepCount(), was = steps.slice(0, n); for (let i = 0; i < n; i++) steps[(i + d + n) % n] = was[i]; touched(0, n); }
function doubleSteps() { const l = val[id.mut_len]; if (l > 2) return notice("Le motif fait déjà 128 pas."); remember(); const n = stepCount(); for (let i = 0; i < n; i++) steps[n + i] = [...steps[i]]; set(id.mut_len, l + 1); gestureEnd(); touched(0, STEPS); }

/** draws the steps from `from` to `to`. Full: with numbers, waves and the lane of values. */
function paintSteps(c, from, to, full) {
  const [g, w, h] = sheet(c); if (!w) return; const n = to - from, cw = w / n, on = val[id.mut_on] > 0, numbers = full ? 20 : 0, low = full ? Math.round(h * 0.4) : 0, top = numbers, tall = h - low - numbers - (full ? 6 : 0); g.textAlign = "center";
  for (let k = 0; k < n; k++) {
    const i = from + k, s = steps[i], x = k * cw, t = trace[i], here = playing >= 0 && Math.floor(playing) === i, act = here ? t.did : s[0], ink = INK[act] || INK[0];
    if (full) { const sel = chosenSteps && i >= chosenSteps[0] && i < chosenSteps[1]; g.fillStyle = sel ? "#6b4c80" : i % 4 ? "#0000" : "#ffffff0d"; g.fillRect(x + 1, 0, cw - 2, numbers - 3); g.fillStyle = sel ? "#fff" : i % 4 ? "#6d6658" : "#cfc6b2"; if (cw > 17 || i % 4 === 0) g.fillText(i + 1, x + cw / 2, 13); }
    g.fillStyle = here ? "#38342d" : i % 8 < 4 ? "#1b1a18" : "#141312"; g.fillRect(x + 1, top, cw - 2, tall);
    g.globalAlpha = on ? 1 : 0.4; if (s[0]) { g.fillStyle = INK[s[0]]; g.globalAlpha *= 0.12 + 0.2 * (s[5] / 100); g.fillRect(x + 1, top, cw - 2, tall); g.globalAlpha = on ? 1 : 0.4; g.fillRect(x + 1, top, cw - 2, 3); }
    // the sound this step really gave the last time it was played
    g.fillStyle = act ? ink : "#8f8a7f"; const mid = top + tall * (full ? 0.6 : 0.62), room = tall * (full ? 0.34 : 0.3), m = 16, bw = (cw - 4) / m; for (let j = 0; j < m; j++) { const v = Math.min(1, t.peak[j] * 1.25); if (v > 0.004) { g.globalAlpha = (on ? 1 : 0.4) * (here ? 1 : 0.55); g.fillRect(x + 2 + j * bw, mid - v * room, Math.max(0.6, bw * 0.75), Math.max(1, 2 * v * room)); } } g.globalAlpha = on ? 1 : 0.4;
    const size = Math.min(1.15, (cw - 4) / 22); if (act) { g.save(); g.translate(x + cw / 2 - 11 * size, top + 7); g.scale(size, size); g.strokeStyle = here ? "#fff6e2" : ink; g.lineWidth = 1.8; g.stroke(shapes[act]); g.restore(); } else if (s[1] === 0) { g.fillStyle = "#6d6658"; g.fillRect(x + cw / 2 - 4, top + 14, 8, 2); }
    if (s[6] < 100 && s[1]) { g.fillStyle = "#0b0b0ab0"; g.fillRect(x + 1 + ((cw - 2) * s[6]) / 100, top + tall - (full ? 8 : 5), ((cw - 2) * (100 - s[6])) / 100, full ? 8 : 5); }
    if (here) { g.fillStyle = "#fff6e2"; g.fillRect(x + 1 + (cw - 2) * (playing % 1), top, 1.5, tall); }
    if (full && lane === BANDS) { const y0 = h - low, m = MASKS[s[9]]; for (let j = 0; j < 3; j++) { const lit = m >> (2 - j) & 1; g.fillStyle = lit ? (m === 7 ? "#3a372f" : ["#cfc6b2", "#b9a27c", "#8d6a4c"][j]) : "#161513"; g.fillRect(x + 1, y0 + (j * low) / 3 + 1, cw - 2, low / 3 - 2); if (cw > 30) { g.fillStyle = m === 7 ? "#8d8676" : lit ? "#17140f" : "#5a5447"; g.fillText(["High", "Mid", "Low"][j], x + cw / 2, y0 + ((j + 0.5) * low) / 3 + 4); } } }
    else if (full) { const [, f, lo, hi] = FIELDS[lane], y0 = h - low, zero = lo < 0 ? 0.5 : 0, v = (s[f] - lo) / (hi - lo); g.globalAlpha = 1; g.fillStyle = i % 8 < 4 ? "#161513" : "#11100f"; g.fillRect(x + 1, y0, cw - 2, low); const used = lane !== 0 || s[0] > 0; g.fillStyle = used ? (lane === 0 ? INK[s[0]] : lane === 6 ? (s[f] > 0 ? "#9f7ccb" : "#f0bd84") : "#b9a27c") : "#3a372f"; const a = y0 + low * (1 - Math.max(v, zero)), b = y0 + low * (1 - Math.min(v, zero)); g.fillRect(x + 3, a, cw - 6, Math.max(2, b - a)); if (cw > 30 || here) { g.fillStyle = v > 0.82 ? "#17140f" : "#cfc6b2"; g.fillText(s[f], x + cw / 2, v > 0.82 ? a + 14 : a - 4); } }
    g.globalAlpha = 1;
  }
  for (let k = 4; k < n; k += 4) { g.fillStyle = "#57503f"; g.fillRect(Math.round(k * cw) - 0.5, top, 1, h - top); } g.textAlign = "left";
}
let shapes = [];
function bindSteps(c, range, full) {
  let mode = null, was = -1, value = 0, line = 0, solo = false; c.style.touchAction = "none";
  const at = (e) => { const r = c.getBoundingClientRect(), [a, b] = range(), y = (e.clientY - r.top) / r.height, x = clamp((e.clientX - r.left) / r.width, 0, 0.9999), low = full ? 0.4 : 0; return { i: a + Math.floor(x * (b - a)), part: full && y * r.height < 20 * scale ? "pick" : y > 1 - low ? "lane" : "act", v: clamp((1 - y) / (low || 1), 0, 0.9999) }; };
  const cell = (i) => { let m = MASKS[steps[i][9]]; m = m === 7 && solo ? 1 << line : value ? m | (1 << line) : m & ~(1 << line); steps[i][9] = MASKS.indexOf(m || 7); };
  const lay = (i, v) => { const [, f, lo, hi] = FIELDS[lane]; steps[i][f] = Math.round(lo + v * (hi - lo)); if (lo === -100 && Math.abs(steps[i][f]) < 7) steps[i][f] = 0; };
  const move = (e, first) => { const p = at(e); if (first) mode = p.part; if (mode === "pick") { if (first) was = p.i; chosenSteps = [Math.min(was, p.i), Math.max(was, p.i) + 1]; return; }
    if (first) { remember(); value = steps[p.i][0] === brush ? 0 : brush; was = p.i; if (lane === BANDS && mode === "lane") { line = Math.floor(p.v * 3); const m = MASKS[steps[p.i][9]]; solo = m === 7; value = m === 7 || !(m >> line & 1) ? 1 : 0; } } const a = Math.min(was, p.i), b = Math.max(was, p.i); if (mode === "act") { if (first || p.i !== was) for (let i = a; i <= b; i++) { steps[i][0] = value; if (value && steps[i][1] === 0) steps[i][1] = 100; } } else for (let i = a; i <= b; i++) lane === BANDS ? cell(i) : lay(i, p.v); was = p.i; touched(a, b - a + 1); };
  c.addEventListener("pointerdown", (e) => { if (e.button) return; c.setPointerCapture(e.pointerId); if (at(e).part !== "pick") chosenSteps = null; move(e, true); }); c.addEventListener("pointermove", (e) => mode && move(e, false)); const up = () => { if (mode === "pick" && chosenSteps && chosenSteps[1] - chosenSteps[0] === 1 && chosenSteps[0] === up.one) { chosenSteps = null; up.one = -1; } else up.one = mode === "pick" && chosenSteps ? chosenSteps[0] : -1; mode = null; }; c.addEventListener("pointerup", up); c.addEventListener("pointercancel", up);
  if (full) c.addEventListener("dblclick", (e) => { const p = at(e); if (p.part === "lane") { const f = FIELDS[lane][1]; steps[p.i][f] = PLAIN[f]; touched(p.i, 1); } });
}
/** called for each picture of the sound: keeps the level of every sixteenth of the step being played */
function follow(d) {
  const s = d[11]; if (!(s >= 0)) { playing = -1; return; } const i = Math.floor(s), t = trace[i], k = Math.min(15, Math.floor((s - i) * 16)); let m = 0; for (let j = LIVE + 1500; j < LIVE + 2048; j++) m = Math.max(m, Math.abs(d[j])); if (shredOn()) followShred(d, m);
  if (Math.floor(playing) !== i) { t.peak.fill(0); t.last = 0; } for (let j = Math.min(t.last, k); j <= k; j++) t.peak[j] = Math.max(j === k ? t.peak[j] : 0, m); t.last = k; t.did = d[12]; playing = s;
}
function drawSteps(tab) {
  if (shredOn()) return drawShred(tab);
  if (tab === "mutation") { if (bank >= banks()) bank = 0; const r = [bank * perBank(), Math.min(stepCount(), (bank + 1) * perBank())]; paintSteps($("#q-steps"), r[0], r[1], true); const f = Math.floor(playing / perBank()); document.querySelectorAll("#q-banks button").forEach((b, k) => { b.hidden = k >= banks() || banks() < 2; b.setAttribute("aria-pressed", k === bank); b.classList.toggle("live", playing >= 0 && f === k); }); }
  else if (tab === "main") { const n = stepCount(), per = Math.min(n, small.matches ? 16 : 32), at = playing >= 0 ? Math.floor(playing / per) * per : 0; stripAt = Math.min(at, n - per); paintSteps($("#strip-steps"), stripAt, stripAt + per, false); }
}
let stripAt = 0;
const icon = (k) => { const g = svg("svg", { viewBox: "0 0 23 16", class: "glyph" }); g.append(svg("path", { d: GLYPHS[k] })); g.style.color = INK[k]; return g; };
function patternList() { const s = el("select", "patterns"); s.setAttribute("aria-label", "Motif"); const own = el("option", "", "My pattern"); own.value = -1; own.disabled = true; s.append(own, ...PATTERNS.map((p, k) => { const e = el("option", "", p.name); e.value = k; return e; })); s.onchange = () => { usePattern(+s.value); s.blur(); }; s.title = "Motifs prêts à jouer"; return s; }
const press = (text, hint, f, name) => { const b = el("button", "", text); b.type = "button"; b.title = hint; b.onclick = f; if (name) b.id = name; return b; };
function buildMutation() {
  shapes = GLYPHS.map((d) => new Path2D(d)); const I = (n) => id[n], page = $("#mutation"), bar = el("div", "bar"), tools = el("div", "bar"), values = el("div", "seg"), brushes = el("div", "brushes"), knobs = el("div", "row"), grid = el("canvas"); grid.id = "q-steps"; grid.setAttribute("role", "img"); grid.setAttribute("aria-label", "Pas du séquenceur : en haut les actions, en bas les valeurs");
  const sync = el("div", "seg"); sync.id = "q-banks"; for (let k = 0; k < 8; k++) { const b = press("", "Partie du motif", () => { bank = k; chosenSteps = null; }); sync.append(b); b.relabel = () => (b.textContent = `${k * perBank() + 1}-${(k + 1) * perBank()}`); b.relabel(); } small.addEventListener("change", () => sync.childNodes.forEach((b) => b.relabel()));
  bar.append(el("h2", "phone", "Glitch sequencer"), toggle(I("mut_on"), "On"), patternList(), press("Random", "Invente un nouveau motif", randomPattern, "q-random"), longButton("q-long"), choice(I("mut_len"), "Steps", "side"), choice(I("mut_rate"), "Step", "side"), choice(I("mut_start"), "Follows", "side"), choice(I("mut_notes"), "Pitch", "side"), toggle(I("mut_retrig"), "Retrigger"), sync);
  ACTIONS.forEach((a, k) => { const b = press("", HINTS[k] + (k ? ". Touche les pas pour la poser" : ""), () => { brush = k; mark(); }); b.append(icon(k), el("span", "", a.name)); brushes.append(b); }); const mark = () => { brushes.childNodes.forEach((b, k) => b.setAttribute("aria-pressed", k === brush)); }; mark();
  FIELDS.forEach(([n], k) => { const b = press(n, LANES[n], () => { lane = k; label(); }); values.append(b); }); const label = () => values.childNodes.forEach((b, k) => b.setAttribute("aria-pressed", k === lane)); label();
  tools.append(values, press("Undo", "Annule la dernière modification du motif", undo, "q-undo"), press("Copy", "Copie les pas choisis (touche leurs numéros), ou toute la partie visible", copySteps, "q-copy"), press("Paste", "Colle à partir du pas choisi", pasteSteps, "q-paste"), press("Double", "Double la longueur en répétant le motif", doubleSteps, "q-double"), press("‹", "Décale le motif d'un pas vers la gauche", () => turnSteps(-1), "q-left"), press("›", "Décale le motif d'un pas vers la droite", () => turnSteps(1), "q-right"), press("Clear", "Efface les pas choisis, ou tout", clearSteps, "q-clear"));
  knobs.id = "q-knobs"; knobs.append(...[["mut_mix"], ["mut_amount"], ["mut_chance"], ["mut_chaos", 0, "hot"], ["mut_swing"], ["mut_human"], ["mut_smooth"], ["mut_res"], ["mut_sweep", 0, "unshred"], ["band_low", "Low / mid"], ["band_high", "Mid / high"], ["mut_low", "Keep bass"], ["mut_decay", "Rep. fade"], ["mut_rise", "Rep. pitch"], ["mut_shift", 0, "mod"], ["mut_width"]].map(([n, l, c]) => knob(I(n), l || null, { cls: c || "" })));
  page.append(bar, brushes, grid, tools, knobs); bindSteps(grid, () => [bank * perBank(), Math.min(stepCount(), (bank + 1) * perBank())], true); $("#q-undo").disabled = $("#q-paste").disabled = true;
  // the short version, under the main page
  const strip = $("#strip"), line = el("div", "bar"), mini = el("canvas"); mini.id = "strip-steps"; mini.setAttribute("role", "img"); mini.setAttribute("aria-label", "Pas du séquenceur"); line.append(el("h2", "", "Glitch sequencer"), toggle(I("mut_on"), "On", true), patternList(), press("Random", "Invente un nouveau motif", randomPattern, "strip-random"), longButton("strip-long"), go("mutation")); strip.append(line, mini); bindSteps(mini, () => [stripAt, stripAt + Math.min(stepCount(), small.matches ? 16 : 32)], false);
  watchers[I("mut_len")].push(patternName); patternName(); buildShred();
}

// ---------------------------------------------------------------- macros
const pushOf = (i) => { let s = 0; for (let r = 0; r < routes.length; r++) if (routes[r][0] === i) s += val[MACRO + (r >> 3)] * routes[r][1]; return s; };
let MACRO = 0;
/** value once the macros have moved it: what the engine plays */
const eff = (i) => { const p = pushOf(i); return p ? toReal(i, toNorm(i, val[i]) + p) : val[i]; };
function setRoute(i, param, depth) { const old = routes[i][0]; routes[i] = [param, depth]; post({ t: "route", i, param, depth }); if (old >= 0) redraw(old); if (param >= 0) redraw(param); if (!dirty) { dirty = true; title(); } keep(); drawRoutes(); }
let drawRoutes = () => {};
const says = (k) => routes.slice(k * 8, k * 8 + 8).filter((r) => r[0] >= 0).map(([p, d]) => `${P[p].group} ${P[p].name} ${d > 0 ? "+" : "−"}${Math.abs(Math.round(d * 100))}`).join(", ");
function buildMacros() {
  const page = $("#macro-edit"), names = el("div", "macro-tabs"), table = el("div", "routes"), rows = []; const choices = P.map((p, i) => [p, i]).filter(([p, i]) => p.curve !== "list" && (i < MACRO || i >= MACRO + 8)); const groups = [...new Set(choices.map(([p]) => p.group))];
  for (let k = 0; k < 8; k++) { const b = press(P[MACRO + k].name, "Voir ce que cette macro déplace", () => { macroShown = k; drawRoutes(); }); names.append(b); }
  for (let j = 0; j < 8; j++) { const s = el("select"), d = el("input"), v = el("span", "depth"), x = press("×", "Retire cette liaison", () => setRoute(macroShown * 8 + j, -1, 0)), line = el("div", "route"); s.setAttribute("aria-label", `Réglage ${j + 1}`); const none = el("option", "", "-"); none.value = -1; s.append(none); for (const g of groups) { const o = el("optgroup"); o.label = g; o.append(...choices.filter(([p]) => p.group === g).map(([p, i]) => { const e = el("option", "", p.name.startsWith(g) ? p.name : `${g} ${p.name}`); e.value = i; return e; })); s.append(o); }
    d.type = "range"; d.min = -100; d.max = 100; d.setAttribute("aria-label", `Profondeur ${j + 1}`); s.onchange = () => { const at = macroShown * 8 + j; setRoute(at, +s.value, routes[at][1] || 0.3); s.blur(); }; d.oninput = () => { const at = macroShown * 8 + j; if (routes[at][0] >= 0) setRoute(at, routes[at][0], d.value / 100); }; line.append(s, d, v, x); table.append(line); rows.push([s, d, v, x]); }
  const dial = el("div", "macro-dial"), note = el("p", "", "Each macro moves up to eight settings at once. The coloured ring on a knob shows where the macros take it."); const dials = Array.from({ length: 8 }, (_, k) => { const e = knob(MACRO + k, P[MACRO + k].name, { again: true, cls: "macro" }); dial.append(e); return e; });
  drawRoutes = () => { names.childNodes.forEach((b, k) => b.setAttribute("aria-pressed", k === macroShown)); dials.forEach((e, k) => (e.hidden = k !== macroShown)); rows.forEach(([s, d, v, x], j) => { const [p, a] = routes[macroShown * 8 + j]; s.value = p; d.value = Math.round(a * 100); d.disabled = x.disabled = p < 0; v.textContent = p < 0 ? "" : `${a > 0 ? "+" : ""}${Math.round(a * 100)} %`; }); document.querySelectorAll(".macro[data-macro]").forEach((e) => (e.title = says(+e.dataset.macro))); };
  const head = el("div", "head"); head.append(el("h2", "", "Macros"), names, press("Default", "Remet les liaisons d'origine de cette macro", () => { for (let j = 0; j < 8; j++) setRoute(macroShown * 8 + j, ...ROUTES[macroShown * 8 + j]); }, "macro-default")); const left = el("div", "macro-left"); left.append(dial, note); page.append(head, left, table); drawRoutes();
}

// ---------------------------------------------------------------- the skull follows the sequencer
let art = null, glow = 0;
function drawSkull(g, w, h, d, level) {
  if (!art) { art = new Image(); art.src = getComputedStyle($("#rig")).getPropertyValue("--dial").trim().replace(/^url\(["']?/, "").replace(/["']?\)$/, ""); } if (!art.complete || !art.naturalWidth) return; const k = art.naturalWidth / w, cx = w * 0.4975, cy = h * 0.5013, r = w * 0.272, act = playing >= 0 && level > 0.004 ? d[12] : 0;
  glow += (Math.min(1, level * 1.6) - glow) * (level * 1.6 > glow ? 0.5 : 0.12); g.save(); g.beginPath(); g.arc(cx, cy, r, 0, 7); g.clip();
  if (act && !still.matches) {
    const i = Math.floor(playing), f = playing - i, s = steps[i], a = Math.max(0.25, s[5] / 100), rnd = (n) => { const x = Math.sin(n * 127.1 + i * 311.7) * 43758.5453; return x - Math.floor(x) - 0.5; }, bands = act === 7 ? 18 : 11, size = (2 * r) / bands, hit = Math.floor(f * (2 + a * 7)), fall = 1 - f;
    for (let n = 0; n < bands; n++) { const y = cy - r + n * size; let from = y, dx = 0;
      if (act === 1) dx = (hit % 2 ? 1 : -1) * 22 * a * (rnd(n >> 1) > 0 ? 1 : -0.4) * (hit ? 1 : 0); else if (act === 2) dx = rnd(n + Math.floor(f * f * 14) * 17) * 60 * a * f; else if (act === 3) dx = (n % 2 ? 1 : -1) * 26 * a * fall; else if (act === 4) from = y - (y - cy + r) * 0.3 * a * f * f; else if (act === 5) dx = Math.sin(n * 0.7 + f * 6.3 * (1 + a * 2)) * 24 * a; else if (act === 6) dx = rnd(n * 7 + tick) * 12 * a; else if (act === 7) dx = rnd(n + Math.floor(f * 4) * 31) * 70 * a; else if (act === 8) from = cy - r + ((n + 3 + Math.floor((rnd(1) + 0.5) * 5)) % bands) * size; else dx = Math.sin(n * 1.9 + tick * 0.3) * 9 * a;
      g.drawImage(art, (cx - r) * k, from * k, 2 * r * k, size * k, cx - r + dx, y, 2 * r, size + 0.6); }
    if (act === 9) { g.globalAlpha = 0.35; g.globalCompositeOperation = "lighter"; g.drawImage(art, (cx - r) * k, (cy - r) * k, 2 * r * k, 2 * r * k, cx - r + 10 * a, cy - r - 4, 2 * r, 2 * r); g.globalAlpha = 1; g.globalCompositeOperation = "source-over"; }
  }
  // the spirals in its sockets and in its throat light up with the level: the picture itself, brighter
  if (glow > 0.01) { g.globalCompositeOperation = "lighter"; for (const [x, y, q, m] of [[358, 258, 46, 1], [570, 255, 44, 1], [463, 488, 64, 0.8]]) { const X = (x / 932) * w, Y = (y / 750) * h, Q = (q / 932) * w; g.save(); g.beginPath(); g.arc(X, Y, Q, 0, 7); g.clip(); g.globalAlpha = Math.min(1, glow * m); for (let n = 0; n < 2; n++) g.drawImage(art, (X - Q) * k, (Y - Q) * k, 2 * Q * k, 2 * Q * k, X - Q, Y - Q, 2 * Q, 2 * Q); const z = g.createRadialGradient(X, Y, 0, X, Y, Q); z.addColorStop(0, "#a685d8"); z.addColorStop(0.5, "#6b4c9055"); z.addColorStop(1, "#0000"); g.globalAlpha = Math.min(0.45, glow * 0.45 * m); g.fillStyle = z; g.fillRect(X - Q, Y - Q, 2 * Q, 2 * Q); g.restore(); } }
  g.restore(); g.globalAlpha = 1; g.globalCompositeOperation = "source-over";
}
const LFO_AT = 13, PUSH_AT = 22, LIVE = 171;                                                 // where the picture of the sound starts in what the engine sends
