// Owns the AudioContext and talks to the engine on the audio thread.
import workletSource from "./worklet.js?raw";
import "./worklet.js";
import { buildFactoryTable, bytes, idx, isUserTable, P, table, type UserTable } from "./core";

type Msg = Record<string, unknown> & { t: string };

export class AudioHost {
  ctx: AudioContext | null = null;
  analyser: AnalyserNode | null = null;
  mode: "off" | "worklet" | "compat" = "off";
  /** last engine snapshot: modulated norms, mod sources, then peakL, peakR, voices, step, beat, stereo and low-end correlation, limiter reduction,
   *  then (8..16) Psychedelic Engine activity, its filter left and right, pattern cell, delay in cells, level, clock in beats, free clock, bit mask of the triggers at work,
   *  (17..20) Atmospheric Engine, (21..23) level heard now, below 120 Hz, above 3 kHz; then one light per MIDI note */
  snapshot: Float32Array | null = null;
  protected send: ((m: Msg) => void) | null = null;
  private queue: Msg[] = [];
  private starting: Promise<void> | null = null;
  onstate: () => void = () => {};
  /** gives the engine the full state once it exists */
  provideState: () => Msg[] = () => [];

  /** the values the interface shows: tells which wavetables must be there */
  state: () => Float32Array | null = () => null;
  private tables = new Map<number, number>(); private clock = 0; private watched: Set<number> | null = null;
  /** Sends the factory tables the state uses, before anything that would play them; forgets the oldest ones. */
  protected supply() {
    const s = this.state(); if (!s || !this.send) return;
    for (const o of [1, 2, 3]) {
      if (s[idx(`osc${o}.on`)] < 0.5 || s[idx(`osc${o}.wave`)] !== 6) continue;
      for (const k of ["tableA", "tableB"]) { const i = s[idx(`osc${o}.${k}`)]; if (isUserTable(i)) continue; if (!this.tables.has(i)) { const t = buildFactoryTable(i); if (t) this.send({ t: "wt", i, ...t }); } this.tables.set(i, ++this.clock); }
    }
    while (this.tables.size > 24) { const [old] = [...this.tables].reduce((a, b) => (b[1] < a[1] ? b : a)); this.tables.delete(old); this.send({ t: "wtdrop", i: old }); }
  }

  get running() { return this.ctx?.state === "running" && this.mode !== "off"; }

  /** Loads the engine ahead of the first touch, so that the first note is immediate. Stays silent and suspended until a gesture. */
  warm() { this.starting ??= this.create().catch(() => { this.starting = null; this.ctx = null; this.send = null; this.mode = "off"; }); }

  /** Must be called from a user gesture (iOS). Safe to call repeatedly. */
  start(): Promise<void> {
    if (this.ctx && this.ctx.state !== "running" && this.ctx.state !== "closed") this.ctx.resume().then(() => this.onstate(), () => {});
    return (this.starting ??= this.create().catch((e) => { this.starting = null; throw e; }));
  }

  private async create() {
    // Without this, the ring/silent switch of an iPhone mutes Web Audio.
    try { const s = (navigator as any).audioSession; if (s) s.type = "playback"; } catch { /* older Safari */ }
    const AC = window.AudioContext || (window as any).webkitAudioContext;
    const ctx = (this.ctx = new AC({ latencyHint: "interactive" }));
    ctx.resume();
    ctx.onstatechange = () => this.onstate();
    const an = (this.analyser = ctx.createAnalyser());
    an.fftSize = 4096;
    an.smoothingTimeConstant = 0.72;
    an.connect(ctx.destination);
    const receive = (s: Float32Array) => { this.snapshot = s; };
    try {
      if (!ctx.audioWorklet) throw new Error("no AudioWorklet");
      const url = URL.createObjectURL(new Blob([workletSource], { type: "text/javascript" }));
      await ctx.audioWorklet.addModule(url);
      const node = new AudioWorkletNode(ctx, "singular", { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2], processorOptions: { bytes } });
      node.port.onmessage = (e) => receive(e.data);
      node.onprocessorerror = () => console.error("SINGULAR: audio processor error");
      node.connect(an);
      this.send = (m) => node.port.postMessage(m);
      this.mode = "worklet";
    } catch (e) {
      // Compatibility path: same engine, rendered on the main thread.
      console.warn("SINGULAR: AudioWorklet unavailable, using compatibility mode", e);
      const Core = (globalThis as any).SingularCore;
      const core = new Core(await WebAssembly.compile(bytes), ctx.sampleRate, receive);
      const node = ctx.createScriptProcessor(1024, 0, 2);
      node.onaudioprocess = (ev) => core.render(ev.outputBuffer.getChannelData(0), ev.outputBuffer.getChannelData(1));
      node.connect(an);
      this.send = (m) => core.message(m);
      this.mode = "compat";
    }
    this.tables.clear(); this.supply();
    for (const m of this.provideState()) this.send!(m);
    for (const m of this.queue) this.send!(m);
    this.queue = [];
    this.onstate();
  }

  private post(m: Msg, keep = false) { if (this.send) this.send(m); else if (keep) this.queue.push(m); }
  param(i: number, v: number) { if ((this.watched ??= new Set([1, 2, 3].flatMap((o) => ["on", "wave", "tableA", "tableB"].map((k) => idx(`osc${o}.${k}`))))).has(i)) this.supply(); this.post({ t: "p", i, v }); }
  load(state: Float32Array) { this.supply(); this.post({ t: "load", state: state.slice() }); }
  noteOn(n: number, v: number) { this.start(); this.post({ t: "on", n, v }, true); }
  noteOff(n: number) { this.post({ t: "off", n }, true); }
  allOff() { this.post({ t: "alloff" }); }
  panic() { this.post({ t: "panic" }); }
  bend(v: number) { this.post({ t: "bend", v }); }
  wheel(v: number) { this.post({ t: "wheel", v }); }
  transport(bpm: number, play: boolean) { if (play) this.start(); this.post({ t: "transport", bpm, play }, true); }
  preview(n: number, s: number, q: boolean) { this.start(); this.queue = this.queue.filter((m) => m.t !== "preview"); this.post({ t: "preview", n, s, q }, true); }
  userTable(slot: number, u: UserTable | null) { this.post({ t: "table", slot, frames: u?.frames ?? 0, data: u ? u.data.slice() : null, keep: !!u?.keepLevels }); }

  /** start and end of a user gesture: only a plugin host cares */
  begin() {}
  end() {}

  live(i: number) { return this.snapshot && this.running ? this.snapshot[i] : null; }
  meta(k: number) { const s = this.snapshot; return s && this.running ? s[P.length + table.sources.length + k] : k === 3 || k === 11 ? -1 : k === 5 || k === 6 ? 1 : 0; }
  note(n: number) { return this.snapshot && this.running ? this.snapshot[P.length + table.sources.length + 24 + n] ?? 0 : 0; }
  /** notes begun so far, then note and velocity of the last eight */
  begun(k: number) { return this.snapshot && this.running ? this.snapshot[P.length + table.sources.length + 152 + k] ?? 0 : 0; }
  source(k: number) { return this.snapshot ? this.snapshot[P.length + k] : 0; }
}
