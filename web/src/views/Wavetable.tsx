// The wavetable editor: a recording becomes frames, and every frame can be redrawn by hand or harmonic by harmonic.
import { useEffect, useMemo, useRef, useState, type ReactNode } from "react";
import { audio } from "../engine/audio";
import { idx, noteName, table as info, viewTable, type UserTable } from "../engine/core";
import { HARMONICS, MAX_FRAMES, SIZE, buildTable, harmonics, hzAt, newCut, normalise, positions, readSample, setHarmonics, shape, type Cut, type Sample } from "../engine/sample";
import { store, useTopic } from "../state/store";
import { Knob } from "../ui/Knob";
import { Icon, Sheet } from "../ui/controls";
import { ridges } from "../ui/art";
import { COLORS, useCanvas, useWide } from "../ui/frame";

const clamp = (v: number, a: number, b: number) => Math.min(b, Math.max(a, v));
const blank = (): UserTable => ({ name: "Drawing", frames: 1, data: Float32Array.from({ length: SIZE }, (_, i) => Math.sin((2 * Math.PI * i) / SIZE) * 0.9) });

// The recordings stay in memory while the interface is open; a preset stores the frames only.
const work: ({ sample: Sample; cut: Cut; made: string } | null)[] = [null, null];

/** Which user table an oscillator should fill: the one it already plays, or one that no other oscillator needs. */
export function slotFor(osc: number) {
  const uses = (o: number, slot: number) => ["tableA", "tableB"].some((t) => store.get(idx(`osc${o}.${t}`)) === 16 + slot), others = [1, 2, 3].filter((o) => o !== osc);
  return [0, 1].find((s) => uses(osc, s)) ?? [0, 1].find((s) => !others.some((o) => uses(o, s))) ?? 0;
}
function assign(osc: number, slot: number) {
  if (store.get(idx(`osc${osc}.tableA`)) !== 16 + slot && store.get(idx(`osc${osc}.tableB`)) !== 16 + slot) store.setId(`osc${osc}.tableA`, 16 + slot);
  store.setId(`osc${osc}.wave`, 6); store.setId(`osc${osc}.on`, 1);
}
function rebuild(slot: number) { const w = work[slot]; if (w) { const t = buildTable(w.sample, w.cut); w.made = t.name; store.setTable(slot, t); } }
export async function importSample(osc: number, slot: number, file: File) {
  const sample = await readSample(file); work[slot] = { sample, cut: newCut(sample), made: sample.name };
  store.edit(() => { assign(osc, slot); rebuild(slot); });
}

/** Lets files be dropped on an element; `over` is true while one hovers. */
export function useDrop(onFile: (f: File) => void) {
  const [over, setOver] = useState(false), depth = useRef(0), files = (e: React.DragEvent) => e.dataTransfer.types.includes("Files");
  return { over, props: {
    onDragEnter: (e: React.DragEvent) => { if (files(e)) { e.preventDefault(); e.stopPropagation(); depth.current++; setOver(true); } }, onDragOver: (e: React.DragEvent) => { if (files(e)) { e.preventDefault(); e.stopPropagation(); e.dataTransfer.dropEffect = "copy"; } },
    onDragLeave: (e: React.DragEvent) => { e.stopPropagation(); depth.current = Math.max(0, depth.current - 1); if (!depth.current) setOver(false); }, onDrop: (e: React.DragEvent) => { if (!files(e)) return; e.preventDefault(); e.stopPropagation(); depth.current = 0; setOver(false); const f = e.dataTransfer.files[0]; if (f) onFile(f); },
  } };
}
export const DropHint = ({ show }: { show: boolean }) => (show ? <div className="drop-hint"><Icon name="drop" /><b>Drop to build a wavetable</b><span>WAV, AIFF or MP3</span></div> : null);

function Slide({ label, value, min, max, step, show, onChange }: { label: string; value: number; min: number; max: number; step?: number; show: string; onChange: (v: number) => void }) {
  return <label className="slide"><span>{label}</span><output>{show}</output><input className="fader" type="range" min={min} max={max} step={step ?? (max - min) / 200} value={value} style={{ "--n": (value - min) / (max - min) } as React.CSSProperties} onPointerDown={() => store.begin()} onPointerUp={() => store.end()} onPointerCancel={() => store.end()} onChange={(e) => onChange(+e.target.value)} /></label>;
}
function Pick<T extends string>({ label, value, options, onChange }: { label: string; value: T; options: [T, string][]; onChange: (v: T) => void }) {
  return <div className="choice"><span>{label}</span><div className="segments" role="radiogroup" aria-label={label}>{options.map(([k, n]) => <button key={k} role="radio" aria-checked={value === k} onClick={() => onChange(k)}>{n}</button>)}</div></div>;
}

/** The recording: waveform and spectrum over the same time, with the part in use and every frame marked. */
function SampleView({ slot, frame, onFrame, change }: { slot: number; frame: number; onFrame: (f: number) => void; change: (c: Partial<Cut>) => void }) {
  const { sample: s, cut } = work[slot]!, held = useRef<{ what: "start" | "end" | "mark" | "none"; at: number }>({ what: "none", at: 0 }), pos = positions(cut);
  const peaks = useMemo(() => { const n = 600, r = new Float32Array(n * 2); for (let i = 0; i < n; i++) { let a = 0, b = 0; const e = Math.max(1, Math.floor(s.data.length / n)); for (let k = Math.floor((i / n) * s.data.length), q = 0; q < e; q++, k++) { a = Math.min(a, s.data[k] ?? 0); b = Math.max(b, s.data[k] ?? 0); } r[i * 2] = a; r[i * 2 + 1] = b; } return r; }, [s]);
  const heat = useMemo(() => { const { cols, rows, v } = s.spectrum, c = document.createElement("canvas"); c.width = cols; c.height = rows; const g = c.getContext("2d")!, im = g.createImageData(cols, rows); for (let r = 0; r < rows; r++) for (let x = 0; x < cols; x++) { const t = v[r * cols + x] / 255, o = ((rows - 1 - r) * cols + x) * 4; im.data[o] = 20 + 150 * t * t; im.data[o + 1] = 26 + 220 * t; im.data[o + 2] = 40 + 170 * Math.sqrt(t) * (1 - 0.3 * t); im.data[o + 3] = 255 * Math.min(1, t * 1.5); } g.putImageData(im, 0, 0); return c; }, [s]);
  const ref = useCanvas((c, w, h) => {
    const H = h * 0.62, m = H / 2, a = cut.mode === "manual" ? 0 : cut.start, b = cut.mode === "manual" ? 1 : cut.end;
    c.imageSmoothingEnabled = true; c.drawImage(heat, 0, H + 4, w, h - H - 4);
    const g = c.createLinearGradient(0, 0, w, 0); g.addColorStop(0, COLORS.osc); g.addColorStop(1, COLORS.alt); c.fillStyle = g; for (let i = 0; i < 600; i++) { const y0 = m - peaks[i * 2 + 1] * m * 0.9, y1 = m - peaks[i * 2] * m * 0.9; c.fillRect((i / 600) * w, y0, w / 600 + 0.4, Math.max(1, y1 - y0)); }
    c.fillStyle = "#0a0f12b8"; c.fillRect(0, 0, a * w, h); c.fillRect(b * w, 0, w - b * w, h);
    pos.forEach((p, k) => { const x = p * w, on = k === frame; if (on) { const len = cut.mode === "slices" ? (b - a) / pos.length : s.rate / hzAt(s, p) / s.data.length; c.fillStyle = "#e2fff230"; c.fillRect(x, 0, Math.max(3, len * w), h); } c.fillStyle = on ? "#e2fff2" : "rgba(226,255,242,.4)"; c.fillRect(x - (on ? 1 : 0.5), 0, on ? 2 : 1, h); if (cut.mode === "manual" || on) { c.beginPath(); c.arc(clamp(x, 6, w - 6), 7, on ? 6 : 4.5, 0, 7); c.fill(); } });
    if (cut.mode !== "manual") for (const [x, d] of [[a * w, 1], [b * w, -1]]) { c.fillStyle = COLORS.osc; c.fillRect(x - (d > 0 ? 0 : 3), 0, 3, h); c.beginPath(); c.roundRect(x - (d > 0 ? 0 : 13), H / 2 - 14, 13, 28, 4); c.fill(); }
  }, false, [s, cut, frame]);
  const down = (e: React.PointerEvent) => {
    const r = e.currentTarget.getBoundingClientRect(), p = clamp((e.clientX - r.left) / r.width, 0, 1), near = 16 / r.width; e.currentTarget.setPointerCapture(e.pointerId); store.begin();
    if (cut.mode === "manual") {
      const k = pos.findIndex((q) => Math.abs(q - p) < near); if (k >= 0) { held.current = { what: "mark", at: k }; onFrame(k); return; }
      if (pos.length < MAX_FRAMES) { const l = [...pos, p].sort((a, b) => a - b); held.current = { what: "mark", at: l.indexOf(p) }; change({ marks: l }); onFrame(l.indexOf(p)); } return;
    }
    if (Math.abs(p - cut.start) < near) held.current.what = "start"; else if (Math.abs(p - cut.end) < near) held.current.what = "end";
    else { held.current.what = "none"; let k = 0; pos.forEach((q, i) => { if (Math.abs(q - p) < Math.abs(pos[k] - p)) k = i; }); onFrame(k); }
  };
  const move = (e: React.PointerEvent) => {
    if (!e.currentTarget.hasPointerCapture(e.pointerId)) return; const r = e.currentTarget.getBoundingClientRect(), p = clamp((e.clientX - r.left) / r.width, 0, 1), d = held.current;
    if (d.what === "start") change({ start: Math.min(p, cut.end - 0.01) }); if (d.what === "end") change({ end: Math.max(p, cut.start + 0.01) });
    if (d.what === "mark") { const l = [...pos]; l[d.at] = clamp(p, d.at ? l[d.at - 1] : 0, d.at < l.length - 1 ? l[d.at + 1] : 1); change({ marks: l }); }
  };
  const up = () => { held.current = { what: "none", at: 0 }; store.end(); };
  return <canvas ref={ref} className="well sample" role="img" aria-label={`Waveform and spectrum of ${s.name}, ${pos.length} frames marked`} onPointerDown={down} onPointerMove={move} onPointerUp={up} onPointerCancel={up} />;
}

/** All the frames in depth; the one being played is lit. */
function FramesView({ slot, osc, t }: { slot: number; osc: number; t: UserTable }) {
  const n = Math.min(t.frames, 24), rows = useMemo(() => Array.from({ length: n }, (_, k) => viewTable(16 + slot, n > 1 ? k / (n - 1) : 0, 128)), [t, slot, n]), i = idx(`osc${osc}.position`); useTopic("p" + i);
  const ref = useCanvas((c, w, h) => { const l = audio.meta(2) > 0 ? audio.live(i) : null; ridges(c, w, h, rows, { lit: Math.round((l ?? store.get(i)) * (n - 1)), amp: 0.13 }); }, true, [rows]);
  return <canvas ref={ref} className="well frames3d" role="img" aria-label={`${t.frames} frames in depth`} />;
}
/** Every frame as a thumbnail; tap or drag across to choose one. */
function Strip({ t, f, onPick }: { t: UserTable; f: number; onPick: (f: number) => void }) {
  const ref = useCanvas((c, w, h) => {
    const cw = w / t.frames; for (let k = 0; k < t.frames; k++) { const on = k === f; c.fillStyle = on ? "#1f4b3e" : k % 2 ? "rgba(140,190,180,.05)" : "rgba(140,190,180,.02)"; c.fillRect(k * cw, 0, cw, h); c.strokeStyle = on ? "#c9ffe6" : COLORS.osc; c.globalAlpha = on ? 1 : 0.6; c.lineWidth = on ? 1.8 : 1; c.beginPath(); for (let i = 0; i <= 40; i++) { const x = k * cw + 1.5 + (i / 40) * (cw - 3), y = h / 2 - t.data[k * SIZE + Math.min(SIZE - 1, Math.round((i / 40) * SIZE))] * h * 0.42; if (i) c.lineTo(x, y); else c.moveTo(x, y); } c.stroke(); c.globalAlpha = 1; }
  }, false, [t, f]);
  const pick = (e: React.PointerEvent) => { const r = e.currentTarget.getBoundingClientRect(); onPick(clamp(Math.floor(((e.clientX - r.left) / r.width) * t.frames), 0, t.frames - 1)); };
  return <canvas ref={ref} className="well strip-frames" role="slider" aria-label="Selected frame" aria-valuemin={1} aria-valuemax={t.frames} aria-valuenow={f + 1} tabIndex={0} onKeyDown={(e) => { if (e.key === "ArrowLeft") onPick(Math.max(0, f - 1)); if (e.key === "ArrowRight") onPick(Math.min(t.frames - 1, f + 1)); }} onPointerDown={(e) => { e.currentTarget.setPointerCapture(e.pointerId); pick(e); }} onPointerMove={(e) => { if (e.currentTarget.hasPointerCapture(e.pointerId)) pick(e); }} />;
}
/** Scans the table with a modulation source, through the same matrix as everywhere else. */
function Scan({ osc }: { osc: number }) {
  useTopic("mods"); const dst = idx(`osc${osc}.position`), r = store.routes().find((q) => q.dst === dst);
  return <><Knob id={`osc${osc}.position`} label="WT Position" size="l" /><label className="choice"><span>Scan with</span><select value={r?.src ?? 0} onChange={(e) => { const v = +e.target.value; if (!v) { if (r) store.clearSlot(r.k); } else store.edit(() => { if (r) store.set(r.base, v); else store.route(v, dst, 0.5); }); }}><option value={0}>Knob only</option>{info.sources.map((n, k) => k > 0 && <option key={n} value={k}>{n}</option>)}</select></label></>;
}

export function WavetableEditor({ slot: first, osc, onClose, file }: { slot: number; osc: number; onClose: () => void; file?: File }) {
  const wide = useWide(), [slot, setSlot] = useState(first), [frame, setFrame] = useState(0), [busy, setBusy] = useState(""), [all, setAll] = useState(false), last = useRef<[number, number] | null>(null); useTopic("tables");
  const t = store.tables[slot] ?? blank(), f = Math.min(frame, t.frames - 1), w = work[slot] && work[slot]!.made === t.name ? work[slot] : null, cut = w?.cut;
  const load = async (x?: File) => { if (!x) return; setBusy("Analysing the sound…"); try { await importSample(osc, slot, x); setFrame(0); setBusy(""); } catch (e) { setBusy((e as Error).message); } };
  useEffect(() => { load(file); }, []); // eslint-disable-line
  const drop = useDrop(load);
  const change = (c: Partial<Cut>) => { const k = work[slot]!; k.cut = { ...k.cut, ...c }; rebuild(slot); }, set = (c: Partial<Cut>) => store.edit(() => change(c));
  const commit = (data: Float32Array, frames = t.frames) => { assign(osc, slot); store.setTable(slot, { ...t, frames, data }); };
  const each = (g: (cycle: Float32Array) => void) => store.edit(() => { const d = t.data.slice(); for (let k = all ? 0 : f; k <= (all ? t.frames - 1 : f); k++) g(d.subarray(k * SIZE, (k + 1) * SIZE)); commit(d); });
  const cyc = t.data.subarray(f * SIZE, (f + 1) * SIZE), bars = useMemo(() => harmonics(cyc), [t, f]), H = (a: number) => clamp((20 * Math.log10(a + 1e-6) + 54) / 54, 0, 1), unH = (y: number) => (y < 0.015 ? 0 : Math.pow(10, (y * 54 - 54) / 20));
  const wave = useCanvas((c, cw, h) => {
    const m = h / 2; c.strokeStyle = "rgba(140,190,180,.18)"; c.lineWidth = 1; for (let k = 0; k <= 8; k++) { c.beginPath(); c.moveTo((k / 8) * cw, 0); c.lineTo((k / 8) * cw, h); c.stroke(); } c.beginPath(); c.moveTo(0, m); c.lineTo(cw, m); c.stroke();
    c.beginPath(); for (let i = 0; i < SIZE; i++) c[i ? "lineTo" : "moveTo"]((i / (SIZE - 1)) * cw, m - cyc[i] * m * 0.92); c.strokeStyle = COLORS.osc; c.lineWidth = 2.4; c.shadowColor = COLORS.osc; c.shadowBlur = 12; c.stroke(); c.shadowBlur = 0;
  }, false, [t, f]);
  const harm = useCanvas((c, cw, h) => { const b = cw / HARMONICS; bars.forEach((a, k) => { const v = H(a) * (h - 4); c.fillStyle = "rgba(140,190,180,.05)"; c.fillRect(k * b + 0.5, 0, b - 1, h); const g = c.createLinearGradient(0, h - v, 0, h); g.addColorStop(0, "#c9ffe6"); g.addColorStop(0.15, k % 2 ? COLORS.alt : COLORS.osc); g.addColorStop(1, "#1d4c40"); c.fillStyle = g; c.fillRect(k * b + 1, h - v, b - 2, v); }); }, false, [bars]);
  const paint = (e: React.PointerEvent) => {
    if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
    const r = e.currentTarget.getBoundingClientRect(), x = clamp(Math.round(((e.clientX - r.left) / r.width) * SIZE), 0, SIZE - 1), y = clamp((0.5 - (e.clientY - r.top) / r.height) * 2 * 1.087, -1, 1), [px, py] = last.current ?? [x, y], d = t.data.slice(), n = Math.max(1, Math.abs(x - px));
    for (let k = 0; k <= n; k++) d[f * SIZE + Math.round(px + ((x - px) * k) / n)] = py + ((y - py) * k) / n; last.current = [x, y]; commit(d);
  };
  const bend = (e: React.PointerEvent) => {
    if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
    const r = e.currentTarget.getBoundingClientRect(), k = clamp(Math.floor(((e.clientX - r.left) / r.width) * HARMONICS), 0, HARMONICS - 1), y = clamp(1 - (e.clientY - r.top) / r.height, 0, 1), [pk, py] = last.current ?? [k, y], edits = new Map<number, number>(), n = Math.max(1, Math.abs(k - pk));
    for (let q = 0; q <= n; q++) edits.set(Math.round(pk + ((k - pk) * q) / n), unH(py + ((y - py) * q) / n)); last.current = [k, y];
    const d = t.data.slice(); for (let q = all ? 0 : f; q <= (all ? t.frames - 1 : f); q++) setHarmonics(d.subarray(q * SIZE, (q + 1) * SIZE), edits); commit(d);
  };
  const stroke = (g: (e: React.PointerEvent) => void) => ({ onPointerDown: (e: React.PointerEvent) => { store.begin(); e.currentTarget.setPointerCapture(e.pointerId); last.current = null; g(e); }, onPointerMove: g, onPointerUp: () => store.end(), onPointerCancel: () => store.end() });
  const add = () => { store.edit(() => { const d = new Float32Array(t.data.length + SIZE); d.set(t.data.subarray(0, (f + 1) * SIZE)); d.set(cyc, (f + 1) * SIZE); d.set(t.data.subarray((f + 1) * SIZE), (f + 2) * SIZE); commit(d, t.frames + 1); }); setFrame(f + 1); };
  const cutOut = () => { if (cut?.mode === "manual" && cut.marks.length === t.frames) set({ marks: positions(cut).filter((_, k) => k !== f) }); else store.edit(() => { const d = new Float32Array(t.data.length - SIZE); d.set(t.data.subarray(0, f * SIZE)); d.set(t.data.subarray((f + 1) * SIZE), f * SIZE); commit(d, t.frames - 1); }); setFrame(Math.max(0, f - 1)); };
  const fileButton = (n: string, big = false) => <label className={big ? "file primary" : "file"}>{n}<input type="file" accept="audio/*,.wav,.mp3,.aif,.aiff,.m4a" onChange={(e) => { load(e.target.files?.[0]); e.target.value = ""; }} /></label>;
  const box = (title: string, body: ReactNode, cls = "", extra?: ReactNode) => <section className={"part " + cls}><h3>{title}{extra}</h3>{body}</section>;
  return (
    <Sheet title="Wavetable editor" onClose={onClose} className="wt-sheet">
      <div className={"wt" + (drop.over ? " dropping" : "")} {...drop.props}>
        <DropHint show={drop.over} />
        <div className="wt-bar"><div className="segments" role="radiogroup" aria-label="User table">{[0, 1].map((s) => <button key={s} aria-checked={slot === s} role="radio" onClick={() => { setSlot(s); setFrame(0); setBusy(""); }}>User {"AB"[s]}</button>)}</div><b className="wt-name">{t.name}</b><button className="soft" onClick={() => audio.preview(48, 1.6, false)}><Icon name="play" />Listen</button></div>
        {w && cut ? box("Original sample", <SampleView slot={slot} frame={f} onFrame={setFrame} change={change} />, "", <span>{(w.sample.data.length / w.sample.rate).toFixed(2)} s, {w.sample.pitched ? `${w.sample.root.toFixed(1)} Hz (${noteName(Math.round(69 + 12 * Math.log2(w.sample.root / 440)))})` : "no clear pitch"}</span>)
          : <div className="drop-zone"><Icon name="drop" /><b>{wide ? "Drop a sample here" : "Import a sample"}</b><span>WAV, AIFF or MP3. SINGULAR finds its pitch and cuts it into frames. You can also draw below.</span>{fileButton("Choose a file", true)}</div>}
        <p className="wt-status" role="status">{busy}</p>
        <div className="wt-grid">
          {w && cut && box("Frame extraction", <div className="wt-cut">
            <Pick label="Method" value={cut.mode} options={[["pitch", "Cycles"], ["slices", "Slices"], ["manual", "Manual"]]} onChange={(mode) => set({ mode, marks: mode === "manual" ? positions(cut) : cut.marks })} />
            {cut.mode === "manual" ? <p className="hint">Tap the waveform to add a frame, drag a marker to move it.</p> : <Slide label="Frames" value={cut.frames} min={1} max={MAX_FRAMES} step={1} show={String(cut.frames)} onChange={(frames) => change({ frames })} />}
            <Slide label="Pitch correction" value={cut.tune} min={-12} max={12} step={0.05} show={`${cut.tune > 0 ? "+" : ""}${cut.tune.toFixed(2)} st`} onChange={(tune) => change({ tune })} />
            <Slide label="Loop blend" value={cut.loop} min={0} max={1} show={Math.round(cut.loop * 100) + "%"} onChange={(loop) => change({ loop })} />
            <Slide label="Smoothing" value={cut.smooth} min={0} max={1} show={Math.round(cut.smooth * 100) + "%"} onChange={(smooth) => change({ smooth })} />
            <Pick label="Phase" value={cut.phase} options={[["free", "Free"], ["zero", "Zero cross"], ["align", "Aligned"]]} onChange={(phase) => set({ phase })} />
            <Pick label="Normalize" value={cut.level} options={[["frame", "Each frame"], ["table", "Whole table"]]} onChange={(level) => set({ level })} />
          </div>, "", fileButton("Replace"))}
          {box("Generated frames", <><FramesView slot={slot} osc={osc} t={t} /><div className="scan"><Scan osc={osc} /></div></>, "", <span>{t.frames} frame{t.frames > 1 ? "s" : ""}</span>)}
          {box(`Frame ${f + 1}`, <><canvas ref={wave} className="draw" role="img" aria-label="One cycle, draw to edit" {...stroke(paint)} /><div className="harm-head"><span>Harmonics 1 to {HARMONICS}</span><button className="toggle" role="switch" aria-checked={all} onClick={() => setAll(!all)}><i />Edit all frames</button></div><canvas ref={harm} className="harm" role="img" aria-label="Harmonics, draw to edit" {...stroke(bend)} /></>)}
        </div>
        <Strip t={t} f={f} onPick={setFrame} />
        <div className="buttons">
          <button disabled={t.frames >= MAX_FRAMES} onClick={add}><Icon name="plus" />Frame</button><button disabled={t.frames < 2} onClick={cutOut}><Icon name="trash" />Frame</button>
          <button onClick={() => each((c) => shape(c, 0.55, false))}>Smooth</button><button onClick={() => each((c) => shape(c, 0, true))}>Align phase</button><button onClick={() => each((c) => normalise(c, "frame"))}>Normalize</button>
          <button onClick={() => each((c) => { c.fill(0); setHarmonics(c, new Map(Array.from({ length: 6 }, (_, k) => [k ? 1 + Math.floor(Math.random() * 20) : 0, (0.15 + Math.random() * 0.6) / (1 + k * 0.6)] as [number, number]))); normalise(c, "frame"); })}>Random harmonics</button>
          <button onClick={() => { const src = viewTable(store.get(idx(`osc${osc}.tableA`)), store.get(idx(`osc${osc}.position`)), SIZE); each((c) => { c.set(src); normalise(c, "frame"); }); }}>Copy current wave</button>
        </div>
      </div>
    </Sheet>
  );
}
