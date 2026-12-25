// Right click on a control. Inside a host that offers one (FL Studio: "Link to controller", "Create automation clip"), the host's own menu opens;
// everywhere else, a small menu of ours.
import { useEffect, useLayoutEffect, useRef, useState } from "react";
import { createPortal } from "react-dom";
import { plugin } from "../engine/audio";
import { P, format, parse, table } from "../engine/core";
import { store, useTopic } from "../state/store";
import { stage } from "./frame";

let open: { i: number; x: number; y: number; noHostMenu?: boolean } | null = null, last = { x: 0, y: 0 };
const show = (o: typeof open) => { open = o; store.bump("menu"); };
export function openMenu(i: number, e: { clientX: number; clientY: number }) {
  last = { x: e.clientX, y: e.clientY };
  if (plugin && P[i].auto) plugin.menu(i, e.clientX, e.clientY); else show({ i, ...last });
}
/** for a display that holds several parameters: which one is under the pointer */
export const menuAt = (find: (x: number, y: number) => number) => ({ onContextMenu: (e: React.MouseEvent) => { e.preventDefault(); e.stopPropagation(); const r = e.currentTarget.getBoundingClientRect(), i = find((e.clientX - r.left) / r.width, (e.clientY - r.top) / r.height); if (i >= 0) openMenu(i, e); } });

export function installMenu() {
  addEventListener("contextmenu", (e) => { const t = e.target as HTMLElement; if (/INPUT|TEXTAREA/.test(t.tagName)) return; e.preventDefault(); if ((e as PointerEvent).pointerType === "touch") return; const p = t.closest<HTMLElement>("[data-p]"); if (p) openMenu(+p.dataset.p!, e); });
  addEventListener("pointerdown", (e) => { if (e.button === 2) e.stopPropagation(); }, true); // a right click must not grab the control
  if (plugin) plugin.onNoMenu = (i) => show({ i, ...last, noHostMenu: true });
}

export function MenuLayer() {
  useTopic("menu"); const box = useRef<HTMLDivElement>(null), [typing, type] = useState(false), o = open;
  useEffect(() => { type(false); if (!o) return; const out = (e: Event) => { if (!box.current?.contains(e.target as Node)) show(null); }, k = (e: KeyboardEvent) => { if (e.key === "Escape") show(null); }; addEventListener("pointerdown", out, true); addEventListener("wheel", out, true); addEventListener("keydown", k); return () => { removeEventListener("pointerdown", out, true); removeEventListener("wheel", out, true); removeEventListener("keydown", k); }; }, [o]);
  useLayoutEffect(() => { const el = box.current; if (!el || !o) return; const r = el.getBoundingClientRect(), k = stage.scale; el.style.left = Math.max(4, Math.min(o.x, innerWidth - r.width - 6)) / k + "px"; el.style.top = Math.max(4, Math.min(o.y, innerHeight - r.height - 6)) / k + "px"; });
  if (!o) return null;
  const p = P[o.i], v = store.get(o.i), routes = store.routes().filter((r) => r.dst === o.i), act = (f: () => void) => () => { f(); show(null); };
  return createPortal(<div ref={box} className="menu" role="menu" aria-label={`${p.group} ${p.name}`}>
    <header><b>{p.name}</b><span>{p.group}</span></header>
    {typing ? <input autoFocus defaultValue={format(o.i, v)} aria-label="Value" onFocus={(e) => e.target.select()} onKeyDown={(e) => { e.stopPropagation(); if (e.key === "Escape") show(null); if (e.key === "Enter") { const n = parse(o.i, e.currentTarget.value); if (n !== null) store.edit(() => store.set(o.i, n)); show(null); } }} />
      : !p.choices && p.curve !== 4 && <button role="menuitem" onClick={() => type(true)}>Type a value<span>{format(o.i, v)}</span></button>}
    <button role="menuitem" onClick={act(() => store.edit(() => store.set(o.i, p.def)))}>Reset<span>{format(o.i, p.def)}</span></button>
    {routes.map((r) => <button key={r.k} role="menuitem" onClick={act(() => store.clearSlot(r.k))}>Remove {table.sources[r.src]}<span>{Math.round(r.amt * 100)}%</span></button>)}
    {o.noHostMenu && <p>This host has no menu for plugin parameters. Move the control once, then use the host's own list of parameters: it is there as “{p.group} {p.name}”.</p>}
  </div>, document.querySelector(".app")!);
}
