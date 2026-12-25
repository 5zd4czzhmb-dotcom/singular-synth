"use strict";
// Interface of VORTEX. Inside the VST3 it drives the native engine; in a browser, the same engine compiled to WebAssembly.
// Every control is built from the parameter table of the engine (core/src/Params.cpp), so none can exist without a parameter.
const $ = (s, e = document) => e.querySelector(s), native = window.__JUCE__?.backend, still = matchMedia("(prefers-reduced-motion: reduce)");
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
const svg = (tag, a = {}) => { const e = document.createElementNS("http://www.w3.org/2000/svg", tag); for (const k in a) e.setAttribute(k, a[k]); return e; };
const clamp = (v, a, b) => Math.min(b, Math.max(a, v)), OPS = 6;
let P = [], ALGOS = [], PRESETS = [], id = {}, val = [], name = "Init", dirty = false, sel = 0;
const watchers = [];                                             // watchers[i]: functions that redraw what shows parameter i

// ---------------------------------------------------------------- values
const toReal = (i, n) => { const p = P[i]; n = clamp(n, 0, 1); const s = p.max - p.min; return p.curve === "lin" ? p.min + n * s : p.curve === "sq" ? p.min + n * n * s : p.curve === "log" ? p.min * Math.pow(p.max / p.min, n) : Math.round(p.min + n * s); };
const toNorm = (i, v) => { const p = P[i]; v = clamp(v, p.min, p.max); const s = p.max - p.min; return p.curve === "sq" ? Math.sqrt((v - p.min) / s) : p.curve === "log" ? Math.log(v / p.min) / Math.log(p.max / p.min) : (v - p.min) / s; };
const show = (i, v = val[i]) => {
  const p = P[i], u = p.unit; if (p.choices) return p.choices[Math.round(v)];
  switch (u) {
    case "%": return `${Math.round(v * 100)} %`;
    case "s": return v < 0.01 ? `${(v * 1000).toFixed(2)} ms` : v < 1 ? `${Math.round(v * 1000)} ms` : `${v.toFixed(2)} s`;
    case "Hz": return v < 1000 ? `${Math.round(v)} Hz` : `${(v / 1000).toFixed(2)} kHz`;
    case "pan": { const k = Math.round(v * 100); return k ? (k < 0 ? "L" : "R") + Math.abs(k) : "C"; }
    case "x": return `× ${v.toFixed(v < 10 ? 2 : 1)}`;
    case "deg": return `${Math.round(v)}°`;
    case "dB": return v <= p.min ? "−∞ dB" : `${v.toFixed(1)} dB`;
    case "": return v.toFixed(2);
    default: return `${v.toFixed(1)} ${u}`;
  }
};
const parse = (i, text) => { const p = P[i], t = text.trim().toLowerCase().replace(",", "."), v = parseFloat(t.replace(/^[×lrc]\s*/, "")); if (!isFinite(v)) return null; switch (p.unit) { case "%": return v / 100; case "s": return /ms/.test(t) || !/s/.test(t) ? v / 1000 : v; case "Hz": return /k/.test(t) ? v * 1000 : v; case "pan": return (/^l/.test(t) ? -v : v) / 100; default: return v; } };
const TIPS = {
  ratio: "Fréquence de l'opérateur, en multiple de la note jouée. Valeurs entières : harmonique. Autres : métallique.", fine: "Désaccord fin en centièmes de demi-ton.", phase: "Point de départ de l'onde à chaque note.", level: "Niveau de l'opérateur. S'il en module un autre, c'est aussi la force de la modulation.", pan: "Position stéréo, quand l'opérateur est entendu directement.", fb: "L'opérateur se module lui-même : du timbre en dents de scie jusqu'au bruit.", mod: "Force avec laquelle cet opérateur transforme ceux qu'il alimente. Pour l'opérateur 1 : modulation croisée vers l'opérateur 2.", mode: "Façon de moduler : phase, fréquence, amplitude ou anneau.",
  fm: "Multiplie toutes les modulations de l'algorithme à la fois.", algo: "Qui module qui. Violet : modulation. Clair : ce que l'on entend.", fold: "Replie l'onde sur elle-même : ajoute des harmoniques agressives.", drive: "Saturation, avant le filtre.", flt_cut: "Fréquence de coupure du filtre.", flt_res: "Accentue la zone de la coupure.", flt_env: "De combien l'enveloppe du filtre déplace la coupure.", flt_key: "La coupure suit la note jouée.", pitch_env: "Glissement de hauteur au début de chaque note : zaps, lasers, percussions.", pitch_dec: "Durée de ce glissement.", quality: "Plus haut : moins de repliement dans les sons très modulés, plus de processeur.", volume: "Niveau de sortie.", wheel_fm: "Ce que la molette de modulation ajoute au FM.", touch_cut: "Ce que l'aftertouch fait à la coupure.", vel_amp: "Effet de la vélocité sur le volume.", vel_fm: "Effet de la vélocité sur le FM.", glide: "Temps pour glisser d'une note à la suivante.", voices: "Nombre maximum de notes à la fois.", play: "Poly, Mono, ou Legato (les notes liées ne relancent pas les enveloppes).", bend: "Étendue de la molette de hauteur, en demi-tons.", sub: "Onde grave ajoutée après la distorsion. Suit l'enveloppe de l'opérateur 1.", noise: "Bruit stéréo. Suit l'enveloppe de l'opérateur 1.", noise_col: "Du grondement au souffle.",
};
const tip = (i) => TIPS[P[i].id.replace(/^op\d_/, "")] || P[i].name;

// ---------------------------------------------------------------- the engine: native or WebAssembly
let ctx = null, send = null, queue = [], display = null, starting = null;
const post = (m) => { if (native) native.emitEvent("msg", m); else if (send) send(m); else if (m.t === "on" || m.t === "off" || m.t === "riff") queue.push(m); };
const bytes = () => { const s = atob($("#wasm").textContent.trim()), b = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i); return b; };
function start() {                                               // from a touch or a click: iOS needs it
  if (native) return; if (ctx && ctx.state !== "running") ctx.resume().catch(() => {}); if (starting) return starting;
  return (starting = (async () => {
    try { if (navigator.audioSession) navigator.audioSession.type = "playback"; } catch {}       // or the silent switch of an iPhone mutes the page
    ctx = new (window.AudioContext || window.webkitAudioContext)({ latencyHint: "interactive" }); ctx.resume().catch(() => {}); const wasm = bytes(), receive = (s) => { display = s; };
    try {
      await ctx.audioWorklet.addModule(URL.createObjectURL(new Blob([$("#worklet").textContent], { type: "text/javascript" })));
      const node = new AudioWorkletNode(ctx, "vortex", { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { bytes: wasm } }); node.port.onmessage = (e) => receive(e.data); node.connect(ctx.destination); send = (m) => node.port.postMessage(m); document.body.dataset.audio = "worklet";
    } catch (e) {
      console.warn("AudioWorklet refused, playing from the page", e);
      const core = new VortexCore(await WebAssembly.compile(wasm), ctx.sampleRate, receive), node = ctx.createScriptProcessor(1024, 0, 2); node.onaudioprocess = (ev) => core.render(ev.outputBuffer.getChannelData(0), ev.outputBuffer.getChannelData(1)); node.connect(ctx.destination); window.keepNode = node; send = (m) => core.message(m); document.body.dataset.audio = "page";
    }
    send({ t: "load", state: Float32Array.from(val) }); queue.forEach(send); queue = [];
  })().catch((e) => { starting = null; notice("Le son n'a pas pu démarrer : " + e.message); }));
}
function notice(text) { const n = $("#notice"); n.textContent = text; n.hidden = false; clearTimeout(notice.t); notice.t = setTimeout(() => (n.hidden = true), 6000); }

const redraw = (i) => { for (const f of watchers[i]) f(); };
function set(i, v, fromHost) {
  v = clamp(v, P[i].min, P[i].max); if (P[i].choices) v = Math.round(v); if (v === val[i]) return; val[i] = v; redraw(i); if (fromHost) return;
  post({ t: "p", i, v }); if (!dirty) { dirty = true; title(); } keep();
}
let endTimer; const gestureEnd = (soon) => { clearTimeout(endTimer); if (native) endTimer = setTimeout(() => post({ t: "end" }), soon ? 0 : 300); };
const title = () => { $("#preset").textContent = name + (dirty ? " *" : ""); };
function loadAll(state, n, isDirty, tell) { name = n; dirty = isDirty; for (let i = 0; i < P.length; i++) if (val[i] !== state[i]) { val[i] = state[i]; redraw(i); } title(); if (tell) post({ t: "load", state: Array.from(val), name: n }); keep(); }
function choose(k) { const s = P.map((p) => p.def); if (k >= 0) for (const [i, v] of PRESETS[k].values) s[i] = v; loadAll(s, k < 0 ? "Init" : PRESETS[k].name, false, true); }
let keepTimer; const keep = () => { if (native) return; clearTimeout(keepTimer); keepTimer = setTimeout(() => { try { const o = {}; P.forEach((p, i) => { if (Math.abs(val[i] - p.def) > 1e-9) o[p.id] = val[i]; }); localStorage.setItem("vortex", JSON.stringify({ name, dirty, o })); } catch {} }, 400); };

// ---------------------------------------------------------------- controls
const menu = (i, e) => { e.preventDefault(); if (native) post({ t: "menu", i, x: e.clientX, y: e.clientY }); };       // the host's own menu: automation, link to controller
function bindDrag(node, i, travel = 170) {
  let y = 0, x = 0, n = 0, on = false; node.style.touchAction = "none";
  node.addEventListener("pointerdown", (e) => { if (e.button) return; on = true; x = e.clientX; y = e.clientY; n = toNorm(i, val[i]); node.setPointerCapture(e.pointerId); node.classList.add("held"); });
  node.addEventListener("pointermove", (e) => { if (!on) return; const k = e.shiftKey ? 0.12 : 1; n = clamp(n + ((y - e.clientY + (e.clientX - x) * 0.6) / travel) * k, 0, 1); x = e.clientX; y = e.clientY; set(i, toReal(i, n)); });
  const up = () => { if (!on) return; on = false; node.classList.remove("held"); gestureEnd(true); }; node.addEventListener("pointerup", up); node.addEventListener("pointercancel", up);
  node.addEventListener("dblclick", () => { set(i, P[i].def); gestureEnd(); }); node.addEventListener("contextmenu", (e) => menu(i, e));
  node.addEventListener("wheel", (e) => { e.preventDefault(); set(i, toReal(i, toNorm(i, val[i]) - Math.sign(e.deltaY) * (e.shiftKey ? 0.004 : 0.02))); gestureEnd(); }, { passive: false });
  node.addEventListener("keydown", (e) => { const d = { ArrowUp: 0.01, ArrowRight: 0.01, ArrowDown: -0.01, ArrowLeft: -0.01, PageUp: 0.1, PageDown: -0.1 }[e.key]; if (d) { e.preventDefault(); e.stopPropagation(); set(i, toReal(i, toNorm(i, val[i]) + d)); gestureEnd(); } });
}
const arc = (a, b, r = 21) => { const p = (t) => [26 + r * Math.sin(t), 26 - r * Math.cos(t)]; const [x0, y0] = p(a), [x1, y1] = p(b); return `M${x0.toFixed(2)} ${y0.toFixed(2)}A${r} ${r} 0 ${Math.abs(b - a) > Math.PI ? 1 : 0} ${b > a ? 1 : 0} ${x1.toFixed(2)} ${y1.toFixed(2)}`; };
const LO = -2.4, HI = 2.4;
function knob(i, label, { mod = false, small = false } = {}) {
  const p = P[i], box = el("div", "knob" + (mod ? " mod" : "") + (small ? " small" : "")), dial = svg("svg", { viewBox: "0 0 52 52", role: "slider", tabindex: 0, "aria-label": `${p.group} ${p.name}`, "aria-valuemin": 0, "aria-valuemax": 1 }), live = svg("path", { class: "arc" }), hand = svg("g");
  hand.append(svg("path", { class: "hand", d: "M26 11.5V19" })); dial.append(svg("path", { class: "track", d: arc(LO, HI) }), live, svg("circle", { class: "rim", cx: 26, cy: 26, r: 16.5 }), svg("circle", { class: "cap", cx: 26, cy: 26, r: 14 }), hand);
  const read = el("input", "read"); read.id = "v-" + p.id; read.setAttribute("aria-label", `${p.group} ${p.name}, valeur`); read.spellcheck = false; read.autocomplete = "off"; read.enterKeyHint = "done"; read.inputMode = "text";
  read.addEventListener("focus", () => setTimeout(() => read.select())); read.addEventListener("keydown", (e) => { e.stopPropagation(); if (e.key === "Enter") read.blur(); if (e.key === "Escape") { read.value = show(i); read.blur(); } });
  read.addEventListener("change", () => { const v = parse(i, read.value); if (v != null) { set(i, v); gestureEnd(); } read.value = show(i); });
  box.title = tip(i); bindDrag(dial, i); box.append(el("span", "name", label ?? p.name), dial, read);
  const centre = p.min < 0 ? toNorm(i, 0) : 0, draw = () => { const n = toNorm(i, val[i]), a = LO + (HI - LO) * n, c = LO + (HI - LO) * (p.unit === "dB" ? 0 : centre); live.setAttribute("d", Math.abs(a - c) < 0.02 ? "" : arc(Math.min(a, c), Math.max(a, c))); hand.setAttribute("transform", `rotate(${(a * 180) / Math.PI} 26 26)`); if (document.activeElement !== read) read.value = show(i); dial.setAttribute("aria-valuenow", n.toFixed(3)); dial.setAttribute("aria-valuetext", show(i)); };
  watchers[i].push(draw); draw(); return box;
}
function choice(i, label, cls = "") {
  const p = P[i], box = el("label", "choice " + cls), s = el("select"); s.id = "c-" + p.id; p.choices.forEach((c, k) => { const o = el("option", "", c); o.value = k; s.append(o); }); box.title = tip(i); if (label !== null) box.append(el("span", "name", label ?? p.name)); else s.setAttribute("aria-label", `${p.group} ${p.name}`); box.append(s);
  s.addEventListener("change", () => { set(i, +s.value); gestureEnd(); s.blur(); }); s.addEventListener("contextmenu", (e) => menu(i, e)); const draw = () => (s.value = val[i]); watchers[i].push(draw); draw(); return box;
}
const WAVES = ["M1 9C5 -3 9 -3 13 9S21 21 25 9", "M1 9L7 2L19 16L25 9", "M1 16L13 2V16L25 2V9", "M1 16V2H13V16H25V9"];
function waves(i) {
  const box = el("div", "waves"); box.setAttribute("role", "radiogroup"); box.setAttribute("aria-label", P[i].name);
  const all = P[i].choices.map((c, k) => { const b = el("button"); b.type = "button"; b.title = c; b.setAttribute("aria-label", c); b.setAttribute("role", "radio"); const g = svg("svg", { viewBox: "0 0 26 18" }); g.append(svg("path", { d: WAVES[k] })); b.append(g); b.onclick = () => { set(i, k); gestureEnd(); }; b.addEventListener("contextmenu", (e) => menu(i, e)); box.append(b); return b; });
  const draw = () => all.forEach((b, k) => b.setAttribute("aria-checked", k === val[i])); watchers[i].push(draw); draw(); return box;
}
/** Envelope drawing; its points move the four parameters. */
function envelope(ids, label) {
  const [a, d, s, r] = ids, W = 260, H = 92, box = svg("svg", { class: "env", viewBox: `0 0 ${W} ${H}`, "aria-label": label, role: "img" }), fill = svg("path", { class: "fill" }), line = svg("path", { class: "line" }), dots = [a, d, r].map(() => svg("circle", { class: "dot", r: 5 })), hit = [a, d, r].map(() => svg("circle", { class: "hit", r: 17 }));
  const top = 9, low = H - 9, wide = 74, X = (i) => 6 + toNorm(i, val[i]) * wide; box.append(svg("path", { class: "grid", d: `M0 ${low}H${W}` }), fill, line, ...dots, ...hit);
  const draw = () => { const xa = X(a), xd = xa + X(d), y = low - val[s] * (low - top), xs = xd + 22, xr = xs + X(r); const path = `M4 ${low}Q${4 + (xa - 4) * 0.35} ${top + 6} ${xa} ${top}Q${xa + (xd - xa) * 0.25} ${y} ${xd} ${y}H${xs}Q${xs + (xr - xs) * 0.25} ${low} ${xr} ${low}`; line.setAttribute("d", path); fill.setAttribute("d", path + "Z"); [[xa, top], [xd, y], [xr, low]].forEach(([x, yy], k) => { for (const c of [dots[k], hit[k]]) { c.setAttribute("cx", x); c.setAttribute("cy", yy); } }); };
  hit.forEach((h, k) => { let from = null; h.addEventListener("pointerdown", (e) => { from = { x: e.clientX, y: e.clientY, n: toNorm([a, d, r][k], val[[a, d, r][k]]), s: val[s] }; h.setPointerCapture(e.pointerId); }); h.addEventListener("pointermove", (e) => { if (!from) return; const z = W / box.getBoundingClientRect().width, i = [a, d, r][k]; set(i, toReal(i, from.n + ((e.clientX - from.x) * z) / wide)); if (k === 1) set(s, from.s - ((e.clientY - from.y) * z) / (low - top)); }); const up = () => { if (from) { from = null; gestureEnd(true); } }; h.addEventListener("pointerup", up); h.addEventListener("pointercancel", up); });
  ids.forEach((i) => watchers[i].push(draw)); draw(); return box;
}
const panel = (cls, head, ...kids) => { const s = el("section", "panel " + cls); if (head) s.append(typeof head === "string" ? el("h2", "", head) : head); s.append(...kids); return s; };
const row = (...kids) => { const r = el("div", "row"); r.append(...kids); return r; };
const o = (k, f) => id[`op${k + 1}_${f}`];

// ---------------------------------------------------------------- algorithm map
function map() {
  const box = svg("svg", { class: "map", viewBox: "0 0 300 222", role: "group", "aria-label": "Algorithme" });
  const draw = () => {
    const g = ALGOS[val[id.algo]], depth = Array(OPS).fill(0); for (let k = 0; k < OPS; k++) for (let i = 0; i < OPS; i++) if (g.mod[i] >> k & 1) depth[k] = Math.max(depth[k], depth[i] + 1);
    const levels = Math.max(...depth) + 1, at = [], rows = Array.from({ length: levels }, (_, l) => depth.flatMap((d, k) => (d === l ? [k] : [])));
    const want = Array(OPS); rows[0].forEach((k, n) => (want[k] = (n + 0.5) / rows[0].length)); rows.slice(1).forEach((r) => { r.forEach((k) => { const t = []; for (let i = 0; i < k; i++) if (g.mod[i] >> k & 1) t.push(want[i]); want[k] = t.reduce((a, b) => a + b, 0) / t.length; }); const s = [...r].sort((a, b) => want[a] - want[b] || a - b), gap = 0.155; for (let n = 1; n < s.length; n++) if (want[s[n]] - want[s[n - 1]] < gap) want[s[n]] = want[s[n - 1]] + gap; const all = s.map((k) => want[k]), shift = Math.max(0, all.at(-1) - 0.92) - Math.max(0, 0.08 - all[0]); if (s.length > 1) { const mean = all.reduce((a, b) => a + b, 0) / s.length, feet = s.map((k) => { const t = []; for (let i = 0; i < k; i++) if (g.mod[i] >> k & 1) t.push(want[i]); return t.reduce((a, b) => a + b, 0) / t.length; }), aim = feet.reduce((a, b) => a + b, 0) / feet.length; s.forEach((k) => (want[k] += aim - mean)); } else s.forEach((k) => (want[k] -= shift)); });
    const dy = Math.min(44, 178 / Math.max(1, levels - 1)); for (let k = 0; k < OPS; k++) at[k] = [14 + want[k] * 272, 194 - depth[k] * dy];
    box.replaceChildren(); const on = (k) => val[o(k, "on")] > 0;
    for (let i = 0; i < OPS; i++) for (let k = 0; k < OPS; k++) if (g.mod[i] >> k & 1) { const [x0, y0] = at[k], [x1, y1] = at[i]; const c = svg("path", { class: "wire" + (on(i) && on(k) ? " on" : ""), d: `M${x0} ${y0}C${x0} ${y0 + dy * 0.6} ${x1} ${y1 - dy * 0.6} ${x1} ${y1}` }); c.dataset.k = k; box.append(c); }
    for (let k = 0; k < OPS; k++) if (g.carriers >> k & 1) box.append(svg("path", { class: "exit" + (on(k) ? " on" : ""), d: `M${at[k][0]} ${at[k][1]}V218` }));
    box.append(svg("path", { class: "bus", d: "M8 218H292" }));
    for (let k = 0; k < OPS; k++) { const [x, y] = at[k], n = svg("g", { class: "node" + (on(k) ? " on" : "") + (k === sel ? " sel" : "") + (g.carriers >> k & 1 ? " carrier" : ""), transform: `translate(${x} ${y})`, tabindex: 0, role: "button", "aria-label": `Opérateur ${k + 1}` }); n.dataset.k = k; n.append(svg("path", { class: "plate", d: "M-12 -9L-8 -13H8L12 -9V9L8 13H-8L-12 9Z" })); const t = svg("text", { y: 5 }); t.textContent = k + 1; n.append(t); n.addEventListener("click", () => select(k)); box.append(n); }
  };
  watchers[id.algo].push(draw); for (let k = 0; k < OPS; k++) watchers[o(k, "on")].push(draw); map.draw = draw; draw(); return box;
}

// ---------------------------------------------------------------- operators
const cards = [], editors = [];
function select(k) { sel = k; cards.forEach((c, i) => c.classList.toggle("sel", i === k)); editors.forEach((e, i) => (e.hidden = i !== k)); map.draw(); }
function operatorCard(k) {
  const c = el("div", "op"), led = el("button", "led"), num = el("button", "num", k + 1), info = el("span", "info"), meter = el("i", "meter"); led.type = num.type = "button"; led.title = "Allume ou éteint l'opérateur"; led.setAttribute("aria-label", `Opérateur ${k + 1}, marche`); num.setAttribute("aria-label", `Éditer l'opérateur ${k + 1}`);
  led.onclick = (e) => { e.stopPropagation(); set(o(k, "on"), val[o(k, "on")] ? 0 : 1); gestureEnd(); if (val[o(k, "on")]) select(k); }; led.addEventListener("contextmenu", (e) => { e.stopPropagation(); menu(o(k, "on"), e); }); c.onclick = () => select(k);
  const draw = () => { const on = val[o(k, "on")] > 0; c.classList.toggle("on", on); led.setAttribute("aria-pressed", on); info.textContent = `${P[o(k, "wave")].choices[val[o(k, "wave")]]} ${show(o(k, "ratio"))}`; }; ["on", "wave", "ratio"].forEach((f) => watchers[o(k, f)].push(draw)); c.append(led, num, info, meter); c.meter = meter; draw(); return c;
}
function operatorEditor(k) {
  const e = el("div", "editor"), modName = k ? "Mod amount" : "Cross > op 2", role = el("p", "role"); const describe = () => { const g = ALGOS[val[id.algo]], to = g.mod.flatMap((m, i) => (m >> k & 1 ? [i + 1] : [])); role.textContent = `Operator ${k + 1}: ` + [g.carriers >> k & 1 ? "heard" : "", to.length ? `modulates ${to.join(", ")}` : ""].filter(Boolean).join(", ") + (val[o(k, "on")] ? "" : " (off)"); }; watchers[id.algo].push(describe); watchers[o(k, "on")].push(describe); describe();
  const K = (f, l, x) => knob(o(k, f), l, x);
  e.append(row(role, waves(o(k, "wave"))), row(K("ratio"), K("fine"), K("phase"), K("level"), K("pan"), K("fb", "Feedback", { mod: true }), K("mod", modName, { mod: true }), choice(o(k, "mode"), "Mod type")), row(envelope(["a", "d", "s", "r"].map((f) => o(k, f)), `Enveloppe de l'opérateur ${k + 1}`), K("a", null, { small: true }), K("d", null, { small: true }), K("s", null, { small: true }), K("r", null, { small: true }))); return e;
}

// ---------------------------------------------------------------- keyboard
let octave = 3;                                                 // notes are named as in FL Studio: MIDI 60 is C5
 const downKeys = new Map(), keyEls = new Map();
function noteOn(n, v) { start(); post({ t: "on", n, v }); keyEls.get(n)?.classList.add("down"); }
function noteOff(n) { post({ t: "off", n }); keyEls.get(n)?.classList.remove("down"); }
function keyboard() {
  const k = $("#keys"); k.replaceChildren(); keyEls.clear(); const octs = k.clientWidth > 1000 ? 4 : k.clientWidth > 620 ? 3 : k.clientWidth > 460 ? 2 : 1, whites = octs * 7 + 1, w = 100 / whites; let at = 0; $("#oct").textContent = `C${octave + 1}`;
  for (let i = 0; i <= octs * 12; i++) { const n = (octave + 1) * 12 + i; if (n > 127) break; const black = [1, 3, 6, 8, 10].includes(i % 12), key = el("div", black ? "black" : "white"); key.dataset.n = n; if (black) key.style.cssText = `left:${at * w - w * 0.31}%;width:${w * 0.62}%`; else { key.style.cssText = `left:${at * w}%;width:${w}%`; at++; if (i % 12 === 0) key.append(el("span", "", `C${octave + 1 + i / 12}`)); } keyEls.set(n, key); k.append(key); }
}
function bindKeyboard() {
  const k = $("#keys"), find = (e) => { const t = document.elementFromPoint(e.clientX, e.clientY)?.closest?.("[data-n]"); return t && k.contains(t) ? t : null; }, vel = (e, t) => { const b = t.getBoundingClientRect(); return clamp(0.45 + 0.55 * ((e.clientY - b.top) / b.height), 0.2, 1); };
  k.addEventListener("pointerdown", (e) => { const t = find(e); if (!t || e.button) return; e.preventDefault(); k.setPointerCapture(e.pointerId); const n = +t.dataset.n; downKeys.set(e.pointerId, n); noteOn(n, vel(e, t)); });
  k.addEventListener("pointermove", (e) => { if (!downKeys.has(e.pointerId)) return; const t = find(e), n = t ? +t.dataset.n : null, was = downKeys.get(e.pointerId); if (n == null || n === was) return; downKeys.set(e.pointerId, n); noteOn(n, vel(e, t)); noteOff(was); });
  const up = (e) => { const n = downKeys.get(e.pointerId); if (n == null) return; downKeys.delete(e.pointerId); noteOff(n); }; k.addEventListener("pointerup", up); k.addEventListener("pointercancel", up); k.addEventListener("contextmenu", (e) => e.preventDefault());
  const step = (d) => { for (const n of downKeys.values()) noteOff(n); downKeys.clear(); octave = clamp(octave + d, 0, 7); keyboard(); }; $("#down").onclick = () => step(-1); $("#up").onclick = () => step(1);
  for (const [node, kind] of [[$("#bend"), "bend"], [$("#wheel"), "wheel"]]) { const draw = (v) => node.style.setProperty("--v", v); let on = false; const move = (e) => { const b = node.getBoundingClientRect(), y = clamp((e.clientY - b.top) / b.height, 0, 1), v = kind === "bend" ? 1 - 2 * y : 1 - y; post({ t: kind, v }); draw(kind === "bend" ? (v + 1) / 2 : v); }; node.addEventListener("pointerdown", (e) => { on = true; node.setPointerCapture(e.pointerId); start(); move(e); }); node.addEventListener("pointermove", (e) => on && move(e)); const up2 = () => { on = false; if (kind === "bend") { post({ t: "bend", v: 0 }); draw(0.5); } }; node.addEventListener("pointerup", up2); node.addEventListener("pointercancel", up2); }
  if (!native) { const line = "awsedftgyhujkolp", held = new Map(); addEventListener("keydown", (e) => { if (e.repeat || e.ctrlKey || e.metaKey || e.altKey || /INPUT|SELECT/.test(e.target.tagName)) return; const i = line.indexOf(e.key.toLowerCase()); if (i < 0) return; const n = (octave + 1) * 12 + i; held.set(e.code, n); noteOn(n, 0.85); }); addEventListener("keyup", (e) => { const n = held.get(e.code); if (n != null) { held.delete(e.code); noteOff(n); } }); addEventListener("blur", () => { held.forEach(noteOff); held.clear(); }); }
}

// ---------------------------------------------------------------- display: rotor, scope, meters
let angle = 0, before = 0, energy = 0; const env = Array(OPS).fill(0);
function frame(now) {
  requestAnimationFrame(frame); const dt = Math.min(0.1, (now - before) / 1000); before = now; const d = display, level = d ? Math.max(d[0], d[1]) : 0; energy += (level - energy) * Math.min(1, dt * 9);
  if (!still.matches && energy > 0.002) { angle = (angle + dt * 360 * Math.min(0.55, energy * 0.9)) % 360; $("#rotor").style.transform = `rotate(${-angle}deg)`; }
  const c = $("#scope"), z = Math.min(2, devicePixelRatio || 1), s = Math.round(c.clientWidth * z); if (!s) return; if (c.width !== s) c.width = c.height = s; const g = c.getContext("2d"); g.clearRect(0, 0, s, s);
  if (d && level > 0.004) {                                     // the real output around the turbine, starting where it rises through zero
    const N = 1024, at = 10; let from = at; while (from < at + 900 && !(d[from] <= 0 && d[from + 1] > 0)) from++; const r = s * 0.425, amp = (s * 0.068) / Math.max(0.3, level); g.globalAlpha = Math.min(1, level * 12); g.beginPath();
    for (let i = 0; i <= N; i++) { const w = i > N - 90 ? (N - i) / 90 : 1, v = d[from + (i % N)] * w + d[from] * (1 - w), a = (i / N) * 2 * Math.PI - Math.PI / 2, q = r + v * amp; g.lineTo(s / 2 + q * Math.cos(a), s / 2 + q * Math.sin(a)); } g.strokeStyle = "#a78be0"; g.lineWidth = 1.4 * z; g.lineJoin = "round"; g.stroke();
  }
  if (d) { const db = (x) => clamp(1 + (20 * Math.log10(x + 1e-6)) / 54, 0, 1); $("#ml").style.transform = `scaleX(${db(d[0])})`; $("#mr").style.transform = `scaleX(${db(d[1])})`; $("#limit").classList.toggle("on", d[3] > 0.01); const v = `${d[2]} voice${d[2] === 1 ? "" : "s"}`; if ($("#count").textContent !== v) $("#count").textContent = v; for (let k = 0; k < OPS; k++) if (Math.abs(env[k] - d[4 + k]) > 0.004 || (d[4 + k] === 0 && env[k])) { env[k] = d[4 + k]; cards[k].meter.style.transform = `scaleX(${env[k]})`; } document.querySelectorAll(".wire.on").forEach((w) => (w.style.strokeOpacity = 0.35 + 0.65 * env[w.dataset.k])); }
}

// ---------------------------------------------------------------- start
function build() {
  P.forEach((p, i) => { id[p.id] = i; watchers[i] = []; }); val = P.map((p) => p.def); const I = (n) => id[n];
  const algo = choice(I("algo"), "Algorithm"), stepBtn = (t, d, l) => { const b = el("button", "step", t); b.type = "button"; b.setAttribute("aria-label", l); b.onclick = () => { set(I("algo"), (val[I("algo")] + d + ALGOS.length) % ALGOS.length); gestureEnd(); }; return b; };
  $("#fm").append(row(stepBtn("‹", -1, "Algorithme précédent"), algo, stepBtn("›", 1, "Algorithme suivant"), knob(I("fm"), "FM amount", { mod: true })), map());
  for (let k = 0; k < OPS; k++) { cards.push(operatorCard(k)); editors.push(operatorEditor(k)); } $("#ops").append(...cards); $("#edit").append(...editors);
  const K = (n, l, x) => knob(I(n), l, x), C = (n, l) => choice(I(n), l);
  $("#tone").append(
    panel("shape", "Shape", row(K("fold"), K("drive"))),
    panel("filter", "Filter", row(C("flt_type", "Type"), K("flt_cut"), K("flt_res"), K("flt_env"), K("flt_key")), row(envelope(["flt_a", "flt_d", "flt_s", "flt_r"].map(I), "Enveloppe du filtre"), K("flt_a", null, { small: true }), K("flt_d", null, { small: true }), K("flt_s", null, { small: true }), K("flt_r", null, { small: true }))),
    panel("pitch", "Pitch", row(K("pitch_env"), K("pitch_dec", "Time"))),
    panel("subn", "Sub and noise", row(K("sub"), C("sub_wave", "Sub wave"), C("sub_oct", "Octave")), row(K("noise"), K("noise_col", "Colour"))),
    panel("voice", "Voice", row(C("play", "Mode"), C("voices", "Voices"), C("bend", "Bend range"), K("glide")), row(K("vel_amp", "Vel > vol"), K("vel_fm", "Vel > FM"), K("wheel_fm", "Mod > FM"), K("touch_cut", "Touch > cut"))),
    panel("master", "Master", row(C("quality", "Oversampling"), K("volume"))));
  const list = $("#list"); const item = (t, k, c) => { const b = el("button", "", t); b.type = "button"; if (c) b.append(el("span", "", c)); b.onclick = () => { choose(k); list.hidden = true; if (riffOn) riff(true); }; return b; }; list.append(item("Init", -1, "Neutral"), ...PRESETS.map((p, k) => item(p.name, k, p.category)));
  const open = (yes) => { list.hidden = !yes; $("#preset").setAttribute("aria-expanded", yes); }; $("#preset").onclick = () => open(list.hidden); addEventListener("pointerdown", (e) => { if (!e.target.closest("#presets")) open(false); }); addEventListener("keydown", (e) => { if (e.key === "Escape") open(false); });
  const move = (d) => { const k = PRESETS.findIndex((p) => p.name === name); choose(((k + 1 + d + PRESETS.length + 1) % (PRESETS.length + 1)) - 1); if (riffOn) riff(true); }; $("#prev").onclick = () => move(-1); $("#next").onclick = () => move(1); $("#init").onclick = () => choose(-1); $("#panic").onclick = () => { post({ t: "panic" }); if (riffOn) { riffOn = false; $("#riff").setAttribute("aria-pressed", false); } };
  $("#riff").hidden = !!native; $("#riff").onclick = () => riff(!riffOn); document.querySelectorAll("#tabs button").forEach((b) => (b.onclick = () => { document.body.dataset.tab = b.dataset.tab; document.querySelectorAll("#tabs button").forEach((x) => x.setAttribute("aria-selected", x === b)); }));
  bindKeyboard(); keyboard(); let kw = 0; const ro = new ResizeObserver(() => { const w = $("#keys").clientWidth; if (Math.abs(w - kw) > 4) { kw = w; keyboard(); } }); ro.observe($("#keys")); select(0); title(); requestAnimationFrame(frame);
}
let riffOn = false;
function riff(on) {
  riffOn = on; $("#riff").setAttribute("aria-pressed", on); if (on) start(); const c = PRESETS.find((p) => p.name === name)?.category, slow = c === "Texture", r = c === "Psy Bass" ? 29 : 41;
  const notes = slow ? [[r, 0.8, 14], 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, [r + 3, 0.8, 14], 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] : c === "Psy Bass" ? [0, [r, 0.9, 0.7], [r, 0.9, 0.7], [r, 0.9, 0.7]] : [[r, 1, 0.6], [r, 0.6, 0.4], [r + 12, 0.9, 0.5], 0, [r + 3, 0.8, 0.6], [r, 0.6, 0.4], 0, [r + 7, 0.9, 0.9], [r, 1, 0.6], [r + 24, 0.7, 0.3], [r + 12, 0.8, 0.4], [r + 1, 0.9, 0.6], 0, [r + 10, 0.8, 0.5], [r + 12, 0.7, 0.3], [r + 15, 1, 0.8]]; post({ t: "riff", bpm: 190, notes: on ? notes : null });
}
function boot(d) { P = d.params; ALGOS = d.algos; PRESETS = d.presets; build(); }
if (native) {
  native.addEventListener("host", (m) => { if (m.t === "init") { if (!P.length) boot(JSON.parse(m.table)); loadAll(m.state, m.name, m.dirty, false); } else if (m.t === "changes") { for (let k = 0; k < m.list.length; k += 2) set(m.list[k], m.list[k + 1], true); if (!dirty) { dirty = true; title(); } } });
  native.addEventListener("snap", (m) => { const s = atob(m.d), b = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i); display = new Float32Array(b.buffer); });
  addEventListener("pointerup", (e) => { if (!/INPUT|SELECT|OPTION/.test(e.target.tagName)) native.emitEvent("msg", { t: "focus" }); }); native.emitEvent("msg", { t: "ready" });
} else {
  boot(JSON.parse($("#table").textContent)); try { const k = JSON.parse(localStorage.getItem("vortex")); if (k?.o) loadAll(P.map((p, i) => { const v = k.o[p.id]; return isFinite(v) ? clamp(v, p.min, p.max) : p.def; }), k.name, k.dirty, false); else choose(0); } catch { choose(0); }
  document.addEventListener("visibilitychange", () => { if (document.hidden) { post({ t: "alloff" }); if (riffOn) riff(false); } });
}
