// Audio thread of the web version. Loaded as text and turned into a blob: plain JavaScript, no import.
// The same class runs on the page when a browser refuses AudioWorklet.
class VortexCore {
  constructor(module, rate, post) {
    const imports = {}; for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ||= {})[i.name] = () => 0;
    const x = this.x = new WebAssembly.Instance(module, imports).exports; x._initialize?.(); x.vx_prepare(rate); this.bpm = 190; x.vx_transport(190, 0, 0);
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
      case "panic": this.riff = null; x.vx_phrase_play(0); x.vx_panic(); break;
      case "bend": x.vx_bend(m.v); break;
      case "wheel": x.vx_wheel(m.v); break;
      case "sample": {                                            // left and right samples, or none; ints: where the slices start
        const n = m.left ? m.left.length : 0, ch = m.right ? 2 : 1, at = x.vx_room(n, ch); if (n) { const all = new Float32Array(x.memory.buffer, at, n * ch); all.set(m.left); if (m.right) all.set(m.right, n); }
        new Int32Array(x.memory.buffer, x.vx_ints(), m.slices.length).set(m.slices); x.vx_commit(ch, m.rate, m.slices.length, 0); this.waiting = 200; break;
      }
      case "steps": m.list.forEach((s, k) => { new Int32Array(x.memory.buffer, x.vx_ints(), s.length).set(s); x.vx_step(m.at + k); }); break;
      case "route": x.vx_route(m.i, m.param, m.depth); break;
      case "link": x.vx_link(m.i, m.source, m.param, m.via); break;
      case "slices": new Int32Array(x.memory.buffer, x.vx_ints(), m.slices.length).set(m.slices); x.vx_slices(m.slices.length); break;
      case "phrase": new Int32Array(x.memory.buffer, x.vx_notes(), m.notes.length).set(m.notes); x.vx_phrase(m.notes.length / 4, m.bars); [[1, m.away || [], m.awayBars || 2], [2, m.back || [], 1]].forEach(([k, l, b]) => { new Int32Array(x.memory.buffer, x.vx_notes(), l.length).set(l); x.vx_part_set(k, l.length / 4, b); }); x.vx_play_parts(m.show || 0); break;   // four numbers a note
      case "song": if (m.on && this.riff) this.message({ t: "riff" }); this.bpm = m.bpm || this.bpm; this.song = m.on ? 2 : Math.min(this.song || 0, 1); x.vx_phrase_play(m.on ? 1 : 0); break;
      case "morph": if (m.patch) new Float32Array(x.memory.buffer, x.vx_patch(), m.patch.length).set(m.patch); x.vx_morph(m.patch ? 1 : 0); break;
      case "riff": if (m.notes && this.song) this.message({ t: "song", on: false }); if (this.riff?.last >= 0) x.vx_off(this.riff.last); if (m.notes) { this.riff = { ...m, step: 0, at: 0, last: -1 }; } else { this.riff = null; x.vx_transport(this.bpm, 0, 0); } this.bpm = m.bpm || this.bpm; break;   // notes: [note, velocity, length in steps] or 0
    }
  }
  /** plays the riff on exact samples, whatever the size of the block */
  render(L, R) {
    const n = L.length, x = this.x; let pos = 0; if (this.waiting > 0) { this.waiting--; x.vx_service(); }      // hands over the new sample, frees the old one
    while (pos < n) {
      let len = n - pos; const f = this.riff;
      if (f) {
        const step = (this.rate * 60) / f.bpm / 4;
        if (f.at <= 0) { const s = f.notes[f.step % f.notes.length]; f.step++; f.at += step; if (s) { if (f.last >= 0) x.vx_off(f.last); x.vx_on(s[0], s[1]); f.last = s[0]; f.left = s[2] * step; } }
        if (f.last >= 0 && f.left <= 0) { x.vx_off(f.last); f.last = -1; }
        x.vx_transport(f.bpm, (f.step - f.at / step) / 4, 1); len = Math.max(1, Math.min(len, Math.ceil(f.at), f.last >= 0 ? Math.ceil(f.left) : len)); f.at -= len; f.left -= len;
      }
      if (this.song) { x.vx_play(pos, len, this.rate, this.bpm); if (this.song === 1) { this.song = 0; if (!f) x.vx_transport(this.bpm, 0, 0); } } else x.vx_render(pos, len);      // 1: one last time, to let go of its notes
      pos += len;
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
