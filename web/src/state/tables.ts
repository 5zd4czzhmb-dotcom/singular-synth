// The wavetable library: factory tables, the user's own ones, favourites and folders.
import { plugin } from "../engine/audio";
import { FIRST_USER, P, USER_TABLES, idx, isUserTable, table, viewTable, type UserTable } from "../engine/core";
import { MAX_FRAMES, SIZE, fft, normalise, resize } from "../engine/sample";
import { interpolate, readWavetable, writeWavetable } from "../engine/shapes";
import { saveFile } from "../ui/files";
import { decodeTable, encodeTable, type StoredTable } from "./presets";
import { store } from "./store";

export interface Item { key: string; name: string; category: string; index?: number; own?: OwnTable }
export interface OwnTable { id: string; name: string; made: number; table: StoredTable }
export interface Facts { bright: number; motion: number }

/** The user's tables can be large: a database in the browser, a file next to the presets in the plugin. */
const db = () => new Promise<IDBDatabase>((ok, no) => { const r = indexedDB.open("singular", 1); r.onupgradeneeded = () => r.result.createObjectStore("kv"); r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error); });
async function loadOwn(): Promise<OwnTable[]> { if (plugin) return store.recall<OwnTable[]>("tables", []); try { const d = await db(); return await new Promise((ok) => { const r = d.transaction("kv").objectStore("kv").get("tables"); r.onsuccess = () => ok(r.result ?? []); r.onerror = () => ok([]); }); } catch { return []; } }
async function saveOwn(l: OwnTable[]) { if (plugin) return store.keep("tables", l); try { const d = await db(); d.transaction("kv", "readwrite").objectStore("kv").put(l, "tables"); } catch { store.say("This browser does not keep files: the table will be lost when the page closes."); } }

class Tables {
  own: OwnTable[] = []; favourites = new Set<string>(); folders: Record<string, string[]> = {}; factory: Item[] = [];
  private facts = new Map<string, Facts>(); private ready = false;
  async open() {
    if (this.ready) return; this.ready = true;
    P[idx("osc1.tableA")].choices!.forEach((name, index) => { if (!isUserTable(index)) this.factory.push({ key: name, name, category: table.tableCategories[index], index }); });
    const s = store.recall<{ fav: string[]; folders: Record<string, string[]> }>("wt", { fav: [], folders: {} }); this.favourites = new Set(s.fav); this.folders = s.folders; this.own = await loadOwn(); store.bump("wt");
  }
  private keep() { store.keep("wt", { fav: [...this.favourites], folders: this.folders }); store.bump("wt"); }
  all(): Item[] { return [...this.factory, ...this.own.map((o) => ({ key: "own:" + o.id, name: o.name, category: "My tables", own: o }))]; }
  favourite(k: string) { if (!this.favourites.delete(k)) this.favourites.add(k); this.keep(); }
  addFolder(n: string) { if (n && !this.folders[n]) { this.folders = { ...this.folders, [n]: [] }; this.keep(); } }
  removeFolder(n: string) { const { [n]: _, ...rest } = this.folders; this.folders = rest; this.keep(); }
  toggleIn(folder: string, k: string) { const l = this.folders[folder]; this.folders = { ...this.folders, [folder]: l.includes(k) ? l.filter((x) => x !== k) : [...l, k] }; this.keep(); }

  frames(it: Item): UserTable | null { return it.own ? decodeTable(it.own.table) : null; }
  /** a few cycles along the table, for the pictures */
  private shown = new Map<string, Float32Array[]>();
  rows(it: Item, n: number, points: number): Float32Array[] {
    const k = it.key + "/" + n + "/" + points, hit = this.shown.get(k); if (hit) return hit;
    let r: Float32Array[];
    if (it.index !== undefined) r = Array.from({ length: n }, (_, i) => viewTable(it.index!, n > 1 ? i / (n - 1) : 0, points));
    else { const t = this.frames(it)!; r = Array.from({ length: n }, (_, i) => { const f = Math.round((n > 1 ? i / (n - 1) : 0) * (t.frames - 1)); return Float32Array.from({ length: points }, (_, q) => t.data[f * SIZE + Math.floor((q * SIZE) / points)]); }); }
    if (this.shown.size > 700) this.shown.clear(); this.shown.set(k, r); return r;
  }
  /** where the weight of the spectrum lies, and how much it changes along the table */
  factsOf(it: Item): Facts {
    const hit = this.facts.get(it.key); if (hit) return hit;
    const mags = this.rows(it, 5, 256).map((r) => { const re = Float32Array.from(r), im = new Float32Array(256); fft(re, im); let e = 0; const m = Array.from({ length: 127 }, (_, h) => { const v = Math.hypot(re[h + 1], im[h + 1]); e += v * v; return v; }); return m.map((v) => v / Math.sqrt(e || 1)); });
    const bright = mags.reduce((a, m) => a + m.reduce((s, v, h) => s + v * v * Math.log2(h + 1), 0), 0) / mags.length; let motion = 0; for (let k = 1; k < mags.length; k++) motion += Math.sqrt(mags[k].reduce((s, v, h) => s + (v - mags[k - 1][h]) ** 2, 0)) / 4;
    const f = { bright, motion }; this.facts.set(it.key, f); return f;
  }

  /** Which user slot an oscillator may fill: the one it already plays on that side, or one that nothing needs. */
  slotFor(osc: number, side: "tableA" | "tableB"): number {
    const uses = (o: number, t: string) => store.get(idx(`osc${o}.${t}`)), mine = uses(osc, side), others = [1, 2, 3].flatMap((o) => ["tableA", "tableB"].filter((t) => o !== osc || t !== side).map((t) => uses(o, t)));
    if (isUserTable(mine) && !others.includes(mine)) return mine - FIRST_USER;
    const free = Array.from({ length: USER_TABLES }, (_, k) => k).filter((k) => !others.includes(FIRST_USER + k)); return free.find((k) => !store.tables[k]) ?? free[0] ?? 0;
  }
  /** what an oscillator plays on one side */
  playing(osc: number, side: "tableA" | "tableB"): string { const i = store.get(idx(`osc${osc}.${side}`)); return isUserTable(i) ? store.tables[i - FIRST_USER]?.name ?? `User ${"ABCDEF"[i - FIRST_USER]} (empty)` : P[idx("osc1.tableA")].choices![i]; }
  use(it: Item, osc: number, side: "tableA" | "tableB") {
    store.edit(() => {
      let i = it.index; if (i === undefined) { const slot = this.slotFor(osc, side); store.setTable(slot, this.frames(it)); i = FIRST_USER + slot; }
      store.setId(`osc${osc}.${side}`, i); store.setId(`osc${osc}.wave`, 6); store.setId(`osc${osc}.on`, 1);
    });
  }
  async save(t: UserTable, name: string): Promise<OwnTable> {
    const old = this.own.find((o) => o.name === name), o: OwnTable = { id: old?.id ?? Date.now().toString(36) + Math.floor(Math.random() * 1e6).toString(36), name, made: Date.now(), table: { ...encodeTable(t), name } };
    this.own = [...this.own.filter((x) => x.id !== o.id), o]; for (const k of [...this.shown.keys(), ...this.facts.keys()]) if (k.startsWith("own:" + o.id)) { this.shown.delete(k); this.facts.delete(k); } await saveOwn(this.own); store.bump("wt"); return o;
  }
  async remove(o: OwnTable) { this.own = this.own.filter((x) => x !== o); const k = "own:" + o.id; this.favourites.delete(k); for (const f of Object.keys(this.folders)) this.folders[f] = this.folders[f].filter((x) => x !== k); await saveOwn(this.own); this.keep(); }
  /** the table behind an entry, in full */
  full(it: Item): UserTable { if (it.own) return this.frames(it)!; const n = 32, d = new Float32Array(n * SIZE); for (let k = 0; k < n; k++) d.set(viewTable(it.index!, k / (n - 1), SIZE), k * SIZE); return { name: it.name, frames: n, data: d }; }
  export(t: UserTable) { return saveFile(t.name.replace(/[^\w-]+/g, "_") + ".wav", writeWavetable(t.data, (d) => resize(d, SIZE, 2048)), "audio/wav"); }
}
export const tables = new Tables();

/** A wavetable file of another synthesizer (WAV, usually 2048 samples per frame) or a table saved by SINGULAR; null for an ordinary recording. */
export async function readTableFile(f: File): Promise<UserTable | null> {
  if (!/\.wav$/i.test(f.name) || f.size > 20e6) return null; const r = readWavetable(await f.arrayBuffer()); if (!r) return null;
  let d = resize(r.data, r.size, SIZE); const n = d.length / SIZE; if (n > MAX_FRAMES) d = interpolate(d, MAX_FRAMES, "fade"); normalise(d, "table"); return { name: f.name.replace(/\.[^.]+$/, "").slice(0, 40), frames: d.length / SIZE, data: d, keepLevels: true };
}
