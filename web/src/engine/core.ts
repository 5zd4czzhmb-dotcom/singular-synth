// Main-thread instance of the engine: parameter table and display computations (never produces sound).
import wasmUrl from "./singular.wasm?url";

export interface ParamInfo {
  id: string; name: string; group: string; unit: string; min: number; max: number; def: number;
  curve: 0 | 1 | 2 | 3 | 4 | 5; power: number; auto: boolean; mod: boolean; choices?: string[];
}
export interface Table { params: ParamInfo[]; sources: string[]; sourceIds: string[]; fxIds: string[]; tableCategories: string[]; categories: string[] }
export const USER_TABLES = 6, FIRST_USER = 16;
export const isUserTable = (t: number) => t >= FIRST_USER && t < FIRST_USER + USER_TABLES;

let x: any;
export let bytes: ArrayBuffer;
export let table: Table;
export let P: ParamInfo[] = [];
const index = new Map<string, number>();

async function loadBytes(): Promise<ArrayBuffer> {
  if (wasmUrl.startsWith("data:")) {
    const bin = atob(wasmUrl.slice(wasmUrl.indexOf(",") + 1));
    const out = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
    return out.buffer;
  }
  const r = await fetch(wasmUrl);
  if (!r.ok) throw new Error("engine not found (" + r.status + ")");
  return r.arrayBuffer();
}

export async function boot() {
  bytes = await loadBytes();
  const module = await WebAssembly.compile(bytes);
  const imports: any = {};
  for (const i of WebAssembly.Module.imports(module)) (imports[i.module] ??= {})[i.name] = () => 0;
  x = (await WebAssembly.instantiate(module, imports)).exports;
  x._initialize?.();
  const ptr = x.sg_table();
  const mem = new Uint8Array(x.memory.buffer);
  let end = ptr;
  while (mem[end]) end++;
  table = JSON.parse(new TextDecoder().decode(mem.slice(ptr, end)));
  P = table.params;
  P.forEach((p, i) => index.set(p.id, i));
}

export const idx = (id: string) => {
  const i = index.get(id);
  if (i === undefined) throw new Error("unknown parameter: " + id);
  return i;
};
export const find = (id: string) => index.get(id) ?? -1;

const clamp = (v: number, a: number, b: number) => Math.min(b, Math.max(a, v));
export const isStepped = (i: number) => P[i].curve >= 3;
export function toNorm(i: number, r: number) {
  const p = P[i];
  r = clamp(r, p.min, p.max);
  if (p.curve === 1) return Math.log(r / p.min) / Math.log(p.max / p.min);
  if (p.curve === 2) return Math.pow((r - p.min) / (p.max - p.min), 1 / p.power);
  return (r - p.min) / (p.max - p.min);
}
export function toReal(i: number, n: number) {
  const p = P[i];
  n = clamp(n, 0, 1);
  if (p.curve === 1) return p.min * Math.pow(p.max / p.min, n);
  if (p.curve === 2) return p.min + (p.max - p.min) * Math.pow(n, p.power);
  const v = p.min + (p.max - p.min) * n;
  return p.curve >= 3 ? Math.round(v) : v;
}

const NOTE = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
export const noteName = (n: number) => NOTE[((n % 12) + 12) % 12] + (Math.floor(n / 12) - 1);
export function format(i: number, v: number): string {
  const p = P[i];
  if (p.choices) return p.choices[Math.round(v)] ?? "";
  if (p.curve === 4) return v > 0.5 ? "On" : "Off";
  switch (p.unit) {
    case "Hz": return v >= 1000 ? (v / 1000).toFixed(v >= 10000 ? 1 : 2) + " kHz" : v >= 100 ? v.toFixed(0) + " Hz" : v >= 10 ? v.toFixed(1) + " Hz" : v.toFixed(2) + " Hz";
    case "s": return v >= 1 ? v.toFixed(2) + " s" : v >= 0.01 ? (v * 1000).toFixed(0) + " ms" : (v * 1000).toFixed(1) + " ms";
    case "%": return Math.round(v * 100) + "%";
    case "bi": return (v > 0.004 ? "+" : "") + Math.round(v * 100) + "%";
    case "pan": return Math.abs(v) < 0.01 ? "C" : (v < 0 ? "L" : "R") + Math.round(Math.abs(v) * 100);
    case "dB": return (v > 0 ? "+" : "") + v.toFixed(1) + " dB";
    case "st": return (v > 0 ? "+" : "") + (p.curve === 5 ? v.toFixed(0) : v.toFixed(1)) + " st";
    case "ct": return (v > 0 && p.min < 0 ? "+" : "") + v.toFixed(1) + " ct";
    case "x": return v.toFixed(2) + " : 1";
    case ":1": return v.toFixed(1) + " : 1";
    case "beats": return (p.curve === 5 ? v.toFixed(0) : String(+v.toFixed(2))) + (v > 1.001 ? " beats" : " beat");
    case "bit": return v.toFixed(1) + " bit";
    case "note": return noteName(v);
    default: return p.curve === 5 ? String(Math.round(v)) : v.toFixed(2);
  }
}
/** Accepts what a person would type: "1.2k", "350 ms", "-6", "L20", "F1". */
export function parse(i: number, text: string): number | null {
  const p = P[i];
  const t = text.trim().toLowerCase().replace(",", ".");
  if (p.unit === "note") {
    const m = /^([a-g])(#?)(-?\d)$/.exec(t);
    if (m) return clamp(({ c: 0, d: 2, e: 4, f: 5, g: 7, a: 9, b: 11 } as any)[m[1]] + (m[2] ? 1 : 0) + (parseInt(m[3]) + 1) * 12, p.min, p.max);
  }
  if (p.unit === "pan" && (t === "c" || t === "0")) return 0;
  const num = parseFloat(t.replace(/^[lr]/, ""));
  if (!Number.isFinite(num)) return null;
  let v = num;
  if (p.unit === "Hz" && /k/.test(t)) v *= 1000;
  if (p.unit === "s" && (/ms/.test(t) || (!/s/.test(t) && num > p.max))) v /= 1000;
  if (p.unit === "%" || p.unit === "bi" || p.unit === "pan") v /= 100;
  if (p.unit === "pan" && t[0] === "l") v = -Math.abs(v);
  return clamp(p.curve >= 3 ? Math.round(v) : v, p.min, p.max);
}

// ---------------------------------------------------------------- display helpers
const view = (ptr: number, n: number) => new Float32Array(x.memory.buffer, ptr, n).slice();
export const divisionChoices = () => P[idx("lfo1.division")].choices!;
export function viewOsc(state: Float32Array, osc: number, n: number) {
  new Float32Array(x.memory.buffer, x.sg_state(), P.length).set(state);
  return view(x.sg_view_osc(osc, n), n);
}
export const viewTable = (t: number, pos: number, n: number) => view(x.sg_view_table(t, pos, n), n);
export const viewFilter = (type: number, cut: number, res: number, mix: number, morph: number, n: number) => view(x.sg_view_filter(type, cut, res, mix, morph, n), n);

export interface UserTable { name: string; frames: number; data: Float32Array; keepLevels?: boolean } // data: frames x size samples
export function installTable(slot: number, t: UserTable | null) {
  if (!t) return x.sg_table_clear(slot);
  const p = x.sg_import(t.data.length);
  new Float32Array(x.memory.buffer, p, t.data.length).set(t.data);
  x.sg_table_from_frames(slot, t.frames, t.data.length / t.frames, t.keepLevels ? 1 : 0);
}
/** A factory table with all its band-limited copies, ready for the audio thread. */
export function buildFactoryTable(i: number): { frames: number; data: Float32Array } | null {
  const frames = x.sg_build(i); if (!frames) return null;
  const data = view(x.sg_built(i), x.sg_built_size(i)); x.sg_drop(i); return { frames, data };
}
export interface TriggerEvent { start: number; length: number; amount: number; fires: boolean }
/** What a trigger slot will do between two positions in beats: the very function the audio thread uses. */
export function viewTriggers(state: Float32Array, slot: number, from: number, to: number): TriggerEvent[] {
  new Float32Array(x.memory.buffer, x.sg_state(), P.length).set(state);
  const n = x.sg_int(), p = x.sg_view_triggers(slot, from, to, 128, n), count = new Int32Array(x.memory.buffer, n, 1)[0], e = view(p, count * 4);
  return Array.from({ length: count }, (_, k) => ({ start: e[k * 4], length: e[k * 4 + 1], amount: e[k * 4 + 2], fires: e[k * 4 + 3] > 0.5 }));
}
