// Audio thread of the web version. Loaded as text and turned into a blob: plain JavaScript, no import.
// The same class runs on the page when a browser refuses AudioWorklet.
class VortexCore {
  constructor(module, rate, post) {
    const imports = {}; for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ||= {})[i.name] = () => 0;
    const x = this.x = new WebAssembly.Instance(module, imports).exports; x._initialize?.(); x.vx_prepare(rate);
    this.rate = rate; this.post = post; this.since = 0; this.size = x.vx_display_size(); this.riff = null; this.busy = 0;
  }
  message(m) {
    const x = this.x;
    switch (m.t) {
      case "p": x.vx_param(m.i, m.v); break;
      case "load": new Float32Array(x.memory.buffer, x.vx_state(), x.vx_count()).set(m.state); x.vx_load(); break;
      case "on": x.vx_on(m.n, m.v); break;
      case "off": x.vx_off(m.n); break;
      case "alloff": x.vx_alloff(); break;
      case "panic": this.riff = null; x.vx_panic(); break;
      case "bend": x.vx_bend(m.v); break;
      case "wheel": x.vx_wheel(m.v); break;
      case "riff": if (this.riff?.last >= 0) x.vx_off(this.riff.last); this.riff = m.notes ? { ...m, step: 0, at: 0, last: -1 } : null; break;   // notes: [note, velocity, length in steps] or 0
    }
  }
  /** plays the riff on exact samples, whatever the size of the block */
  render(L, R) {
    const n = L.length, x = this.x; let pos = 0;
    while (pos < n) {
      let len = n - pos; const f = this.riff;
      if (f) {
        const step = (this.rate * 60) / f.bpm / 4;
        if (f.at <= 0) { const s = f.notes[f.step % f.notes.length]; f.step++; f.at += step; if (s) { if (f.last >= 0) x.vx_off(f.last); x.vx_on(s[0], s[1]); f.last = s[0]; f.left = s[2] * step; } }
        if (f.last >= 0 && f.left <= 0) { x.vx_off(f.last); f.last = -1; }
        len = Math.max(1, Math.min(len, Math.ceil(f.at), f.last >= 0 ? Math.ceil(f.left) : len)); f.at -= len; f.left -= len;
      }
      x.vx_render(pos, len); pos += len;
    }
    const mem = x.memory.buffer; L.set(new Float32Array(mem, x.vx_left(), n)); R.set(new Float32Array(mem, x.vx_right(), n));
    if ((this.since += n) >= this.rate / 45) { this.since = 0; this.post(new Float32Array(mem, x.vx_display(), this.size).slice()); }
  }
}
globalThis.VortexCore = VortexCore;
if (typeof AudioWorkletProcessor !== "undefined") registerProcessor("vortex", class extends AudioWorkletProcessor {
  constructor(o) { super(); this.core = new VortexCore(new WebAssembly.Module(o.processorOptions.bytes), sampleRate, (s) => this.port.postMessage(s, [s.buffer])); this.port.onmessage = (e) => this.core.message(e.data); }
  process(_, [out]) { this.core.render(out[0], out[1] || new Float32Array(out[0].length)); return true; }
});
