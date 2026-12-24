import { useMemo, useState } from "react";
import { store, useTopic } from "../state/store";
import { CATEGORIES, parsePresetFile, type Preset } from "../state/presets";
import { Icon, Pod, Sheet } from "../ui/controls";
import { saveFile } from "../ui/files";

const norm = (s: string) => s.toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "");
export function SaveSheet({ onClose }: { onClose: () => void }) {
  const p = store.preset, [name, setName] = useState(store.isUser(p) ? p.name : p.name + " II"), [cat, setCat] = useState(p.category), [tags, setTags] = useState(p.tags.join(" "));
  const replace = store.user.some((u) => u.name === name.trim());
  return <Sheet title="Enregistrer le preset" onClose={onClose}><form onSubmit={(e) => { e.preventDefault(); if (!name.trim()) return; store.save(name.trim(), cat, tags.split(/[\s,]+/).filter(Boolean)); onClose(); }}>
    <label className="field"><span>Nom</span><input value={name} maxLength={60} onChange={(e) => setName(e.target.value)} /></label>
    <label className="field"><span>Catégorie</span><select value={cat} onChange={(e) => setCat(e.target.value)}>{CATEGORIES.map((c) => <option key={c}>{c}</option>)}</select></label>
    <label className="field"><span>Tags, séparés par des espaces</span><input value={tags} onChange={(e) => setTags(e.target.value)} autoCapitalize="none" /></label>
    <button className="primary" disabled={!name.trim()}>{replace ? "Remplacer mon preset" : "Enregistrer"}</button></form></Sheet>;
}
function ImportSheet({ onClose }: { onClose: () => void }) {
  const [text, setText] = useState(""), [err, setErr] = useState("");
  const take = (t: string) => { try { const l = parsePresetFile(t); store.addAll(l); store.load(l[0], true); store.say(l.length > 1 ? `${l.length} presets importés.` : `« ${l[0].name} » importé.`); onClose(); } catch (e) { setErr((e as Error).message); } };
  return <Sheet title="Importer" onClose={onClose}><label className="file primary">Choisir un fichier<input type="file" accept=".json,.singular,application/json" onChange={async (e) => { const f = e.target.files?.[0]; if (f) take(await f.text()); }} /></label><label className="field"><span>Ou coller le contenu d'un preset</span><textarea rows={5} value={text} onChange={(e) => setText(e.target.value)} /></label><button className="soft" disabled={!text.trim()} onClick={() => take(text)}>Importer le texte</button>{err && <p className="error" role="alert">{err}</p>}</Sheet>;
}
export function PresetsView() {
  useTopic("library"); useTopic("preset");
  const [q, setQ] = useState(""), [cat, setCat] = useState(""), [tag, setTag] = useState(""), [bank, setBank] = useState<"all" | "fav" | "user">("all"), [sheet, setSheet] = useState("");
  const all = store.all(), v = store.version("library");
  const list = useMemo(() => { const n = norm(q).split(/\s+/).filter(Boolean); return all.filter((p) => (bank === "all" || (bank === "fav" ? store.isFavourite(p) : store.isUser(p))) && (!cat || p.category === cat) && (!tag || p.tags.includes(tag)) && n.every((w) => norm(p.name + " " + p.category + " " + p.tags.join(" ")).includes(w))); }, [q, cat, tag, bank, v]);
  const tags = useMemo(() => { const m = new Map<string, number>(); all.forEach((p) => (!cat || p.category === cat) && p.tags.forEach((t) => m.set(t, (m.get(t) ?? 0) + 1))); return [...m].sort((a, b) => b[1] - a[1]).slice(0, 18).map((x) => x[0]); }, [cat, v]);
  const cur = store.preset, is = (p: Preset) => p.name === cur.name && p.category === cur.category;
  return (
    <div className="browser">
      <Pod className="filters">
        <input type="search" className="search" placeholder="Chercher un son, un tag…" value={q} onChange={(e) => setQ(e.target.value)} aria-label="Chercher un preset" />
        <div className="segments sub">{([["all", "Tous"], ["fav", "Favoris"], ["user", "Mes sons"]] as const).map(([k, n]) => <button key={k} role="radio" aria-checked={bank === k} onClick={() => setBank(k)}>{n}</button>)}</div>
        <label className="choice cat-select"><span>Catégorie</span><select value={cat} onChange={(e) => { setCat(e.target.value); setTag(""); }}><option value="">Toutes les catégories</option>{CATEGORIES.map((c) => <option key={c}>{c}</option>)}</select></label>
        <nav className="cats" aria-label="Catégories">{["", ...CATEGORIES].map((c) => <button key={c} aria-pressed={cat === c} onClick={() => { setCat(c); setTag(""); }}>{c || "Toutes les catégories"}<span>{c ? all.filter((p) => p.category === c).length : all.length}</span></button>)}</nav>
        <div className="tags">{tags.map((t) => <button key={t} aria-pressed={tag === t} onClick={() => setTag(tag === t ? "" : t)}>{t}</button>)}</div>
      </Pod>
      <Pod title={`${list.length} preset${list.length > 1 ? "s" : ""}`} className="list" actions={<><button className="soft" onClick={() => setSheet("import")}><Icon name="open" />Importer</button><button className="soft" onClick={() => setSheet("save")}><Icon name="save" />Enregistrer</button></>}>
        <ul>{list.map((p) => (
          <li key={p.category + p.name + store.isUser(p)} className={is(p) ? "current" : ""}>
            <button className="pick" onClick={() => store.load(p, !store.playing)} aria-label={`Charger et écouter ${p.name}`}><b>{p.name}</b><span>{p.category}</span></button>
            {store.isUser(p) && <button className="icon small" aria-label={`Supprimer ${p.name}`} onClick={() => { store.remove(p); store.say(`« ${p.name} » supprimé.`); }}><Icon name="trash" /></button>}
            <button className={"icon star" + (store.isFavourite(p) ? " on" : "")} aria-pressed={store.isFavourite(p)} aria-label={`Favori : ${p.name}`} onClick={() => store.toggleFavourite(p)}><Icon name="star" /></button>
          </li>))}</ul>
        {!list.length && <p className="hint">{bank === "user" ? "Tes propres sons apparaîtront ici après un enregistrement." : bank === "fav" ? "Touche l'étoile d'un preset pour le garder ici." : "Aucun preset ne correspond à cette recherche."}</p>}
      </Pod>
      <Pod title={cur.name} className="detail"><div className="holo" /><p className="about">{cur.description || "Preset personnel."}</p><div className="tags">{cur.tags.map((t) => <button key={t} onClick={() => { setTag(t); setCat(""); setBank("all"); }}>{t}</button>)}</div>
        <div className="buttons"><button onClick={() => store.preview()}><Icon name="play" />Écouter</button><button onClick={() => store.random()}><Icon name="dice" />Au hasard</button><button onClick={() => store.mutate()}><Icon name="mutate" />Muter ce son</button><button onClick={() => saveFile(cur.name.replace(/[^\w-]+/g, "_") + ".singular.json", JSON.stringify(store.current(), null, 1))}><Icon name="share" />Exporter</button>{store.user.length > 0 && <button onClick={() => saveFile("mes-sons.singular.json", JSON.stringify(store.user))}><Icon name="share" />Exporter mes sons</button>}<button onClick={() => store.init_()}>Partir de zéro</button></div></Pod>
      {sheet === "save" && <SaveSheet onClose={() => setSheet("")} />}{sheet === "import" && <ImportSheet onClose={() => setSheet("")} />}
    </div>
  );
}
