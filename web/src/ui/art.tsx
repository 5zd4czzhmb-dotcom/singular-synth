// Brand elements: monoline wordmark, the biomechanical skull (eyes and third eye react to the sound), 3D wave ridges, meters.
import { useEffect, useRef } from "react";
import wide from "../art/skull-wide.webp";
import phone from "../art/skull-phone.webp";
import { audio } from "../engine/audio";
import { COLORS, onFrame, reducedMotion, useCanvas } from "./frame";

const LETTERS = ["M34 4H9a5 5 0 00-5 5v4a5 5 0 005 5h20a5 5 0 015 5v4a5 5 0 01-5 5H4", "M46 4v28", "M58 32V8l26 20V4", "M126 4H101a5 5 0 00-5 5v18a5 5 0 005 5h20a5 5 0 005-5v-8h-13", "M138 4v23a5 5 0 005 5h20a5 5 0 005-5V4", "M180 4v23a5 5 0 005 5h22", "M214 32L229 5l15 27M237 32h-12", "M256 32V4h24a5 5 0 015 5v5a5 5 0 01-5 5h-24M271 19l14 13"];
export const Wordmark = () => <svg className="wordmark" viewBox="0 0 290 36" role="img" aria-label="SINGULAR">{LETTERS.map((d) => <path key={d} d={d} />)}</svg>;

export function Skull({ variant }: { variant: "wide" | "phone" }) {
  const ref = useRef<HTMLDivElement>(null);
  useEffect(() => { let v = 0; const still = reducedMotion(); return onFrame((t) => { const l = Math.min(1, Math.max(audio.meta(0), audio.meta(1)) * 1.3); v += (l - v) * (l > v ? 0.5 : 0.12); ref.current?.style.setProperty("--glow", (0.16 + v * 0.84 + (still ? 0 : 0.07 * Math.sin(t / 900))).toFixed(3)); }); }, []);
  return <div ref={ref} className={"skull " + variant} aria-hidden="true"><div><img src={variant === "wide" ? wide : phone} alt="" draggable={false} /><i className="eye l" /><i className="eye r" /><i className="eye third" /></div></div>;
}

/** Stack of curves drawn back to front in a skewed perspective. rows[0] is the back. */
export function ridges(c: CanvasRenderingContext2D, w: number, h: number, rows: ArrayLike<number>[], opts: { lit?: number; amp?: number; dim?: boolean } = {}) {
  const n = rows.length, sx = w * 0.2, sy = h * 0.42, rw = w - sx - 10, amp = (opts.amp ?? 0.2) * h;
  c.lineJoin = "round";
  for (let k = 0; k < n; k++) {
    const f = n > 1 ? k / (n - 1) : 1, x0 = 5 + (1 - f) * sx, y0 = h * 0.3 + f * sy, r = rows[k], m = r.length, lit = opts.lit !== undefined && Math.abs(k - opts.lit) < 0.5;
    const g = c.createLinearGradient(x0, 0, x0 + rw, 0), a = opts.dim ? 0.25 : 0.35 + 0.55 * f;
    g.addColorStop(0, `rgba(${110 - 30 * f},${190 + 40 * f},${150},${a})`); g.addColorStop(0.5, `rgba(${95},${240},${175 - 10 * f},${a})`); g.addColorStop(1, `rgba(${90},${165 + 40 * f},${235},${a})`);
    c.beginPath(); for (let i = 0; i < m; i++) c[i ? "lineTo" : "moveTo"](x0 + (i / (m - 1)) * rw, y0 - Math.max(-1.4, Math.min(1.4, r[i])) * amp);
    c.strokeStyle = lit ? "#d8ffe9" : g; c.lineWidth = lit ? 2.2 : 1.15; if (lit) { c.shadowColor = COLORS.osc; c.shadowBlur = 14; } c.stroke(); c.shadowBlur = 0;
  }
}
export function grid(c: CanvasRenderingContext2D, w: number, h: number, nx = 8, ny = 4) { c.strokeStyle = "rgba(140,190,180,.09)"; c.lineWidth = 1; c.beginPath(); for (let k = 1; k < nx; k++) { c.moveTo((k / nx) * w, 0); c.lineTo((k / nx) * w, h); } for (let k = 1; k < ny; k++) { c.moveTo(0, (k / ny) * h); c.lineTo(w, (k / ny) * h); } c.stroke(); }

/** Oscilloscope, triggered on a rising zero crossing so that notes stand still. */
export function Scope({ className }: { className?: string }) {
  const d = new Float32Array(4096);
  const ref = useCanvas((c, w, h) => {
    grid(c, w, h); const m = h / 2; let s = 0; const an = audio.running ? audio.analyser : null;
    if (an) { an.getFloatTimeDomainData(d); for (let i = 1; i < 2000; i++) if (d[i - 1] <= 0 && d[i] > 0) { s = i; break; } }
    for (const [lag, col, wd] of [[260, "rgba(88,180,232,.45)", 1.4], [0, COLORS.osc, 1.9]] as const) { c.beginPath(); for (let x = 0; x <= w; x += 1.5) { const v = an ? d[Math.min(4095, s + lag + Math.floor((x / w) * 1500))] : 0; c[x ? "lineTo" : "moveTo"](x, m - v * m * 0.94); } c.strokeStyle = col; c.lineWidth = wd; c.shadowColor = COLORS.osc; c.shadowBlur = lag ? 0 : 7; c.stroke(); c.shadowBlur = 0; }
  }, true);
  return <canvas ref={ref} className={"well " + (className ?? "")} aria-hidden="true" />;
}
export function Spectrum({ className }: { className?: string }) {
  const d = new Uint8Array(2048), hold = new Float32Array(72);
  const ref = useCanvas((c, w, h) => {
    grid(c, w, h); const an = audio.running ? audio.analyser : null; if (an) an.getByteFrequencyData(d); const n = Math.min(72, Math.floor(w / 5)), sr = audio.ctx?.sampleRate ?? 48000;
    const g = c.createLinearGradient(0, h, 0, 0); g.addColorStop(0, "rgba(88,180,232,.55)"); g.addColorStop(0.55, "#4fdca4"); g.addColorStop(1, "#c8ffe2");
    for (let k = 0; k < n; k++) { const a = (25 * Math.pow(760, k / n) / sr) * 4096, b = Math.max(a + 1, (25 * Math.pow(760, (k + 1) / n) / sr) * 4096); let v = 0; if (an) for (let i = Math.floor(a); i < b; i++) v = Math.max(v, d[i] ?? 0); v /= 255; hold[k] = Math.max(v, hold[k] - 0.008); const bw = w / n; c.fillStyle = g; c.fillRect(k * bw + 0.75, h - v * h * 0.95, bw - 1.5, v * h * 0.95); if (hold[k] > 0.01) { c.fillStyle = "rgba(200,255,226,.6)"; c.fillRect(k * bw + 0.75, h - hold[k] * h * 0.95 - 1.5, bw - 1.5, 1.5); } }
  }, true);
  return <canvas ref={ref} className={"well " + (className ?? "")} aria-hidden="true" />;
}
/** Scrolling 3D history of the output waveform. */
export function Terrain({ className }: { className?: string }) {
  const d = new Float32Array(4096), rows: Float32Array[] = Array.from({ length: 26 }, (_, k) => Float32Array.from({ length: 90 }, (_, i) => 0.42 * Math.sin(i * 0.12 + k * 0.32) * Math.sin(i * 0.05 + k * 0.17) + 0.2 * Math.sin(i * 0.31 - k * 0.4))); let last = 0;
  const ref = useCanvas((c, w, h, t) => {
    if (audio.running && t - last > 45 && Math.max(audio.meta(0), audio.meta(1)) > 0.004) { last = t; audio.analyser!.getFloatTimeDomainData(d); let s = 0; for (let i = 1; i < 2000; i++) if (d[i - 1] <= 0 && d[i] > 0) { s = i; break; } const r = rows.shift()!; let pk = 0.12; for (let i = 0; i < 90; i++) { r[i] = d[s + i * 14]; pk = Math.max(pk, Math.abs(r[i])); } for (let i = 0; i < 90; i++) r[i] *= 0.85 / pk; rows.push(r); }
    ridges(c, w, h, rows, { amp: 0.22 });
  }, true);
  return <canvas ref={ref} className={"well " + (className ?? "")} aria-hidden="true" />;
}
export function Meter() {
  const ref = useCanvas((c, w, h) => { for (let s = 0; s < 2; s++) { const db = 20 * Math.log10(audio.meta(s as 0 | 1) + 1e-5), n = 18, on = Math.round(((db + 48) / 48) * n), bh = (h - 3) / 2; for (let k = 0; k < n; k++) { c.fillStyle = k < on ? (k > 15 ? "#ffc06a" : "#5ff0b6") : "rgba(140,190,180,.14)"; c.fillRect((k / n) * w, s * (bh + 3), w / n - 1.5, bh); } } }, true);
  return <canvas ref={ref} className="meter" role="img" aria-label="Niveau de sortie" />;
}
