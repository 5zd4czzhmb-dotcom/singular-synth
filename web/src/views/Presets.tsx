import { useEffect, useMemo, useRef, useState } from "react";
import { store, useTopic } from "../state/store";
import { CATEGORIES, TEMPOS, TREE, parsePresetFile, roleOf, type Preset } from "../state/presets";
import { Icon, Pod, Sheet } from "../ui/controls";
import { useWide } from "../ui/frame";
import { saveFile } from "../ui/files";

const norm = (s: string) => s.toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "");
const options = Object.entries(TREE).map(([g, l]) => <optgroup key={g} label={g}>{l.map((c) => <option key={c}>{c}</option>)}</optgroup>);
export function SaveSheet({ onClose }: { onClose: () => void }) {
  const p = store.preset, [name, setName] = useState(store.isUser(p) ? p.name : p.name === "Init" ? "" : p.name + " II"), [about, setAbout] = useState(store.isUser(p) ? p.description ?? "" : ""), [cat, setCat] = useState(CATEGORIES.includes(p.category) ? p.category : CATEGORIES[0]), [tags, setTags] = useState(p.tags.join(" "));
  const replace = store.user.some((u) => u.name === name.trim());
  return <Sheet title="Save preset" onClose={onClose}><form onSubmit={(e) => { e.preventDefault(); if (!name.trim()) return; store.save(name.trim(), cat, tags.split(/[\s,]+/).filter(Boolean), about.trim()); onClose(); }}>
    <label className="field"><span>Name</span><input value={name} maxLength={60} onChange={(e) => setName(e.target.value)} /></label>
    <label className="field"><span>Category</span><select value={cat} onChange={(e) => setCat(e.target.value)}>{options}</select></label>
    <label className="field"><span>Description</span><input value={about} maxLength={200} onChange={(e) => setAbout(e.target.value)} /></label>
    <label className="field"><span>Tags, separated by spaces</span><input value={tags} onChange={(e) => setTags(e.target.value)} autoCapitalize="none" /></label>
    <button className="primary" disabled={!name.trim()}>{replace ? "Replace my preset" : "Save"}</button></form></Sheet>;
}
function ImportSheet({ onClose }: { onClose: () => void }) {
  const [text, setText] = useState(""), [err, setErr] = useState("");
  const take = (t: string) => { try { const l = parsePresetFile(t); store.addAll(l); store.load(l[0], true); store.say(l.length > 1 ? `${l.length} presets imported.` : `${l[0].name} imported.`); onClose(); } catch (e) { setErr((e as Error).message); } };
  return <Sheet title="Import" onClose={onClose}><label className="file primary">Choose a file<input type="file" accept=".json,.singular,application/json" onChange={async (e) => { const f = e.target.files?.[0]; if (f) take(await f.text()); }} /></label><label className="field"><span>Or paste the content of a preset</span><textarea rows={5} value={text} onChange={(e) => setText(e.target.value)} /></label><button className="soft" disabled={!text.trim()} onClick={() => take(text)}>Import text</button>{err && <p className="error" role="alert">{err}</p>}</Sheet>;
}
let kept = { role: "", cat: "" }; // the open folder is remembered while the interface is
export function PresetsView() {
  useTopic("library"); useTopic("preset");
  const wide = useWide();
  const [q, setQ] = useState(""), [cat, setCat] = useState(kept.cat), [tag, setTag] = useState(""), [role, setRole] = useState(kept.role), [tempo, setTempo] = useState(-1), [bank, setBank] = useState<"all" | "fav" | "user">("all"), [sheet, setSheet] = useState("");
  kept = { role, cat }; const all = store.all(), v = store.version("library");
  const list = useMemo(() => { const n = norm(q).split(/\s+/).filter(Boolean), t = TEMPOS[tempo]; return all.filter((p) => (bank === "all" || (bank === "fav" ? store.isFavourite(p) : store.isUser(p))) && (!cat || p.category === cat) && (!role || roleOf(p) === role) && (!t || (p.bpm !== undefined && p.bpm >= t[1] && p.bpm <= t[2])) && (!tag || p.tags.includes(tag)) && n.every((w) => norm(p.name + " " + p.category + " " + roleOf(p) + " " + p.tags.join(" ") + " " + (p.description ?? "")).includes(w))); }, [q, cat, tag, role, tempo, bank, v]);
  const tags = useMemo(() => { const m = new Map<string, number>(); all.forEach((p) => (!cat || p.category === cat) && (!role || roleOf(p) === role) && p.tags.forEach((t) => m.set(t, (m.get(t) ?? 0) + 1))); return [...m].sort((a, b) => b[1] - a[1]).slice(0, 18).map((x) => x[0]); }, [cat, role, v]);
  const cur = store.preset, is = (p: Preset) => p.name === cur.name && p.category === cur.category;
  const filtered = !!(q || cat || tag || role || tempo >= 0 || bank !== "all"), clear = () => { setQ(""); setCat(""); setTag(""); setRole(""); setTempo(-1); setBank("all"); };
  const now = useRef<HTMLLIElement>(null);
  useEffect(() => { now.current?.scrollIntoView({ block: "nearest" }); }, [cur]);
  const search = <input type="search" className="search" placeholder="Search a sound, a tag…" value={q} onChange={(e) => setQ(e.target.value)} aria-label="Search presets" />;
  const banks = <div className="segments sub">{([["all", "All"], ["fav", "Favourites"], ["user", "My sounds"]] as const).map(([k, n]) => <button key={k} role="radio" aria-checked={bank === k} onClick={() => setBank(k)}>{n}</button>)}</div>;
  const pickCat = (c: string) => { setCat(c); setTag(""); setRole(c ? roleOf({ category: c }) : ""); }, pickGroup = (g: string) => { setRole(role === g && !cat ? "" : g); setCat(""); setTag(""); };
  const count = useMemo(() => { const m = new Map<string, number>(); all.forEach((p) => { for (const k of [p.category, "g:" + roleOf(p)]) m.set(k, (m.get(k) ?? 0) + 1); }); return m; }, [v]);
  const quick = <div className="quick"><div className="tags" role="group" aria-label={wide ? "Tags" : "Group"}>{(wide ? tags.slice(0, 8).map((t) => <button key={t} aria-pressed={tag === t} onClick={() => setTag(tag === t ? "" : t)}>{t}</button>) : Object.keys(TREE).map((r) => <button key={r} aria-pressed={role === r} onClick={() => pickGroup(r)}>{r}</button>))}</div><div className="tags" role="group" aria-label="Tempo">{TEMPOS.map(([n], k) => <button key={n} aria-pressed={tempo === k} onClick={() => setTempo(tempo === k ? -1 : k)}>{n}</button>)}<span>BPM</span></div></div>;
  return (
    <div className={wide ? "rack browser" : "browser"}>
      <Pod className="filters">
        {search}{banks}
        {wide ? <nav className="cats tree" aria-label="Categories"><button aria-pressed={!cat && !role} onClick={() => pickCat("")}>All presets<span>{all.length}</span></button>{Object.entries(TREE).map(([g, l]) => <div key={g} className={role === g ? "open" : ""}><button className="group" aria-expanded={role === g} aria-pressed={role === g && !cat} onClick={() => pickGroup(g)}>{g}<span>{count.get("g:" + g) ?? 0}</span></button>{role === g && l.map((c) => <button key={c} aria-pressed={cat === c} onClick={() => pickCat(c)}>{c}<span>{count.get(c) ?? 0}</span></button>)}</div>)}</nav>
          : <><label className="choice"><span>Category</span><select value={cat} onChange={(e) => { if (e.target.value) pickCat(e.target.value); else setCat(""); }}><option value="">{role ? `All ${role}` : "All categories"}</option>{options}</select></label>{quick}<div className="tags">{tags.map((t) => <button key={t} aria-pressed={tag === t} onClick={() => setTag(tag === t ? "" : t)}>{t}</button>)}</div></>}
      </Pod>
      <Pod title={`${list.length} preset${list.length === 1 ? "" : "s"}`} className="list" actions={<>{filtered && <button className="soft" onClick={clear}><Icon name="close" />{tag ? `“${tag}”` : "Clear filters"}</button>}<button className="soft" onClick={() => setSheet("import")}><Icon name="open" />Import</button><button className="soft" onClick={() => setSheet("save")}><Icon name="save" />Save</button></>}>
        {wide && <>{quick}<div className="cols" aria-hidden="true"><span>Name</span><span>Group</span><span>Category</span><span>BPM</span></div></>}
        <ul>{list.map((p) => (
          <li key={p.category + p.name + store.isUser(p)} className={is(p) ? "current" : ""} ref={is(p) ? now : undefined}>
            <button className="pick" onClick={() => store.load(p, !store.playing)} aria-label={`Load and play ${p.name}`}><b>{p.name}</b>{wide ? <><span>{roleOf(p)}</span><span>{p.category}</span><span>{p.bpm ?? "–"}</span></> : <span>{p.category}{p.bpm ? ` · ${p.bpm} BPM` : ""}</span>}</button>
            {store.isUser(p) && <button className="icon small" aria-label={`Delete ${p.name}`} onClick={() => { store.remove(p); store.say(`${p.name} deleted.`); }}><Icon name="trash" /></button>}
            <button className={"icon star" + (store.isFavourite(p) ? " on" : "")} aria-pressed={store.isFavourite(p)} aria-label={`Favourite: ${p.name}`} onClick={() => store.toggleFavourite(p)}><Icon name="star" /></button>
          </li>))}</ul>
        {!list.length && <p className="hint">{bank === "user" ? "Your own sounds appear here once you save one." : bank === "fav" ? "Tap the star of a preset to keep it here." : "No preset matches these filters."}</p>}
      </Pod>
      <Pod title={cur.name} className="detail"><div className="holo" /><p className="meta">{roleOf(cur) && <span>{roleOf(cur)}</span>}<span>{cur.category}</span>{cur.bpm && <span>{cur.bpm} BPM</span>}</p><p className="about">{cur.description || "Personal preset."}</p><div className="tags">{cur.tags.map((t) => <button key={t} aria-pressed={tag === t} onClick={() => { clear(); setTag(tag === t ? "" : t); }}>{t}</button>)}</div>
        <div className="buttons"><button onClick={() => store.preview()}><Icon name="play" />Preview</button><button onClick={() => store.random()}><Icon name="dice" />Random</button><button onClick={() => store.mutate()}><Icon name="mutate" />Mutate</button><button onClick={() => saveFile(cur.name.replace(/[^\w-]+/g, "_") + ".singular.json", JSON.stringify(store.current(), null, 1))}><Icon name="share" />Export</button>{store.user.length > 0 && <button onClick={() => saveFile("my-sounds.singular.json", JSON.stringify(store.user))}><Icon name="share" />Export my sounds</button>}<button onClick={() => store.init_()}><Icon name="init" />Init preset</button></div></Pod>
      {sheet === "save" && <SaveSheet onClose={() => setSheet("")} />}{sheet === "import" && <ImportSheet onClose={() => setSheet("")} />}
    </div>
  );
}
