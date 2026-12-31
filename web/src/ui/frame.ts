// One shared animation loop; paused when the page is hidden.
import { createContext, useContext, useEffect, useRef, useState } from "react";
const jobs = new Set<(t: number) => void>();
let id = 0;
const loop = (t: number) => { id = requestAnimationFrame(loop); jobs.forEach((j) => j(t)); };
export function onFrame(f: (t: number) => void) { jobs.add(f); if (!id) id = requestAnimationFrame(loop); return () => { jobs.delete(f); if (!jobs.size) { cancelAnimationFrame(id); id = 0; } }; }
export const reducedMotion = () => matchMedia("(prefers-reduced-motion: reduce)").matches;

// ---- the desktop rack is laid out on at least 1440 x 900 units, then scaled as a whole: nothing is ever cut, whatever the window size
const RACK = [1440, 900];
export const stage = { scale: 1 };
export const Wide = createContext(false);
export const useWide = () => useContext(Wide);
export function useStage(wide: boolean) {
  const size = () => { const w = innerWidth, h = innerHeight, k = wide ? Math.min(w / RACK[0], h / RACK[1], 2.5) : 1; return { w: w / k, h: h / k, k }; };
  const [s, set] = useState(size);
  useEffect(() => { const f = () => set(size()); f(); addEventListener("resize", f); return () => removeEventListener("resize", f); }, [wide]);
  stage.scale = s.k;
  useEffect(() => { dispatchEvent(new Event("stage")); }, [s.k]);
  return wide ? { width: s.w, height: s.h, transform: `scale(${s.k})`, transformOrigin: "0 0" } : undefined;
}

/** Canvas that follows its CSS size; `draw` runs every frame when `animate`, otherwise when `deps` change. */
export function useCanvas(draw: (c: CanvasRenderingContext2D, w: number, h: number, t: number) => void, animate: boolean, deps: unknown[] = []) {
  const ref = useRef<HTMLCanvasElement>(null);
  const fn = useRef(draw);
  fn.current = draw;
  const paint = useRef<(t: number) => void>(() => {});
  useEffect(() => {
    const el = ref.current!, c = el.getContext("2d")!;
    let w = 0, h = 0;
    paint.current = (t) => { if (!w) return; const r = el.width / w; c.setTransform(r, 0, 0, r, 0, 0); c.clearRect(0, 0, w, h); fn.current(c, w, h, t); };
    const fit = () => { const r = Math.min(3, (devicePixelRatio || 1) * stage.scale); w = el.clientWidth; h = el.clientHeight; el.width = Math.max(1, w * r); el.height = Math.max(1, h * r); paint.current(performance.now()); }, ro = new ResizeObserver(fit);
    ro.observe(el); addEventListener("stage", fit);
    const stop = animate ? onFrame((t) => paint.current(t)) : () => {};
    return () => { ro.disconnect(); removeEventListener("stage", fit); stop(); };
  }, [animate]);
  useEffect(() => { paint.current(performance.now()); }, deps);
  return ref;
}
export const css = (el: Element, name: string) => getComputedStyle(el).getPropertyValue(name).trim();
/** The canvases use the same roles as the style sheet: green makes the sound, blue moves it, violet bends it. */
export const COLORS = { osc: "#5ff0b6", filter: "#5ff0b6", filter2: "#c3e86b", alt: "#58b4e8", mod: "#62b8f2", violet: "#8f84e8", psy: "#a596ff", psy2: "#dd9cf2" };
