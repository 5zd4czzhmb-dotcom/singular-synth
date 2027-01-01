// What the displays are drawn with: ribbed cables, vertebrae and eyes, lit from the inside like the branches of the skull.
/** the light of the branches, from the root to the tip */
export const LIVING = ["#4fe3a6", "#45dbe2", "#8f84e8"];
type C = CanvasRenderingContext2D;
export const reach = (c: C, x0: number, y0: number, x1: number, y1: number, colors = LIVING) => { const g = c.createLinearGradient(x0, y0, x1, y1); colors.forEach((v, k) => g.addColorStop(k / (colors.length - 1), v)); return g; };

/** A ribbed cable with light running inside. `trace` makes the path; `light` is a colour or a gradient; `t` moves the pulses, 0 keeps it still. */
export function cable(c: C, trace: () => void, light: string | CanvasGradient, t: number, size = 1) {
  c.save(); c.lineJoin = c.lineCap = "round"; trace();
  c.globalAlpha = 0.13; c.strokeStyle = light; c.lineWidth = 15 * size; c.stroke(); c.globalAlpha = 0.2; c.lineWidth = 10.5 * size; c.stroke();
  c.globalAlpha = 1; c.strokeStyle = "#050b0b"; c.lineWidth = 7.4 * size; c.stroke(); c.strokeStyle = "#2c3c39"; c.lineWidth = 5.8 * size; c.stroke();
  c.lineCap = "butt"; c.setLineDash([1.1 * size, 2.3 * size]); c.strokeStyle = "#7d958d"; c.globalAlpha = 0.6; c.lineWidth = 5.8 * size; c.stroke(); c.setLineDash([]); c.lineCap = "round";
  c.globalAlpha = 0.5; c.strokeStyle = light; c.lineWidth = 3.6 * size; c.stroke(); c.globalAlpha = 1; c.lineWidth = 1.7 * size; c.stroke();
  if (t) { c.setLineDash([16, 110]); c.lineDashOffset = -t * 0.055; c.strokeStyle = "#effff8"; c.globalAlpha = 0.28; c.lineWidth = 5 * size; c.stroke(); c.globalAlpha = 0.95; c.lineWidth = 1.7 * size; c.stroke(); }
  c.restore();
}
/** The flesh under a curve: threads that hang from it, fading out */
export function threads(c: C, area: () => void, light: string | CanvasGradient, w: number, h: number, t: number) {
  c.save(); area(); c.clip(); const g = c.createLinearGradient(0, 0, 0, h); g.addColorStop(0, "rgba(70,225,190,.26)"); g.addColorStop(1, "rgba(70,225,190,.02)"); c.fillStyle = g; c.fillRect(0, 0, w, h);
  c.strokeStyle = light; c.lineWidth = 0.8; for (let k = 0; k * 9 < w + 20; k++) { c.globalAlpha = 0.12 + 0.12 * Math.sin(k * 1.7 + t / 900); c.beginPath(); for (let y = 0; y <= h; y += 8) c[y ? "lineTo" : "moveTo"](k * 9 + 3.5 * Math.sin(y / 15 + k * 0.9 + t / 1700), y); c.stroke(); } c.restore();
}
/** An eye of the skull: a handle to take hold of */
export function eye(c: C, x: number, y: number, r: number, color: string, open = 1) {
  c.save(); c.translate(x, y); let g = c.createRadialGradient(0, 0, r * 0.4, 0, 0, r * 2.1); g.addColorStop(0, color); g.addColorStop(1, color + "00"); c.globalAlpha = 0.34 * open; c.fillStyle = g; c.beginPath(); c.arc(0, 0, r * 2.1, 0, 7); c.fill(); c.globalAlpha = 1;
  g = c.createLinearGradient(-r, -r, r, r); g.addColorStop(0, "#aebdb6"); g.addColorStop(0.5, "#46544f"); g.addColorStop(1, "#151d1c"); c.fillStyle = g; c.beginPath(); c.arc(0, 0, r, 0, 7); c.fill(); c.fillStyle = "#050a0a"; c.beginPath(); c.arc(0, 0, r * 0.76, 0, 7); c.fill();
  c.strokeStyle = color; c.globalAlpha = 0.75 * open; c.lineWidth = Math.max(0.7, r * 0.1); c.setLineDash([r * 0.16, r * 0.2]); c.beginPath(); c.arc(0, 0, r * 0.58, 0, 7); c.stroke(); c.setLineDash([]); c.globalAlpha = open;
  g = c.createRadialGradient(0, 0, 0, 0, 0, r * 0.5); g.addColorStop(0, "#f2fff9"); g.addColorStop(0.35, color); g.addColorStop(1, color + "00"); c.fillStyle = g; c.beginPath(); c.arc(0, 0, r * 0.5, 0, 7); c.fill(); c.restore();
}
/** A spine that grows from y0 to y1: one plate of bone on the other, lit from within; the last one glows */
export function spine(c: C, x: number, w: number, y0: number, y1: number, light: string | CanvasGradient, tip: string, on = true, hit = 0) {
  const up = y1 < y0 ? -1 : 1, len = Math.abs(y1 - y0), pitch = 5.4, n = Math.ceil(len / pitch), mid = x + w / 2; c.save();
  if (on && len > 3) { const g = c.createLinearGradient(x - 5, 0, x + w + 5, 0); g.addColorStop(0, "rgba(69,219,190,0)"); g.addColorStop(0.5, `rgba(69,219,190,${0.2 + 0.3 * hit})`); g.addColorStop(1, "rgba(69,219,190,0)"); c.fillStyle = g; c.fillRect(x - 5, Math.min(y0, y1), w + 10, len); }
  const body = c.createLinearGradient(x, 0, x + w, 0); for (const [p, v] of [[0, "#0a1211"], [0.14, "#b3c4bc"], [0.3, "#4b5c57"], [0.68, "#2c3a36"], [0.9, "#6c7f78"], [1, "#070d0c"]] as const) body.addColorStop(p, v);
  for (let k = 0; k < n; k++) { const a = y0 + up * k * pitch, size = Math.min(pitch - 1.3, len - k * pitch); if (size < 0.6) break; const ww = w * (0.84 + 0.16 * Math.abs(Math.sin(k * 1.05 + 0.5))), top = up < 0 ? a - size : a, near = (k + 1) / n;
    c.globalAlpha = 1; c.fillStyle = body; c.beginPath(); c.roundRect(mid - ww / 2, top, ww, size, 1.8); c.fill();
    if (on) { c.fillStyle = light; c.globalAlpha = 0.3 + 0.55 * near + 0.15 * hit; c.beginPath(); c.roundRect(mid - ww * 0.33, top + size * 0.14, ww * 0.66, size * 0.72, 1.4); c.fill(); c.fillStyle = "#eafff6"; c.globalAlpha = 0.16 + 0.5 * near * near; c.fillRect(mid - ww * 0.13, top + size * 0.32, ww * 0.26, size * 0.36); } }
  c.globalAlpha = 1; eye(c, mid, y1, Math.min(7.5, Math.max(3.4, w * 0.36)), on ? tip : "#4b5c58", on ? 1 : 0.35); c.restore();
}
/** The line that everything grows from */
export function root(c: C, y: number, w: number, t: number) { c.save(); c.globalAlpha = 0.5; cable(c, () => { c.beginPath(); for (let x = -4; x <= w + 4; x += 6) c[x > -4 ? "lineTo" : "moveTo"](x, y + 0.9 * Math.sin(x / 17)); }, "#2f9c86", t, 0.5); c.restore(); }
