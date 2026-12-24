// Everything that stays under the hands: macros, modulation sources, wheels and keyboard.
import { useRef, useState } from "react";
import { audio } from "../engine/audio";
import { store, useTopic } from "../state/store";
import { Source } from "../views/Modulation";
import { Scope, Spectrum } from "./art";
import { Icon, useMedia } from "./controls";
import { Keyboard } from "./Keyboard";
import { Knob } from "./Knob";
import { MACROS } from "./macros";

function Wheel({ kind }: { kind: "pitch" | "mod" }) {
  const el = useRef<HTMLDivElement>(null);
  const put = (v: number) => { el.current!.style.setProperty("--v", String(kind === "pitch" ? (1 - v) / 2 : 1 - v)); el.current!.setAttribute("aria-valuenow", v.toFixed(2)); if (kind === "pitch") audio.bend(v); else audio.wheel(v); };
  const move = (e: React.PointerEvent) => { if (!e.currentTarget.hasPointerCapture(e.pointerId)) return; const r = e.currentTarget.getBoundingClientRect(), u = Math.max(0, Math.min(1, 1 - (e.clientY - r.top - 8) / (r.height - 16))); put(kind === "pitch" ? u * 2 - 1 : u); };
  const up = () => { if (kind === "pitch") put(0); };
  return <div ref={el} className={"wheel " + kind} role="slider" tabIndex={0} aria-label={kind === "pitch" ? "Pitch bend" : "Mod wheel"} aria-valuemin={kind === "pitch" ? -1 : 0} aria-valuemax={1} aria-valuenow={0} onPointerDown={(e) => { e.currentTarget.setPointerCapture(e.pointerId); move(e); }} onPointerMove={move} onPointerUp={up} onPointerCancel={up} onKeyDown={(e) => { const d = e.key === "ArrowUp" ? 0.1 : e.key === "ArrowDown" ? -0.1 : 0; if (d) { e.preventDefault(); put(Math.max(kind === "pitch" ? -1 : 0, Math.min(1, +el.current!.getAttribute("aria-valuenow")! + d))); } }}><i /></div>;
}
// [index in the engine's source table, short label]
const SOURCES: [number, string][] = [[1, "LFO 1"], [2, "LFO 2"], [3, "LFO 3"], [4, "LFO 4"], [5, "Env 1"], [6, "Env 2"], [7, "Env 3"], [8, "Env 4"], [9, "Random"], [10, "S&H"], [11, "Steps"], [12, "Vélocité"], [13, "Note"], [14, "Note Rnd"], [15, "Accent"], [16, "Mod Wheel"], [17, "Pression"]];
function Sources() {
  useTopic("armed");
  return <div className="sources"><span className="lead">{store.armed ? "Tourne un bouton pour doser la modulation" : "Moduler"}</span>{SOURCES.map(([k, n]) => <Source key={k} k={k} label={n} />)}{store.armed > 0 && <button className="soft done" onClick={() => store.arm(store.armed)}>Terminé</button>}</div>;
}
const Macros = () => <div className="macros">{MACROS.map((m) => <Knob key={m} id={"macro." + m} />)}</div>;
const Keys = ({ octaves }: { octaves: number }) => <div className="play-area"><Wheel kind="pitch" /><Wheel kind="mod" /><Keyboard octaves={octaves} /></div>;

export function Dock() {
  const wide = useMedia("(min-width: 900px)"), huge = useMedia("(min-width: 1250px)"), [mode, setMode] = useState<"keys" | "macros" | "mod" | "">("keys");
  if (wide) return <footer className="dock"><Sources /><div className="dock-row">{huge && <div className="scopes"><Scope /><Spectrum /></div>}<Macros /><Keys octaves={2} /></div></footer>;
  const tab = (m: typeof mode, n: string) => <button aria-pressed={mode === m} onClick={() => setMode(mode === m ? "" : m)}>{n}</button>;
  return <footer className="dock"><div className="dock-tabs">{tab("keys", "Clavier")}{tab("macros", "Macros")}{tab("mod", "Moduler")}<button className="fold" aria-label={mode ? "Replier" : "Déplier le clavier"} onClick={() => setMode(mode ? "" : "keys")}><Icon name={mode ? "down" : "up"} /></button></div>{mode === "keys" && <Keys octaves={1} />}{mode === "macros" && <Macros />}{mode === "mod" && <Sources />}</footer>;
}
