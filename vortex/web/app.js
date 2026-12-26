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
const parse = (i, text) => { const p = P[i], t = text.trim().toLowerCase().replace(",", "."), v = parseFloat(t.replace(/^[×lrc]\s*/, "")); if (p.choices) { const k = p.choices.findIndex((c) => c.toLowerCase() === t || parseFloat(c) === v); return k < 0 ? null : k; } if (!isFinite(v)) return null; switch (p.unit) { case "%": return v / 100; case "s": return /ms/.test(t) || !/s/.test(t) ? v / 1000 : v; case "Hz": return /k/.test(t) ? v * 1000 : v; case "pan": return (/^l/.test(t) ? -v : v) / 100; default: return v; } };
const TIPS = {
  ratio: "Fréquence de l'opérateur, en multiple de la note jouée. Valeurs entières : harmonique. Autres : métallique.", fine: "Désaccord fin en centièmes de demi-ton.", phase: "Point de départ de l'onde à chaque note.", level: "Niveau de l'opérateur. S'il en module un autre, c'est aussi la force de la modulation.", pan: "Position stéréo, quand l'opérateur est entendu directement.", fb: "L'opérateur se module lui-même : du timbre en dents de scie jusqu'au bruit.", mod: "Force avec laquelle cet opérateur transforme ceux qu'il alimente. Pour l'opérateur 1 : modulation croisée vers l'opérateur 2.", mode: "Façon de moduler : phase, fréquence, amplitude ou anneau.",
  fm: "Multiplie toutes les modulations de l'algorithme à la fois.", algo: "Qui module qui. Violet : modulation. Clair : ce que l'on entend.", fold: "Replie l'onde sur elle-même : ajoute des harmoniques agressives.", drive: "Saturation, avant le filtre.", flt_cut: "Fréquence de coupure du filtre.", flt_res: "Accentue la zone de la coupure.", flt_env: "De combien l'enveloppe du filtre déplace la coupure.", flt_key: "La coupure suit la note jouée.", pitch_env: "Glissement de hauteur au début de chaque note : zaps, lasers, percussions.", pitch_dec: "Durée de ce glissement.", quality: "Plus haut : moins de repliement dans les sons très modulés, plus de processeur.", volume: "Niveau de sortie.", wheel_fm: "Ce que la molette de modulation ajoute au FM.", touch_cut: "Ce que l'aftertouch fait à la coupure.", vel_amp: "Effet de la vélocité sur le volume.", vel_fm: "Effet de la vélocité sur le FM.", glide: "Temps pour glisser d'une note à la suivante.", voices: "Nombre maximum de notes à la fois.", play: "Poly, Mono, ou Legato (les notes liées ne relancent pas les enveloppes).", fm_out: "Volume du moteur FM dans le mélange.", smp_on: "Allume le moteur de samples.", smp_level: "Volume du sample.", smp_mode: "Keys : le sample suit le clavier. Slices : chaque touche joue une tranche, à partir de Root. One shot : va au bout même si la touche est relâchée.", smp_root: "Touche qui joue le sample à sa hauteur d'origine, ou la première tranche.", smp_tune: "Hauteur en demi-tons. La durée change avec elle.", smp_track: "La hauteur suit le clavier.", smp_start: "Début de la lecture.", smp_end: "Fin de la lecture.", smp_rev: "Joue à l'envers.", smp_loop: "Répète la zone de boucle tant que la note dure.", smp_lfade: "Fondu entre la fin et le début de la boucle.", smp_route: "Shape + filter : traité avec le FM. Direct : reste propre.", bend: "Étendue de la molette de hauteur, en demi-tons.", sub: "Onde grave ajoutée après la distorsion. Suit l'enveloppe de l'opérateur 1.", noise: "Bruit stéréo. Suit l'enveloppe de l'opérateur 1.", noise_col: "Du grondement au souffle.",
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
    send({ t: "load", state: Float32Array.from(val) }); if (pcm) giveSample(); queue.forEach(send); queue = [];
  })().catch((e) => { starting = null; notice("Le son n'a pas pu démarrer : " + e.message); }));
}
function notice(text) { const n = $("#notice"); n.textContent = text; n.hidden = false; clearTimeout(notice.t); notice.t = setTimeout(() => (n.hidden = true), 6000); }

const redraw = (i) => { for (const f of watchers[i]) f(); };
function set(i, v, fromHost) {
  v = clamp(v, P[i].min, P[i].max); if (P[i].choices) v = Math.round(v); if (v === val[i]) return; val[i] = v; redraw(i); if (fromHost) return;
  post({ t: "p", i, v }); if (!dirty) { dirty = true; title(); } keep();
}
let endTimer; const gestureEnd = (soon) => { clearTimeout(endTimer); if (native) endTimer = setTimeout(() => post({ t: "end" }), soon ? 0 : 300); };
const title = () => { $("#preset").textContent = name + (dirty ? " *" : ""); const k = PRESETS.findIndex((p) => p.name === name); document.querySelectorAll("#cards button").forEach((b, i) => b.setAttribute("aria-pressed", i === k + 1)); document.querySelectorAll("#cats button").forEach((b) => b.setAttribute("aria-pressed", k >= 0 && b.textContent === FAMILY(PRESETS[k].category))); };
function loadAll(state, n, isDirty, tell) { name = n; dirty = isDirty; for (let i = 0; i < P.length; i++) if (val[i] !== state[i]) { val[i] = state[i]; redraw(i); } title(); if (tell) post({ t: "load", state: Array.from(val), name: n }); keep(); }
function choose(k) { if (k >= 0 && PRESETS[k].sample && !smp.frames) loadDemo(); const s = P.map((p) => p.def); if (k >= 0) for (const [i, v] of PRESETS[k].values) s[i] = v; loadAll(s, k < 0 ? "Init" : PRESETS[k].name, false, true); }
let keepTimer; const keep = () => { if (native) return; clearTimeout(keepTimer); keepTimer = setTimeout(() => { try { const o = {}; P.forEach((p, i) => { if (Math.abs(val[i] - p.def) > 1e-9) o[p.id] = val[i]; }); localStorage.setItem("vortex", JSON.stringify({ name, dirty, o, sample: smp.name })); } catch {} }, 400); };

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
const arc = (a, b, r = 22.6) => { const p = (t) => [26 + r * Math.sin(t), 26 - r * Math.cos(t)]; const [x0, y0] = p(a), [x1, y1] = p(b); return `M${x0.toFixed(2)} ${y0.toFixed(2)}A${r} ${r} 0 ${Math.abs(b - a) > Math.PI ? 1 : 0} ${b > a ? 1 : 0} ${x1.toFixed(2)} ${y1.toFixed(2)}`; };
const TICKS = Array.from({ length: 25 }, (_, k) => { const a = -2.4 + (4.8 * k) / 24, r = k % 4 ? 24.4 : 25.8; return `M${(26 + 22.8 * Math.sin(a)).toFixed(2)} ${(26 - 22.8 * Math.cos(a)).toFixed(2)}L${(26 + r * Math.sin(a)).toFixed(2)} ${(26 - r * Math.cos(a)).toFixed(2)}`; }).join("");
const LO = -2.4, HI = 2.4;
function knob(i, label, { mod = false, small = false, again = false, cls = "" } = {}) {                 // again: a second control of the same parameter
  const p = P[i], box = el("div", "knob" + (mod ? " mod" : "") + (small ? " small" : "") + (cls && " " + cls)), dial = svg("svg", { viewBox: "0 0 52 52", role: "slider", tabindex: 0, "aria-label": `${p.group} ${p.name}`, "aria-valuemin": 0, "aria-valuemax": 1 }), live = svg("path", { class: "arc" }), hand = svg("g");
  hand.append(svg("path", { class: "hand", d: "M26 9V18.5" })); dial.append(svg("path", { class: "ticks", d: TICKS }), live, hand);
  const read = el("input", "read"); if (!again) read.id = "v-" + p.id; read.setAttribute("aria-label", `${p.group} ${p.name}, valeur`); read.spellcheck = false; read.autocomplete = "off"; read.enterKeyHint = "done"; read.inputMode = "text";
  read.addEventListener("focus", () => setTimeout(() => read.select())); read.addEventListener("keydown", (e) => { e.stopPropagation(); if (e.key === "Enter") read.blur(); if (e.key === "Escape") { read.value = show(i); read.blur(); } });
  read.addEventListener("change", () => { const v = parse(i, read.value); if (v != null) { set(i, v); gestureEnd(); } read.value = show(i); });
  box.title = tip(i); bindDrag(dial, i); box.append(el("span", "name", label ?? p.name), dial, read);
  const centre = p.min < 0 ? toNorm(i, 0) : 0, draw = () => { const n = toNorm(i, val[i]), a = LO + (HI - LO) * n, c = LO + (HI - LO) * (p.unit === "dB" ? 0 : centre); live.setAttribute("d", Math.abs(a - c) < 0.02 ? "" : arc(Math.min(a, c), Math.max(a, c))); hand.setAttribute("transform", `rotate(${(a * 180) / Math.PI} 26 26)`); if (document.activeElement !== read) read.value = show(i); dial.setAttribute("aria-valuenow", n.toFixed(3)); dial.setAttribute("aria-valuetext", show(i)); };
  watchers[i].push(draw); draw(); return box;
}
function choice(i, label, cls = "", again = false) {
  const p = P[i], box = el("label", "choice " + cls), s = el("select"); if (!again) s.id = "c-" + p.id; p.choices.forEach((c, k) => { const o = el("option", "", c); o.value = k; s.append(o); }); box.title = tip(i); if (label !== null) box.append(el("span", "name", label ?? p.name)); else s.setAttribute("aria-label", `${p.group} ${p.name}`); box.append(s);
  s.addEventListener("change", () => { set(i, +s.value); gestureEnd(); s.blur(); }); s.addEventListener("contextmenu", (e) => menu(i, e)); const draw = () => (s.value = val[i]); watchers[i].push(draw); draw(); return box;
}
function toggle(i, label, again) {
  const box = el("div", "choice toggle"), b = el("button"); b.type = "button"; if (!again) b.id = "t-" + P[i].id; b.title = tip(i); b.append(el("i"), label ?? P[i].name); b.onclick = () => { set(i, val[i] ? 0 : 1); gestureEnd(); }; b.addEventListener("contextmenu", (e) => menu(i, e));
  const draw = () => b.setAttribute("aria-pressed", val[i] > 0); watchers[i].push(draw); draw(); box.append(b); return box;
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
function map(flat) {                                             // flat: the sound travels left to right, as on the main page
  const box = svg("svg", { class: "map", viewBox: flat ? "0 0 300 188" : "0 0 300 222", role: "group", "aria-label": "Algorithme" });
  const draw = () => {
    const g = ALGOS[val[id.algo]], depth = Array(OPS).fill(0); for (let k = 0; k < OPS; k++) for (let i = 0; i < OPS; i++) if (g.mod[i] >> k & 1) depth[k] = Math.max(depth[k], depth[i] + 1);
    const levels = Math.max(...depth) + 1, at = [], rows = Array.from({ length: levels }, (_, l) => depth.flatMap((d, k) => (d === l ? [k] : [])));
    const want = Array(OPS); rows[0].forEach((k, n) => (want[k] = (n + 0.5) / rows[0].length)); rows.slice(1).forEach((r) => { r.forEach((k) => { const t = []; for (let i = 0; i < k; i++) if (g.mod[i] >> k & 1) t.push(want[i]); want[k] = t.reduce((a, b) => a + b, 0) / t.length; }); const s = [...r].sort((a, b) => want[a] - want[b] || a - b), gap = 0.155; for (let n = 1; n < s.length; n++) if (want[s[n]] - want[s[n - 1]] < gap) want[s[n]] = want[s[n - 1]] + gap; const all = s.map((k) => want[k]), shift = Math.max(0, all.at(-1) - 0.92) - Math.max(0, 0.08 - all[0]); if (s.length > 1) { const mean = all.reduce((a, b) => a + b, 0) / s.length, feet = s.map((k) => { const t = []; for (let i = 0; i < k; i++) if (g.mod[i] >> k & 1) t.push(want[i]); return t.reduce((a, b) => a + b, 0) / t.length; }), aim = feet.reduce((a, b) => a + b, 0) / feet.length; s.forEach((k) => (want[k] += aim - mean)); } else s.forEach((k) => (want[k] -= shift)); });
    const dy = Math.min(44, 178 / Math.max(1, levels - 1)); const dx = Math.min(52, 240 / Math.max(1, levels - 1)); for (let k = 0; k < OPS; k++) at[k] = flat ? [262 - depth[k] * dx, 14 + want[k] * 160] : [14 + want[k] * 272, 194 - depth[k] * dy];
    box.replaceChildren(); const on = (k) => val[o(k, "on")] > 0;
    for (let i = 0; i < OPS; i++) for (let k = 0; k < OPS; k++) if (g.mod[i] >> k & 1) { const [x0, y0] = at[k], [x1, y1] = at[i]; const c = svg("path", { class: "wire" + (on(i) && on(k) ? " on" : ""), d: flat ? `M${x0} ${y0}C${x0 + dx * 0.6} ${y0} ${x1 - dx * 0.6} ${y1} ${x1} ${y1}` : `M${x0} ${y0}C${x0} ${y0 + dy * 0.6} ${x1} ${y1 - dy * 0.6} ${x1} ${y1}` }); c.dataset.k = k; box.append(c); }
    for (let k = 0; k < OPS; k++) if (g.carriers >> k & 1) box.append(svg("path", { class: "exit" + (on(k) ? " on" : ""), d: flat ? `M${at[k][0]} ${at[k][1]}H293` : `M${at[k][0]} ${at[k][1]}V218` }));
    box.append(svg("path", { class: "bus", d: flat ? "M293 8V180" : "M8 218H292" }));
    for (let k = 0; k < OPS; k++) { const [x, y] = at[k], n = svg("g", { class: "node" + (on(k) ? " on" : "") + (k === sel ? " sel" : "") + (g.carriers >> k & 1 ? " carrier" : ""), transform: `translate(${x} ${y})`, tabindex: 0, role: "button", "aria-label": `Opérateur ${k + 1}` }); n.dataset.k = k; n.append(svg("path", { class: "plate", d: "M-12 -9L-8 -13H8L12 -9V9L8 13H-8L-12 9Z" })); const t = svg("text", { y: 5 }); t.textContent = k + 1; n.append(t); n.addEventListener("click", () => select(k)); box.append(n); }
  };
  watchers[id.algo].push(draw); for (let k = 0; k < OPS; k++) watchers[o(k, "on")].push(draw); maps.push(draw); draw(); return box;
}

// ---------------------------------------------------------------- operators
const cards = [], editors = [];
function select(k) { sel = k; cards.forEach((c, i) => c.classList.toggle("sel", i === k)); editors.forEach((e, i) => (e.hidden = i !== k)); minis.forEach((e, i) => (e.hidden = i !== k)); $("#envtabs").childNodes.forEach((b, i) => b.setAttribute("aria-pressed", i === k)); drawMaps(); }
const minis = [], maps = [], drawMaps = () => maps.forEach((f) => f());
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
  const k = $("#keys"); k.replaceChildren(); keyEls.clear(); const octs = k.clientWidth > 540 ? 4 : k.clientWidth > 500 ? 3 : k.clientWidth > 460 ? 2 : 1, whites = octs * 7 + 1, w = 100 / whites; let at = 0; $("#oct").textContent = `C${octave + 1}`;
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

// ---------------------------------------------------------------- live pictures: gauges, spectrum, filter, scope
let scale = 1, nativeRate = 48000, needle = [0, 0], tick = 0; const env = Array(OPS).fill(0), spectrum = new Float32Array(512), RE = new Float32Array(2048), IM = new Float32Array(2048);
const HANN = Float32Array.from({ length: 2048 }, (_, i) => 0.5 - 0.5 * Math.cos((2 * Math.PI * i) / 2048));
function analyse(d) {                                            // spectrum of the last 2048 samples the engine played
  for (let i = 0; i < 2048; i++) { let r = 0; for (let b = 0, x = i; b < 11; b++, x >>= 1) r = (r << 1) | (x & 1); RE[r] = d[11 + i] * HANN[i]; IM[r] = 0; }
  for (let s = 2; s <= 2048; s <<= 1) { const h = s >> 1, a = (-2 * Math.PI) / s; for (let k = 0; k < h; k++) { const c = Math.cos(a * k), n = Math.sin(a * k); for (let i = k; i < 2048; i += s) { const j = i + h, x = RE[j] * c - IM[j] * n, y = RE[j] * n + IM[j] * c; RE[j] = RE[i] - x; IM[j] = IM[i] - y; RE[i] += x; IM[i] += y; } } }
  const rate = native ? nativeRate : ctx?.sampleRate || 48000; for (let k = 0; k < 512; k++) { const f0 = 20 * Math.pow(1000, k / 512), f1 = 20 * Math.pow(1000, (k + 1) / 512), a = (f0 / rate) * 2048, b = Math.min(1023, (f1 / rate) * 2048); let m = 0; if (b - a < 1) { const i = Math.floor(a), z = a - i; m = Math.hypot(RE[i], IM[i]) * (1 - z) + Math.hypot(RE[i + 1], IM[i + 1]) * z; } else for (let i = Math.floor(a); i <= b; i++) m = Math.max(m, Math.hypot(RE[i], IM[i])); const db = 20 * Math.log10(m / 512 + 1e-6) + 3 * Math.log2(f0 / 1000), v = clamp((db + 78) / 78, 0, 1); spectrum[k] += (v - spectrum[k]) * (v > spectrum[k] ? 0.6 : 0.2); }
}
/** size of the reply curve of the filter at f, with the formulas of core/src/Dsp.h */
function filterGain(f) { const type = val[id.flt_type]; if (!type) return 1; const x = f / val[id.flt_cut], k = 2 - 1.9 * val[id.flt_res], d = Math.hypot(1 - x * x, k * x), low = 1 / d; return type === 1 ? low : type === 2 ? low * low : type === 3 ? (k * x) / d : type === 4 ? (x * x) / d : Math.abs(1 - x * x) / d; }
function drawFilter() {
  const [g, w, h] = sheet($("#screen-filter")); if (!w) return; g.strokeStyle = "#ffffff0d"; g.lineWidth = 1; g.beginPath(); for (let d = 10; d < 20000; d *= 10) for (let m = 1; m < 10; m++) { const x = (Math.log10((d * m) / 20) / 3) * w; if (x > 0 && x < w) { g.moveTo(x, 0); g.lineTo(x, h); } } for (let y = 1; y < 5; y++) { g.moveTo(0, (y * h) / 5); g.lineTo(w, (y * h) / 5); } g.stroke();
  const line = (f, color, lw, fill) => { g.beginPath(); for (let k = 0; k < 512; k++) { const x = (k / 511) * w; k ? g.lineTo(x, f(k)) : g.moveTo(x, f(k)); } g.strokeStyle = color; g.lineWidth = lw; g.stroke(); if (fill) { g.lineTo(w, h); g.lineTo(0, h); g.fillStyle = fill; g.fill(); } };
  line((k) => h - 1 - spectrum[k] * (h - 6), "#a99eb4", 1.1, "#8d6bb01c"); line((k) => clamp(h * 0.36 - (20 * Math.log10(filterGain(20 * Math.pow(1000, k / 511)) + 1e-5) * h) / 62, 2, h + 4), "#dccfae", 1.6);
}
function drawDial(d, level) {                                    // around the skull: the spectrum, low notes at the bottom, on the graduated ring of the dial
  const [g, w, h] = sheet($("#scope")); if (!w) return; const cx = w * 0.4989, cy = h * 0.5013, r = w * 0.2985; g.lineWidth = 2; for (let side = -1; side < 2; side += 2) for (let k = 0; k < 120; k++) { const v = spectrum[Math.floor(20 + k * 4)]; if (v < 0.03) continue; const a = Math.PI / 2 - side * (0.03 + (k / 120) * 3.08), c = Math.cos(a), s = Math.sin(a); g.strokeStyle = k < 50 ? "#9f7ccb" : k < 90 ? "#c9b98f" : "#86b98a"; g.globalAlpha = 0.25 + 0.75 * v; g.beginPath(); g.moveTo(cx + c * r, cy + s * r); g.lineTo(cx + c * (r - v * w * 0.05), cy + s * (r - v * w * 0.05)); g.stroke(); } g.globalAlpha = 1;
}
function drawScope(d, level) {
  const [g, w, h] = sheet($("#screen-out")); if (!w) return; g.fillStyle = "#ffffff12"; g.fillRect(0, h / 2, w, 1); if (!d || level < 0.0005) return; const at = 11; let from = at; while (from < at + 900 && !(d[from] <= 0 && d[from + 1] > 0)) from++; g.beginPath(); for (let i = 0; i < 1024; i++) g.lineTo((i / 1023) * w, h / 2 - (d[from + i] * h) / 2.1); g.strokeStyle = "#c8bca4"; g.lineWidth = 1.2; g.stroke();
}
function gauge(c, v) {                                           // needle of a cream meter, in decibels
  const [g, w, h] = sheet(c), cx = w / 2, cy = h * 0.8, r = w * 0.4; g.beginPath(); g.arc(cx, h * 0.5, w * 0.47, 0, 7); const q = g.createRadialGradient(cx, h * 0.35, 2, cx, h * 0.5, w * 0.5); q.addColorStop(0, "#d9c9a4"); q.addColorStop(0.75, "#ab9975"); q.addColorStop(1, "#51462f"); g.fillStyle = q; g.fill(); g.strokeStyle = "#0b0a09"; g.lineWidth = 2; g.stroke();
  for (let k = 0; k <= 10; k++) { const a = -Math.PI / 2 + (k / 10 - 0.5) * 1.9, l = k % 5 ? 3 : 5; g.beginPath(); g.moveTo(cx + Math.cos(a) * r, cy + Math.sin(a) * r); g.lineTo(cx + Math.cos(a) * (r + l), cy + Math.sin(a) * (r + l)); g.strokeStyle = k > 8 ? "#a02418" : "#2a241a"; g.lineWidth = 1.3; g.stroke(); }
  const a = -Math.PI / 2 + (v - 0.5) * 1.9; g.beginPath(); g.moveTo(cx, cy); g.lineTo(cx + Math.cos(a) * (r + 2), cy + Math.sin(a) * (r + 2)); g.strokeStyle = "#17120c"; g.lineWidth = 1.7; g.stroke(); g.beginPath(); g.arc(cx, cy, w * 0.11, 0, 7); g.fillStyle = "#1a1815"; g.fill();
}
const loud = (x) => clamp(1 + (20 * Math.log10(x + 1e-6)) / 54, 0, 1);
function frame() {
  requestAnimationFrame(frame); const d = display, level = d ? Math.max(d[0], d[1]) : 0, tab = document.body.dataset.tab; tick++; if (d && tick % 2 === 0) analyse(d);
  if (tab === "main" && tick % 2 === 0) { drawDial(d, level); drawFilter(); drawScope(d, level); }
  drawPlayhead(d ? d[10] : -1); if (!d) return;
  for (let k = 0; k < 2; k++) { const v = loud(d[k]), n = needle[k] + (v - needle[k]) * (v > needle[k] ? 0.35 : 0.12); if (Math.abs(n - needle[k]) > 0.0008) { needle[k] = n; gauge($("#gauge" + k), n); } } document.querySelectorAll("[data-led]").forEach((e) => { const v = Math.round(loud(d[+e.dataset.led]) * 24) / 24; if (e.v !== v) { e.v = v; e.style.setProperty("--v", v); } });
  $("#limit").classList.toggle("on", d[3] > 0.01); const v = `${d[2]} voice${d[2] === 1 ? "" : "s"}`; if ($("#count").textContent !== v) $("#count").textContent = v;
  for (let k = 0; k < OPS; k++) if (Math.abs(env[k] - d[4 + k]) > 0.004 || (d[4 + k] === 0 && env[k])) { env[k] = d[4 + k]; cards[k].meter.style.transform = `scaleX(${env[k]})`; document.querySelectorAll(`.wire.on[data-k="${k}"]`).forEach((w) => (w.style.strokeOpacity = 0.4 + 0.6 * env[k])); document.querySelectorAll(`[data-lamp="${k}"]`).forEach((l) => l.style.setProperty("--v", env[k].toFixed(2))); }
}

// ---------------------------------------------------------------- sample page
let smp = { name: "", frames: 0, rate: 44100, channels: 0, slices: [0] }, pcm = null, view = [0, 1], range = null, chosen = -1, shape = null, whole = null, head = -1, lastHead = -1, analysis = null;
const wasmHere = async () => (analysis ??= new VortexCore(await WebAssembly.compile(bytes()), 44100, () => {}).x);        // a second engine on the page, silent: finds attacks, computes the demo
const giveSample = () => send?.({ t: "sample", left: pcm?.l ?? null, right: pcm?.r ?? null, rate: pcm?.rate ?? 44100, slices: smp.slices });
function gotSample(m) { smp = { name: m.name || "", frames: m.frames || 0, rate: m.rate || 44100, channels: m.channels || 0, slices: m.slices || [0] }; const same = gotSample.last === smp.name + smp.frames; gotSample.last = smp.name + smp.frames; if (!same) { view = [0, 1]; range = null; whole = shape = null; } chosen = -1; if (m.cut) notice("Fichier long : seules les 60 premières secondes sont gardées."); sampleTitle(); ask(); }
function sampleTitle() { miniWave(); const s = smp.frames / smp.rate; $("#s-name").textContent = smp.frames ? `${smp.name}, ${s < 10 ? s.toFixed(2) : s.toFixed(1)} s, ${smp.channels > 1 ? "stereo" : "mono"}` : "No sample"; $("#s-drop").hidden = !!smp.frames; $("#s-count").textContent = smp.frames ? `${smp.slices.length} slice${smp.slices.length > 1 ? "s" : ""}` : ""; }
async function detect(s) { if (!smp.frames) return; if (native) return post({ t: "detect", s }); const x = await wasmHere(), n = pcm.l.length, ch = pcm.r ? 2 : 1, a = new Float32Array(x.memory.buffer, x.vx_room(n, ch), n * ch); if (a.length !== n * ch) return; a.set(pcm.l); if (pcm.r) a.set(pcm.r, n); x.vx_commit(ch, pcm.rate, 0, 1); cuts(Array.from(new Int32Array(x.memory.buffer, x.vx_ints(), x.vx_detect(s)))); }
async function install(name, l, r, rate, slices) { const max = 60 * rate, cut = l.length > max; if (cut) { l = l.slice(0, max); r = r?.slice(0, max); } pcm = { l, r, rate }; gotSample({ name, frames: l.length, rate, channels: r ? 2 : 1, slices: slices || [0], cut }); if (!slices) await detect(0.5); giveSample(); keep(); }
async function loadDemo() { if (native) return post({ t: "demo" }); smp.frames ||= 1; const x = await wasmHere(), n = x.vx_demo(), l = new Float32Array(x.memory.buffer, x.vx_room_data(), n).slice(); await install("Demo", l, null, 44100, Array.from({ length: 8 }, (_, i) => Math.floor((n * i) / 8))); }
async function loadFile(f) {
  if (!f) return; if (f.size > 120e6) return notice("Ce fichier est trop gros."); const data = await f.arrayBuffer(); if (!smp.frames || !val[id.smp_on]) { set(id.smp_on, 1); gestureEnd(); }
  if (native) { const b = new Uint8Array(data); let s = ""; for (let i = 0; i < b.length; i += 32768) s += String.fromCharCode.apply(null, b.subarray(i, i + 32768)); return post({ t: "file", name: f.name, data: btoa(s) }); }
  try { const c = new (window.OfflineAudioContext || window.webkitOfflineAudioContext)(1, 1, 44100), a = await c.decodeAudioData(data); let l = a.getChannelData(0).slice(), r = a.numberOfChannels > 1 ? a.getChannelData(1).slice() : null, top = 1; for (const c of [l, r]) if (c) for (const v of c) if (Math.abs(v) > top) top = Math.abs(v); if (top > 1) for (const c of [l, r]) if (c) for (let i = 0; i < c.length; i++) c[i] /= top; await install(f.name, l, r, a.sampleRate); } catch { notice(`Ce fichier n'est pas un son lisible : ${f.name}`); }
}
function cuts(list) { smp.slices = [...new Set([0, ...list.map(Math.round)])].filter((x) => x >= 0 && x < smp.frames).sort((a, b) => a - b).filter((x, i, a) => !i || x - a[i - 1] >= 32).slice(0, 128); chosen = -1; if (native) post({ t: "slices", slices: smp.slices }); else send?.({ t: "slices", slices: smp.slices }); sampleTitle(); drawWave(); }

// waveform: the plugin sends minima and maxima, the browser computes them
function peaks(a, b, n) { const out = new Float32Array(n * 2), F = smp.frames; for (let c = 0; c < n; c++) { let lo = 1, hi = -1; const i0 = Math.max(0, Math.floor(a + ((b - a) * c) / n)), i1 = Math.min(F, Math.max(i0 + 1, Math.ceil(a + ((b - a) * (c + 1)) / n))); for (const x of [pcm.l, pcm.r]) if (x) for (let i = i0; i < i1; i++) { const v = x[i]; if (v < lo) lo = v; if (v > hi) hi = v; } out[2 * c] = lo > hi ? 0 : lo; out[2 * c + 1] = lo > hi ? 0 : hi; } return out; }
function gotPeaks(m) { if (!m.d) return; const s = atob(m.d), d = new Float32Array(s.length); for (let i = 0; i < s.length; i++) d[i] = ((s.charCodeAt(i) << 24) >> 24) / 127; const got = { a: m.a, b: m.b, d }; if (m.a === 0 && m.b === smp.frames) whole = got; shape = got; drawWave(); miniWave(); }
function ask() { const n = Math.min(2000, $("#w-main").clientWidth || (whole ? 0 : 1280)), a = view[0] * smp.frames, b = view[1] * smp.frames; if (!n || !smp.frames) return drawWave(); if (native) { if (ask.busy) { ask.again = true; } else { ask.busy = true; setTimeout(() => { ask.busy = false; if (ask.again) { ask.again = false; ask(); } }, 45); if (!whole) post({ t: "peaks", a: 0, b: smp.frames, n }); post({ t: "peaks", a, b, n }); } } else { if (!whole) whole = { a: 0, b: smp.frames, d: peaks(0, smp.frames, n) }; shape = { a, b, d: peaks(a, b, n) }; miniWave(); } drawWave(); }
const X = (f, w) => ((f - view[0]) / (view[1] - view[0])) * w, sorted = (a, b) => [Math.min(val[id[a]], val[id[b]]), Math.max(val[id[a]], val[id[b]])];
function plot(g, s, w, h, a, b, color) { if (!s) return; const n = s.d.length / 2, F = smp.frames, k = w / ((b - a) * F); g.fillStyle = color; for (let c = 0; c < n; c++) { const x = (s.a + ((s.b - s.a) * c) / n - a * F) * k, ww = Math.max(1, ((s.b - s.a) / n) * k + 0.3); if (x + ww < 0 || x > w) continue; const y0 = h / 2 - (s.d[2 * c + 1] * h) / 2.1, y1 = h / 2 - (s.d[2 * c] * h) / 2.1; g.fillRect(x, y0, ww, Math.max(1, y1 - y0)); } }
function sheet(c) { const z = Math.min(2.5, (devicePixelRatio || 1) * scale), w = c.clientWidth, h = c.clientHeight; if (c.width !== Math.round(w * z) || c.height !== Math.round(h * z)) { c.width = Math.round(w * z); c.height = Math.round(h * z); } const g = c.getContext("2d"); g.setTransform(z, 0, 0, z, 0, 0); g.clearRect(0, 0, w, h); g.font = "600 13px Barlow, sans-serif"; return [g, w, h]; }
function drawWave() {
  const c = $("#w-main"); if (!c.clientWidth) return; const [g, w, h] = sheet(c), F = smp.frames, sliced = val[id.smp_mode] === 1; g.fillStyle = "#1a1b1d"; g.fillRect(0, h / 2, w, 1);
  if (F) {
    if (range) { g.fillStyle = "#34353a"; g.fillRect(X(range[0], w), 0, Math.max(1, X(range[1], w) - X(range[0], w)), h); } plot(g, shape, w, h, view[0], view[1], "#8f8a7f");
    const [a, b] = sorted("smp_start", "smp_end"), [la, lb] = sorted("smp_lstart", "smp_lend"), flag = (x, color, text, top, left) => { g.fillStyle = color; g.fillRect(x - 0.75, 0, 1.5, h); const tw = g.measureText(text).width + 8; g.fillRect(left ? x - tw : x, top, tw, 17); g.fillStyle = "#0a0a0b"; g.fillText(text, (left ? x - tw : x) + 4, top + 13); };
    if (!sliced) { g.fillStyle = "#050506c4"; g.fillRect(0, 0, Math.max(0, X(a, w)), h); g.fillRect(X(b, w), 0, w, h); if (val[id.smp_loop]) { g.fillStyle = "#d0644c18"; g.fillRect(X(la, w), 0, X(lb, w) - X(la, w), h); flag(X(la, w), "#d0644c", "L", h - 17); flag(X(lb, w), "#d0644c", "L", h - 17, true); } }
    smp.slices.forEach((s, k) => { if (!k && !sliced) return; const x = X(s / F, w); if (x < -30 || x > w + 2) return; const on = k === chosen; g.fillStyle = on ? "#eceae4" : sliced ? "#b9b2a2" : "#5f5a50"; g.fillRect(x - (on ? 1 : 0.5), 0, on ? 2 : 1, h); if (sliced || on) { const next = X((smp.slices[k + 1] ?? F) / F, w); if (next - x > 20) g.fillText(P[id.smp_root].choices[val[id.smp_root] + k] ?? "", x + 4, h - 6); } });
    if (!sliced) { flag(X(a, w), "#eceae4", "S", 0); flag(X(b, w), "#eceae4", "E", 0, true); } if (range && range[0] === range[1]) { g.fillStyle = "#eceae4"; g.fillRect(X(range[0], w), 0, 1, h); }
    if (head >= 0) { g.fillStyle = "#f0bd84"; g.fillRect(X(head, w) - 0.75, 0, 1.5, h); g.beginPath(); g.moveTo(X(head, w) - 6, 0); g.lineTo(X(head, w) + 6, 0); g.lineTo(X(head, w), 8); g.fill(); }
  }
  const [m, mw, mh] = sheet($("#w-map")); if (F) { plot(m, whole, mw, mh, 0, 1, "#55534f"); m.fillStyle = "#c4c1ba22"; m.fillRect(view[0] * mw, 0, (view[1] - view[0]) * mw, mh); m.strokeStyle = "#85837e"; m.strokeRect(view[0] * mw + 0.5, 0.5, (view[1] - view[0]) * mw - 1, mh - 1); }
}
function drawPlayhead(p) { if (p === lastHead) return; lastHead = head = p; if (document.body.dataset.tab === "sample") drawWave(); else miniWave(); }
function zoom(k, at = (view[0] + view[1]) / 2) { if (!smp.frames) return; const size = clamp((view[1] - view[0]) * k, Math.min(1, 64 / smp.frames), 1), f = (at - view[0]) / (view[1] - view[0]), a = clamp(at - f * size, 0, 1 - size); view = [a, a + size]; ask(); }
function buildSample() {
  const I = (n) => id[n], K = (n, l) => knob(I(n), l, { small: true }), C = (n, l) => choice(I(n), l), T = (n, l) => toggle(I(n), l); $("#s-on").append(T("smp_on", "Sample")); $("#s-on").className = "choice";
  $("#s-knobs").append(C("smp_mode", "Mode"), C("smp_root", "Root"), K("smp_tune", "Pitch"), K("smp_fine", "Fine"), T("smp_track", "Track"), K("smp_start", "Start"), K("smp_end", "End"), T("smp_rev", "Reverse"), C("smp_loop", "Loop"), K("smp_lstart", "Loop in"), K("smp_lend", "Loop out"), K("smp_lfade", "Fade"), envelope(["smp_a", "smp_d", "smp_s", "smp_r"].map(I), "Enveloppe du sample"), K("smp_a", "Attack"), K("smp_d", "Decay"), K("smp_s", "Sustain"), K("smp_r", "Release"), C("smp_route", "Output"), K("smp_pan", "Pan"), K("smp_level", "Level"));
  for (const n of ["smp_mode", "smp_root", "smp_start", "smp_end", "smp_loop", "smp_lstart", "smp_lend"]) watchers[I(n)].push(drawWave);
  const file = $("#s-file"), wave = $("#wave"), c = $("#w-main"), m = $("#w-map"); $("#s-load").onclick = () => { if (native) post({ t: "browse" }); else file.click(); }; file.onchange = () => { loadFile(file.files[0]); file.value = ""; };
  $("#s-demo").onclick = () => { if (!val[I("smp_on")]) { set(I("smp_on"), 1); gestureEnd(); } loadDemo(); }; $("#s-clear").onclick = () => { if (native) post({ t: "clear" }); else { pcm = null; gotSample({}); giveSample(); keep(); } };
  addEventListener("dragover", (e) => { e.preventDefault(); wave.classList.add("over"); }); addEventListener("dragleave", () => wave.classList.remove("over")); addEventListener("drop", (e) => { e.preventDefault(); wave.classList.remove("over"); if (e.dataTransfer?.files[0]) { $("#tabs [data-tab=sample]").click(); loadFile(e.dataTransfer.files[0]); } });
  $("#z-in").onclick = () => zoom(0.5, range ? (range[0] + range[1]) / 2 : undefined); $("#z-out").onclick = () => zoom(2); $("#z-all").onclick = () => { view = range && range[1] - range[0] > 1e-5 && view[1] - view[0] === 1 ? [...range] : [0, 1]; ask(); };
  const edges = (a, b) => { if (!range || range[1] - range[0] < 1e-5) return notice("Sélectionne d'abord une zone en glissant sur la forme d'onde."); set(I(a), range[0]); set(I(b), range[1]); gestureEnd(); return true; };
  $("#r-range").onclick = () => edges("smp_start", "smp_end"); $("#r-loop").onclick = () => { if (edges("smp_lstart", "smp_lend")) { const [s, e] = sorted("smp_start", "smp_end"); if (s > range[0]) set(I("smp_start"), range[0]); if (e < range[1]) set(I("smp_end"), range[1]); if (!val[I("smp_loop")]) set(I("smp_loop"), 1); gestureEnd(); } };
  $("#r-cut").onclick = () => { if (!smp.frames) return; if (!range) return notice("Touche la forme d'onde à l'endroit à couper."); cuts([...smp.slices, range[0] * smp.frames, range[1] * smp.frames]); }; $("#r-del").onclick = () => { if (chosen > 0) cuts(smp.slices.filter((_, k) => k !== chosen)); else if (range && range[1] > range[0]) cuts(smp.slices.filter((x) => x / smp.frames < range[0] || x / smp.frames > range[1])); else notice("Touche un point de découpe, ou sélectionne une zone, puis Delete cut."); };
  $("#s-grid").onchange = (e) => { const n = +e.target.value; if (n && smp.frames) cuts(Array.from({ length: n }, (_, i) => Math.floor((smp.frames * i) / n))); e.target.value = "0"; e.target.blur(); }; $("#s-sens").onchange = (e) => detect(+e.target.value);
  // pointer: near a line, moves it; elsewhere, selects. Two fingers zoom.
  let grab = null; const fingers = new Map(), F = (e) => clamp(view[0] + ((e.clientX - c.getBoundingClientRect().left) / c.getBoundingClientRect().width) * (view[1] - view[0]), 0, 1);
  const near = (e) => { const b = c.getBoundingClientRect(), x = e.clientX - b.left, y = (e.clientY - b.top) / b.height, w = b.width, reach = e.pointerType === "touch" ? 16 : 7, all = []; if (val[I("smp_mode")] !== 1) { all.push(["smp_start", X(val[I("smp_start")], w), y < 0.4 ? 0 : 5], ["smp_end", X(val[I("smp_end")], w), y < 0.4 ? 0 : 5]); if (val[I("smp_loop")]) all.push(["smp_lstart", X(val[I("smp_lstart")], w), y > 0.6 ? 0 : 5], ["smp_lend", X(val[I("smp_lend")], w), y > 0.6 ? 0 : 5]); } smp.slices.forEach((s, k) => k && all.push([k, X(s / smp.frames, w), 2])); return all.map(([k, at, bias]) => [k, Math.abs(at - x) + bias]).filter(([, d]) => d < reach).sort((a, b) => a[1] - b[1])[0]?.[0]; };
  c.addEventListener("pointerdown", (e) => { if (!smp.frames || e.button) return; c.setPointerCapture(e.pointerId); fingers.set(e.pointerId, e.clientX); if (fingers.size === 2) { const [a, b] = [...fingers.values()]; grab = { pinch: Math.abs(a - b), view: [...view], mid: F({ clientX: (a + b) / 2 }) }; return; } const k = near(e); if (k !== undefined) { grab = { k }; chosen = typeof k === "number" ? k : -1; range = null; } else { grab = { from: F(e) }; range = [grab.from, grab.from]; chosen = -1; } drawWave(); });
  c.addEventListener("pointermove", (e) => { if (!grab) { c.style.cursor = smp.frames && near(e) !== undefined ? "ew-resize" : "text"; return; } if (fingers.has(e.pointerId)) fingers.set(e.pointerId, e.clientX); if (grab.pinch) { if (fingers.size < 2) return; const [a, b] = [...fingers.values()], size = clamp(((grab.view[1] - grab.view[0]) * grab.pinch) / Math.max(20, Math.abs(a - b)), 64 / smp.frames, 1), f = ((a + b) / 2 - c.getBoundingClientRect().left) / c.getBoundingClientRect().width, s = clamp(grab.mid - f * size, 0, 1 - size); view = [s, s + size]; return ask(); }
    const f = F(e); if (typeof grab.k === "string") set(I(grab.k), f); else if (grab.k) { const k = grab.k, lo = smp.slices[k - 1] + 32, hi = (smp.slices[k + 1] ?? smp.frames) - 32; smp.slices[k] = Math.round(clamp(f * smp.frames, lo, Math.max(lo, hi))); grab.moved = true; drawWave(); } else { range = [Math.min(f, grab.from), Math.max(f, grab.from)]; drawWave(); } });
  const up = (e) => { fingers.delete(e.pointerId); if (!grab) return; if (typeof grab.k === "string") gestureEnd(true); else if (grab.moved) { const k = grab.k; cuts(smp.slices); chosen = k; } if (range && range[1] - range[0] < (3 / c.clientWidth) * (view[1] - view[0])) range[1] = range[0]; grab = null; drawWave(); }; c.addEventListener("pointerup", up); c.addEventListener("pointercancel", up);
  c.addEventListener("wheel", (e) => { e.preventDefault(); if (e.shiftKey || Math.abs(e.deltaX) > Math.abs(e.deltaY)) { const s = view[1] - view[0], a = clamp(view[0] + ((e.deltaX || e.deltaY) / 600) * s, 0, 1 - s); view = [a, a + s]; ask(); } else zoom(Math.exp(clamp(e.deltaY, -80, 80) / 260), F(e)); }, { passive: false }); c.addEventListener("dblclick", (e) => { if (smp.frames && near(e) === undefined) cuts([...smp.slices, F(e) * smp.frames]); });
  let drag = null; m.addEventListener("pointerdown", (e) => { const b = m.getBoundingClientRect(), f = (e.clientX - b.left) / b.width, s = view[1] - view[0]; m.setPointerCapture(e.pointerId); drag = f >= view[0] && f <= view[1] ? f - view[0] : s / 2; slide(e); }); const slide = (e) => { if (drag === null || !smp.frames) return; const b = m.getBoundingClientRect(), s = view[1] - view[0], a = clamp((e.clientX - b.left) / b.width - drag, 0, 1 - s); view = [a, a + s]; ask(); }; m.addEventListener("pointermove", slide); m.addEventListener("pointerup", () => (drag = null)); m.addEventListener("pointercancel", () => (drag = null));
  const size = new ResizeObserver(() => { if (c.clientWidth) ask(); }); size.observe(c); sampleTitle();
}

// ---------------------------------------------------------------- main page
const FAMILY = (c) => ({ "FM Screech": "Screech", Metallic: "Metal", "Psy Bass": "Bass", Acid: "Acid", Alien: "Alien", "Hi-Tech Stab": "Stab", "Digital Percussion": "Perc", Texture: "Texture", "Experimental FX": "FX", "Vocal Mutation": "Vocal", Glitch: "Glitch" })[c] || c;
function buildCategories() { const names = [...new Set(PRESETS.map((p) => FAMILY(p.category)))].filter((n) => ["Screech", "Bass", "Acid", "Alien", "Perc", "Vocal"].includes(n)); $("#cats").append(...names.map((n) => { const b = el("button", "", n); b.type = "button"; b.title = "Son suivant de cette famille"; b.onclick = () => { const all = PRESETS.flatMap((p, k) => (FAMILY(p.category) === n ? [k] : [])), at = all.findIndex((k) => PRESETS[k].name === name); choose(all[(at + 1) % all.length]); if (riffOn) riff(true); }; return b; })); }
const small = matchMedia("(max-width:899px),(max-height:470px)");
function fit() { const r = $("#rig"); if (small.matches) { scale = 1; r.style.transform = ""; return; } scale = Math.min(innerWidth / 1344, innerHeight / 756); r.style.transform = `translate(${(innerWidth - 1344 * scale) / 2}px,${(innerHeight - 756 * scale) / 2}px) scale(${scale})`; requestAnimationFrame(() => { gauge($("#gauge0"), needle[0]); gauge($("#gauge1"), needle[1]); miniWave(); drawWave(); }); }
const screen = (n, label) => { const c = el("canvas", "screen"); c.id = "screen-" + n; c.setAttribute("role", "img"); c.setAttribute("aria-label", label); return c; };
const leds = (...ch) => { const b = el("div", "leds"); b.append(...ch.map((c) => { const i = el("i"); i.dataset.led = c; return i; }), el("span", "", "Level")); return b; };
const go = (tab, text = "Edit") => { const b = el("button", "go", text); b.type = "button"; b.onclick = () => $(`#tabs [data-tab=${tab}]`).click(); return b; };
function box(cls, text, ...kids) { const h = el("div", "head"); h.append(el("h2", "", text)); const s = el("section", "panel " + cls); s.append(h, ...kids); return s; }
/** ratio of an operator, as the small counters of the panel */
function counter(i) { const r = el("input", "counter"); r.spellcheck = false; r.setAttribute("aria-label", `${P[i].group} ${P[i].name}`); r.title = tip(i); const draw = () => { if (document.activeElement !== r) r.value = val[i].toFixed(2); }; watchers[i].push(draw); draw(); r.addEventListener("focus", () => r.select()); r.addEventListener("keydown", (e) => { e.stopPropagation(); if (e.key === "Enter") r.blur(); if (e.key === "Escape") { r.value = ""; r.blur(); } }); r.addEventListener("change", () => { const v = parse(i, r.value); if (v != null) { set(i, v); gestureEnd(); } }); r.addEventListener("blur", draw); r.addEventListener("contextmenu", (e) => menu(i, e)); r.addEventListener("wheel", (e) => { e.preventDefault(); set(i, val[i] - Math.sign(e.deltaY) * (e.shiftKey ? 0.01 : 0.25)); gestureEnd(); }, { passive: false }); return r; }
/** the modulations wired in the engine: each crossing that exists is a control */
function matrix() {
  const from = ["Velocity", "Mod wheel", "Aftertouch", "Filter env", "Key", "Pitch env"], to = ["Volume", "FM", "Cutoff", "Pitch"], real = [["vel_amp", 0, 0], ["vel_fm", 0, 1], ["wheel_fm", 1, 1], ["touch_cut", 2, 2], ["flt_env", 3, 2], ["flt_key", 4, 2], ["pitch_env", 5, 3]], W = 292, H = 146, X = (c) => 92 + c * 51, Y = (r) => 29 + r * 20.5, s = svg("svg", { class: "matrix", viewBox: `0 0 ${W} ${H}` });
  to.forEach((t, c) => { const e = svg("text", { x: X(c), y: 13, class: "to" }); e.textContent = t; s.append(e, svg("path", { class: "rail", d: `M${X(c)} ${Y(0)}V${Y(5)}` })); }); from.forEach((t, r) => { const e = svg("text", { x: 74, y: Y(r) + 4, class: "from" }); e.textContent = t; s.append(e, svg("path", { class: "rail", d: `M${X(0)} ${Y(r)}H${X(3)}` })); for (let c = 0; c < 4; c++) s.append(svg("circle", { class: "hole", cx: X(c), cy: Y(r), r: 2.2 })); });
  for (const [n, r, c] of real) { const i = id[n], g = svg("g", { class: "cross", tabindex: 0, role: "slider", "aria-label": `${from[r]} > ${to[c]}` }), tipE = svg("title"); tipE.textContent = `${from[r]} > ${to[c]}. ${tip(i)}`; const ring = svg("circle", { cx: X(c), cy: Y(r), r: 7 }), core = svg("circle", { class: "core", cx: X(c), cy: Y(r) }), t = svg("text", { x: X(c) + 11, y: Y(r) + 4, class: "amount" }); g.append(tipE, svg("circle", { class: "hit", cx: X(c), cy: Y(r), r: 10 }), ring, core, t); bindDrag(g, i); const zero = P[i].min < 0 ? toNorm(i, 0) : 0, draw = () => { const a = Math.abs(toNorm(i, val[i]) - zero) / Math.max(zero, 1 - zero); core.setAttribute("r", (a * 5.5).toFixed(2)); g.classList.toggle("on", a > 0.004); t.textContent = show(i).replace(" ", ""); }; watchers[i].push(draw); draw(); s.append(g); } return s;
}
function miniWave() {
  const c = $("#screen-sample"); if (!c || !c.clientWidth) return; const [g, w, h] = sheet(c), F = smp.frames; g.fillStyle = "#ffffff10"; g.fillRect(0, h / 2, w, 1); if (!F) { g.fillStyle = "#8d8676"; g.textAlign = "center"; g.fillText("NO SAMPLE", w / 2, h / 2 - 8); g.textAlign = "left"; return; } plot(g, whole, w, h, 0, 1, "#8f8a7f"); const sliced = val[id.smp_mode] === 1, [a, b] = sorted("smp_start", "smp_end");
  if (!sliced) { g.fillStyle = "#0b0b0ac4"; g.fillRect(0, 0, a * w, h); g.fillRect(b * w, 0, w, h); } smp.slices.forEach((s, k) => { const x = (s / F) * w; g.fillStyle = sliced ? "#cfc6b2" : "#5f5a50"; g.fillRect(x, 0, 1, h); if (sliced && ((smp.slices[k + 1] ?? F) / F) * w - x > 14) g.fillText(k + 1, x + 4, 13); }); if (head >= 0) { const x = head * w, q = g.createLinearGradient(x - 14, 0, x + 14, 0); q.addColorStop(0, "#f0bd8400"); q.addColorStop(0.5, "#f0bd8440"); q.addColorStop(1, "#f0bd8400"); g.fillStyle = q; g.fillRect(x - 14, 0, 28, h); g.fillStyle = "#f5c78f"; g.fillRect(x - 0.75, 0, 1.5, h); g.beginPath(); g.moveTo(x - 5, 0); g.lineTo(x + 5, 0); g.lineTo(x, 7); g.fill(); }
}
function buildMain() {
  const I = (n) => id[n], A = { again: true }, K = (n, l, x) => knob(I(n), l, { ...A, ...x }), group = (cls, ...k) => { const e = el("div", cls); e.append(...k); return e; };
  // operators: level knob, ratio counter, lamp that follows the envelope
  const ops = group("opgrid", ...Array.from({ length: OPS }, (_, k) => { const lamp = el("button", "lamp"); lamp.type = "button"; lamp.dataset.lamp = k; lamp.title = "Allume ou éteint l'opérateur"; lamp.setAttribute("aria-label", `Opérateur ${k + 1}, marche`); lamp.onclick = () => { set(o(k, "on"), val[o(k, "on")] ? 0 : 1); gestureEnd(); if (val[o(k, "on")]) select(k); }; const cell = group("cell", lamp, knob(o(k, "level"), `OP ${k + 1}`, A), group("ratio", el("span", "name", "Ratio"), counter(o(k, "ratio")))), draw = () => { cell.classList.toggle("on", val[o(k, "on")] > 0); lamp.setAttribute("aria-pressed", val[o(k, "on")] > 0); }; watchers[o(k, "on")].push(draw); draw(); cell.addEventListener("pointerdown", () => sel !== k && select(k)); return cell; }));
  const fm = box("p-fm", "FM core // Matrix", ops, leds(0), group("fourgrid", K("fm", "FM amount", { mod: true }), K("op1_fb", "Feedback", { mod: true }), K("op1_mod", "Cross 1 > 2", { mod: true }), K("fm_out", "FM level")), group("well", map(true))); fm.firstChild.append(choice(I("algo"), null, "tag", true), go("synth"));
  const sm = box("p-sample", "Sample mutator", screen("sample", "Sample et ses tranches"), group("line", K("smp_tune", "Pitch"), K("smp_start", "Start"), K("smp_end", "End"), K("smp_level", "Level"), group("stack", choice(I("smp_mode"), null, "", true), toggle(I("smp_rev"), "Reverse", true))), screen("out", "Onde de sortie")); const on = toggle(I("smp_on"), "On", true); on.classList.add("tag"); sm.firstChild.append(on, go("sample")); sm.querySelector(".screen").onclick = () => $("#tabs [data-tab=sample]").click();
  const fl = box("p-filter", "Spectral filter", screen("filter", "Spectre et filtre"), group("line", K("flt_cut"), K("flt_res", "Reso"), K("flt_env", "Env"), K("flt_key", "Key"), K("sub", "Sub"), K("noise", "Noise"))); fl.firstChild.append(choice(I("flt_type"), null, "tag", true));
  const tabs = el("div", "tag"); tabs.id = "envtabs"; for (let k = 0; k < OPS; k++) { const b = el("button", "", k + 1); b.type = "button"; b.setAttribute("aria-label", `Opérateur ${k + 1}`); b.onclick = () => select(k); tabs.append(b); minis.push(group("mini", envelope(["a", "d", "s", "r"].map((f) => o(k, f)), `Enveloppe de l'opérateur ${k + 1}`), group("line", ...[["a", "Attack"], ["d", "Decay"], ["s", "Sustain"], ["r", "Release"], ["fine", "Fine"], ["pan", "Pan"]].map(([f, l]) => knob(o(k, f), l, A))))); }
  const en = box("p-env", "Operator envelope", ...minis); en.firstChild.append(tabs); const mm = box("p-mod", "Modulation matrix", group("well", matrix()));
  const fx = box("p-fx", "Destruction FX", group("fxgrid", K("drive", "Drive", { cls: "hot" }), K("fold", "Wavefold", { cls: "hot" }), K("noise_col", "Colour"), K("pitch_env", "Sweep", { cls: "hot" }), K("pitch_dec", "Sweep time"), K("vel_fm", "Vel > FM")), leds(0, 1)); $("#main").append(fm, sm, fl, en, mm, fx, box("p-out", "Output", group("line", K("volume", "Volume"), K("quality", "Quality"), K("glide", "Glide")))); // Output: phones only, their header has no room for it
  $("#macros").append(...[["fm", "FM"], ["op1_ratio", "Ratio"], ["flt_cut", "Cutoff"], ["flt_res", "Resonance"], ["drive", "Drive"], ["fold", "Fold"], ["pitch_env", "Sweep"], ["glide", "Glide"]].map(([n, l]) => K(n, l, { cls: "macro" })));
  const g0 = el("canvas", "gauge"), g1 = el("canvas", "gauge"), info = el("div", "info"); g0.id = "gauge0"; g1.id = "gauge1"; g0.title = "Niveau de sortie, gauche"; g1.title = "Niveau de sortie, droite"; const count = el("span", "", "0 voices"), lim = el("em", "", "Limit"); count.id = "count"; lim.id = "limit"; lim.title = "S'allume quand le limiteur de sécurité agit"; info.append(count, lim); $("#master").append(knob(I("quality"), "Quality"), g0, g1, knob(I("volume"), "Volume")); $("#presets").append(info);
  for (const n of ["smp_mode", "smp_start", "smp_end"]) watchers[I(n)].push(miniWave);
}

// ---------------------------------------------------------------- start
function build() {
  P.forEach((p, i) => { id[p.id] = i; watchers[i] = []; }); val = P.map((p) => p.def); const I = (n) => id[n];
  const algo = choice(I("algo"), "Algorithm"), stepBtn = (t, d, l) => { const b = el("button", "step", t); b.type = "button"; b.setAttribute("aria-label", l); b.onclick = () => { set(I("algo"), (val[I("algo")] + d + ALGOS.length) % ALGOS.length); gestureEnd(); }; return b; };
buildMain(); $("#fm").append(el("h2", "", "FM core // Matrix"), row(stepBtn("‹", -1, "Algorithme précédent"), algo, stepBtn("›", 1, "Algorithme suivant"), knob(I("fm"), "FM amount", { mod: true }), knob(I("fm_out"), "Level")), map());
  for (let k = 0; k < OPS; k++) { cards.push(operatorCard(k)); editors.push(operatorEditor(k)); } $("#ops").append(...cards); $("#edit").append(...editors);
  const K = (n, l, x) => knob(I(n), l, x), C = (n, l) => choice(I(n), l);
  $("#tone").append(
    panel("shape", "Shape", row(K("fold"), K("drive"))),
    panel("filter", "Filter", row(C("flt_type", "Type"), K("flt_cut"), K("flt_res"), K("flt_env"), K("flt_key")), row(envelope(["flt_a", "flt_d", "flt_s", "flt_r"].map(I), "Enveloppe du filtre"), K("flt_a", null, { small: true }), K("flt_d", null, { small: true }), K("flt_s", null, { small: true }), K("flt_r", null, { small: true }))),
    panel("pitch", "Pitch", row(K("pitch_env"), K("pitch_dec", "Time"))),
    panel("subn", "Sub and noise", row(K("sub"), C("sub_wave", "Sub wave"), C("sub_oct", "Octave")), row(K("noise"), K("noise_col", "Colour"))),
    panel("voice", "Voice", row(C("play", "Mode"), C("voices", "Voices"), C("bend", "Bend"), K("glide")), row(K("vel_amp", "Vel > vol"), K("vel_fm", "Vel > FM"), K("wheel_fm", "Mod > FM"), K("touch_cut", "Touch > cut"))));
  buildSample(); const list = $("#list"); const item = (t, k, c) => { const b = el("button", "", t); b.type = "button"; if (c) b.append(el("span", "", c)); b.onclick = () => { choose(k); list.hidden = true; if (riffOn) riff(true); }; return b; }; list.append(item("Init", -1, "Neutral"), ...PRESETS.map((p, k) => item(p.name, k, p.category)));
  const open = (yes) => { fit(); list.hidden = !yes; $("#preset").setAttribute("aria-expanded", yes); }; $("#preset").onclick = () => open(list.hidden); addEventListener("pointerdown", (e) => { if (!e.target.closest("#presets")) open(false); }); addEventListener("keydown", (e) => { if (e.key === "Escape") open(false); });
  const move = (d) => { const k = PRESETS.findIndex((p) => p.name === name); choose(((k + 1 + d + PRESETS.length + 1) % (PRESETS.length + 1)) - 1); if (riffOn) riff(true); }; $("#prev").onclick = () => move(-1); $("#next").onclick = () => move(1); $("#init").onclick = () => choose(-1); $("#panic").onclick = () => { post({ t: "panic" }); if (riffOn) { riffOn = false; $("#riff").setAttribute("aria-pressed", false); } };
  $("#riff").hidden = !!native; $("#riff").onclick = () => riff(!riffOn); document.querySelectorAll("#tabs button").forEach((b) => (b.onclick = () => { document.body.dataset.tab = b.dataset.tab; document.querySelectorAll("#tabs button").forEach((x) => x.setAttribute("aria-selected", x === b)); $("main").scrollTo(0, 0); }));
  $("#cards").append(...[...list.children].map((b, k) => { const c = b.cloneNode(true); c.onclick = () => { b.onclick(); }; return c; })); buildCategories(); fit(); addEventListener("resize", fit);
  bindKeyboard(); keyboard(); let kw = 0; const ro = new ResizeObserver(() => { const w = $("#keys").clientWidth; if (Math.abs(w - kw) > 4) { kw = w; keyboard(); } }); ro.observe($("#keys")); select(0); title(); requestAnimationFrame(frame);
}
let riffOn = false;
function riff(on) {
  riffOn = on; $("#riff").setAttribute("aria-pressed", on); if (on) start(); const c = PRESETS.find((p) => p.name === name)?.category, slow = c === "Texture", r = c === "Psy Bass" ? 29 : 41;
  const cut = val[id.smp_on] && val[id.smp_mode] === 1 && smp.frames, q = (k) => val[id.smp_root] + (k % smp.slices.length);
  const notes = cut ? [[q(0), 1, 1.8], 0, [q(2), 0.9, 0.5], [q(2), 0.7, 0.5], [q(4), 1, 0.9], [q(1), 0.8, 0.9], [q(6), 0.9, 1.6], 0, [q(3), 1, 0.4], [q(3), 0.8, 0.4], [q(3), 0.7, 0.4], [q(5), 0.9, 0.9], [q(0), 1, 0.9], [q(7), 0.9, 1.7], 0, [q(4), 0.8, 0.5]] : slow ? [[r, 0.8, 14], 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, [r + 3, 0.8, 14], 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] : c === "Psy Bass" ? [0, [r, 0.9, 0.7], [r, 0.9, 0.7], [r, 0.9, 0.7]] : [[r, 1, 0.6], [r, 0.6, 0.4], [r + 12, 0.9, 0.5], 0, [r + 3, 0.8, 0.6], [r, 0.6, 0.4], 0, [r + 7, 0.9, 0.9], [r, 1, 0.6], [r + 24, 0.7, 0.3], [r + 12, 0.8, 0.4], [r + 1, 0.9, 0.6], 0, [r + 10, 0.8, 0.5], [r + 12, 0.7, 0.3], [r + 15, 1, 0.8]]; post({ t: "riff", bpm: 190, notes: on ? notes : null });
}
function boot(d) { P = d.params; ALGOS = d.algos; PRESETS = d.presets; build(); }
if (native) {
  native.addEventListener("host", (m) => { if (m.t === "init") { if (!P.length) boot(JSON.parse(m.table)); if (m.rate) nativeRate = m.rate; loadAll(m.state, m.name, m.dirty, false); } else if (m.t === "sample") gotSample(m); else if (m.t === "peaks") gotPeaks(m); else if (m.t === "error") notice(m.text); else if (m.t === "changes") { for (let k = 0; k < m.list.length; k += 2) set(m.list[k], m.list[k + 1], true); if (!dirty) { dirty = true; title(); } } });
  native.addEventListener("snap", (m) => { const s = atob(m.d), b = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i); display = new Float32Array(b.buffer); });
  addEventListener("pointerup", (e) => { if (!/INPUT|SELECT|OPTION/.test(e.target.tagName)) native.emitEvent("msg", { t: "focus" }); }); native.emitEvent("msg", { t: "ready" });
} else {
  boot(JSON.parse($("#table").textContent)); try { const k = JSON.parse(localStorage.getItem("vortex")); if (k?.o) loadAll(P.map((p, i) => { const v = k.o[p.id]; return isFinite(v) ? clamp(v, p.min, p.max) : p.def; }), k.name, k.dirty, false); else choose(0); if (val[id.smp_on]) { loadDemo(); if (k?.sample && k.sample !== "Demo") notice(`« ${k.sample} » n'est pas gardé par le navigateur : recharge-le. Le sample de démonstration le remplace.`); } } catch { choose(0); }
  document.addEventListener("visibilitychange", () => { if (document.hidden) { post({ t: "alloff" }); if (riffOn) riff(false); } });
}
