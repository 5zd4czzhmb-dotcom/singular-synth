import { useEffect, useRef, useState } from "react";
import { audio } from "../engine/audio";
import { P, format, idx, isStepped, parse, toNorm, toReal } from "../engine/core";
import { store, useTopic } from "../state/store";
import { onFrame } from "./frame";

const START = 135, SWEEP = 270;
const polar = (a: number, r: number) => { const t = (a * Math.PI) / 180; return [50 + r * Math.cos(t), 50 + r * Math.sin(t)]; };
function arc(from: number, to: number, r: number) {
  if (Math.abs(to - from) < 0.002) return "";
  const a = START + SWEEP * Math.min(from, to), b = START + SWEEP * Math.max(from, to), [x0, y0] = polar(a, r), [x1, y1] = polar(b, r);
  return `M${x0.toFixed(2)} ${y0.toFixed(2)}A${r} ${r} 0 ${b - a > 180 ? 1 : 0} 1 ${x1.toFixed(2)} ${y1.toFixed(2)}`;
}

/** The cap is carved six times the same, so 24 pictures over a sixth of a turn show every position with the light standing still; CSS turns the last degree. */
function capAt(angle: number) { const a = ((angle % 60) + 60) % 60, k = Math.round(a / 2.5) % 24, rest = a - Math.round(a / 2.5) * 2.5; return { backgroundPosition: `${(k % 6) * 20}% ${Math.floor(k / 6) * (100 / 3)}%`, transform: `rotate(${rest.toFixed(2)}deg)` }; }

/** Numeric read-out that turns into a text field. */
export function Value({ i, className }: { i: number; className?: string }) {
  const [editing, setEditing] = useState(false);
  useTopic("p" + i);
  const v = store.get(i);
  if (editing)
    return (
      <input className="value-edit" autoFocus defaultValue={format(i, v)} aria-label={`${P[i].name} value`} inputMode={P[i].unit === "note" ? "text" : "decimal"}
        onFocus={(e) => e.target.select()}
        onBlur={(e) => { const n = parse(i, e.target.value); if (n !== null) store.edit(() => store.set(i, n)); setEditing(false); }}
        onKeyDown={(e) => { e.stopPropagation(); if (e.key === "Enter") e.currentTarget.blur(); if (e.key === "Escape") setEditing(false); }} />
    );
  return <button className={"value " + (className ?? "")} onClick={() => setEditing(true)} aria-label={`${P[i].name} : ${format(i, v)}, tap to type`}>{format(i, v)}</button>;
}

/** Shared drag behaviour for every rotary or draggable control. */
export function useDrag(i: number, opts: { pixels?: number; snap?: number[] } = {}) {
  const last = useRef({ y: 0, x: 0, n: 0, tap: 0, moved: false });
  return {
    onPointerDown(e: React.PointerEvent) {
      if (e.button) return;
      e.currentTarget.setPointerCapture(e.pointerId);
      (e.currentTarget as HTMLElement).focus?.({ preventScroll: true });
      const now = performance.now(), l = last.current;
      store.begin();
      if (store.armed) {
        const r = store.routes().find((q) => q.src === store.armed && q.dst === i);
        if (P[i].mod && !r) store.route(store.armed, i, 0.2);
        l.n = store.routes().find((q) => q.src === store.armed && q.dst === i)?.amt ?? 0;
      } else {
        if (now - l.tap < 300 && !l.moved) store.set(i, P[i].def);
        l.n = toNorm(i, store.get(i));
      }
      l.y = e.clientY; l.x = e.clientX; l.tap = now; l.moved = false;
    },
    onPointerMove(e: React.PointerEvent) {
      if (!e.currentTarget.hasPointerCapture(e.pointerId)) return;
      const l = last.current, d = l.y - e.clientY + (e.clientX - l.x) * 0.6;
      l.y = e.clientY; l.x = e.clientX;
      if (!d) return;
      if (Math.abs(d) > 0.6) l.moved = true;
      const steps = isStepped(i) ? P[i].max - P[i].min : 0;
      const range = (opts.pixels ?? (steps ? Math.min(260, Math.max(90, steps * 13)) : 210)) * (e.shiftKey ? 8 : 1);
      if (store.armed) { if (!P[i].mod) return; l.n = Math.min(1, Math.max(-1, l.n + d / (range * 0.9))); store.route(store.armed, i, Math.abs(l.n) < 0.004 ? 0 : l.n); return; }
      l.n = Math.min(1, Math.max(0, l.n + d / range));
      const v = toReal(i, l.n); // snapping: the nearest listed value, free with Shift
      store.set(i, opts.snap && !e.shiftKey ? opts.snap.reduce((a, b) => (Math.abs(toNorm(i, b) - l.n) < Math.abs(toNorm(i, a) - l.n) ? b : a)) : v);
    },
    onPointerUp() { store.end(); },
    onPointerCancel() { store.end(); },
  };
}

export function Knob({ id, label, size = "m", snap, idle, title }: { id: string; label?: string; size?: "s" | "m" | "l" | "xl"; snap?: number[]; idle?: boolean; title?: string }) {
  const i = idx(id), p = P[i];
  useTopic("p" + i); useTopic("armed"); useTopic("mods");
  const root = useRef<HTMLDivElement>(null), dot = useRef<SVGCircleElement>(null), ring = useRef<SVGPathElement>(null);
  const drag = useDrag(i, { snap });
  const v = store.get(i), n = toNorm(i, v), zero = p.min === -p.max ? toNorm(i, 0) : 0;
  const routes = p.mod ? store.routes().filter((r) => r.dst === i) : [];
  const armedRoute = store.armed ? routes.find((r) => r.src === store.armed) : undefined;
  const angle = START + SWEEP * n;

  // live value: the ring runs from the setting to where LFOs, envelopes and macros hold the parameter right now
  useEffect(() => {
    if (!p.mod) return;
    let shown = false, was = "";
    return onFrame(() => {
      const el = dot.current; if (!el) return;
      const live = audio.live(i), base = toNorm(i, store.get(i));
      const on = live !== null && Math.abs(live - base) > 0.004 && audio.meta(2) + (/^fx|^master/.test(p.id) ? 1 : 0) > 0;
      if (on) { const [x, y] = polar(START + SWEEP * live!, 45.5); el.setAttribute("cx", x.toFixed(1)); el.setAttribute("cy", y.toFixed(1)); const d = arc(base, live!, 46.5); if (d !== was) ring.current!.setAttribute("d", (was = d)); }
      if (on !== shown) { shown = on; el.style.opacity = ring.current!.style.opacity = on ? "1" : "0"; }
    });
  }, [i]);

  useEffect(() => { // wheel must be non-passive to stop the page from scrolling
    const el = root.current!; let t = 0;
    const w = (e: WheelEvent) => { e.preventDefault(); store.begin(); const s = isStepped(i) ? 1 / (p.max - p.min) : e.shiftKey ? 0.002 : 0.012; store.set(i, toReal(i, toNorm(i, store.get(i)) - Math.sign(e.deltaY || e.deltaX) * s)); clearTimeout(t); t = window.setTimeout(() => store.end(), 250); };
    el.addEventListener("wheel", w, { passive: false });
    return () => el.removeEventListener("wheel", w);
  }, [i]);

  const key = (e: React.KeyboardEvent) => {
    const s = isStepped(i) ? 1 / (p.max - p.min) : e.shiftKey ? 0.002 : 0.02, d = { ArrowUp: s, ArrowRight: s, ArrowDown: -s, ArrowLeft: -s }[e.key];
    if (d) { e.preventDefault(); store.edit(() => store.set(i, toReal(i, toNorm(i, store.get(i)) + d))); }
    if (e.key === "Delete" || e.key === "Backspace") store.edit(() => store.set(i, p.def));
  };
  const name = label ?? p.name;
  return (
    <div className={`knob knob-${size}${store.armed ? (p.mod ? " can-mod" : " no-mod") : ""}${idle ? " idle" : ""}`} title={title} data-p={i}>
      <div ref={root} className="dial" role="slider" tabIndex={0} aria-label={name} aria-valuemin={p.min} aria-valuemax={p.max} aria-valuenow={v} aria-valuetext={format(i, v)} data-param={p.mod ? i : undefined} onKeyDown={key} {...drag}>
        <i className="cap" style={capAt(angle)} /><svg viewBox="0 0 100 100" aria-hidden="true">
          <path className="track" d={arc(0, 1, 40)} />
          <path className="amount-halo" d={arc(zero, n, 40)} /><path className="amount" d={arc(zero, n, 40)} /><path className="amount-core" d={arc(zero, n, 40)} />
          {routes.map((r) => <path key={r.k} className="mod-range" d={arc(Math.max(0, Math.min(1, n - (r.src <= 4 || (r.src >= 9 && r.src <= 14) ? r.amt : 0))), Math.max(0, Math.min(1, n + r.amt)), 46.5)} />)}
          <path ref={ring} className="mod-live" style={{ opacity: 0 }} />
          <g transform={`rotate(${angle} 50 50)`}><path className="needle-halo" d="M66 50 L78 50" /><path className="needle" d="M67 50 L78 50" /></g>
          <circle ref={dot} className="live" r="3.4" style={{ opacity: 0 }} />
        </svg>
      </div>
      <span className="knob-name">{name}</span>
      {store.armed && p.mod ? <span className="value mod-value">{armedRoute ? (armedRoute.amt > 0 ? "+" : "") + Math.round(armedRoute.amt * 100) + "%" : "–"}</span> : <Value i={i} />}
    </div>
  );
}
