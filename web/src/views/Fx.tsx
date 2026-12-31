import { useRef, useState } from "react";
import { audio } from "../engine/audio";
import { P, idx, table } from "../engine/core";
import { store, useParam, useTopic } from "../state/store";
import { Knob } from "../ui/Knob";
import { Choice, Icon, Row, Toggle } from "../ui/controls";
import { grid } from "../ui/art";
import { COLORS, stage, useCanvas, useWide } from "../ui/frame";

const LABEL = ["Distortion", "Saturation", "Bitcrusher", "Reverb", "Delay", "Chorus", "Phaser", "Flanger", "Stereo Width", "EQ", "Compressor", "Multiband"];
// "time" joins the delay on the desktop, where both the free time and the division stay visible
const KNOBS: string[][] = [["drive", "bias", "tone", "output", "mix"], ["drive", "warmth", "mix"], ["bits", "rate", "jitter", "mix"], ["size", "decay", "damp", "predelay", "mod", "lowcut", "width", "mix"], ["feedback", "tone", "lowcut", "offset", "mod", "mix"], ["rate", "depth", "voices", "mix"],
  ["rate", "depth", "center", "feedback", "stages", "mix"], ["rate", "depth", "manual", "feedback", "mix"], ["width", "monobass", "mix"], ["lowcut", "lowfreq", "lowgain", "midfreq", "midgain", "midq", "highfreq", "highgain", "highcut", "mix"], ["threshold", "ratio", "attack", "release", "makeup", "mix"], ["lowdrive", "middrive", "highdrive", "split1", "split2", "lowgain", "highgain", "mix"]];
const tanh = Math.tanh, clip = (x: number) => Math.max(-1, Math.min(1, x));
const CURVES: ((x: number, g: number) => number)[] = [(x, g) => tanh(x * g), (x, g) => clip(x * g), (x, g) => Math.sin((x * g * Math.PI) / 2), (x, g) => (x > 0 ? 1 - Math.exp(-x * g) : -(1 - Math.exp(x * g * 0.7)) * 1.14), (x, g) => (x > 0 ? tanh(x * g * 1.6) : 0.55 * clip(x * g * 0.8)), (x, g) => 0.8 * tanh(x * g) + 0.2 * clip(x * g * 0.6), (x, g) => tanh((x * g * 0.5 + Math.abs(x * g) * 0.7 - 0.2) * 1.2), (x, g) => { const s = tanh(x * g); return 0.75 * s + 0.45 * Math.sin(2 * Math.PI * s * 1.8) * (0.4 + 0.6 * Math.abs(s)); }];

/** What the effect does, computed from its current (modulated) settings. */
function Display({ f }: { f: number }) {
  const id = table.fxIds[f], v = (n: string) => { const i = idx(`fx.${id}.${n}`), l = audio.live(i), p = P[i]; if (l === null || !p.mod) return store.get(i); return p.curve === 1 ? p.min * Math.pow(p.max / p.min, l) : p.curve === 2 ? p.min + (p.max - p.min) * Math.pow(l, p.power) : p.min + (p.max - p.min) * l; };
  const ref = useCanvas((c, w, h, t) => {
    grid(c, w, h, 8, 4); const m = h / 2, on = store.get(idx(`fx.${id}.on`)) > 0.5, col = on ? COLORS.osc : "#4d6462", alt = on ? COLORS.alt : "#3d4f58", s = t / 1000;
    const plot = (g: (u: number) => number, color: string, width = 2, fill = false) => { c.beginPath(); for (let x = 0; x <= w; x += 2) c[x ? "lineTo" : "moveTo"](x, m - g(x / w) * m * 0.86); if (fill) { c.lineTo(w, h); c.lineTo(0, h); c.fillStyle = color + "26"; c.fill(); } c.beginPath(); for (let x = 0; x <= w; x += 2) c[x ? "lineTo" : "moveTo"](x, m - g(x / w) * m * 0.86); c.strokeStyle = color; c.lineWidth = width; c.shadowColor = color; c.shadowBlur = on ? 7 : 0; c.stroke(); c.shadowBlur = 0; };
    const sin = (u: number) => Math.sin(u * Math.PI * 4);
    switch (f) {
      case 0: { const g = Math.pow(10, v("drive") * 2.1) * 0.5, b = v("bias") * 0.6; plot(sin, alt, 1.2); plot((u) => CURVES[v("algo")](sin(u) + b / g, g) * 0.9, col); break; }
      case 1: { const g = 1 + 7 * v("drive") ** 2; plot(sin, alt, 1.2); plot((u) => tanh(sin(u) * g + 0.18 * v("warmth")) * 0.9, col); break; }
      case 2: { const q = Math.pow(2, Math.min(6, v("bits") - 1)), n = Math.max(6, Math.min(90, v("rate") / 400)); plot(sin, alt, 1.2); plot((u) => Math.round(sin(Math.floor(u * n) / n) * q) / q, col); break; }
      case 3: { const cx = w / 2, cy = h / 2, R = Math.min(w * 0.45, h * 1.4); c.save(); c.beginPath(); c.rect(0, 0, w, h); c.clip(); const lv = Math.min(1, audio.meta(0) * 1.5); for (let k = 0; k < 9; k++) { const q = ((k / 9 + s * 0.05) % 1), r = R * (0.12 + q * (0.5 + v("size") * 0.6)); c.strokeStyle = k & 1 ? alt : col; c.globalAlpha = on ? (1 - q) * (0.35 + v("decay") / 45 + lv * 0.4) : 0.2; c.lineWidth = 1.4; c.beginPath(); for (let j = 0; j <= 6; j++) { const a = (j / 6) * Math.PI * 2 + k * 0.26 + s * 0.03; c[j ? "lineTo" : "moveTo"](cx + Math.cos(a) * r, cy + Math.sin(a) * r); } c.stroke(); } c.restore(); break; }
      case 4: { const n = 9, fb = Math.min(0.97, v("feedback")); for (let k = 0; k < n; k++) { const a = Math.pow(fb, k), x = 8 + (k / n) * (w - 12), pp = v("pingpong") > 0.5 && k & 1; c.strokeStyle = pp ? alt : col; c.lineWidth = 3; c.shadowColor = col; c.shadowBlur = on ? 6 : 0; c.beginPath(); c.moveTo(x, m); c.lineTo(x, pp ? m + a * m * 0.85 : m - a * m * 0.85); c.stroke(); } c.shadowBlur = 0; break; }
      case 5: case 7: { const r = v("rate"), d = v("depth"), n = f === 5 ? v("voices") : 2; for (let k = 0; k < n; k++) plot((u) => Math.sin(2 * Math.PI * (u * 1.5 + s * r + k * 0.25)) * (0.12 + d * 0.75), k & 1 ? alt : col, 1.8); break; }
      case 6: { const ph = s * v("rate"), st = v("stages"), ctr = v("center") * Math.pow(2, 2.4 * v("depth") * Math.sin(2 * Math.PI * ph)); plot((u) => { const hz = 20 * Math.pow(1000, u), a = st * 2 * Math.atan(hz / ctr); return Math.max(-1, 0.9 + (20 * Math.log10(Math.abs(Math.cos(a / 2)) + 0.02)) / 18); }, col, 2, true); break; }
      case 8: { const wd = v("width"), l = audio.running; c.strokeStyle = col; for (let k = 0; k < 40; k++) { const a = -Math.PI / 2 + ((k / 39) * 2 - 1) * Math.min(1.5, 0.12 + wd * 0.65), r = h * (0.55 + 0.3 * Math.sin(k * 7.3 + s * (l ? 3 : 0.4))); c.globalAlpha = 0.55; c.beginPath(); c.moveTo(w / 2, h - 4); c.lineTo(w / 2 + Math.cos(a) * r * 1.7, h - 4 + Math.sin(a) * r); c.lineWidth = 1.2; c.stroke(); } c.globalAlpha = 1; break; }
      case 9: plot((u) => { const hz = 20 * Math.pow(1000, u), sh = (fr: number, g: number, hi: boolean) => g / (1 + Math.pow(hi ? fr / hz : hz / fr, 2)), bw = Math.log2(hz / v("midfreq")) * v("midq") * 1.4; let db = sh(v("lowfreq"), v("lowgain"), false) + sh(v("highfreq"), v("highgain"), true) + v("midgain") / (1 + bw * bw); db -= 10 * Math.log10(1 + Math.pow(v("lowcut") / hz, 4)); if (v("highcut") < 19900) db -= 10 * Math.log10(1 + Math.pow(hz / v("highcut"), 4)); return Math.max(-1.1, db / 20); }, col, 2.2, true); break;
      case 10: { const th = v("threshold"), r = v("ratio"); plot((u) => { const x = -60 + u * 60; return (((x > th ? th + (x - th) / r : x) + 60) / 60) * 1.9 - 1; }, col, 2.2, true); plot((u) => u * 1.9 - 1, alt, 1); break; }
      default: { const b = [["lowdrive", 0, Math.log(v("split1") / 20) / Math.log(1000)], ["middrive", Math.log(v("split1") / 20) / Math.log(1000), Math.log(v("split2") / 20) / Math.log(1000)], ["highdrive", Math.log(v("split2") / 20) / Math.log(1000), 1]] as const; b.forEach(([n, a, z], k) => { const hh = (0.12 + v(n) * 0.8) * h; c.fillStyle = [alt, col, "#8f84e8"][k] + "55"; c.strokeStyle = [alt, col, "#8f84e8"][k]; c.lineWidth = 2; c.beginPath(); c.roundRect(a * w + 3, h - hh, (z - a) * w - 6, hh + 8, 6); c.fill(); c.stroke(); }); }
    }
  }, true);
  return <canvas ref={ref} className="well fx-view" aria-hidden="true" />;
}

function Extra({ f }: { f: number }) {
  const [sync] = useParam("fx.delay.sync"), wide = useWide();
  if (f === 0) return <Row><Choice id="fx.dist.algo" label="Algorithm" /></Row>;
  if (f === 4 && wide) return <><Choice id="fx.delay.division" label="Division" /><div className="duo"><Toggle id="fx.delay.sync" label="Sync" /><Toggle id="fx.delay.pingpong" label="Ping" /></div></>;
  if (f === 4) return <><Row>{sync > 0.5 ? <Choice id="fx.delay.division" /> : <Knob id="fx.delay.time" size="s" />}<Toggle id="fx.delay.sync" label="BPM" /><Toggle id="fx.delay.pingpong" /></Row></>;
  return null;
}
const chain = () => table.fxIds.map((_, k) => store.get(idx("order." + (k + 1))));
function reorder(from: number, to: number) { if (from === to || to < 0 || to > 11) return; const c = chain(), [m] = c.splice(from, 1); c.splice(to, 0, m); store.edit(() => c.forEach((f, k) => store.setId("order." + (k + 1), f))); }

function Card({ f, pos, sel }: { f: number; pos: number; sel?: boolean }) {
  const [on, setOn] = useParam(`fx.${table.fxIds[f]}.on`), wide = useWide();
  const knobs = (wide && f === 4 ? ["time", ...KNOBS[4]] : KNOBS[f]).map((k) => <Knob key={k} id={`fx.${table.fxIds[f]}.${k}`} size="s" />);
  return (
    <section className={"pod fx" + (on > 0.5 ? "" : " off") + (sel ? " sel" : "")} data-fx={pos}>
      <header><span className="num">{pos + 1}</span><h2>{LABEL[f]}</h2><div className="actions"><button className="icon small" aria-label={`Move ${LABEL[f]} earlier`} disabled={pos === 0} onClick={() => reorder(pos, pos - 1)}><Icon name="prev" /></button><button className="icon small" aria-label={`Move ${LABEL[f]} later`} disabled={pos === 11} onClick={() => reorder(pos, pos + 1)}><Icon name="next" /></button><button className="led" role="switch" aria-checked={on > 0.5} aria-label={`${LABEL[f]} on`} onClick={() => setOn(on > 0.5 ? 0 : 1)}><i /></button></div></header>
      {wide ? <div className="fx-body"><div><Display f={f} /><Extra f={f} /></div><div className={"fx-knobs n" + (knobs.length > 5 ? Math.ceil(knobs.length / 2) : knobs.length)}>{knobs}</div></div>
        : <><Display f={f} /><Extra f={f} /><Row className="knobs">{knobs}</Row></>}
    </section>
  );
}
/** The signal path. Drag a node to move the effect; tap to select it. */
function Chain({ sel, onSelect }: { sel: number; onSelect: (f: number) => void }) {
  const order = chain(), drag = useRef<{ from: number; x: number; y: number; moved: boolean } | null>(null), [over, setOver] = useState(-1), [held, setHeld] = useState(-1);
  for (const f of table.fxIds) useTopic("p" + idx(`fx.${f}.on`));
  const at = (e: React.PointerEvent) => { const n = document.elementsFromPoint(e.clientX, e.clientY).find((x) => (x as HTMLElement).dataset?.node) as HTMLElement | undefined; return n ? +n.dataset.node! : -1; };
  return (
    <div className="chain" role="list" aria-label="Effect chain, drag to reorder">{order.map((f, k) => (
      <button key={f} role="listitem" data-node={k} className={"node" + (store.get(idx(`fx.${table.fxIds[f]}.on`)) > 0.5 ? " on" : "") + (sel === f ? " sel" : "") + (over === k && held !== k ? " over" : "") + (held === k ? " held" : "")}
        onPointerDown={(e) => { e.currentTarget.setPointerCapture(e.pointerId); drag.current = { from: k, x: e.clientX, y: e.clientY, moved: false }; }}
        onPointerMove={(e) => { const d = drag.current; if (!d) return; if (!d.moved && Math.hypot(e.clientX - d.x, e.clientY - d.y) > 8) { d.moved = true; setHeld(k); } if (d.moved) { e.currentTarget.style.translate = `${(e.clientX - d.x) / stage.scale}px ${(e.clientY - d.y) / stage.scale}px`; setOver(at(e) === k ? -1 : at(e)); } }}
        onPointerUp={(e) => { const d = drag.current; drag.current = null; e.currentTarget.style.translate = ""; const t = document.elementsFromPoint(e.clientX, e.clientY).map((x) => (x as HTMLElement).dataset?.node).filter((n) => n !== undefined && +n !== k)[0]; setOver(-1); setHeld(-1); if (d?.moved) { if (t !== undefined) reorder(k, +t); } else onSelect(f); }}
        onPointerCancel={(e) => { drag.current = null; e.currentTarget.style.translate = ""; setOver(-1); setHeld(-1); }}
        onKeyDown={(e) => { if (e.key === "Enter") onSelect(f); if (e.altKey && e.key === "ArrowLeft") reorder(k, k - 1); if (e.altKey && e.key === "ArrowRight") reorder(k, k + 1); }}>
        <span>{k + 1}</span>{LABEL[f]}</button>))}</div>
  );
}
export function FxView() {
  useTopic("order");
  const wide = useWide(), order = chain(), [sel, setSel] = useState(() => order.find((f) => store.get(idx(`fx.${table.fxIds[f]}.on`)) > 0.5) ?? order[0]), [page, setPage] = useState(0);
  if (wide) return <div className="rack fx-rack">
    <section className="pod chain-pod"><header><h2>Effect chain</h2><span className="count">Drag a block to reorder</span><div className="segments page">{["1 – 6", "7 – 12"].map((n, k) => <button key={n} aria-checked={page === k} role="radio" onClick={() => setPage(k)}>{n}</button>)}</div></header><Chain sel={sel} onSelect={(f) => { setSel(f); setPage(order.indexOf(f) > 5 ? 1 : 0); }} /></section>
    <div className="six">{order.slice(page * 6, page * 6 + 6).map((f, k) => <Card key={f} f={f} pos={page * 6 + k} sel={f === sel} />)}</div></div>;
  return <><section className="pod"><header><h2>Effect chain</h2><span className="count">Drag a block to reorder</span></header><Chain sel={sel} onSelect={setSel} /></section><Card key={sel} f={sel} pos={order.indexOf(sel)} /></>;
}
