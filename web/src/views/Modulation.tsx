import { useEffect, useRef, useState } from "react";
import { audio } from "../engine/audio";
import { P, idx, table, toNorm, toReal } from "../engine/core";
import { store, useParam, useTopic } from "../state/store";
import { Knob } from "../ui/Knob";
import { Choice, Icon, Pod, Row, Toggle } from "../ui/controls";
import { COLORS, onFrame, useCanvas, useWide } from "../ui/frame";
import { menuAt } from "../ui/menu";
import { SequencerPage } from "./Sequencer";

const G = COLORS.mod;
const ENV_USE = ["Amp", "Filter", "Pitch", "Free"];

/** Draggable ADSR. Horizontal positions use the parameter's own curve, so short times stay easy to grab. */
export function EnvPod({ e, title }: { e: number; title?: string }) {
  const id = (n: string) => idx(`env${e}.${n}`), [a, d, s, r, k] = ["attack", "decay", "sustain", "release", "curve"].map(id);
  for (const i of [a, d, s, r, k]) useTopic("p" + i);
  const grab = useRef(0), W = [0.27, 0.3, 0.13, 0.27];
  const pts = (w: number, h: number) => { const x1 = 6 + toNorm(a, store.get(a)) * W[0] * w, x2 = x1 + 8 + toNorm(d, store.get(d)) * W[1] * w, y2 = 10 + (1 - store.get(s)) * (h - 22), x3 = x2 + W[2] * w, x4 = x3 + 6 + toNorm(r, store.get(r)) * W[3] * w; return { x1, x2, y2, x3, x4 }; };
  const ref = useCanvas((c, w, h) => {
    const { x1, x2, y2, x3, x4 } = pts(w, h), b = h - 8, cv = 0.15 + store.get(k) * 0.8;
    const path = () => { c.beginPath(); c.moveTo(4, b); c.quadraticCurveTo(4 + (x1 - 4) * (1 - cv * 0.6), 10 + (b - 10) * 0.35 * (1 - cv), x1, 10); c.quadraticCurveTo(x1 + (x2 - x1) * (1 - cv) * 0.9, y2 + (10 - y2) * (1 - cv) * 0.4, x2, y2); c.lineTo(x3, y2); c.quadraticCurveTo(x3 + (x4 - x3) * (1 - cv) * 0.9, b + (y2 - b) * (1 - cv) * 0.4, x4, b); };
    path(); c.closePath(); const g = c.createLinearGradient(0, 0, 0, h); g.addColorStop(0, G + "3a"); g.addColorStop(1, G + "00"); c.fillStyle = g; c.fill();
    path(); c.strokeStyle = G; c.lineWidth = 2.2; c.shadowColor = G; c.shadowBlur = 9; c.stroke(); c.shadowBlur = 0;
    for (const [x, y] of [[x1, 10], [x2, y2], [x4, b]]) { c.fillStyle = "#10181c"; c.lineWidth = 2; c.beginPath(); c.arc(x, y, 6.5, 0, 7); c.fill(); c.stroke(); }
    const v = audio.meta(2) > 0 ? audio.source(4 + e) : 0; if (v > 0.002) { c.fillStyle = "#fff"; c.globalAlpha = 0.85; c.fillRect(w - 5, b - v * (b - 10), 3, v * (b - 10)); c.globalAlpha = 1; }
  }, true, [store.get(a), store.get(d), store.get(s), store.get(r), store.get(k)]);
  const move = (ev: React.PointerEvent) => {
    if (!ev.currentTarget.hasPointerCapture(ev.pointerId)) return;
    const b = ev.currentTarget.getBoundingClientRect(), w = b.width, h = b.height, x = ev.clientX - b.left, y = ev.clientY - b.top, p = pts(w, h);
    if (grab.current === 0) store.set(a, toReal(a, (x - 6) / (W[0] * w)));
    if (grab.current === 1) { store.set(d, toReal(d, (x - p.x1 - 8) / (W[1] * w))); store.set(s, 1 - (y - 10) / (h - 22)); }
    if (grab.current === 2) store.set(r, toReal(r, (x - p.x3 - 6) / (W[3] * w)));
  };
  return (
    <Pod title={title ?? `Env ${e} · ${ENV_USE[e - 1]}`} className="env hue-mod">
      <canvas ref={ref} className="env-view" aria-hidden="true" {...menuAt((x) => (x < 0.27 ? a : x < 0.5 ? d : x < 0.72 ? s : r))} onPointerDown={(ev) => { const b = ev.currentTarget.getBoundingClientRect(), p = pts(b.width, b.height), x = ev.clientX - b.left, near = [Math.abs(x - p.x1), Math.abs(x - p.x2), Math.abs(x - p.x4)]; grab.current = near.indexOf(Math.min(...near)); if (near[0] < 14 && near[1] < 14 && ev.clientY - b.top > 40) grab.current = 1; store.begin(); ev.currentTarget.setPointerCapture(ev.pointerId); move(ev); }} onPointerMove={move} onPointerUp={() => store.end()} onPointerCancel={() => store.end()} />
      <Row>{["attack", "decay", "sustain", "release", "curve"].map((n) => <Knob key={n} id={`env${e}.${n}`} size="s" />)}{e === 3 && <Knob id="voice.pitchenv" label="Pitch Amt" size="s" />}</Row>
    </Pod>
  );
}

const wrap = (p: number) => p - Math.floor(p);
function lfoAt(l: number, p: number) {
  const w = store.get(idx(`lfo${l}.wave`)); p = wrap(p);
  switch (w) {
    case 0: return Math.sin(2 * Math.PI * p);
    case 1: return 1 - 4 * Math.abs(wrap(p + 0.25) - 0.5);
    case 2: return 2 * p - 1;
    case 3: return 1 - 2 * p;
    case 4: return p < 0.5 ? 1 : -1;
    case 5: return Math.sin(p * 40.3) * 0.5 + Math.sin(p * 17.7 + 1) * 0.5;
    default: { const x = p * 16, i = Math.floor(x) & 15, a = store.get(idx(`lfo${l}.p${i + 1}`)), b = store.get(idx(`lfo${l}.p${((i + 1) & 15) + 1}`)); return a + (b - a) * (x - Math.floor(x)); }
  }
}
function LfoPod({ l }: { l: number }) {
  const id = (n: string) => `lfo${l}.${n}`, [wave] = useParam(id("wave")), [sync] = useParam(id("sync"));
  const paint = (e: React.PointerEvent) => {
    if (wave !== 6 || !e.currentTarget.hasPointerCapture(e.pointerId)) return;
    const r = e.currentTarget.getBoundingClientRect(), k = Math.min(15, Math.max(0, Math.round(((e.clientX - r.left) / r.width) * 16) % 16));
    store.set(idx(id("p" + (k + 1))), Math.max(-1, Math.min(1, 1 - (2 * (e.clientY - r.top - 6)) / (r.height - 12))));
  };
  const ref = useCanvas((c, w, h) => {
    const m = h / 2, ph = store.get(idx(id("phase"))), am = store.get(idx(id("amount"))); c.strokeStyle = "rgba(140,190,180,.16)"; c.beginPath(); c.moveTo(0, m); c.lineTo(w, m); c.stroke();
    c.beginPath(); for (let x = 0; x <= w; x += 2) c[x ? "lineTo" : "moveTo"](x, m - lfoAt(l, x / w + ph) * am * (m - 6)); c.strokeStyle = G; c.lineWidth = 2.2; c.shadowColor = G; c.shadowBlur = 8; c.stroke(); c.shadowBlur = 0;
    if (wave === 6) for (let k = 0; k < 16; k++) { c.fillStyle = "#10181c"; c.beginPath(); c.arc((k / 16) * w + (k ? 0 : 5), m - store.get(idx(id("p" + (k + 1)))) * (m - 6), 4.5, 0, 7); c.fill(); c.stroke(); }
    if (audio.running) { const v = audio.source(l); c.fillStyle = "#fff"; c.beginPath(); c.arc(w - 6, m - v * (m - 6), 4, 0, 7); c.fill(); }
  }, true);
  const view = <canvas ref={ref} {...menuAt((x) => idx(id(wave === 6 ? "p" + ((Math.round(x * 16) % 16) + 1) : "amount")))} className={"lfo-view" + (wave === 6 ? " editable" : "")} aria-hidden="true" onPointerDown={(e) => { if (wave !== 6) return; store.begin(); e.currentTarget.setPointerCapture(e.pointerId); paint(e); }} onPointerMove={paint} onPointerUp={() => store.end()} onPointerCancel={() => store.end()} />;
  if (useWide()) return (
    <Pod title={`LFO ${l}`} actions={<Source k={l} />}>
      {view}
      <div className="lfo-row"><Choice id={id("wave")} label="Wave" /><Choice id={id("division")} label="Division" /><Toggle id={id("sync")} label="Sync" /><Toggle id={id("retrig")} label="Retrig" /></div>
      <div className="even"><Knob id={id("rate")} idle={sync > 0.5} title="Free rate, used when Sync is off" /><Knob id={id("amount")} /><Knob id={id("phase")} /><Knob id={id("smooth")} label="Smooth" /></div>
    </Pod>
  );
  return (
    <Pod title={`LFO ${l}`} actions={<Source k={l} />}>
      {view}
      <Row><Choice id={id("wave")} label="Wave" />{sync > 0.5 ? <Choice id={id("division")} /> : <Knob id={id("rate")} />}</Row>
      <Row><Toggle id={id("sync")} /><Toggle id={id("retrig")} /></Row>
      <Row><Knob id={id("amount")} /><Knob id={id("phase")} /><Knob id={id("smooth")} label="Smooth" /></Row>
    </Pod>
  );
}

/** A modulation source: tap to arm then turn any knob, or drag it straight onto a knob. */
export function Source({ k, label }: { k: number; label?: string }) {
  useTopic("armed"); useTopic("mods"); const lamp = useRef<HTMLElement>(null), used = store.routes().some((r) => r.src === k);
  useEffect(() => { if (!used) return; let was = -1; return onFrame(() => { const v = audio.meta(2) > 0 || k <= 4 ? Math.round(Math.min(1, Math.abs(audio.source(k))) * 20) / 20 : 0; if (v !== was) { was = v; lamp.current?.style.setProperty("--v", String(v)); } }); }, [k, used]);
  const ghost = useRef<HTMLDivElement | null>(null), from = useRef<[number, number]>([0, 0]);
  const over = (x: number, y: number) => (document.elementsFromPoint(x, y).find((n) => (n as HTMLElement).dataset?.param) as HTMLElement | undefined) ?? null;
  const clear = () => { ghost.current?.remove(); ghost.current = null; document.querySelectorAll(".drop").forEach((n) => n.classList.remove("drop")); document.body.classList.remove("assigning"); };
  return (
    <button className={"source" + (used ? " used" : "")} aria-pressed={store.armed === k} title="Tap, then turn a knob, or drag onto a knob"
      onPointerDown={(e) => { e.currentTarget.setPointerCapture(e.pointerId); from.current = [e.clientX, e.clientY]; }}
      onPointerMove={(e) => {
        if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
        if (!ghost.current && Math.hypot(e.clientX - from.current[0], e.clientY - from.current[1]) > 9) { const g = document.createElement("div"); g.className = "ghost"; g.textContent = label ?? table.sources[k]; document.body.append(g); ghost.current = g; document.body.classList.add("assigning"); }
        if (ghost.current) { ghost.current.style.transform = `translate(${e.clientX}px,${e.clientY - 30}px)`; document.querySelectorAll(".drop").forEach((n) => n.classList.remove("drop")); over(e.clientX, e.clientY)?.classList.add("drop"); }
      }}
      onPointerUp={(e) => {
        if (ghost.current) { const t = over(e.clientX, e.clientY); clear(); if (t) { const i = +t.dataset.param!; store.edit(() => store.route(k, i, 0.25)); store.say(`${table.sources[k]} → ${P[i].group} ${P[i].name}. Set the depth in the matrix.`); } }
        else store.arm(k);
      }} onPointerCancel={clear} onKeyDown={(e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); store.arm(k); } }}><i ref={lamp} />{label ?? table.sources[k]}</button>
  );
}

const DESTS = () => { const g = new Map<string, number[]>(); P.forEach((p, i) => { if (p.mod && p.auto) g.set(p.group, [...(g.get(p.group) ?? []), i]); }); return [...g]; };
let dests: [string, number[]][] | null = null;
function Matrix() {
  useTopic("mods");
  const wide = useWide(), list = (dests ??= DESTS()), slots = store.slots(), used = slots.filter((s) => s.src > 0 || s.dst >= 0), free = slots.find((s) => s.src === 0 && s.dst < 0);
  const add = free && <button className="soft" onClick={() => store.edit(() => { store.set(free.base, 1); store.set(free.base + 1, idx("filter1.cutoff")); store.set(free.base + 2, 0.15); })}><Icon name="plus" />Add a modulation</button>;
  return (
    <Pod title="Modulation matrix" className="matrix" actions={<>{wide && add}<span className="count">{used.length} / 24</span></>}>
      {used.map((s) => (
        <div className="slot" key={s.k} data-p={s.base + 2}>
          <select aria-label="Source" value={s.src} onChange={(e) => store.edit(() => store.set(s.base, +e.target.value))}>{table.sources.map((n, k) => <option key={k} value={k}>{k ? n : "Source…"}</option>)}</select>
          <span className="arrow" aria-hidden="true" />
          <select aria-label="Destination" value={s.dst} onChange={(e) => store.edit(() => store.set(s.base + 1, +e.target.value))}><option value={-1}>Destination…</option>{list.map(([g, ids]) => <optgroup key={g} label={g}>{ids.map((i) => <option key={i} value={i}>{g} · {P[i].name}</option>)}</optgroup>)}</select>
          <input type="range" className="fader bi" min={-1} max={1} step={0.005} value={s.amt} aria-label="Depth" onPointerDown={() => store.begin()} onPointerUp={() => store.end()} onChange={(e) => store.set(s.base + 2, +e.target.value)} onDoubleClick={() => store.edit(() => store.set(s.base + 2, 0))} style={{ "--n": (s.amt + 1) / 2 } as React.CSSProperties} />
          <output>{(s.amt > 0 ? "+" : "") + (s.amt * 100).toFixed(Math.abs(s.amt) < 0.1 ? 1 : 0)}%</output>
          <button className="icon" aria-label="Remove this modulation" onClick={() => store.clearSlot(s.k)}><Icon name="close" /></button>
        </div>
      ))}
      {!used.length && <p className="hint">No modulation yet. Tap a source then turn any knob, drag a source onto a knob, or add a row.</p>}
      {!wide && add}
    </Pod>
  );
}
function StepsPod() {
  const ref = useCanvas((c, w, h) => { const m = h / 2; c.strokeStyle = "rgba(140,190,180,.2)"; c.beginPath(); c.moveTo(0, m); c.lineTo(w, m); c.stroke(); for (let k = 0; k < 16; k++) { const v = store.get(idx("step." + (k + 1))), bw = w / 16; c.fillStyle = G; c.globalAlpha = 0.4 + Math.abs(v) * 0.6; c.beginPath(); c.roundRect(k * bw + 2, v >= 0 ? m - v * (m - 4) - 1 : m, bw - 4, Math.max(2, Math.abs(v) * (m - 4)), 4); c.fill(); } c.globalAlpha = 1; }, true);
  const paint = (e: React.PointerEvent) => { if (!e.currentTarget.hasPointerCapture(e.pointerId)) return; const r = e.currentTarget.getBoundingClientRect(), k = Math.min(15, Math.max(0, Math.floor(((e.clientX - r.left) / r.width) * 16))); let v = Math.max(-1, Math.min(1, 1 - (2 * (e.clientY - r.top)) / r.height)); if (Math.abs(v) < 0.06) v = 0; store.set(idx("step." + (k + 1)), v); };
  return <Pod title="Step modulation" actions={<Source k={11} />}><canvas ref={ref} className="lfo-view editable" role="img" aria-label="Sixteen steps to draw" {...menuAt((x) => idx("step." + (Math.min(15, Math.floor(x * 16)) + 1)))} onPointerDown={(e) => { store.begin(); e.currentTarget.setPointerCapture(e.pointerId); paint(e); }} onPointerMove={paint} onPointerUp={() => store.end()} onPointerCancel={() => store.end()} /><Row><Choice id="gen.stepdiv" label="Division" /><Knob id="gen.stepsmooth" label="Smooth" /></Row></Pod>;
}
const RandomPod = () => { const [s] = useParam("gen.shsync"); return <Pod title="Random"><h3>Drift <Source k={9} label="Random" /></h3><Row><Knob id="gen.rndrate" label="Rate" /><Knob id="gen.rndsmooth" label="Smooth" /></Row><h3>Sample &amp; Hold <Source k={10} label="S&H" /></h3><Row><Toggle id="gen.shsync" label="BPM Sync" />{s > 0.5 ? <Choice id="gen.shdiv" label="Division" /> : <Knob id="gen.shrate" label="Rate" />}<Knob id="gen.shsmooth" label="Smooth" /></Row></Pod>; };

export function ModView() {
  const wide = useWide(), [tab, setTab] = useState(0), [l, setL] = useState(1), [e, setE] = useState(1);
  if (wide) return <div className="rack mod-rack">
    <div className="segments page" role="tablist">{["LFOs & Envelopes", "Matrix, Steps & Random", "Sequencer"].map((n, k) => <button key={n} role="tab" aria-selected={tab === k} aria-checked={tab === k} onClick={() => setTab(k)}>{n}</button>)}</div>
    {tab === 0 ? <div className="eight">{[1, 2, 3, 4].map((n) => <LfoPod key={n} l={n} />)}{[1, 2, 3, 4].map((n) => <EnvPod key={n} e={n} />)}</div> : tab === 2 ? <SequencerPage /> : <div className="mod-low"><Matrix /><div className="column"><StepsPod /><RandomPod /></div></div>}</div>;
  const pick = (n: number, set: (n: number) => void, name: string) => <div className="segments sub">{[1, 2, 3, 4].map((k) => <button key={k} aria-checked={n === k} role="radio" onClick={() => set(k)}>{name} {k}</button>)}</div>;
  return <><div className="subtabs" role="tablist">{["LFO", "Env", "Random", "Matrix", "Seq"].map((n, k) => <button key={n} role="tab" aria-selected={tab === k} onClick={() => setTab(k)}>{n}</button>)}</div>
    {tab === 0 && <>{pick(l, setL, "LFO")}<LfoPod key={l} l={l} /></>}{tab === 1 && <>{pick(e, setE, "Env")}<EnvPod key={e} e={e} /></>}{tab === 2 && <><StepsPod /><RandomPod /></>}{tab === 3 && <Matrix />}{tab === 4 && <SequencerPage />}</>;
}
