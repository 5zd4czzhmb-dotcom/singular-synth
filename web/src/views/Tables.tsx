// The wavetable browser: every table one tap away from the oscillator, heard as soon as it is chosen.
import { useEffect, useMemo, useRef, useState } from "react";
import { audio } from "../engine/audio";
import { idx, table as info } from "../engine/core";
import { store, useTopic } from "../state/store";
import { readTableFile, tables, type Item } from "../state/tables";
import { Icon, Sheet } from "../ui/controls";
import { ridges } from "../ui/art";
import { useCanvas, useWide } from "../ui/frame";

export type Side = "tableA" | "tableB";
const norm = (s: string) => s.toLowerCase(), SORTS = [["name", "Name"], ["category", "Category"], ["dark", "Darkest first"], ["bright", "Brightest first"], ["motion", "Most movement"], ["still", "Least movement"]] as const;
const listen = () => { if (!store.playing) audio.preview(48, 1.5, false); };

function Picture({ it, n = 4 }: { it: Item; n?: number }) {
  const d = useMemo(() => tables.rows(it, n, 64).map((r, k) => { const x0 = 2 + (n - 1 - k) * 4, w = 86 - (n - 1) * 4, y = 13 + k * (18 / n) + 4; let s = ""; for (let i = 0; i < 64; i += 1) s += (i ? "L" : "M") + (x0 + (i / 63) * w).toFixed(1) + " " + (y - r[i] * 9).toFixed(1); return s; }), [it, it.own]);
  return <svg viewBox="0 0 90 40" preserveAspectRatio="none" aria-hidden="true">{d.map((p, k) => <path key={k} d={p} style={{ opacity: 0.25 + (0.75 * (k + 1)) / n }} />)}</svg>;
}
function Depth({ it, osc }: { it: Item; osc: number }) {
  const rows = useMemo(() => tables.rows(it, 24, 128), [it]), i = idx(`osc${osc}.position`); useTopic("p" + i);
  const ref = useCanvas((c, w, h) => { const l = audio.meta(2) > 0 ? audio.live(i) : null; ridges(c, w, h, rows, { lit: Math.round((l ?? store.get(i)) * 23), amp: 0.13 }); }, true, [rows]);
  return <canvas ref={ref} className="well frames3d" role="img" aria-label={`Frames of ${it.name}`} />;
}
let kept = { q: "", place: "all", sort: "category" as string }; // as it was left

export function TableBrowser({ osc, side: first, onClose, onStudio }: { osc: number; side: Side; onClose: () => void; onStudio: () => void }) {
  useTopic("wt"); useTopic("tables"); const wide = useWide(), [side, setSide] = useState(first), [q, setQ] = useState(kept.q), [place, setPlace] = useState(kept.place), [sort, setSort] = useState(kept.sort), [naming, setNaming] = useState(false), [note, setNote] = useState("");
  useTopic("p" + idx(`osc${osc}.tableA`)); useTopic("p" + idx(`osc${osc}.tableB`)); kept = { q, place, sort };
  useEffect(() => { tables.open(); }, []);
  const v = store.version("wt"), all = tables.all(), playing = tables.playing(osc, side), current = all.find((i) => i.name === playing), folders = Object.keys(tables.folders);
  const list = useMemo(() => {
    const words = norm(q).split(/\s+/).filter(Boolean), l = all.filter((i) => (place === "all" || (place === "fav" ? tables.favourites.has(i.key) : place === "own" ? !!i.own : place.startsWith("f:") ? tables.folders[place.slice(2)]?.includes(i.key) : i.category === place)) && words.every((w) => norm(i.name + " " + i.category).includes(w)));
    const by: Record<string, (a: Item, b: Item) => number> = { name: (a, b) => a.name.localeCompare(b.name), category: () => 0, bright: (a, b) => tables.factsOf(b).bright - tables.factsOf(a).bright, dark: (a, b) => tables.factsOf(a).bright - tables.factsOf(b).bright, motion: (a, b) => tables.factsOf(b).motion - tables.factsOf(a).motion, still: (a, b) => tables.factsOf(a).motion - tables.factsOf(b).motion };
    return l.sort(by[sort]);
  }, [q, place, sort, v]);
  const use = (i: Item) => { tables.use(i, osc, side); listen(); };
  const now = useRef<HTMLButtonElement>(null); useEffect(() => { now.current?.scrollIntoView({ block: "nearest" }); }, [current?.key, place]);
  const keys = (e: React.KeyboardEvent) => { const d = { ArrowDown: 1, ArrowRight: 1, ArrowUp: -1, ArrowLeft: -1 }[e.key]; if (!d || /INPUT|SELECT/.test((e.target as HTMLElement).tagName) || !list.length) return; e.preventDefault(); const at = list.findIndex((i) => i.key === current?.key); use(list[(at + d + list.length) % list.length]); };
  const take = async (files: FileList | null) => { let last: Item | undefined; for (const f of [...(files ?? [])]) { const t = await readTableFile(f).catch(() => null); if (!t) { setNote(`${f.name} is a recording, not a wavetable: open the studio and drop it there to cut it into frames.`); continue; } const o = await tables.save(t, t.name); if (place.startsWith("f:")) tables.toggleIn(place.slice(2), "own:" + o.id); last = tables.all().find((i) => i.own === o); } if (last) { setNote(""); if (!place.startsWith("f:")) setPlace("own"); use(last); } };
  const count = (p: string) => (p === "all" ? all.length : p === "fav" ? tables.favourites.size : p === "own" ? tables.own.length : p.startsWith("f:") ? tables.folders[p.slice(2)].length : all.filter((i) => i.category === p).length);
  const places: [string, string][] = [["all", "All wavetables"], ["fav", "Favourites"], ["own", "My tables"], ...folders.map((f): [string, string] => ["f:" + f, f]), ...["Originals", ...info.categories].filter((c, k, a) => a.indexOf(c) === k && all.some((i) => i.category === c)).map((c): [string, string] => [c, c])];
  const folderForm = naming ? <form className="new-folder" onSubmit={(e) => { e.preventDefault(); const n = new FormData(e.currentTarget).get("n")!.toString().trim().slice(0, 30); tables.addFolder(n); setNaming(false); if (n) setPlace("f:" + n); }}><input name="n" autoFocus placeholder="Folder name" aria-label="Folder name" /><button className="soft">Create</button></form> : <button className="soft" onClick={() => setNaming(true)}><Icon name="folder" />New folder</button>;
  const importer = <label className="file" title="Wavetable files (WAV, 2048 samples per frame)"><Icon name="open" />Import<input type="file" multiple accept=".wav,audio/wav" onChange={(e) => { take(e.target.files); e.target.value = ""; }} /></label>;
  return <Sheet title={`Wavetables for oscillator ${osc}`} onClose={onClose} className="wt-sheet tables-sheet">
    <div className="tables" onKeyDown={keys}>
      <div className="tables-bar"><div className="segments" role="radiogroup" aria-label="Table to fill">{(["tableA", "tableB"] as const).map((s) => <button key={s} role="radio" aria-checked={side === s} onClick={() => setSide(s)}>Table {s.slice(-1)}{wide ? ": " + tables.playing(osc, s) : ""}</button>)}</div>
        <input type="search" className="search" placeholder="Search a wavetable…" aria-label="Search wavetables" value={q} onChange={(e) => setQ(e.target.value)} />
        <label className="choice"><span>Sort</span><select aria-label="Sort" value={sort} onChange={(e) => setSort(e.target.value)}>{SORTS.map(([k, n]) => <option key={k} value={k}>{n}</option>)}</select></label>{importer}<button className="soft" onClick={onStudio}><Icon name="draw" />Studio</button></div>
      {note && <p className="error" role="alert">{note}</p>}
      <div className="tables-body">
        {wide ? <nav className="cats" aria-label="Categories">{places.map(([k, n]) => <button key={k} aria-pressed={place === k} onClick={() => setPlace(k)}>{n}<span>{count(k)}</span></button>)}{folderForm}</nav>
          : <div className="places"><label className="choice"><span>Show</span><select value={place} onChange={(e) => setPlace(e.target.value)}>{places.map(([k, n]) => <option key={k} value={k}>{n} ({count(k)})</option>)}</select></label>{folderForm}</div>}
        <div className="cards" role="listbox" aria-label="Wavetables">{list.map((i) => { const on = i.key === current?.key; return <button key={i.key} ref={on ? now : undefined} role="option" aria-selected={on} className="card" onClick={() => use(i)}><Picture it={i} /><b>{i.name}</b><span>{i.category}</span>{tables.favourites.has(i.key) && <i><Icon name="star" /></i>}</button>; })}
          {!list.length && <p className="hint">{place === "fav" ? "Tap the star of a wavetable to keep it here." : place === "own" ? "Tables saved from the studio or imported appear here." : place.startsWith("f:") ? "Choose a wavetable, then add it to this folder." : "No wavetable matches."}</p>}</div>
        {current && <aside className="table-detail"><Depth it={current} osc={osc} /><h3>{current.name}<span>{current.category}</span></h3>
          <div className="buttons"><button onClick={listen}><Icon name="play" />Listen</button><button aria-pressed={tables.favourites.has(current.key)} onClick={() => tables.favourite(current.key)}><Icon name="star" />{tables.favourites.has(current.key) ? "Favourite" : "Add to favourites"}</button><button onClick={() => tables.export(tables.full(current))}><Icon name="share" />Export WAV</button><button onClick={onStudio}><Icon name="draw" />Edit</button>{current.own && <button onClick={() => { tables.remove(current.own!); store.say(`${current.name} deleted from your tables.`); }}><Icon name="trash" />Delete</button>}</div>
          {folders.length > 0 && <div className="in-folders"><span>Folders</span>{folders.map((f) => <button key={f} aria-pressed={tables.folders[f].includes(current.key)} onClick={() => tables.toggleIn(f, current.key)}>{f}</button>)}</div>}
          {place.startsWith("f:") && <button className="soft" onClick={() => { tables.removeFolder(place.slice(2)); setPlace("all"); }}><Icon name="trash" />Delete this folder</button>}</aside>}
      </div>
    </div>
  </Sheet>;
}

/** The table of an oscillator: tap to browse, arrows to step through the category. */
export function TablePick({ osc, side, label, short, onOpen }: { osc: number; side: Side; label: string; short?: boolean; onOpen: () => void }) {
  useTopic("tables"); useTopic("wt"); const p = idx(`osc${osc}.${side}`); useTopic("p" + p); useEffect(() => { tables.open(); }, []);
  const name = tables.playing(osc, side), step = (d: number) => { const all = tables.all(), at = all.findIndex((i) => i.name === name), l = at < 0 ? all : all.filter((i) => i.category === all[at].category), k = l.findIndex((i) => i.name === name); if (l.length) { tables.use(l[(k + d + l.length) % l.length], osc, side); listen(); } };
  return <div className="table-pick" data-p={p}><span>{short ? label.slice(-1) : label}</span><div><button aria-label={`${label}: previous wavetable`} onClick={() => step(-1)}><Icon name="prev" /></button><button className="table-name" onClick={onOpen} aria-label={`${label}: ${name}, open the wavetable browser`}>{name}</button><button aria-label={`${label}: next wavetable`} onClick={() => step(1)}><Icon name="next" /></button></div></div>;
}
