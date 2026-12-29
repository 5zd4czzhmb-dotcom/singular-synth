import { useEffect, useRef, useState, type ReactNode } from "react";
import { createPortal } from "react-dom";
import { P, idx } from "../engine/core";
import { store, useParam } from "../state/store";

export function Toggle({ id, label }: { id: string; label?: string }) {
  const [v, set] = useParam(id);
  return <button className="toggle" data-p={idx(id)} role="switch" aria-checked={v > 0.5} onClick={() => set(v > 0.5 ? 0 : 1)}><i />{label ?? P[idx(id)].name}</button>;
}
export function Segments({ id, label, names }: { id: string; label?: string; names?: string[] }) {
  const [v, set] = useParam(id);
  return <div className="segments" data-p={idx(id)} role="radiogroup" aria-label={label ?? P[idx(id)].name}>{(names ?? P[idx(id)].choices!).map((c, k) => <button key={c} role="radio" aria-checked={v === k} onClick={() => set(k)}>{c}</button>)}</div>;
}
/** Native select: on iPhone it opens the system wheel, which stays easy to hit. */
export function Choice({ id, label }: { id: string; label?: string }) {
  const [v, set] = useParam(id), name = label ?? P[idx(id)].name;
  return (
    <label className="choice" data-p={idx(id)}><span>{name}</span>
      <select value={v} onChange={(e) => set(+e.target.value)}>{P[idx(id)].choices!.map((c, k) => <option key={k} value={k}>{c}</option>)}</select>
    </label>
  );
}
export function Stepper({ id, label }: { id: string; label?: string }) {
  const [v, set, i] = useParam(id), p = P[i];
  return (
    <div className="stepper" data-p={i}><span>{label ?? p.name}</span>
      <button aria-label={`${label ?? p.name} down`} onClick={() => set(v - 1)} disabled={v <= p.min}>−</button>
      <output>{(v > 0 && p.min < 0 ? "+" : "") + v}</output>
      <button aria-label={`${label ?? p.name} up`} onClick={() => set(v + 1)} disabled={v >= p.max}>+</button>
    </div>
  );
}
export function Pod({ title, children, className, on, actions, drop }: { drop?: React.HTMLAttributes<HTMLElement>; title?: string; children: ReactNode; className?: string; on?: string; actions?: ReactNode }) {
  const toggled = on ? useParam(on) : null; // `on` is constant for a given call site
  return (
    <section className={`pod ${className ?? ""}${toggled && toggled[0] < 0.5 ? " off" : ""}`} {...drop}>
      {(title || actions) && <header>
        {toggled ? <button className="power" data-p={toggled[2]} role="switch" aria-checked={toggled[0] > 0.5} aria-label={`${title} on`} onClick={() => toggled[1](toggled[0] > 0.5 ? 0 : 1)}><i /><h2>{title}</h2></button> : title && <h2>{title}</h2>}
        {actions && <div className="actions">{actions}</div>}
      </header>}
      {children}
    </section>
  );
}
export const Row = ({ children, className }: { children: ReactNode; className?: string }) => <div className={"row " + (className ?? "")}>{children}</div>;

/** steps back that close a sheet by its button: they must not close the sheet that replaces it */
let ownBack = 0, spare = 0; // spare: the step of a sheet that just closed, taken over by one that opens in its place
addEventListener("popstate", (e) => { if (ownBack > 0) { ownBack--; e.stopImmediatePropagation(); } });
export function Sheet({ title, onClose, children, className }: { className?: string; title: string; onClose: () => void; children: ReactNode }) {
  const ref = useRef<HTMLDivElement>(null);
  useEffect(() => { const k = (e: KeyboardEvent) => { if (e.key === "Escape") onClose(); }; addEventListener("keydown", k); ref.current?.querySelector<HTMLElement>("input,button")?.focus(); return () => removeEventListener("keydown", k); }, []);
  // the back button or gesture of a phone closes the sheet instead of leaving the page
  const close = useRef(onClose); close.current = onClose;
  useEffect(() => {
    if (!matchMedia("(pointer: coarse)").matches) return;
    let gone = false; const back = () => { gone = true; close.current(); };
    if (spare > 0) spare--; else history.pushState({ sheet: true }, ""); addEventListener("popstate", back);
    return () => { removeEventListener("popstate", back); if (!gone) { spare++; setTimeout(() => { if (spare > 0) { spare--; ownBack++; history.back(); } }); } };
  }, []);
  // on the application frame, so that neither a panel's clipping nor its rules reach the sheet
  return createPortal(<div className="veil" onPointerDown={(e) => { if (e.target === e.currentTarget) onClose(); }}><div className={"sheet " + (className ?? "")} role="dialog" aria-modal="true" aria-label={title} ref={ref}><header><h2>{title}</h2><button className="icon" aria-label="Close" onClick={onClose}><Icon name="close" /></button></header>{children}</div></div>, document.querySelector(".app")!);
}

const PATHS: Record<string, string> = {
  more: "M5 12v.01M12 12v.01M19 12v.01", tune: "M4 7h10M18 7h2M16 5v4M4 17h2M10 17h10M8 15v4",
  close: "M6 6l12 12M18 6L6 18", prev: "M15 5l-7 7 7 7", next: "M9 5l7 7-7 7", undo: "M9 7L4 12l5 5M4 12h10a6 6 0 010 12", redo: "M15 7l5 5-5 5M20 12H10a6 6 0 000 12", play: "M7 4.5v15l12-7.5z", stop: "M6 6h12v12H6z",
  gear: "M4 7h16M4 12h16M4 17h16",
  star: "M12 3.500l2.600 5.400 5.900.8-4.300 4.100 1 5.900L12 16.900l-5.200 2.800 1-5.900L3.500 9.700l5.900-.8z", dice: "M12 2.500l8.500 4.800v9.400L12 21.500l-8.500-4.800V7.300zM12 8v.01M8 13v.01M16 13v.01M12 16.500v.01", save: "M12 3v12M7 10l5 5 5-5M4 20h16", share: "M12 15V3M7 8l5-5 5 5M4 14v6h16v-6",
  open: "M3 7h6l2 2h10v11H3z", mutate: "M4 4c0 8 16 8 16 16M20 4c0 8-16 8-16 16M7 8h10M7 16h10", trash: "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13", plus: "M12 5v14M5 12h14", up: "M6 15l6-6 6 6", down: "M6 9l6 6 6-6", grip: "M9 6v.01M15 6v.01M9 12v.01M15 12v.01M9 18v.01M15 18v.01",
  osc: "M2 12c3-11 7-11 10 0s7 11 10 0", filter: "M2 8h8c4 0 4-5 6-3s2 15 6 15", mod: "M12 3a9 9 0 109 9M12 7a5 5 0 105 5M12 12l7-7", fx: "M12 2l3 7 7 3-7 3-3 7-3-7-7-3 7-3z", atmos: "M2 20l5-9 3 5 4-9 8 13zM17 4.500a2 2 0 100 4 2 2 0 000-4M2 8c2-1.500 4 1.500 6 0", init: "M4 12a8 8 0 108-8c-3 0-5.500 1.500-7 4M4.500 3.500V8.500H9.500", folder: "M3 6h6l2 2h10v11H3z", bass: "M3 18v-5M7 18V8M11 18v-7M15 18V5M19 18v-9", preset: "M5 4h14M5 9h14M5 14h9M5 19h9M18 14v6M15 17h6", master: "M5 20V10M5 6V4M12 20v-6M12 10V4M19 20V9M19 5V4M3 10h4M10 14h4M17 9h4",
  power: "M12 3v8M6.300 6.500a8 8 0 1011.400 0", psy: "M12 3a9 9 0 100 18 9 9 0 000-18M12 7.500a4.500 4.500 0 014.500 4.500 4.500 4.500 0 01-9 0A4.500 4.500 0 0112 7.500M12 3c4 4 4 14 0 18M12 3c-4 4-4 14 0 18",
  zoom: "M8 9l4-5 4 5M8 15l4 5 4-5",
  drop: "M12 3v10M8 9l4 4 4-4M3 14c3 0 3 6 5 6s3-4 4-4 2 4 4 4 2-6 5-6",
  compact: "M4 5h16M4 19h16M8 9l4 4 4-4", expand: "M4 5h16M4 19h16M8 15l4-4 4 4", panic: "M12 3l9.500 17h-19zM12 9.500v5M12 17.500v.01", draw: "M4 20l1-4L16 5l3 3L8 19z",
  keys: "M3 5h18v14H3zM9 5v9M15 5v9M9 19v-5M15 19v-5",
};
export const Icon = ({ name }: { name: string }) => <svg className="ico" viewBox="0 0 24 24" aria-hidden="true"><path d={PATHS[name]} /></svg>;

export function useMedia(q: string) { const [m, set] = useState(() => matchMedia(q).matches); useEffect(() => { const l = matchMedia(q), f = () => set(l.matches); l.addEventListener("change", f); return () => l.removeEventListener("change", f); }, [q]); return m; }
/** starts / ends an undo step around a custom pointer gesture */
export const gesture = { onPointerDownCapture: () => store.begin(), onPointerUp: () => store.end(), onPointerCancel: () => store.end() };
