// Audio thread of the web version. Loaded as text and turned into a blob: plain JavaScript, no import.
// The page also runs this script: the same class plays there when a browser refuses AudioWorklet.
class KickBassCore {
  constructor(module, rate, post) {
    const imports = {}; for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ||= {})[i.name] = () => 0;
    const x = this.x = new WebAssembly.Instance(module, imports).exports; x._initialize?.(); x.kb_only?.(/*LANE*/-1); x.kb_prepare(rate); this.rate = rate; this.post = post; this.since = 0; this.size = x.kb_meter_count();
  }
  message(m) {
    const x = this.x;
    if (m.t === "p") x.kb_param(m.i, m.v);
    else if (m.t === "load") { new Float32Array(x.memory.buffer, x.kb_state(), x.kb_count()).set(m.state); x.kb_load(); }
    else if (m.t === "sample") { const at = x.kb_incoming(m.data.length); new Float32Array(x.memory.buffer, at, m.data.length).set(m.data); x.kb_sample(m.slot, m.data.length, m.rate); }
    else if (m.t === "pattern") { new Float32Array(x.memory.buffer, x.kb_incoming(m.data.length), m.data.length).set(m.data); x.kb_pattern(m.slot, m.data.length); }
    else if (m.t === "scene") { new Float32Array(x.memory.buffer, x.kb_incoming(m.data.length), m.data.length).set(m.data); x.kb_scene(m.data.length); }
    else if (m.t === "on") x.kb_on(m.n, m.v);
    else if (m.t === "off") x.kb_off(m.n);
    else if (m.t === "tempo") x.kb_tempo(m.bpm);
    else if (m.t === "watch") this.watch = m.on;
    else if (m.t === "play") x.kb_play(m.on ? 1 : 0);
  }
  render(L, R) {
    const n = L.length, x = this.x; x.kb_render(n); const mem = x.memory.buffer; L.set(new Float32Array(mem, x.kb_left(), n)); R.set(new Float32Array(mem, x.kb_right(), n));
    if ((this.since += n) >= this.rate / 45) { this.since = 0; const d = new Float32Array(mem, x.kb_meters(), this.size).slice(); this.post(this.watch && (this.turn = !this.turn) ? { d, s: new Float32Array(mem, x.kb_recent(), x.kb_recent_size()).slice() } : { d }); }
  }
}
globalThis.KickBassCore = KickBassCore;
if (typeof AudioWorkletProcessor !== "undefined") registerProcessor("kick-bass", class extends AudioWorkletProcessor {
  constructor(o) { super(); this.core = new KickBassCore(new WebAssembly.Module(o.processorOptions.bytes), sampleRate, (s) => this.port.postMessage(s)); this.port.onmessage = (e) => this.core.message(e.data); }
  process(_, [out]) { this.core.render(out[0], out[1] || new Float32Array(out[0].length)); return true; }
});
