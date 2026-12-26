// The LFOs and the free modulation matrix. Joined in front of app.js by build.py: functions and plain data only.
const LINKS = 16, LFOS = 4;
let SOURCES = [], links = [], armed = 0, drawLinks = () => {}, DEPTH = 0;     // links: [source, parameter, through]; the depth of each line is a parameter
const movers = [], history = Array.from({ length: LFOS }, () => new Float32Array(96)); let historyAt = 0;     // movers[i]: draws where parameter i really is
const cleanLinks = (l) => Array.from({ length: LINKS }, (_, k) => { const [s, p, v] = l?.[k] ?? []; return s > 0 && s < SOURCES.length && linkable(p) ? [s, p, v > 0 && v < SOURCES.length ? v : 0] : [0, -1, 0]; });
const linkable = (i) => !!P[i] && !P[i].choices && (i < id.lfo1_shape || i === id.pitch) && !(i >= MACRO && i < MACRO + 8);
const label = (i) => (P[i].name.startsWith(P[i].group) ? P[i].name : `${P[i].group} ${P[i].name}`);
const sendLinks = () => links.forEach(([source, param, via], i) => post({ t: "link", i, source, param, via }));
function setLink(k, source, param, via) {
  links[k] = [source, param, via]; const [s, p] = links[k]; post(s > 0 && p >= 0 ? { t: "link", i: k, source, param, via } : { t: "link", i: k, source: 0, param: -1, via: 0 }); if (!dirty) { dirty = true; title(); } keep(); drawLinks();
}
/** The matrix as saved with a sound: text ids only. */
const linksOut = () => links.flatMap(([s, p, v], k) => (s > 0 && p >= 0 ? [[k, SOURCES[s].id, P[p].id, SOURCES[v].id]] : []));
function linksIn(list) { const out = []; if (Array.isArray(list)) for (const m of list) if (m?.length === 4 && m[0] >= 0 && m[0] < LINKS) out[m[0]] = [SOURCES.findIndex((s) => s.id && s.id === m[1]), id[m[2]] ?? -1, Math.max(0, SOURCES.findIndex((s) => s.id && s.id === m[3]))]; return cleanLinks(out); }

// "Send to a knob": arm a source, then touch any knob on any page
function arm(source) { armed = armed === source ? 0 : source; document.body.classList.toggle("arming", !!armed); $("#arm").hidden = !armed; if (armed) $("#arm span").textContent = `${SOURCES[armed].name} : touche le potard à faire bouger, sur n'importe quelle page`; document.querySelectorAll("[data-arm]").forEach((b) => b.setAttribute("aria-pressed", +b.dataset.arm === armed)); }
function connect(param) {
  const source = armed, same = links.findIndex(([s, p]) => s === source && p === param), k = same >= 0 ? same : links.findIndex(([s, p]) => !s || p < 0); arm(source);
  if (k < 0) return notice("Les 16 lignes de la matrice sont prises. Libères-en une sur la page LFO."); if (same < 0) { setLink(k, source, param, 0); set(DEPTH + k, 0.3); gestureEnd(); } notice(`${SOURCES[source].name} bouge ${label(param)} de ${show(DEPTH + k)}. Dose-le sur la page LFO, ligne ${k + 1}.`);
}
const armButton = (source, text = "Send to a knob") => { const b = press(text, "Touche ensuite n'importe quel potard : cette source le fera bouger", () => arm(source)); b.className = "send"; b.dataset.arm = source; b.setAttribute("aria-pressed", false); return b; };

const wave = (shape, x) => { x -= Math.floor(x); return shape === 0 ? Math.sin(2 * Math.PI * x) : shape === 1 ? (x < 0.25 ? 4 * x : x < 0.75 ? 2 - 4 * x : 4 * x - 4) : shape === 2 ? 2 * x - 1 : shape === 3 ? 1 - 2 * x : x < 0.5 ? 1 : -1; };
function drawLfos() {                                            // the curve of a turn and where the engine is on it; for the random shapes, what it has just played
  for (let l = 0; l < LFOS; l++) {
    const [g, w, h] = sheet($("#lfo-" + l)); if (!w) continue; const shape = val[id[`lfo${l + 1}_shape`]], Y = (v) => h / 2 - v * (h / 2 - 7), d = display; g.fillStyle = "#ffffff12"; g.fillRect(0, h / 2, w, 1); for (let k = 1; k < 4; k++) g.fillRect((w * k) / 4, 0, 1, h);
    const random = shape > 4, at = d ? d[LFO_AT + l] : 0, v = d ? d[LFO_AT + LFOS + l] : 0; g.beginPath();
    if (random) for (let k = 0; k < 96; k++) { const y = Y(history[l][(historyAt + k) % 96]); k ? g.lineTo((k / 95) * w, y) : g.moveTo(0, y); } else { const phase = val[id[`lfo${l + 1}_phase`]] / 360; for (let k = 0; k <= 160; k++) { const y = Y(wave(shape, k / 160 + phase)); k ? g.lineTo((k / 160) * w, y) : g.moveTo(0, y); } }
    g.strokeStyle = "#b49ad6"; g.lineWidth = 1.8; g.stroke(); if (!d) continue; const phase = val[id[`lfo${l + 1}_phase`]] / 360, x = random ? w - 4 : (((at - phase) % 1) + 1) % 1 * w; g.fillStyle = "#f3e6c4"; g.beginPath(); g.arc(x, Y(v), 4.2, 0, 7); g.fill();
  }
}
const lastPush = new Map();
function followLinks(d) {                                        // the violet point on a knob: where the matrix has it now, from the engine
  if (d) { historyAt = (historyAt + 1) % 96; for (let l = 0; l < LFOS; l++) history[l][(historyAt + 95) % 96] = d[LFO_AT + LFOS + l]; }
  const now = new Map(); links.forEach(([s, p], k) => { if (s > 0 && p >= 0) now.set(p, (now.get(p) || 0) + (d ? d[PUSH_AT + k] : 0)); }); for (const p of lastPush.keys()) if (!now.has(p)) { lastPush.delete(p); for (const f of movers[p]) f(null); }
  for (const [p, v] of now) if (Math.abs((lastPush.get(p) ?? 9) - v) > 0.002) { lastPush.set(p, v); for (const f of movers[p]) f(v); }
}
function depthSlider(i) {
  const s = el("input", "slide"), read = el("input", "read"); s.type = "range"; s.min = -100; s.max = 100; s.setAttribute("aria-label", `${P[i].name}, curseur`); s.oninput = () => set(i, s.value / 100); s.onchange = () => gestureEnd(true); s.ondblclick = () => { set(i, 0); gestureEnd(); }; s.addEventListener("contextmenu", (e) => menu(i, e));
  read.id = "v-" + P[i].id; read.setAttribute("aria-label", P[i].name); read.spellcheck = false; read.enterKeyHint = "done"; read.addEventListener("focus", () => setTimeout(() => read.select())); read.addEventListener("keydown", (e) => { e.stopPropagation(); if (e.key === "Enter") read.blur(); }); read.addEventListener("change", () => { const v = parse(i, read.value); if (v != null) { set(i, v); gestureEnd(); } draw(); });
  const draw = () => { s.value = Math.round(val[i] * 100); if (document.activeElement !== read) read.value = `${val[i] > 0 ? "+" : ""}${Math.round(val[i] * 100)} %`; }; watchers[i].push(draw); draw(); return [s, read];
}
function buildLfos() {
  DEPTH = id.mat1_depth; const page = $("#lfo"), line = (...k) => { const e = el("div", "line"); e.append(...k); return e; };
  for (let l = 0; l < LFOS; l++) {
    const I = (n) => id[`lfo${l + 1}_${n}`], s = box("p-lfo", `LFO ${l + 1}`), c = el("canvas", "screen"), rate = knob(I("rate"), "Rate"); c.id = "lfo-" + l; c.setAttribute("role", "img"); c.setAttribute("aria-label", `Forme du LFO ${l + 1}`); s.firstChild.append(armButton(1 + l)); const pick = el("div", "picks"); pick.append(choice(I("shape"), "Shape"), choice(I("speed"), "Speed"), choice(I("start"), "Follows")); s.append(c, pick, line(rate, knob(I("phase"), "Phase"), knob(I("rise"), "Rise"))); page.append(s);
    const free = () => rate.classList.toggle("idle", val[I("speed")] > 0); watchers[I("speed")].push(free); free();
  }
  const env = box("p-menv", "Mod envelope", envelope(["menv_a", "menv_d", "menv_s", "menv_r"].map((n) => id[n]), "Enveloppe de modulation"), line(...["a", "d", "s", "r"].map((n) => knob(id["menv_" + n])))); env.firstChild.append(armButton(5)); env.append(el("p", "", "Violet point on a knob: where the matrix has it right now.")); page.append(env);
  const table = el("div", "links"), rows = [], targets = P.map((p, i) => [p, i]).filter(([, i]) => linkable(i)), groups = [...new Set(targets.map(([p]) => p.group))], heads = (n) => { const e = el("div", "link titles"); for (const t of ["Source", "Knob", "Depth", "", "Through", ""]) e.append(el("span", "", t)); e.style.gridColumn = n; return e; };
  const list = (text, wide) => { const s = el("select"); s.setAttribute("aria-label", text); if (!wide) SOURCES.forEach((x, k) => { const e = el("option", "", x.name); e.value = k; s.append(e); }); else { const none = el("option", "", "-"); none.value = -1; s.append(none); for (const g of groups) { const o = el("optgroup"); o.label = g; o.append(...targets.filter(([p]) => p.group === g).map(([, i]) => { const e = el("option", "", label(i)); e.value = i; return e; })); s.append(o); } } return s; };
  table.append(heads(1), heads(2));
  for (let k = 0; k < LINKS; k++) {
    const a = list(`Source ${k + 1}`), b = list(`Potard ${k + 1}`, true), v = list(`Dosée par, ligne ${k + 1}`), x = press("×", "Vide cette ligne", () => { setLink(k, 0, -1, 0); set(DEPTH + k, 0); gestureEnd(); }), r = el("div", "link"); v.options[0].textContent = "via -"; v.title = "Une deuxième source qui dose la première. Exemple : LFO 1 dosé par la molette."; const change = () => { const fresh = !(links[k][0] > 0 && links[k][1] >= 0) && +a.value > 0 && +b.value >= 0; setLink(k, +a.value, +b.value, +v.value); if (fresh && !val[DEPTH + k]) { set(DEPTH + k, 0.3); gestureEnd(); } }; for (const s of [a, b, v]) s.onchange = () => { change(); s.blur(); };
    r.append(a, b, ...depthSlider(DEPTH + k), v, x); table.append(r); rows.push([r, a, b, v]);
  }
  drawLinks = () => rows.forEach(([r, a, b, v], k) => { const [s, p, t] = links[k]; a.value = s; b.value = p; v.value = t; r.classList.toggle("on", s > 0 && p >= 0); });
  page.append(box("p-links", "Modulation matrix", table)); drawLinks();
  $("#arm button").onclick = () => arm(armed); addEventListener("keydown", (e) => { if (e.key === "Escape" && armed) arm(armed); });
  document.addEventListener("pointerdown", (e) => { if (!armed) return; const k = e.target.closest?.(".knob"); if (!k) return; e.preventDefault(); e.stopPropagation(); const i = +k.dataset.i; linkable(i) ? connect(i) : notice("Ce potard ne se module pas. Choisis-en un autre."); }, true);
}
