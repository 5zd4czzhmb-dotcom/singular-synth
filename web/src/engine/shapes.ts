// Making and reshaping wavetables: formulas, FM, additive synthesis, layers, spectral and shaping steps, morphing. Pure functions on frames of SIZE samples.
import { SIZE, fft, normalise } from "./sample";

const TAU = 2 * Math.PI, HALF = SIZE / 2, clamp = (v: number, a: number, b: number) => Math.min(b, Math.max(a, v)), lerp = (a: number, b: number, t: number) => a + (b - a) * t, frac = (v: number) => v - Math.floor(v);
export const framesOf = (d: Float32Array) => d.length / SIZE;
/** the same random number for the same integer */
export const hash = (n: number) => { let x = Math.imul((n | 0) ^ 0x9e3779b9, 0x85ebca6b); x ^= x >>> 13; x = Math.imul(x, 0xc2b2ae35); x ^= x >>> 16; return (x >>> 0) / 4294967296; };

// ---------------------------------------------------------------- how an amount travels along the table
export type Path = "line" | "swell" | "return" | "pulses" | "drift";
export const PATHS: [Path, string][] = [["line", "Straight"], ["swell", "Slow start"], ["return", "There and back"], ["pulses", "Pulses"], ["drift", "Wander"]];
export function along(path: Path, u: number): number {
  switch (path) {
    case "swell": return u * u * (3 - 2 * u) * u;
    case "return": return 0.5 - 0.5 * Math.cos(TAU * u);
    case "pulses": return Math.pow(0.5 - 0.5 * Math.cos(TAU * 3 * u), 1.6);
    case "drift": { const p = u * 5, k = Math.floor(p), f = p - k, s = f * f * (3 - 2 * f), at = (n: number) => (n <= 0 ? 0 : hash(n * 7 + 3)); return lerp(at(k), at(k + 1), s); }
    default: return u;
  }
}

// ---------------------------------------------------------------- formulas
type Node = (x: number, t: number, k: number) => number;
const FUNCS: Record<string, [number, (...a: number[]) => number]> = {
  sin: [1, (p) => Math.sin(TAU * p)], cos: [1, (p) => Math.cos(TAU * p)], tri: [1, (p) => 1 - 4 * Math.abs(frac(p + 0.25) - 0.5)], saw: [1, (p) => 2 * frac(p) - 1], sqr: [1, (p) => (frac(p) < 0.5 ? 1 : -1)], pulse: [2, (p, w) => (frac(p) < w ? 1 : -1)],
  abs: [1, Math.abs], sqrt: [1, (v) => Math.sqrt(Math.max(0, v))], exp: [1, Math.exp], log: [1, (v) => Math.log(Math.max(1e-9, v))], tanh: [1, Math.tanh], floor: [1, Math.floor], frac: [1, frac], sign: [1, Math.sign],
  fold: [1, (v) => 1 - 4 * Math.abs(frac(v / 4 + 0.25) - 0.5)], min: [2, Math.min], max: [2, Math.max], pow: [2, (a, b) => Math.sign(a) * Math.pow(Math.abs(a), b)], mix: [3, lerp], clip: [1, (v) => clamp(v, -1, 1)],
  noise: [1, (p) => { const q = p * 256, k = Math.floor(q), f = q - k; return lerp(hash(k), hash(k + 1), f * f * (3 - 2 * f)) * 2 - 1; }],
};
export const FORMULA_HELP = "x: place in the cycle, 0 to 1. t: place in the table, 0 to 1. sin, cos, tri, saw, sqr count in cycles: sin(3*x) is the third harmonic. Also: pulse(x, width), fold, tanh, clip, abs, noise, min, max, pow, mix(a, b, t), exp, sqrt, floor, frac.";
export const FORMULAS: [string, string][] = [
  ["Growing fold", "fold(sin(x) * (1 + 5*t))"], ["Third eye", "sin(x + 0.6*t*sin(3*x + 0.3*sin(2*x)))"], ["Hollow root", "tri(x) * (1 - t) + sin(x) * sin(5*x) * t"], ["Teeth", "tanh(4*sin(x) + 6*t*sin(9*x))"], ["Split reed", "saw(x) * (1 - t*abs(sin(4*x)))"],
  ["Swarm", "sin(x) + 0.5*sin(floor(3 + 13*t)*x) * abs(sin(2*x))"], ["Cracked glass", "sin(x + t*sin(7*x)) * mix(1, sqr(3*x), t*0.5)"], ["Breathing pulse", "pulse(x, 0.5 - 0.45*t)"], ["Bitten saw", "floor(saw(x) * (16 - 14*t)) / (16 - 14*t)"], ["Rough bark", "sin(x) + t*0.6*noise(x)*sin(x)"],
];
export function compile(text: string): Node {
  let at = 0; const s = text.trim().toLowerCase(), skip = () => { while (s[at] === " ") at++; }, fail = (m: string): never => { throw new Error(m); };
  const eat = (c: string) => { skip(); if (s[at] === c) { at++; return true; } return false; };
  const atom = (): Node => {
    skip(); if (at >= s.length) fail("The formula is not finished.");
    if (eat("(")) { const e = sum(); if (!eat(")")) fail("A bracket is not closed."); return e; }
    if (eat("-")) { const e = power(); return (x, t, k) => -e(x, t, k); } if (eat("+")) return power();
    const n = /^(\d+\.?\d*|\.\d+)(e-?\d+)?/.exec(s.slice(at)); if (n) { at += n[0].length; const v = parseFloat(n[0]); return () => v; }
    const w = /^[a-z]+/.exec(s.slice(at)); if (!w) return fail(`“${s[at]}” is not expected here.`); at += w[0].length;
    if (w[0] === "x") return (x) => x; if (w[0] === "t") return (_, t) => t; if (w[0] === "k") return (_x, _t, k) => k; if (w[0] === "pi") return () => Math.PI;
    const f = FUNCS[w[0]]; if (!f) return fail(`“${w[0]}” is unknown.`); if (!eat("(")) fail(`${w[0]} needs brackets: ${w[0]}(x)`);
    const a: Node[] = [sum()]; while (eat(",")) a.push(sum()); if (!eat(")")) fail("A bracket is not closed."); if (a.length !== f[0]) fail(`${w[0]} takes ${f[0]} value${f[0] > 1 ? "s" : ""}.`);
    const g = f[1], [p, q, r] = a; return a.length === 1 ? (x, t, k) => g(p(x, t, k)) : a.length === 2 ? (x, t, k) => g(p(x, t, k), q(x, t, k)) : (x, t, k) => g(p(x, t, k), q(x, t, k), r(x, t, k));
  };
  const power = (): Node => { const a = atom(); if (!eat("^")) return a; const b = power(); return (x, t, k) => Math.pow(a(x, t, k), b(x, t, k)); };
  const product = (): Node => { let a = power(); for (;;) { const l = a; if (eat("*")) { const b = power(); a = (x, t, k) => l(x, t, k) * b(x, t, k); } else if (eat("/")) { const b = power(); a = (x, t, k) => { const v = b(x, t, k); return l(x, t, k) / (Math.abs(v) < 1e-9 ? 1e-9 : v); }; } else if (eat("%")) { const b = power(); a = (x, t, k) => { const v = b(x, t, k) || 1; return l(x, t, k) - v * Math.floor(l(x, t, k) / v); }; } else return a; } };
  const sum = (): Node => { let a = product(); for (;;) { const l = a; if (eat("+")) { const b = product(); a = (x, t, k) => l(x, t, k) + b(x, t, k); } else if (eat("-")) { const b = product(); a = (x, t, k) => l(x, t, k) - b(x, t, k); } else return a; } };
  if (!s) fail("Write a formula, for example sin(x)."); const e = sum(); skip(); if (at < s.length) fail(`“${s[at]}” is not expected here.`); return e;
}
/** Eight points per sample: a formula with corners would fold its own harmonics back otherwise. */
export function fromFormula(text: string, frames: number): Float32Array {
  const f = compile(text), d = new Float32Array(frames * SIZE), over = 8;
  for (let k = 0; k < frames; k++) { const t = frames > 1 ? k / (frames - 1) : 0; for (let i = 0; i < SIZE; i++) { let v = 0; for (let q = 0; q < over; q++) { const y = f((i + (q - over / 2 + 0.5) / over + SIZE) % SIZE / SIZE, t, k); v += Number.isFinite(y) ? clamp(y, -1e3, 1e3) : 0; } d[k * SIZE + i] = v / over; } }
  normalise(d, "frame"); return d;
}

// ---------------------------------------------------------------- FM and additive
export interface FmSettings { ratio: number; ratio2: number; from: number; to: number; second: number; feedback: number; path: Path }
export function fromFm(s: FmSettings, frames: number): Float32Array {
  const d = new Float32Array(frames * SIZE), over = 4;
  for (let k = 0; k < frames; k++) { const index = lerp(s.from, s.to, along(s.path, frames > 1 ? k / (frames - 1) : 0)); let fb = 0; for (let i = -64; i < SIZE; i++) { let v = 0; for (let q = 0; q < over; q++) { const p = (i + q / over) / SIZE, m2 = Math.sin(TAU * s.ratio2 * p), m = Math.sin(TAU * s.ratio * p + s.second * index * m2 + s.feedback * fb); fb = fb * 0.5 + m * 0.5; v += Math.sin(TAU * p + index * m); } if (i >= 0) d[k * SIZE + i] = v / over; } }
  each(d, (c) => close(c)); normalise(d, "frame"); return d;
}
export interface Partials { count: number; slope: number; odd: number; comb: number; spread: number }
export function fromPartials(a: Partials, b: Partials, path: Path, frames: number): Float32Array {
  const d = new Float32Array(frames * SIZE);
  for (let k = 0; k < frames; k++) {
    const u = along(path, frames > 1 ? k / (frames - 1) : 0), at = (f: keyof Partials) => lerp(a[f], b[f], u), n = at("count"), re = new Float32Array(SIZE), im = new Float32Array(SIZE);
    for (let h = 1; h < HALF && h <= n + 1; h++) { const g = Math.min(1, n + 1 - h) * Math.pow(h, -at("slope")) * (h % 2 ? 1 : 1 - at("odd")) * (1 - at("comb") * (0.5 - 0.5 * Math.cos((h - 1) * (0.7 + 1.6 * at("comb"))))), ph = -Math.PI / 2 + at("spread") * TAU * hash(h * 13); put(re, im, h, g * Math.cos(ph), g * Math.sin(ph)); }
    fft(re, im, true); d.set(re, k * SIZE);
  }
  normalise(d, "frame"); return d;
}

// ---------------------------------------------------------------- helpers
const put = (re: Float32Array, im: Float32Array, h: number, a: number, b: number) => { re[h] = a; im[h] = b; re[SIZE - h] = a; im[SIZE - h] = -b; };
export function each(d: Float32Array, f: (cycle: Float32Array, k: number, u: number) => void) { const n = framesOf(d); for (let k = 0; k < n; k++) f(d.subarray(k * SIZE, (k + 1) * SIZE), k, n > 1 ? k / (n - 1) : 0); }
/** spreads the step between the end and the beginning over the whole cycle */
function close(c: Float32Array) { const jump = c[SIZE - 1] + (c[SIZE - 1] - c[SIZE - 2]) - c[0]; if (Math.abs(jump) > 0.02) for (let i = 0; i < SIZE; i++) c[i] -= jump * (i / SIZE - 0.5); }
const reader = (c: Float32Array) => { const a = c.slice(); return (p: number) => { const q = frac(p) * SIZE, k = Math.floor(q), f = q - k; return a[k % SIZE] * (1 - f) + a[(k + 1) % SIZE] * f; }; };
/** the same shaping at eight points per sample, averaged */
const shapeBy = (c: Float32Array, f: (read: (p: number) => number, p: number) => number) => { const r = reader(c); for (let i = 0; i < SIZE; i++) { let v = 0; for (let q = 0; q < 8; q++) v += f(r, (i + (q - 3.5) / 8 + SIZE) % SIZE / SIZE); c[i] = v / 8; } };
function spectral(c: Float32Array, f: (h: number, a: number, ph: number) => [number, number]) { const re = Float32Array.from(c), im = new Float32Array(SIZE); fft(re, im); re[0] = im[0] = 0; const R = new Float32Array(SIZE), I = new Float32Array(SIZE); for (let h = 1; h < HALF; h++) { const [a, p] = f(h, Math.hypot(re[h], im[h]), Math.atan2(im[h], re[h])); put(R, I, h, a * Math.cos(p), a * Math.sin(p)); } fft(R, I, true); c.set(R); }
/** moves the harmonics themselves: `where` says which harmonic of the original is heard at place h */
function remap(c: Float32Array, where: (h: number) => number) { const re = Float32Array.from(c), im = new Float32Array(SIZE); fft(re, im); const R = new Float32Array(SIZE), I = new Float32Array(SIZE); for (let h = 1; h < HALF; h++) { const s = where(h), k = Math.floor(s), f = s - k; if (k < 0 || k + 1 >= HALF) continue; const m = (j: number) => (j < 1 ? 0 : Math.hypot(re[j], im[j])), a = m(k) * (1 - f) + m(k + 1) * f, n = Math.max(1, f < 0.5 ? k : k + 1), p = Math.atan2(im[n], re[n]); put(R, I, h, a * Math.cos(p), a * Math.sin(p)); } fft(R, I, true); c.set(R); }

// ---------------------------------------------------------------- steps: [name, what it does, group, the step at an amount of 0..1]
export interface Step { name: string; about: string; group: "Shape" | "Phase" | "Spectrum"; run: (c: Float32Array, a: number) => void }
export const STEPS: Record<string, Step> = {
  fold: { name: "Wavefold", about: "Turns the peaks back on themselves", group: "Shape", run: (c, a) => shapeBy(c, (r, p) => 1 - 4 * Math.abs(frac((r(p) * (1 + 7 * a)) / 4 + 0.25) - 0.5)) },
  drive: { name: "Saturate", about: "Rounds and thickens", group: "Shape", run: (c, a) => shapeBy(c, (r, p) => Math.tanh(r(p) * (1 + 9 * a * a)) / Math.tanh(1 + 9 * a * a)) },
  bias: { name: "Asymmetry", about: "Even harmonics, like a tube", group: "Shape", run: (c, a) => shapeBy(c, (r, p) => Math.tanh((r(p) + 0.9 * a) * (1 + 3 * a))) },
  crush: { name: "Bit steps", about: "Levels as in an old sampler", group: "Shape", run: (c, a) => { const n = Math.pow(2, 7 - 5.6 * a); if (a > 0) shapeBy(c, (r, p) => Math.round(r(p) * n) / n); } },
  hold: { name: "Hold", about: "Fewer points per cycle", group: "Shape", run: (c, a) => { const n = Math.round(Math.pow(2, 9 - 6.5 * a)); if (a > 0) shapeBy(c, (r, p) => r((Math.floor(p * n) + 0.5) / n)); } },
  rect: { name: "Rectify", about: "Flips the lower half upwards", group: "Shape", run: (c, a) => shapeBy(c, (r, p) => { const v = r(p); return lerp(v, Math.abs(v) * 2 - 1, a); }) },
  bend: { name: "Phase distortion", about: "The cycle rushes, then drags", group: "Phase", run: (c, a) => shapeBy(c, (r, p) => { const m = 0.5 - 0.46 * a; return r(p < m ? (p / m) * 0.5 : 0.5 + ((p - m) / (1 - m)) * 0.5); }) },
  sync: { name: "Hard sync", about: "Restarts before its end", group: "Phase", run: (c, a) => shapeBy(c, (r, p) => r(p * (1 + 5 * a))) },
  soft: { name: "Windowed sync", about: "Sync without the edge: formants", group: "Phase", run: (c, a) => shapeBy(c, (r, p) => r(p * (1 + 7 * a)) * lerp(1, 1 - Math.pow(Math.abs(2 * p - 1), 3), Math.min(1, a * 8))) },
  self: { name: "Self FM", about: "The wave bends its own phase", group: "Phase", run: (c, a) => shapeBy(c, (r, p) => r(p + 0.45 * a * r(p))) },
  ripple: { name: "Ripple", about: "A faster sine shakes the phase", group: "Phase", run: (c, a) => shapeBy(c, (r, p) => r(p + 0.12 * a * Math.sin(TAU * 5 * p))) },
  mirror: { name: "Mirror", about: "Second half played backwards", group: "Phase", run: (c, a) => shapeBy(c, (r, p) => lerp(r(p), r(p < 0.5 ? p * 2 : 2 - p * 2), a)) },
  turn: { name: "Rotate", about: "Moves the starting point", group: "Phase", run: (c, a) => { const r = reader(c); for (let i = 0; i < SIZE; i++) c[i] = r(i / SIZE + a); } },
  low: { name: "Low-pass", about: "Takes the top away", group: "Spectrum", run: (c, a) => { const e = HALF * Math.pow(2, -8.5 * a); spectral(c, (h, m, p) => [a > 0 ? m / Math.sqrt(1 + (h / e) ** 6) : m, p]); } },
  high: { name: "High-pass", about: "Leaves the fundamental last", group: "Spectrum", run: (c, a) => { const e = Math.pow(2, 6.5 * a) - 1; spectral(c, (h, m, p) => [m * Math.pow(h / Math.sqrt(h * h + e * e), 3), p]); } },
  peak: { name: "Formant", about: "A moving resonance, like a vowel", group: "Spectrum", run: (c, a) => { const e = Math.pow(2, 1 + 5 * a); spectral(c, (h, m, p) => [m * (0.25 + 3 * Math.exp(-((Math.log2(h / e) / 0.45) ** 2))), p]); } },
  tilt: { name: "Brighten", about: "Lifts the upper harmonics", group: "Spectrum", run: (c, a) => spectral(c, (h, m, p) => [m * Math.pow(h, 1.1 * a), p]) },
  odd: { name: "Hollow", about: "Removes the even harmonics", group: "Spectrum", run: (c, a) => spectral(c, (h, m, p) => [h % 2 ? m : m * (1 - a), p]) },
  comb: { name: "Comb", about: "Regular gaps in the harmonics", group: "Spectrum", run: (c, a) => spectral(c, (h, m, p) => [m * lerp(1, 0.5 + 0.5 * Math.cos((h - 1) * (0.35 + 1.2 * a)), Math.min(1, a * 5)), p]) },
  shift: { name: "Shift harmonics", about: "Slides the whole series upwards", group: "Spectrum", run: (c, a) => { if (a > 0) remap(c, (h) => h - 24 * a * a); } },
  stretch: { name: "Stretch harmonics", about: "Pulls the series apart, metallic", group: "Spectrum", run: (c, a) => { if (a > 0) remap(c, (h) => 1 + (h - 1) / (1 + 3 * a)); } },
  smear: { name: "Smear", about: "Spreads each harmonic on its neighbours", group: "Spectrum", run: (c, a) => { const re = Float32Array.from(c), im = new Float32Array(SIZE); fft(re, im); const w = 0.5 + 11 * a, m = new Float32Array(HALF); for (let h = 1; h < HALF; h++) m[h] = Math.hypot(re[h], im[h]); if (a > 0) spectral(c, (h, _m, p) => { let s = 0, g = 0; for (let q = Math.max(1, Math.floor(h - w)); q <= h + w && q < HALF; q++) { const k = 1 - Math.abs(q - h) / (w + 1); s += m[q] * k; g += k; } return [s / g, p]; }); } },
  disperse: { name: "Disperse phase", about: "Same tone, softer peaks: a chirp inside the cycle", group: "Spectrum", run: (c, a) => spectral(c, (h, m, p) => [m, p + a * 9 * Math.log2(h) ** 2 * 0.35]) },
  scatter: { name: "Scatter phase", about: "Same tone, random phases", group: "Spectrum", run: (c, a) => spectral(c, (h, m, p) => [m, h === 1 ? p : p + a * TAU * (hash(h * 31) - 0.5)]) },
};
/** A step on every frame, its amount travelling from `from` to `to` along the table. */
export function runStep(base: Float32Array, id: string, from: number, to: number, path: Path, only?: number): Float32Array {
  const d = base.slice(); each(d, (c, k, u) => { if (only === undefined || only === k) { STEPS[id].run(c, clamp(lerp(from, to, along(path, u)), 0, 1)); center(c); } }); return d;
}
const center = (c: Float32Array) => { let m = 0; for (const v of c) m += v; m /= SIZE; let p = 0; for (let i = 0; i < SIZE; i++) { c[i] -= m; p = Math.max(p, Math.abs(c[i])); } if (p > 1e-5) for (let i = 0; i < SIZE; i++) c[i] *= 0.95 / p; };

// ---------------------------------------------------------------- two tables into one
export type Blend = "mix" | "ring" | "am" | "max" | "min" | "spectrum" | "envelope";
export const BLENDS: [Blend, string][] = [["mix", "Mix"], ["ring", "Multiply"], ["am", "Amplitude mod."], ["max", "Highest of both"], ["min", "Lowest of both"], ["spectrum", "Spectral morph"], ["envelope", "Tone of one, colour of the other"]];
/** harmonics of both, magnitudes and phases blended separately: no comb filtering on the way */
export function morphCycle(a: Float32Array, b: Float32Array, t: number): Float32Array {
  const ar = Float32Array.from(a), ai = new Float32Array(SIZE), br = Float32Array.from(b), bi = new Float32Array(SIZE), R = new Float32Array(SIZE), I = new Float32Array(SIZE); fft(ar, ai); fft(br, bi);
  for (let h = 1; h < HALF; h++) { const ma = Math.hypot(ar[h], ai[h]), mb = Math.hypot(br[h], bi[h]), pa = Math.atan2(ai[h], ar[h]); let dp = Math.atan2(bi[h], br[h]) - pa; dp -= TAU * Math.round(dp / TAU); const m = lerp(ma, mb, t), p = ma < 1e-3 ? pa + dp : mb < 1e-3 ? pa : pa + dp * t; put(R, I, h, m * Math.cos(p), m * Math.sin(p)); }
  fft(R, I, true); return R;
}
export function combine(base: Float32Array, other: (u: number) => Float32Array, how: Blend, from: number, to: number, path: Path, ratio: number, phase: number): Float32Array {
  const d = base.slice();
  each(d, (c, _k, u) => {
    const a = clamp(lerp(from, to, along(path, u)), 0, 1), r = reader(other(u)), o = Float32Array.from({ length: SIZE }, (_, i) => r((i / SIZE) * ratio + phase));
    if (how === "spectrum") c.set(morphCycle(c, o, a));
    else if (how === "envelope") { const re = Float32Array.from(o), im = new Float32Array(SIZE); fft(re, im); const env = (h: number) => { let s = 0, n = 0; for (let q = Math.max(1, h - 3); q <= Math.min(HALF - 1, h + 3); q++) { s += Math.hypot(re[q], im[q]); n++; } return s / n / HALF; }; spectral(c, (h, m, p) => [m * lerp(1, Math.min(8, env(h) * Math.pow(h, 0.9) * 3), a), p]); }
    else for (let i = 0; i < SIZE; i++) { const x = c[i], y = o[i]; c[i] = how === "mix" ? x * (1 - a) + y * a : how === "ring" ? x * lerp(1, y, a) : how === "am" ? x * (1 + a * y) : lerp(x, how === "max" ? Math.max(x, y) : Math.min(x, y), a); }
    center(c);
  });
  return d;
}

// ---------------------------------------------------------------- frames
export type Between = "fade" | "spectral" | "steps";
/** another number of frames, the new ones in between the old ones */
export function interpolate(d: Float32Array, frames: number, how: Between): Float32Array {
  const n = framesOf(d), out = new Float32Array(frames * SIZE), cyc = (k: number) => d.subarray(k * SIZE, (k + 1) * SIZE);
  for (let k = 0; k < frames; k++) {
    const p = frames > 1 ? (k / (frames - 1)) * (n - 1) : 0, a = Math.min(n - 1, Math.floor(p)), b = Math.min(n - 1, a + 1), t = p - a, to = out.subarray(k * SIZE, (k + 1) * SIZE);
    if (how === "steps" || t < 1e-6 || a === b) to.set(cyc(how === "steps" ? Math.round(p) : a)); else if (how === "spectral") to.set(morphCycle(cyc(a), cyc(b), t)); else for (let i = 0; i < SIZE; i++) to[i] = lerp(cyc(a)[i], cyc(b)[i], t);
  }
  return out;
}
export const reverseFrames = (d: Float32Array) => { const n = framesOf(d), o = new Float32Array(d.length); for (let k = 0; k < n; k++) o.set(d.subarray((n - 1 - k) * SIZE, (n - k) * SIZE), k * SIZE); return o; };
export function moveFrame(d: Float32Array, from: number, to: number) { const l = Array.from({ length: framesOf(d) }, (_, k) => d.slice(k * SIZE, (k + 1) * SIZE)), [c] = l.splice(from, 1); l.splice(to, 0, c); const o = new Float32Array(d.length); l.forEach((c, k) => o.set(c, k * SIZE)); return o; }
/** magnitudes of the first `rows` harmonics of every frame, 0..1 */
export function spectrumMap(d: Float32Array, rows: number): Float32Array { const n = framesOf(d), m = new Float32Array(n * rows); each(d, (c, k) => { const re = Float32Array.from(c), im = new Float32Array(SIZE); fft(re, im); for (let h = 0; h < rows; h++) m[k * rows + h] = Math.hypot(re[h + 1], im[h + 1]) / HALF; }); return m; }
/** raises or lowers harmonics around a point of the map, softly */
export function brush(d: Float32Array, frame: number, harmonic: number, size: number, gain: number) {
  each(d, (c, k) => { const near = Math.exp(-(((k - frame) / Math.max(0.6, size * 0.5)) ** 2)); if (near < 0.03) return; const re = Float32Array.from(c), im = new Float32Array(SIZE); fft(re, im); for (let h = Math.max(1, Math.floor(harmonic - size * 2)); h <= Math.min(HALF - 1, harmonic + size * 2); h++) { const w = near * Math.exp(-(((h - harmonic) / Math.max(0.6, size * 0.6)) ** 2)); if (w < 0.03) continue; const m = Math.hypot(re[h], im[h]), t = clamp(gain > 0 ? m + gain * w * HALF * 0.12 / Math.sqrt(h) : m * (1 + gain * w * 0.45), 0, HALF), p = m > 1e-4 ? Math.atan2(im[h], re[h]) : -Math.PI / 2; put(re, im, h, t * Math.cos(p), t * Math.sin(p)); } fft(re, im, true); let peak = 0; for (const v of re) peak = Math.max(peak, Math.abs(v)); const g = peak > 1 ? 1 / peak : 1; for (let i = 0; i < SIZE; i++) c[i] = re[i] * g; });
}

// ---------------------------------------------------------------- files other synthesizers read and write: WAV, 2048 samples per frame
export function writeWavetable(d: Float32Array, resized: (d: Float32Array) => Float32Array): Uint8Array {
  const x = resized(d), n = x.length * 4, clm = "<!>2048 00000000 wavetable (SINGULAR)", extra = clm.length + (clm.length & 1), out = new Uint8Array(44 + 8 + extra + n), v = new DataView(out.buffer), tag = (o: number, s: string) => { for (let i = 0; i < s.length; i++) out[o + i] = s.charCodeAt(i); };
  tag(0, "RIFF"); v.setUint32(4, out.length - 8, true); tag(8, "WAVEfmt "); v.setUint32(16, 16, true); v.setUint16(20, 3, true); v.setUint16(22, 1, true); v.setUint32(24, 44100, true); v.setUint32(28, 176400, true); v.setUint16(32, 4, true); v.setUint16(34, 32, true);
  tag(36, "clm "); v.setUint32(40, clm.length, true); tag(44, clm); const o = 44 + extra; tag(o, "data"); v.setUint32(o + 4, n, true); for (let i = 0; i < x.length; i++) v.setFloat32(o + 8 + i * 4, x[i], true); return out;
}
/** null when the file is an ordinary recording */
export function readWavetable(buf: ArrayBuffer): { size: number; data: Float32Array } | null {
  const v = new DataView(buf), tag = (o: number) => String.fromCharCode(v.getUint8(o), v.getUint8(o + 1), v.getUint8(o + 2), v.getUint8(o + 3)); if (v.byteLength < 44 || tag(0) !== "RIFF" || tag(8) !== "WAVE") return null;
  let kind = 0, ch = 0, bits = 0, at = 0, bytes = 0, size = 0;
  for (let o = 12; o + 8 <= v.byteLength; ) { const id = tag(o), n = v.getUint32(o + 4, true), p = o + 8; if (id === "fmt ") { kind = v.getUint16(p, true); ch = v.getUint16(p + 2, true); bits = v.getUint16(p + 14, true); if (kind === 0xfffe && n >= 26) kind = v.getUint16(p + 24, true); } if (id === "clm ") { const s = Array.from({ length: Math.min(n, 12) }, (_, i) => String.fromCharCode(v.getUint8(p + i))).join(""), m = /<!>(\d+)/.exec(s); size = m ? +m[1] : 2048; } if (id === "data") { at = p; bytes = Math.min(n, v.byteLength - p); } o = p + n + (n & 1); }
  const w = bits / 8, count = at && ch ? Math.floor(bytes / (w * ch)) : 0; if (!count || !((kind === 1 && (bits === 16 || bits === 24 || bits === 32)) || (kind === 3 && bits === 32))) return null;
  if (!size && count % 2048 === 0 && count / 2048 <= 256) size = 2048; if (!(size >= 16 && size <= 8192) || count < size) return null;
  const n = Math.floor(count / size) * size, data = new Float32Array(n); for (let i = 0; i < n; i++) { const o = at + i * ch * w; data[i] = kind === 3 ? v.getFloat32(o, true) : bits === 16 ? v.getInt16(o, true) / 32768 : bits === 24 ? ((v.getInt8(o + 2) << 16) | v.getUint16(o, true)) / 8388608 : v.getInt32(o, true) / 2147483648; }
  return { size, data };
}
