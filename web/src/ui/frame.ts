// One shared animation loop; paused when the page is hidden.
import { useEffect, useRef } from "react";
const jobs = new Set<(t: number) => void>();
let id = 0;
const loop = (t: number) => { id = requestAnimationFrame(loop); jobs.forEach((j) => j(t)); };
export function onFrame(f: (t: number) => void) { jobs.add(f); if (!id) id = requestAnimationFrame(loop); return () => { jobs.delete(f); if (!jobs.size) { cancelAnimationFrame(id); id = 0; } }; }
export const reducedMotion = () => matchMedia("(prefers-reduced-motion: reduce)").matches;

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
    const ro = new ResizeObserver(() => { const r = Math.min(2, devicePixelRatio || 1); w = el.clientWidth; h = el.clientHeight; el.width = Math.max(1, w * r); el.height = Math.max(1, h * r); paint.current(performance.now()); });
    ro.observe(el);
    const stop = animate ? onFrame((t) => paint.current(t)) : () => {};
    return () => { ro.disconnect(); stop(); };
  }, [animate]);
  useEffect(() => { paint.current(performance.now()); }, deps);
  return ref;
}
export const css = (el: Element, name: string) => getComputedStyle(el).getPropertyValue(name).trim();
export const COLORS = { osc: "#5ff0b6", filter: "#5ff0b6", alt: "#58b4e8", mod: "#6fe796", violet: "#8f84e8" };
