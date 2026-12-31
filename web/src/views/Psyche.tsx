// The three stages after the effects: Psychedelic Engine, Time & Volume patterns, Random Trigger.
import { useEffect, useRef, useState } from "react";
import { audio } from "../engine/audio";
import { P, format, idx, viewTriggers, type TriggerEvent } from "../engine/core";
import { store, useParam, useTopic } from "../state/store";
import { Knob } from "../ui/Knob";
import { menuAt } from "../ui/menu";
import { Choice, Icon, Pod, Row, Segments, Toggle } from "../ui/controls";
import { grid } from "../ui/art";
import { COLORS, onFrame, reducedMotion, useCanvas, useWide } from "../ui/frame";
import { CELLS, LENGTHS, TIME, VOLUME, applyTime, applyVolume, capture, cell, dice, recall, rotate, type Kind } from "../ui/patterns";

export const STAGES = ["psy.on", "warp.on", "trig.on"];

/** The large switch of a stage: its halo follows what the stage is doing. */
export function Activate({ id, name, level }: { id: string; name: string; level: () => number }) {
  const [on, set] = useParam(id), ref = useRef<HTMLButtonElement>(null);
  useEffect(() => { let v = 0; return onFrame(() => { const l = level(); v += (l - v) * (l > v ? 0.5 : 0.08); ref.current?.style.setProperty("--act", v.toFixed(3)); }); }, []);
  return <button ref={ref} className="activate" data-p={idx(id)} role="switch" aria-checked={on > 0.5} aria-label={name} onClick={() => set(on > 0.5 ? 0 : 1)}><i><Icon name="power" /></i><b>{name}</b><span>{on > 0.5 ? "Active" : "Off"}</span></button>;
}

// ==================================================================== Psychedelic Engine
const CHARACTERS = [["Forest", "Rolling comb and breathing filter"], ["Dark", "Low growl, heavy drive"], ["Organic", "Drifting resonance, living texture"], ["Acid", "Squelching stepped resonance"], ["Alien", "Metallic FM and ring tones"], ["Chaotic", "Everything moves at once"]];
const PETALS = [6, 4, 5, 8, 7, 9], TWIST = [0.35, 0.2, 0.55, 0.7, 1.1, 1.7];

function Mandala() {
  const [on] = useParam("psy.on"), [ch] = useParam("psy.character"), wave = useRef(new Float32Array(1024)), heat = useRef(0);
  const ref = useCanvas((c, w, h, t) => {
    const cx = w / 2, cy = h / 2, R = Math.min(w * 0.36, h * 0.47), live = on > 0.5, amt = live ? store.get(idx("psy.intensity")) : 0, mix = live ? store.get(idx("psy.mix")) : 0;
    const act = audio.meta(8), beat = audio.meta(14), still = reducedMotion(), turn = still ? 0 : live ? beat * 0.09 * TWIST[ch] + t / 26000 : 0, pulse = live && !still ? Math.pow(1 - (beat % 1), 3) * Math.min(1, act * 2) : 0;
    heat.current += (act - heat.current) * 0.15; const d = wave.current;
    if (audio.analyser && live) audio.analyser.getFloatTimeDomainData(d as Float32Array<ArrayBuffer>); else d.fill(0);
    const glow = c.createRadialGradient(cx, cy, 0, cx, cy, R * 1.9); glow.addColorStop(0, `rgba(95,240,182,${live ? 0.12 + 0.3 * heat.current : 0.03})`); glow.addColorStop(0.5, `rgba(143,132,232,${live ? 0.05 + 0.14 * heat.current : 0})`); glow.addColorStop(1, "transparent"); c.fillStyle = glow; c.fillRect(0, 0, w, h);
    c.lineJoin = "round"; const n = PETALS[ch], cuts = [audio.meta(9), audio.meta(10)];
    // interlaced circles, as engraved on the forehead of the skull
    c.lineWidth = 1; for (let k = 0; k < n; k++) { const a = turn * 0.5 + (k / n) * Math.PI * 2; c.strokeStyle = live ? "rgba(140,190,180,.2)" : "rgba(140,190,180,.12)"; c.beginPath(); c.arc(cx + Math.cos(a) * R * 0.5, cy + Math.sin(a) * R * 0.5, R * 0.5, 0, 7); c.stroke(); }
    for (let r = 0; r < 7; r++) {
      const f = r / 6, base = R * (0.2 + 0.72 * f), dir = r % 2 ? -1 : 1, dep = (0.05 + 0.2 * amt) * (1 - 0.45 * f);
      c.beginPath();
      for (let i = 0; i <= 240; i++) {
        const u = i / 240, a = u * Math.PI * 2, s = d[(i % 240) * 4] * (1 - Math.abs(2 * u - 1) ** 6);
        const q = base * (1 + dep * Math.sin(n * (a + turn * dir) + f * 5) + dep * 0.55 * amt * Math.sin(2 * n * a - turn * 6 * dir) + 0.55 * s * mix + 0.05 * pulse);
        const x = cx + Math.cos(a + turn * dir * 0.6) * q, y = cy + Math.sin(a + turn * dir * 0.6) * q; if (i) c.lineTo(x, y); else c.moveTo(x, y);
      }
      c.closePath(); c.strokeStyle = !live ? `rgba(120,150,146,${0.16 + 0.12 * f})` : r % 3 === 2 ? COLORS.violet : r % 3 === 1 ? COLORS.alt : COLORS.osc;
      c.globalAlpha = live ? 0.4 + 0.5 * Math.min(1, heat.current + 0.25) : 1; c.lineWidth = live ? 1.3 + pulse : 1.1; c.shadowColor = c.strokeStyle as string; c.shadowBlur = live ? 5 + 16 * heat.current : 0; c.stroke(); c.shadowBlur = 0; c.globalAlpha = 1;
    }
    // where the two filters are right now
    if (live) [[-1, COLORS.osc], [1, COLORS.alt]].forEach(([side, color], k) => { const x = cx + (side as number) * (R * 1.22), v = cuts[k]; c.lineCap = "round"; c.lineWidth = 3; c.strokeStyle = "#0b1013"; c.beginPath(); c.moveTo(x, cy + R * 0.7); c.lineTo(x, cy - R * 0.7); c.stroke(); c.strokeStyle = color as string; c.shadowColor = color as string; c.shadowBlur = 9; c.beginPath(); c.moveTo(x, cy + R * 0.7); c.lineTo(x, cy + R * 0.7 - v * R * 1.4); c.stroke(); c.shadowBlur = 0; });
    const eye = c.createRadialGradient(cx, cy, 0, cx, cy, R * 0.2); eye.addColorStop(0, live ? "#e2fff2" : "#53625f"); eye.addColorStop(0.3, live ? "#5ff0b6" : "#2c3836"); eye.addColorStop(1, "transparent"); c.globalAlpha = live ? 0.45 + 0.55 * heat.current : 0.5; c.fillStyle = eye; c.beginPath(); c.arc(cx, cy, R * 0.2, 0, 7); c.fill(); c.globalAlpha = 1;
  }, true, [on, ch]);
  return <canvas ref={ref} className="mandala" role="img" aria-label="Movement of the Psychedelic Engine" />;
}
/** The path the two filters have just taken. */
function Trace() {
  const past = useRef<[number, number][]>([]), [on] = useParam("psy.on");
  const ref = useCanvas((c, w, h) => {
    grid(c, w, h, 8, 3); const p = past.current; if (on > 0.5 && audio.running && audio.meta(9) > 0) p.push([audio.meta(9), audio.meta(10)]); while (p.length > 420) p.shift();
    [COLORS.psy2, COLORS.psy].forEach((color, k) => { c.beginPath(); p.forEach((v, i) => c[i ? "lineTo" : "moveTo"](w - (p.length - i) * (w / 420), h - 5 - clamp((v[1 - k] - 0.25) / 0.65, 0, 1) * (h - 10))); c.strokeStyle = on > 0.5 ? color : "#41504f"; c.lineWidth = 1.8; c.shadowColor = color; c.shadowBlur = on > 0.5 ? 6 : 0; c.stroke(); c.shadowBlur = 0; });
  }, true, [on]);
  return <canvas ref={ref} className="well trace" role="img" aria-label="Filter movement, left and right" />;
}
export function Characters({ id, list }: { id: string; list: string[][] }) {
  const [v, set, i] = useParam(id);
  return <div className={"characters" + (list.length > 6 ? " eight-moods" : "")} data-p={i} role="radiogroup" aria-label="Character">{list.map(([n, what], k) => <button key={n} role="radio" aria-checked={v === k} onClick={() => set(k)}><b>{n}</b><span>{what}</span></button>)}</div>;
}
function PsyPage() {
  const wide = useWide();
  const look = <Pod className="psy-look"><Mandala /><Activate id="psy.on" name="Psychedelic Engine" level={() => audio.meta(8)} /></Pod>;
  const knobs = <><Knob id="psy.intensity" size={wide ? "xl" : "l"} label="Intensity" /><Knob id="psy.mix" size={wide ? "xl" : "l"} label="Mix" /></>;
  const more = <><Knob id="psy.motion" label="Motion" size={wide ? "l" : "m"} title="How far the filter, the stereo image and the rhythm move" /><Knob id="psy.keep" label="Keep Lows" size={wide ? "l" : "m"} title="Everything below this frequency stays untouched, so the bass remains solid" /></>;
  if (wide) return <div className="psy-page">{look}<div className="column"><Pod title="Character"><Characters id="psy.character" list={CHARACTERS} /></Pod><Pod title="Amount"><div className="even">{knobs}{more}<div className="rate"><Choice id="psy.rate" label="Rate, synced to the BPM" /></div></div></Pod><Pod title="Filter movement" className="grow" actions={<span className="legend"><i />Left<i className="r" />Right</span>}><Trace /></Pod></div></div>;
  return <>{look}<Pod title="Character"><Characters id="psy.character" list={CHARACTERS} /></Pod><Pod title="Amount"><Row>{knobs}</Row><Row>{more}<Choice id="psy.rate" label="Rate" /></Row></Pod><Pod title="Filter movement"><Trace /></Pod></>;
}

// ==================================================================== Time & Volume
type Tool = "draw" | "straight" | "repeat" | "reverse" | "half" | "stop" | "step" | "up" | "down";
const TOOLS: Record<Kind, [Tool, string, string][]> = {
  time: [["draw", "Draw", "Draw the timing freely"], ["repeat", "Repeat", "Hold an earlier moment: the height sets how far back"], ["reverse", "Reverse", "Drag over the part to play backwards"], ["half", "Half", "Drag over the part to play at half speed"], ["stop", "Stop", "Drag to slow down to a standstill"], ["straight", "Erase", "Back to normal timing"]],
  volume: [["draw", "Draw", "Draw the level freely"], ["step", "Step", "One level per grid step"], ["up", "Rise", "A rise in each grid step"], ["down", "Fall", "A fall in each grid step"], ["straight", "Erase", "Back to full level"]],
};
const clamp = (v: number, a: number, b: number) => Math.min(b, Math.max(a, v));
const cellsPerStep = () => clamp(Math.round(((4 / [4, 8, 16, 32][store.get(idx("warp.grid"))]) / LENGTHS[store.get(idx("warp.length"))]) * CELLS), 1, CELLS);

function Editor({ kind, tool }: { kind: Kind; tool: Tool }) {
  const time = kind === "time", [deep, setDeep] = useState(16), stroke = useRef<{ x: number; y: number; from: number } | null>(null), range = time ? deep : 1;
  useTopic("any");
  const top = 18, pad = 8;
  const ref = useCanvas((c, w, h) => {
    const step = cellsPerStep(), beats = LENGTHS[store.get(idx("warp.length"))], perBeat = CELLS / beats, cw = w / CELLS, H = h - top - pad, y = (v: number) => (time ? top + (Math.min(v, range) / range) * H : top + (1 - v) * H);
    const on = store.get(idx("warp.on")) > 0.5 && store.get(idx(time ? "warp.timeon" : "warp.volumeon")) > 0.5, col = !on ? "#5b7672" : time ? COLORS.psy : COLORS.psy2, l0 = store.get(idx("warp.loopstart")), l1 = store.get(idx("warp.loopend"));
    c.font = "600 11px Barlow, sans-serif"; c.textAlign = "left";
    for (let k = 0; k < CELLS; k += step) { const b = k % (perBeat * 4) === 0 ? 0.1 : k % perBeat === 0 ? 0.07 : 0.025; c.fillStyle = `rgba(140,190,180,${b})`; c.fillRect(k * cw + 0.75, top, step * cw - 1.5, H); }
    for (let k = 0; k <= 4; k++) { c.strokeStyle = "rgba(140,190,180,.12)"; c.lineWidth = 1; c.beginPath(); c.moveTo(0, top + (k / 4) * H); c.lineTo(w, top + (k / 4) * H); c.stroke(); }
    c.fillStyle = "#8fa3a1"; for (let b = 0; b < beats; b += beats > 8 ? 2 : 1) c.fillText(beats > 4 ? `${1 + Math.floor(b / 4)}.${1 + (b % 4)}` : String(b + 1), b * perBeat * cw + 4, 12);
    if (time) { c.textAlign = "right"; c.fillText("now", w - 5, top + 12); }
    // the curve, then its fill towards the resting position
    const rest = time ? top : top + H; c.beginPath(); c.moveTo(0, rest);
    for (let k = 0; k < CELLS; k++) { c.lineTo(k * cw, y(store.get(cell(kind, 0, k)))); c.lineTo((k + 1) * cw, y(store.get(cell(kind, 1, k)))); }
    c.lineTo(w, rest); c.closePath(); const g = c.createLinearGradient(0, top, 0, top + H); g.addColorStop(0, col + (time ? "14" : "66")); g.addColorStop(1, col + (time ? "55" : "0c")); c.fillStyle = g; c.fill();
    c.beginPath(); let last = NaN;
    for (let k = 0; k < CELLS; k++) { const a = y(store.get(cell(kind, 0, k))), b = y(store.get(cell(kind, 1, k))); if (Math.abs(a - last) < 1) c.lineTo(k * cw, a); else { if (k) { c.stroke(); c.save(); c.globalAlpha = 0.35; c.lineWidth = 1; c.beginPath(); c.moveTo(k * cw, last); c.lineTo(k * cw, a); c.stroke(); c.restore(); } c.beginPath(); c.moveTo(k * cw, a); } c.lineTo((k + 1) * cw, b); last = b; c.strokeStyle = col; c.lineWidth = 2.6; c.lineCap = "round"; c.shadowColor = col; c.shadowBlur = on ? 8 : 0; }
    c.stroke(); c.shadowBlur = 0;
    if (l0 > 0 || l1 < CELLS) { c.fillStyle = "#0a0f12a8"; c.fillRect(0, top, l0 * cw, H); c.fillRect(l1 * cw, top, w - l1 * cw, H); }
    const at = audio.meta(11);
    if (on && at >= 0) { const x = at * cw, v = y(time ? audio.meta(12) : audio.meta(13)); c.fillStyle = "rgba(230,244,239,.7)"; c.fillRect(x - 0.75, top, 1.5, H); c.fillStyle = "#e2fff2"; c.shadowColor = col; c.shadowBlur = 14; c.beginPath(); c.arc(x, v, 4.5, 0, 7); c.fill(); c.shadowBlur = 0; }
  }, true, []);
  const put = (k: number, a: number, b: number) => { const m = time ? CELLS : 1; store.set(cell(kind, 0, k), clamp(a, 0, m)); store.set(cell(kind, 1, k), clamp(b, 0, m)); };
  const paint = (e: React.PointerEvent) => {
    if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
    const r = e.currentTarget.getBoundingClientRect(), s = r.height / e.currentTarget.clientHeight, x = clamp(((e.clientX - r.left) / r.width) * CELLS, 0, CELLS - 0.001), f = clamp((e.clientY - r.top - top * s) / (r.height - (top + pad) * s), 0, 1), y = time ? f * range : 1 - f, step = cellsPerStep();
    const p = (stroke.current ??= { x, y, from: Math.floor(x / step) * step });
    if (tool === "draw") {
      // a straight line from the previous point, written into every cell it crosses
      const [xa, ya, xb, yb] = p.x <= x ? [p.x, p.y, x, y] : [x, y, p.x, p.y], line = (u: number) => (xb - xa < 1e-3 ? y : ya + ((yb - ya) * (clamp(u, xa, xb) - xa)) / (xb - xa));
      for (let k = Math.floor(xa); k <= Math.floor(xb); k++) { const a = k >= xa ? line(k) : store.get(cell(kind, 0, k)), b = k + 1 <= xb ? line(k + 1) : k === Math.floor(x) && p.x <= x ? y : store.get(cell(kind, 1, k)); if (Math.floor(p.x) === Math.floor(x)) put(k, y, y); else put(k, k === Math.floor(xa) && p.x > x ? y : a, b); }
      p.x = x; p.y = y; return;
    }
    const here = Math.floor(x / step) * step;
    if (tool === "reverse" || tool === "half" || tool === "stop") {
      // these grow from where the stroke began
      const from = Math.min(p.from, here), to = Math.min(CELLS, Math.max(p.from, here) + step), n = to - from, bend = (u: number) => (tool === "reverse" ? 2 * u : tool === "half" ? u / 2 : (u * u) / (2 * n));
      for (let k = from; k < to; k++) put(k, bend(k - from), bend(k - from + 1)); return;
    }
    for (let j = 0; j < step && here + j < CELLS; j++) {
      const u = j / step, v = (j + 1) / step;
      if (tool === "repeat") { const back = clamp(Math.round(y / step) * step, step, CELLS); put(here + j, back, back); }
      else if (tool === "step") put(here + j, y, y);
      else if (tool === "up") put(here + j, y * u, y * v);
      else if (tool === "down") put(here + j, y * (1 - u), y * (1 - v));
      else put(here + j, time ? 0 : 1, time ? 0 : 1);
    }
  };
  const done = () => { stroke.current = null; store.end(); };
  return <div className="warp-edit"><canvas ref={ref} {...menuAt((x) => cell(kind, x * CELLS - Math.floor(x * CELLS) > 0.5 ? 1 : 0, Math.min(CELLS - 1, Math.floor(x * CELLS))))} className="well" role="img" aria-label={`${time ? "Time" : "Volume"} curve, draw to edit`} onPointerDown={(e) => { store.begin(); stroke.current = null; e.currentTarget.setPointerCapture(e.pointerId); paint(e); }} onPointerMove={paint} onPointerUp={done} onPointerCancel={done} />
    {time && <button className="zoom" title="How far back the display reaches" onClick={() => setDeep(deep === 32 ? 8 : deep * 2)}>{format(idx("trig1.duration"), (deep / CELLS) * LENGTHS[store.get(idx("warp.length"))])} back<Icon name="zoom" /></button>}</div>;
}
function LoopBar() {
  const [a, , ia] = useParam("warp.loopstart"), [b, , ib] = useParam("warp.loopend"), held = useRef<"a" | "b" | "all" | null>(null), grab = useRef(0);
  const at = (e: React.PointerEvent) => { const r = e.currentTarget.getBoundingClientRect(); return ((e.clientX - r.left) / r.width) * CELLS; };
  const move = (e: React.PointerEvent) => {
    if (!held.current) return; const step = cellsPerStep(), x = Math.round(at(e) / step) * step, lo = store.get(ia), hi = store.get(ib);
    if (held.current === "a") store.set(ia, clamp(x, 0, hi - 1)); else if (held.current === "b") store.set(ib, clamp(x, lo + 1, CELLS)); else { const n = hi - lo, from = clamp(Math.round((at(e) - grab.current) / step) * step, 0, CELLS - n); store.set(ia, from); store.set(ib, from + n); }
  };
  return <div className="loop-bar well" role="group" aria-label={`Active part, from cell ${a + 1} to ${b}`} title="Part of the pattern that plays: drag its ends, or slide it" onPointerDown={(e) => { const x = at(e), da = Math.abs(x - a), db = Math.abs(x - b); held.current = Math.min(da, db) < 1.6 ? (da < db ? "a" : "b") : x > a && x < b ? "all" : da < db ? "a" : "b"; grab.current = x - a; store.begin(); e.currentTarget.setPointerCapture(e.pointerId); move(e); }} onPointerMove={move} onPointerUp={() => { held.current = null; store.end(); }} onPointerCancel={() => { held.current = null; store.end(); }}><i style={{ left: `${(a / CELLS) * 100}%`, width: `${((b - a) / CELLS) * 100}%` }}><span>{b - a === CELLS ? "Whole pattern" : "Active part"}</span></i></div>;
}
const Tools = ({ kind, tool, set }: { kind: Kind; tool: Tool; set: (t: Tool) => void }) => <div className="segments tools-pick" role="radiogroup" aria-label={`${kind} tool`}>{TOOLS[kind].map(([k, n, what]) => <button key={k} role="radio" title={what} aria-checked={tool === k} onClick={() => set(k)}>{n}</button>)}</div>;
const Pick = ({ kind }: { kind: Kind }) => { const list: readonly (readonly [string, ...unknown[]])[] = kind === "time" ? TIME : VOLUME; return <label className="choice"><span>Pattern</span><select aria-label={`${kind} pattern`} value="" onChange={(e) => (kind === "time" ? applyTime : applyVolume)(+e.target.value)}><option value="" disabled>Choose…</option>{list.map(([n], k) => <option key={n} value={k}>{n}</option>)}</select></label>; };
const Moves = ({ kind }: { kind: Kind }) => <><button className="soft square" aria-label={`Shift the ${kind} curve left`} onClick={() => rotate(kind, -cellsPerStep())}><Icon name="prev" /></button><button className="soft square" aria-label={`Shift the ${kind} curve right`} onClick={() => rotate(kind, cellsPerStep())}><Icon name="next" /></button><button className="soft square" aria-label={`New random ${kind} curve`} title="New random curve" onClick={() => dice(kind, cellsPerStep())}><Icon name="dice" /></button></>;
function Mine() {
  useTopic("patterns"); const [name, setName] = useState(""), [held, setHeld] = useState("");
  const save = () => { const n = name.trim() || `Pattern ${store.patterns.length + 1}`; store.setPatterns([...store.patterns.filter((p) => p.name !== n), capture(n)]); setName(""); setHeld(n); store.say(`${n} saved.`); };
  return <div className="mine"><div className="field"><input value={name} maxLength={30} placeholder="Name your pattern" aria-label="Pattern name" onChange={(e) => setName(e.target.value)} onKeyDown={(e) => { e.stopPropagation(); if (e.key === "Enter") save(); }} /></div><button className="soft" onClick={save}><Icon name="save" />Save</button>
    <select aria-label="Saved patterns" value="" disabled={!store.patterns.length} onChange={(e) => { const q = store.patterns[+e.target.value]; setHeld(q.name); recall(q); }}><option value="" disabled>{held && store.patterns.some((q) => q.name === held) ? held : store.patterns.length ? `${store.patterns.length} saved…` : "None saved yet"}</option>{store.patterns.map((q, k) => <option key={q.name} value={k}>{q.name}</option>)}</select>
    <button className="soft" disabled={!store.patterns.some((q) => q.name === held)} aria-label={`Delete ${held || "pattern"}`} onClick={() => { store.setPatterns(store.patterns.filter((q) => q.name !== held)); setHeld(""); }}><Icon name="trash" />Delete</button></div>;
}
function WarpPage() {
  const wide = useWide(), [tt, setTt] = useState<Tool>("repeat"), [vt, setVt] = useState<Tool>("step"), [kind, setKind] = useState<Kind>("time");
  const button = <Activate id="warp.on" name="Time & Volume" level={() => (audio.meta(11) >= 0 ? 0.35 + 0.65 * audio.meta(13) : 0)} />;
  const sync = <><Choice id="warp.length" label="Length" /><Choice id="warp.grid" label="Grid" /></>, playing = <><Toggle id="warp.loop" label="Loop" /><Segments id="warp.mode" label="Pitch while time bends" /></>;
  const pod = (k: Kind) => <Pod key={k} title={k === "time" ? "Time" : "Volume"} on={`warp.${k}on`} className="warp-pod" actions={wide && <><Tools kind={k} tool={k === "time" ? tt : vt} set={k === "time" ? setTt : setVt} /><Pick kind={k} /><Moves kind={k} /></>}>
    {!wide && <Tools kind={k} tool={k === "time" ? tt : vt} set={k === "time" ? setTt : setVt} />}<Editor kind={k} tool={k === "time" ? tt : vt} />{!wide && <><LoopBar /><Row><Pick kind={k} /><Moves kind={k} /></Row></>}</Pod>;
  if (wide) return <div className="warp-page"><div className="column">{pod("time")}<LoopBar />{pod("volume")}</div>
    <div className="column side"><Pod>{button}</Pod><Pod title="Amount"><div className="even"><Knob id="warp.timeamount" label="Time" /><Knob id="warp.volumeamount" label="Volume" /><Knob id="warp.smooth" label="Smooth" title="Cross-fades every jump in the curves" /></div></Pod>
      <Pod title="Sync"><div className="pair">{sync}</div><div className="pair">{playing}</div></Pod><Pod title="My patterns" className="grow"><Mine /></Pod></div></div>;
  return <><Pod>{button}</Pod><div className="segments">{(["time", "volume"] as const).map((k) => <button key={k} role="radio" aria-checked={kind === k} onClick={() => setKind(k)}>{k === "time" ? "Time" : "Volume"}</button>)}</div>{pod(kind)}
    <Pod title="Amount & sync"><Row><Knob id="warp.timeamount" label="Time" size="l" /><Knob id="warp.volumeamount" label="Volume" size="l" /><Knob id="warp.smooth" label="Smooth" size="l" /></Row><Row>{sync}</Row><Row>{playing}</Row></Pod><Pod title="My patterns"><Mine /></Pod></>;
}

// ==================================================================== Random Trigger
const SLOTS = 6, TINT = [COLORS.osc, COLORS.alt, COLORS.violet, "#9ff0d2", "#8ed0f5", "#b9b1f5"];
const log: { slot: number; name: string; at: number }[] = [];
const kindName = (s: number) => P[idx(`trig${s + 1}.effect`)].choices![store.get(idx(`trig${s + 1}.effect`))];

function Timeline() {
  const wide = useWide(), [, tick] = useState(0), mask = useRef(0), cache = useRef<{ key: string; list: TriggerEvent[][] }>({ key: "", list: [] });
  useEffect(() => onFrame(() => {
    const m = audio.meta(16), rise = m & ~mask.current; mask.current = m; if (!rise) return;
    for (let s = 0; s < SLOTS; s++) if (rise & (1 << s)) { log.unshift({ slot: s, name: kindName(s), at: audio.meta(14) }); if (log.length > 6) log.pop(); } tick((n) => n + 1);
  }), []);
  const past = wide ? 6 : 3, ahead = wide ? 34 : 17;
  const ref = useCanvas((c, w, h) => {
    const on = store.get(idx("trig.on")) > 0.5, beat = audio.meta(14), free = audio.meta(15), top = 18, lh = (h - top) / SLOTS, px = w / (past + ahead), key = [Math.floor(beat), Math.floor(free), store.version("any"), store.version("preset")].join();
    if (cache.current.key !== key) cache.current = { key, list: Array.from({ length: SLOTS }, (_, s) => { const now = store.get(idx(`trig${s + 1}.sync`)) > 0.5 ? beat : free; return viewTriggers(store.values, s, Math.max(0, now - past - 1), now + ahead + 1); }) };
    c.font = "600 11px Barlow, sans-serif"; c.textAlign = "left"; const X = (b: number) => (b - beat + past) * px;
    for (let b = Math.max(0, Math.ceil(beat - past)); b < beat + ahead; b++) { const bar = b % 4 === 0; c.fillStyle = `rgba(140,190,180,${bar ? 0.28 : 0.09})`; c.fillRect(X(b), bar ? 0 : top, 1, h); if (bar) { c.fillStyle = "#8fa3a1"; c.fillText(`Bar ${b / 4 + 1}`, X(b) + 5, 12); } }
    for (let s = 0; s < SLOTS; s++) {
      const y = top + s * lh, active = on && store.get(idx(`trig${s + 1}.on`)) > 0.5, now = store.get(idx(`trig${s + 1}.sync`)) > 0.5 ? beat : free, name = kindName(s);
      c.fillStyle = s % 2 ? "rgba(140,190,180,.03)" : "transparent"; c.fillRect(0, y, w, lh); if (!active) continue;
      for (const e of cache.current.list[s]) {
        const x = (e.start - now + past) * px, ww = Math.max(4, e.length * px), hit = e.fires && now >= e.start && now < e.start + e.length, gone = now >= e.start + e.length;
        c.beginPath(); c.roundRect(x, y + 3, ww, lh - 6, 4);
        if (!e.fires) { c.strokeStyle = "rgba(140,190,180,.35)"; c.setLineDash([3, 3]); c.lineWidth = 1; c.stroke(); c.setLineDash([]); continue; }
        c.globalAlpha = gone ? 0.28 : hit ? 1 : 0.4 + 0.4 * e.amount; c.fillStyle = TINT[s]; if (hit) { c.shadowColor = TINT[s]; c.shadowBlur = 18; } c.fill(); c.shadowBlur = 0; c.globalAlpha = 1;
        const tw = c.measureText(name).width, inside = ww > tw + 10, next = cache.current.list[s].find((q) => q.start > e.start); if (!inside && next && (next.start - now + past) * px < x + ww + tw + 8) continue; // no room for a name
         c.fillStyle = inside ? "#07110e" : gone ? "#61706e" : "#c9d8d4"; c.fillText(name, x + (inside ? 6 : ww + 5), y + lh / 2 + 4);
      }
    }
    c.fillStyle = "#e2fff2"; c.shadowColor = COLORS.osc; c.shadowBlur = 10; c.fillRect(past * px - 1, 0, 2, h); c.shadowBlur = 0;
    if (!on) { c.fillStyle = "#8fa3a1"; c.textAlign = "center"; c.font = "600 14px Barlow, sans-serif"; c.fillText("Switch Random Trigger on to see what is coming", w / 2, h / 2 + 8); }
  }, true, []);
  return <><canvas ref={ref} className="well timeline" role="img" aria-label="Upcoming triggers" /><div className="recent"><span>Recent</span>{log.length ? log.map((e, k) => <b key={k} style={{ color: TINT[e.slot], opacity: 1 - k * 0.12 }}>{e.name}<i>{Math.floor(e.at / 4) + 1}.{(Math.floor(e.at) % 4) + 1}</i></b>) : <em>Nothing yet</em>}</div></>;
}
/** a list whose name is only read out: the panel header leaves no room for it */
const HeadPick = ({ id, label }: { id: string; label: string }) => { const [v, set, i] = useParam(id); return <select aria-label={label} title={label} value={v} onChange={(e) => set(+e.target.value)}>{P[i].choices!.map((n, k) => <option key={n} value={k}>{k > 0 && label === "Frequency" && k < 5 ? `Every ${n.toLowerCase()}` : label === "Frequency" && !k ? "Every beat" : n}</option>)}</select>; };
function Slot({ s }: { s: number }) {
  const id = (f: string) => `trig${s + 1}.${f}`, wide = useWide(), [every] = useParam(id("every")), ref = useRef<HTMLDivElement>(null);
  useEffect(() => onFrame(() => { ref.current?.classList.toggle("firing", !!(audio.meta(16) & (1 << s))); }), [s]);
  const k = (f: string, label: string, title?: string) => <Knob id={id(f)} label={label} title={title} />;
  return <div ref={ref} className="slot-wrap" style={{ "--tint": TINT[s] } as React.CSSProperties}><Pod title={`Trigger ${s + 1}`} on={id("on")} className="trigger" actions={<>{wide && <><HeadPick id={id("effect")} label="Effect" /><HeadPick id={id("every")} label="Frequency" /></>}<Toggle id={id("sync")} label="Sync" /></>}>
    {!wide && <div className="pair"><Choice id={id("effect")} label="Effect" /><Choice id={id("every")} label="Frequency" /></div>}
    <div className={wide ? "even" : "row"}>{every === 6 && k("custom", "Beats")}{k("probability", "Probability", "Chance that each occurrence really fires")}{k("intensity", "Intensity")}{k("duration", "Duration")}{k("randomness", "Random", "Varies the moment, the length and the strength of each occurrence")}</div></Pod></div>;
}
function TriggerPage() {
  const wide = useWide(), [sel, setSel] = useState(0); for (let s = 0; s < SLOTS; s++) { useTopic("p" + idx(`trig${s + 1}.on`)); useTopic("p" + idx(`trig${s + 1}.effect`)); }
  const button = <Activate id="trig.on" name="Random Trigger" level={() => (audio.meta(16) ? 1 : 0.1)} />, seed = <Knob id="trig.seed" label="Variation" title="Another roll of the same dice: every number is a different, repeatable sequence" />, roll = <button className="soft" onClick={() => store.edit(() => store.setId("trig.seed", 1 + Math.floor(Math.random() * 999)))}><Icon name="dice" />New</button>;
  if (wide) return <div className="trig-page"><div className="trig-top"><Pod className="trig-switch">{button}<div className="even">{seed}{roll}</div></Pod><Pod title="Timeline" className="grow"><Timeline /></Pod></div><div className="six">{Array.from({ length: SLOTS }, (_, s) => <Slot key={s} s={s} />)}</div></div>;
  return <><Pod>{button}<Row>{seed}{roll}</Row></Pod><Pod title="Timeline"><Timeline /></Pod><div className="slot-tabs" role="tablist">{Array.from({ length: SLOTS }, (_, s) => <button key={s} role="tab" aria-selected={sel === s} onClick={() => setSel(s)}><i className={store.get(idx(`trig${s + 1}.on`)) > 0.5 ? "lit" : ""} />{kindName(s)}</button>)}</div><Slot key={sel} s={sel} /></>;
}

let page = 0; // remembered while the interface is open
export function PsycheView() {
  const wide = useWide(), [p, set] = useState(page); for (const s of STAGES) useTopic("p" + idx(s));
  const names = wide ? ["Psychedelic Engine", "Time & Volume", "Random Trigger"] : ["Engine", "Time & Vol", "Trigger"];
  const tabs = <div className={wide ? "segments page" : "subtabs"} role="tablist">{names.map((n, k) => <button key={n} role="tab" aria-selected={p === k} aria-checked={p === k} onClick={() => { page = k; set(k); }}><i className={store.get(idx(STAGES[k])) > 0.5 ? "lit" : ""} />{n}</button>)}</div>;
  const body = p === 0 ? <PsyPage /> : p === 1 ? <WarpPage /> : <TriggerPage />;
  return wide ? <div className="rack mod-rack">{tabs}{body}</div> : <>{tabs}{body}</>;
}
