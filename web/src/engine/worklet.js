// Audio thread. Loaded as text and turned into a blob: module, so it must stay plain, dependency-free JavaScript.
function createCore(module) {
  const imports = {};
  for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ||= {})[i.name] = () => 0;
  const x = new WebAssembly.Instance(module, imports).exports;
  if (x._initialize) x._initialize();
  return x;
}
class SingularCore {
  constructor(module, rate, post) {
    this.x = createCore(module);
    this.x.sg_prepare(rate);
    this.post = post;
    this.since = 0;
    this.interval = rate / 60;
    this.size = this.x.sg_snapshot_size();
    this.count = this.x.sg_count();
    this.load = 0;
    this.x.sg_here(0); // wavetables come ready-made from the page
  }
  message(m) {
    const x = this.x;
    switch (m.t) {
      case "p": x.sg_param(m.i, m.v); break;
      case "load": new Float32Array(x.memory.buffer, x.sg_state(), this.count).set(m.state); x.sg_load(); break;
      case "on": x.sg_note_on(m.n, m.v); break;
      case "off": x.sg_note_off(m.n); break;
      case "alloff": x.sg_notes_off(); break;
      case "panic": x.sg_panic(); break;
      case "preview": x.sg_preview(m.n, m.s, m.q ? 1 : 0); break;
      case "bend": x.sg_bend(m.v); break;
      case "wheel": x.sg_wheel(m.v); break;
      case "transport": x.sg_transport(m.bpm, m.play ? 1 : 0); break;
      case "wt": { const p = x.sg_receive(m.frames); new Float32Array(x.memory.buffer, p, m.data.length).set(m.data); x.sg_received(m.i); break; }
      case "wtdrop": x.sg_drop(m.i); break;
      case "table":
        if (!m.data) { x.sg_table_clear(m.slot); break; }
        { const p = x.sg_import(m.data.length); new Float32Array(x.memory.buffer, p, m.data.length).set(m.data); x.sg_table_from_frames(m.slot, m.frames, m.data.length / m.frames, m.keep ? 1 : 0); }
        break;
    }
  }
  render(L, R) {
    const n = L.length, x = this.x;
    x.sg_render(n);
    const mem = x.memory.buffer;
    L.set(new Float32Array(mem, x.sg_left(), n));
    R.set(new Float32Array(mem, x.sg_right(), n));
    this.since += n;
    if (this.since >= this.interval) {
      this.since = 0;
      this.post(new Float32Array(x.memory.buffer, x.sg_snapshot(), this.size).slice());
    }
  }
}
globalThis.SingularCore = SingularCore; // compatibility mode runs the same class on the page
if (typeof AudioWorkletProcessor !== "undefined") {
  registerProcessor("singular", class extends AudioWorkletProcessor {
    constructor(o) {
      super();
      this.core = new SingularCore(o.processorOptions.module || new WebAssembly.Module(o.processorOptions.bytes), sampleRate, (s) => this.port.postMessage(s, [s.buffer]));
      this.port.onmessage = (e) => this.core.message(e.data);
    }
    process(_, outputs) {
      const [L, R] = outputs[0];
      this.core.render(L, R || new Float32Array(L.length));
      return true;
    }
  });
}
