// Single source of truth for the interface: values, undo history, library, transport.
import { useSyncExternalStore } from "react";
import { audio, plugin } from "../engine/audio";
import { alive, aliveDefaults, type AliveSettings } from "../ui/alive";
import type { HostInit } from "../engine/plugin";
import { P, find, idx, installTable, isStepped, toNorm, toReal, type UserTable } from "../engine/core";
import { CATEGORIES, INIT, MOD_SLOTS, category, slots, decodeTable, defaults, encodeTable, factory, presetToState, stateToPreset, type Preset } from "./presets";

const KEY = "singular.v1.";
let hostStore: Record<string, string> = {};
const read = <T,>(k: string, d: T): T => { try { const s = plugin ? hostStore[k] : localStorage.getItem(KEY + k); return s ? JSON.parse(s) : d; } catch { return d; } };
const write = (k: string, v: unknown) => { if (plugin) { if (k === "user" || k === "favourites" || k === "ui" || k === "tables" || k === "wt" || k === "patterns") plugin.remember(k, JSON.stringify(v)); return; } try { localStorage.setItem(KEY + k, JSON.stringify(v)); } catch { /* private mode or full */ } };

const none = (): (UserTable | null)[] => slots.map(() => null);

interface Entry { state: Float32Array; preset: Preset; tables: (UserTable | null)[]; dirty: boolean }

export interface SavedPattern { name: string; length: number; values: number[] }

class Store {
  values!: Float32Array;
  preset!: Preset;
  dirty = false;
  tables: (UserTable | null)[] = none();
  user: Preset[] = [];
  favourites = new Set<string>();
  bpm = 148;
  playing = false;
  compact = false; // header height
  setAlive(p: Partial<AliveSettings>) { Object.assign(alive.set, p); this.saveUi(); }
  private saveUi() { write("ui", { compact: this.compact, alive: alive.set }); this.bump("ui"); }
  private readUi() { const u = read<{ compact: boolean; alive?: Partial<AliveSettings> }>("ui", { compact: false }); this.compact = u.compact; Object.assign(alive.set, aliveDefaults(), u.alive); }
  patterns: SavedPattern[] = []; // the user's own Time & Volume patterns
  armed = 0; // modulation source being assigned (0: none)
  toast = "";
  private subs = new Map<string, Set<() => void>>();
  private versions = new Map<string, number>();
  private undoStack: Entry[] = [];
  private redoStack: Entry[] = [];
  private before: Entry | null = null;
  private saveTimer = 0;
  private toastTimer = 0;

  init() {
    this.user = read<Preset[]>("user", []);
    this.favourites = new Set(read<string[]>("favourites", []));
    this.bpm = read("bpm", 148); this.readUi(); this.patterns = read<SavedPattern[]>("patterns", []);
    this.library(); this.apply(INIT);
    const last = read<{ preset: Preset; dirty: boolean } | null>("session", null); // every start is neutral; the sound of last time stays within reach
    if (last && !(last.preset.name === "Init" && !last.dirty)) this.lastSession = last;
    audio.state = () => this.values;
    audio.provideState = () => [
      ...this.tables.map((t, slot) => ({ t: "table", slot, frames: t?.frames ?? 0, data: t ? t.data.slice() : null, keep: !!t?.keepLevels })),
      { t: "load", state: this.values.slice() }, { t: "transport", bpm: this.bpm, play: this.playing },
    ];
    audio.onstate = () => this.bump("audio");
  }

  /** what version 2 saved, under the names of today */
  private library() {
    this.user = this.user.map((p) => (category(p.category) === p.category ? p : { ...p, category: category(p.category) }));
    const all = this.all(); this.favourites = new Set([...this.favourites].map((k) => { const n = k.slice(k.indexOf("/") + 1); return all.some((p) => p.category + "/" + p.name === k) ? k : (all.filter((p) => p.name === n).map((p) => p.category + "/" + p.name)[0] ?? k); }));
  }
  lastSession: { preset: Preset; dirty: boolean } | null = null;
  reopen() { const l = this.lastSession; if (!l) return; this.lastSession = null; this.load(l.preset); this.dirty = l.dirty; this.bump("preset"); }

  /** Inside the plugin, the plugin owns the state: it survives closing the window and is saved with the project. */
  initFromHost(h: HostInit) {
    hostStore = h.store; this.user = read<Preset[]>("user", []); this.favourites = new Set(read<string[]>("favourites", [])); this.readUi(); this.patterns = read<SavedPattern[]>("patterns", []); this.library();
    const first = !this.values;
    const known = this.all().find((p) => p.name === h.preset.name && p.category === h.preset.category), preset: Preset = known ?? h.preset;
    this.tables = slots.map((k) => { let t: UserTable | null = null; try { t = decodeTable(h.preset.userTables?.[k]); } catch { /* unreadable */ } installTable(k, t); return t; });
    this.values = Float32Array.from(h.state); this.preset = preset; this.dirty = h.dirty; this.undoStack = []; this.redoStack = []; this.before = null;
    if (!first) { this.bumpAll(); return; }
    plugin!.onChanges = (l) => { for (let k = 0; k < l.length; k += 2) if (Math.abs(this.values[l[k]] - l[k + 1]) > 1e-6) { this.values[l[k]] = l[k + 1]; this.bump("p" + l[k]); this.bump("any"); } };
    plugin!.onTransport = () => { if (plugin!.hostBpm > 0) this.bpm = Math.round(plugin!.hostBpm * 100) / 100; this.playing = plugin!.localPlaying; this.bump("transport"); };
    let t = 0; this.sub("preset", () => { clearTimeout(t); t = window.setTimeout(() => { const { name, category, tags, description, preview } = this.preset; plugin!.info({ name, category, tags, description, preview, dirty: this.dirty }); }, 0); });
  }

  // ---- subscriptions, keyed by topic ("p12" for parameter 12, "mods", "preset", "library", ...)
  sub(topic: string, f: () => void) { let s = this.subs.get(topic); if (!s) this.subs.set(topic, (s = new Set())); s.add(f); return () => { s!.delete(f); }; }
  version(topic: string) { return this.versions.get(topic) ?? 0; }
  bump(topic: string) { this.versions.set(topic, this.version(topic) + 1); this.subs.get(topic)?.forEach((f) => f()); }
  private bumpAll() { for (const t of [...this.subs.keys()]) this.bump(t); }

  // ---- parameters
  get(i: number) { return this.values[i]; }
  set(i: number, v: number) {
    const p = P[i];
    v = Math.min(p.max, Math.max(p.min, isStepped(i) ? Math.round(v) : v));
    if (this.values[i] === v) return;
    this.values[i] = v;
    audio.param(i, v);
    if (!this.dirty) { this.dirty = true; this.bump("preset"); }
    this.bump("p" + i);
    if (/^mod\d/.test(p.id)) this.bump("mods");
    if (p.id.startsWith("order.")) this.bump("order");
    this.bump("any");
    this.persist();
  }
  setId(id: string, v: number) { this.set(idx(id), v); }
  /** wrap any edit so that it becomes one undo step */
  begin() { audio.begin(); this.before ??= this.entry(); }
  end() {
    audio.end();
    const b = this.before; this.before = null;
    if (!b || (b.state.every((v, i) => v === this.values[i]) && b.tables.every((t, i) => t === this.tables[i]))) return;
    this.undoStack.push(b); if (this.undoStack.length > 100) this.undoStack.shift();
    this.redoStack = []; this.bump("history");
  }
  edit(f: () => void) { this.begin(); f(); this.end(); }
  private entry(): Entry { return { state: this.values.slice(), preset: this.preset, tables: [...this.tables], dirty: this.dirty }; }
  private restore(e: Entry) {
    const samePreset = e.preset === this.preset;
    e.tables.forEach((t, i) => { if (t !== this.tables[i]) this.putTable(i, t); });
    if (samePreset) { const changed: number[] = []; e.state.forEach((v, i) => { if (v !== this.values[i]) changed.push(i); }); this.values = e.state.slice(); changed.forEach((i) => audio.param(i, this.values[i])); }
    else { this.values = e.state.slice(); audio.load(this.values); }
    this.preset = e.preset; this.dirty = e.dirty; this.bumpAll(); this.persist();
  }
  get canUndo() { return this.undoStack.length > 0; }
  get canRedo() { return this.redoStack.length > 0; }
  undo() { const e = this.undoStack.pop(); if (e) { this.redoStack.push(this.entry()); this.restore(e); } }
  redo() { const e = this.redoStack.pop(); if (e) { this.undoStack.push(this.entry()); this.restore(e); } }

  // ---- modulation matrix
  slots() { return Array.from({ length: MOD_SLOTS }, (_, k) => { const b = idx(`mod${k + 1}.src`); return { k, base: b, src: this.values[b], dst: this.values[b + 1], amt: this.values[b + 2] }; }); }
  routes() { return this.slots().filter((r) => r.src > 0 && r.dst >= 0); }
  /** creates or updates a route; amount 0 with `remove` deletes it */
  route(src: number, dst: number, amt: number) {
    const all = this.slots(), hit = all.find((r) => r.src === src && r.dst === dst) ?? all.find((r) => r.src === 0 || r.dst < 0);
    if (!hit) { this.say("All 24 modulation slots are in use."); return; }
    this.set(hit.base, src); this.set(hit.base + 1, dst); this.set(hit.base + 2, amt);
  }
  clearSlot(k: number) { const b = idx(`mod${k + 1}.src`); this.edit(() => { this.set(b, 0); this.set(b + 1, -1); this.set(b + 2, 0); }); }
  arm(src: number) { this.armed = this.armed === src ? 0 : src; this.bump("armed"); }

  // ---- wavetables
  private putTable(slot: number, t: UserTable | null) { this.tables = this.tables.map((o, i) => (i === slot ? t : o)); installTable(slot, t); audio.userTable(slot, t); this.bump("tables"); }
  setTable(slot: number, t: UserTable | null) { this.putTable(slot, t); if (!this.dirty) { this.dirty = true; this.bump("preset"); } this.persist(); }

  /** small things worth keeping between two visits */
  recall<T>(k: string, d: T): T { return read(k, d); }
  keep(k: string, v: unknown) { write(k, v); }

  // ---- presets
  private apply(p: Preset) {
    const tables = slots.map((k) => { try { return decodeTable(p.userTables?.[k]); } catch { return null; } });
    tables.forEach((t, i) => { if (t || this.tables[i]) this.putTable(i, t); });
    this.values = presetToState(p); this.preset = p; this.dirty = false;
    if (this.playing) this.runSequencer();
  }
  /** Here the transport exists only to run the sequencer (in a host the preset decides). */
  private runSequencer() { this.values[idx("seq.on")] = 1; this.values[idx("seq.mode")] = 0; }
  load(p: Preset, preview = false) {
    this.begin(); this.apply(p); audio.load(this.values); this.end(); if (p.bpm && !plugin && !this.playing) this.setBpm(p.bpm); this.bumpAll(); this.persist();
    if (preview) this.preview();
  }
  preview() { const v = this.preset.preview ?? { note: 48, seconds: 1.6, sequence: false }; audio.preview(v.note, v.seconds, v.sequence && !this.playing); }
  all() { return [...factory, ...this.user]; }
  step(d: number) { const a = this.all(), at = a.findIndex((p) => p.name === this.preset.name && p.category === this.preset.category), i = at < 0 && d < 0 ? 0 : at; this.load(a[(i + d + a.length) % a.length], !this.playing); }
  random() { const a = this.all(); let p = this.preset; while (p === this.preset) p = a[Math.floor(Math.random() * a.length)]; this.load(p, !this.playing); }
  /** a musical variation of the current sound: nudges tone, movement and texture, never pitch or level */
  mutate(amount = 0.16) {
    this.edit(() => P.forEach((p, i) => {
      if (isStepped(i) || !p.mod || /^(master|macro|seq|mod)|voice\.(level|pitch|glide)|\.(fine|level|pan)$|env1\.|\.output$|makeup|threshold/.test(p.id)) return;
      if (Math.random() > 0.45) return;
      const n = toNorm(i, this.values[i]);
      if ((n === 0 || n === 1) && Math.random() > 0.18) return;
      this.set(i, toReal(i, n + (Math.random() + Math.random() - 1) * amount));
    }));
    if (!this.playing) this.preview();
  }
  isFavourite(p: Preset) { return this.favourites.has(p.category + "/" + p.name); }
  toggleFavourite(p: Preset) { const k = p.category + "/" + p.name; if (!this.favourites.delete(k)) this.favourites.add(k); write("favourites", [...this.favourites]); this.bump("library"); }
  current(info?: Partial<Preset>): Preset {
    const p = this.preset;
    return stateToPreset(this.values, { name: info?.name ?? p.name, category: info?.category ?? p.category, tags: info?.tags ?? p.tags, description: info?.description ?? p.description, preview: p.preview, bpm: p.bpm }, this.tables);
  }
  save(name: string, category: string, tags: string[], description = "") {
    const p: Preset = { ...this.current({ name, category: CATEGORIES.includes(category) ? category : "Experimental Textures", tags, description, bpm: Math.round(this.bpm) }), author: "Me" };
    const i = this.user.findIndex((u) => u.name === name);
    this.user = i >= 0 ? this.user.map((u, k) => (k === i ? p : u)) : [...this.user, p];
    write("user", this.user); this.preset = p; this.dirty = false; this.bump("library"); this.bump("preset"); this.persist(); this.say(`${name} saved.`);
  }
  addAll(list: Preset[]) { for (const p of list) this.user = [...this.user.filter((u) => u.name !== p.name), p]; write("user", this.user); this.bump("library"); }
  remove(p: Preset) { this.user = this.user.filter((u) => u !== p); write("user", this.user); this.bump("library"); }
  isUser(p: Preset) { return this.user.includes(p); }
  init_() { this.load(INIT); this.say("Init: one saw wave, everything else off."); }
  private persist() { clearTimeout(this.saveTimer); this.saveTimer = window.setTimeout(() => write("session", { preset: this.current(), dirty: this.dirty }), 600); }

  // ---- transport
  setBpm(b: number) { this.bpm = Math.min(300, Math.max(40, Math.round(b * 10) / 10)); audio.transport(this.bpm, this.playing); write("bpm", this.bpm); this.bump("transport"); }
  setPlaying(p: boolean) {
    if (p) for (const [id, v] of [["seq.on", 1], ["seq.mode", 0]] as const) { this.values[idx(id)] = v; audio.param(idx(id), v); this.bump("p" + idx(id)); }
    this.playing = p; audio.transport(this.bpm, p); this.bump("transport"); }
  setCompact(c: boolean) { this.compact = c; this.saveUi(); }
  setPatterns(l: SavedPattern[]) { this.patterns = l; write("patterns", l); this.bump("patterns"); }
  /** Chrome offers to install the app: kept until the button in the settings is pressed */
  install: (() => void) | null = null;
  setInstall(f: (() => void) | null) { this.install = f; this.bump("install"); }
  /** a newer version of the plugin, when there is one */
  update: { state: string; version?: string; progress?: number; message?: string } = { state: "idle" };
  setUpdate(u: Store["update"]) { this.update = u; this.bump("update"); }
  say(t: string) { this.toast = t; this.bump("toast"); clearTimeout(this.toastTimer); this.toastTimer = window.setTimeout(() => { this.toast = ""; this.bump("toast"); }, 3600); }
}
export const store = new Store();
export const values = () => store.values;
export { defaults, encodeTable, find };

export function useTopic(topic: string) { useSyncExternalStore((f) => store.sub(topic, f), () => store.version(topic)); }
export function useParam(id: string): [number, (v: number) => void, number] { const i = idx(id); useTopic("p" + i); return [store.values[i], (v) => store.edit(() => store.set(i, v)), i]; }
