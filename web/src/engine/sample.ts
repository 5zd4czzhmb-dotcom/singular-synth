// From a recording to a wavetable: reading the file, finding the pitch, cutting cycles, and shaping each frame.
import type { UserTable } from "./core";

export const SIZE = 1024, MAX_FRAMES = 64, HARMONICS = 64;
export interface Sample { name: string; rate: number; data: Float32Array; hz: number[]; root: number; pitched: boolean; spectrum: { cols: number; rows: number; v: Uint8Array } }
export interface Cut {
  mode: "pitch" | "slices" | "manual";
  frames: number; start: number; end: number; // region, 0..1 of the sample
  marks: number[];      // frame positions in manual mode, 0..1
  tune: number;         // correction of the detected pitch, in semitones
  smooth: number; loop: number; // 0..1
  phase: "free" | "zero" | "align";
  level: "frame" | "table";
}
export const newCut = (s: Sample): Cut => ({ mode: s.pitched ? "pitch" : "slices", frames: s.pitched ? 32 : 16, start: 0, end: 1, marks: [], tune: 0, smooth: 0, loop: 0.35, phase: s.pitched ? "align" : "zero", level: "frame" });
const clamp = (v: number, a: number, b: number) => Math.min(b, Math.max(a, v));

// ---------------------------------------------------------------- files
/** AIFF and AIFC, which some browsers cannot decode by themselves. */
export function readAiff(buf: ArrayBuffer): { rate: number; channels: Float32Array[] } | null {
  const v = new DataView(buf), tag = (o: number) => String.fromCharCode(v.getUint8(o), v.getUint8(o + 1), v.getUint8(o + 2), v.getUint8(o + 3));
  if (v.byteLength < 12 || tag(0) !== "FORM" || !/^AIF[FC]$/.test(tag(8))) return null;
  let ch = 0, count = 0, bits = 0, rate = 0, kind = "NONE", at = 0, bytes = 0;
  for (let o = 12; o + 8 <= v.byteLength; ) {
    const id = tag(o), n = v.getUint32(o + 4), d = o + 8;
    if (id === "COMM") { ch = v.getInt16(d); count = v.getUint32(d + 2); bits = v.getInt16(d + 6); rate = (v.getUint32(d + 10) + v.getUint32(d + 14) / 2 ** 32) * 2 ** ((v.getUint16(d + 8) & 0x7fff) - 16383 - 31); if (n >= 22) kind = tag(d + 18); }
    if (id === "SSND") { at = d + 8 + v.getUint32(d); bytes = Math.min(n - 8, v.byteLength - at); }
    o = d + n + (n & 1);
  }
  const float = /fl32|FL32|fl64|FL64/.test(kind), little = kind === "sowt", w = Math.ceil(bits / 8);
  if (!ch || !at || !(rate > 1000) || (!float && !/NONE|twos|sowt|in24|in32/.test(kind)) || w < 1 || w > 8) return null;
  const n = Math.min(count, Math.floor(bytes / (w * ch)));
  const channels = Array.from({ length: ch }, () => new Float32Array(n));
  for (let i = 0; i < n; i++) for (let c = 0; c < ch; c++) {
    const o = at + (i * ch + c) * w;
    channels[c][i] = float ? (w === 8 ? v.getFloat64(o) : v.getFloat32(o)) : w === 1 ? v.getInt8(o) / 128 : w === 2 ? v.getInt16(o, little) / 32768 : w === 3 ? ((v.getInt8(o) << 16) | (v.getUint8(o + 1) << 8) | v.getUint8(o + 2)) / 8388608 : v.getInt32(o, little) / 2147483648;
  }
  return { rate, channels };
}
export async function readSample(file: File): Promise<Sample> {
  if (file.size > 60e6) throw new Error("This file is too large (60 MB maximum).");
  const raw = await file.arrayBuffer(); let rate: number, channels: Float32Array[]; const aiff = readAiff(raw);
  if (aiff) ({ rate, channels } = aiff);
  else {
    try { const b = await new OfflineAudioContext(1, 1, 44100).decodeAudioData(raw); rate = b.sampleRate; channels = Array.from({ length: b.numberOfChannels }, (_, c) => b.getChannelData(c)); }
    catch { throw new Error("This file could not be read. WAV, AIFF and MP3 are supported."); }
  }
  const n = Math.min(channels[0].length, Math.round(rate * 12)); // twelve seconds are plenty for 64 frames
  let mono: Float32Array = new Float32Array(n); for (const c of channels) for (let i = 0; i < n; i++) mono[i] += c[i] / channels.length;
  let peak = 0; for (const x of mono) peak = Math.max(peak, Math.abs(x));
  if (n < 256 || peak < 1e-4) throw new Error("This sound is empty or too short.");
  let a = 0, b = n; while (Math.abs(mono[a]) < peak * 0.01) a++; while (Math.abs(mono[b - 1]) < peak * 0.01) b--;
  mono = b - a > 256 ? mono.slice(a, b) : mono; for (let i = 0; i < mono.length; i++) mono[i] /= peak;
  const { hz, root, pitched } = pitchTrack(mono, rate);
  return { name: file.name.replace(/\.[^.]+$/, "").slice(0, 40), rate, data: mono, hz, root, pitched, spectrum: spectrogram(mono) };
}

/** Cycles of another length (a power of two), harmonic by harmonic: nothing is lost or invented. */
export function resize(d: Float32Array, from: number, to: number): Float32Array {
  if (from === to || from & (from - 1)) return from === to ? d : stretch(d, from, to);
  const frames = d.length / from, out = new Float32Array(frames * to), keep = Math.min(from, to) / 2;
  for (let f = 0; f < frames; f++) {
    const re = d.slice(f * from, (f + 1) * from), im = new Float32Array(from), R = new Float32Array(to), I = new Float32Array(to); fft(re, im);
    R[0] = re[0]; for (let h = 1; h < keep; h++) { R[h] = re[h]; I[h] = im[h]; R[to - h] = re[h]; I[to - h] = -im[h]; } fft(R, I, true); for (let i = 0; i < to; i++) out[f * to + i] = (R[i] * to) / from;
  }
  return out;
}
/** any length, by interpolation */
function stretch(d: Float32Array, from: number, to: number) {
  const frames = d.length / from, out = new Float32Array(frames * to);
  for (let f = 0; f < frames; f++) for (let i = 0; i < to; i++) { const p = (i * from) / to, k = Math.floor(p), u = p - k; out[f * to + i] = d[f * from + k] * (1 - u) + d[f * from + ((k + 1) % from)] * u; }
  return out;
}

// ---------------------------------------------------------------- analysis
/** in place, n a power of two */
export function fft(re: Float32Array, im: Float32Array, inverse = false) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { let t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; } }
  for (let len = 2; len <= n; len <<= 1) {
    const a = ((inverse ? 2 : -2) * Math.PI) / len;
    for (let k = 0; k < len / 2; k++) { const wr = Math.cos(a * k), wi = Math.sin(a * k); for (let i = k; i < n; i += len) { const j = i + len / 2, xr = re[j] * wr - im[j] * wi, xi = re[j] * wi + im[j] * wr; re[j] = re[i] - xr; im[j] = im[i] - xi; re[i] += xr; im[i] += xi; } }
  }
  if (inverse) for (let i = 0; i < n; i++) { re[i] /= n; im[i] /= n; }
}
const POINTS = 40;
/** Pitch at regular points of the sample (difference function, normalised by its running mean), octave jumps folded back. */
function pitchTrack(x: Float32Array, rate: number) {
  const dec = Math.max(1, Math.round(rate / 11025)), n = Math.floor(x.length / dec), y = new Float32Array(n), r = rate / dec;
  for (let i = 0; i < n; i++) { let s = 0; for (let k = 0; k < dec; k++) s += x[i * dec + k]; y[i] = s / dec; }
  const lo = Math.max(3, Math.floor(r / 1400)), hi = Math.min(Math.floor(r / 28), Math.floor(n / 2) - 1), win = Math.min(700, n - hi - 1), at = (p: number) => Math.floor(p * Math.max(0, n - hi - win - 1));
  const found: (number | null)[] = [];
  for (let q = 0; q < POINTS; q++) {
    const o = at(q / (POINTS - 1)), d = new Float32Array(hi + 2); let sum = 0, best = -1, energy = 0; for (let i = 0; i < win; i++) energy += y[o + i] ** 2;
    if (hi <= lo + 2 || win < 64 || energy < win * 1e-5) { found.push(null); continue; }
    for (let t = 1; t <= hi; t++) { let s = 0; for (let i = 0; i < win; i++) { const e = y[o + i] - y[o + i + t]; s += e * e; } sum += s; d[t] = (s * t) / (sum || 1); }
    for (let t = lo; t < hi; t++) if (d[t] < 0.16 && d[t] <= d[t + 1]) { best = t; break; }
    if (best < 0) { found.push(null); continue; }
    // refined on the full-rate signal around the coarse answer
    const c = best * dec, off = (t: number) => { let s = 0; for (let i = 0; i < win * dec; i += 2) { const e = x[o * dec + i] - x[o * dec + i + t]; s += e * e; } return s; };
    let bt = c, bs = Infinity; for (let t = Math.max(2, c - dec - 1); t <= c + dec + 1 && o * dec + win * dec + t < x.length; t++) { const s = off(t); if (s < bs) { bs = s; bt = t; } }
    const a = off(bt - 1), e = off(bt + 1), curve = a - 2 * bs + e; found.push(rate / (bt + (curve > 0 ? clamp((a - e) / (2 * curve), -0.5, 0.5) : 0)));
  }
  const good = found.filter((v): v is number => v !== null).sort((a, b) => a - b), pitched = good.length > POINTS * 0.3, root = pitched ? good[good.length >> 1] : 65.41;
  let last = root;
  const hz = found.map((v) => { if (v !== null) { while (v > last * 1.6) v /= 2; while (v < last / 1.6) v *= 2; last = v; } return last; });
  return { hz, root, pitched };
}
function spectrogram(x: Float32Array) {
  const cols = 280, rows = 48, N = 1024, v = new Uint8Array(cols * rows), top = N / 2;
  for (let c = 0; c < cols; c++) {
    const o = Math.floor((c / (cols - 1)) * Math.max(0, x.length - N)), re = new Float32Array(N), im = new Float32Array(N);
    for (let i = 0; i < N; i++) re[i] = (x[o + i] ?? 0) * (0.5 - 0.5 * Math.cos((2 * Math.PI * i) / N)); fft(re, im);
    for (let r = 0; r < rows; r++) { const a = Math.pow(top, r / rows), b = Math.max(a + 1, Math.pow(top, (r + 1) / rows)); let m = 0; for (let k = Math.floor(a); k < b && k < top; k++) m = Math.max(m, Math.hypot(re[k], im[k])); v[r * cols + c] = clamp(((20 * Math.log10(m / (N / 4) + 1e-6) + 66) / 66) * 255, 0, 255); }
  }
  return { cols, rows, v };
}
export const hzAt = (s: Sample, p: number) => { const q = clamp(p, 0, 1) * (s.hz.length - 1), k = Math.min(s.hz.length - 2, Math.floor(q)); return s.hz[k] + (s.hz[k + 1] - s.hz[k]) * (q - k); };

// ---------------------------------------------------------------- cutting
export const positions = (c: Cut) => (c.mode === "manual" ? [...c.marks].sort((a, b) => a - b).slice(0, MAX_FRAMES) : Array.from({ length: c.frames }, (_, k) => (c.mode === "slices" ? c.start + ((c.end - c.start) * k) / c.frames : c.frames === 1 ? c.start : c.start + ((c.end - c.start) * k) / (c.frames - 1))));

export function buildTable(s: Sample, c: Cut): UserTable {
  const pos = positions(c), x = s.data, n = x.length, out = new Float32Array(Math.max(1, pos.length) * SIZE), read = (p: number) => { const k = Math.floor(p), f = p - k; return (x[k] ?? 0) * (1 - f) + (x[k + 1] ?? 0) * f; };
  pos.forEach((p, f) => {
    const slice = c.mode === "slices", L = clamp(slice ? ((c.end - c.start) * n) / pos.length : s.rate / (hzAt(s, p) * Math.pow(2, c.tune / 12)), 8, n - 1);
    let o = slice ? p * n : p * (n - 1); o = clamp(o, 0, n - L - 1);
    if (c.phase === "zero") for (let i = 0; i < L && o + i + 1 < n - L; i++) { const q = Math.floor(o + i); if (x[q] <= 0 && x[q + 1] > 0) { o = q + x[q] / (x[q] - x[q + 1] || -1); break; } }
    const cyc = out.subarray(f * SIZE, (f + 1) * SIZE), step = L / SIZE, over = Math.max(1, Math.ceil(step)), fade = c.loop * 0.5 * SIZE;
    const at = (i: number) => { let v = 0; for (let k = 0; k < over; k++) v += read(o + (i + k / over) * step); return v / over; };
    for (let i = 0; i < SIZE; i++) { let v = at(i); const g = fade > 0 ? (i - (SIZE - fade)) / fade : 0; if (g > 0 && o >= L) v = v * (1 - g) + at(i - SIZE) * g; cyc[i] = v; }
    // where nothing precedes the cycle, the seam is closed by spreading the jump over the fade
    if (fade > 0 && o < L) { const jump = cyc[SIZE - 1] - cyc[0]; for (let i = 0; i < SIZE; i++) { const g = (i - (SIZE - fade)) / fade; if (g > 0) cyc[i] -= jump * g; } }
    shape(cyc, c.smooth, c.phase === "align");
  });
  normalise(out, c.level); return { name: s.name, frames: Math.max(1, pos.length), data: out, ...(c.level === "table" ? { keepLevels: true } : {}) };
}
/** Removes the offset, rounds off the upper harmonics, and can turn the cycle so that its fundamental starts at zero. */
export function shape(cyc: Float32Array, smooth: number, align: boolean) {
  const re = Float32Array.from(cyc), im = new Float32Array(SIZE); fft(re, im); re[0] = im[0] = 0;
  const a1 = Math.hypot(re[1], im[1]); let top = 0; for (let h = 1; h < 16; h++) top = Math.max(top, Math.hypot(re[h], im[h]));
  const turn = align && a1 > top * 0.04 ? -Math.PI / 2 - Math.atan2(im[1], re[1]) : 0, edge = SIZE / 2 * Math.pow(2, -7 * smooth);
  for (let h = 1; h <= SIZE / 2; h++) { const g = smooth > 0 ? 1 / Math.sqrt(1 + (h / edge) ** 6) : 1, cs = Math.cos(turn * h) * g, sn = Math.sin(turn * h) * g, r = re[h] * cs - im[h] * sn, i = re[h] * sn + im[h] * cs; re[h] = r; im[h] = h === SIZE / 2 ? 0 : i; if (h < SIZE / 2) { re[SIZE - h] = r; im[SIZE - h] = -i; } }
  fft(re, im, true); cyc.set(re);
}
export function normalise(d: Float32Array, how: "frame" | "table") {
  const n = how === "table" ? d.length : SIZE;
  for (let o = 0; o < d.length; o += n) { const c = d.subarray(o, o + n); let m = 0; for (const v of c) m = Math.max(m, Math.abs(v)); if (m > 1e-5) for (let i = 0; i < n; i++) c[i] *= 0.95 / m; }
}

// ---------------------------------------------------------------- harmonics of one frame, 0..1 against a full-scale sine
export function harmonics(cyc: ArrayLike<number>) { const re = Float32Array.from(cyc), im = new Float32Array(SIZE); fft(re, im); return Array.from({ length: HARMONICS }, (_, k) => Math.hypot(re[k + 1], im[k + 1]) / (SIZE / 2)); }
export function setHarmonics(cyc: Float32Array, edits: Map<number, number>) {
  const re = Float32Array.from(cyc), im = new Float32Array(SIZE); fft(re, im); re[0] = im[0] = 0;
  edits.forEach((v, k) => { const h = k + 1, m = Math.hypot(re[h], im[h]), t = v * (SIZE / 2); if (m > 1e-4) { re[h] *= t / m; im[h] *= t / m; } else { re[h] = 0; im[h] = -t; } re[SIZE - h] = re[h]; im[SIZE - h] = -im[h]; });
  fft(re, im, true); let peak = 0; for (const v of re) peak = Math.max(peak, Math.abs(v)); const g = peak > 1 ? 1 / peak : 1; for (let i = 0; i < SIZE; i++) cyc[i] = re[i] * g;
}
/** phases of one frame, -pi..pi against a sine */
export function phasesOf(cyc: ArrayLike<number>) { const re = Float32Array.from(cyc), im = new Float32Array(SIZE); fft(re, im); return Array.from({ length: HARMONICS }, (_, k) => { const p = Math.atan2(im[k + 1], re[k + 1]) + Math.PI / 2; return p > Math.PI ? p - 2 * Math.PI : p; }); }
export function setPhases(cyc: Float32Array, edits: Map<number, number>) {
  const re = Float32Array.from(cyc), im = new Float32Array(SIZE); fft(re, im); re[0] = im[0] = 0;
  edits.forEach((v, k) => { const h = k + 1, m = Math.hypot(re[h], im[h]); re[h] = re[SIZE - h] = m * Math.cos(v - Math.PI / 2); im[h] = m * Math.sin(v - Math.PI / 2); im[SIZE - h] = -im[h]; });
  fft(re, im, true); let peak = 0; for (const v of re) peak = Math.max(peak, Math.abs(v)); const g = peak > 1 ? 1 / peak : 1; for (let i = 0; i < SIZE; i++) cyc[i] = re[i] * g;
}
