import { useMemo, useRef, useState } from "react";
import { audio } from "../engine/audio";
import { P, idx, tableFromAudio, viewOsc, viewTable, type UserTable } from "../engine/core";
import { store, useParam, useTopic } from "../state/store";
import { Knob } from "../ui/Knob";
import { Choice, Icon, Pod, Row, Sheet, Stepper, Toggle } from "../ui/controls";
import { ridges } from "../ui/art";
import { COLORS, useCanvas, useWide } from "../ui/frame";

const WAVES = ["M2 12c3-11 7-11 10 0s7 11 10 0", "M2 19L12 5v14L22 5v14", "M2 19V5h10v14h10V5", "M2 12l5-7 10 14 5-7", "M2 19V5h5v14h15V5", "M2 12l2-6 2 11 2-13 2 15 2-9 2 5 2-12 2 14 2-9 2 5", "M2 9c5-8 6 8 10 0s6 6 10-1M2 17c5-8 6 8 10 0s6 6 10-1"];

function WaveView({ o }: { o: number }) {
  for (const f of ["wave", "pw", "shape", "shapeamt", "fold", "tableA", "tableB", "tablemix", "position", "phase"]) useTopic("p" + idx(`osc${o}.${f}`));
  useTopic("tables");
  const cache = useRef<{ key: string; d: Float32Array }>({ key: "", d: new Float32Array(2) });
  const names = ["pw", "shapeamt", "fold", "tablemix", "position"].map((f) => idx(`osc${o}.${f}`));
  const base = names.map((i) => store.get(i)).join() + ["wave", "shape", "tableA", "tableB", "phase"].map((f) => store.get(idx(`osc${o}.${f}`))).join() + store.version("tables");
  const on = store.get(idx(`osc${o}.on`)) > 0.5;
  // wavetables show all their frames in depth with the current position lit; other waves show the effect of shaping in depth
  const wt = store.get(idx(`osc${o}.wave`)) === 6, tA = store.get(idx(`osc${o}.tableA`)), tB = store.get(idx(`osc${o}.tableB`)), mix = store.get(idx(`osc${o}.tablemix`)), tables = store.version("tables");
  const back = useMemo(() => wt ? Array.from({ length: 18 }, (_, k) => { const a = viewTable(tA, k / 17, 96), b = mix > 0.01 ? viewTable(tB, k / 17, 96) : a; return a.map((v, i) => v + (b[i] - v) * mix); }) : [], [wt, tA, tB, mix, tables]);
  const ref = useCanvas((c, w, h) => {
    const s = store.values.slice(); let key = base;
    if (audio.meta(2) > 0) for (const i of names) { const l = audio.live(i); if (l !== null) { s[i] = P[i].min + (P[i].max - P[i].min) * l; key += "|" + l.toFixed(2); } }
    if (cache.current.key !== key) cache.current = { key, d: viewOsc(s, o - 1, 192) };
    const d = cache.current.d;
    if (wt) { const pos = s[idx(`osc${o}.position`)], k = Math.round(pos * 17), rows: ArrayLike<number>[] = back.slice(); rows[k] = d.map((v) => v * 0.8); ridges(c, w, h, rows, { lit: k, amp: 0.17, dim: !on }); }
    else ridges(c, w, h, Array.from({ length: 11 }, (_, k) => d.map((v) => v * (0.35 + 0.5 * (k / 10)))), { lit: 10, amp: 0.22, dim: !on });
  }, true, [base, on]);
  return <canvas ref={ref} className="wave-view" role="img" aria-label={`Waveform of oscillator ${o}`} />;
}

const RATIOS = [0.25, 0.5, 0.75, 1, 1.5, 2, 2.5, 3, 3.5, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16];
/** The Operator source has a ratio of its own; another oscillator shows the ratio its tuning gives. */
function Ratio({ o }: { o: number }) {
  const [src] = useParam(`osc${o}.source`);
  for (const k of [1, 2, 3]) for (const f of ["octave", "coarse", "fine"]) useTopic("p" + idx(`osc${k}.${f}`));
  useTopic("p" + idx("sub.octave"));
  if (src === 5) return <Knob id={`osc${o}.ratio`} label="FM Ratio" snap={RATIOS} title="Modulator pitch relative to this oscillator. Snaps to musical ratios; hold Shift to set it freely." />;
  const at = (k: number) => store.get(idx(`osc${k}.octave`)) + (store.get(idx(`osc${k}.coarse`)) + store.get(idx(`osc${k}.fine`)) / 100) / 12;
  const from = src < 3 ? at(src + 1) : src === 3 ? store.get(idx("sub.octave")) : NaN, r = Math.pow(2, from - at(o));
  return <div className="knob readout" title="Set by the tuning of the source. Choose the Operator source to set a ratio directly."><b>{Number.isNaN(r) ? "noise" : r < 10 ? r.toFixed(2) : r.toFixed(1)}</b><span className="knob-name">FM Ratio</span><button className="value" onClick={() => store.edit(() => store.setId(`osc${o}.source`, 5))}>Operator</button></div>;
}
const WavePick = ({ o }: { o: number }) => { const [wave, setWave] = useParam(`osc${o}.wave`), names = P[idx(`osc${o}.wave`)].choices!; return <div className="wave-pick" role="radiogroup" aria-label="Waveform">{WAVES.map((d, k) => <button key={k} role="radio" aria-checked={wave === k} aria-label={names[k]} title={names[k]} onClick={() => setWave(k)}><svg viewBox="0 0 24 24"><path d={d} /></svg></button>)}</div>; };

function OscPod({ o }: { o: number }) {
  const id = (f: string) => `osc${o}.${f}`, wide = useWide();
  const [wave] = useParam(id("wave")), [a] = useParam(id("tableA")), [b] = useParam(id("tableB")), [shape] = useParam(id("shape")), [uni] = useParam(id("unison"));
  const [draw, setDraw] = useState<number | null>(null);
  const user = [a, b].filter((t) => t >= 16), edit = () => setDraw(user.length ? user[0] - 16 : 0), wt = wave === 6;
  const editor = draw !== null && <TableEditor slot={draw} osc={o} onClose={() => setDraw(null)} />;
  if (wide) return (
    <Pod title={`Oscillator ${o}`} on={id("on")} className="osc">
      <div className="osc-top"><WaveView o={o} /><div className="osc-tune"><Stepper id={id("octave")} label="Oct" /><Stepper id={id("coarse")} label="Semi" /><Stepper id={id("unison")} label="Uni" /></div></div>
      <WavePick o={o} />
      <div className="cells7"><Knob id={id("level")} /><Knob id={id("pan")} /><Knob id={id("fine")} /><Knob id={id("detune")} idle={uni < 2} title="Needs two or more unison voices" /><Knob id={id("spread")} idle={uni < 2} title="Needs two or more unison voices" /><Knob id={id("phase")} label="Phase" /><Knob id={id("phaserand")} label="Rnd Phase" title="0%: every note starts at the same phase, for a steady sub and kick" /></div>
      <div className="lane3"><div className={"pair" + (wt ? "" : " idle")}><Choice id={id("tableA")} label="Table A" /><Choice id={id("tableB")} label="Table B" /></div><Knob id={id("position")} label="WT Pos" idle={!wt} title="Wavetable position" /><Knob id={id("tablemix")} label="A/B Morph" idle={!wt} title="Morph from table A to table B" /><button className="soft square" title="Draw or import a wavetable" aria-label="Draw or import a wavetable" onClick={edit}><Icon name="draw" /></button></div>
      <div className="lane3"><div className="pair"><Choice id={id("shape")} label="Warp" /></div><Knob id={id("shapeamt")} label="Warp Amt" idle={shape === 0} /><Knob id={id("fold")} label="Fold" /><Knob id={id("pw")} label="Width" idle={wave !== 4 && wave !== 5} title="Pulse width" /></div>
      <div className="lane3 fm"><div className="pair"><Choice id={id("source")} label="FM from" /><Toggle id={id("sync")} label="Sync" /></div><Ratio o={o} /><Knob id={id("fm")} label="FM Depth" /><Knob id={id("pm")} label="PM" /><Knob id={id("am")} label="AM" /><Knob id={id("ring")} label="Ring" /></div>
      {editor}
    </Pod>
  );
  return (
    <Pod title={`Oscillator ${o}`} on={id("on")} className="osc">
      <WaveView o={o} />
      <WavePick o={o} />
      {wt && <div className="table-box">
        <Row><Choice id={id("tableA")} /><Choice id={id("tableB")} /></Row>
        <Row><Knob id={id("position")} label="WT Position" size="l" /><Knob id={id("tablemix")} label="A/B Morph" /><button className="soft" onClick={edit}>Draw or import</button></Row>
      </div>}
      {editor}
      <Row className="steppers"><Stepper id={id("octave")} /><Stepper id={id("coarse")} /><Stepper id={id("unison")} /></Row>
      <Row><Knob id={id("level")} size="l" /><Knob id={id("pan")} /><Knob id={id("fine")} /><Knob id={id("pw")} label="Pulse W." /></Row>
      <Row><Knob id={id("detune")} /><Knob id={id("spread")} /><Knob id={id("phase")} /><Knob id={id("phaserand")} label="Rnd Phase" /></Row>
      <h3>Shape the wave</h3>
      <Row><Choice id={id("shape")} label="Warp" /><Knob id={id("shapeamt")} label="Amount" /><Knob id={id("fold")} label="Wavefold" /></Row>
      <h3>Modulate with another source</h3>
      <Row><Choice id={id("source")} label="Source" /><Ratio o={o} /><Toggle id={id("sync")} /></Row>
      <Row><Knob id={id("fm")} label="FM Depth" /><Knob id={id("pm")} /><Knob id={id("am")} /><Knob id={id("ring")} /></Row>
    </Pod>
  );
}
const SubPod = () => <Pod title="Sub" className="sub"><Row><Choice id="sub.wave" label="Wave" /><Stepper id="sub.octave" label="Octave" /></Row><Row><Knob id="sub.level" size="l" label="Level" /><Knob id="sub.phase" label="Phase" /><Toggle id="sub.direct" label="Skip filters" /></Row></Pod>;
const NoisePod = () => <Pod title="Noise" className="noise"><Row><Choice id="noise.type" label="Type" /></Row><Row><Knob id="noise.level" size="l" label="Level" /><Knob id="noise.tone" label="Tone" /><Knob id="noise.width" label="Width" /></Row></Pod>;
const VoicePod = () => <Pod title="Voice"><Row><Choice id="voice.mode" label="Mode" /></Row><Row><Knob id="voice.pitch" /><Knob id="voice.glide" /><Knob id="voice.drift" /><Knob id="voice.velsens" /></Row></Pod>;
const TunePod = () => <Pod title="Voice"><Row><Knob id="voice.pitch" /><Knob id="voice.drift" /><Knob id="voice.velsens" label="Velocity" /></Row></Pod>;

export function OscView() {
  const wide = useWide(), [sel, setSel] = useState(1);
  for (const o of [1, 2, 3]) useTopic("p" + idx(`osc${o}.on`));
  if (wide) return <div className="rack osc-rack"><OscPod o={1} /><OscPod o={2} /><OscPod o={3} /><div className="column"><SubPod /><NoisePod /><TunePod /></div></div>;
  return <>
    <div className="subtabs" role="tablist">{["Osc 1", "Osc 2", "Osc 3", "Sub & noise"].map((n, k) => <button key={n} role="tab" aria-selected={sel === k + 1} onClick={() => setSel(k + 1)}>{k < 3 && <i className={store.get(idx(`osc${k + 1}.on`)) > 0.5 ? "lit" : ""} />}{n}</button>)}</div>
    {sel <= 3 ? <OscPod key={sel} o={sel} /> : <><SubPod /><NoisePod /><VoicePod /></>}
  </>;
}

// ---------------------------------------------------------------- wavetable editor: draw frames or import audio
const SIZE = 512;
const blank = (): UserTable => ({ name: "Drawing", frames: 1, data: Float32Array.from({ length: SIZE }, (_, i) => Math.sin((2 * Math.PI * i) / SIZE) * 0.9) });
function TableEditor({ slot: first, osc, onClose }: { slot: number; osc: number; onClose: () => void }) {
  const [slot, setSlot] = useState(first), [frame, setFrame] = useState(0), [busy, setBusy] = useState("");
  useTopic("tables");
  const t = store.tables[slot] ?? blank(), f = Math.min(frame, t.frames - 1), last = useRef<[number, number] | null>(null);
  const commit = (data: Float32Array, frames = t.frames, name = t.name) => store.setTable(slot, { name, frames, data });
  const change = (g: (cycle: Float32Array) => void) => store.edit(() => { const d = t.data.slice(); g(d.subarray(f * SIZE, (f + 1) * SIZE)); commit(d); });
  const ref = useCanvas((c, w, h) => {
    const m = h / 2; c.strokeStyle = "rgba(140,190,180,.18)"; c.lineWidth = 1;
    for (let k = 0; k <= 8; k++) { c.beginPath(); c.moveTo((k / 8) * w, 0); c.lineTo((k / 8) * w, h); c.stroke(); } c.beginPath(); c.moveTo(0, m); c.lineTo(w, m); c.stroke();
    c.beginPath(); for (let i = 0; i < SIZE; i++) c[i ? "lineTo" : "moveTo"]((i / (SIZE - 1)) * w, m - t.data[f * SIZE + i] * m * 0.92);
    c.strokeStyle = COLORS.osc; c.lineWidth = 2.4; c.shadowColor = COLORS.osc; c.shadowBlur = 12; c.stroke(); c.shadowBlur = 0;
  }, false, [t, f]);
  const use = () => { if (store.values[idx(`osc${osc}.tableA`)] < 16 && store.values[idx(`osc${osc}.tableB`)] < 16) store.setId(`osc${osc}.tableA`, 16 + slot); };
  const paint = (e: React.PointerEvent) => {
    if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
    const r = e.currentTarget.getBoundingClientRect(), x = Math.max(0, Math.min(SIZE - 1, Math.round(((e.clientX - r.left) / r.width) * SIZE))), y = Math.max(-1, Math.min(1, (0.5 - (e.clientY - r.top) / r.height) * 2 * 1.087));
    const [px, py] = last.current ?? [x, y], d = t.data.slice(), n = Math.max(1, Math.abs(x - px));
    for (let k = 0; k <= n; k++) d[f * SIZE + Math.round(px + ((x - px) * k) / n)] = py + ((y - py) * k) / n;
    last.current = [x, y]; use(); commit(d);
  };
  const importAudio = async (file?: File) => {
    if (!file) return;
    if (file.size > 40e6) { setBusy("File too large (40 MB maximum)."); return; }
    setBusy("Analysing the sound…");
    try {
      const ctx = new OfflineAudioContext(1, 1, 44100), buf = await ctx.decodeAudioData(await file.arrayBuffer()), n = Math.min(buf.length, buf.sampleRate * 8), mono = new Float32Array(n);
      for (let c = 0; c < buf.numberOfChannels; c++) { const s = buf.getChannelData(c); for (let i = 0; i < n; i++) mono[i] += s[i] / buf.numberOfChannels; }
      const table = tableFromAudio(slot, file.name.replace(/\.[^.]+$/, "").slice(0, 40), mono, buf.sampleRate);
      if (!table) throw 0;
      store.edit(() => { use(); store.setTable(slot, table); }); setFrame(0); setBusy(`${table.frames} cycle${table.frames > 1 ? "s" : ""} extracted.`);
    } catch { setBusy("This audio file could not be read."); }
  };
  return (
    <Sheet title="User wavetable" onClose={onClose}>
      <div className="segments">{[0, 1].map((s) => <button key={s} aria-checked={slot === s} role="radio" onClick={() => { setSlot(s); setFrame(0); }}>User {"AB"[s]}</button>)}</div>
      <canvas ref={ref} className="draw" onPointerDown={(e) => { store.begin(); e.currentTarget.setPointerCapture(e.pointerId); last.current = null; paint(e); }} onPointerMove={paint} onPointerUp={() => store.end()} onPointerCancel={() => store.end()} />
      <div className="frames">{Array.from({ length: t.frames }, (_, k) => <button key={k} aria-pressed={k === f} onClick={() => setFrame(k)}>{k + 1}</button>)}
        {t.frames < 32 && <button aria-label="Add a frame" onClick={() => { store.edit(() => { const d = new Float32Array(t.data.length + SIZE); d.set(t.data.subarray(0, (f + 1) * SIZE)); d.set(t.data.subarray(f * SIZE, (f + 1) * SIZE), (f + 1) * SIZE); d.set(t.data.subarray((f + 1) * SIZE), (f + 2) * SIZE); use(); commit(d, t.frames + 1); }); setFrame(f + 1); }}><Icon name="plus" /></button>}
        {t.frames > 1 && <button aria-label="Delete this frame" onClick={() => { store.edit(() => { const d = new Float32Array(t.data.length - SIZE); d.set(t.data.subarray(0, f * SIZE)); d.set(t.data.subarray((f + 1) * SIZE), f * SIZE); commit(d, t.frames - 1); }); setFrame(Math.max(0, f - 1)); }}><Icon name="trash" /></button>}</div>
      <div className="buttons">
        <button onClick={() => change((c) => { const s = c.slice(); for (let i = 0; i < SIZE; i++) { let v = 0; for (let k = -6; k <= 6; k++) v += s[(i + k + SIZE) % SIZE]; c[i] = v / 13; } })}>Smooth</button>
        <button onClick={() => change((c) => { const n = 5, a = Array.from({ length: n }, (_, k) => (Math.random() - 0.3) / (k + 1)), p = a.map(() => Math.random()); const h = a.map(() => 1 + Math.floor(Math.random() * 14)); h[0] = 1; let m = 0.01; for (let i = 0; i < SIZE; i++) { c[i] = a.reduce((s, v, k) => s + v * Math.sin(2 * Math.PI * ((h[k] * i) / SIZE + p[k])), 0); m = Math.max(m, Math.abs(c[i])); } for (let i = 0; i < SIZE; i++) c[i] /= m; })}>Random harmonics</button>
        <button onClick={() => { const src = viewTable(store.get(idx(`osc${osc}.tableA`)) % 16, store.get(idx(`osc${osc}.position`)), SIZE); change((c) => c.set(src.map((v) => Math.max(-1, Math.min(1, v * 0.8))))); }}>Copy the current table</button>
        <label className="file">Import audio<input type="file" accept="audio/*,.wav,.mp3,.aiff,.m4a" onChange={(e) => { importAudio(e.target.files?.[0]); e.target.value = ""; }} /></label>
      </div>
      <p className="hint" role="status">{busy || "Draw one cycle. With several frames, WT Position scans through them."}</p>
    </Sheet>
  );
}
