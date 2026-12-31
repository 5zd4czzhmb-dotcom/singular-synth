// Shred: one held note, cut at random, while its filter, its FM and its bands move. The engine cuts; this page shows what it played and turns its settings.
const SHRED_AT = 38, SHRED_LENGTHS = [3, 4, 5, 6, 7, 8, 9, 11, 12, 13, 16], SHRED_TAKES = ["shred_cut_take", "shred_filter_take", "shred_fm_take", "shred_bands_take"];
const shredOn = () => val[id.shred_on] > 0, loudness = new Float32Array(192);
let shredSeen = "", shredNumber = -1, heard = [], heardAt = -1, loudAt = -1;

// ---------------------------------------------------------------- the curves, the same as Shred.h: everything follows from the number of the passage
const scatter = (x) => { x ^= x >>> 16; x = Math.imul(x, 0x7feb352d); x ^= x >>> 15; x = Math.imul(x, 0x846ca68b); return (x ^ (x >>> 16)) >>> 0; };
const luck = (key, salt, i) => (scatter((Math.imul(key, 2654435761) + scatter((Math.imul(salt, 7919) + Math.imul(i, 104729) + 1) >>> 0)) >>> 0) >>> 8) / 16777216;
function shredCurve(n, shape, key, at, down) {
  const x = at - Math.floor(at / n) * n, starts = (i) => i === 0 || luck(key, 1, i) > 0.38, target = (i) => { const size = 0.3 + 0.7 * luck(key, 2, i); return luck(key, 3, i) < down ? -size : size; };
  let a = Math.min(Math.floor(x), n - 1), b = a + 1; while (!starts(a)) a--; while (b < n && !starts(b)) b++; const u = clamp((x - a) / (b - a), 0, 1), v = target(a); if (shape === 0) { const r = luck(key, 4, a); shape = r < 0.3 ? 2 : r < 0.55 ? 3 : r < 0.75 ? 4 : r < 0.9 ? 5 : 1; }
  return shape === 2 ? v + (target(b % n) - v) * u * u * (3 - 2 * u) : shape === 3 ? v * (1 - u) * (1 - u) : shape === 4 ? v * u * u : shape === 5 ? v * Math.sin(Math.PI * u) : v;
}
/** Filter under zero: closed from above. Over zero: raised from below. FM: less or more. `at` in sixteenths since the start of the passage. */
const shredMove = (what, number, at) => { const V = (n) => val[id[`shred_${what}${n}`]], tone = what === "filter", v = shredCurve(SHRED_LENGTHS[V("_len")], V("_shape"), (number * 31 + (tone ? 1000 : 3000) + V("_take") * 977) >>> 0, at, tone ? 0.7 : 0.35); return V("") * val[id.shred_move] * (!tone && v < 0 ? 0.5 * v : v); };

// ---------------------------------------------------------------- what the buttons do
function shredSet(list) { for (const [n, v] of list) set(id[n], v); gestureEnd(); }
function shred(on) { shredSet([["shred_on", on ? 1 : 0]]); if (riffOn) riff(true); }
const anyTake = () => Math.floor(Math.random() * 100);
/** other cuts and other movements, at once */
function shredNew() { shredSet(SHRED_TAKES.map((n) => [n, anyTake()])); }
function shredKeep() { shredSet(val[id.shred_keep] ? [["shred_keep", 0]] : [...(shredNumber >= 0 ? [["shred_number", shredNumber]] : []), ["shred_keep", 1]]); }
/** the passage heard before this one, and it stays */
function shredBack() { if (heardAt < 1) return; const v = heard[--heardAt]; shredSet([["shred_number", v[0]], ["shred_keep", 1], ...SHRED_TAKES.map((n, k) => [n, v[k + 1]])]); shredButtons(); }
const shredButtons = () => document.querySelectorAll(".shred-back").forEach((b) => (b.disabled = heardAt < 1));
/** called for each picture of the sound */
function followShred(d, m) {
  const place = d[SHRED_AT]; if (!(place >= 0) || !d[SHRED_AT + 4] || !(m > 0 || d[2])) { loudAt = -1; return; } shredNumber = d[SHRED_AT + 1]; const now = [shredNumber, ...SHRED_TAKES.map((n) => val[id[n]])], key = now.join();
  if (key !== shredSeen) { shredSeen = key; if (heard[heardAt]?.join() !== key) { heard.length = heardAt + 1; heard.push(now); if (heard.length > 60) heard.shift(); heardAt = heard.length - 1; } shredButtons(); }
  const k = Math.min(191, Math.floor(place * 192)); if (loudAt > k) loudAt = -1; for (let j = Math.max(loudAt < 0 ? k : loudAt + 1, 0); j <= k; j++) loudness[j] = m; loudAt = k;
}

// ---------------------------------------------------------------- the picture of a passage
function drawShred(tab) { if (tab === "mutation") paintShred($("#shred-map"), true); else if (tab === "main") paintShred($("#strip-shred canvas"), false); }
function paintShred(c, full) {
  const [g, w, h] = sheet(c), d = display; if (!w) return; const count = d ? d[SHRED_AT + 4] : 0, low = full ? Math.round(h * 0.42) : 0, tall = h - low - (full ? 6 : 0); g.textAlign = "center";
  if (!count) { g.fillStyle = "#8f8a7f"; g.fillText(full ? "Hold one note: it is cut here, and its frequencies move" : "Hold one note", w / 2, h / 2 + 4); g.textAlign = "left"; return; }
  const bars = 1 << val[id.shred_bars], cells = Array.from({ length: count }, (_, i) => { const x = Math.round(d[SHRED_AT + 5 + i]), k = Math.floor(x / 512); return { tick: x % 512, act: k % 16, band: Math.floor(k / 16) % 8, gate: Math.floor(k / 128) % 128, pitch: k >= 16384 }; }), last = cells[count - 1].tick, total = last < 96 ? 96 : last < 192 ? 192 : 384, place = d[SHRED_AT], live = loudAt >= 0;
  cells.forEach((s, i) => {
    const x = (s.tick * w) / total, cw = ((i + 1 < count ? cells[i + 1].tick : total) * w) / total - x, here = live && place * w >= x && place * w < x + cw, ink = INK[s.act]; g.fillStyle = here ? "#38342d" : Math.floor(s.tick / 24) % 2 ? "#141312" : "#1b1a18"; g.fillRect(x + 0.5, 0, cw - 1, tall);
    if (s.act) { g.fillStyle = ink; g.globalAlpha = 0.24; g.fillRect(x + 0.5, 0, cw - 1, tall); g.globalAlpha = 1; g.fillRect(x + 0.5, 0, cw - 1, 3); const size = Math.min(1.15, (cw - 4) / 22); if (size > 0.3) { g.save(); g.translate(x + cw / 2 - 11 * size, full ? 12 : 6); g.scale(size, size); g.strokeStyle = here ? "#fff6e2" : ink; g.lineWidth = 1.8; g.stroke(shapes[s.act]); g.restore(); } }
    g.fillStyle = s.act ? ink : "#8f8a7f"; const mid = tall * 0.64, room = tall * 0.3; for (let j = Math.ceil((s.tick * 192) / total); j < 192 && (j * w) / 192 < x + cw - 1; j++) { const v = Math.min(1, loudness[j] * 1.25); if (v > 0.004) { g.globalAlpha = here ? 1 : 0.6; g.fillRect((j * w) / 192, mid - v * room, Math.max(0.7, (w / 192) * 0.7), Math.max(1, 2 * v * room)); } } g.globalAlpha = 1;
    if (s.gate < 100) { const at = x + (cw * s.gate) / 100; g.fillStyle = "#070706c0"; g.fillRect(at, 3, x + cw - at - 0.5, tall - 3); }
    if (full && s.pitch) { g.fillStyle = "#cfc6b2"; g.beginPath(); g.moveTo(x + cw / 2, tall - 15); g.lineTo(x + cw / 2 + 5, tall - 7); g.lineTo(x + cw / 2 - 5, tall - 7); g.fill(); }
    if (full && s.band) for (let j = 0; j < 3; j++) { g.fillStyle = (MASKS[s.band] >> (2 - j)) & 1 ? "#efe4cc" : "#3a372f"; g.fillRect(x + 4, 10 + j * 5, Math.min(9, cw - 6), 3); }
  });
  const top = full ? tall + 6 : 4, H = full ? low : tall - 8, y = (v) => top + H * (0.5 - 0.48 * v); if (full) { g.fillStyle = "#11100f"; g.fillRect(0, top, w, H); } g.fillStyle = "#57503f"; for (let k = 1; k < total / 24; k++) g.fillRect(Math.round((k * 24 * w) / total), full ? 0 : tall * 0.8, 1, k % 4 ? (full ? 0 : tall * 0.2) : h); if (full) g.fillRect(0, Math.round(y(0)), w, 1);
  const number = d[SHRED_AT + 1], steps16 = total / 6; for (const [what, ink] of [["fm", "#b49ad6"], ["filter", "#f0bd84"]]) { g.beginPath(); for (let px = 0; px <= w; px += 1.5) { const v = shredMove(what, number, Math.min((px / w) * steps16, steps16 - 1e-4)); px ? g.lineTo(px, y(v)) : g.moveTo(px, y(v)); } g.strokeStyle = ink; g.lineWidth = full ? 2 : 1.4; g.globalAlpha = full ? 1 : 0.85; g.stroke(); g.globalAlpha = 1; }
  if (full) { g.textAlign = "left"; g.fillStyle = "#f0bd84"; g.fillText("Filter", 8, top + 15); g.fillStyle = "#b49ad6"; g.fillText("FM", 52, top + 15); g.textAlign = "right"; g.fillStyle = "#8f8a7f"; g.fillText(`Passage ${number + 1}, ${total / 96} bar${total > 96 ? "s" : ""}${1 << val[id.shred_bars] === total / 96 ? "" : `, then ${bars}`}`, w - 8, top + 15); }
  if (live) { g.fillStyle = "#fff6e2"; g.fillRect(place * w, 0, 1.5, h); } g.textAlign = "left";
}

// ---------------------------------------------------------------- the controls: two knobs under the main page, the rest on the Mutation page
function shredButton(name) { const b = press("Shred", "Tiens une seule note : elle est découpée au hasard et ses fréquences bougent", () => shred(!shredOn()), name); const draw = () => { b.setAttribute("aria-pressed", shredOn()); document.body.classList.toggle("shreds", shredOn()); }; watchers[id.shred_on].push(draw); draw(); return b; }
function shredTools(short) {
  const keepIt = press("Keep", "Garde ce passage : il se répète tel quel, et reste dans le projet", shredKeep), draw = () => keepIt.setAttribute("aria-pressed", val[id.shred_keep] > 0); watchers[id.shred_keep].push(draw); draw(); keepIt.className = "shred-keep";
  const back = press(short ? "‹" : "‹ Previous", "Revient au passage entendu juste avant, et le garde", shredBack); back.className = "shred-back"; back.setAttribute("aria-label", "Passage précédent"); back.disabled = true; const all = press("New", "D'autres découpes et d'autres mouvements", shredNew); all.className = "shred-new"; const s = [back, all, keepIt]; s.forEach((b) => b.classList.add("for-shred")); return s;
}
function buildShred() {
  const K = (n, l, o) => knob(id[n], l, o), C = (n, l) => choice(id[n], l), again = (n, what) => press("New", what, () => shredSet([[n, anyTake()]]));
  const strip = el("div"), line = $("#strip .bar"); strip.id = "strip-shred"; const map = el("canvas"); map.setAttribute("role", "img"); map.setAttribute("aria-label", "La note découpée : morceaux, filtre et FM"); strip.append(K("shred_cut", "Cut", { small: true, again: true }), K("shred_move", "Freq", { small: true, again: true }), map); $("#strip").append(strip);
  $("#strip-long").after(shredButton("strip-shred-on"), ...shredTools(true)); $("#q-long").after(shredButton("q-shred"), ...shredTools(), Object.assign(C("shred_bars", "Passage"), { className: "choice side for-shred" }));
  const page = el("div"), big = el("canvas"), lanes = el("div", "shred-lanes"), group = (title, ...kids) => { const s = el("section"); s.append(el("h2", "", title), row(...kids)); return s; }; page.id = "shred"; big.id = "shred-map"; big.setAttribute("role", "img"); big.setAttribute("aria-label", "La note découpée : en haut les morceaux, en bas le filtre et la FM");
  lanes.append(group("Cut", K("shred_cut", "Cut"), K("shred_notes", "Notes"), again("shred_cut_take", "D'autres découpes, sans toucher aux mouvements")), group("Frequencies", K("shred_move", "Move")), ...[["filter", "Filter", "D'autres mouvements de filtre"], ["fm", "FM", "D'autres mouvements de FM"], ["bands", "Bands", "D'autres morceaux coupés par bande"]].map(([n, t, what]) => group(t, K("shred_" + n, "Amount"), C(`shred_${n}_len`, "Length"), ...(n === "bands" ? [] : [C(`shred_${n}_shape`, "Curve")]), again(`shred_${n}_take`, what))));
  page.append(big, lanes); $("#q-steps").after(page);
}
