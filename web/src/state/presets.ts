// Portable preset format, identical to the one read and written by the VST3 plugin.
import { FIRST_USER, P, USER_TABLES, find, idx, table, type UserTable } from "../engine/core";
import { SIZE, resize } from "../engine/sample";
import factoryJson from "../../../presets/factory.json";

/** keepLevels: one gain for the whole table instead of levelling each frame */
export interface StoredTable { name: string; frames: number; size: number; data: string; keepLevels?: boolean }
export interface Preset {
  format: "singular-preset"; version: 1; name: string; category: string; tags: string[]; author?: string; description?: string;
  params: Record<string, number | string>;
  mods: { src: string; dst: string; amt: number; slot?: number }[]; // slot: its line in the matrix, when it is not its place in this list
  fxOrder?: string[];
  userTables?: (StoredTable | null)[];
  bpm?: number; // tempo the sound was written for
  preview?: { note: number; seconds: number; sequence: boolean };
}
export const factory = factoryJson as unknown as Preset[];
/** The library: nine groups, 111 categories, in the order of presets/src/catalog.py. Atmospheres come last: they are for intros, breaks and transitions. */
export const TREE: Record<string, string[]> = {
  Bass: ["Forest Bass", "Deep Forest Bass", "Rolling Bass", "Organic Bass", "Psychedelic Bass", "Acid Bass", "FM Bass", "Metallic Bass", "Guttural Bass", "Liquid Bass", "Distorted Bass", "Darkpsy Bass", "Aggressive Darkpsy Bass", "Experimental Bass", "Glitch Bass", "Morphing Bass", "Triplet Bass", "Stab Bass", "Reese Bass", "Sub Bass", "Texture Bass"],
  Kicks: ["Forest Kicks", "Deep Forest Kicks", "Organic Kicks", "Darkpsy Kicks", "Fast Darkpsy Kicks", "Hard Kicks"],
  Leads: ["Forest Leads", "Darkpsy Leads", "Psychedelic Leads", "Hypnotic Leads", "FM Leads", "Acid Leads", "Alien Leads", "Organic Leads", "Insect Leads", "Metallic Leads", "Screaming Leads", "Guttural Leads", "Formant Leads", "Talking Leads", "Liquid Leads", "Morphing Leads", "Glitch Leads", "Neuro Leads", "Distorted Leads", "Experimental Leads", "Sequence Leads"],
  Sequences: ["Hypnotic Sequences", "Darkpsy Sequences", "FM Sequences", "Acid Sequences", "Organic Sequences", "Metallic Sequences", "Random Sequences", "Evolving Sequences", "Rhythmic Sequences", "Psychedelic Sequences", "Fast Sequences", "Arpeggiators"],
  Synths: ["Psychedelic Stabs", "Dark Stabs", "Organic Stabs", "Metallic Stabs", "Acid Stabs", "FM Plucks", "Liquid Plucks", "Wooden Plucks", "Distorted Plucks", "Psychedelic Chords", "Dark Chords", "Rhythmic Synths", "Percussive Synths", "Short FM Synths", "Experimental Synths"],
  Percussion: ["Organic Percussion", "Biological Percussion", "Metallic Percussion", "Wooden Percussion", "Dark Percussion", "Glitch Percussion", "Short Impacts", "Clicks & Ticks", "Pulsations", "Synthetic Rhythms", "Machine Sounds", "Creature Sounds", "Rhythmic Fillers"],
  FX: ["Risers", "Downlifters", "Impacts", "Reverse FX", "Glitches", "Stutters", "Pitch Drops", "Psychedelic Sweeps", "Modulation FX", "Granular FX", "Acid FX", "Transitions"],
  Textures: ["Insect Textures", "Organic Textures", "Metallic Textures", "Evolving Textures", "Experimental Textures", "Granular Textures"],
  Atmospheres: ["Forest Intros", "Dark Breaks", "Organic Drones", "Alien Scenes", "Cinematic Transitions"],
};
export const CATEGORIES = Object.values(TREE).flat();
/** categories of earlier versions, still found in saved presets */
const RENAMED: Record<string, string> = {"Acid Sounds": "Acid Leads", "Drones": "Organic Drones", "Insects": "Insect Textures", "Alien Sounds": "Alien Scenes", "Dark FX": "Psychedelic Sweeps", "Experimental Sounds": "Experimental Textures", "Atmospheres": "Forest Intros", "Dark Leads": "Darkpsy Leads", "Insect Sounds": "Insect Textures", "Plucks": "FM Plucks", "Stabs": "Dark Stabs", "Sequences": "Hypnotic Sequences", "Harmonic Synths": "Psychedelic Chords", "Distorted Synths": "Distorted Leads", "Reverse Effects": "Reverse FX", "Psychedelic Effects": "Psychedelic Sweeps", "Forest Atmospheres": "Forest Intros", "Dark Ambient": "Dark Breaks", "Alien Environments": "Alien Scenes", "Evolving Soundscapes": "Cinematic Transitions"};
export const category = (c: string) => RENAMED[c] ?? (CATEGORIES.includes(c) || c === "Init" ? c : "Experimental Textures");
export const roleOf = (p: { category: string }) => Object.keys(TREE).find((r) => TREE[r].includes(p.category)) ?? "";
export const INIT: Preset = { format: "singular-preset", version: 1, name: "Init", category: "Init", tags: [], description: "One saw wave, filter open: a clean starting point.", params: { "macro.steady": 1 }, mods: [], preview: { note: 48, seconds: 1.2, sequence: false } };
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
  (p.mods ?? []).slice(0, MOD_SLOTS).forEach((m, at) => {
    const k = m.slot && m.slot >= 1 && m.slot <= MOD_SLOTS ? Math.round(m.slot) - 1 : at, src = table.sourceIds.indexOf(m.src), dst = find(m.dst);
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
    if (src > 0 && dst >= 0) mods.push({ src: table.sourceIds[src], dst: P[dst].id, amt: Number(s[idx(`mod${m}.amt`)].toPrecision(4)), ...(m !== mods.length + 1 ? { slot: m } : {}) });
  }
  const used = (slot: number) => [1, 2, 3].some((o) => ["tableA", "tableB"].some((t) => s[idx(`osc${o}.${t}`)] === FIRST_USER + slot));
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
  return { name: String(t.name).slice(0, 40), frames: t.frames, data: resize(Float32Array.from(new Int16Array(b.buffer), (v) => v / 32767), t.size, SIZE), ...(t.keepLevels ? { keepLevels: true } : {}) };
}

export const slots = Array.from({ length: USER_TABLES }, (_, k) => k);
/** Reads one preset or a bank; throws a readable message when the file is something else. */
export function parsePresetFile(text: string): Preset[] {
  let j: any;
  try { j = JSON.parse(text); } catch { throw new Error("This file is not a SINGULAR preset (unreadable JSON)."); }
  const list = Array.isArray(j) ? j : [j];
  const ok = list.filter((p) => p && p.format === "singular-preset" && typeof p.name === "string" && p.params && typeof p.params === "object");
  if (!ok.length) throw new Error("No SINGULAR preset found in this file.");
  return ok.map((p) => ({
    ...p, name: p.name.slice(0, 60), category: category(p.category),
    tags: Array.isArray(p.tags) ? p.tags.filter((t: unknown) => typeof t === "string").slice(0, 12) : [], mods: Array.isArray(p.mods) ? p.mods : [],
  }));
}
