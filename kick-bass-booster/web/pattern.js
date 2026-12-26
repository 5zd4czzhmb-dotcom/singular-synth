// The loop: what is drawn on Main, and edited on the Pattern page. Times in ticks, 960 to a beat. Notes never change in place: an edit makes new ones, so Undo only keeps the old list.
const BEAT = 960, BAR = 3840, KICK = 0, BASS = 1, GRIDS = [["1/8", 480], ["1/16", 240], ["1/32", 120], ["1/8 T", 320], ["1/16 T", 160]], BARS = [1, 2, 4, 8, 16];
/** What `g_groove` stands for, one beat: [start, length, velocity] of each bass. The same as Pattern::basic in the engine. */
const TYPES = [[], [[480, 480, 1]], [[240, 240, .9], [480, 240, .9], [720, 240, 1]], [[480, 240, .9], [720, 240, 1]], [[320, 320, .9], [640, 320, 1]]];
let loop = null, chosen = new Set(), anchor = null, scope = "note", cut = 240, viewBar = 0, clipboard = null, hold = null;

const note = (lane, at, length, velocity = 1, pitch = 0, chance = 1) => ({ lane, at, length, velocity, pitch, chance });
const inOrder = (a, b) => a.at - b.at || a.lane - b.lane;
function basicLoop(type, bars) { const notes = []; for (let q = 0; type && q < bars * 4; q++) { notes.push(note(KICK, q * BEAT, 240)); for (const [at, length, velocity] of TYPES[type]) notes.push(note(BASS, q * BEAT + at, length, velocity)); } return { bars, notes }; }
const plain = [0, 1, 2, 3, 4].map((t) => basicLoop(t, 1));
const current = () => get("g_groove") === 0 ? plain[0] : loop || plain[get("g_groove")];
const flat = (p) => p ? [p.bars, ...p.notes.flatMap((n) => [n.lane, n.at, n.length, n.velocity, n.pitch, n.chance])] : [];
function unflat(d) { if (!d || d.length < 1) return null; const p = { bars: d[0], notes: [] }; for (let i = 1; i + 5 < d.length; i += 6) p.notes.push(note(...d.slice(i, i + 6))); return p; }
/** Two notes of one lane cannot start together: the one that was just placed stays. */
function setLoop(p, tell = true) {
  if (p) { const at = new Map(); for (const n of [...p.notes].sort((a, b) => chosen.has(a) - chosen.has(b))) at.set(n.lane * 1e6 + n.at, n); p = { bars: p.bars, notes: [...at.values()].sort(inOrder).slice(0, 2048) }; }
  loop = p; const all = new Set(current().notes); chosen = new Set([...chosen].filter((n) => all.has(n))); if (!all.has(anchor)) anchor = [...chosen][0] || null; viewBar = Math.min(viewBar, current().bars - 1);
  if (tell) post({ t: "pattern", data: flat(p) }); drawn = ""; showPattern();
}
function applyType(type) { const bars = current().bars; set(index.g_groove, type); chosen.clear(); setLoop(bars === 1 || !type ? null : basicLoop(type, bars)); if (type) cut = type === 4 ? 320 : 240; showPattern(); }
/** From here on the loop is the player's own: written out, note by note. */
function own() { if (!get("g_groove")) { set(index.g_groove, 2); loop = { bars: 1, notes: [] }; } if (!loop) { const old = current(); loop = { bars: old.bars, notes: old.notes }; } return loop; }

// ---------------------------------------------------------------- choosing notes, and changing the chosen ones
function choose(n, how = scope) {
  anchor = n; chosen.clear(); if (n) for (const o of current().notes) if (o === n || o.lane === n.lane && (how === "beat" && o.at % BEAT === n.at % BEAT || how === "bar" && Math.floor(o.at / BAR) === Math.floor(n.at / BAR) || how === "loop")) chosen.add(o);
  drawn = ""; showPattern();
}
function change(make, from = own().notes, which = chosen, first = anchor) {
  const next = new Set(), end = own().bars * BAR; let lead = null;
  const notes = from.map((n) => { if (!which.has(n)) return n; const m = make({ ...n }); m.at = ((Math.round(m.at) % end) + end) % end; m.length = Math.min(end, Math.max(20, Math.round(m.length))); next.add(m); if (n === first) lead = m; return m; });
  chosen = next; anchor = lead || [...next][0] || null; setLoop({ bars: loop.bars, notes });
}
function removeChosen() { if (!chosen.size) return; remember(); const gone = chosen; own(); chosen = new Set(); setLoop({ bars: loop.bars, notes: loop.notes.filter((n) => !gone.has(n)) }); }
function setBars(bars) {
  remember(); const p = own(), notes = []; for (let b = 0; b < bars; b += p.bars) for (const n of p.notes) if (n.at + b * BAR < bars * BAR) notes.push({ ...n, at: n.at + b * BAR }); chosen.clear(); setLoop({ bars, notes });
}
const inBar = (n) => Math.floor(n.at / BAR) === viewBar;
const tools = {
  copy() { clipboard = current().notes.filter(inBar).map((n) => ({ ...n, at: n.at % BAR })); say(`Bar ${viewBar + 1} copied`); },
  paste() { if (!clipboard) return say("Copy a bar first"); remember(); const p = own(); chosen.clear(); setLoop({ bars: p.bars, notes: [...p.notes.filter((n) => !inBar(n)), ...clipboard.map((n) => ({ ...n, at: n.at + viewBar * BAR }))] }); },
  clear() { remember(); const p = own(); chosen.clear(); setLoop({ bars: p.bars, notes: p.notes.filter((n) => !inBar(n)) }); },
  double() { const b = current().bars; if (b === 16) return say("16 bars is the longest loop"); setBars(b * 2); },
  /** Varies the basses of this bar a little: strength, a missing note, a short repeat, an octave. The kicks and the note on the last step stay. */
  vary() {
    remember(); const p = own(), notes = []; chosen.clear();
    for (const n of p.notes) {
      if (!inBar(n) || n.lane === KICK) { notes.push(n); continue; } const r = Math.random(), last = n.at % BAR >= BAR - 320;
      if (r < .1 && !last) continue; const m = { ...n, velocity: Math.min(1, Math.max(.55, n.velocity + (Math.random() - .5) * .3)) };
      if (r > .9) m.pitch = n.pitch + 12; else if (r > .82 && n.length >= 160) { m.length = n.length / 2; notes.push({ ...m, at: n.at + n.length / 2, velocity: m.velocity * .8 }); } notes.push(m);
    } setLoop({ bars: p.bars, notes });
  },
  remove: removeChosen
};

// ---------------------------------------------------------------- knobs of the chosen notes
const FIELDS_OF_NOTE = [
  { id: "at", name: "Place", unit: "sixteenth", min: 0, max: BEAT - 20, def: 0, curve: 0, step: 20 }, { id: "length", name: "Length", unit: "sixteenth", min: 40, max: 3840, def: 240, curve: 1, step: 20 },
  { id: "velocity", name: "Velocity", unit: "%", min: .05, max: 1, def: 1, curve: 0 }, { id: "pitch", name: "Pitch", unit: "semitones", min: -24, max: 24, def: 0, curve: 2 }, { id: "chance", name: "Chance", unit: "%", min: 0, max: 1, def: 1, curve: 0 }];
class NoteKnob extends Knob {
  info() { return this.i; }
  read() { const p = this.i, v = anchor ? anchor[p.id] : p.def; return p.id === "at" ? v % BEAT : v; }
  /** All the chosen notes move by as much as the first one, so that their differences stay. */
  write(v) {
    const p = this.i; if (!anchor) return; if (p.step) v = Math.round(v / p.step) * p.step; const by = v - this.read(), times = v / Math.max(1e-6, this.read()); if (!by) return;
    change((n) => { if (p.id === "at") n.at += by; else if (p.id === "length") n.length *= times; else n[p.id] = Math.min(p.max, Math.max(p.min, n[p.id] + by)); return n; }); this.show();
  }
}
let noteKnobs = [];
function buildPattern() {
  const seg = (where, list, use) => list.forEach(([name, v]) => { const b = document.createElement("button"); b.type = "button"; b.textContent = name; b.dataset.v = v; b.onclick = () => use(v); $(where).append(b); });
  seg("#ptype", [["Single", 1], ["Double", 3], ["Triplet", 4], ["Rolling", 2]], (v) => { remember(); applyType(v); endEdit(); }); seg("#pbars", BARS.map((b) => [b, b]), setBars); seg("#pgrid", GRIDS, (v) => { cut = v; showPattern(); drawn = ""; });
  seg("#pscope", [["This note", "note"], ["Every beat", "beat"], ["Bar", "bar"], ["Loop", "loop"]], (v) => { scope = v; if (anchor) choose(anchor); showPattern(); });
  for (const f of FIELDS_OF_NOTE) { const k = new NoteKnob(f, true, f.name); noteKnobs.push(k); $("#pnote").append(k.e); }
  for (const b of $$("[data-tool]")) b.onclick = tools[b.dataset.tool]; for (const b of $$("[data-export]")) b.onclick = () => exportLoop(b.dataset.export);
  const strip = $('[data-draw="strip"]'); strip.addEventListener("pointerdown", (e) => { const r = strip.getBoundingClientRect(); viewBar = Math.min(current().bars - 1, Math.max(0, Math.floor((e.clientX - r.left) / r.width * current().bars))); drawn = ""; showPattern(); });
  const c = $('[data-draw="editor"]'); c.addEventListener("pointerdown", grab); c.addEventListener("pointermove", drag); c.addEventListener("pointerup", release); c.addEventListener("pointercancel", () => { hold = null; drawn = ""; });
  c.addEventListener("dblclick", (e) => { const h = under(e); if (h.note) { choose(h.note, "note"); removeChosen(); } }); c.addEventListener("keydown", (e) => {
    if (e.key === "Delete" || e.key === "Backspace") { e.preventDefault(); removeChosen(); } else if (/^Arrow/.test(e.key) && anchor) { e.preventDefault(); remember(); const by = { ArrowLeft: -cut, ArrowRight: cut }[e.key]; change((n) => { if (by) n.at += by; else if (n.lane === BASS) n.pitch = Math.min(24, Math.max(-24, n.pitch + (e.key === "ArrowUp" ? 1 : -1))); return n; }); } });
}
function showPattern() {
  if (!noteKnobs.length) return; const p = current(), type = get("g_groove"); for (const [where, v] of [["#ptype", type], ["#pbars", p.bars], ["#pgrid", cut], ["#pscope", scope]]) for (const b of $$(`${where} button`)) b.setAttribute("aria-pressed", b.dataset.v === String(v));
  for (const k of noteKnobs) { k.show(); k.e.classList.toggle("off", !anchor || k.i.id === "pitch" && anchor.lane === KICK); } const n = chosen.size;
  $("#pinfo").textContent = !n ? "Tap an empty step to add a note, or a note to change it." : `${n} ${anchor.lane === KICK ? "kick" : "bass"}${n > 1 ? "s" : ""} chosen. Drag to move, pull the right end to stretch.`; $("[data-tool=remove]").disabled = !n;
  $("#pbar").textContent = `BAR ${viewBar + 1} OF ${p.bars}`;
}

// ---------------------------------------------------------------- fingers and mouse on the editor
const SIDE = 54; let view = { from: 0, long: BAR, w: 1, h: 1, top: 1 };
function under(e) {
  const c = e.currentTarget, r = c.getBoundingClientRect(), k = r.width / c.clientWidth || 1, x = (e.clientX - r.left) / k, y = (e.clientY - r.top) / k, per = view.long / (view.w - SIDE), lane = y < view.top ? KICK : BASS, tick = view.from + (x - SIDE) * per;
  let hit = null, end = false; for (const n of current().notes) { if (n.lane !== lane) continue; const long = Math.max(n.lane === KICK ? 200 : n.length, 14 * per); if (tick >= n.at && tick < n.at + long) { hit = n; end = n.lane === BASS && tick > n.at + long - Math.min(long * .3, 12 * per); } } return { x, y, tick, lane, note: hit, end };
}
function grab(e) {
  if (e.button) return; const h = under(e); if (h.x < SIDE) return; e.currentTarget.setPointerCapture(e.pointerId); e.currentTarget.focus({ preventScroll: true });
  if (h.note && !chosen.has(h.note)) choose(h.note); else if (h.note) anchor = h.note; hold = { ...h, start: h.tick, x0: h.x, moved: false, notes: null, box: null };
}
function drag(e) {
  if (!hold) return; const h = under(e); if (!hold.moved && Math.abs(h.x - hold.x0) < 6) return;
  if (!hold.moved) { hold.moved = true; if (hold.note) { remember(); own(); hold.notes = loop.notes; hold.chosen = new Set(chosen); hold.first = anchor; } }
  if (!hold.note) { hold.box = [Math.min(hold.start, h.tick), Math.max(hold.start, h.tick)]; anchor = null; chosen.clear(); for (const n of current().notes) if (n.lane === hold.lane && n.at + 60 >= hold.box[0] && n.at < hold.box[1]) chosen.add(n); anchor = [...chosen][0] || null; drawn = ""; return showPattern(); }
  const snap = Math.min(cut, 240), by = hold.end ? h.tick - hold.start : Math.round((hold.first.at + h.tick - hold.start) / cut) * cut - hold.first.at; if (by === hold.by) return; hold.by = by;
  change((n) => { if (hold.end) n.length = Math.max(snap / 2, Math.round((n.length + by) / (snap / 2)) * (snap / 2)); else n.at += by; return n; }, hold.notes, hold.chosen, hold.first);
}
function release() {
  if (!hold) return; const h = hold; hold = null; drawn = ""; if (h.moved || h.note) return;
  if (chosen.size && h.lane !== undefined && !h.note && document.body.classList.contains("phone") && chosen.size > 1) return choose(null);                       // on a phone, a tap beside a group lets it go
  remember(); const p = own(), at = Math.max(0, Math.floor(h.tick / cut) * cut); if (at >= p.bars * BAR) return; const n = note(h.lane, at, h.lane === KICK ? 240 : cut); anchor = n; chosen = new Set([n]); setLoop({ bars: p.bars, notes: [...p.notes, n] });
}

// ---------------------------------------------------------------- pictures
const steps = (p) => p.notes.some((n) => n.at % 240 && n.at % 160 === 0) || !p.notes.length && cut % 240 && cut !== 120 ? 3 : 4;
function drawLanes(c, p, from, long, big) {
  const s = surface(c); if (!s) return; const [g, w, h] = s, left = big ? SIDE : 58, W = w - left, top = Math.round(h * (big ? .34 : .38)), per = big ? BEAT / cut : steps(p), x = (t) => left + W * (t - from) / long, deep = h - top - 12, wide = W * BEAT / per / long - (big ? 4 : 5), total = p.bars * BAR; if (big) view = { from, long, w, h, top };
  g.font = `600 ${big ? 14 : 15}px Saira`; g.textBaseline = "middle"; g.fillStyle = BONE; g.fillText("KICK", 0, top / 2); g.fillStyle = HOT; g.fillText("BASS", 0, top + 12 + deep / 2);
  for (let q = 0; q < long / BEAT; q++) {
    g.strokeStyle = (from / BEAT + q) % 4 ? "#3d3435" : "#8a6f6c"; g.lineWidth = 1; g.beginPath(); g.moveTo(x(from + q * BEAT), 0); g.lineTo(x(from + q * BEAT), h); g.stroke();
    for (let k = 0; k < per; k++) { const at = x(from + (q + k / per) * BEAT) + 3; cell(g, at, 3, wide, top - 6, "#3a1318"); cell(g, at, top + 10, wide, deep, "#3a1318"); }
  }
  g.save(); g.beginPath(); g.rect(left, 0, W, h); g.clip();
  for (let turn = Math.floor(from / total) * total; turn < from + long; turn += total) for (const n of p.notes) {
    const at = turn + n.at; if (at + n.length <= from || at >= from + long) continue; const on = big && chosen.has(n); g.globalAlpha = .35 + .65 * n.chance;
    if (n.lane === KICK) { const tall = (top - 6) * (.35 + .65 * n.velocity); cell(g, x(at) + 3, top - 3 - tall, big ? Math.max(10, Math.min(wide, W * 240 / long - 4)) : Math.max(4, Math.min(wide, W * 240 / long - 5)), tall, on ? "#fff" : "#f3ead9", on ? "#fff" : "#eadfcb66"); continue; }
    const tall = deep * (.3 + .7 * n.velocity), size = Math.max(big ? 10 : 4, W * n.length * get("g_gate") / long - 4), shade = g.createLinearGradient(0, h - 2 - tall, 0, h); shade.addColorStop(0, on ? "#ffb0a8" : "#f06a68"); shade.addColorStop(1, on ? "#f0545a" : "#c02f38"); cell(g, x(at) + 3, top + 10 + deep - tall, size, tall, shade, on ? "#ff8a80" : "#e0353f55");
    if (big && n.pitch) { g.globalAlpha = 1; g.fillStyle = "#fff"; g.font = "600 13px Saira"; g.fillText((n.pitch > 0 ? "+" : "") + n.pitch, x(at) + 8, h - 18); }
  }
  g.globalAlpha = 1; if (big && hold?.box) { g.fillStyle = "#ffffff22"; const [a, b] = hold.box; g.fillRect(x(a), hold.lane === KICK ? 0 : top + 6, x(b) - x(a), hold.lane === KICK ? top : h - top); }
  if (meters[4] >= 0) { const len = big ? total : Math.max(total, long), t = ((meters[4] * BEAT) % len + len) % len; if (t >= from && t < from + long) { g.fillStyle = "#fff"; g.shadowColor = "#fff"; g.shadowBlur = 6; g.fillRect(x(t) - 1, 0, 2, h); g.shadowBlur = 0; } } g.restore();
}
const seen = () => document.body.classList.contains("phone") ? 1 : Math.min(2, current().bars);
function drawStrip(c) {
  const s = surface(c); if (!s) return; const [g, w, h] = s, p = current(), each = w / p.bars, x = (t) => t / BAR * each, first = Math.min(viewBar, p.bars - seen());
  for (let b = 0; b < p.bars; b++) cell(g, b * each + 1, 1, each - 2, h - 2, b >= first && b < first + seen() ? "#5a1b20" : "#221416");
  for (const n of p.notes) { g.fillStyle = n.lane === KICK ? BONE : RED; g.fillRect(x(n.at) + 2, n.lane === KICK ? 5 : h * .45, Math.max(1.5, x(Math.min(n.length, 240)) * .7), n.lane === KICK ? h * .3 : h * .42 * n.velocity); }
  if (meters[4] >= 0) { g.fillStyle = "#fff"; g.fillRect(x((meters[4] * BEAT) % (p.bars * BAR)) - 1, 0, 2, h); }
}
const drawPattern = (c) => drawLanes(c, current(), Math.floor(viewBar / 4) * 4 % current().bars * BAR, (document.body.classList.contains("phone") ? 2 : 4) * BAR, false);
function drawEditor() { drawStrip($('[data-draw="strip"]')); const n = seen(); drawLanes($('[data-draw="editor"]'), current(), Math.min(viewBar, current().bars - n) * BAR, n * BAR, true); }

// ---------------------------------------------------------------- export of the browser version: WAV files in one zip. The plugin asks where to save instead.
let exportLoop = () => {};
function wav(L, R, rate) {
  const n = L.length, b = new DataView(new ArrayBuffer(44 + n * 6)), text = (at, s) => [...s].forEach((c, i) => b.setUint8(at + i, c.charCodeAt(0))); text(0, "RIFF"); b.setUint32(4, 36 + n * 6, true); text(8, "WAVEfmt "); b.setUint32(16, 16, true); b.setUint16(20, 1, true); b.setUint16(22, 2, true); b.setUint32(24, rate, true); b.setUint32(28, rate * 6, true); b.setUint16(32, 6, true); b.setUint16(34, 24, true); text(36, "data"); b.setUint32(40, n * 6, true);
  for (let i = 0, at = 44; i < n; i++) for (const c of [L, R]) { const v = Math.round(Math.max(-1, Math.min(1, c[i])) * 8388607); b.setUint8(at++, v & 255); b.setUint8(at++, v >> 8 & 255); b.setUint8(at++, v >> 16 & 255); } return new Uint8Array(b.buffer);
}
const CRC = Uint32Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1; return n >>> 0; });
function zip(files) {
  const parts = [], list = []; let at = 0; const head = (sign, size, name, data, crc, more) => { const b = new DataView(new ArrayBuffer(size)); b.setUint32(0, sign, true); let o = 4; if (more !== undefined) { b.setUint16(o, 20, true); o += 2; } b.setUint16(o, 20, true); b.setUint16(o + 2, 0x800, true); b.setUint16(o + 8, 0x21, true); b.setUint32(o + 10, crc, true); b.setUint32(o + 14, data.length, true); b.setUint32(o + 18, data.length, true); b.setUint16(o + 22, name.length, true); if (more !== undefined) b.setUint32(42, more, true); return new Uint8Array(b.buffer); };
  for (const [title, data] of files) { const name = new TextEncoder().encode(title); let crc = ~0; for (const v of data) crc = CRC[(crc ^ v) & 255] ^ (crc >>> 8); crc = ~crc >>> 0; const h = head(0x04034b50, 30, name, data, crc); parts.push(h, name, data); list.push(head(0x02014b50, 46, name, data, crc, at), name); at += h.length + name.length + data.length; }
  const size = list.reduce((n, p) => n + p.length, 0), end = new DataView(new ArrayBuffer(22)); end.setUint32(0, 0x06054b50, true); end.setUint16(8, files.length, true); end.setUint16(10, files.length, true); end.setUint32(12, size, true); end.setUint32(16, at, true); return new Blob([...parts, ...list, new Uint8Array(end.buffer)], { type: "application/zip" });
}
