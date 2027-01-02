// The assistants of the web version: the same engine in a thread of its own, so that the page and the sound go on while it listens. Where a browser refuses that, the page runs these functions itself.
function analystOf(module) { const imports = {}; for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ||= {})[i.name] = () => 0; const x = new WebAssembly.Instance(module, imports).exports; x._initialize?.(); x.kb_only?.(/*LANE*/-1); return x; }
function analyseWith(x, m) {
  const list = (d) => { new Float32Array(x.memory.buffer, x.kb_incoming(d.length), d.length).set(d); return d.length; }, text = (at) => { const mem = new Uint8Array(x.memory.buffer); let end = at; while (mem[end]) end++; let s = ""; for (let i = at; i < end; i += 8192) s += String.fromCharCode(...mem.subarray(i, Math.min(end, i + 8192))); return s; };
  if (m.t === "sample") return void x.kb_sample(m.slot, list(m.data), m.rate);
  x.kb_scene(list(m.scene)); x.kb_pattern(0, list(m.loop)); new Float32Array(x.memory.buffer, x.kb_state(), m.state.length).set(m.state);
  if (m.t === "hear") return text(x.kb_hear(m.bpm, m.style)); if (m.t === "smart") return text(x.kb_smart(m.bpm, m.style));
  if (m.t === "make") { list(m.wish); return text(x.kb_make(m.bpm, m.style)); }
  if (m.t === "scores") { const flat = []; for (const s of m.sounds) flat.push(s.length / 2, ...s); const n = list(flat), at = x.kb_scores(m.bpm, m.style, m.kicks ? 1 : 0, n), d = new Float32Array(x.memory.buffer, at, 7 * m.sounds.length); return m.sounds.map((_, k) => Array.from(d.slice(7 * k, 7 * k + 7))); }
}
if (typeof document === "undefined") { let x; onmessage = ({ data: m }) => { if (m.bytes) { x = analystOf(new WebAssembly.Module(m.bytes)); return; } const data = analyseWith(x, m); if (m.serial) postMessage({ t: m.t, serial: m.serial, data }); }; }
