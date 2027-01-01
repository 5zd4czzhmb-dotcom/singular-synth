// The drawing on the forehead wakes up while the eyes narrow: the same sacred geometry, turning, folding and growing out of the third eye,
// and waves of light that run away from it through the engravings of the bone. Nothing is drawn while the eyes are open.
import { useEffect, useRef } from "react";
import banner from "../art/banner.webp";
import phone from "../art/skull-phone.webp";
import { alive, onAlive } from "./alive";
import { stage } from "./frame";

// box: part of the picture that is covered, in its own pixels; view: size of the whole picture; eye: middle of the drawing; r: its radius; star: a hexagram on the phone, a web of hexagons on the desktop
const BROWS = {
  banner: { src: banner, at: [1415, 0], view: [1370, 406], box: [562, 0, 246, 128], eye: [684.5, 76], r: 50, star: false },
  phone: { src: phone, at: [0, 0], view: [1048, 348], box: [412, 4, 224, 126], eye: [524, 70], r: 53, star: true },
};
const TAU = Math.PI * 2, mix = (a: number, b: number, t: number) => a + (b - a) * t;
/** emerald, turquoise, glacier, violet and a touch of red: the colours of the branches, round and round */
const ROAD = [[80, 240, 170], [66, 230, 200], [69, 219, 226], [110, 170, 245], [143, 120, 240], [215, 70, 95], [143, 120, 240], [69, 219, 226], [66, 230, 200]];
const colour = (p: number, a: number) => { const q = (((p % 1) + 1) % 1) * ROAD.length, i = Math.floor(q), f = q - i, x = ROAD[i], y = ROAD[(i + 1) % ROAD.length]; return `rgba(${x.map((v, k) => Math.round(mix(v, y[k], f))).join()},${Math.max(0, a).toFixed(3)})`; };

export function Brow({ kind }: { kind: keyof typeof BROWS }) {
  const ref = useRef<HTMLCanvasElement>(null), j = BROWS[kind], [bx, by, bw, bh] = j.box;
  useEffect(() => {
    const el = ref.current!, c = el.getContext("2d")!, waves = document.createElement("canvas"), w = waves.getContext("2d")!; let k = 1, last = 0, spin = 0, clean = true, lines: HTMLCanvasElement | null = null;
    const fit = () => { k = Math.max(1, Math.min(4, (el.clientWidth * (devicePixelRatio || 1) * stage.scale) / bw)); el.width = Math.round(bw * k); el.height = Math.round(bh * k); clean = true; };
    fit(); const ro = new ResizeObserver(fit); ro.observe(el); addEventListener("stage", fit);
    // the engravings: what is bright in the original picture, fading out towards the brows, which move
    const img = new Image(); img.onload = () => {
      const m = document.createElement("canvas"); m.width = waves.width = bw; m.height = waves.height = bh; const x = m.getContext("2d", { willReadFrequently: true })!; x.drawImage(img, j.at[0] + bx, j.at[1] + by, bw, bh, 0, 0, bw, bh); const d = x.getImageData(0, 0, bw, bh), p = d.data;
      for (let i = 0; i < p.length; i += 4) { const X = (i / 4) % bw, Y = Math.floor(i / 4 / bw), l = (p[i] * 0.3 + p[i + 1] * 0.6 + p[i + 2] * 0.1) / 255, side = Math.min(1, (1 - Math.abs(X - bw / 2) / (bw / 2)) * 3.2), low = Math.min(1, (bh - Y) / 34); p[i] = p[i + 1] = p[i + 2] = 255; p[i + 3] = Math.max(0, Math.min(1, (l - 0.3) * 2.3)) * side * low * 255; }
      x.putImageData(d, 0, 0); lines = m;
    }; img.src = j.src;
    const ex = j.eye[0] - bx, ey = j.eye[1] - by, R = j.r;
    /** a closed figure: softly lit halo, then the line itself */
    const stroke = (p: number, a: number, width: number) => { c.lineWidth = width * 6; c.strokeStyle = colour(p, a * 0.17); c.stroke(); c.lineWidth = width; c.strokeStyle = colour(p, a); c.stroke(); };
    const polygon = (n: number, r: number, turn: number, step = 1) => { c.beginPath(); for (let i = 0; i <= n; i++) { const a = turn + (i * step * TAU) / n - Math.PI / 2; c[i ? "lineTo" : "moveTo"](ex + r * Math.cos(a), ey + r * Math.sin(a)); } c.closePath(); };
    const stop = onAlive((t) => {
      const dt = Math.min(0.05, (t - last) / 1000), v = Math.min(1, alive.squint); last = t;
      if (v < 0.03) { if (!clean) { c.setTransform(1, 0, 0, 1, 0, 0); c.clearRect(0, 0, el.width, el.height); clean = true; } spin = 0; return; }
      clean = false; spin += dt * (0.25 + 1.25 * v) * (0.85 + 0.5 * alive.light); const on = Math.min(1, v * 1.5), ease = on * on * (3 - 2 * on), s = spin, hue = s * 0.05 + 0.02, beat = 1 + 0.05 * alive.low + 0.025 * Math.sin(s * 3.1);
      c.setTransform(1, 0, 0, 1, 0, 0); c.clearRect(0, 0, el.width, el.height); c.setTransform(k, 0, 0, k, 0, 0); c.lineJoin = "round"; c.globalCompositeOperation = "source-over";
      // the fixed drawing sinks into the dark, so that the living one takes its place
      const dark = c.createRadialGradient(ex, ey, 0, ex, ey, R * 1.16); dark.addColorStop(0, `rgba(4,16,16,${0.72 * ease})`); dark.addColorStop(0.6, `rgba(4,15,16,${0.6 * ease})`); dark.addColorStop(1, "rgba(4,15,16,0)"); c.fillStyle = dark; c.fillRect(ex - R * 1.2, ey - R * 1.2, R * 2.4, R * 2.4);
      c.globalCompositeOperation = "lighter";
      // rings of light run through the engravings
      if (lines) { w.globalCompositeOperation = "source-over"; w.clearRect(0, 0, bw, bh); for (let i = 0; i < 3; i++) { const q = (s * 0.3 + i / 3) % 1, r = R * 0.75 + q * bw * 0.52, g = w.createRadialGradient(ex, ey, Math.max(0, r - 24), ex, ey, r + 7), a = Math.sin(Math.PI * Math.min(1, q * 1.15 + 0.02)) * 0.95; g.addColorStop(0, colour(hue + q * 0.5, 0)); g.addColorStop(0.72, colour(hue + q * 0.5, a)); g.addColorStop(1, colour(hue + q * 0.5, 0)); w.fillStyle = g; w.fillRect(0, 0, bw, bh); } w.globalCompositeOperation = "destination-in"; w.drawImage(lines, 0, 0); c.globalAlpha = ease; c.drawImage(waves, 0, 0); c.globalAlpha = 1; }
      // a tunnel of hexagons comes out of the third eye, each turned a little further than the one before
      for (let i = 0; i < 7; i++) { const q = (i / 7 + s * 0.13) % 1, r = R * 1.02 * Math.pow(q, 1.25) * beat; polygon(6, r, q * Math.PI * 0.66 * Math.min(1, s) + Math.sin(s * 0.5) * 0.35 * Math.min(1, s)); stroke(hue + q * 0.34, ease * Math.sin(Math.PI * Math.min(1, q * 1.03)) * 0.9, 0.8 + 0.7 * q); }
      // two triangles turning against each other: together they are the star of the original
      const out = R * (j.star ? 0.98 : 0.86) * beat; polygon(3, out, s * 0.62); stroke(hue + 0.12, 0.95 * ease, 1.3); polygon(3, out, Math.PI - s * 0.62); stroke(hue + 0.3, 0.95 * ease, 1.3);
      // a flower that opens and closes
      c.beginPath(); for (let i = 0; i <= 180; i++) { const a = (i / 180) * TAU, r = R * 0.6 * (0.62 + 0.38 * Math.cos(6 * a + s * 1.1) * Math.cos(s * 0.55)) * beat, x = ex + r * Math.cos(a - s * 0.35), y = ey + r * Math.sin(a - s * 0.35); c[i ? "lineTo" : "moveTo"](x, y); } stroke(hue + 0.3, 0.75 * ease, 0.8);
      // knots of light where the points of the star pass
      for (let i = 0; i < 6; i++) { const a = (i * TAU) / 6 - Math.PI / 2 + (i % 2 ? -1 : 1) * s * 0.62, x = ex + out * Math.cos(a), y = ey + out * Math.sin(a), g = c.createRadialGradient(x, y, 0, x, y, 6.5); g.addColorStop(0, `rgba(235,255,248,${0.9 * ease})`); g.addColorStop(0.25, colour(hue + 0.12 + 0.3 * (i % 2), 0.7 * ease)); g.addColorStop(1, colour(hue, 0)); c.fillStyle = g; c.fillRect(x - 7, y - 7, 14, 14); }
      // the third eye itself, beating with the sound
      const core = R * (0.3 + 0.12 * alive.light + 0.03 * Math.sin(s * 5)), g = c.createRadialGradient(ex, ey, 0, ex, ey, core); g.addColorStop(0, `rgba(240,255,250,${ease})`); g.addColorStop(0.28, colour(hue + 0.05, 0.85 * ease)); g.addColorStop(1, colour(hue + 0.2, 0)); c.fillStyle = g; c.fillRect(ex - core, ey - core, core * 2, core * 2);
    });
    return () => { stop(); ro.disconnect(); removeEventListener("stage", fit); };
  }, []);
  const [vw, vh] = j.view; return <canvas ref={ref} className="brow" style={{ left: (bx / vw) * 100 + "%", top: (by / vh) * 100 + "%", width: (bw / vw) * 100 + "%", height: (bh / vh) * 100 + "%" }} />;
}
