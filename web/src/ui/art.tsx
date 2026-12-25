// Brand elements: monoline wordmark, the biomechanical skull (eyes and third eye react to the sound), 3D wave ridges, meters.
import { useEffect, useRef } from "react";
import banner from "../art/banner.webp";
import glowBanner from "../art/glow-banner.webp";
import glowPhone from "../art/glow-phone.webp";
import jawBanner from "../art/jaw-banner.webp";
import jawPhone from "../art/jaw-phone.webp";
import phone from "../art/skull-phone.webp";
import { audio } from "../engine/audio";
import { alive, onAlive } from "./alive";
import { Flow } from "./Flow";
import { COLORS, onFrame, reducedMotion, stage, useCanvas } from "./frame";

const LETTERS = ["M34 4H9a5 5 0 00-5 5v4a5 5 0 005 5h20a5 5 0 015 5v4a5 5 0 01-5 5H4", "M46 4v28", "M58 32V8l26 20V4", "M126 4H101a5 5 0 00-5 5v18a5 5 0 005 5h20a5 5 0 005-5v-8h-13", "M138 4v23a5 5 0 005 5h20a5 5 0 005-5V4", "M180 4v23a5 5 0 005 5h22", "M214 32L229 5l15 27M237 32h-12", "M256 32V4h24a5 5 0 015 5v5a5 5 0 01-5 5h-24M271 19l14 13"];
export const Wordmark = () => <svg className="wordmark" viewBox="0 0 290 36" role="img" aria-label="SINGULAR">{LETTERS.map((d) => <path key={d} d={d} />)}</svg>;

// Where the moving jaw sits in each picture, in percent, and how it moves, in its own pixels: still at the hinge, whole from `rigid` down (from art-src/jaw.py)
const JAWS = {
  banner: { src: jawBanner, x: 41.379, y: 59.583, w: 17.118, h: 40.417, px: [139, 97], hinge: 3.3, rigid: 40.3, max: 15.4 },
  phone: { src: jawPhone, x: 40.363, y: 68.391, w: 19.37, h: 31.609, px: [203, 110], hinge: 3.7, rigid: 55.3, max: 24.7 },
};
const ROOM = 1.24; // the canvas goes on below the chin
const ease = (t: number) => { const u = Math.max(0, Math.min(1, t)); return u * u * (3 - 2 * u); };
/** The original picture stays as it is; while the mouth is open its own jaw is drawn again a little lower, over the dark of the mouth. Closed: nothing is drawn. */
function Jaw({ kind }: { kind: keyof typeof JAWS }) {
  const ref = useRef<HTMLCanvasElement>(null), j = JAWS[kind], [w, h] = j.px;
  useEffect(() => {
    const el = ref.current!, c = el.getContext("2d")!, img = new Image(); img.src = j.src; let shown = -1, k = 0;
    const fit = () => { k = Math.max(0.5, Math.min(3, (el.clientWidth * (devicePixelRatio || 1) * stage.scale) / w)); el.width = Math.round(w * k); el.height = Math.round(h * ROOM * k); shown = -1; };
    fit(); const ro = new ResizeObserver(fit); ro.observe(el); addEventListener("stage", fit);
    const stop = onAlive(() => {
      const s = alive.set, open = Math.round(alive.jaw * j.max * (0.25 + 1.25 * s.jaw) * k * 4) / (4 * k); // quarter pixels are the finest visible step
      if (open === shown || !img.complete || !img.naturalWidth || !k) return;
      shown = open; el.dataset.open = open.toFixed(2); c.setTransform(1, 0, 0, 1, 0, 0); c.clearRect(0, 0, el.width, el.height); if (open <= 0) return;
      c.setTransform(k, 0, 0, k, 0, 0); c.globalAlpha = Math.min(1, open / 1.2); c.drawImage(img, w, 0, w, h, 0, 0, w, h); c.globalAlpha = 1;
      const down = (y: number) => y + open * ease((y - j.hinge) / (j.rigid - j.hinge)); let y = 0; // the branches of the bone turn around the hinge: from the front they only seem longer
      const end = Math.round(down(j.rigid) * k);
      for (let row = 0; row < end; row++) { const target = (row + 1) / k; let a = y, b = j.rigid; for (let i = 0; i < 12; i++) { const m = (a + b) / 2; if (down(m) < target) a = m; else b = m; } c.drawImage(img, 0, y, w, Math.max(0.01, b - y), 0, row / k, w, 1 / k); y = b; }
      c.drawImage(img, 0, y, w, h - y, 0, end / k, w, h - y);
    });
    return () => { stop(); ro.disconnect(); removeEventListener("stage", fit); };
  }, []);
  return <canvas ref={ref} className="jaw" style={{ left: j.x + "%", top: j.y + "%", width: j.w + "%", height: j.h * ROOM + "%" }} />;
}
/** Eyes, forehead and fibres: the light already in the picture, stronger or softer with the sound. */
function useGlow() {
  const ref = useRef<HTMLDivElement>(null);
  useEffect(() => { const still = reducedMotion(), seen: Record<string, string> = {}, put = (n: string, v: string) => { if (seen[n] !== v) ref.current?.style.setProperty(n, (seen[n] = v)); };
    return onAlive((t) => { const s = alive.set, on = s.on && s.skull, e = s.eyes * 1.4, breath = still || !on ? 0 : 0.5 + 0.5 * Math.sin(t / 900);
      put("--glow", Math.min(1, 0.16 + (on ? alive.light * e + alive.high * 0.25 * e + 0.07 * breath : 0)).toFixed(2));
      put("--deco", (on ? Math.min(0.85, (alive.low * 0.55 + alive.high * 0.35 + alive.light * 0.15) * e) : 0).toFixed(2));
      put("--hue", (on ? Math.round(s.colour * (alive.low * 46 - alive.high * 30 + 10 * Math.sin(t / 2300) * alive.light)) : 0) + "deg"); }); }, []);
  return ref;
}
const Eyes = () => <><i className="eye l" /><i className="eye r" /><i className="eye third" /></>;
export const Skull = () => <div ref={useGlow()} className="skull" aria-hidden="true"><div><img src={phone} alt="" draggable={false} /><img className="deco" src={glowPhone} alt="" draggable={false} /><Flow kind="phone" /><Jaw kind="phone" /><Eyes /></div></div>;
/** Desktop header: the skull in the middle, its cables running to both edges (drawn by art-src/banner.py). */
export const Banner = () => <div ref={useGlow()} className="banner" aria-hidden="true"><img src={banner} alt="" draggable={false} /><Flow kind="banner" /><div><img className="deco" src={glowBanner} alt="" draggable={false} /><Jaw kind="banner" /><Eyes /></div></div>;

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
  return <canvas ref={ref} className="meter" role="img" aria-label="Output level" />;
}
/** Stereo correlation: -1 out of phase, 0 wide, +1 mono. `low` measures below 120 Hz, where a club system sums to mono. */
export function Correlation({ low }: { low?: boolean }) {
  let v = 1;
  const text = useRef<HTMLOutputElement>(null);
  const ref = useCanvas((c, w, h) => {
    v += (audio.meta(low ? 6 : 5) - v) * 0.15; const m = w / 2, x = m + v * (m - 4), playing = Math.max(audio.meta(0), audio.meta(1)) > 0.002, col = v < 0 ? "#ff8f7a" : v < (low ? 0.8 : 0.25) ? "#ffc06a" : COLORS.osc;
    grid(c, w, h, 8, 1); c.fillStyle = "rgba(200,230,220,.35)"; c.fillRect(m - 0.5, 0, 1, h);
    if (playing) { c.fillStyle = col + "55"; c.fillRect(Math.min(m, x), h * 0.3, Math.abs(x - m), h * 0.4); c.fillStyle = col; c.shadowColor = col; c.shadowBlur = 8; c.fillRect(x - 2, 2, 4, h - 4); c.shadowBlur = 0; }
    if (text.current) { const t = playing ? (v > 0 ? "+" : "") + v.toFixed(2) + (low ? (v > 0.8 ? "  Mono safe" : v > 0 ? "  Wide lows" : "  Phase issue") : v > 0.95 ? "  Mono" : v > 0.25 ? "  Stereo" : v >= 0 ? "  Very wide" : "  Phase issue") : "–"; if (text.current.textContent !== t) { text.current.textContent = t; text.current.style.color = playing ? col : ""; } }
  }, true);
  return <div className="corr"><span>{low ? "Low end < 120 Hz" : "Correlation"}</span><output ref={text}>–</output><canvas ref={ref} className="well" role="img" aria-label={low ? "Low end correlation" : "Stereo correlation"} /><div className="scale"><i>-1</i><i>0</i><i>+1</i></div></div>;
}
export function Reduction() {
  const ref = useRef<HTMLElement>(null);
  useEffect(() => onFrame(() => { const d = audio.meta(7), t = d > 0.05 ? "-" + d.toFixed(1) + " dB" : "0.0 dB"; if (ref.current && ref.current.textContent !== t) { ref.current.textContent = t; ref.current.classList.toggle("hot", d > 0.5); } }), []);
  return <span className="gr">Limiter <b ref={ref}>0.0 dB</b></span>;
}
