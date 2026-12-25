// The wavetable studio: draw, compute, layer and reshape frames, or cut them out of a recording.
import { useEffect, useMemo, useRef, useState, type ReactNode } from "react";
import { audio } from "../engine/audio";
import { FIRST_USER, USER_TABLES, idx, isUserTable, noteName, table as info, viewOsc, viewTable, type UserTable } from "../engine/core";
import { HARMONICS, MAX_FRAMES, SIZE, buildTable, harmonics, hzAt, newCut, normalise, phasesOf, positions, readSample, setHarmonics, setPhases, shape, type Cut, type Sample } from "../engine/sample";
import { BLENDS, FORMULAS, FORMULA_HELP, PATHS, STEPS, brush, combine, fromFm, fromFormula, fromPartials, hash, interpolate, moveFrame, reverseFrames, runStep, spectrumMap, type Between, type Blend, type FmSettings, type Partials, type Path } from "../engine/shapes";
import { store, useTopic } from "../state/store";
import { readTableFile, tables } from "../state/tables";
import { Knob } from "../ui/Knob";
import { Icon, Sheet } from "../ui/controls";
import { ridges } from "../ui/art";
import { COLORS, useCanvas, useWide } from "../ui/frame";

const clamp = (v: number, a: number, b: number) => Math.min(b, Math.max(a, v));
/** Where a new table starts: the one the oscillator plays, or one cycle of its wave. */
function start(osc: number): UserTable {
  const wave = store.get(idx(`osc${osc}.wave`)), t = store.get(idx(`osc${osc}.tableA`)); tables.open();
  if (wave === 6 && !isUserTable(t)) return { ...tables.full(tables.factory.find((i) => i.index === t)!) };
  const d = wave === 6 ? Float32Array.from({ length: SIZE }, (_, i) => Math.sin((2 * Math.PI * i) / SIZE)) : viewOsc(store.values, osc - 1, SIZE); normalise(d, "frame"); return { name: "New table", frames: 1, data: d };
}

// The recordings stay in memory while the interface is open; a preset stores the frames only.
const work: ({ sample: Sample; cut: Cut; made: string } | null)[] = Array(USER_TABLES).fill(null);

/** Which user table an oscillator should fill: the one it already plays, or one that no other oscillator needs. */
export const slotFor = (osc: number) => { const b = store.get(idx(`osc${osc}.tableB`)), a = store.get(idx(`osc${osc}.tableA`)); return isUserTable(a) ? a - FIRST_USER : isUserTable(b) ? b - FIRST_USER : tables.slotFor(osc, "tableA"); };
function assign(osc: number, slot: number) {
  if (store.get(idx(`osc${osc}.tableA`)) !== FIRST_USER + slot && store.get(idx(`osc${osc}.tableB`)) !== FIRST_USER + slot) store.setId(`osc${osc}.tableA`, FIRST_USER + slot);
  store.setId(`osc${osc}.wave`, 6); store.setId(`osc${osc}.on`, 1);
}
function rebuild(slot: number) { const w = work[slot]; if (w) { const t = buildTable(w.sample, w.cut); w.made = t.name; store.setTable(slot, t); } }
export async function importSample(osc: number, slot: number, file: File) {
  const ready = await readTableFile(file); // a wavetable from another synthesizer keeps its frames as they are
  if (ready) { work[slot] = null; store.edit(() => { assign(osc, slot); store.setTable(slot, ready); }); return; }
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
  const n = Math.min(t.frames, 24), rows = useMemo(() => Array.from({ length: n }, (_, k) => viewTable(FIRST_USER + slot, n > 1 ? k / (n - 1) : 0, 128)), [t, slot, n]), i = idx(`osc${osc}.position`); useTopic("p" + i);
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

/** Frames from left to right, harmonics from bottom to top; paint light in, or take it out. */
const ROWS = 96;
function SpectralMap({ t, f, onPick, commit }: { t: UserTable; f: number; onPick: (f: number) => void; commit: (d: Float32Array) => void }) {
  const [tool, setTool] = useState<"up" | "down">("up"), [size, setSize] = useState(3), map = useMemo(() => spectrumMap(t.data, ROWS), [t]), at = useRef(0);
  const pic = useMemo(() => { const c = document.createElement("canvas"); c.width = t.frames; c.height = ROWS; const g = c.getContext("2d")!, im = g.createImageData(t.frames, ROWS); for (let k = 0; k < t.frames; k++) for (let h = 0; h < ROWS; h++) { const v = clamp((20 * Math.log10(map[k * ROWS + h] + 1e-6) + 60) / 60, 0, 1), o = ((ROWS - 1 - h) * t.frames + k) * 4; im.data[o] = 12 + 190 * v ** 3; im.data[o + 1] = 18 + 222 * v ** 1.3; im.data[o + 2] = 26 + 180 * v; im.data[o + 3] = 255; } g.putImageData(im, 0, 0); return c; }, [map]);
  const ref = useCanvas((c, w, h) => { c.imageSmoothingEnabled = false; c.drawImage(pic, 0, 0, w, h); c.strokeStyle = "#e2fff2"; c.lineWidth = 1.5; const cw = w / t.frames; c.strokeRect(f * cw + 0.75, 0.75, Math.max(2, cw - 1.5), h - 1.5); }, false, [pic, f]);
  const paint = (e: React.PointerEvent) => { if (!e.currentTarget.hasPointerCapture(e.pointerId) || performance.now() - at.current < 24) return; at.current = performance.now(); const r = e.currentTarget.getBoundingClientRect(), k = clamp(Math.floor(((e.clientX - r.left) / r.width) * t.frames), 0, t.frames - 1), h = 1 + clamp(Math.floor((1 - (e.clientY - r.top) / r.height) * ROWS), 0, ROWS - 1); onPick(k); const d = t.data.slice(); brush(d, k, h, size, tool === "up" ? 1 : -1); commit(d); };
  return <><canvas ref={ref} className="harm map" role="img" aria-label="Harmonics of every frame, paint to edit" onPointerDown={(e) => { store.begin(); e.currentTarget.setPointerCapture(e.pointerId); at.current = 0; paint(e); }} onPointerMove={paint} onPointerUp={() => store.end()} onPointerCancel={() => store.end()} />
    <div className="map-tools"><Pick label="Brush" value={tool} options={[["up", "Raise"], ["down", "Lower"]]} onChange={setTool} /><Slide label="Size" value={size} min={1} max={10} step={1} show={String(size)} onChange={setSize} /></div></>;
}

type Tool = "sample" | "formula" | "fm" | "partials" | "layers" | "shape";
const TOOLS: [Tool, string, string][] = [["shape", "Shape", "Fold, distort, bend and filter the frames, with an amount that travels along the table"], ["layers", "Layers", "Combine this table with a basic wave or any other wavetable"], ["formula", "Formula", "Compute the frames from a formula"], ["fm", "FM", "Two operators and feedback"], ["partials", "Additive", "Build the harmonics directly"], ["sample", "Sample", "Cut frames out of a recording"]];
const BASIC: [string, (p: number) => number][] = [["Sine", (p) => Math.sin(2 * Math.PI * p)], ["Triangle", (p) => 1 - 4 * Math.abs(((p + 0.25) % 1) - 0.5)], ["Saw", (p) => 2 * p - 1], ["Square", (p) => (p < 0.5 ? 1 : -1)], ["Noise", (p) => hash(Math.floor(p * 256)) * 2 - 1]];
const pct = (v: number) => Math.round(v * 100) + "%";

export function WavetableEditor({ slot: first, osc, onClose, file, onBrowse }: { slot: number; osc: number; onClose: () => void; file?: File; onBrowse?: () => void }) {
  const wide = useWide(), [slot, setSlot] = useState(first), [frame, setFrame] = useState(0), [busy, setBusy] = useState(""), [all, setAll] = useState(false), [tool, setTool] = useState<Tool>(file ? "sample" : "shape"), [view, setView] = useState<"level" | "phase" | "map">("level"), last = useRef<[number, number] | null>(null); useTopic("tables"); useTopic("history");
  const fresh = useRef<{ slot: number; t: UserTable } | null>(null); if (!store.tables[slot] && fresh.current?.slot !== slot) fresh.current = { slot, t: start(osc) };
  const t = store.tables[slot] ?? fresh.current!.t, f = Math.min(frame, t.frames - 1), w = work[slot] && work[slot]!.made === t.name ? work[slot] : null, cut = w?.cut;
  const load = async (x?: File) => { if (!x) return; setTool("sample"); setBusy("Analysing the sound…"); try { await importSample(osc, slot, x); setFrame(0); setBusy(""); } catch (e) { setBusy((e as Error).message); } };
  useEffect(() => { load(file); }, []); // eslint-disable-line
  const drop = useDrop(load);
  const change = (c: Partial<Cut>) => { const k = work[slot]!; k.cut = { ...k.cut, ...c }; rebuild(slot); }, set = (c: Partial<Cut>) => store.edit(() => change(c));
  const commit = (data: Float32Array, name?: string) => { assign(osc, slot); store.setTable(slot, { ...t, ...(name ? { name } : {}), frames: data.length / SIZE, data }); };
  const each = (g: (cycle: Float32Array) => void) => store.edit(() => { const d = t.data.slice(); for (let k = all ? 0 : f; k <= (all ? t.frames - 1 : f); k++) g(d.subarray(k * SIZE, (k + 1) * SIZE)); commit(d); });

  // ---- tools that recompute from an untouched copy while their controls move
  const base = useRef<{ from: Float32Array; made: Float32Array | null }>({ from: t.data, made: null }); if (base.current.made !== t.data && base.current.from !== t.data) base.current = { from: t.data, made: null };
  const job = useRef(0), remake = (g: (d: Float32Array) => Float32Array) => { cancelAnimationFrame(job.current); job.current = requestAnimationFrame(() => { const d = g(base.current.from); base.current.made = d; commit(d); }); };
  const keep = () => { base.current = { from: t.data, made: null }; };
  const [step, setStep] = useState("fold"), [amt, setAmt] = useState<[number, number]>([0, 0]), [path, setPath] = useState<Path>("line"), shapeWith = (id: string, a: [number, number], p: Path) => { setStep(id); setAmt(a); setPath(p); remake((d) => (a[0] || a[1] ? runStep(d, id, a[0], a[1], p) : d.slice())); };
  const [lay, setLay] = useState({ source: "b:2", how: "mix" as Blend, from: 0, to: 0, path: "line" as Path, ratio: 1, phase: 0 }), layer = (c: Partial<typeof lay>) => { const n = { ...lay, ...c }; setLay(n); const [kind, k] = [n.source[0], n.source.slice(2)], other = kind === "b" ? (() => { const s = Float32Array.from({ length: SIZE }, (_, i) => BASIC[+k][1]((i + 0.5) / SIZE)); return () => s; })() : (() => { const it = tables.all().find((i) => i.key === k); return it ? (u: number) => tables.rows(it, 17, SIZE)[Math.round(u * 16)] : () => new Float32Array(SIZE); })(); remake((d) => (n.from || n.to ? combine(d, other, n.how, n.from, n.to, n.path, n.ratio, n.phase) : d.slice())); };

  // ---- tools that write the whole table
  const [count, setCount] = useState(t.frames > 1 ? t.frames : 32), [text, setText] = useState(FORMULAS[0][1]), [wrong, setWrong] = useState("");
  const formula = (s: string, n = count) => { setText(s); try { const d = fromFormula(s, n); setWrong(""); commit(d, "Formula"); } catch (e) { setWrong((e as Error).message); } };
  const [fm, setFm] = useState<FmSettings>({ ratio: 2, ratio2: 3, from: 0, to: 3, second: 0, feedback: 0, path: "line" }), doFm = (c: Partial<FmSettings>, n = count) => { const s = { ...fm, ...c }; setFm(s); commit(fromFm(s, n), "FM"); };
  const [pa, setPa] = useState<Partials>({ count: 8, slope: 1, odd: 0, comb: 0, spread: 0 }), [pb, setPb] = useState<Partials>({ count: 90, slope: 0.7, odd: 0, comb: 0.5, spread: 0 }), [pp, setPp] = useState<Path>("line"), [end, setEnd] = useState<"a" | "b">("a");
  const add_ = (c: Partial<Partials>, p = pp, n = count) => { const a = end === "a" ? { ...pa, ...c } : pa, b = end === "b" ? { ...pb, ...c } : pb; setPa(a); setPb(b); setPp(p); commit(fromPartials(a, b, p, n), "Additive"); };

  const cyc = t.data.subarray(f * SIZE, (f + 1) * SIZE), bars = useMemo(() => harmonics(cyc), [t, f]), phases = useMemo(() => (view === "phase" ? phasesOf(cyc) : []), [t, f, view]), H = (a: number) => clamp((20 * Math.log10(a + 1e-6) + 54) / 54, 0, 1), unH = (y: number) => (y < 0.015 ? 0 : Math.pow(10, (y * 54 - 54) / 20));
  const wave = useCanvas((c, cw, h) => {
    const m = h / 2; c.strokeStyle = "rgba(140,190,180,.18)"; c.lineWidth = 1; for (let k = 0; k <= 8; k++) { c.beginPath(); c.moveTo((k / 8) * cw, 0); c.lineTo((k / 8) * cw, h); c.stroke(); } c.beginPath(); c.moveTo(0, m); c.lineTo(cw, m); c.stroke();
    if (t.frames > 1) for (const [k, col] of [[f - 1, "#58b4e855"], [f + 1, "#8f84e855"]] as const) if (k >= 0 && k < t.frames) { c.beginPath(); for (let i = 0; i < SIZE; i += 4) c[i ? "lineTo" : "moveTo"]((i / (SIZE - 1)) * cw, m - t.data[k * SIZE + i] * m * 0.92); c.strokeStyle = col; c.lineWidth = 1.3; c.stroke(); }
    c.beginPath(); for (let i = 0; i < SIZE; i++) c[i ? "lineTo" : "moveTo"]((i / (SIZE - 1)) * cw, m - cyc[i] * m * 0.92); c.strokeStyle = COLORS.osc; c.lineWidth = 2.4; c.shadowColor = COLORS.osc; c.shadowBlur = 12; c.stroke(); c.shadowBlur = 0;
  }, false, [t, f]);
  const harm = useCanvas((c, cw, h) => {
    const b = cw / HARMONICS;
    if (view === "phase") { c.strokeStyle = "rgba(140,190,180,.25)"; c.beginPath(); c.moveTo(0, h / 2); c.lineTo(cw, h / 2); c.stroke(); phases.forEach((p, k) => { const y = h / 2 - (p / Math.PI) * (h / 2 - 3), on = H(bars[k]); c.globalAlpha = 0.2 + 0.8 * on; c.fillStyle = k % 2 ? COLORS.alt : COLORS.osc; c.fillRect(k * b + 1, Math.min(y, h / 2), b - 2, Math.max(1.5, Math.abs(y - h / 2))); }); c.globalAlpha = 1; return; }
    bars.forEach((a, k) => { const v = H(a) * (h - 4); c.fillStyle = "rgba(140,190,180,.05)"; c.fillRect(k * b + 0.5, 0, b - 1, h); const g = c.createLinearGradient(0, h - v, 0, h); g.addColorStop(0, "#c9ffe6"); g.addColorStop(0.15, k % 2 ? COLORS.alt : COLORS.osc); g.addColorStop(1, "#1d4c40"); c.fillStyle = g; c.fillRect(k * b + 1, h - v, b - 2, v); });
  }, false, [bars, phases, view]);
  const paint = (e: React.PointerEvent) => {
    if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
    const r = e.currentTarget.getBoundingClientRect(), x = clamp(Math.round(((e.clientX - r.left) / r.width) * SIZE), 0, SIZE - 1), y = clamp((0.5 - (e.clientY - r.top) / r.height) * 2 * 1.087, -1, 1), [px, py] = last.current ?? [x, y], d = t.data.slice(), n = Math.max(1, Math.abs(x - px));
    for (let q = all ? 0 : f; q <= (all ? t.frames - 1 : f); q++) for (let k = 0; k <= n; k++) d[q * SIZE + Math.round(px + ((x - px) * k) / n)] = py + ((y - py) * k) / n; last.current = [x, y]; commit(d);
  };
  const bend = (e: React.PointerEvent) => {
    if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
    const r = e.currentTarget.getBoundingClientRect(), k = clamp(Math.floor(((e.clientX - r.left) / r.width) * HARMONICS), 0, HARMONICS - 1), y = clamp(1 - (e.clientY - r.top) / r.height, 0, 1), [pk, py] = last.current ?? [k, y], edits = new Map<number, number>(), n = Math.max(1, Math.abs(k - pk));
    for (let q = 0; q <= n; q++) { const v = py + ((y - py) * q) / n; edits.set(Math.round(pk + ((k - pk) * q) / n), view === "phase" ? (v * 2 - 1) * Math.PI : unH(v)); } last.current = [k, y];
    const d = t.data.slice(); for (let q = all ? 0 : f; q <= (all ? t.frames - 1 : f); q++) (view === "phase" ? setPhases : setHarmonics)(d.subarray(q * SIZE, (q + 1) * SIZE), edits); commit(d);
  };
  const stroke = (g: (e: React.PointerEvent) => void) => ({ onPointerDown: (e: React.PointerEvent) => { store.begin(); e.currentTarget.setPointerCapture(e.pointerId); last.current = null; g(e); }, onPointerMove: g, onPointerUp: () => store.end(), onPointerCancel: () => store.end() });
  const add = () => { store.edit(() => { const d = new Float32Array(t.data.length + SIZE); d.set(t.data.subarray(0, (f + 1) * SIZE)); d.set(cyc, (f + 1) * SIZE); d.set(t.data.subarray((f + 1) * SIZE), (f + 2) * SIZE); commit(d); }); setFrame(f + 1); };
  const cutOut = () => { if (cut?.mode === "manual" && cut.marks.length === t.frames) set({ marks: positions(cut).filter((_, k) => k !== f) }); else store.edit(() => { const d = new Float32Array(t.data.length - SIZE); d.set(t.data.subarray(0, f * SIZE)); d.set(t.data.subarray((f + 1) * SIZE), f * SIZE); commit(d); }); setFrame(Math.max(0, f - 1)); };
  const [between, setBetween] = useState<Between>("spectral"), refill = (n: number, how = between) => store.edit(() => { commit(interpolate(t.data, n, how)); setFrame(Math.round((f / Math.max(1, t.frames - 1)) * (n - 1))); });
  const move = (d: number) => { store.edit(() => commit(moveFrame(t.data, f, f + d))); setFrame(f + d); };
  const [name, setName] = useState<string | null>(null), saveAs = async () => { const n = (name ?? t.name).trim().slice(0, 40) || "My table"; store.edit(() => { assign(osc, slot); store.setTable(slot, { ...t, name: n }); }); if (work[slot]) work[slot]!.made = n; await tables.save({ ...t, name: n }, n); setName(null); store.say(`${n} saved in My tables.`); };
  const fileButton = (n: string, big = false) => <label className={big ? "file primary" : "file"}>{n}<input type="file" accept="audio/*,.wav,.mp3,.aif,.aiff,.m4a" onChange={(e) => { load(e.target.files?.[0]); e.target.value = ""; }} /></label>;
  const box = (title: string, body: ReactNode, cls = "", extra?: ReactNode) => <section className={"part " + cls}><h3>{title}{extra}</h3>{body}</section>;
  const frames = (g: (n: number) => void) => <Slide label="Frames" value={count} min={1} max={MAX_FRAMES} step={1} show={String(count)} onChange={(n) => { setCount(n); g(n); }} />;
  const pathPick = (v: Path, g: (p: Path) => void) => <label className="choice"><span>Travel along the table</span><select value={v} onChange={(e) => { const p = e.target.value as Path; store.edit(() => g(p)); }}>{PATHS.map(([k, n]) => <option key={k} value={k}>{n}</option>)}</select></label>;
  const part = (label: string, k: keyof Partials, min: number, max: number, show: (v: number) => string, st?: number) => <Slide label={label} value={(end === "a" ? pa : pb)[k]} min={min} max={max} step={st} show={show((end === "a" ? pa : pb)[k])} onChange={(v) => add_({ [k]: v })} />;

  const panel = tool === "sample" ? (w && cut ? <><SampleView slot={slot} frame={f} onFrame={setFrame} change={change} /><p className="hint">{(w.sample.data.length / w.sample.rate).toFixed(2)} s, {w.sample.pitched ? `${w.sample.root.toFixed(1)} Hz (${noteName(Math.round(69 + 12 * Math.log2(w.sample.root / 440)))})` : "no clear pitch"} {fileButton("Replace")}</p>
      <Pick label="Method" value={cut.mode} options={[["pitch", "Cycles"], ["slices", "Slices"], ["manual", "Manual"]]} onChange={(mode) => set({ mode, marks: mode === "manual" ? positions(cut) : cut.marks })} />
      {cut.mode === "manual" ? <p className="hint">Tap the waveform to add a frame, drag a marker to move it.</p> : <Slide label="Frames" value={cut.frames} min={1} max={MAX_FRAMES} step={1} show={String(cut.frames)} onChange={(frames) => change({ frames })} />}
      <Slide label="Pitch correction" value={cut.tune} min={-12} max={12} step={0.05} show={`${cut.tune > 0 ? "+" : ""}${cut.tune.toFixed(2)} st`} onChange={(tune) => change({ tune })} />
      <Slide label="Loop blend" value={cut.loop} min={0} max={1} show={pct(cut.loop)} onChange={(loop) => change({ loop })} /><Slide label="Smoothing" value={cut.smooth} min={0} max={1} show={pct(cut.smooth)} onChange={(smooth) => change({ smooth })} />
      <Pick label="Phase" value={cut.phase} options={[["free", "Free"], ["zero", "Zero cross"], ["align", "Aligned"]]} onChange={(phase) => set({ phase })} /><Pick label="Normalize" value={cut.level} options={[["frame", "Each frame"], ["table", "Whole table"]]} onChange={(level) => set({ level })} /></>
      : <div className="drop-zone"><Icon name="drop" /><b>{wide ? "Drop a sample here" : "Import a sample"}</b><span>WAV, AIFF or MP3. SINGULAR finds its pitch and cuts it into frames. Wavetable files from other synthesizers keep their frames.</span>{fileButton("Choose a file", true)}</div>)
    : tool === "shape" ? <><div className="steps">{(["Shape", "Phase", "Spectrum"] as const).map((g) => <div key={g} role="group" aria-label={g}><span>{g}</span>{Object.entries(STEPS).filter(([, s]) => s.group === g).map(([k, s]) => <button key={k} aria-pressed={step === k} title={s.about} onClick={() => { keep(); setStep(k); setAmt([0, 0]); }}>{s.name}</button>)}</div>)}</div>
      <p className="hint">{STEPS[step].about}.</p>
      <Slide label={t.frames > 1 ? "Amount at the first frame" : "Amount"} value={amt[0]} min={0} max={1} show={pct(amt[0])} onChange={(v) => shapeWith(step, [v, t.frames > 1 ? amt[1] : v], path)} />{t.frames > 1 && <><Slide label="Amount at the last frame" value={amt[1]} min={0} max={1} show={pct(amt[1])} onChange={(v) => shapeWith(step, [amt[0], v], path)} />{pathPick(path, (p) => shapeWith(step, amt, p))}</>}
      {t.frames < 2 && <button className="soft" onClick={() => refill(32)}>Make 32 frames, to shape it over time</button>}
      <button className="soft" disabled={!amt[0] && !amt[1]} onClick={() => { keep(); setAmt([0, 0]); }}><Icon name="plus" />Keep, and add another step</button></>
    : tool === "layers" ? <><label className="choice"><span>Second layer</span><select value={lay.source} onChange={(e) => { const v = e.target.value; store.edit(() => layer({ source: v })); }}><optgroup label="Basic waves">{BASIC.map(([n], k) => <option key={n} value={"b:" + k}>{n}</option>)}</optgroup>{["My tables", ...new Set(tables.factory.map((i) => i.category))].map((c) => { const l = tables.all().filter((i) => i.category === c); return l.length > 0 && <optgroup key={c} label={c}>{l.map((i) => <option key={i.key} value={"t:" + i.key}>{i.name}</option>)}</optgroup>; })}</select></label>
      <label className="choice"><span>Combine by</span><select value={lay.how} onChange={(e) => { const how = e.target.value as Blend; store.edit(() => layer({ how })); }}>{BLENDS.map(([k, n]) => <option key={k} value={k}>{n}</option>)}</select></label>
      <Slide label={t.frames > 1 ? "Amount at the first frame" : "Amount"} value={lay.from} min={0} max={1} show={pct(lay.from)} onChange={(from) => layer(t.frames > 1 ? { from } : { from, to: from })} />{t.frames > 1 && <><Slide label="Amount at the last frame" value={lay.to} min={0} max={1} show={pct(lay.to)} onChange={(to) => layer({ to })} />{pathPick(lay.path, (path) => layer({ path }))}</>}
      <Slide label="Harmonic of the layer" value={lay.ratio} min={1} max={12} step={1} show={lay.ratio + "x"} onChange={(ratio) => layer({ ratio })} /><Slide label="Phase of the layer" value={lay.phase} min={0} max={1} show={Math.round(lay.phase * 360) + "°"} onChange={(phase) => layer({ phase })} />
      <button className="soft" disabled={!lay.from && !lay.to} onClick={() => { keep(); setLay({ ...lay, from: 0, to: 0 }); }}><Icon name="plus" />Keep, and add another layer</button></>
    : tool === "formula" ? <><label className="choice"><span>Examples</span><select value="" onChange={(e) => { const v = e.target.value; if (v) store.edit(() => formula(v)); }}><option value="">Choose…</option>{FORMULAS.map(([n, s]) => <option key={n} value={s}>{n}</option>)}</select></label>
      <label className="field"><span>Formula</span><textarea rows={3} spellCheck={false} autoCapitalize="none" value={text} onFocus={() => store.begin()} onBlur={() => store.end()} onKeyDown={(e) => e.stopPropagation()} onChange={(e) => formula(e.target.value)} /></label>{wrong && <p className="error" role="alert">{wrong}</p>}<p className="hint">{FORMULA_HELP}</p>{frames((n) => formula(text, n))}</>
    : tool === "fm" ? <><Slide label="Modulator ratio" value={fm.ratio} min={1} max={16} step={1} show={fm.ratio + " : 1"} onChange={(ratio) => doFm({ ratio })} /><Slide label="Depth at the first frame" value={fm.from} min={0} max={12} show={fm.from.toFixed(1)} onChange={(from) => doFm({ from })} /><Slide label="Depth at the last frame" value={fm.to} min={0} max={12} show={fm.to.toFixed(1)} onChange={(to) => doFm({ to })} />
      <Slide label="Second modulator ratio" value={fm.ratio2} min={1} max={16} step={1} show={fm.ratio2 + " : 1"} onChange={(ratio2) => doFm({ ratio2 })} /><Slide label="Second modulator depth" value={fm.second} min={0} max={1.5} show={pct(fm.second / 1.5)} onChange={(second) => doFm({ second })} /><Slide label="Feedback" value={fm.feedback} min={0} max={1.2} show={pct(fm.feedback / 1.2)} onChange={(feedback) => doFm({ feedback })} />{pathPick(fm.path, (path) => doFm({ path }))}{frames((n) => doFm({}, n))}</>
    : <><Pick label="Harmonics of" value={end} options={[["a", "First frame"], ["b", "Last frame"]]} onChange={setEnd} />{part("Number of harmonics", "count", 1, 300, (v) => String(Math.round(v)))}{part("Slope", "slope", 0, 2.5, (v) => (v * 6).toFixed(1) + " dB/oct")}{part("Odd only", "odd", 0, 1, pct)}{part("Gaps", "comb", 0, 1, pct)}{part("Phase spread", "spread", 0, 1, pct)}{pathPick(pp, (p) => add_({}, p))}{frames((n) => add_({}, pp, n))}</>;

  return (
    <Sheet title="Wavetable studio" onClose={onClose} className="wt-sheet studio">
      <div className={"wt" + (drop.over ? " dropping" : "")} {...drop.props}>
        <DropHint show={drop.over} />
        <div className="wt-bar"><div className="segments" role="radiogroup" aria-label="User table">{Array.from({ length: USER_TABLES }, (_, s) => <button key={s} aria-checked={slot === s} role="radio" aria-label={`User table ${"ABCDEF"[s]}`} title={store.tables[s]?.name ?? "Empty"} onClick={() => { setSlot(s); setFrame(0); setBusy(""); setName(null); }}>{"ABCDEF"[s]}{store.tables[s] && <i />}</button>)}</div>
          <input className="wt-name" aria-label="Table name" value={name ?? t.name} maxLength={40} onChange={(e) => setName(e.target.value)} onKeyDown={(e) => e.stopPropagation()} />
          <button className="soft" onClick={() => audio.preview(48, 1.6, false)}><Icon name="play" />Listen</button><button className="icon small" aria-label="Undo" disabled={!store.canUndo} onClick={() => store.undo()}><Icon name="undo" /></button><button className="icon small" aria-label="Redo" disabled={!store.canRedo} onClick={() => store.redo()}><Icon name="redo" /></button>
          <button className="soft" onClick={saveAs}><Icon name="save" />Save</button><button className="soft" onClick={() => tables.export({ ...t, name: name ?? t.name })}><Icon name="share" />WAV</button>{onBrowse && <button className="soft" onClick={onBrowse}><Icon name="open" />Library</button>}</div>
        <p className="wt-status" role="status">{busy}</p>
        <div className="studio-grid">
          <section className="part tool"><div className="tool-tabs" role="tablist">{TOOLS.map(([k, n, about]) => <button key={k} role="tab" aria-selected={tool === k} title={about} onClick={() => { keep(); setAmt([0, 0]); setLay((l) => ({ ...l, from: 0, to: 0 })); setTool(k); }}>{n}</button>)}</div><div className="wt-cut">{panel}</div></section>
          {box(`Frame ${f + 1} of ${t.frames}`, <><canvas ref={wave} className="draw" role="img" aria-label="One cycle, draw to edit" {...stroke(paint)} />
            <div className="harm-head"><div className="segments" role="radiogroup" aria-label="Harmonics">{([["level", "Harmonics"], ["phase", "Phases"], ["map", "All frames"]] as const).map(([k, n]) => <button key={k} role="radio" aria-checked={view === k} onClick={() => setView(k)}>{n}</button>)}</div><button className="toggle" role="switch" aria-checked={all} onClick={() => setAll(!all)}><i />Edit all frames</button></div>
            {view === "map" ? <SpectralMap t={t} f={f} onPick={setFrame} commit={(d) => commit(d)} /> : <canvas key="h" ref={harm} className="harm" role="img" aria-label={view === "phase" ? "Phases, draw to edit" : "Harmonics, draw to edit"} {...stroke(bend)} />}
            <div className="buttons"><button onClick={() => each((c) => shape(c, 0.45, false))}>Smooth</button><button onClick={() => each((c) => shape(c, 0, true))}>Align phase</button><button onClick={() => each((c) => normalise(c, "frame"))}>Normalize</button><button onClick={() => each((c) => { c.fill(0); setHarmonics(c, new Map(Array.from({ length: 6 }, (_, k) => [k ? 1 + Math.floor(Math.random() * 20) : 0, (0.15 + Math.random() * 0.6) / (1 + k * 0.6)] as [number, number]))); normalise(c, "frame"); })}><Icon name="dice" />Harmonics</button></div></>, "centre")}
          {box("Table", <><FramesView slot={slot} osc={osc} t={t} /><div className="scan"><Scan osc={osc} /></div>
            <div className="fill"><Slide label="Number of frames" value={t.frames} min={1} max={MAX_FRAMES} step={1} show={String(t.frames)} onChange={(n) => { if (n !== t.frames) refill(n); }} /><Pick label="In between" value={between} options={[["spectral", "Morph"], ["fade", "Fade"], ["steps", "Steps"]]} onChange={setBetween} /></div></>)}
        </div>
        <Strip t={t} f={f} onPick={setFrame} />
        <div className="buttons frame-tools">
          <button disabled={t.frames >= MAX_FRAMES} onClick={add}><Icon name="plus" />Frame</button><button disabled={t.frames < 2} onClick={cutOut}><Icon name="trash" />Frame</button><button disabled={!f} onClick={() => move(-1)}><Icon name="prev" />Move</button><button disabled={f >= t.frames - 1} onClick={() => move(1)}>Move<Icon name="next" /></button><button disabled={t.frames < 2} onClick={() => store.edit(() => commit(reverseFrames(t.data)))}>Reverse order</button>
          <button onClick={() => { const src = viewTable(store.get(idx(`osc${osc}.tableB`)), store.get(idx(`osc${osc}.position`)), SIZE); each((c) => { c.set(src); normalise(c, "frame"); }); }}>Copy from table B</button><button onClick={() => { store.edit(() => commit(Float32Array.from({ length: SIZE }, (_, i) => Math.sin((2 * Math.PI * i) / SIZE) * 0.95), "New table")); setFrame(0); }}><Icon name="init" />Start from a sine</button>
        </div>
      </div>
    </Sheet>
  );
}
