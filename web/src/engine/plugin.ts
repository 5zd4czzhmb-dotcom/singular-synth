// Inside the VST3 the same interface drives the native engine: messages go to the plugin instead of an AudioWorklet.
// To the plugin, event "msg": the messages of worklet.js, plus ready, end (of a gesture), info, store, export.
// From the plugin: "host" (init, changes) and "snap" (modulated values, meters and recent output, 40 times a second).
import { AudioHost } from "./host";
import { encodeTable } from "../state/presets";
import type { UserTable } from "./core";

const backend = (window as any).__JUCE__?.backend;
export const inPlugin = !!backend;

export interface HostInit { state: number[]; preset: any; dirty: boolean; store: Record<string, string>; standalone: boolean }
const unpack = (b64: string) => { const s = atob(b64), b = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i); return b.buffer; };

/** The part of AnalyserNode the displays use, computed from the samples the plugin sends. */
class Spectrum {
  fftSize = 4096;
  private time = new Float32Array(4096); private smooth = new Float32Array(2048); private bytes = new Uint8Array(2048); private stale = false;
  private win = Float32Array.from({ length: 4096 }, (_, i) => 0.42 - 0.5 * Math.cos((2 * Math.PI * i) / 4096) + 0.08 * Math.cos((4 * Math.PI * i) / 4096));
  feed(s: Int16Array) { for (let i = 0; i < 4096; i++) this.time[i] = s[i] / 32767; this.stale = true; }
  getFloatTimeDomainData(d: Float32Array) { d.set(this.time.subarray(0, d.length)); }
  getByteTimeDomainData(d: Uint8Array) { for (let i = 0; i < d.length; i++) d[i] = Math.max(0, Math.min(255, 128 + 128 * this.time[i])); }
  getByteFrequencyData(d: Uint8Array) {
    if (this.stale) { this.stale = false;
      const n = 4096, re = this.time.map((v, i) => v * this.win[i]), im = new Float32Array(n);
      for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { const t = re[i]; re[i] = re[j]; re[j] = t; } }
      for (let len = 2; len <= n; len <<= 1) { const a = (-2 * Math.PI) / len; for (let k = 0; k < len / 2; k++) { const wr = Math.cos(a * k), wi = Math.sin(a * k); for (let i = k; i < n; i += len) { const j = i + len / 2, xr = re[j] * wr - im[j] * wi, xi = re[j] * wi + im[j] * wr; re[j] = re[i] - xr; im[j] = im[i] - xi; re[i] += xr; im[i] += xi; } } }
      for (let i = 0; i < n / 2; i++) { const m = Math.hypot(re[i], im[i]) / n; this.smooth[i] = this.smooth[i] * 0.6 + m * 0.4; this.bytes[i] = Math.max(0, Math.min(255, ((20 * Math.log10(this.smooth[i] + 1e-9) + 100) / 70) * 255)); }
    }
    d.set(this.bytes.subarray(0, d.length));
  }
}

export class PluginHost extends AudioHost {
  hostBpm = 0; hostPlaying = false; localPlaying = false; standalone = false;
  onInit: (i: HostInit) => void = () => {};
  onChanges: (list: number[]) => void = () => {};
  onTransport: () => void = () => {};
  onNoMenu: (i: number) => void = () => {};
  onUpdate: (u: { state: string; version?: string; progress?: number; message?: string }) => void = () => {};
  private open = false; private timer = 0; private spectrum = new Spectrum();
  constructor() {
    super();
    this.mode = "worklet"; this.analyser = this.spectrum as unknown as AnalyserNode; this.ctx = { sampleRate: 48000, state: "running", currentTime: 0 } as unknown as AudioContext;
    this.send = (m) => this.emit(m.t === "load" ? { ...m, state: Array.from(m.state as Float32Array) } : m);
    backend.addEventListener("host", (m: any) => { if (m.t === "init") { this.standalone = m.standalone; this.onInit(m); } else if (m.t === "changes") this.onChanges(m.list); else if (m.t === "nomenu") this.onNoMenu(m.i); else if (m.t === "update") this.onUpdate(m); });
    backend.addEventListener("snap", (m: any) => {
      this.snapshot = new Float32Array(unpack(m.f)); this.spectrum.feed(new Int16Array(unpack(m.s))); (this.ctx as any).sampleRate = m.sr || 48000;
      if (m.bpm !== this.hostBpm || m.play !== this.hostPlaying || m.local !== this.localPlaying) { this.hostBpm = m.bpm; this.hostPlaying = m.play; this.localPlaying = m.local; this.onTransport(); }
    });
  }
  private emit(m: object) { backend.emitEvent("msg", m); }
  connect() { return new Promise<HostInit>((ok) => { this.onInit = ok; this.emit({ t: "ready" }); }); }
  protected supply() {} // the plugin builds its own
  warm() {}
  start() { return Promise.resolve(); }
  begin() { this.open = true; }
  end() { this.open = false; this.emit({ t: "end" }); }
  param(i: number, v: number) { super.param(i, v); if (!this.open) { clearTimeout(this.timer); this.timer = window.setTimeout(() => this.end(), 300); } }
  userTable(slot: number, u: UserTable | null) { this.emit({ t: "table", slot, table: u ? encodeTable(u) : null }); }
  info(p: object) { this.emit({ t: "info", ...p }); }
  /** the computer keyboard goes back to the host: its typing keyboard, its shortcuts */
  releaseFocus() { if (!this.standalone) this.emit({ t: "focus" }); }
  menu(i: number, x: number, y: number) { this.emit({ t: "menu", i, x, y }); }
  update(what: string) { this.emit({ t: "update", what }); }
  remember(k: string, v: string) { this.emit({ t: "store", k, v }); }
  exportFile(name: string, text: string, binary = false) { this.emit({ t: "export", name, text, binary }); }
}
