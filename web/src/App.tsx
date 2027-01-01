import { alive, aliveDefaults } from "./ui/alive";
import { useEffect, useRef, useState } from "react";
import { audio, plugin } from "./engine/audio";
import { idx } from "./engine/core";
import { tintOf } from "./state/shapes";
import { store, useParam, useTopic } from "./state/store";
import { Banner, Meter, Scope, Skull, Spectrum, Terrain, Wordmark } from "./ui/art";
import { Choice, Icon, Pod, Row, Segments, Sheet, Toggle, useMedia } from "./ui/controls";
import { Dock } from "./ui/Dock";
import { Wide, useStage } from "./ui/frame";
import { Knob } from "./ui/Knob";
import { MenuLayer } from "./ui/menu";
import { AtmosView } from "./views/Atmos";
import { FilterView } from "./views/Filter";
import { FxView } from "./views/Fx";
import { MasterView } from "./views/Master";
import { ModView } from "./views/Modulation";
import { OscView } from "./views/Osc";
import { PsycheView, STAGES } from "./views/Psyche";
import { PresetsView, SaveSheet } from "./views/Presets";

const TABS = [["osc", "OSC", OscView], ["filter", "FILTER", FilterView], ["mod", "MODULATION", ModView], ["fx", "FX", FxView], ["psy", "PSYCHEDELIC", PsycheView], ["atmos", "ATMOSPHERIC", AtmosView], ["preset", "PRESETS", PresetsView], ["master", "MASTER", MasterView]] as const;
/** the role of a tab gives its colour, see styles/base.css */
const HUE: Record<string, string> = { mod: "hue-mod", psy: "hue-psy" };
const SHORT: Record<string, string> = { mod: "MOD", psy: "PSYCHE", atmos: "ATMOS", preset: "PRESET" };

function PresetBar({ onOpen }: { onOpen: () => void }) {
  useTopic("preset"); const p = store.preset;
  return <div className="preset-bar"><button className="icon" aria-label="Previous preset" onClick={() => store.step(-1)}><Icon name="prev" /></button><button className="preset-name" onClick={onOpen} aria-label={`Preset ${p.name}, open the library`}><b>{p.name}{store.dirty && <i aria-label="edited"> •</i>}</b><span style={p.name === "Init" ? undefined : { color: tintOf(p) }}>{p.category}</span></button><button className="icon" aria-label="Next preset" onClick={() => store.step(1)}><Icon name="next" /></button><button className="init" title="Init preset: one saw wave, everything else off" aria-label="Init preset" onClick={() => store.init_()}>Init</button></div>;
}
function Tempo() {
  useTopic("transport"); const [text, setText] = useState<string | null>(null), taps = useRef<number[]>([]);
  const commit = () => { if (plugin?.hostBpm) return setText(null); const n = parseFloat((text ?? "").replace(",", ".")); if (Number.isFinite(n)) store.setBpm(n); setText(null); };
  const tap = () => { const t = performance.now(), l = taps.current; if (l.length && t - l[l.length - 1] > 1800) l.length = 0; l.push(t); if (l.length > 6) l.shift(); if (l.length > 2) store.setBpm(60000 / ((t - l[0]) / (l.length - 1))); };
  return <div className="tempo"><label><span>BPM</span><input inputMode="decimal" readOnly={!!plugin?.hostBpm} title={plugin?.hostBpm ? "Project tempo" : undefined} value={text ?? String(store.bpm)} onFocus={(e) => { setText(String(store.bpm)); const el = e.target; setTimeout(() => el.select()); }} onChange={(e) => setText(e.target.value)} onBlur={commit} onKeyDown={(e) => { if (e.key === "Enter") e.currentTarget.blur(); if (e.key === "ArrowUp") store.setBpm(store.bpm + 1); if (e.key === "ArrowDown") store.setBpm(store.bpm - 1); }} /></label>{!plugin?.hostBpm && <button className="soft" onClick={tap}>Tap</button>}</div>;
}
function Transport() { useTopic("transport"); return <button className={"icon transport" + (store.playing ? " on" : "")} aria-label={store.playing ? "Stop" : "Play"} onClick={() => store.setPlaying(!store.playing)}><Icon name={store.playing ? "stop" : "play"} /></button>; }
function History() { useTopic("history"); return <><button className="icon" aria-label="Undo" disabled={!store.canUndo} onClick={() => store.undo()}><Icon name="undo" /></button><button className="icon" aria-label="Redo" disabled={!store.canRedo} onClick={() => store.redo()}><Icon name="redo" /></button></>; }
/** What the skull and the piano do with the sound: kept with the other choices of the window, not in the presets. */
function Animation() {
  useTopic("ui"); const s = alive.set, on = s.on;
  const flip = (k: "on" | "skull" | "piano" | "branches" | "colours", label: string) => <button className="toggle" role="switch" aria-checked={s[k]} disabled={k !== "on" && !on} onClick={() => store.setAlive({ [k]: !s[k] })}><i />{label}</button>;
  const amount = (k: "sensitivity" | "jaw" | "eyes" | "squint" | "keys" | "colour" | "smooth" | "bColour" | "bFlow" | "bGlow" | "bGrains" | "bSense" | "bVariety" | "bSmooth", label: string, live: boolean) => <label className="slide"><span>{label}</span><output>{Math.round(s[k] * 100)}%</output><input className="fader" type="range" min={0} max={1} step={0.01} value={s[k]} disabled={!live} style={{ "--n": s[k] } as React.CSSProperties} onChange={(e) => store.setAlive({ [k]: +e.target.value })} /></label>;
  return <details className="animation"><summary>Animation</summary><div className="switches">{flip("on", "Audio Reactive Animation")}{flip("skull", "Skull Animation")}{flip("piano", "Piano Lighting")}</div>
    <div className="amounts">{amount("sensitivity", "Jaw Sensitivity", on && s.skull)}{amount("jaw", "Jaw Movement Intensity", on && s.skull)}{amount("eyes", "Eye Glow Intensity", on && s.skull)}{amount("squint", "Eye Squint", on && s.skull)}{amount("keys", "Piano Glow Intensity", on && s.piano)}{amount("colour", "Psychedelic Color Intensity", on)}{amount("smooth", "Animation Smoothing", on)}</div>
    <h4>Branches</h4><div className="switches">{flip("branches", "Branch Animation")}{flip("colours", "Branch Colors")}</div>
    <div className="amounts">{amount("bColour", "Color Intensity", on && s.branches && s.colours)}{amount("bFlow", "Light Flow Speed", on && s.branches)}{amount("bGlow", "Glow Amount", on && s.branches)}{amount("bGrains", "Particle Density", on && s.branches)}{amount("bSense", "Audio Sensitivity", on && s.branches)}{amount("bVariety", "Color Variation", on && s.branches && s.colours)}{amount("bSmooth", "Animation Smoothing", on && s.branches)}</div>
    <button className="soft" onClick={() => store.setAlive(aliveDefaults())}>Default animation</button></details>;
}
function Settings({ onClose, onSave }: { onClose: () => void; onSave: () => void }) {
  useTopic("install");
  return <Sheet title="Settings" onClose={onClose}>
    <Row><Tempo /><Knob id="master.volume" /><Knob id="voice.voices" /></Row>
    <Row><Segments id="master.quality" /><Toggle id="master.limiter" /><Toggle id="macro.steady" label="Steady macros" /></Row>
    <Row><Choice id="voice.mode" label="Voice mode" /></Row>
    <div className="buttons"><button onClick={onSave}><Icon name="save" />Save preset</button><button onClick={() => store.init_()}><Icon name="init" />Init preset</button>{store.lastSession && <button onClick={() => { store.reopen(); onClose(); }}>Reopen the last sound</button>}<button onClick={() => { store.setPlaying(false); audio.panic(); }}>All notes off</button>{store.install && <button onClick={() => { store.install!(); store.setInstall(null); }}><Icon name="save" />Install as an app</button>}</div>
    <Animation />
    <p className="hint">Drag a knob up or down to set it, tap its value to type one, double-tap it to reset. Hold Shift for fine steps. On a computer keyboard, A to L play notes, Z and X change octave.</p>
  </Sheet>;
}
function Visualiser() {
  return <Pod title="Waveform & spectrum" className="visual"><div><Terrain /><div><Scope /><Spectrum /></div></div></Pod>;
}
/** Only in the plugin: the web version is always the latest. */
function Update() {
  useTopic("update"); const [later, setLater] = useState(false), u = store.update; if (u.state === "idle" || later) return null;
  return <div className="update" role="status"><b>{u.state === "ready" ? (u.message ? `SINGULAR ${u.version} is installed` : "Installer started") : `SINGULAR ${u.version} is available`}</b>
    <span>{u.state === "downloading" ? u.message || `Downloading, ${Math.round((u.progress ?? 0) * 100)}%` : u.state === "ready" ? u.message || "Save your project, close your music software, then follow the installer." : u.state === "failed" ? u.message : "Your presets and projects are kept."}</span>
    {(u.state === "available" || u.state === "failed") && <button className="primary" onClick={() => plugin!.update("install")}>{u.state === "failed" ? "Try again" : "Update"}</button>}{u.state !== "downloading" && <button className="icon small" aria-label="Later" onClick={() => setLater(true)}><Icon name="close" /></button>}</div>;
}
function Toast() { useTopic("toast"); return <div className="toast" role="status">{store.toast && <p>{store.toast}</p>}</div>; }

const StageLight = () => { for (const s of STAGES) useTopic("p" + idx(s)); return STAGES.some((s) => store.get(idx(s)) > 0.5) ? <i className="stage-light" /> : null; };

const AirLight = () => (useParam("atmos.on")[0] > 0.5 ? <i className="stage-light" /> : null);

export function App() {
  const psy = useParam("psy.on")[0] > 0.5;
  const wide = useMedia("(min-width: 1000px)") || !!plugin, frame = useStage(wide), [tab, setTab] = useState("osc"), [sheet, setSheet] = useState(""), main = useRef<HTMLElement>(null);
  const View = TABS.find((t) => t[0] === tab)![2], go = (t: string) => { setTab(t); main.current?.scrollTo(0, 0); };
  useEffect(() => {
    const k = (e: KeyboardEvent) => {
      if (/INPUT|SELECT|TEXTAREA/.test((e.target as HTMLElement).tagName)) return;
      if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === "z") { e.preventDefault(); if (e.shiftKey) store.redo(); else store.undo(); }
      if (e.code === "Space" && !/BUTTON/.test((e.target as HTMLElement).tagName)) { e.preventDefault(); store.setPlaying(!store.playing); }
    };
    addEventListener("keydown", k); return () => removeEventListener("keydown", k);
  }, []);
  useTopic("armed"); useTopic("ui");
  const compact = wide && store.compact;
  const nav = <nav className="tabs" aria-label="Sections">{TABS.map(([id, name]) => <button key={id} className={HUE[id]} aria-current={tab === id ? "page" : undefined} onClick={() => go(id)}><Icon name={id} /><span>{wide ? name : SHORT[id] ?? name}</span>{id === "psy" && <StageLight />}{id === "atmos" && <AirLight />}</button>)}</nav>;
  const gear = <button className="icon" aria-label="Settings" onClick={() => setSheet("settings")}><Icon name="gear" /></button>;
  const tools = <div className="tools-row"><Transport /><Tempo /><History /><button className="icon" aria-label="Save preset" onClick={() => setSheet("save")}><Icon name="save" /></button></div>;
  return (
    <Wide.Provider value={wide}>
      <div className={"app" + (wide ? " wide" : "") + (compact ? " compact" : "") + (store.armed ? " armed" : "") + (psy ? " psy-on" : "")} style={frame}>
        {wide ? <header className="top"><Banner />
          <div className="left"><PresetBar onOpen={() => go("preset")} />{tools}</div>
          <div className="right"><div className="brand"><Wordmark rich /><span>Forest &amp; Darkpsy synthesizer</span><Meter /></div><Knob id="master.volume" label="Volume" />
            <div className="corner">{gear}<button className="icon" aria-label={compact ? "Full header" : "Compact header"} title={compact ? "Full header" : "Compact header"} aria-pressed={compact} onClick={() => store.setCompact(!store.compact)}><Icon name={compact ? "expand" : "compact"} /></button></div></div></header>
          : <header className="top"><div className="bar"><Wordmark rich /><Meter /><History /><Transport />{gear}</div><PresetBar onOpen={() => go("preset")} /></header>}
        {wide && nav}
        <main ref={main} data-view={tab} className={HUE[tab]}>{!wide && <Skull />}{!wide && tab === "osc" && <Visualiser />}<View /><i className="page-in" key={tab} aria-hidden="true" /></main>
        <Dock />{!wide && nav}
        <Toast /><Update /><MenuLayer />
        {sheet === "settings" && <Settings onClose={() => setSheet("")} onSave={() => setSheet("save")} />}{sheet === "save" && <SaveSheet onClose={() => setSheet("")} />}
      </div>
    </Wide.Provider>
  );
}
