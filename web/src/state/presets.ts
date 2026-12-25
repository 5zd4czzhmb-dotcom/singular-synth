// Portable preset format, identical to the one read and written by the VST3 plugin.
import { P, find, idx, table, type UserTable } from "../engine/core";
import factoryJson from "../../../presets/factory.json";

/** keepLevels: one gain for the whole table instead of levelling each frame */
export interface StoredTable { name: string; frames: number; size: number; data: string; keepLevels?: boolean }
export interface Preset {
  format: "singular-preset"; version: 1; name: string; category: string; tags: string[]; author?: string; description?: string;
  params: Record<string, number | string>;
  mods: { src: string; dst: string; amt: number }[];
  fxOrder?: string[];
  userTables?: (StoredTable | null)[];
  bpm?: number; // tempo the sound was written for
  preview?: { note: number; seconds: number; sequence: boolean };
}
export const factory = factoryJson as unknown as Preset[];
export const CATEGORIES = ["Forest Bass", "Darkpsy Bass", "Psychedelic Leads", "Organic Leads", "FM Leads", "Acid Sounds", "Plucks", "Atmospheres", "Drones", "Organic Textures",
  "Insects", "Alien Sounds", "Dark FX", "Risers", "Impacts", "Experimental Sounds", "Sequences", "Percussive Synths"];
export const ROLES: Record<string, string[]> = { Bass: ["Forest Bass", "Darkpsy Bass", "Acid Sounds"], Lead: ["Psychedelic Leads", "Organic Leads", "FM Leads", "Plucks"], Atmos: ["Atmospheres", "Drones"],
  Texture: ["Organic Textures", "Insects", "Alien Sounds"], Rhythm: ["Sequences", "Percussive Synths"], FX: ["Dark FX", "Risers", "Impacts", "Experimental Sounds"] };
export const roleOf = (p: { category: string }) => Object.keys(ROLES).find((r) => ROLES[r].includes(p.category)) ?? "FX";
export const TEMPOS: [string, number, number][] = [["138–145", 0, 145.99], ["146–152", 146, 152.99], ["153–165", 153, 165.99], ["166+", 166, 999]];
export const MOD_SLOTS = 24;

export function defaults(): Float32Array { return Float32Array.from(P, (p) => p.def); }

export function presetToState(p: Preset): Float32Array {
  const s = defaults();
  for (const [id, raw] of Object.entries(p.params)) {
    const i = find(id);
    if (i < 0) continue; // written by a newer version
    const info = P[i], v = typeof raw === "string" ? info.choices?.indexOf(raw) ?? -1 : raw;
    if (typeof v !== "number" || !Number.isFinite(v) || (typeof raw === "string" && v < 0)) continue;
    s[i] = Math.min(info.max, Math.max(info.min, v));
  }
  for (let m = 0; m < MOD_SLOTS; m++) { s[idx(`mod${m + 1}.src`)] = 0; s[idx(`mod${m + 1}.dst`)] = -1; s[idx(`mod${m + 1}.amt`)] = 0; }
  (p.mods ?? []).slice(0, MOD_SLOTS).forEach((m, k) => {
    const src = table.sourceIds.indexOf(m.src), dst = find(m.dst);
    if (src < 1 || dst < 0) return;
    s[idx(`mod${k + 1}.src`)] = src; s[idx(`mod${k + 1}.dst`)] = dst; s[idx(`mod${k + 1}.amt`)] = Math.max(-1, Math.min(1, m.amt));
  });
  if (p.fxOrder && new Set(p.fxOrder).size === table.fxIds.length && p.fxOrder.every((f) => table.fxIds.includes(f)))
    p.fxOrder.forEach((f, k) => { s[idx(`order.${k + 1}`)] = table.fxIds.indexOf(f); });
  return s;
}

export function stateToPreset(s: Float32Array, info: Pick<Preset, "name" | "category" | "tags" | "description" | "preview" | "bpm">, tables: (UserTable | null)[]): Preset {
  const params: Preset["params"] = {};
  P.forEach((p, i) => {
    if (p.id.startsWith("mod") || p.id.startsWith("order.")) return;
    if (Math.abs(s[i] - p.def) <= 1e-6 * Math.max(1, Math.abs(p.def))) return;
    params[p.id] = p.choices ? p.choices[Math.round(s[i])] : Number(s[i].toPrecision(6));
  });
  const mods: Preset["mods"] = [];
  for (let m = 1; m <= MOD_SLOTS; m++) {
    const src = s[idx(`mod${m}.src`)], dst = s[idx(`mod${m}.dst`)];
    if (src > 0 && dst >= 0) mods.push({ src: table.sourceIds[src], dst: P[dst].id, amt: Number(s[idx(`mod${m}.amt`)].toPrecision(4)) });
  }
  const used = (slot: number) => [1, 2, 3].some((o) => ["tableA", "tableB"].some((t) => P[idx(`osc${o}.${t}`)].choices![s[idx(`osc${o}.${t}`)]] === (slot ? "User B" : "User A")));
  const saved = tables.map((t, k) => (t && used(k) ? encodeTable(t) : null));
  return {
    format: "singular-preset", version: 1, ...info, params, mods, fxOrder: table.fxIds.map((_, k) => table.fxIds[s[idx(`order.${k + 1}`)]]),
    ...(saved.some(Boolean) ? { userTables: saved } : {}),
  };
}

export function encodeTable(t: UserTable): StoredTable {
  const pcm = Int16Array.from(t.data, (v) => Math.round(Math.max(-1, Math.min(1, v)) * 32767));
  const b = new Uint8Array(pcm.buffer);
  let bin = "";
  for (let i = 0; i < b.length; i += 4096) bin += String.fromCharCode(...b.subarray(i, i + 4096));
  return { name: t.name, frames: t.frames, size: t.data.length / t.frames, data: btoa(bin), ...(t.keepLevels ? { keepLevels: true } : {}) };
}
export function decodeTable(t: StoredTable | null | undefined): UserTable | null {
  if (!t || !(t.frames >= 1 && t.frames <= 64) || !(t.size >= 16 && t.size <= 2048)) return null;
  const bin = atob(t.data), b = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) b[i] = bin.charCodeAt(i);
  if (b.length !== t.frames * t.size * 2) return null;
  return { name: String(t.name).slice(0, 40), frames: t.frames, data: Float32Array.from(new Int16Array(b.buffer), (v) => v / 32767), ...(t.keepLevels ? { keepLevels: true } : {}) };
}

/** Reads one preset or a bank; throws a readable message when the file is something else. */
export function parsePresetFile(text: string): Preset[] {
  let j: any;
  try { j = JSON.parse(text); } catch { throw new Error("This file is not a SINGULAR preset (unreadable JSON)."); }
  const list = Array.isArray(j) ? j : [j];
  const ok = list.filter((p) => p && p.format === "singular-preset" && typeof p.name === "string" && p.params && typeof p.params === "object");
  if (!ok.length) throw new Error("No SINGULAR preset found in this file.");
  return ok.map((p) => ({
    ...p, name: p.name.slice(0, 60), category: CATEGORIES.includes(p.category) ? p.category : "Experimental Sounds",
    tags: Array.isArray(p.tags) ? p.tags.filter((t: unknown) => typeof t === "string").slice(0, 12) : [], mods: Array.isArray(p.mods) ? p.mods : [],
  }));
}
