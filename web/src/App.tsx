import { useEffect, useRef, useState } from "react";
import { audio, plugin } from "./engine/audio";
import { store, useTopic } from "./state/store";
import { Meter, Scope, Skull, Spectrum, Terrain, Wordmark } from "./ui/art";
import { Choice, Icon, Pod, Row, Segments, Sheet, Toggle, useMedia } from "./ui/controls";
import { Dock } from "./ui/Dock";
import { Knob } from "./ui/Knob";
import { BassView } from "./views/Bass";
import { FilterView } from "./views/Filter";
import { FxView } from "./views/Fx";
import { MasterView } from "./views/Master";
import { ModView } from "./views/Modulation";
import { OscView } from "./views/Osc";
import { PresetsView, SaveSheet } from "./views/Presets";

const TABS = [["osc", "OSC", OscView], ["filter", "FILTER", FilterView], ["mod", "MODULATION", ModView], ["fx", "FX", FxView], ["bass", "BASSLINE", BassView], ["preset", "PRESETS", PresetsView], ["master", "MASTER", MasterView]] as const;
const SHORT: Record<string, string> = { mod: "MOD", bass: "BASS", preset: "PRESET" };

function PresetBar({ onOpen }: { onOpen: () => void }) {
  useTopic("preset"); const p = store.preset;
  return <div className="preset-bar"><button className="icon" aria-label="Preset précédent" onClick={() => store.step(-1)}><Icon name="prev" /></button><button className="preset-name" onClick={onOpen} aria-label={`Preset ${p.name}, ouvrir la bibliothèque`}><b>{p.name}{store.dirty && <i aria-label="modifié"> •</i>}</b><span>{p.category}</span></button><button className="icon" aria-label="Preset suivant" onClick={() => store.step(1)}><Icon name="next" /></button></div>;
}
function Tempo() {
  useTopic("transport"); const [text, setText] = useState<string | null>(null), taps = useRef<number[]>([]);
  const commit = () => { if (plugin?.hostBpm) return setText(null); const n = parseFloat((text ?? "").replace(",", ".")); if (Number.isFinite(n)) store.setBpm(n); setText(null); };
  const tap = () => { const t = performance.now(), l = taps.current; if (l.length && t - l[l.length - 1] > 1800) l.length = 0; l.push(t); if (l.length > 6) l.shift(); if (l.length > 2) store.setBpm(60000 / ((t - l[0]) / (l.length - 1))); };
  return <div className="tempo"><label><span>BPM</span><input inputMode="decimal" readOnly={!!plugin?.hostBpm} title={plugin?.hostBpm ? "Tempo du projet" : undefined} value={text ?? String(store.bpm)} onFocus={(e) => { setText(String(store.bpm)); const el = e.target; setTimeout(() => el.select()); }} onChange={(e) => setText(e.target.value)} onBlur={commit} onKeyDown={(e) => { if (e.key === "Enter") e.currentTarget.blur(); if (e.key === "ArrowUp") store.setBpm(store.bpm + 1); if (e.key === "ArrowDown") store.setBpm(store.bpm - 1); }} /></label>{!plugin?.hostBpm && <button className="soft" onClick={tap}>Tap</button>}</div>;
}
function Transport() { useTopic("transport"); return <button className={"icon transport" + (store.playing ? " on" : "")} aria-label={store.playing ? "Arrêter la lecture" : "Lancer la lecture"} onClick={() => store.setPlaying(!store.playing)}><Icon name={store.playing ? "stop" : "play"} /></button>; }
function History() { useTopic("history"); return <><button className="icon" aria-label="Annuler" disabled={!store.canUndo} onClick={() => store.undo()}><Icon name="undo" /></button><button className="icon" aria-label="Rétablir" disabled={!store.canRedo} onClick={() => store.redo()}><Icon name="redo" /></button></>; }
function Settings({ onClose, onSave }: { onClose: () => void; onSave: () => void }) {
  return <Sheet title="Réglages" onClose={onClose}>
    <Row><Tempo /><Knob id="master.volume" /><Knob id="voice.voices" /></Row>
    <Row><Segments id="master.quality" /><Toggle id="master.limiter" /></Row>
    <Row><Choice id="voice.mode" label="Mode de jeu" /></Row>
    <div className="buttons"><button onClick={onSave}><Icon name="save" />Enregistrer le son</button><button onClick={() => store.init_()}>Partir de zéro</button><button onClick={() => { store.setPlaying(false); audio.panic(); }}>Couper toutes les notes</button></div>
    <p className="hint">Glisse un bouton vers le haut ou le bas pour le régler, touche sa valeur pour la taper, touche-le deux fois pour revenir au réglage d'origine. Sur ordinateur, les touches A à L jouent des notes, Z et X changent d'octave.</p>
  </Sheet>;
}
function Visualiser() {
  return <Pod title="Forme d'onde et spectre" className="visual"><div><Terrain /><div><Scope /><Spectrum /></div></div></Pod>;
}
function Toast() { useTopic("toast"); return <div className="toast" role="status">{store.toast && <p>{store.toast}</p>}</div>; }

export function App() {
  const wide = useMedia("(min-width: 900px)"), [tab, setTab] = useState("osc"), [sheet, setSheet] = useState(""), main = useRef<HTMLElement>(null);
  const View = TABS.find((t) => t[0] === tab)![2], go = (t: string) => { setTab(t); main.current?.scrollTo(0, 0); };
  useEffect(() => {
    const k = (e: KeyboardEvent) => {
      if (/INPUT|SELECT|TEXTAREA/.test((e.target as HTMLElement).tagName)) return;
      if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === "z") { e.preventDefault(); if (e.shiftKey) store.redo(); else store.undo(); }
      if (e.code === "Space" && !/BUTTON/.test((e.target as HTMLElement).tagName)) { e.preventDefault(); store.setPlaying(!store.playing); }
    };
    addEventListener("keydown", k); return () => removeEventListener("keydown", k);
  }, []);
  useTopic("armed");
  const nav = <nav className="tabs" aria-label="Sections">{TABS.map(([id, name]) => <button key={id} aria-current={tab === id ? "page" : undefined} onClick={() => go(id)}><Icon name={id} /><span>{wide ? name : SHORT[id] ?? name}</span></button>)}</nav>;
  const gear = <button className="icon" aria-label="Réglages" onClick={() => setSheet("settings")}><Icon name="gear" /></button>;
  return (
    <div className={"app" + (store.armed ? " armed" : "")}>
      {wide ? <header className="top"><Skull variant="wide" />
        <div className="left"><PresetBar onOpen={() => go("preset")} /><Row><Transport /><Tempo /><History /><button className="icon" aria-label="Enregistrer le preset" onClick={() => setSheet("save")}><Icon name="save" /></button></Row></div>
        <div className="right"><div className="brand"><Wordmark /><span>Forest &amp; Darkpsy synthesizer</span><Meter /></div><Knob id="master.volume" label="Volume" />{gear}</div></header>
        : <header className="top"><div className="bar"><Wordmark /><Meter /><History /><Transport />{gear}</div><PresetBar onOpen={() => go("preset")} /></header>}
      {wide && nav}
      <main ref={main} data-view={tab}>{!wide && <Skull variant="phone" />}{!wide && tab === "osc" && <Visualiser />}<View /></main>
      <Dock />{!wide && nav}
      <Toast />
      {sheet === "settings" && <Settings onClose={() => setSheet("")} onSave={() => setSheet("save")} />}{sheet === "save" && <SaveSheet onClose={() => setSheet("")} />}
    </div>
  );
}
